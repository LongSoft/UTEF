# UTEF reader in Python

A library that reads all five contents of UTEF, version 1, and the command `utef-check`. It was written from the [text
of the format](../spec/utef.md) alone. It never applies changes, and never opens the payload files that they name.

It needs Python 3.9 or later with its standard library, and nothing else.

## Build and test

There is nothing to build:

    python3 -I utef-check.py ../examples/small_tree.utef
    python3 -I test_utef.py  # the tests

The [test guide](../tests/README.md) describes the command, and the tests that all readers share. In the folder above
this one, `python3 -I tests/run.py python` runs these for this reader.

## Use it in a program

This prints the path and the type of each item of a tree, or why the stream is refused:

```python
import sys
import utef

with open(sys.argv[1], 'rb') as file:
    streams, behind = utef.Reader().read(file)  # It holds nothing besides the stream
for stream in streams:
    if not stream.accepted:
        print('refused:', stream.reason)
    elif stream.tree:
        for path, item in stream.tree.items.items():
            print(path, item['type'])
```

A program takes the file `utef.py` and the schema.

- **What the reader holds:** `Reader(image, tree, answered)` gets the SHA-256 and the size of the image, a tree of it,
  and the bytes of the list that an outcome answers. With a tree and its image, `found` of the reader gives the items
  that each line of a stream means.
- **The data file** of a tree: its name is the second argument of `read`. Without it, a tree that names one is
  refused.
- **The lines** of a stream: a stream has all of them as objects in `lines`.
- **A pipe** has no folder, so changes from there can't name payload files: `read` gets `has_folder=False` for one.
- **Something behind the last stream** that is no stream isn't read, and refuses nothing: `behind` says why, and is
  empty otherwise.
- **Nothing holds before the end** of a stream, as each later line can still refuse it. So a program does nothing for
  good with a line before the stream is accepted.
- **Texts come from strangers.** They can have any character in them, also those that move the cursor of a terminal. A
  program takes these out before it prints a text. The reasons of this reader have none of them.
- **Faults:** if the input can't be read, `read` raises the `OSError`, which says nothing about the stream.

## Names that it doesn't know

New firmware brings new types of items, and later programs have new words for their reports. Neither needs a new
version of UTEF, so a program has to expect both.

- **Items:** `type`, `subtype` and `packing` are given as they are written. `unknown` of the reader gives the line,
  the field and the name of each one in a stream that it doesn't know.
- **Words of reports** that can be new are `reason` and `error` of a `refusal`, `risk` of a `question`, `result` of a
  `log`, `how` of a `handler`, and `ending` of a `call`. `unknown` gives these too, and the types in objects that
  point to an item. A program that judges by one says which it doesn't know, and never takes it for a good one.
- **Changes:** an item of an unknown type can be what a change means, or hide it. If the tree that the reader holds
  has an item that could do so, only a change that names its item by `place` and `type` is accepted. `unclear` of the
  tree has the path of the first such item, or `None`.
- **All other names that come from a list** refuse the stream if the reader doesn't know them, and so does each
  unknown name in `changes`.
- **After a change of the schema,** nothing has to be done, as the reader takes the names out of
  `../schema/utef.schema.json` at its start. A program that has it somewhere else gives its path as
  `Reader(schema=...)`.

## What the format leaves to a reader

- **Names of payload files** that aren't in the form NFC of Unicode, or have format characters, are refused.
- **The data of a joined item** isn't compared with its two parts in the image, and a line `resolved` isn't compared
  with the list.
- **Memory:** a tree with a million items takes about 1700 MB.

## Safety

No input may crash the reader, make it read outside of its data, or keep it busy without an end. Each size and count
is checked before it is used, and values are nested 64 deep at most.

- **The language** checks each index.
- **The data file** is hashed in parts and closed again. A program that takes bytes out of it later has to check it
  once more, as the file can have changed.

## The files

| File | What is in it |
|---|---|
| `utef.py` | the reader, all of it |
| `utef-check.py` | the command |
| `test_utef.py` | the tests |
