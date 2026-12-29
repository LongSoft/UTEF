# UTEF writer in Go

A small deterministic writer for one made-up UTEF conformance suite, and the command `utef-write`.
It was implemented from the format text and the schema, not from an existing reader or generator.
It is not a firmware builder, compressor, change applier or general-purpose writer: it takes no
input and always writes the same seven files.

It needs Go 1.22 or later with its standard library, and nothing else.

## Build and test

In this folder:

    go build -o utef-write ./cmd/utef-write
    go test ./...

## Write a suite

    ./utef-write DIRECTORY

`DIRECTORY` must not exist. The command creates it and exactly these seven files:

    image.bin
    tree.utef
    tree.utef.data
    findings.utef
    changes.utef
    outcome.utef
    run.utef

The emitted bytes are deterministic: no timestamp, no random value and no output path enters any
file, so every run produces the same bytes. The directory is created only when absent, and each
file is created exclusively (`O_CREATE|O_EXCL`), which refuses an existing file and a
final-component symbolic link, including a dangling one, rather than following or truncating it.
Parent-component links remain the caller's choice. Exit codes are 0 for success, 1 for build or
filesystem errors (including an empty or existing output path), and 2 for wrong argument count.

## Known limits

A failed write can leave a partial new directory or file, and a retry is refused because the path
then exists.
