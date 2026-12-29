// SPDX-License-Identifier: BSD-2-Clause

// Package utefwrite is an independent, deterministic writer for a made-up UTEF conformance suite,
// implemented from the format text and the schema, not from any existing reader or generator.
package utefwrite

import (
	"fmt"
	"io"
	"os"
	"path/filepath"
)

// File is one file of the suite: a fixed single-component name and its exact bytes.
type File struct {
	Name string
	Data []byte
}

// fixedOutputNames is the complete suite boundary; accepting another name could escape the output directory.
var fixedOutputNames = [...]string{
	"image.bin",
	"tree.utef",
	"tree.utef.data",
	"findings.utef",
	"changes.utef",
	"outcome.utef",
	"run.utef",
}

// Build constructs the made-up model and emits its files without any filesystem-dependent input.
func Build() ([]File, error) {
	return buildFiles(madeUpModel())
}

// fixedOutputName reports whether name is one of the seven names of this suite.
func fixedOutputName(name string) bool {
	for _, candidate := range fixedOutputNames {
		if name == candidate {
			return true
		}
	}
	return false
}

// validateOutputFiles rejects missing, extra, duplicate, and path-like names before creating anything.
// The fixed whitelist also keeps platform-specific separator rules from becoming an output-path policy.
func validateOutputFiles(files []File) error {
	if len(files) != len(fixedOutputNames) {
		return fmt.Errorf("got %d files, want exactly %d", len(files), len(fixedOutputNames))
	}
	for i, file := range files {
		if file.Name == "" || filepath.Base(file.Name) != file.Name || !fixedOutputName(file.Name) {
			return fmt.Errorf("file %d has a non-fixed or multi-component name %q", i, file.Name)
		}
		for j := 0; j < i; j++ {
			if files[j].Name == file.Name {
				return fmt.Errorf("duplicate output file name %q", file.Name)
			}
		}
	}
	return nil
}

// WriteDir creates only a previously absent final directory and copies the supplied bytes without
// adding the directory name to any stream. Lstat rejects an existing final symlink, while Mkdir
// supplies the exclusive directory-creation check; parent links remain the caller's choice.
func WriteDir(directory string, files []File) error {
	if err := validateOutputFiles(files); err != nil {
		return err
	}
	if directory == "" {
		return fmt.Errorf("output directory is empty")
	}
	if _, err := os.Lstat(directory); err == nil {
		return fmt.Errorf("output path %q already exists", directory)
	} else if !os.IsNotExist(err) {
		return fmt.Errorf("inspect output path %q: %w", directory, err)
	}
	if err := os.Mkdir(directory, 0o755); err != nil {
		return fmt.Errorf("create output directory %q: %w", directory, err)
	}
	for _, file := range files {
		path := filepath.Join(directory, file.Name)
		if err := writeNewFile(path, file.Data); err != nil {
			return fmt.Errorf("write output file %q: %w", file.Name, err)
		}
	}
	return nil
}

// writeNewFile relies on exclusive creation: O_CREATE|O_EXCL refuses an existing file or an existing
// final-component symlink, including a dangling one, so the destination is never truncated or written
// through a link even if a name appears between directory creation and this open. A short write is an
// error because every File.Data byte is part of the fixed suite.
func writeNewFile(path string, data []byte) error {
	flags := os.O_WRONLY | os.O_CREATE | os.O_EXCL
	file, err := os.OpenFile(path, flags, 0o644)
	if err != nil {
		return err
	}
	n, writeErr := file.Write(data)
	if writeErr == nil && n != len(data) {
		writeErr = io.ErrShortWrite
	}
	closeErr := file.Close()
	if writeErr != nil {
		return writeErr
	}
	return closeErr
}
