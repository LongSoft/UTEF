// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"strings"
	"testing"
)

const packed = `,"packing":"lzma","inner":{"at":1000,"size":500}`

type treeCase struct {
	name  string
	words string // Of the reason, or empty if the tree is right
	items []string
}

func checkTrees(t *testing.T, cases []treeCase) {
	t.Helper()
	for _, one := range cases {
		short := "n"
		if one.words == "" {
			short = "Y"
		}
		want(t, one.name, treeOf(one.items...), Options{}, short, one.words)
	}
}

func TestItemsInItems(t *testing.T) {
	in := item("0.0", 0, 10, 90, packed, 0, 100)
	checkTrees(t, []treeCase{
		{"gaps and alignment", "", []string{item("0.0", 0, 10, 80, `,"tail":10,"alignment":5`, 0, 100),
			item("0.0.0", 10, 0, 10, "", 10, 10), item("0.0.1", 40, 0, 50, "", 40, 50),
			item("0.1", 105, 0, 895, "", 105, 895)}},
		{"row by row", "", []string{item("0.0", 0, 0, 100, "", 0, 100), item("0.1", 100, 0, 100, "", 100, 100),
			item("0.1.0", 150, 0, 50, "", 150, 50), item("0.0.0", 0, 0, 50, "", 0, 50)}},
		{"empty item at the end", "", []string{item("0.0", 0, 0, 1000, `,"packing":"xz"`, 0, 1000),
			item("0.1", 1000, 0, 0, "", 1000, 0)}},
		{"items in a packed body", "", []string{item("0.0", 0, 10, 90, `,"packing":"huffman"`, 0, 100),
			item("0.0.0", 10, 0, 10, "", 10, 10)}},
		{"items in an inner", "", []string{in, item("0.0.0", 1000, 0, 500, "", 0, 100, 0, 500)}},
		{"inner in an inner", "", []string{in,
			item("0.0.0", 1100, 0, 50, `,"packing":"new-one","inner":{"at":1500,"size":0}`, 0, 100, 100, 50),
			item("0.0.0.0", 1500, 0, 0, "", 0, 100, 100, 50, 0, 0)}},

		{"root twice", "root comes twice", []string{rootItem}},
		{"item twice", "row 1", []string{item("0.0", 0, 0, 9, "", 0, 9), item("0.0", 9, 0, 9, "", 9, 9)}},
		{"row left out", "row 0", []string{item("0.1", 0, 0, 9, "", 0, 9)}},
		{"no such parent", "before the one", []string{item("0.0.0", 0, 0, 9, "", 0, 9)}},
		{"path without a root", "before the one", []string{item("1", 0, 0, 9, "", 0, 9)}},
		{"in the header", "lie in", []string{item("0.0", 0, 10, 90, "", 0, 100), item("0.0.0", 9, 0, 9, "", 9, 9)}},
		{"in the tail", "lie in", []string{item("0.0", 0, 0, 90, `,"tail":10`, 0, 100),
			item("0.0.0", 85, 0, 9, "", 85, 9)}},
		{"alignment too long", "lie in", []string{item("0.0", 900, 0, 100, `,"alignment":1`, 900, 100)}},
		{"overlap", "begins before", []string{item("0.0", 0, 0, 10, "", 0, 10), item("0.1", 9, 0, 10, "", 9, 10)}},
		{"overlap with alignment", "begins before", []string{item("0.0", 0, 0, 10, `,"alignment":2`, 0, 10),
			item("0.1", 11, 0, 10, "", 11, 10)}},
		{"same begin", "begins where", []string{item("0.0", 5, 0, 0, "", 5, 0), item("0.1", 5, 0, 10, "", 5, 10)}},
		{"in the image and not in the inner", "lie in", []string{in, item("0.0.0", 10, 0, 9, "", 10, 9)}},
		{"beyond the inner", "lie in", []string{in, item("0.0.0", 1000, 0, 501, "", 0, 100, 0, 501)}},

		{"gap before the inner", "inner", []string{
			item("0.0", 0, 0, 9, `,"packing":"xz","inner":{"at":1001,"size":5}`, 0, 9)}},
		{"inner in the image", "inner", []string{item("0.0", 0, 0, 9, `,"packing":"xz","inner":{"at":0,"size":5}`, 0,
			9)}},
		{"largest layout", "", []string{
			item("0.0", 0, 0, 9, `,"packing":"xz","inner":{"at":1000,"size":4294966296}`, 0, 9)}},
		{"layout too large", "ends behind", []string{
			item("0.0", 0, 0, 9, `,"packing":"xz","inner":{"at":1000,"size":4294966297}`, 0, 9)}},
		{"sizes that would overflow", "lie in", []string{item("0.0", 9007199254740991, 9007199254740991,
			9007199254740991,
			`,"tail":9007199254740991,"alignment":9007199254740991`, 0, 9)}},
	})
	for _, change := range [][2]string{
		{`"body":1000`, `"body":999`}, {`"at":0`, `"at":1`}, {`"path":"0"`, `"path":"0.0"`}, {`[{"at":0`, `[{"at":1`},
		{`"body"`, `"packing":"xz","body"`}, {`"body"`, `"alignment":1,"body"`},
		{`"body"`, `"inner":{"at":1000,"size":1},"body"`}, {`"body"`, `"image_ranges":[{"at":0,"size":1}],"body"`},
		{`"body"`, `"continues":` + pointer("image", 0, 9) + `,"body"`},
	} {
		root := strings.Replace(rootItem, change[0], change[1], 1)
		want(t, root, lines(startOf("tree", ""), root, endDone), Options{}, "n", "")
	}
}

func TestPlaces(t *testing.T) {
	in := item("0.0", 0, 10, 90, packed, 0, 100)
	first := `,"packing":"lzma","inner":{"at":1000,"size":10}`
	table := func(path, more string, place ...int) string {
		return itemOf("acpi-table", path, 0, 0, 9, `,"subtype":"aml"`+more, place...)
	}
	checkTrees(t, []treeCase{
		{"other place", "place", []string{item("0.0", 0, 0, 9, "", 1, 9)}},
		{"place with the alignment", "place", []string{item("0.0", 0, 0, 9, `,"alignment":1`, 0, 10)}},
		{"a range too many", "place", []string{item("0.0", 0, 0, 9, "", 0, 1000, 0, 9)}},
		{"a range missing", "place", []string{in, item("0.0.0", 1000, 0, 9, "", 0, 9)}},
		{"another inner", "place", []string{in, item("0.0.0", 1000, 0, 9, "", 0, 99, 0, 9)}},
		{"at of the data file", "place", []string{in, item("0.0.0", 1000, 0, 9, "", 0, 100, 1000, 9)}},
		{"no range", "place", []string{item("0.0", 0, 0, 9, "")}},
		{"same place and type", "same place and", []string{item("0.0", 0, 0, 9, "", 0, 9),
			item("0.0.0", 0, 0, 9, "", 0, 9)}},
		{"same place and one inner", "", []string{item("0.0", 0, 0, 9, `,"packing":"xz"`, 0, 9),
			table("0.0.0", first, 0, 9)}},
		{"an item in the body beside the inner", "lie in",
			[]string{item("0.0", 0, 0, 9, first, 0, 9), table("0.0.0", "", 0, 9)}},
	})
}

func TestFieldsOfItems(t *testing.T) {
	section := func(more string) string { return itemOf("section", "0.0", 0, 4, 96, `,"subtype":"raw"`+more, 0, 100) }
	plain := func(more string) string { return item("0.0", 0, 0, 9, more, 0, 9) }
	other := func(kind, more string) string { return itemOf(kind, "0.0", 0, 0, 9, more, 0, 9) }
	checkTrees(t, []treeCase{
		{"section", "", []string{section(`,"number":255,"guid":"` + guidA + `"`)}},
		{"file without a number", "without number", []string{other("file", `,"subtype":"raw"`)}},
		{"number of another type", "no number", []string{plain(`,"number":1`)}},
		{"number too large", "number", []string{section(`,"number":256`)}},
		{"type without its subtype", "without subtype", []string{other("volume", "")}},
		{"subtype of another type", "no subtype", []string{plain(`,"subtype":"raw"`)}},
		{"subtype that is no name", "subtype", []string{other("volume", `,"subtype":"A b"`)}},
		{"later subtype", "", []string{other("volume", `,"subtype":"ffs9"`)}},
		{"later type", "type", []string{other("volume9", "")}},
		{"later packing", "", []string{plain(`,"packing":"lzma-9"`)}},
		{"packing that is no name", "packing", []string{plain(`,"packing":"LZMA"`)}},
		{"guid of another type", "no guid", []string{plain(`,"guid":"` + guidA + `"`)}},
		{"guid and name", "name too", []string{section(`,"number":2,"name":"a","guid":"` + guidA + `"`)}},
		{"microcode", "", []string{other("amd-microcode", `,"microcode":"0xa210"`)}},
		{"no microcode", "without microcode", []string{other("intel-microcode", "")}},
		{"microcode of another type", "no microcode", []string{plain(`,"microcode":"0x1"`)}},
		{"tail 0", "tail", []string{plain(`,"tail":0`)}},
		{"alignment 0", "alignment", []string{plain(`,"alignment":0`)}},
		{"coverage", "", []string{plain(`,"coverage":{"amount":"full","by":"hash","result":"valid"}`)}},
		{"half a coverage", "result is missing", []string{plain(`,"coverage":{"amount":"full","by":"hash"}`)}},
		{"unknown and own fields", "", []string{plain(`,"later":[],"x-a":{"b":null},"plans":1`)}},
		{"line of an item", "line", []string{plain(`,"line":1`)}},
		{"empty name", "name", []string{plain(`,"name":""`)}},
		{"address", "address", []string{plain(`,"address":"0xFF"`)}},
	})
}

func TestMessagesOfTree(t *testing.T) {
	about := func(p string) string {
		return `{"kind":"message","level":"info","code":"a","text":"b","item":` + p + `}`
	}
	volume := itemOf("volume", "0.0", 0, 0, 9, `,"subtype":"ffs2","guid":"`+guidA+`"`, 0, 9)
	withGUID := func(guid string) string {
		return about(`{"place":[{"at":0,"size":9}],"type":"volume","guid":"` + guid + `","path":"0.7"}`)
	}
	general := `{"kind":"message","level":"info","code":"a","text":"b"}`
	want(t, "general one first", lines(startOf("tree", ""), general, rootItem, endDone), Options{}, "Y", "")
	checkTrees(t, []treeCase{
		{"message", "", []string{volume, about(pointer("volume", 0, 9)), withGUID(guidA)}},
		{"before its item", "exactly", []string{about(pointer("volume", 0, 9)), volume}},
		{"other guid", "exactly", []string{volume, withGUID(guidB)}},
		{"part of an item", "exactly", []string{volume, about(pointer("volume", 0, 8))}},
		{"other type", "exactly", []string{volume, about(pointer("file", 0, 9))}},
		{"module", "module", []string{volume, strings.Replace(general, `"level"`, `"module":1,"level"`, 1)}},
		{"path that is none", "path", []string{volume,
			about(`{"place":[{"at":0,"size":9}],"type":"volume","path":"a"}`)}},
	})
}

// The data of an item at 100 goes on at 500, or the other way round.
func TestJoinedData(t *testing.T) {
	joined := func(path string, at int) string {
		return item(path, at, 10, 40, `,"inner":{"at":1000,"size":80}`, at, 50)
	}
	rest := func(path string, at, of int, more string) string {
		return item(path, at, 0, 30, `,"continues":`+pointer("bios-id", of, 50)+more, at, 30)
	}
	in := func(path string, of int, ranges ...int) string {
		return itemOf("padding", path, 1040, 0, 20, `,"subtype":"zero","image_ranges":`+placeOf(ranges...), of, 50, 40,
			20)
	}
	one, two := joined("0.0", 100), rest("0.1", 500, 100, "")
	other := func(old, new string) string { return strings.Replace(two, old, new, 1) }
	inner := item("0.0", 0, 10, 90, packed, 0, 100)
	checkTrees(t, []treeCase{
		{"joined", "", []string{one, in("0.0.0", 100, 140, 10, 500, 10), two}},
		{"rest first", "", []string{rest("0.0", 100, 500, ""), joined("0.1", 500), in("0.1.0", 500, 100, 10, 540, 10)}},
		{"one range", "", []string{one, in("0.0.0", 100, 140, 10), two}},
		{"no rest", "no item continues", []string{one}},
		{"second rest", "already", []string{one, two, rest("0.2", 600, 100, "")}},
		{"rest of nothing", "isn't there", []string{one, rest("0.1", 500, 101, "")}},
		{"rest of an ordinary item", "no joined data", []string{item("0.0", 100, 10, 40, "", 100, 50), two}},
		{"rest of a packed item", "no joined data",
			[]string{strings.Replace(one, `"inner"`, `"packing":"lzma","inner"`, 1), two}},
		{"other type", "another type", []string{one,
			other(`"path":"0.1","type":"bios-id"`, `"path":"0.1","type":"sound"`)}},
		{"other size", "another size", []string{one,
			item("0.1", 500, 0, 31, `,"continues":`+pointer("bios-id", 100, 50), 500, 31)}},
		{"rest with a header", "more than a body", []string{one,
			other(`"header":0,"body":30`, `"header":1,"body":29`)}},
		{"rest with alignment", "more than a body", []string{one, rest("0.1", 500, 100, `,"alignment":1`)}},
		{"rest with packing", "more than a body", []string{one, rest("0.1", 500, 100, `,"packing":"xz"`)}},
		{"items in a rest", "has items in it", []string{one, two, item("0.1.0", 500, 0, 5, "", 500, 5)}},
		{"no image_ranges", "image_ranges", []string{one, item("0.0.0", 1000, 0, 5, "", 100, 50, 0, 5)}},
		{"image_ranges elsewhere", "image_ranges", []string{item("0.0", 0, 0, 5, `,"image_ranges":`+placeOf(0, 5), 0,
			5)}},
		{"three image_ranges", "3 elements", []string{one, in("0.0.0", 100, 1, 1, 2, 1, 3, 1)}},
		{"other order", "order", []string{one, in("0.0.0", 100, 500, 10, 140, 10)}},
		{"same begin", "order", []string{one, in("0.0.0", 100, 140, 0, 140, 10)}},
		{"ranges overlap", "order", []string{one, in("0.0.0", 100, 140, 10, 149, 10)}},
		{"ranges beyond the image", "beyond", []string{one, in("0.0.0", 100, 140, 10, 995, 10)}},
		{"joined in an inner", "lies in an inner", []string{inner,
			item("0.0.0", 1000, 0, 5, `,"inner":{"at":1500,"size":9}`, 0, 100, 0, 5)}},
		{"rest in an inner", "lies in an inner", []string{inner,
			item("0.0.0", 1000, 0, 5, `,"continues":`+pointer("sound", 0, 5), 0, 100, 0, 5)}},
	})
}
