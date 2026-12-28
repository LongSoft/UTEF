// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"fmt"
	"slices"
	"strings"
	"testing"
)

func changesOf(more ...string) string {
	all := append([]string{startOf("changes", "")}, more...)
	return lines(append(all, `{"kind":"end"}`)...)
}

func changeOf(do, item, more string) string {
	return fmt.Sprintf(`{"kind":"change","do":"%s","item":%s%s}`, do, item, more)
}

const aFileItem = `{"guid":"` + guidA + `"}`

func TestFieldsOfChanges(t *testing.T) {
	section := `{"guid":"` + guidA + `","number":16}`
	placed := `{"place":[{"at":0,"size":9}],"type":"section"}`
	patches := `,"patches":[{"offset":0,"write":"4."}]`
	sum := `,"sha256":"` + hash0 + `"`
	for _, one := range []struct{ line, words string }{
		{changeOf("replace", aFileItem, `,"bytes":"00"`), ""},
		{changeOf("replace", aFileItem, `,"part":"body","file":"a","size":4294967296`+sum), ""},
		{changeOf("insert", aFileItem, `,"position":"into","file":"a"`+sum), ""},
		{changeOf("remove", placed, `,"x-why":null`), ""},
		{changeOf("keep", `{"volume":"`+guidA+`","which":"all","x-a":1}`, ""), ""},
		{changeOf("keep", `{"region":"bios","which":"2/3"}`, ""), ""},
		{changeOf("keep", `{"microcode":"0x906ea"}`, ""), ""},
		{changeOf("patch", section, `,"patches":[{"find":"0.","write":"00","x-a":[]},{"offset":7,"write":".."}]`), ""},
		{changeOf("patch", placed, patches), ""},

		{changeOf("compress", aFileItem, ""), "do"},
		{changeOf("replace", aFileItem, ""), "either file or bytes"},
		{changeOf("replace", aFileItem, `,"file":"a","bytes":"00"`), "either file or bytes"},
		{changeOf("replace", aFileItem, `,"bytes":""`), "bytes"},
		{changeOf("replace", aFileItem, `,"bytes":"0A"`), "bytes"},
		{changeOf("replace", aFileItem, `,"bytes":"00"`+sum), "sha256"},
		{changeOf("replace", aFileItem, `,"bytes":"00","size":1`), "size"},
		{changeOf("replace", aFileItem, `,"file":"a","size":4294967297`), "size"},
		{changeOf("replace", aFileItem, `,"file":"a","part":"header"`), "part"},
		{changeOf("replace", aFileItem, `,"file":"a","position":"into"`), "position"},
		{changeOf("insert", aFileItem, `,"file":"a"`), "position is missing"},
		{changeOf("insert", aFileItem, `,"file":"a","position":"into","part":"body"`), "part"},
		{changeOf("insert", aFileItem, `,"file":"a","place":"into"`), "place"},
		{changeOf("remove", aFileItem, `,"file":"a"`), "file"},
		{changeOf("remove", aFileItem, patches), "patches"},
		{changeOf("remove", aFileItem, `,"line":1`), "line"},
		{changeOf("remove", aFileItem, `,"item_":1`), "unknown"},

		{changeOf("keep", `{}`, ""), "six forms"},
		{changeOf("keep", `{"path":"0.0"}`, ""), "six forms"},
		{changeOf("keep", `{"number":16}`, ""), "six forms"},
		{changeOf("keep", `"0.0"`, ""), "six forms"},
		{changeOf("keep", `{"guid":"`+guidA+`","region":"bios"}`, ""), "unknown"},
		{changeOf("keep", `{"guid":"`+guidA+`","volume":"`+guidA+`"}`, ""), "unknown"},
		{changeOf("keep", `{"guid":"`+guidA+`","path":"0.0"}`, ""), "unknown"},
		{changeOf("keep", `{"guid":"`+guidA+`","section":16}`, ""), "unknown"},
		{changeOf("keep", `{"volume":"`+guidA+`","number":16}`, ""), "unknown"},
		{changeOf("keep", `{"region":"unknown"}`, ""), "region"},
		{changeOf("keep", `{"region":"BIOS"}`, ""), "region"},
		{changeOf("keep", `{"microcode":"0x0906ea"}`, ""), "microcode"},
		{changeOf("keep", `{"region":"bios","which":"3/2"}`, ""), "which"},
		{changeOf("keep", `{"region":"bios","which":{"number":1,"of":2}}`, ""), "which"},
		{changeOf("keep", `{"place":[{"at":0,"size":9}],"type":"file","which":"all"}`, ""), "unknown"},
		{changeOf("keep", `{"place":[{"at":0,"size":9}]}`, ""), "type is missing"},
		{changeOf("keep", `{"place":[{"at":0,"size":9}],"type":"kind-of-file"}`, ""), "type"},
		{changeOf("keep", `{"region":"kind-of-bios"}`, ""), "region"},
		{changeOf("keep", `{"place":[{"at":0,"size":9,"end":9}],"type":"file"}`, ""), "unknown"},
		{changeOf("keep", `{"place":[{"at":992,"size":9}],"type":"file"}`, ""), "beyond the image"},

		{changeOf("patch", section, ""), "patches is missing"},
		{changeOf("patch", section, `,"patches":[]`), "empty"},
		{changeOf("patch", aFileItem, patches), "number"},
		{changeOf("patch", `{"region":"bios"}`, patches), "number"},
		{changeOf("patch", strings.Replace(placed, "section", "file", 1), patches), "section"},
		{changeOf("patch", section, `,"patches":[{"write":"00"}]`), "either find or offset"},
		{changeOf("patch", section, `,"patches":[{"write":"00","find":"00","offset":0}]`), "either find or offset"},
		{changeOf("patch", section, `,"patches":[{"offset":0}]`), "write is missing"},
		{changeOf("patch", section, `,"patches":[{"offset":0,"write":""}]`), "write"},
		{changeOf("patch", section, `,"patches":[{"find":"0","write":"00"}]`), "find"},
		{changeOf("patch", section, `,"patches":[{"at":0,"write":"00"}]`), "unknown"},
	} {
		short := "n"
		if one.words == "" {
			short = "Y"
		}
		want(t, one.line, changesOf(one.line), Options{}, short, one.words)
	}
}

func TestStartAndEndOfChanges(t *testing.T) {
	bare := `{"kind":"start","format":"utef","version":1,"content":"changes"`
	keep := changeOf("keep", aFileItem, "")
	placed := changeOf("keep", pointer("file", 0, 9), "")
	for _, one := range []struct{ start, line, end, words string }{
		{bare + `}`, keep, `{"kind":"end"}`, ""},
		{bare + `,"x-a":1}`, keep, `{"kind":"end","x-b":null}`, ""},
		{bare + `,"program":"a"}`, keep, `{"kind":"end"}`, "program"},
		{bare + `,"program_version":"a"}`, keep, `{"kind":"end"}`, "program"},
		{bare + `,"later":"a"}`, keep, `{"kind":"end"}`, "unknown"},
		{bare + `}`, placed, `{"kind":"end"}`, "no image"},
		{bare + `}`, keep, endDone, "not even done"},
		{bare + `}`, keep, `{"kind":"end","exit":"done"}`, "not even done"},
		{bare + `}`, keep, `{"kind":"end","exit":"wrong-file"}`, "not finished"},
		{bare + `}`, keep, `{"kind":"end","exit_code":0}`, "without exit"},
		{bare + `}`, keep, `{"kind":"end","later":0}`, "unknown"},
		{bare + `}`, `{"kind":"problem","text":"a"}`, `{"kind":"end","exit":"wrong-file"}`, "not finished"},
		{bare + `}`, `{"kind":"problem","text":"a"}`, `{"kind":"end"}`, "not finished"},
		{bare + `}`, `{"kind":"message","level":"info","code":"a","text":"b"}`, `{"kind":"end"}`, "doesn't belong"},
	} {
		short := "n"
		if one.words == "" {
			short = "Y"
		}
		want(t, one.start+one.line+one.end, lines(one.start, one.line, one.end), Options{}, short, one.words)
	}
}

func TestFileNames(t *testing.T) {
	good := []string{"a", "a/b c/d.ffs", ".a", "..a", "a..b", " a", "x.NUL", "NULL", "COM0", "COM10", "com\u2074",
		"a\u00a0",
		"\u00e9", "e\u0301", "a\u200bb", strings.Repeat("a", 255),
		strings.Repeat(strings.Repeat("a", 127)+"/", 31) + "a"}
	bad := []string{"/a", "a/", "a//b", ".", "..", "a/../b", "./a", "a.", "a ", "a /b", "...", ". .", " ", "a\\b",
		"c:a", "a\x00",
		"a\nb", "a\x7f", "a\u0085", "a\u009f", "NUL", "nul", "NUL.a.b", "nul .txt", "Con", "a/prn.x", "aux", "conin$",
		"CONOUT$",
		"clock$.x", "com1", "LPT9.b", "com\u00b9", "LPT\u00b3.a", strings.Repeat("a", 256),
		strings.Repeat("\u00e9", 128),
		strings.Repeat("a/", 2048) + "a"}
	test := func(name string, o Options) (string, []string) {
		quoted := `"`
		for _, r := range name {
			quoted += string(utf16Escape(r))
		}
		input := changesOf(changeOf("replace", aFileItem, `,"file":`+quoted+`"`))
		return say(t, strings.NewReader(input), o)
	}
	for _, name := range good {
		if short, reasons := test(name, Options{}); short != "Y" {
			t.Errorf("%q: %q", name, reasons)
		}
	}
	for _, name := range bad {
		if short, _ := test(name, Options{}); short != "n" {
			t.Errorf("%q is taken", name)
		}
	}
	if short, reasons := test("a", Options{IsPipe: true}); short != "n" || !strings.Contains(reasons[0], "pipe") {
		t.Error("a name of a stream from a pipe is taken", reasons)
	}
}

// utf16Escape writes a character of the basic plane as an escape, so that each can be in a line.
func utf16Escape(r rune) []byte { return []byte(fmt.Sprintf(`\u%04x`, r)) }

// The tree has two files with the same GUID, sections in and below them, and two updates of an AMD processor.
func pickTree(t *testing.T) (*Tree, Options) {
	file := func(path string, at, size int, guid string) string {
		return itemOf("file", path, at, 0, size, `,"subtype":"raw","number":1,"guid":"`+guid+`"`, at, size)
	}
	section := func(path string, at, size, number int, more string) string {
		return itemOf("section", path, at, 0, size, fmt.Sprintf(`,"subtype":"raw","number":%d%s`, number, more), at,
			size)
	}
	own := func(guid string) string { return `,"guid":"` + guid + `"` }
	microcode := func(path string, at int, kind, id string) string {
		return itemOf(kind, path, at, 0, 10, `,"microcode":"`+id+`"`, at, 10)
	}
	tree := readTree(t, treeOf(
		file("0.0", 0, 100, guidA),
		file("0.1", 100, 100, guidA),
		section("0.1.0", 100, 50, 16, ""), // Its line comes before that of 0.0.0
		section("0.0.0", 0, 50, 2, ""),
		file("0.0.0.0", 0, 20, guidB),
		section("0.0.0.0.0", 0, 10, 16, ""),
		section("0.0.0.1", 20, 20, 16, ""),
		section("0.0.1", 50, 10, 24, own(guidB)),
		section("0.0.2", 60, 10, 24, own(guidA)),
		section("0.0.3", 70, 10, 16, own(guidC)),
		itemOf("volume", "0.2", 200, 0, 10, `,"subtype":"ffs2"`+own(guidA), 200, 10),
		itemOf("region", "0.3", 210, 0, 10, `,"subtype":"bios"`, 210, 10),
		itemOf("region", "0.4", 220, 0, 10, `,"subtype":"later"`, 220, 10),
		microcode("0.5", 230, "amd-microcode", "0xa210"),
		microcode("0.6", 240, "intel-microcode", "0xa210"),
	))
	return tree, Options{Image: &image0, Tree: tree}
}

func TestItemsOfChanges(t *testing.T) {
	tree, o := pickTree(t)
	section := func(guid string, number int, more string) string {
		return fmt.Sprintf(`{"guid":"%s","number":%d%s}`, guid, number, more)
	}
	all := `,"which":"all"`
	patch := `,"patches":[{"offset":0,"write":"00"}]`
	for _, one := range []struct{ do, item, paths string }{ // Without paths the change is refused
		{"keep", `{"guid":"` + guidA + `"}`, ""},
		{"keep", `{"guid":"` + guidA + `","which":"all"}`, "0.0 0.1"},
		{"keep", `{"guid":"` + guidA + `","which":"2/2"}`, "0.1"},
		{"keep", `{"guid":"` + guidA + `","which":"1/3"}`, ""},
		{"keep", `{"guid":"` + guidB + `"}`, "0.0.0.0"},
		{"keep", `{"guid":"` + guidC + `"}`, ""},
		{"keep", `{"guid":"` + guidC + `","which":"all"}`, ""},
		{"keep", section(guidA, 16, all), "0.0.0.1 0.0.3 0.1.0"},
		{"keep", section(guidA, 16, `,"which":"1/3"`), "0.0.0.1"},
		{"keep", section(guidB, 16, ""), "0.0.0.0.0"},
		{"keep", section(guidC, 16, ""), ""},
		{"keep", section(guidA, 24, all), "0.0.1 0.0.2"},
		{"keep", section(guidB, 24, ""), "0.0.1"},
		{"keep", `{"volume":"` + guidA + `"}`, "0.2"},
		{"keep", `{"volume":"` + guidB + `"}`, ""},
		{"keep", `{"region":"bios"}`, "0.3"},
		{"keep", `{"region":"me"}`, ""},
		{"keep", `{"microcode":"0xa20f10"}`, "0.5"},
		{"keep", `{"microcode":"0xa210"}`, ""},
		{"keep", `{"microcode":"0xa210","which":"2/2"}`, "0.6"},
		{"keep", pointer("file", 0, 100), "0.0"},
		{"keep", pointer("file", 0, 99), ""},
		{"patch", section(guidA, 16, ""), "0.0.0.1 0.0.3 0.1.0"},
		{"patch", section(guidC, 16, ""), "nothing"},
		{"patch", section(guidC, 16, all), ""},
		{"patch", section(guidA, 16, `,"which":"3/3"`), "0.1.0"},
		{"patch", pointer("section", 0, 50), "0.0.0"},
		{"patch", pointer("section", 0, 51), ""},
	} {
		more := ""
		if one.do == "patch" {
			more = patch
		}
		result, err := NewReader(strings.NewReader(changesOf(changeOf(one.do, one.item, more))), o).Next()
		if err != nil {
			t.Fatal(err)
		}
		if one.paths == "" {
			if result.Refused == nil {
				t.Errorf("%s is taken", one.item)
			}
			continue
		}
		if result.Refused != nil || len(result.Found) != 1 || result.Found[0].Line != 2 {
			t.Errorf("%s: %v", one.item, result)
			continue
		}
		var paths []string
		for _, i := range result.Found[0].Items {
			paths = append(paths, tree.Items[i].Path)
		}
		if got := strings.Join(paths, " "); got != strings.TrimPrefix(one.paths, "nothing") {
			t.Errorf("%s is %s and not %s", one.item, got, one.paths)
		}
	}
}

// foundBy returns the paths that a list with this one change finds, or why it is refused.
func foundBy(t *testing.T, tree *Tree, change string) (paths string, refused error) {
	t.Helper()
	o := Options{Image: &image0, Tree: tree}
	result, err := NewReader(strings.NewReader(changesOf(change)), o).Next()
	if err != nil {
		t.Fatal(err)
	}
	if result.Refused != nil {
		return "", result.Refused
	}
	var all []string
	for _, i := range result.Found[0].Items {
		all = append(all, tree.Items[i].Path)
	}
	return strings.Join(all, " "), nil
}

// An item of an unknown type that could be what a change names, or that could hide it, makes each change unclear that
// names no place.
func TestUnclearItems(t *testing.T) {
	const patch = `,"patches":[{"offset":0,"write":"00"}]`
	own := func(kind, path string, size int, more string) string {
		return itemOf(kind, path, 300, 0, size, more, 300, size)
	}
	thing := func(more string) string { return own("kind-of-thing", "0.4", 100, more) }
	file := func(path string, size int) string {
		return own("file", path, size, `,"subtype":"raw","number":2,"guid":"`+guidC+`"`)
	}
	section := func(path string, size int) string { return own("section", path, size, `,"subtype":"raw","number":16`) }
	padding := func(path string, size int) string { return own("padding", path, size, `,"subtype":"data"`) }
	for _, one := range []struct {
		name    string
		isClear bool
		items   []string
	}{
		{"nothing of it", true, []string{thing("")}},
		{"other fields", true, []string{
			thing(`,"subtype":"raw","name":"a","text":"b","address":"0x1","packing":"xz"`)}},
		{"number", false, []string{thing(`,"number":16`)}},
		{"number 0", false, []string{thing(`,"number":0`)}},
		{"guid", false, []string{thing(`,"guid":"` + guidC + `"`)}},
		{"microcode", false, []string{thing(`,"microcode":"0x2"`)}},
		{"section in it", false, []string{thing(""), section("0.4.0", 50)}},
		{"section deep in it", false, []string{thing(""), padding("0.4.0", 50), section("0.4.0.0", 40)}},
		{"section in a section in it", false, []string{thing(""), section("0.4.0", 50), section("0.4.0.0", 40)}},
		{"section in its unpacked data", false, []string{thing(`,"packing":"xz","inner":{"at":1000,"size":9}`),
			itemOf("section", "0.4.0", 1000, 0, 9, `,"subtype":"raw","number":16`, 300, 100, 0, 9)}},
		{"section in it, and both in a file", false, []string{file("0.4", 100), own("kind-of-thing", "0.4.0", 90, ""),
			section("0.4.0.0", 80)}},
		{"file in it", true, []string{thing(""), file("0.4.0", 90)}},
		{"file with a section in it", true, []string{thing(""), file("0.4.0", 90), section("0.4.0.0", 80)}},
		{"file deep in it", true, []string{thing(""), own("kind-of-other", "0.4.0", 90, ""), file("0.4.0.0", 80),
			padding("0.4.0.0.0", 70), section("0.4.0.0.0.0", 60)}},
		{"file with a section in it, and another section", false, []string{thing(""), file("0.4.0", 40),
			section("0.4.0.0", 30), itemOf("section", "0.4.1", 340, 0, 9, `,"subtype":"raw","number":16`, 340, 9)}},
		{"in a section", true, []string{section("0.4", 100), own("kind-of-thing", "0.4.0", 90, "")}},
		{"a known type with a section in it", true, []string{padding("0.4", 100), section("0.4.0", 90)}},
	} {
		tree := readTree(t, treeOf(append([]string{
			itemOf("file", "0.0", 0, 0, 100, `,"subtype":"raw","number":1,"guid":"`+guidA+`"`, 0, 100),
			itemOf("section", "0.0.0", 0, 0, 50, `,"subtype":"raw","number":16`, 0, 50),
			itemOf("volume", "0.1", 200, 0, 10, `,"subtype":"ffs2","guid":"`+guidB+`"`, 200, 10),
			itemOf("region", "0.2", 210, 0, 10, `,"subtype":"bios"`, 210, 10),
			itemOf("intel-microcode", "0.3", 220, 0, 10, `,"microcode":"0x1"`, 220, 10),
		}, one.items...)...))
		for _, change := range []struct{ line, path string }{
			{changeOf("keep", `{"guid":"`+guidA+`"}`, ""), "0.0"},
			{changeOf("keep", `{"guid":"`+guidA+`","number":16}`, ""), "0.0.0"},
			{changeOf("keep", `{"volume":"`+guidB+`"}`, ""), "0.1"},
			{changeOf("keep", `{"region":"bios","which":"1/1"}`, ""), "0.2"},
			{changeOf("keep", `{"microcode":"0x1","which":"all"}`, ""), "0.3"},
			{changeOf("patch", `{"guid":"`+guidA+`","number":16}`, patch), "0.0.0"},
			{changeOf("patch", `{"guid":"`+guidB+`","number":16}`, patch), ""}, // It can fit nothing, if that is sure
		} {
			path, refused := foundBy(t, tree, change.line)
			if one.isClear && (refused != nil || path != change.path) {
				t.Errorf("%s: %s is %q: %v", one.name, change.line, path, refused)
			} else if !one.isClear && (refused == nil || !strings.Contains(refused.Error(), "doesn't know")) {
				t.Errorf("%s: %s is %q: %v", one.name, change.line, path, refused)
			}
		}
		for _, line := range []string{changeOf("keep", pointer("section", 0, 50), ""),
			changeOf("patch", pointer("section", 0, 50), patch)} {
			if path, refused := foundBy(t, tree, line); path != "0.0.0" {
				t.Errorf("%s: %s is %q: %v", one.name, line, path, refused)
			}
		}
		if path, refused := foundBy(t, tree, changeOf("keep", pointer("kind-of-thing", 300, 100), "")); refused == nil {
			t.Errorf("%s: an unknown type in changes is %q", one.name, path)
		}
	}
}

// A type that a later schema has is found as what the schema says, and only by the fields that the item has.
func TestKindsOfItems(t *testing.T) {
	learn(t, itemType{name: "kind-of-file", isFile: true})
	learn(t, itemType{name: "kind-of-section", isSection: true})
	learn(t, itemType{name: "kind-of-volume", isVolume: true})
	learn(t, itemType{name: "kind-of-microcode", isMicrocode: true})
	learn(t, itemType{name: "kind-of-thing"})
	own := func(kind, path string, at, size int, more string) string {
		return itemOf(kind, path, at, 0, size, more, at, size)
	}
	guid := func(guid string) string { return `,"guid":"` + guid + `"` }
	tree := readTree(t, treeOf(
		own("kind-of-file", "0.0", 0, 100, guid(guidA)),
		own("section", "0.0.0", 0, 50, `,"subtype":"raw","number":16`),
		own("kind-of-section", "0.0.1", 50, 10, `,"number":17`),
		own("kind-of-section", "0.0.2", 60, 10, ""),
		own("kind-of-section", "0.0.3", 70, 10, `,"number":24`+guid(guidC)),
		own("kind-of-volume", "0.1", 100, 10, guid(guidA)),
		own("kind-of-volume", "0.2", 110, 10, ""),
		own("kind-of-microcode", "0.3", 120, 10, `,"microcode":"0xa210"`),
		own("kind-of-microcode", "0.4", 130, 10, ""),
		own("kind-of-thing", "0.5", 140, 60, `,"number":16,"microcode":"0xa210"`+guid(guidA)),
		own("kind-of-file", "0.5.0", 140, 50, guid(guidB)),
		own("kind-of-thing", "0.5.0.0", 140, 40, ""),
		own("section", "0.5.0.0.0", 140, 30, `,"subtype":"raw","number":16`),
	))
	patch := `,"patches":[{"offset":0,"write":"00"}]`
	for _, one := range []struct{ line, paths, words string }{
		{changeOf("keep", `{"guid":"`+guidA+`"}`, ""), "0.0", ""},
		{changeOf("keep", `{"guid":"`+guidA+`","number":16}`, ""), "0.0.0", ""},
		{changeOf("keep", `{"guid":"`+guidA+`","number":17}`, ""), "0.0.1", ""},
		{changeOf("keep", `{"guid":"`+guidA+`","number":0}`, ""), "", "0 items fit"},
		{changeOf("keep", `{"guid":"`+guidC+`","number":24}`, ""), "0.0.3", ""},
		{changeOf("keep", `{"guid":"`+guidB+`","number":16}`, ""), "0.5.0.0.0", ""},
		{changeOf("keep", `{"volume":"`+guidA+`"}`, ""), "0.1", ""},
		{changeOf("keep", `{"microcode":"0xa210"}`, ""), "0.3", ""},
		{changeOf("keep", `{"microcode":"0xa20f10"}`, ""), "", "0 items fit"},
		{changeOf("keep", pointer("kind-of-thing", 140, 60), ""), "0.5", ""},
		{changeOf("patch", pointer("kind-of-section", 50, 10), patch), "0.0.1", ""},
		{changeOf("patch", pointer("kind-of-file", 0, 100), patch), "", "only a section"},
	} {
		paths, refused := foundBy(t, tree, one.line)
		if paths != one.paths || (refused == nil) != (one.words == "") ||
			refused != nil && !strings.Contains(refused.Error(), one.words) {
			t.Errorf("%s is %q: %v", one.line, paths, refused)
		}
	}
}

func TestLongID(t *testing.T) {
	for short, long := range map[uint64]uint64{0xa210: 0xa20f10, 0: 0xf00, 0xffffffffffffff: 0xffffffffffff0fff} {
		if got, ok := longID(short); !ok || got != long {
			t.Errorf("%x is %x", short, got)
		}
	}
	if _, ok := longID(1 << 56); ok {
		t.Error("an ID has a long form that is too large")
	}
}

func TestFound(t *testing.T) {
	_, o := pickTree(t)
	one, two := pointer("file", 0, 100), pointer("sound", 105, 5)
	input := lines(startOf("outcome", `,"list":{"form":"text"}`),
		`{"kind":"note","text":"a"}`,
		`{"kind":"note","text":"a","item":`+one+`,"items":[`+two+`]}`,
		`{"kind":"remark","level":"info","text":"a","risk":1,"items":[`+two+`,`+one+`]}`,
		`{"kind":"question","risk":"recovery","allowed":true,"text":"a","items":[{"text":"b"},{"item":`+two+
			`},{"item":`+one+`}]}`,
		`{"kind":"question","risk":"recovery","allowed":true,"text":"a","items":[{"text":"b"}],"item":`+one+`}`,
		`{"kind":"refusal","reason":"container","tried":{"item":`+one+`}}`,
		`{"kind":"log","result":"moved","text":"a","causes":[`+one+`]}`,
		`{"kind":"resolved","line":2,"items":[`+one+`,`+one+`]}`,
		`{"kind":"end","exit":"wrong-file","exit_code":1}`)
	result, err := NewReader(strings.NewReader(input), o).Next()
	if err != nil || result.Refused != nil {
		t.Fatal(err, result)
	}
	should := []Found{{3, []int{1}}, {4, []int{3, 1}}, {5, []int{3, 1}}, {9, []int{1, 1}}}
	if !slices.EqualFunc(result.Found, should, func(a, b Found) bool {
		return a.Line == b.Line && slices.Equal(a.Items, b.Items)
	}) {
		t.Error(result.Found)
	}
}
