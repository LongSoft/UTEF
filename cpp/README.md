# UTEF reader in C++

A library that reads all five contents of UTEF, version 1, and the command `utef-check`. It was written from the [text
of the format](../spec/utef.md) alone. It never applies changes, and never opens the payload files that they name.

It needs a compiler for C++11 with its standard library, and nothing else. It needs no RTTI, and nothing throws across
its interface.

## Build and test

In this folder:

    cmake -S . -B build
    cmake --build build --config Release              # build/utef-check, or build/Release/utef-check.exe
    build/utef-check ../examples/small_tree.utef
    cmake -S . -B build/sanitized -DUTEF_SANITIZE=ON  # a build that stops at each memory error
    cmake --build build --target analyze              # clang's static analyzer, if clang is the compiler
    python3 -I scripts/make_names.py                  # after a change of the schema: writes the names again
    cd build
    ctest -C Release                                  # the tests

Without CMake, one command builds the program, after `mkdir build`:

    c++ -std=c++11 -O2 -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE -D_GLIBCXX_ASSERTIONS \
        -D_MSVC_STL_HARDENING=1 -Isrc src/utef/*.cpp tool/utef_check.cpp -o build/utef-check

`fuzz/fuzz_reader.cpp` is for libFuzzer, and no part of the normal build. In the folder above this one:

    clang++ -std=c++11 -g -O2 -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE -D_GLIBCXX_ASSERTIONS \
        -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined -Icpp/src cpp/src/utef/*.cpp \
        cpp/fuzz/fuzz_reader.cpp -o cpp/build/fuzz-reader
    mkdir -p cpp/build/corpus
    cpp/build/fuzz-reader -max_total_time=20 -max_len=20000 cpp/build/corpus examples examples/refused

The [test guide](../tests/README.md) describes the command, and the tests that all readers share. In the folder above
this one, `python3 -I tests/run.py cpp` runs these for this reader.

## Use it in a program

This prints the path and the type of each item of a tree, or why the stream is refused:

```cpp
#include "utef/files.h"
#include "utef/reader.h"

#include <cstdio>

int main(int count, char** names) {
    utef::File file;
    if (count != 2 || !file.open(names[1])) {
        return 2;
    }
    const utef::Held held;  // Nothing besides the stream
    utef::Reader reader(file, held);
    utef::Result result;
    utef::Reader::Status status;
    while ((status = reader.next(result)) == utef::Reader::Status::Stream) {
        if (!result.is_accepted) {
            std::printf("refused: %s\n", result.reason.c_str());
        } else if (result.tree) {
            const utef::Tree& tree = *result.tree;
            for (utef::ItemIndex i = 0; i < tree.size(); ++i) {
                const utef::View<char> type = tree.name(tree[i].type_name);
                std::printf("%s %.*s\n", tree.path_of(i).c_str(), static_cast<int>(type.size()), type.data());
            }
        }
    }
    return status == utef::Reader::Status::Failed ? 2 : 0;
}
```

In a project with CMake, `add_subdirectory(cpp)` and `target_link_libraries(program utef)` are enough.

- **What the reader holds:** `utef::Held` has the image (`read_image`), a `Finder` for a tree of it (`read_tree`), and
  the list that an outcome answers (`read_list`). With a tree and its image, `Result::found` has the items that each
  line means.
- **The data file** of a tree: its name is `Held::data_name`. Without it, a tree that names one is refused.
- **The lines** of a stream: a `utef::Listener` gets each line as it is read, as a `json::Document`.
- **A pipe** has no folder, so changes from there can't name payload files: set `Held::has_folder` to `false` for one.
- **Something behind the last stream** that is no stream isn't read, and refuses nothing: `next` returns
  `Status::Behind`, and `Result::reason` says why.
- **Nothing holds before the end** of a stream, as each later line can still refuse it. So a program does nothing for
  good with a line before the stream is accepted.
- **Texts come from strangers.** They can have any character in them, also those that move the cursor of a terminal. A
  program takes these out before it prints a text. The reasons of this reader have none of them.
- **Faults:** if the input can't be read or the memory doesn't suffice, `next` returns `Status::Failed`, which says
  nothing about the stream.

## Names that it doesn't know

New firmware brings new types of items, and later programs have new words for their reports. Neither needs a new
version of UTEF, so a program has to expect both.

- **Items:** `type`, `subtype` and `packing` are given as they are written. The tree keeps each name once:
  `Tree::name` gives the one that `type_name`, `subtype_name` or `packing_name` of an item stands for. `Item::type` is
  `utef::UNKNOWN_TYPE` for a type that the reader doesn't know, and `knows_subtype` and `knows_packing` say the same
  about the others.
- **Words of reports** that can be new are `reason` and `error` of a `refusal`, `risk` of a `question`, `result` of a
  `log`, `how` of a `handler`, and `ending` of a `call`. The `Listener` finds them in the lines, and `find_name` says
  whether a list has one. A program that judges by one says which it doesn't know, and never takes it for a good one.
- **Changes:** an item of an unknown type can be what a change means, or hide it. If the tree that the reader holds
  has an item that could do so, only a change that names its item by `place` and `type` is accepted.
  `Finder::is_unsure` says whether a tree has such an item.
- **All other names that come from a list** refuse the stream if the reader doesn't know them, and so does each
  unknown name in `changes`.
- **After a change of the schema,** `python3 -I scripts/make_names.py` writes `names.h` and `names.cpp` again. A test
  fails if they don't fit the schema.

## What the format leaves to a reader

- **Names of payload files** that aren't in the form NFC of Unicode, or have format characters, are accepted, as the
  standard library has no tables for that.
- **The data of a joined item** isn't compared with its two parts in the image, and a line `resolved` isn't compared
  with the list.
- **Memory:** a tree with a million items takes about 400 MB.

## Safety

No input may crash the reader, make it read outside of its data, or keep it busy without an end. Each size and count
is checked before it is used, and values are nested 64 deep at most.

- **The hardened mode** of the standard library is on: an index out of bounds stops the program, instead of reading or
  writing somewhere else. Each of the three definitions above is for one library, and the others ignore it. A program
  that links the library with CMake gets the mode too, as all code of a program has to be built with the same one. If
  its own flags choose a mode before that, they stay, and `UTEF_HARDENED=OFF` sets none.
- **One check is missing** in the library of GCC for C++11, that of an index into a constant `std::array`. The reader
  has such arrays only for tables of its own, and takes no index into them from its input.
- **Bytes of a stream** are read through `View` and `ByteReader`, which check each index.
- **Containers** that an input fills are sorted, or ordered by comparison, so no input can make a hash table slow.

## The files

| File | What is in it |
|---|---|
| `src/utef/reader.*`, `src/utef/held.*` | all that a program needs, and what the reader holds |
| `src/utef/files.*` | files, for POSIX and Windows |
| `src/utef/lines.*`, `src/utef/segments.*` | the lines of the input, and where streams begin and end |
| `src/utef/json.*` | the tokens of a line |
| `src/utef/forms.*`, `src/utef/fields.*` | the forms of values, and which fields a line has |
| `src/utef/stream*` | the rules of all streams, and of each content |
| `src/utef/tree.*`, `src/utef/finder.*` | the items of a tree, and how they are found by place and by GUID |
| `src/utef/names.*` | the names that are known. `scripts/make_names.py` writes them |
| `src/utef/view.h`, `src/utef/byte_reader.h` | reading bytes, with a check of each index |
| `src/utef/bounds.h` | the limits |
| `src/utef/sha256.*` | the hash |
| `tool/` | the command |
| `tests/`, `fuzz/` | the tests, and the target for libFuzzer |
