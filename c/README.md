# A UTEF reader in C

A small library that reads UTEF streams of all five contents, and the command `utef-check`, which `tests/README.md`
describes. It is C99 with nothing but the standard library, and it comes from the text of the format alone.

It only reads: it never opens the payload files that a list of changes names, and never applies a list. With a tree of
the image it looks for the items that lines point to, and checks that the changes fit.

## Build it

    make                # build/utef-check and build/libutef.a
    make test           # the unit tests, the command, and whether src/names.c still fits the schema
    make test-all       # the same with bounds checks, without them, with sanitizers, and from C++
    make lint           # each file with all warnings as errors
    make analyze        # clang's static analyzer
    make fuzz           # a libFuzzer target, build/fuzz. FUZZ_CC names a clang that has libFuzzer
    make names          # writes the lists of names again after a change of the schema

Without make it is one command, in this folder and after `mkdir build`:

    cc -std=c99 -O2 -o build/utef-check src/*.c check/*.c

On Windows, in a shell that doesn't know `*`, the names of the files have to be written out. Microsoft's compiler takes
them after `cl /O2 /Fobuild\ /Fe:build\utef-check.exe`. File names on the command line of `utef-check` are taken in the
code page of the system there.

## Checks of bounds

Each pointer to more than one element says how many there are, with the macros of `bounds_safety.h`. A compiler that
knows `-fbounds-safety`, such as Apple's clang, checks them while the program runs, and stops it before it reads or
writes outside of a buffer. The Makefile finds out whether the compiler has this option, and then uses it for the
library and the command too, not only for the tests. For all other compilers the macros are empty, and they build the
same code without these checks. `make BOUNDS=` leaves them out.

The checks don't change how the library is called, so a program can link it whether it is built with them or not.

## Use it

A program takes `utef.h`, `bounds_safety.h` and the folder `src/`. All names begin with `utef_`, and nothing is global
but constants. The caller reads the file, gives the bytes to a reader in pieces of any size, and is called back for each
line and each stream:

```c
#include <stdio.h>
#include "utef.h"

static int see_line(void *context, const utef_line *line)
{
    const utef_text text = utef_json_text(line->json, utef_json_field(line->json, 0, "text"));
    (void)context;
    if (text.size != 0)
        printf("line %llu: %.*s\n", (unsigned long long)line->number, (int)text.size, (const char *)text.bytes);
    return 0; /* Anything else stops the reader */
}

static int see_stream(void *context, const utef_stream *stream)
{
    (void)context;
    if (stream->is_accepted)
        printf("a good stream of %s\n", stream->content);
    else
        printf("refused: %.*s\n", (int)stream->why.size, (const char *)stream->why.bytes);
    return 0;
}

int main(void)
{
    static uint8_t piece[65536];
    utef_options options = {0};
    utef_reader *reader;
    utef_status status = UTEF_OK;
    size_t size;
    options.call.line = see_line;
    options.call.stream = see_stream;
    reader = utef_reader_new(&options);
    if (reader == NULL)
        return 2;
    while (status == UTEF_OK && (size = fread(piece, 1, sizeof piece, stdin)) != 0) {
        const utef_text bytes = {piece, size};
        status = utef_reader_feed(reader, bytes);
    }
    if (status == UTEF_OK)
        status = utef_reader_finish(reader);
    utef_reader_free(reader);
    return status != UTEF_OK;
}
```

- **A line only holds once its stream is accepted**, as each later line can still refuse it. So keep what lines say
  until `see_stream` comes.
- **Texts come from strangers.** They can have any character in them, also those that move a terminal's cursor. The
  example above prints them as they are, which a real program shouldn't.
- **Memory** comes from `options.allocator`, or from `realloc`. If there is none, the status is `UTEF_NO_MEMORY`, which
  says nothing about the stream.
- **A tree** is handed over with `keeps_trees`. Then `utef_tree_find` finds an item by its place, and another reader
  that gets the tree in `options.tree` looks for the items of its lines in it.
- **The data file** of a tree is up to the caller: `call.data` says whether it is the right one. The command does that
  in `check/files.c`. Without this callback a tree that names a data file is refused.

## Limits

The reader takes about 200 bytes for each item of a tree, 1 MiB for a long line, and up to 20 MB for the values of a
line that has very many of them. Its work grows with the size of the stream, not with that times the size of the tree.

`utef-check` keeps its answer until it has read the whole file, and gives up with the exit code 2 if that has more than
1 GiB. That takes a list of changes in which many lines mean many items each.

## The files

| File | What is in it |
|---|---|
| `utef.h` | all that a caller needs |
| `src/input.c`, `memory.c` | the only places that read bytes of a stream, and that ask for memory |
| `src/json.c`, `scan.c` | the tokens of a line, and which lines make a stream |
| `src/forms.c`, `fields.c`, `check.c` | the forms of values, and which fields a line has |
| `src/rules*.c` | what the text says about each content |
| `src/tree.c`, `search.c`, `select.c` | the items of a tree, and finding them by place or by GUID |
| `src/names.c`, `names.h` | the fixed names. `make_names.py` writes them from the schema |
| `src/reader.c`, `list.c` | what takes the bytes of streams, and of a list of changes that an outcome answers |
| `src/sha256.c`, `sort.c`, `ids.c` | the hash, sorting, and a set of numbers |
| `check/` | the command, with everything about files |
| `tests/` | the unit tests, the checks of the command, and the fuzz target |
