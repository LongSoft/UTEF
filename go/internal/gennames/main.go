// SPDX-License-Identifier: BSD-2-Clause

// Command gennames writes the Go file with the fixed names: gennames SCHEMA_FILE GO_FILE
package main

import (
	"log"
	"os"

	"github.com/LongSoft/UTEF/go/internal/schemanames"
)

func main() {
	log.SetFlags(0)
	if len(os.Args) != 3 {
		log.Fatal("usage: gennames SCHEMA_FILE GO_FILE")
	}
	schema, err := os.ReadFile(os.Args[1])
	if err != nil {
		log.Fatal(err)
	}
	code, err := schemanames.Generate(schema)
	if err != nil {
		log.Fatal(err)
	}
	if err := os.WriteFile(os.Args[2], code, 0o644); err != nil {
		log.Fatal(err)
	}
}
