# UTEF in TypeScript

A reader for all five contents of UTEF, written from `../spec/utef.md`. It needs no packages, and no build step: Node
26 runs the files as they are.

    node typescript/utef-check.ts --tree image.bin.utef changes.utef

`../tests/README.md` has all options of the command, and what it answers.

## The library

`src/` uses only what browsers and Node have in common. A browser needs the types taken out first, which any bundler
does. `readStreams` takes bytes in pieces of any size and gives a result for each stream as soon as its end is there:

```ts
import { readStreams } from './typescript/src/index.ts';

const [tree, data] = [files[0], files[1]]; // Two Blobs, such as files that somebody chose
for await (const result of readStreams(tree.stream(), { openData: () => data.stream() })) {
  if (result.state !== 'accepted') {
    console.warn(result.state, result.reason); // Refused, or something behind the last stream
  } else if (result.tree !== undefined) {
    for (const { path, type, at, size } of result.tree.items) {
      console.log(path, type, at, size);
    }
  }
}
```

- **Other streams:** hand over the `tree` of such a result and the facts of its image as `image`, and `found` says
  which items their lines name. `readFileFacts` makes these facts out of the bytes of an image, and `tree.image` has
  them if the data file was there. `readListFacts` does the same for the list that an outcome answers, as `list`.
- **All lines:** with `keepsLines: true` a result has the lines as maps, so nothing that a stream says is lost. An item
  has the number of its line in `line`, and that of the `start` is 1.
- **Faults:** no input makes it throw. What the source of the bytes throws goes through, but if it is that of the data
  file, only the stream that names it is refused.
- **Trust:** a stream is accepted or refused as a whole, so nothing of it comes out before its end. Texts are as they
  stand there, with control characters. A `file` in changes has passed the rules for names, but nothing here opens it.

## The files

| File | What is in it |
|---|---|
| `utef-check.ts`, `files.ts` | the command, and all that it does with files |
| `make-names.ts` | writes `src/names.ts` from `../schema/utef.schema.json`. Run it if the schema has changed |
| `src/index.ts` | what the library offers |
| `src/reader.ts` | the way from bytes to results, and the check of the data file |
| `src/splitter.ts`, `src/segments.ts` | cut the bytes into lines, and the lines into streams |
| `src/json.ts` | the token rules, with a parser that sees all that `JSON.parse` hides |
| `src/forms.ts`, `src/shape.ts`, `src/file-name.ts` | the forms of values, of objects, and of names of payloads |
| `src/lines.ts`, `src/objects.ts`, `src/names.ts` | the kinds of lines, the objects in them, and the fixed names |
| `src/stream.ts`, `src/body.ts` | the rules that all contents share |
| `src/items.ts`, `src/findings.ts`, `src/changes.ts`, `src/outcome.ts`, `src/run.ts` | those of each content |
| `src/tree.ts`, `src/item.ts`, `src/search.ts` | the items with their places, and how others point to them |
| `src/list.ts`, `src/data.ts`, `src/sha256.ts` | hashes of lists, images and data files |

## Tests

    cd typescript && node --test --test-concurrency=2 "tests/*.test.ts"
    python3 -I tests/run.py typescript

The first one takes about 20 seconds, as `altered.test.ts` reads examples with random faults for 15 of them. If that
finds something, it says the seed. The compiler is not needed for running anything, but `tsc -p typescript` has nothing
to say. It needs the package `@types/node`.
