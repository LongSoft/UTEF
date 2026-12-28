# Tests

Each implementation has a command that `tests/run.py` starts:

    utef-check [--data FILE] [--tree TREE] [--image FILE] [--list FILE] [--no-image] [--many] STREAM

- `STREAM` is the file to read.
- `--data` is its data file. Without it that is `STREAM.data`, if a stream in it names one.
- `--tree` is a tree of the image, with its own `.data` beside it. The items that other streams point to are looked for
  in it. Without it the reader only reads, and looks for none. It is the first stream of its file, and nothing behind it
  counts. A tree that is refused or has no items can't be used, as if it couldn't be read.
- `--image` is the image that the reader holds. Without it that is the one in the data file of `--tree`. If both are
  given, and the tree is of another image, it can't be used either.
- `--no-image` means that the reader holds none, also if `--tree` is given. It contradicts `--image`.
- `--list` is the list of changes that an outcome answers.
- `--many` means that `STREAM` is a text file with the names of the files to read, one in each line. All are read with
  the same other options, and an empty line follows what comes out for each file. That is all that comes out for a file
  that can't be read. The exit code is 0 then, whatever the files are.

It writes a line of JSON for each stream, in their order. What lies behind a line that breaks a stream up is refused
together with that stream, so nothing more comes out for it:

    {"accepted":true,"content":"tree","items":17}
    {"accepted":true,"content":"findings","found":[{"line":3,"items":["0.0.1"]}]}
    {"accepted":false,"reason":"line 3: the number 1e2 is not allowed"}

- `content` is there if the stream is accepted, and `items` then for a tree: the number of its items.
- `found` is there for every other content if the reader holds a tree and its image. It has an entry for each line of
  the stream that names items in its `item` or `items`, and for each `question` that does so in its `items`. Those in
  other fields, such as `causes`, have none. `line` is 1 for the `start`, and `items` has the path of the item that
  each of them ends at, in their order. A change that means several has all of them, and one that is skipped has none.
- `reason` is a text for people, and no two implementations need the same.
- If something behind the `end` of the last stream was not read, the last line is `{"behind":"why"}`. In `vectors.json`
  that is `{"behind":true}`.

Lines in front of the first `start` give one refused line, together with all streams behind them.

The exit code is 0 if every stream was accepted, 1 if one was refused or such lines were, and 2 for wrong arguments, or
if the stream, the tree, the image or the list can't be read. What gives `behind` doesn't count. A data file that can't
be read refuses the stream that names it. Nothing else may come out on the standard output.

`vectors.json` has an entry for each file in `examples/`, with the arguments it needs and the lines that have to come
out, without the reasons. `run.py` compares, and fails if a file has no entry or an entry has no file. The limits of a
line, of the lines of a stream and of what all patches look for need large files. `run.py` makes these with `large.py`
when it runs: each one at the limit, which is accepted, and one step over it, which is refused.

`compare.py FIRST SECOND` alters the examples at random and shows where two implementations differ. Each difference is a
fault of one of them, or of the text. It is quick only if both have `--many`.
