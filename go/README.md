# UTEF reader in Go

A library that reads all five contents of UTEF, version 1, and the command `utef-check`. It was written from the [text
of the format](../spec/utef.md) alone. It never applies changes, and never opens the payload files that they name.

It needs Go 1.22 or later with its standard library, and nothing else.

## Build and test

In this folder:

    go build -o utef-check ./cmd/utef-check
    ./utef-check ../examples/small_tree.utef
    go test ./...      # -short leaves out the limits of a whole stream
    go test -run '^$' -fuzz FuzzRead -fuzztime 60s .
    go generate ./...  # after a change of the schema: writes names_gen.go again

The [test guide](../tests/README.md) describes the command, and the tests that all readers share. In the folder above
this one, `python3 -I tests/run.py go` runs these for this reader.

## Use it in a program

This prints the path and the type of each item of a tree, or why the stream is refused:

```go
package main

import (
	"fmt"
	"io"
	"log"
	"os"

	utef "github.com/LongSoft/UTEF/go"
)

func main() {
	file, err := os.Open(os.Args[1])
	if err != nil {
		log.Fatal(err)
	}
	defer file.Close()
	reader := utef.NewReader(file, utef.Options{}) // Nothing besides the stream
	for {
		result, err := reader.Next()
		if err == io.EOF {
			return
		} else if err != nil {
			log.Fatal(err)
		}
		if result.Refused != nil {
			fmt.Println("refused:", result.Refused)
		} else if result.Tree != nil {
			for _, item := range result.Tree.Items {
				fmt.Println(item.Path, item.Type)
			}
		}
	}
}
```

- **What the reader holds:** `Options` has the `Image` (`IdentifyFile`), a `Tree` of it, and the `List` that an
  outcome answers (`ReadList`). With a tree and its image, `Found` in the result has the items that each line means.
- **The data file** of a tree: its name is `Options.DataFile`. Without it, a tree that names one is refused.
- **The lines** of a stream: `Options.Line` gets each line as it is read, as a `Value`.
- **A pipe** has no folder, so changes from there can't name payload files: set `Options.IsPipe` for one.
- **Something behind the last stream** that is no stream isn't read, and refuses nothing: `Reader.Behind` says why.
- **Nothing holds before the end** of a stream, as each later line can still refuse it. So a program does nothing for
  good with a line before the stream is accepted.
- **Texts come from strangers.** They can have any character in them, also those that move the cursor of a terminal. A
  program takes these out before it prints a text. The reasons of this reader have none of them.
- **Faults:** if the input can't be read, `Next` returns that error, which says nothing about the stream. `io.EOF`
  stands for its end.

## Names that it doesn't know

New firmware brings new types of items, and later programs have new words for their reports. Neither needs a new
version of UTEF, so a program has to expect both.

- **Items:** `type`, `subtype` and `packing` are given as they are written. `IsTypeKnown`, `IsSubtypeKnown` and
  `IsPackingKnown` say whether the reader knows them.
- **Words of reports** that can be new are `reason` and `error` of a `refusal`, `risk` of a `question`, `result` of a
  `log`, `how` of a `handler`, and `ending` of a `call`. `Options.Line` finds them in the lines, and `IsWordKnown` of
  a line says whether the reader knows the one in a field. A program that judges by one says which it doesn't know,
  and never takes it for a good one.
- **Changes:** an item of an unknown type can be what a change means, or hide it. If the tree that the reader holds
  has an item that could do so, only a change that names its item by `place` and `type` is accepted. `Tree.Pick`
  returns an error for a tree with such an item.
- **All other names that come from a list** refuse the stream if the reader doesn't know them, and so does each
  unknown name in `changes`.
- **After a change of the schema,** `go generate ./...` writes `names_gen.go` again. A test fails if it doesn't fit
  the schema.

## What the format leaves to a reader

- **Names of payload files** that aren't in the form NFC of Unicode, or have format characters, are accepted, as the
  standard library has no tables for that.
- **The data of a joined item** isn't compared with its two parts in the image, and a line `resolved` isn't compared
  with the list.
- **Memory:** a tree with a million items takes about 900 MB.

## Safety

No input may crash the reader, make it read outside of its data, or keep it busy without an end. Each size and count
is checked before it is used, and values are nested 64 deep at most.

- **The language** checks each index, and the reader has no code of the package `unsafe`.
- **Hash tables** are the maps of the language, whose hashes nobody can foresee.

## The files

| File | What is in it |
|---|---|
| `reader.go` | all that a program needs: `NewReader`, `Next`, `Options` and `Result` |
| `files.go`, `list.go` | the image, the data file, and the list that an outcome answers |
| `lines.go`, `segments.go` | the lines of the input, and where streams begin and end |
| `json.go`, `value.go` | the tokens of a line, and its values |
| `forms.go`, `filename.go` | the forms of values, and of names of payload files |
| `fields.go`, `limits.go` | which fields a line has, and the limits |
| `stream.go` | the lines `start`, `end` and `problem`, and which lines a content has |
| `item.go`, `tree.go`, `order.go` | the items of a tree, their places and their order |
| `pointing.go`, `lookup.go`, `picks.go` | how items are found by place and by GUID |
| `changes.go`, `outcome.go`, `run.go` | the rules of these contents |
| `names.go`, `names_gen.go` | the names that are known. `internal/` has what writes the second one |
| `cmd/utef-check/` | the command |
| `*_test.go` | the tests |
