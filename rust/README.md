# UTEF in Rust

A reader of all five contents of UTEF, written from `spec/utef.md`, and its command `utef-check`, which is described in
`tests/README.md`. It uses the standard library of Rust only, has no `unsafe` code, and needs Rust 1.82 or later
(for `Option::is_none_or`).

    cargo build --release     # makes target/release/utef-check
    cargo test                # the tests beside the code and those in tests/

The fixed names are not written down in the code: the build puts `schema/utef.schema.json` into the program, which
takes the lists out of it at its start.

## Modules

From the bytes to the answer, each needs only those above it:

| Module | What is in it |
|---|---|
| `limits` | the read-time limits |
| `json` | the token rules: a JSON parser that refuses what the profile refuses |
| `sha256` | the hash |
| `schema` | the fixed names, and which fields a type of items has |
| `fields` | takes the fields of an object one by one, and decides about those that nobody asked for |
| `values` | the value rules: the form of each field, and ranges, places and pointers |
| `file_name` | the rules for the name of a payload |
| `segments` | cuts the input into streams, line by line, and never keeps more than one line |
| `envelope` | the lines `start`, `end` and `problem` |
| `tree` | the items of an image, and the one that fits a place exactly |
| `items` | reads the lines `item` and checks that they fit together |
| `change_item` | the six forms that name an item |
| `targets` | finds what changes mean and what findings are about in a tree that the reader holds |
| `changes`, `outcome`, `run` | the lines of these contents |
| `held` | the files beside the stream: image, data file and list |
| `check` | reads the streams one by one and gives a verdict on each |

`main.rs` is the command. `fields` and `values` need each other, as a value can be an object.

## Choices

- Names of payload files are not checked for Unicode NFC and format characters, as the text allows for a reader without
  Unicode tables. Payload files are never opened, and changes are never applied.
- Whether the data of a joined item is that of its two parts in the image is not compared, which the text leaves open.
- The search for the item that a finding is about has no limit, as it goes down the tree and not through all items.
- The tree given with `--tree` is the first stream of that file. If it is refused or has no items, the exit code is 2.
