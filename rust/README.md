# UTEF reader in Rust

A library that reads all five contents of UTEF, version 1, and the command `utef-check`. It was written from the [text
of the format](../spec/utef.md) alone. It never applies changes, and never opens the payload files that they name.

It needs Rust 1.82 or later with its standard library, and nothing else.

## Build and test

In this folder:

    cargo build --release  # target/release/utef-check
    target/release/utef-check ../examples/small_tree.utef
    cargo test             # the tests beside the code, and those in tests/

The [test guide](../tests/README.md) describes the command, and the tests that all readers share. In the folder above
this one, `python3 -I tests/run.py rust` runs these for this reader.

## Use it in a program

This prints the path and the type of each item of a tree, or why the stream is refused:

```rust
use std::{env, error::Error, fs::File, io::BufReader};
use utef::check::{Reader, Verdict};
use utef::held::{Held, Source};
use utef::schema::Names;

fn main() -> Result<(), Box<dyn Error>> {
    let file = File::open(env::args_os().nth(1).ok_or("which file?")?)?;
    let names = Names::load()?;
    let (held, source) = (Held::default(), Source::default()); // Nothing besides the stream
    let mut reader = Reader::new(BufReader::new(file), &names, &held, &source);
    while let Some(verdict) = reader.next_verdict()? {
        match verdict {
            Verdict::Refused(why) => println!("refused: {why}"),
            Verdict::Accepted { tree: Some(tree), .. } => {
                for (position, item) in (0..).zip(tree.items()) {
                    println!("{} {}", tree.path(position), tree.name(item.item_type));
                }
            }
            _ => (),
        }
    }
    Ok(())
}
```

In a project with Cargo, `utef = { path = "rust" }` is enough, with the path of this folder.

- **What the reader holds:** `Held` has the image (`image_id`), a tree of it (`Targets::new`), and the list that an
  outcome answers (`ListFile::read`). With `looks_for_items`, a tree and its image, `found` in the verdict has the
  items that each line means.
- **The data file** of a tree: its name is `Source::data`. Without it, a tree that names one is refused.
- **The lines** of a stream: the reader doesn't hand them out. A program that wants their texts reads them with
  `json::parse`.
- **A pipe** has no folder, so changes from there can't name payload files: set `Source::has_folder` if it lies in a
  folder.
- **Something behind the last stream** that is no stream isn't read, and refuses nothing: the last verdict is
  `Verdict::Behind`, which says why.
- **Nothing holds before the end** of a stream, as each later line can still refuse it. So a program does nothing for
  good with a line before the stream is accepted.
- **Texts come from strangers.** They can have any character in them, also those that move the cursor of a terminal. A
  program takes these out before it prints a text. The reasons of this reader have none of them.
- **Faults:** if the input can't be read, `next_verdict` returns the `io::Error`, which says nothing about the stream.

## Names that it doesn't know

New firmware brings new types of items, and later programs have new words for their reports. Neither needs a new
version of UTEF, so a program has to expect both.

- **Items:** `type`, `subtype` and `packing` are given as they are written. The tree keeps each name once:
  `Tree::name` gives the one that `item_type`, `subtype` or `packing` of an item stands for. `Names::item_type` says
  whether the reader knows a type and its subtypes, and `Names::has` a way of packing.
- **Words of reports** that can be new are `reason` and `error` of a `refusal`, `risk` of a `question`, `result` of a
  `log`, `how` of a `handler`, and `ending` of a `call`. The verdict has those that the reader doesn't know in
  `unknown`, each with its line and field. A program that judges by one says which it doesn't know, and never takes it
  for a good one.
- **Changes:** an item of an unknown type can be what a change means, or hide it. If the tree that the reader holds
  has an item that could do so, only a change that names its item by `place` and `type` is accepted.
- **All other names that come from a list** refuse the stream if the reader doesn't know them, and so does each
  unknown name in `changes`.
- **After a change of the schema,** a new build is enough, as it puts the schema into the program.

## What the format leaves to a reader

- **Names of payload files** that aren't in the form NFC of Unicode, or have format characters, are accepted, as the
  standard library has no tables for that.
- **The data of a joined item** isn't compared with its two parts in the image, and a line `resolved` isn't compared
  with the list.
- **Memory:** a tree with a million items takes about 250 MB.

## Safety

No input may crash the reader, make it read outside of its data, or keep it busy without an end. Each size and count
is checked before it is used, and values are nested 64 deep at most.

- **No `unsafe` code** is in the reader, so the compiler and the checks of the language keep it inside of its data.
- **Hash tables** are those of the standard library, whose hashes nobody can foresee.

## The files

| File | What is in it |
|---|---|
| `src/lib.rs` | what a program can use |
| `src/check.rs` | the way from bytes to verdicts: `Reader` and `Verdict` |
| `src/held.rs` | what the reader holds: the image, the data file and the list |
| `src/segments.rs`, `src/json.rs` | where streams begin and end, and the tokens of a line |
| `src/values.rs`, `src/file_name.rs` | the forms of values, and of names of payload files |
| `src/fields.rs`, `src/limits.rs` | which fields a line has, and the limits |
| `src/envelope.rs` | the lines `start`, `end` and `problem` |
| `src/items.rs`, `src/tree.rs` | the lines of items, and the tree that they make |
| `src/targets.rs`, `src/change_item.rs` | how items are found by place and by GUID, and the forms that name one |
| `src/changes.rs`, `src/outcome.rs`, `src/run.rs` | the rules of these contents |
| `src/schema.rs` | the names that are known, from the schema |
| `src/sha256.rs` | the hash |
| `src/main.rs` | the command |
| `tests/` | the tests |
