# Tests

Each implementation has a command that `tests/run.py` starts:

    utef-check [--data FILE] [--tree TREE] [--image FILE] [--list FILE] [--no-image] STREAM

- `STREAM` is the file to read.
- `--data` is its data file. Without it that is `STREAM.data`, if a stream in it names one.
- `--tree` is a tree of the image, with its own `.data` beside it. The items that other streams point to are looked for
  in it.
- `--image` is the image that the reader holds. Without it that is the one in the data file of `--tree`.
- `--no-image` means that the reader holds none.
- `--list` is the list of changes that an outcome answers.
- `--many` means that `STREAM` is a text file with the names of the files to read, one in each line. All are read with
  the same other options, and an empty line follows what comes out for each file. The exit code is 0 then.

It writes a line of JSON for each stream, in their order:

    {"accepted":true,"content":"tree","items":17}
    {"accepted":false,"reason":"line 3: the number 1e2 is not allowed"}

- `content` is there if the stream is accepted, and `items` then for a tree: the number of its items.
- `reason` is a text for people, and no two implementations need the same.
- `"unsupported":true` stands beside `"accepted":false` if the implementation doesn't read this content at all. `run.py`
  counts these apart, as they say nothing about the stream.
- If something behind the last stream was not read, the last line is `{"behind":"why"}`. In `vectors.json`
  that is `{"behind":true}`.

The exit code is 0 if every stream was accepted, 1 if one was refused, and 2 for wrong arguments or a file that can't be
read. Nothing else may come out on the standard output.

`vectors.json` has an entry for each file in `examples/`, with the arguments it needs and the lines that have to come
out, without the reasons. `run.py` compares, and fails if a file has no entry or an entry has no file.
