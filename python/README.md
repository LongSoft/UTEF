# The reader in Python

`utef.py` is one file that reads all five contents of UTEF, written from `../spec/utef.md`. It needs Python 3.9 or
later with its standard library, and there is nothing to build. It never applies changes, and never opens the files
that a list of changes names.

    python3 -I python/utef-check.py --tree image.bin.utef findings.utef

`../tests/README.md` has all options of the command, and what it answers.

## Use in a program

```python
import utef

with open('image.bin.utef', 'rb') as file:
    streams, behind = utef.Reader().read(file, 'image.bin.utef.data')
if not streams or not streams[0].tree:
    raise SystemExit(streams[0].reason if streams else 'the file is empty')
tree = streams[0].tree
for path, item in tree.items.items():
    print(path, item['type'], item.get('subtype', ''), item['at'])

reader = utef.Reader(tree.image, tree)  # Looks for the items that lines point to
with open('findings.utef', 'rb') as file:
    streams, behind = reader.read(file)
for stream in streams:
    if not stream.accepted:
        print('refused:', stream.reason)
        continue
    for number, paths in reader.found(stream):
        print(stream.lines[number - 1].get('text', ''), paths)
```

- **`Reader(image, tree, answered)`** gets what the program holds: the SHA-256 and the size of an image, a tree of it,
  and the bytes of the list of changes that an outcome answers. Each can be missing, but a tree is of use only together
  with its image: `found` is empty without both.
- **`read`** takes a file that was opened for bytes, and the name of the data file. For a pipe, `has_folder` is `False`,
  as a list from there can't name files.
- **`streams`** has one entry for each stream: whether it was `accepted`, or the `reason` why not, its `content`, its
  `lines` as objects, and its `tree`. `behind` says why something behind the last stream was not read, or is empty.
- **Texts come from strangers.** They can have any character in them, also those that move a terminal's cursor. So can a
  `reason`, which repeats names from the stream. The example prints them as they are, which a real program shouldn't.

## What it needs beside it

The fixed names come from `../schema/utef.schema.json`, which the reader opens at its start. A program that has it
somewhere else gives its path as `Reader(schema=...)`.

## What the format leaves to a reader

- **Names of files** in another form than NFC, or with format characters, are refused.
- **The data file** is hashed in parts and closed again. A program that takes bytes out of it later has to check it once
  more, as the file can have changed.
- **An unknown `subtype` or `packing`** is `unknown` in `lines` and `tree`, and what was written there is gone.
- **The bytes of joined data** are not compared with those of the image, and `resolved` lines not with the list.
- **The search for the nearest item** needs no bound, as it goes down the tree from item to item.
- **Memory:** a stream is kept as Python objects, which take several times the size of its text.

`python3 -I tests/run.py python`, in the folder above, runs all tests of this reader.
