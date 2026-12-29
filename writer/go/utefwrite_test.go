// SPDX-License-Identifier: BSD-2-Clause

package utefwrite

import (
	"bytes"
	"crypto/sha256"
	"fmt"
	"os"
	"path/filepath"
	"reflect"
	"testing"
)

// writtenOrder and writtenSHA256 pin the written suite as fixed literals; the helpers below hash
// independently of the writer's own hash function.
var writtenOrder = []string{
	"image.bin",
	"tree.utef",
	"tree.utef.data",
	"findings.utef",
	"changes.utef",
	"outcome.utef",
	"run.utef",
}

var writtenSHA256 = map[string]string{
	"image.bin":      "40aff2e9d2d8922e47afd4648e6967497158785fbd1da870e7110266bf944880",
	"tree.utef":      "665e9f89e0ce448ba43e38c1b77ea505a8e1fbb98f9ef565e523399c6179e4ab",
	"tree.utef.data": "3e65b264d61707df43fb5c5ca08a0164da410f5036a7cea2bdef667cca7904e6",
	"findings.utef":  "c93b8feb11fc8de5e22cddc6f77ff85351ad550a0a1ada700cf0b7ff4c4aaa10",
	"changes.utef":   "9b0a8dd3b1b486ea9f0fb25dc9dc2e701021e8d77924eeb5e2e15d9bcb7f4b8c",
	"outcome.utef":   "0ed7931d4718958fda6f2ca2ce0bba924c5c5580718c66bd7ab997a7cc8e16ff",
	"run.utef":       "00159e64f2ccd9a5b31982681379f4cd361c788442ba870f76165747c155357c",
}

func writtenHash(data []byte) string {
	return fmt.Sprintf("%x", sha256.Sum256(data))
}

func mustBuild(t *testing.T) []File {
	t.Helper()
	files, err := Build()
	if err != nil {
		t.Fatalf("Build() = %v, want no error", err)
	}
	return files
}

func mustFileNamed(t *testing.T, files []File, name string) []byte {
	t.Helper()
	for _, file := range files {
		if file.Name == name {
			return file.Data
		}
	}
	t.Fatalf("no file named %q", name)
	return nil
}

func mustReadFile(t *testing.T, path string) []byte {
	t.Helper()
	data, err := os.ReadFile(path)
	if err != nil {
		t.Fatalf("ReadFile(%q) = %v", path, err)
	}
	return data
}

func mustEntryNames(t *testing.T, directory string) []string {
	t.Helper()
	entries, err := os.ReadDir(directory)
	if err != nil {
		t.Fatalf("ReadDir(%q) = %v", directory, err)
	}
	names := make([]string, len(entries))
	for i, entry := range entries {
		names[i] = entry.Name()
	}
	return names
}

// Repeated builds must not carry timestamps, random values, or mutable model state into the bytes.
func TestBuildCallsProduceIdenticalBytes(t *testing.T) {
	first := mustBuild(t)
	second := mustBuild(t)
	if len(first) != len(second) {
		t.Fatalf("Build returned %d and %d files", len(first), len(second))
	}
	for i := range first {
		if first[i].Name != second[i].Name || !bytes.Equal(first[i].Data, second[i].Data) {
			t.Errorf("file %d differs between Build calls", i)
		}
	}
}

// A new output directory contains only the fixed suite, and every byte matches its expected hash.
func TestWriteDirCreatesExactSuite(t *testing.T) {
	files := mustBuild(t)
	directory := filepath.Join(t.TempDir(), "new-suite")
	if _, err := os.Lstat(directory); !os.IsNotExist(err) {
		t.Fatalf("output path already exists or cannot be checked: %v", err)
	}
	if err := WriteDir(directory, files); err != nil {
		t.Fatalf("WriteDir() = %v, want no error", err)
	}

	entries, err := os.ReadDir(directory)
	if err != nil {
		t.Fatalf("ReadDir() = %v", err)
	}
	if len(entries) != len(writtenOrder) {
		t.Errorf("output has %d entries, want %d", len(entries), len(writtenOrder))
	}
	seen := make(map[string]bool, len(entries))
	for _, entry := range entries {
		seen[entry.Name()] = true
		info, err := entry.Info()
		if err != nil {
			t.Errorf("Info(%q) = %v", entry.Name(), err)
			continue
		}
		if !info.Mode().IsRegular() || entry.Type()&os.ModeSymlink != 0 {
			t.Errorf("output entry %q is not a regular non-symlink file", entry.Name())
		}
	}
	for _, name := range writtenOrder {
		if !seen[name] {
			t.Errorf("output is missing %q", name)
			continue
		}
		if filepath.Base(name) != name {
			t.Errorf("suite name %q is not a single component", name)
		}
		data := mustReadFile(t, filepath.Join(directory, name))
		if got := writtenHash(data); got != writtenSHA256[name] {
			t.Errorf("%s SHA-256 = %s, want %s", name, got, writtenSHA256[name])
		}
		if want := mustFileNamed(t, files, name); !bytes.Equal(data, want) {
			t.Errorf("%s bytes changed while being written", name)
		}
		if bytes.Contains(data, []byte(directory)) {
			t.Errorf("%s embeds the output directory in its bytes", name)
		}
	}
}

// An existing directory is refused before any sentinel or fixed-name content can be replaced.
func TestWriteDirRefusesExistingDirectoryWithoutChanges(t *testing.T) {
	files := mustBuild(t)
	directory := filepath.Join(t.TempDir(), "existing-directory")
	if err := os.Mkdir(directory, 0o755); err != nil {
		t.Fatal(err)
	}
	sentinel := []byte("original image bytes\n")
	keep := []byte("keep this unrelated file\n")
	if err := os.WriteFile(filepath.Join(directory, "image.bin"), sentinel, 0o644); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(directory, "keep.txt"), keep, 0o644); err != nil {
		t.Fatal(err)
	}
	beforeNames := mustEntryNames(t, directory)
	if err := WriteDir(directory, files); err == nil {
		t.Fatal("WriteDir() = nil for an existing directory, want an error")
	}
	if got := mustReadFile(t, filepath.Join(directory, "image.bin")); !bytes.Equal(got, sentinel) {
		t.Errorf("existing image.bin changed to %q", got)
	}
	if got := mustReadFile(t, filepath.Join(directory, "keep.txt")); !bytes.Equal(got, keep) {
		t.Errorf("existing keep.txt changed to %q", got)
	}
	if afterNames := mustEntryNames(t, directory); !reflect.DeepEqual(afterNames, beforeNames) {
		t.Errorf("directory entries changed from %v to %v", beforeNames, afterNames)
	}
}

// An existing regular file at the requested directory path must remain byte-for-byte untouched.
func TestWriteDirRefusesExistingFileWithoutChanges(t *testing.T) {
	files := mustBuild(t)
	path := filepath.Join(t.TempDir(), "existing-file")
	sentinel := []byte("do not replace this file\n")
	if err := os.WriteFile(path, sentinel, 0o644); err != nil {
		t.Fatal(err)
	}
	if err := WriteDir(path, files); err == nil {
		t.Fatal("WriteDir() = nil for an existing file, want an error")
	}
	if got := mustReadFile(t, path); !bytes.Equal(got, sentinel) {
		t.Errorf("existing file changed to %q", got)
	}
	info, err := os.Lstat(path)
	if err != nil {
		t.Fatal(err)
	}
	if !info.Mode().IsRegular() {
		t.Errorf("existing path mode = %v, want a regular file", info.Mode())
	}
}

// A final-component symlink is refused rather than followed, and its target retains all sentinel bytes.
func TestWriteDirRefusesSymlinkWithoutChanges(t *testing.T) {
	files := mustBuild(t)
	parent := t.TempDir()
	target := filepath.Join(parent, "target")
	if err := os.Mkdir(target, 0o755); err != nil {
		t.Fatal(err)
	}
	sentinel := []byte("target must stay unchanged\n")
	if err := os.WriteFile(filepath.Join(target, "image.bin"), sentinel, 0o644); err != nil {
		t.Fatal(err)
	}
	link := filepath.Join(parent, "output-link")
	if err := os.Symlink(target, link); err != nil {
		t.Fatal(err)
	}
	beforeNames := mustEntryNames(t, target)
	if err := WriteDir(link, files); err == nil {
		t.Fatal("WriteDir() = nil for a symlink, want an error")
	}
	if got := mustReadFile(t, filepath.Join(target, "image.bin")); !bytes.Equal(got, sentinel) {
		t.Errorf("symlink target image.bin changed to %q", got)
	}
	if afterNames := mustEntryNames(t, target); !reflect.DeepEqual(afterNames, beforeNames) {
		t.Errorf("symlink target entries changed from %v to %v", beforeNames, afterNames)
	}
	info, err := os.Lstat(link)
	if err != nil {
		t.Fatal(err)
	}
	if info.Mode()&os.ModeSymlink == 0 {
		t.Errorf("output path mode = %v, want the original symlink", info.Mode())
	}
}

// The writer accepts only the seven fixed names, so a caller cannot escape the new directory or add files.
func TestWriteDirRejectsNonSuiteFileLists(t *testing.T) {
	tests := []struct {
		name   string
		mutate func([]File) []File
	}{
		{"missing file", func(files []File) []File { return files[:len(files)-1] }},
		{"extra file", func(files []File) []File {
			return append(files, File{Name: "extra.txt", Data: []byte("extra")})
		}},
		{"duplicate name", func(files []File) []File {
			files[1].Name = files[0].Name
			return files
		}},
		{"parent component", func(files []File) []File {
			files[0].Name = "../escape"
			return files
		}},
		{"absolute name", func(files []File) []File {
			files[0].Name = filepath.Join(string(filepath.Separator), "escape")
			return files
		}},
	}
	for _, test := range tests {
		t.Run(test.name, func(t *testing.T) {
			files := test.mutate(mustBuild(t))
			directory := filepath.Join(t.TempDir(), "refused-suite")
			if err := WriteDir(directory, files); err == nil {
				t.Fatal("WriteDir() = nil for a non-suite file list, want an error")
			}
			if _, err := os.Lstat(directory); !os.IsNotExist(err) {
				t.Errorf("refused input created or changed the output path: %v", err)
			}
		})
	}
}

// An empty path must not turn into the process working directory.
func TestWriteDirRefusesEmptyDirectory(t *testing.T) {
	files := mustBuild(t)
	if err := WriteDir("", files); err == nil {
		t.Fatal("WriteDir() = nil for an empty directory, want an error")
	}
}

// A symlink in place of a new output file is refused without touching the target or the link:
// exclusive creation fails on the existing final component, whether the link target exists or dangles.
func TestWriteNewFileRefusesSymlink(t *testing.T) {
	t.Run("existing target keeps sentinel bytes", func(t *testing.T) {
		parent := t.TempDir()
		target := filepath.Join(parent, "target")
		sentinel := []byte("sentinel target bytes\n")
		if err := os.WriteFile(target, sentinel, 0o644); err != nil {
			t.Fatalf("WriteFile(%q) = %v", target, err)
		}
		link := filepath.Join(parent, "link")
		if err := os.Symlink(target, link); err != nil {
			t.Fatalf("Symlink(%q, %q) = %v", target, link, err)
		}
		if err := writeNewFile(link, []byte("replacement bytes\n")); err == nil {
			t.Fatal("writeNewFile() = nil through a symlink, want an error")
		}
		if got := mustReadFile(t, target); !bytes.Equal(got, sentinel) {
			t.Errorf("symlink target changed to %q, want %q", got, sentinel)
		}
		info, err := os.Lstat(link)
		if err != nil {
			t.Fatalf("Lstat(%q) = %v", link, err)
		}
		if info.Mode()&os.ModeSymlink == 0 {
			t.Errorf("link mode = %v, want the original symlink", info.Mode())
		}
		if got, err := os.Readlink(link); err != nil || got != target {
			t.Errorf("Readlink(%q) = %q, %v; want %q", link, got, err, target)
		}
	})
	t.Run("dangling target stays absent", func(t *testing.T) {
		parent := t.TempDir()
		target := filepath.Join(parent, "absent-target")
		link := filepath.Join(parent, "link")
		if err := os.Symlink(target, link); err != nil {
			t.Fatalf("Symlink(%q, %q) = %v", target, link, err)
		}
		if err := writeNewFile(link, []byte("replacement bytes\n")); err == nil {
			t.Fatal("writeNewFile() = nil through a dangling symlink, want an error")
		}
		if _, err := os.Lstat(target); !os.IsNotExist(err) {
			t.Errorf("dangling target Lstat = %v, want not-exist", err)
		}
		info, err := os.Lstat(link)
		if err != nil {
			t.Fatalf("Lstat(%q) = %v", link, err)
		}
		if info.Mode()&os.ModeSymlink == 0 {
			t.Errorf("link mode = %v, want the original symlink", info.Mode())
		}
		if got, err := os.Readlink(link); err != nil || got != target {
			t.Errorf("Readlink(%q) = %q, %v; want %q", link, got, err, target)
		}
	})
}
