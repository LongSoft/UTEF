// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"crypto/sha256"
	"encoding/hex"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func sum(b string) string {
	hash := sha256.Sum256([]byte(b))
	return hex.EncodeToString(hash[:])
}

func TestDataFile(t *testing.T) {
	folder := t.TempDir()
	write := func(name, content string) string {
		name = filepath.Join(folder, name)
		if err := os.WriteFile(name, []byte(content), 0o600); err != nil {
			t.Fatal(err)
		}
		return name
	}
	image := strings.Repeat("i", 1000)
	good := write("good", image+"inner")
	start := func(image, data string, size int) string {
		return strings.Replace(startOf("tree", fmt.Sprintf(`,"data":{"sha256":"%s","size":%d}`, data, size)), hash0,
			image, 1)
	}
	tree := func(start, inner string) string {
		return lines(start, rootItem, item("0.0", 0, 0, 9, inner, 0, 9), endDone)
	}
	five := `,"packing":"xz","inner":{"at":1000,"size":5}`
	right := tree(start(sum(image), sum(image+"inner"), 1005), five)
	for _, one := range []struct{ name, input, data, short, words string }{
		{"right", right, good, "Y", ""},
		{"no file", right, "", "n", "there is none"},
		{"missing", right, filepath.Join(folder, "missing"), "n", "can't be read"},
		{"a folder", right, folder, "n", "no regular file"},
		{"a device", right, os.DevNull, "n", "no regular file"},
		{"longer", right, write("longer", image+"inner1"), "n", "1006 bytes"},
		{"shorter", right, write("shorter", image+"inne"), "n", "1004 bytes"},
		{"other inner", right, write("other", image+"INNER"), "n", "the data file has another hash"},
		{"other image", right, write("image", "I"+image[1:]+"inner"), "n", "the image at the begin"},
		{"smaller than the image", tree(start(sum(image), hash0, 999), five), good, "n", "smaller"},
		{"inner ends early", tree(start(sum(image), sum(image+"inner"), 1005),
			strings.Replace(five, `"size":5`, `"size":4`, 1)), good, "n", "fill 1004 bytes"},
		{"no inner", tree(start(sum(image), sum(image+"inner"), 1005), ""), good, "n", "fill 1000 bytes"},
		{"only the image", tree(start(sum(image), sum(image), 1000), ""), write("only", image), "Y", ""},
		{"two streams", right + right, good, "Yn", "second stream"},
		{"two streams, one without data", right + treeOf(), good, "YY", ""},
	} {
		want(t, one.name, one.input, Options{DataFile: one.data}, one.short, one.words)
	}
	if id, err := IdentifyFile(good); err != nil || id != (FileID{sum(image + "inner"), 1005}) {
		t.Error(id, err)
	}
	if _, err := IdentifyFile(folder); err == nil {
		t.Error("a folder is an image")
	}
}

func TestList(t *testing.T) {
	one := changesOf(changeOf("keep", aFileItem, ""))
	outcome := func(form, sha string) string {
		if sha != "" {
			sha = `,"sha256":"` + sha + `"`
		}
		return lines(startOf("outcome", `,"list":{"form":"`+form+`"`+sha+`}`),
			`{"kind":"end","exit":"nothing-to-change","exit_code":0}`)
	}
	for _, test := range []struct{ name, list, outcome, words string }{
		{"whole file", one, outcome("utef", sum(one)), ""},
		{"no hash", one, outcome("utef", ""), ""},
		{"other hash", one, outcome("utef", hash0), "another list"},
		{"garbage behind it", one + "garbage\n" + one, outcome("utef", sum(one)), ""},
		{"garbage in the hash", one + "garbage\n", outcome("utef", sum(one+"garbage\n")), "another list"},
		{"two streams", one + one, outcome("utef", sum(one)), "more than one stream"},
		{"two streams and no hash", one + one, outcome("utef", ""), "more than one stream"},
		{"two streams as text", one + one, outcome("text", sum(one+one)), ""},
		{"no end", one[:len(one)-1], outcome("utef", sum(one[:len(one)-1])), "another list"},
		{"text", "keep x\r\n", outcome("text", sum("keep x\r\n")), ""},
		{"text as utef", "keep x\n", outcome("utef", sum("keep x\n")), "another list"},
		{"empty", "", outcome("text", sum("")), ""},
	} {
		list, err := readList(strings.NewReader(test.list))
		if err != nil {
			t.Fatal(err)
		}
		short := "n"
		if test.words == "" {
			short = "Y"
		}
		want(t, test.name, test.outcome, Options{List: list}, short, test.words)
		want(t, test.name+", not held", test.outcome, Options{}, "Y", "")
	}
	long := strings.Repeat("a", maxLine+1) // A line that isn't kept has to be in the hash all the same
	list, err := readList(strings.NewReader(lines(startOf("changes", ""), `{"x-a":"`+long+`"}`, `{"kind":"end"}`)))
	if err != nil || list.stream != sum(lines(startOf("changes", ""), `{"x-a":"`+long+`"}`, `{"kind":"end"}`)) {
		t.Error("the hash of a long line is wrong", err)
	}
}
