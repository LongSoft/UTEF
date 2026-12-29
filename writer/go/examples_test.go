// SPDX-License-Identifier: BSD-2-Clause

package utefwrite

import (
	"bytes"
	"os"
	"path/filepath"
	"testing"
)

var committedSuiteOrder = []string{
	"image.bin",
	"tree.utef",
	"tree.utef.data",
	"findings.utef",
	"changes.utef",
	"outcome.utef",
	"run.utef",
}

// TestCommittedExamples compares memory and filesystem output with the public suite.
func TestCommittedExamples(t *testing.T) {
	files, err := Build()
	if err != nil {
		t.Fatalf("Build() = %v, want no error", err)
	}
	if len(files) != len(committedSuiteOrder) {
		t.Fatalf("Build returned %d files, want %d", len(files), len(committedSuiteOrder))
	}
	root := filepath.Join("..", "..", "examples", "writer")
	for index, name := range committedSuiteOrder {
		if files[index].Name != name {
			t.Errorf("file %d is %q, want %q", index, files[index].Name, name)
			continue
		}
		expected, err := os.ReadFile(filepath.Join(root, name))
		if err != nil {
			t.Errorf("ReadFile(%q) = %v", name, err)
			continue
		}
		if !bytes.Equal(files[index].Data, expected) {
			t.Errorf("%s differs from the committed example", name)
		}
	}

	directory := filepath.Join(t.TempDir(), "suite")
	if err := WriteDir(directory, files); err != nil {
		t.Fatalf("WriteDir() = %v, want no error", err)
	}
	entries, err := os.ReadDir(directory)
	if err != nil {
		t.Fatalf("ReadDir() = %v", err)
	}
	if len(entries) != len(committedSuiteOrder) {
		t.Errorf("output has %d entries, want %d", len(entries), len(committedSuiteOrder))
	}
	for _, name := range committedSuiteOrder {
		written, err := os.ReadFile(filepath.Join(directory, name))
		if err != nil {
			t.Errorf("ReadFile(%q) = %v", name, err)
			continue
		}
		expected, err := os.ReadFile(filepath.Join(root, name))
		if err != nil {
			t.Errorf("ReadFile(%q) = %v", name, err)
			continue
		}
		if !bytes.Equal(written, expected) {
			t.Errorf("written %s differs from the committed example", name)
		}
	}
}
