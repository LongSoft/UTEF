# UTEF reader in C

A library that reads all five contents of UTEF, version 1, and the command `utef-check`. It was written from the [text
of the format](../spec/utef.md) alone. It never applies changes, and never opens the payload files that they name.

It needs a compiler for C99 with its standard library, and nothing else.

## Build and test

In this folder:

    make           # build/utef-check and build/libutef.a
    build/utef-check ../examples/small_tree.utef
    make test      # the tests of the library and of the command
    make test-all  # the same with checks of bounds, without them, with sanitizers, and from C++
    make lint      # each file with all warnings as errors
    make analyze   # clang's static analyzer, if clang is the compiler
    make fuzz      # build/fuzz for libFuzzer. FUZZ_CC names a clang that has it
    make names     # after a change of the schema: writes the lists of names again

Without make, one command builds the program, after `mkdir build`:

    cc -std=c99 -O2 -o build/utef-check src/*.c check/*.c

A shell on Windows doesn't know `*`, so the names of the files have to be written out there. Microsoft's compiler takes
them behind `cl /O2 /Fobuild\ /Fe:build\utef-check.exe`. The command takes the names of files in the code page of the
system there.

The [test guide](../tests/README.md) describes the command, and the tests that all readers share. In the folder above
this one, `python3 -I tests/run.py c` runs these for this reader.

## Use it in a program

This prints the path and the type of each item of a tree, or why the stream is refused:

```c
#include <stdio.h>
#include "utef.h"

static int see_stream(void *context, const utef_stream *stream)
{
    char path[UTEF_PATH_SIZE];
    uint32_t i;
    (void)context;
    if (!stream->is_accepted)
        printf("refused: %.*s\n", (int)stream->why.size, (const char *)stream->why.bytes);
    for (i = 0; stream->tree != NULL && i < utef_tree_count(stream->tree); i++) {
        utef_tree_path(stream->tree, i, path);
        printf("%s %s\n", path, utef_tree_item(stream->tree, i).type);
    }
    utef_tree_free(stream->tree); /* It belongs to this function */
    return 0;                     /* Anything else stops the reader */
}

int main(int count, char **names)
{
    static uint8_t piece[65536];
    FILE *file = count == 2 ? fopen(names[1], "rb") : NULL;
    utef_options options = {0};
    utef_reader *reader;
    utef_status status = UTEF_OK;
    size_t size;
    options.call.stream = see_stream;
    options.keeps_trees = 1;
    reader = utef_reader_new(&options);
    if (file == NULL || reader == NULL)
        return 2;
    while (status == UTEF_OK && (size = fread(piece, 1, sizeof piece, file)) != 0) {
        const utef_text bytes = {piece, size};
        status = utef_reader_feed(reader, bytes);
    }
    if (status == UTEF_OK)
        status = utef_reader_finish(reader);
    utef_reader_free(reader);
    fclose(file);
    return status == UTEF_OK ? 0 : 2;
}
```

A program takes `utef.h`, `bounds_safety.h` and the folder `src/`. All names begin with `utef_`, and nothing is global
but constants. The library opens no files: the caller gives it the bytes in pieces of any size, and is called back for
each line and each stream.

- **What the reader holds:** `utef_options` has the `image`, a `tree` of it, and the `list` that an outcome answers.
  With a tree and its image, each line has the `items` that it means.
- **The data file** of a tree: `call.data` says whether a file is the right one. `check/files.c` has that of the
  command. Without it, a tree that names one is refused.
- **The lines** of a stream: `call.line` gets each line as it is read, with its values as `json`.
- **A pipe** has no folder, so changes from there can't name payload files: set `has_folder` if it lies in a folder.
- **Something behind the last stream** that is no stream isn't read, and refuses nothing: `call.behind` is told why.
- **Nothing holds before the end** of a stream, as each later line can still refuse it. So a program does nothing for
  good with a line before the stream is accepted.
- **Texts come from strangers.** They can have any character in them, also those that move the cursor of a terminal. A
  program takes these out before it prints a text. The reasons of this reader have none of them.
- **Faults:** all memory comes from `options.allocator`, or from `realloc`. The status `UTEF_NO_MEMORY` says nothing
  about the stream.

## Names that it doesn't know

New firmware brings new types of items, and later programs have new words for their reports. Neither needs a new
version of UTEF, so a program has to expect both.

- **Items:** `type`, `subtype` and `packing` are given as they are written. `is_type_known`, `is_subtype_known` and
  `is_packing_known` say whether the reader knows them.
- **Words of reports** that can be new are `reason` and `error` of a `refusal`, `risk` of a `question`, `result` of a
  `log`, `how` of a `handler`, and `ending` of a `call`. `utef_json_text` gives them as they are written. A program
  that judges by one says which it doesn't know, and never takes it for a good one.
- **Changes:** an item of an unknown type can be what a change means, or hide it. If the tree that the reader holds
  has an item that could do so, only a change that names its item by `place` and `type` is accepted.
- **All other names that come from a list** refuse the stream if the reader doesn't know them, and so does each
  unknown name in `changes`.
- **After a change of the schema,** `make names` writes `src/names.c` and `src/names.h` again. A test fails if they
  don't fit the schema.

## What the format leaves to a reader

- **Names of payload files** that aren't in the form NFC of Unicode, or have format characters, are accepted, as the
  standard library has no tables for that.
- **The data of a joined item** isn't compared with its two parts in the image, and a line `resolved` isn't compared
  with the list.
- **Memory:** a tree with a million items takes about 150 MB. `utef-check` keeps its answer until it has read the
  whole file, and gives up with the exit code 2 if that has more than 1 GiB. That takes a list in which many changes
  mean many items each.

## Safety

No input may crash the reader, make it read outside of its data, or keep it busy without an end. Each size and count
is checked before it is used, and values are nested 64 deep at most.

- **Checks of bounds:** each pointer to more than one element says how many there are, with the macros of
  `bounds_safety.h`. A compiler that knows `-fbounds-safety`, such as Apple's clang, checks that while the program
  runs, and stops it before it reads or writes outside of a buffer. The Makefile finds out whether the compiler has
  this option, and uses it for the library and the command too, not only for the tests.
- **Other compilers** build the same code without these checks, as the macros are empty for them. `make BOUNDS=`
  leaves the checks out. The library is called in the same way with them and without.
- **Bytes of a stream** are read in `src/input.c` only, and memory is asked for in `src/memory.c` only.

## The files

| File | What is in it |
|---|---|
| `utef.h` | all that a program needs |
| `src/input.c`, `src/memory.c` | reading bytes, and asking for memory |
| `src/json.c`, `src/scan.c` | the tokens of a line, and where streams begin and end |
| `src/forms.c`, `src/fields.c`, `src/check.c` | the forms of values, and which fields a line has |
| `src/rules*.c` | the rules of each content |
| `src/tree.c`, `src/search.c`, `src/select.c` | the items of a tree, and how they are found by place and by GUID |
| `src/names.c`, `src/names.h` | the names that are known. `make_names.py` writes them |
| `src/unknown.c` | the names in a tree that are not known |
| `src/reader.c`, `src/list.c` | what takes the bytes of streams, and of the list that an outcome answers |
| `src/sha256.c`, `src/sort.c`, `src/ids.c` | the hash, sorting, and a set of numbers |
| `check/` | the command, with all that it does with files |
| `tests/` | the tests, and the target for libFuzzer |
