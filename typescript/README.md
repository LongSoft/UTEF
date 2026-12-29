# UTEF reader in TypeScript

A library that reads all five contents of UTEF, version 1, and the command `utef-check`. It was written from the [text
of the format](../spec/utef.md) alone. It never applies changes, and never opens the payload files that they name.

It needs Node 26 or later, which runs the files as they are, and nothing else. `src/` uses only what browsers have
too, but a browser needs the types taken out first, which any bundler does.

## Build and test

There is nothing to build:

    node utef-check.ts ../examples/small_tree.utef
    node --test "tests/*.test.ts"  # the tests. They take about 20 seconds
    npm ci && npm exec -- tsc -p . # checks the types, with the packages that package-lock.json names
    node make-names.ts             # after a change of the schema: writes src/names.ts again

The [test guide](../tests/README.md) describes the command, and the tests that all readers share. In the folder above
this one, `python3 -I tests/run.py typescript` runs these for this reader.

## Use it in a program

This prints the path and the type of each item of a tree, or why the stream is refused:

```ts
import { createReadStream } from 'node:fs';
import { readStreams } from './typescript/src/index.ts';

for await (const result of readStreams(createReadStream(process.argv[2]))) {
  if (result.state === 'refused') {
    console.log('refused:', result.reason);
  } else if (result.state === 'accepted' && result.tree !== undefined) {
    for (const { path, type } of result.tree.items) {
      console.log(path, type);
    }
  }
}
```

`readStreams` takes bytes in pieces of any size, such as those of a `Blob`, and gives a result for each stream as soon
as its end is there.

- **What the reader holds:** the options have the `image` (`readFileFacts`), a `tree` of it, and the `list` that an
  outcome answers (`readListFacts`). With a tree and its image, `found` in the result has the items that each line
  means.
- **The data file** of a tree: `openData` opens it. Without it, a tree that names one is refused.
- **The lines** of a stream: with `keepsLines: true`, a result has all of them as maps.
- **A pipe** has no folder, so changes from there can't name payload files: set `hasFolder` to `false` for one.
- **Something behind the last stream** that is no stream isn't read, and refuses nothing: the last result has the
  state `behind`, and its `reason` says why.
- **Nothing holds before the end** of a stream, as each later line can still refuse it. So a program does nothing for
  good with a line before the stream is accepted.
- **Texts come from strangers.** They can have any character in them, also those that move the cursor of a terminal. A
  program takes these out before it prints a text. The reasons of this reader have none of them.
- **Faults:** what the source of the bytes throws goes through, and says nothing about the stream. If it is that of
  the data file, the stream that names it is refused.

## Names that it doesn't know

New firmware brings new types of items, and later programs have new words for their reports. Neither needs a new
version of UTEF, so a program has to expect both.

- **Items:** `type`, `subtype` and `packing` are given as they are written. `unknownNames` of an item says which of
  the three the reader doesn't know.
- **Words of reports** that can be new are `reason` and `error` of a `refusal`, `risk` of a `question`, `result` of a
  `log`, `how` of a `handler`, and `ending` of a `call`. They are in the `lines`. A program that judges by one says
  which it doesn't know, and never takes it for a good one.
- **Changes:** an item of an unknown type can be what a change means, or hide it. If the tree that the reader holds
  has an item that could do so, only a change that names its item by `place` and `type` is accepted.
- **All other names that come from a list** refuse the stream if the reader doesn't know them, and so does each
  unknown name in `changes`.
- **After a change of the schema,** `node make-names.ts` writes `src/names.ts` again. A test fails if it doesn't fit
  the schema.

## What the format leaves to a reader

- **Names of payload files** that aren't in the form NFC of Unicode, or have format characters, are refused.
- **The data of a joined item** isn't compared with its two parts in the image, and a line `resolved` isn't compared
  with the list.
- **Memory:** a tree with a million items takes about 550 MB.

## Safety

No input may crash the reader, make it read outside of its data, or keep it busy without an end. Each size and count
is checked before it is used, and values are nested 64 deep at most.

- **The language** checks each index.
- **Hash tables:** some engines get slow with many very long names, so the reader looks for these by their SHA-256.
- **Random faults:** a test reads examples with random faults for 15 seconds. If it finds something, it says the seed.

## The files

| File | What is in it |
|---|---|
| `src/index.ts` | all that a program needs |
| `src/reader.ts` | the way from bytes to results |
| `src/data.ts`, `src/list.ts` | the data file, and the list that an outcome answers |
| `src/splitter.ts`, `src/segments.ts` | the lines of the input, and where streams begin and end |
| `src/json.ts` | the tokens of a line |
| `src/forms.ts`, `src/file-name.ts` | the forms of values, and of names of payload files |
| `src/shape.ts` | which fields an object has |
| `src/lines.ts`, `src/objects.ts` | the kinds of lines, and the objects in them |
| `src/stream.ts`, `src/body.ts` | the rules of all streams |
| `src/items.ts`, `src/findings.ts`, `src/changes.ts`, `src/outcome.ts`, `src/run.ts` | the rules of each content |
| `src/tree.ts`, `src/item.ts`, `src/search.ts` | the items of a tree, and how they are found by place and by GUID |
| `src/names.ts` | the names that are known. `make-names.ts` writes them |
| `src/known.ts` | how a name is looked for, also a very long one |
| `src/refusal.ts`, `src/sha256.ts` | why a stream is refused, and the hash |
| `utef-check.ts`, `files.ts` | the command, and all that it does with files |
| `tests/` | the tests |
