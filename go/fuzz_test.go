// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"io"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// FuzzRead checks what holds for any input: there is no panic, the end comes, and nothing is accepted that contradicts
// itself.
func FuzzRead(f *testing.F) {
	for _, pattern := range []string{"*.utef", "refused/*.utef"} {
		names, err := filepath.Glob(filepath.Join("..", "examples", filepath.FromSlash(pattern)))
		if err != nil || len(names) == 0 {
			f.Fatal("there are no examples", err)
		}
		for _, name := range names {
			b, err := os.ReadFile(name)
			if err != nil {
				f.Fatal(err)
			}
			f.Add(string(b))
		}
	}
	for _, s := range []string{"", "\n", "{}\n", `{"kind":"start"}` + "\n", treeOf(item("0.0", 0, 0, 0, "", 0, 0))} {
		f.Add(s)
	}
	held := exampleOptions(f)
	list, err := readList(strings.NewReader(example(f, "changes_done.utef")))
	if err != nil {
		f.Fatal(err)
	}
	f.Fuzz(func(t *testing.T, input string) {
		if _, err := readList(strings.NewReader(input)); err != nil {
			t.Fatal(err)
		}
		short, _ := say(t, strings.NewReader(input), Options{})
		if strings.Contains(short, "Y") && !strings.HasPrefix(input, "{") {
			t.Fatal("a stream is accepted that begins with something else")
		}
		o := held
		o.List = list
		r, n := NewReader(strings.NewReader(input), o), 0
		for {
			result, err := r.Next()
			if err == io.EOF {
				break
			}
			if err != nil {
				t.Fatal(err)
			}
			// Who holds more refuses more, apart from a data file that isn't there otherwise
			if result.Refused == nil && short[n] != 'Y' && !result.HasData {
				t.Fatalf("stream %d is accepted only with what is held", n)
			}
			n++
			for _, found := range result.Found {
				for _, i := range found.Items {
					if i < 0 || i >= len(o.Tree.Items) {
						t.Fatal("a line is about an item that isn't there")
					}
				}
			}
			if result.Tree != nil {
				checkTree(t, result.Tree)
			}
		}
	})
}

// checkTree looks for each item by its place, and for the fallback of some others.
func checkTree(t *testing.T, tree *Tree) {
	for i := range tree.Items[:min(len(tree.Items), 50)] {
		p := Pointer{Place: tree.placeOf(i), Type: tree.Items[i].Type}
		if got := tree.Find(p); got != i {
			t.Fatalf("%v is %d and not %d", p, got, i)
		}
		p.Type = "no-type"
		for range 2 {
			if got := tree.Locate(p); got != simple(tree, p) {
				t.Fatalf("%v is %d and not %d", p, got, simple(tree, p))
			}
			p.Place[len(p.Place)-1].Size /= 2
		}
	}
}
