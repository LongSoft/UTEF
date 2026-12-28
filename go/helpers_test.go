// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

const (
	hash0 = "0000000000000000000000000000000000000000000000000000000000000000"
	hash1 = "1111111111111111111111111111111111111111111111111111111111111111"
	guidA = "AAAAAAAA-0000-0000-0000-000000000000"
	guidB = "BBBBBBBB-0000-0000-0000-000000000000"
	guidC = "CCCCCCCC-0000-0000-0000-000000000000"

	endDone = `{"kind":"end","exit":"done","exit_code":0}`
)

var image0 = FileID{hash0, 1000}

// startOf is the first line of a stream about an image of 1000 bytes, with more fields at its end.
func startOf(content, more string) string {
	return fmt.Sprintf(`{"kind":"start","format":"utef","version":1,"content":"%s",`+
		`"program":"Test","program_version":"1",`+
		`"image":{"sha256":"%s","size":1000}%s}`, content, hash0, more)
}

func lines(all ...string) string { return strings.Join(all, "\n") + "\n" }

// treeOf is a tree with a root of the whole image and these lines.
func treeOf(more ...string) string {
	all := append([]string{startOf("tree", ""), rootItem}, more...)
	return lines(append(all, endDone)...)
}

const rootItem = `{"kind":"item","path":"0","type":"image","subtype":"uefi","at":0,"header":0,"body":1000,` +
	`"place":[{"at":0,"size":1000}]}`

// item is a line of the type bios-id, which has no further fields. The place is a list of pairs of at and size.
func item(path string, at, header, body int, more string, place ...int) string {
	return itemOf("bios-id", path, at, header, body, more, place...)
}

func itemOf(kind, path string, at, header, body int, more string, place ...int) string {
	return fmt.Sprintf(`{"kind":"item","path":"%s","type":"%s","at":%d,"header":%d,"body":%d,"place":%s%s}`,
		path, kind, at, header, body, placeOf(place...), more)
}

func placeOf(pairs ...int) string {
	var ranges []string
	for i := 0; i < len(pairs); i += 2 {
		ranges = append(ranges, fmt.Sprintf(`{"at":%d,"size":%d}`, pairs[i], pairs[i+1]))
	}
	return "[" + strings.Join(ranges, ",") + "]"
}

func pointer(kind string, place ...int) string {
	return fmt.Sprintf(`{"place":%s,"type":"%s"}`, placeOf(place...), kind)
}

// say reads an input and writes what comes out in short: a letter for each stream, Y or n, and ! for what was not read.
func say(t testing.TB, input io.Reader, o Options) (short string, reasons []string) {
	t.Helper()
	r := NewReader(input, o)
	for {
		result, err := r.Next()
		if err == io.EOF {
			break
		}
		if err != nil {
			t.Fatal(err)
		}
		if result.Refused == nil {
			short += "Y"
		} else {
			short += "n"
			reasons = append(reasons, result.Refused.Error())
		}
	}
	if r.Behind() != nil {
		short += "!"
	}
	return short, reasons
}

// want fails if something else comes out, or if no reason has the given words.
func want(t *testing.T, name, input string, o Options, short, words string) {
	t.Helper()
	got, reasons := say(t, strings.NewReader(input), o)
	if got != short {
		t.Errorf("%s: %q and not %q, reasons %q", name, got, short, reasons)
	} else if !strings.Contains(strings.Join(reasons, "\n"), words) {
		t.Errorf("%s: no reason has %q: %q", name, words, reasons)
	}
}

// learn gives the reader a type that version 1 didn't begin with, as a later schema does.
func learn(t *testing.T, kind itemType) {
	t.Helper()
	if itemTypes[kind.name] != nil {
		t.Fatal("the reader knows the type", kind.name)
	}
	itemTypes[kind.name] = &kind
	t.Cleanup(func() { delete(itemTypes, kind.name) })
}

func readTree(t testing.TB, input string) *Tree {
	t.Helper()
	result, err := NewReader(strings.NewReader(input), Options{}).Next()
	if err != nil || result.Refused != nil {
		t.Fatal(err, result)
	}
	return result.Tree
}

func example(t testing.TB, name string) string {
	t.Helper()
	b, err := os.ReadFile(filepath.Join("..", "examples", filepath.FromSlash(name)))
	if err != nil {
		t.Fatal(err)
	}
	return string(b)
}

// exampleOptions are those of a reader that holds the image and the tree of the examples.
func exampleOptions(t testing.TB) Options {
	t.Helper()
	data := filepath.Join("..", "examples", "tree.utef.data")
	result, err := NewReader(strings.NewReader(example(t, "tree.utef")), Options{DataFile: data}).Next()
	if err != nil || result.Refused != nil || !result.HasData {
		t.Fatal(err, result)
	}
	return Options{Image: result.Image, Tree: result.Tree, DataFile: data}
}
