// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"io"
	"strings"
	"testing"
	"testing/iotest"
)

// The rules about streams don't depend on the content, so these are all findings without a finding.
func TestStreams(t *testing.T) {
	start, end := startOf("findings", ""), endDone
	good := start + "\n" + end + "\n"
	note := `{"kind":"message","level":"info","code":"a","text":"b"}`
	bad := `{"kind":"nonsense"}`
	for _, one := range []struct{ name, input, short, words string }{
		{"empty", "", "", ""},
		{"one", good, "Y", ""},
		{"many", strings.Repeat(good, 5), "YYYYY", ""},
		{"escaped kinds", strings.ReplaceAll(good, "kind", `\u006bind`), "Y", ""},
		{"refused between good ones", good + lines(start, bad, end) + good, "YnY", "line 4"},
		{"value rule in start", lines(`{"kind":"start"}`, end) + good, "nY", "format"},
		{"value rule in end", lines(start, `{"kind":"end","exit":7}`) + good, "nY", "exit"},
		{"a kind that is no text", lines(start, `{"kind":["start"]}`, end) + good, "nY", "kind"},
		{"a kind in another case", lines(start, `{"kind":"End"}`, end) + good, "nY", "kind"},

		{"no end", start + "\n", "n", "ends before"},
		{"no line feed behind end", start + "\n" + end, "n", "line feed"},
		{"half a line", lines(start, note) + `{"kind":"mess`, "n", "line 3"},
		{"start in a stream", lines(start, start, end) + good, "n", "line 2: a stream begins"},
		{"start in a refused stream", lines(start, bad, start, end) + good, "n", "line 3: a stream begins"},
		{"empty line in a stream", lines(start, "", end) + good, "n", "line 2"},
		{"empty line in a refused stream", lines(start, bad, "", end) + good, "n", "line 3"},
		{"space before a line", lines(start, " "+note, end) + good, "n", "line 2"},
		{"space behind a line", lines(start, note+" ", end) + good, "n", "line 2"},
		{"carriage return at the end", lines(start, note+"\r", end), "n", "line 2"},
		{"carriage return in a line", lines(start, `{"kind":`+"\r"+`"end"}`, end), "n", "line 2"},
		{"a line that is a list", lines(start, `["a"]`, end), "n", "line 2"},
		{"other line separators", lines(start, strings.Replace(note, "b", "\u0085\u2028\u2029", 1), end), "Y", ""},

		{"token rule in a line", lines(start, `{"a":NaN}`, end) + good, "nY", "line 2"},
		{"token rule in an end", lines(start, `{"kind":"end","a":1e2}`) + good, "n", "a stream begins"},
		{"token rule in an end before an end", lines(start, `{"kind":"end","kind":"end"}`, end) + good, "nY", "twice"},
		{"token rule in a start in a stream", lines(start, `{"kind":"start","a":-1}`, end) + good, "nY", "line 2"},
		{"no UTF-8", lines(start, "{\"x-a\":\"\xff\"}", end) + good, "nY", "UTF-8"},

		{"first line is empty", "\n" + good, "n", "line 1"},
		{"first line is an end", end + "\n" + good, "n", "line 1"},
		{"first line is no stream", note + "\n" + good, "n", "line 1"},
		{"first line breaks a token rule", `{"kind":"start","a":NaN}` + "\n" + good, "n", "line 1"},
		{"byte order mark", "\ufeff" + good, "n", "line 1"},
		{"only half a line", start, "n", "line 1"},

		{"garbage behind", good + "garbage\n" + good, "Y!", ""},
		{"empty line behind", good + "\n", "Y!", ""},
		{"end behind", good + end + "\n" + good, "Y!", ""},
		{"half a line behind", good + "{", "Y!", ""},
		{"half a start behind", good + start, "Y!", ""},
		{"broken start behind", good + `{"kind":"start","a":01}` + "\n" + end + "\n", "Y!", ""},
		{"garbage behind a refused stream", lines(start, bad, end) + " \n", "n!", ""},
		{"cut off second stream", good + start + "\n", "Yn", "ends before"},
	} {
		want(t, one.name, one.input, Options{}, one.short, one.words)
	}
}

func TestProblemAndEnd(t *testing.T) {
	problem := `{"kind":"problem","text":"a"}`
	stopped := `{"kind":"end","exit":"wrong-file","exit_code":5}`
	bare := `{"kind":"start","format":"utef","version":1,"content":"tree","program":"a","program_version":"b"}`
	note := `{"kind":"message","level":"info","code":"a","text":"b"}`
	findings, run := startOf("findings", ""), startOf("run", "")
	for _, one := range []struct{ name, input, short, words string }{
		{"problem", lines(bare, problem, stopped), "Y", ""},
		{"problem with an image", lines(startOf("tree", ""), problem, stopped), "Y", ""},
		{"problem and done", lines(bare, problem, endDone), "n", "exit is done"},
		{"two problems", lines(bare, problem, problem, stopped), "n", "behind a problem"},
		{"problem before a line", lines(findings, problem, note, stopped), "n", "behind a problem"},
		{"problem behind a line", lines(findings, note, problem, stopped), "n", "directly behind start"},
		{"no image", lines(bare, endDone), "n", "no image"},
		{"stopped tree", lines(startOf("tree", ""), rootItem, stopped), "n", "not finished"},
		{"tree of nothing", lines(startOf("tree", ""), endDone), "n", "neither an item"},
		{"stopped findings", lines(findings, note, stopped), "Y", ""},
		{"run without an image", lines(strings.Replace(bare, "tree", "run", 1), note, endDone), "Y", ""},
		{"kind of another content", lines(findings, rootItem, endDone), "n", "doesn't belong"},
		{"no exit", lines(run, `{"kind":"end"}`), "n", "exit is missing"},
		{"no exit code", lines(run, `{"kind":"end","exit":"done"}`), "n", "exit_code is missing"},
		{"unknown exit", lines(run, `{"kind":"end","exit":"fine","exit_code":0}`), "n", "exit"},
		{"new_image of a run", lines(run, `{"kind":"end","exit":"done","exit_code":0,"new_image":{}}`), "n",
			"new_image"},
	} {
		want(t, one.name, one.input, Options{}, one.short, one.words)
	}
}

func TestStart(t *testing.T) {
	good := startOf("findings", "")
	for _, one := range []struct{ name, old, new, words string }{
		{"skipped fields", `"version"`, `"made_with":null,"x-a":[],"Image":7,"version"`, ""},
		{"other format", `"utef"`, `"UTEF"`, "format"},
		{"version 0", `"version":1`, `"version":0`, "version"},
		{"version 2", `"version":1`, `"version":2`, "version"},
		{"version as text", `"version":1`, `"version":"1"`, "version"},
		{"no version", `"version"`, `"x-version"`, "version"},
		{"other content", `"findings"`, `"finding"`, "content"},
		{"no program", `"program":"Test",`, ``, "program"},
		{"empty program", `"Test"`, `""`, "program"},
		{"null", `"Test"`, `null`, "program"},
		{"hash in capitals", hash0, strings.Repeat("A", 64), "image.sha256"},
		{"image without a size", `,"size":1000`, ``, "size is missing"},
		{"image too large", `1000`, `4294967297`, "image.size"},
		{"largest image", `1000`, `4294967296`, ""},
		{"data in findings", `"image"`, `"data":{},"image"`, "data"},
		{"list in findings", `"image"`, `"list":{"form":"utef"},"image"`, "list"},
		{"plan in findings", `"image"`, `"plan":true,"image"`, "plan"},
		{"line in start", `"image"`, `"line":1,"image"`, "line"},
	} {
		short := "n"
		if one.words == "" {
			short = "Y"
		}
		want(t, one.name, lines(strings.Replace(good, one.old, one.new, 1), endDone), Options{}, short, one.words)
	}
}

func TestImageAndTreeThatAreHeld(t *testing.T) {
	about := `{"kind":"message","level":"info","code":"a","text":"b","item":` + pointer("image", 0, 1000) + `}`
	tree, other := readTree(t, treeOf()), FileID{hash1, 1000}
	finding, empty := lines(startOf("findings", ""), about, endDone), lines(startOf("findings", ""), endDone)
	change := lines(startOf("changes", ""), `{"kind":"change","do":"keep","item":{"guid":"`+guidA+`"}}`,
		`{"kind":"end"}`)
	for _, one := range []struct {
		name, input  string
		o            Options
		short, words string
	}{
		{"nothing to look for", empty, Options{}, "Y", ""},
		{"another image", empty, Options{Image: &other}, "n", "another image"},
		{"finding that is only read", finding, Options{}, "Y", ""},
		{"finding without a tree", finding, Options{Image: &image0}, "Y", ""},
		{"finding without the image", finding, Options{Tree: tree}, "n", "image is not held"},
		{"finding with both", finding, Options{Image: &image0, Tree: tree}, "Y", ""},
		{"change without both", change, Options{}, "Y", ""},
		{"change without a tree", change, Options{Image: &image0}, "Y", ""},
		{"change without the image", change, Options{Tree: tree}, "Y", ""},
		{"change with both", change, Options{Image: &image0, Tree: tree}, "n", "0 items fit"},
		{"tree of another image", treeOf(), Options{Image: &other}, "n", "another image"},
		{"tree without the image", treeOf(), Options{}, "Y", ""},
	} {
		want(t, one.name, one.input, one.o, one.short, one.words)
	}
}

// What is read must not depend on how the bytes arrive, and a fault of the input is none of the stream.
func TestTransport(t *testing.T) {
	input := example(t, "tree.utef") + "\n"
	o := exampleOptions(t)
	for _, r := range []io.Reader{iotest.OneByteReader(strings.NewReader(input)),
		iotest.DataErrReader(strings.NewReader(input))} {
		if short, reasons := say(t, r, o); short != "Y!" {
			t.Error(short, reasons)
		}
	}
	broken := errors.New("broken")
	r := NewReader(io.MultiReader(strings.NewReader(input[:500]), iotest.ErrReader(broken)), Options{})
	if _, err := r.Next(); !errors.Is(err, broken) {
		t.Error(err)
	}
}
