// SPDX-License-Identifier: BSD-2-Clause

package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestCommand(t *testing.T) {
	example := func(name string) string { return filepath.Join("..", "..", "..", "examples", filepath.FromSlash(name)) }
	tree, folder := example("tree.utef"), t.TempDir()
	write := func(name, content string) string {
		name = filepath.Join(folder, name)
		if err := os.WriteFile(name, []byte(content), 0o600); err != nil {
			t.Fatal(err)
		}
		return name
	}
	good, err := os.ReadFile(example("findings.utef"))
	if err != nil {
		t.Fatal(err)
	}
	image := write("image", "x")
	behind := write("behind", string(good)+"\n")
	two := write("two", string(good)+string(good))
	many := write("many", strings.Join([]string{two, "missing", example("no_image.utef"), behind}, "\n"))
	const finding = `{"accepted":true,"content":"findings"}` + "\n"
	const refused = `{"accepted":false,`
	for _, one := range []struct {
		words string
		code  int
		out   string // What comes out, or how it begins if it doesn't end with a line feed
	}{
		{tree, 0, `{"accepted":true,"content":"tree","items":17}` + "\n"},
		{example("no_image.utef"), 0, `{"accepted":true,"content":"tree","items":0}` + "\n"},
		{write("empty", ""), 0, ""},
		{two, 0, finding + finding},
		{behind, 0, finding + `{"behind":"line 6: the line is not one JSON object`},
		{"--tree " + tree + " " + example("findings.utef"), 0,
			`{"accepted":true,"content":"findings","found":[{"line":2,"items":["0.0.0.0.0.0.0"]},{"line":3,` +
				`"items":["0.0.0.0.0.0.0.1"]}]}` + "\n"},
		{"--tree " + tree + " --no-image " + example("changes.utef"), 0,
			`{"accepted":true,"content":"changes"}` + "\n"},
		{"--tree " + tree + " --no-image " + example("findings.utef"), 1, refused},
		{"--image " + image + " " + example("findings.utef"), 1, refused},
		{"--data missing " + tree, 1, refused},
		{example("refused/no_start.utef"), 1, refused},
		{"--many " + many, 0, finding + finding + "\n\n" + `{"accepted":true,"content":"tree","items":0}` + "\n\n" +
			finding + `{"behind":`},
		{"--many " + example("newer.utef") + "x", 2, ""},
		{"--image " + image + " --tree " + tree + " " + tree, 2, ""},
		{"--image " + image + " --no-image " + tree, 2, ""},
		{"--image missing " + tree, 2, ""},
		{"--list missing " + tree, 2, ""},
		{"--tree " + example("findings.utef") + " " + tree, 2, ""},
		{"--tree " + example("newer.utef") + " " + tree, 2, ""},
		{"missing", 2, ""},
		{folder, 2, ""},
		{tree + " " + tree, 2, ""},
		{"--later " + tree, 2, ""},
		{"", 2, ""},
	} {
		var out, errs strings.Builder
		code := run(strings.Fields(one.words), &out, &errs)
		is := out.String()
		if one.out != "" && !strings.HasSuffix(one.out, "}\n") {
			is = is[:min(len(is), len(one.out))]
		}
		if code != one.code || is != one.out {
			t.Errorf("%s: %d, %q, %q", one.words, code, out.String(), errs.String())
		}
	}
}
