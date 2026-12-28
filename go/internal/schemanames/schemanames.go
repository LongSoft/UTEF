// SPDX-License-Identifier: BSD-2-Clause

// Package schemanames turns the JSON Schema of UTEF into a Go file with its fixed names, so that no list of them is
// copied by hand.
package schemanames

import (
	"encoding/json"
	"fmt"
	"go/format"
	"slices"
	"sort"
	"strings"
)

type object = map[string]any

// itemType is what the schema says about one type.
type itemType struct {
	kind     string // What its items are, such as File. Empty for most types
	subtypes []string
}

// Generate returns the Go file for this schema.
func Generate(schema []byte) ([]byte, error) {
	var root object
	if err := json.Unmarshal(schema, &root); err != nil {
		return nil, err
	}
	defs, _ := root["$defs"].(object)
	if defs == nil {
		return nil, fmt.Errorf("the schema has no $defs")
	}
	sets := map[string][]string{}
	collect(sets, "", root)
	for name, def := range defs {
		collect(sets, camel(strings.TrimPrefix(name, "line-")), def)
	}
	types, err := itemTypes(defs)
	if err != nil {
		return nil, err
	}
	return write(sets, types)
}

// collect finds each list of fixed names among the properties of a definition. It doesn't follow references, as what
// they name has a definition of its own.
func collect(sets map[string][]string, name string, schema any) {
	s, ok := schema.(object)
	if !ok {
		return
	}
	if names := strs(s["enum"]); names != nil {
		sets[name] = names
	}
	if properties, ok := s["properties"].(object); ok {
		for field, of := range properties {
			collect(sets, name+camel(field), of)
		}
	}
	collect(sets, name, s["items"])
	choices, _ := s["oneOf"].([]any)
	for _, choice := range choices {
		collect(sets, name, choice)
	}
}

// itemTypes reads which types there are, what they are, and the rules of a line item about their subtypes. The other
// rules there are for writers only, as they grow with the types.
func itemTypes(defs object) (map[string]*itemType, error) {
	types := map[string]*itemType{}
	for _, name := range strs(dig(defs, "type", "enum")) {
		types[name] = &itemType{}
	}
	for _, list := range []string{"first-type", "first-type-with-subtype"} {
		for _, name := range strs(dig(defs, list, "enum")) {
			if types[name] == nil {
				return nil, fmt.Errorf("%s has the type %s, and the list of types doesn't", list, name)
			}
		}
	}
	kinds, _ := dig(defs, "kinds-of-items", "properties").(object)
	for kind, of := range kinds {
		for _, name := range strs(dig(of, "enum")) {
			if types[name] == nil || types[name].kind != "" {
				return nil, fmt.Errorf("the type %s is of two kinds, or the list of types doesn't have it", name)
			}
			types[name].kind = camel(kind)
		}
	}
	item, _ := defs["line-item"].(object)
	rules, _ := item["allOf"].([]any)
	withSubtype := map[string]bool{}
	for _, one := range rules {
		rule, _ := one.(object)
		needsSubtype := slices.Contains(strs(dig(rule, "then", "required")), "subtype")
		subtypes := strs(dig(rule, "then", "properties", "subtype", "enum"))
		for _, name := range strs(dig(rule, "if", "properties", "type", "enum")) {
			t := types[name]
			if t == nil {
				return nil, fmt.Errorf("a rule names the type %s, and the list of types doesn't", name)
			}
			withSubtype[name] = withSubtype[name] || needsSubtype
			if subtypes != nil {
				t.subtypes = subtypes
			}
		}
	}
	for name, t := range types {
		if withSubtype[name] != (t.subtypes != nil) {
			return nil, fmt.Errorf("the rules about the subtypes of %s don't fit together", name)
		}
	}
	return types, nil
}

func write(sets map[string][]string, types map[string]*itemType) ([]byte, error) {
	var b strings.Builder
	b.WriteString("// SPDX-License-Identifier: BSD-2-Clause\n\n")
	b.WriteString("// Code generated from schema/utef.schema.json by go generate. DO NOT EDIT.\n\n")
	b.WriteString("package utef\n")
	for _, name := range sorted(sets) {
		if name != "Type" && !strings.HasPrefix(name, "KindsOfItems") { // They are in itemTypes
			fmt.Fprintf(&b, "\nvar names%s = %s\n", name, call(sets[name]))
		}
	}
	b.WriteString("\nvar itemTypes = map[string]*itemType{\n")
	for _, name := range sorted(types) {
		t := types[name]
		fmt.Fprintf(&b, "%q: {name: %q", name, name)
		if t.kind != "" {
			fmt.Fprintf(&b, ", is%s: true", t.kind)
		}
		if t.subtypes != nil {
			b.WriteString(", subtypes: " + call(t.subtypes))
		}
		b.WriteString("},\n")
	}
	b.WriteString("}\n")
	return format.Source([]byte(b.String()))
}

// call writes names("a", "b"), over several lines if they are many.
func call(names []string) string {
	const width = 90
	lines, line := []string{}, ""
	for _, name := range names {
		word := fmt.Sprintf("%q,", name)
		if line != "" && len(line)+1+len(word) > width {
			lines, line = append(lines, line), ""
		}
		if line != "" {
			line += " "
		}
		line += word
	}
	if len(lines) == 0 && len(line) <= width/3 {
		return "names(" + strings.TrimSuffix(line, ",") + ")"
	}
	return "names(\n" + strings.Join(append(lines, line), "\n") + "\n)"
}

func dig(value any, path ...string) any {
	for _, name := range path {
		o, _ := value.(object)
		value = o[name]
	}
	return value
}

func strs(value any) []string {
	list, _ := value.([]any)
	var found []string
	for _, one := range list {
		if s, ok := one.(string); ok {
			found = append(found, s)
		}
	}
	return found
}

func camel(name string) string {
	var b strings.Builder
	for _, word := range strings.FieldsFunc(name, func(r rune) bool { return r == '-' || r == '_' }) {
		b.WriteString(strings.ToUpper(word[:1]) + word[1:])
	}
	return b.String()
}

func sorted[V any](m map[string]V) []string {
	keys := make([]string, 0, len(m))
	for key := range m {
		keys = append(keys, key)
	}
	sort.Strings(keys)
	return keys
}
