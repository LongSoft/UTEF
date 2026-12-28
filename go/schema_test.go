// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"bytes"
	"encoding/json"
	"os"
	"path/filepath"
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
		if should := name == "file" || name == "section"; kind.numbered != should {
			t.Errorf("%s has a number or not", name)
		}
		if should := name == "file" || name == "section" || name == "volume"; kind.hasGUID != should {
			t.Errorf("%s has a guid or not", name)
		}
		if should := name == "intel-microcode" || name == "amd-microcode"; kind.isMicrocode != should {
			t.Errorf("%s has a microcode or not", name)
		}
	}
}
