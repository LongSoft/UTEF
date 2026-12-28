// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"strings"
	"testing"
)

// What the table in the chapter Tests says about the examples beyond their being accepted, which tests/run.py checks.
func TestExamples(t *testing.T) {
	o := exampleOptions(t)
	read := func(name string) (*Result, []string) {
		var kinds []string
		o := o
		o.Line = func(v *Value) { kinds = append(kinds, v.Field("kind").Text()) }
		result, err := NewReader(strings.NewReader(example(t, name)), o).Next()
		if err != nil || result.Refused != nil {
			t.Fatal(name, err, result)
		}
		return result, kinds
	}
	paths := func(found Found) string {
		var all []string
		for _, i := range found.Items {
			all = append(all, o.Tree.Items[i].Path)
		}
		return strings.Join(all, " ")
	}
	if n := len(o.Tree.Items); n != 17 {
		t.Error("the tree has", n, "items")
	}
	if findings, _ := read("findings.utef"); paths(findings.Found[1]) != "0.0.0.0.0.0.0.1" {
		t.Error("the second message is about", paths(findings.Found[1]))
	}
	changes, _ := read("changes.utef")
	if first := paths(changes.Found[0]); first != "0.0.0.0.0.0.1.0" {
		t.Error("the first change is about", first)
	}
	if last := changes.Found[len(changes.Found)-1]; len(last.Items) != 0 {
		t.Error("the last change is about", paths(last))
	}
	if run, kinds := read("run.utef"); paths(run.Found[len(run.Found)-1]) != "0.0.0.0.0.0.0" || kinds[17] != "message" {
		t.Error("the message of the run is about something else")
	}
	newer, _ := read("newer.utef")
	var unknown []string
	for _, item := range newer.Tree.Items {
		if !item.IsTypeKnown() {
			unknown = append(unknown, item.Type)
		}
		if !item.IsSubtypeKnown() {
			unknown = append(unknown, item.Subtype)
		}
		if !item.IsPackingKnown() {
			unknown = append(unknown, item.Packing)
		}
	}
	if got := strings.Join(unknown, " "); got != "lzma-9 kind-of-free-space kind-of-space kind-of-data" {
		t.Error("the unknown names of newer.utef are", got)
	}
}
