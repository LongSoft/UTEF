// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"bytes"
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"github.com/LongSoft/UTEF/go/internal/schemanames"
)

func readSchema(t *testing.T) []byte {
	t.Helper()
	schema, err := os.ReadFile(filepath.Join("..", "schema", "utef.schema.json"))
	if err != nil {
		t.Fatal(err)
	}
	return schema
}

func TestNamesAreThoseOfTheSchema(t *testing.T) {
	should, err := schemanames.Generate(readSchema(t))
	if err != nil {
		t.Fatal(err)
	}
	is, err := os.ReadFile("names_gen.go")
	if err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(is, should) {
		t.Error("names_gen.go is out of date: run go generate")
	}
}

// A schema that contradicts itself gives no names, or the reader would go by one half of it.
func TestSchemaThatContradictsItself(t *testing.T) {
	const demands, lists = `"required":["subtype"]`, `"properties":{"subtype":{"enum":["raw"]}}`
	for _, one := range []struct {
		list, kind, then string
		words            string // Of the error, or empty if there is none
	}{
		{"type", "kind-of-sound", ``, ""},
		{"type", "kind-of-sound", demands + "," + lists, ""},
		{"type", "kind-of-sound", demands, "don't fit together"},
		{"type", "kind-of-sound", lists, "don't fit together"},
		{"first-type", "kind-of-sound", ``, "first-type has the type"},
		{"first-type-with-subtype", "kind-of-sound", ``, "first-type-with-subtype has the type"},
	} {
		var schema map[string]any
		if err := json.Unmarshal(readSchema(t), &schema); err != nil {
			t.Fatal(err)
		}
		var rule any
		err := json.Unmarshal([]byte(`{"if":{"properties":{"type":{"enum":["`+one.kind+`"]}}},"then":{`+one.then+`}}`),
			&rule)
		if err != nil {
			t.Fatal(err)
		}
		defs := schema["$defs"].(map[string]any)
		list, item := defs[one.list].(map[string]any), defs["line-item"].(map[string]any)
		list["enum"] = append(list["enum"].([]any), one.kind)
		item["allOf"] = append(item["allOf"].([]any), rule)
		changed, err := json.Marshal(schema)
		if err != nil {
			t.Fatal(err)
		}
		_, err = schemanames.Generate(changed)
		if (err == nil) != (one.words == "") || err != nil && !strings.Contains(err.Error(), one.words) {
			t.Errorf("%s with %q: %v", one.list, one.then, err)
		}
	}
}

// The fields in the tables here come from the text, so a difference to the schema is a fault of one of them.
func TestFieldsAreThoseOfTheSchema(t *testing.T) {
	type definition struct {
		Properties map[string]json.RawMessage
		Required   []string
		OneOf      []definition
	}
	var schema struct {
		Defs map[string]definition `json:"$defs"`
	}
	if err := json.Unmarshal(readSchema(t), &schema); err != nil {
		t.Fatal(err)
	}
	compare := func(name string, known []field, d definition) {
		needed := map[string]bool{}
		for _, field := range d.Required {
			needed[field] = field != "kind"
		}
		listed := map[string]bool{"kind": true}
		for _, f := range known {
			if (name == "line-code" || name == "line-hob") && f.name == "type" {
				continue // It is there only to refuse the name of a draft
			}
			listed[f.name] = true
			if _, ok := d.Properties[f.name]; !ok {
				t.Errorf("%s: the schema has no field %s", name, f.name)
			}
			if f.need != needed[f.name] {
				t.Errorf("%s: whether %s is always there differs", name, f.name)
			}
		}
		for field := range d.Properties {
			if !listed[field] {
				t.Errorf("%s: the schema has the field %s", name, field)
			}
		}
	}
	kinds := map[string]bool{}
	for _, content := range contents {
		for kind, rule := range content {
			kinds[kind] = true
			known := rule.fields
			if kind == "message" { // A module can be in a run only
				known = runKinds["message"].fields
			}
			compare("line-"+kind, known, schema.Defs["line-"+kind])
		}
	}
	for kind := range namesKind {
		if kind != "start" && kind != "end" && kind != "problem" && !kinds[kind] {
			t.Errorf("no content has the kind %s", kind)
		}
	}
	compare("line-problem", problemFields, schema.Defs["line-problem"])
	compare("patch", patchFields, schema.Defs["patch"])
	compare("range", rangeFields, schema.Defs["range"])
	compare("file", fileFields, schema.Defs["file"])
	compare("item", pointingFields, schema.Defs["item"])
	for _, naming := range namings {
		found := false
		for _, one := range schema.Defs["item-name"].OneOf {
			if _, ok := one.Properties[naming.name]; ok {
				compare("item-name "+naming.name, naming.fields, one)
				found = true
			}
		}
		if !found {
			t.Errorf("the schema has no item of a change with %s", naming.name)
		}
	}
	start := append(startFields("changes"), startFields("tree")[6:]...)
	compare("line-start", append(start, startFields("outcome")[6:]...), schema.Defs["line-start"])
	end := append(endFields("changes"), endFields("outcome")[2:]...)
	compare("line-end", end, schema.Defs["line-end"])
}

func TestTypes(t *testing.T) {
	for name, kind := range itemTypes {
		if kind.name != name || !isFixedName(name) {
			t.Errorf("%s has the name %s", name, kind.name)
		}
		if !namesFirstType[name] { // The schema can have more of them
			continue
		}
		if should := name == "file"; kind.isFile != should {
			t.Errorf("%s is a file or not", name)
		}
		if should := name == "section"; kind.isSection != should {
			t.Errorf("%s is a section or not", name)
		}
		if should := name == "volume"; kind.isVolume != should {
			t.Errorf("%s is a volume or not", name)
		}
		if should := name == "intel-microcode" || name == "amd-microcode"; kind.isMicrocode != should {
			t.Errorf("%s is microcode or not", name)
		}
	}
	for name := range namesFirstType {
		if itemTypes[name] == nil {
			t.Errorf("the first type %s is unknown", name)
		}
	}
	for _, f := range typedFields {
		for _, set := range []nameSet{f.has, f.need} {
			for name := range set {
				if !namesFirstType[name] || !f.has[name] {
					t.Errorf("%s is no first type that can have %s", name, f.name)
				}
			}
		}
	}
}
