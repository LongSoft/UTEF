// SPDX-License-Identifier: BSD-2-Clause

// Command utef-write emits the deterministic made-up suite into one new directory.
package main

import (
	"fmt"
	"os"

	utefwrite "github.com/LongSoft/UTEF/writer/go"
)

// main keeps argument and filesystem failures on stderr and returns a nonzero status for scripts.
func main() {
	if len(os.Args) != 2 {
		fmt.Fprintln(os.Stderr, "usage: utef-write DIRECTORY")
		os.Exit(2)
	}
	files, err := utefwrite.Build()
	if err != nil {
		fmt.Fprintf(os.Stderr, "utef-write: build: %v\n", err)
		os.Exit(1)
	}
	if err := utefwrite.WriteDir(os.Args[1], files); err != nil {
		fmt.Fprintf(os.Stderr, "utef-write: %v\n", err)
		os.Exit(1)
	}
}
