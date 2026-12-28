# Tests

Each implementation has a command that `tests/run.py` starts:

    utef-check [--data FILE] [--tree TREE] [--image FILE] [--list FILE] [--no-image] [--many] STREAM

The options stand in front of `STREAM`, and one with a value can be there only once.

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

## What run.py asks

`vectors.json` has an entry for each file in `examples/`, with the arguments it needs and the lines that have to come
out, without the reasons. `run.py` compares, and fails if a file has no entry, an entry has no file, or the table of the
text names a file that isn't there.

It makes more streams in a temporary folder each time it runs. What has to come out for them follows from the text and
the schema, and never from an implementation. In most files each stream says in its `program` what it is about, and
`run.py` shows that for the first wrong answer.

| Script | What it makes |
|---|---|
| `large.py` | a line with the most bytes, a stream with the most lines, one with the most bytes, and lists with the most patches and with the most bytes to look for. Each is accepted, and the same with one more is refused |
| `segments.py` | small files with each order of up to four good and bad lines, and many kinds of bad ones in each place: where a stream begins and ends, and what is refused with it |
| `syntax.py` | JSON that a line can have, and JSON that refuses its stream, each in a field that every reader skips. Also bytes that are no UTF-8, and objects that are too deep |
| `names.py` | every fixed name of the schema, which is accepted, and an unknown one in each field. Outside of `changes` that is accepted as a `type`, `subtype` or `packing` and as one of the six words of reports that can be new, and refused in every other field with a list of names |
| `forms.py` | each field of each line with values of another form, and lines without a field that is always there, which are refused. Values that look odd and are right. Each line with each field that belongs to other lines, which is skipped or refused as the text says |
| `together.py` | each line with every choice of the fields that depend on each other, such as `guid` and `number` in the `item` of a change. Only those that the tables of the text allow are accepted |
| `rules.py` | trees that keep or break one rule about places, items in items, and data that goes on at another place, and other streams that do so with one about their end, their image, a `problem` or the modules of a run |
| `search.py` | a tree with items in packed data, joined data and empty items, and streams that point to each of its items, to the bytes at and around each edge, and by each form of `item` with each `which`. What they end at is worked out with a loop over all items |

`commands.py` makes no streams to compare. It asks each command what it does with wrong arguments, with files that are
missing or don't fit together, with a pipe, and with many files.

Where the system has `/dev/stdin`, each of these files but the largest comes through a pipe once more, with its data
file named. The answers are the same but for a list that names a file, which is refused there.

`compare.py FIRST SECOND` alters the examples at random and shows where two implementations differ. Each difference is a
fault of one of them, or of the text. It is quick only if both have `--many`.
