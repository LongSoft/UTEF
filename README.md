# UTEF, the UEFITool Exchange Format

UTEF lets programs such as UEFITool, UEFIExtract, UEFIBuild and UEFIEmulate exchange what they know about a
firmware image, what they found, what should change, and what happened next. It is an exchange format, not a
firmware image format, a firmware parser, or a builder by itself.

The [long text](spec/utef.md) defines UTEF version 1 and is authoritative wherever another description differs.

## A first stream

A stream is UTF-8 JSON Lines: one JSON object per line, beginning with `start` and ending with `end`. This is the
complete made-up example in [`examples/no_image.utef`](examples/no_image.utef):

```json
{"kind":"start","format":"utef","version":1,"content":"tree","program":"UEFIExtract","program_version":"0.42.0"}
{"kind":"problem","text":"The image can't be read"}
{"kind":"end","exit":"wrong-file","exit_code":5}
```

- The `start` line opens a `tree` stream and names the program that wrote it. No image is available here.
- The `problem` line reports that the image could not be read, so this tree has no items.
- The `end` line closes the stream and reports `wrong-file` with the writer's exit code 5.

The checker accepts this stream because it follows UTEF. The `wrong-file` value is the operation result reported by
the writer, not the checker's own exit status.

For a populated tree, see [`examples/small_tree.utef`](examples/small_tree.utef): its root has path `0`, its child
has path `0.0`, and each item's `place` locates its bytes. [`examples/tree.utef`](examples/tree.utef) and
[`examples/tree.utef.data`](examples/tree.utef.data) show a tree with a separate data file. The
[normative text](spec/utef.md#streams) defines the framing and fields; this introduction does not replace them.

## The five contents

| Content | What it carries | Role |
|---|---|---|
| `tree` | Items of an image and messages about them | Report |
| `findings` | Messages from a program that examined an image | Report |
| `changes` | Instructions for changing an image | Instructions |
| `outcome` | What resulted from a change list, including a plan | Report |
| `run` | Modules and events from an emulated driver run | Report |

`tree`, `findings`, `outcome` and `run` are reports: they say what is or what happened. `changes` contains
instructions. A program can support only the contents it needs; the [content rules](spec/utef.md#streams) explain
how readers handle the others.

## Images, data and trust

When an image is available, the `image` object identifies it by SHA-256 and size. A reader can hold that image and
a `tree` of it when reading streams that point to items. An outcome can also name the change list it answers.

A tree can name a data file. It holds the whole image, and behind it the data that were unpacked from it, so that
a reader needs no unpacker. The [data-file rules](spec/utef.md#the-data-file) give the exact layout. The command
looks for `STREAM.data` by default when data is named; `--data` selects another file. See
[the command contract](tests/README.md) for image, tree, data and list options.

The reference readers validate UTEF; they never apply changes, and never open the payload files that a change names.
Treat every stream, data file and text as untrusted input. Acceptance means that the format rules and any checks
against supplied files passed; UTEF itself does not prove that a program's claims about firmware are true.

## Read the example

Run these commands from the repository root. The Python reader needs no build step. The Go reader needs Go 1.22 or
later.

```bash
python3 -I python/utef-check.py examples/no_image.utef
go -C go build -o utef-check ./cmd/utef-check
go/utef-check examples/no_image.utef
```

In PowerShell on Windows, write `py -3` for `python3`, and call the program in Go `utef-check.exe` in both of its lines.

Each reader command prints this line and exits 0, even though the stream's `end` reports `wrong-file`:

```text
{"accepted":true,"content":"tree","items":0}
```

## Run the common tests

```bash
python3 -I tests/run.py python
python3 -I tests/run.py
```

The first command checks only Python; the second asks every implementation that is built. They check the examples
and generated valid, boundary and malformed streams. The [test guide](tests/README.md) explains the command
interface, expected answers, generators and differential tool.

## Repository map

| Folder | What is in it |
|---|---|
| `spec/` | the text that defines the format |
| `schema/` | the JSON Schema and [`make_schema.py`](schema/make_schema.py), which makes it from UEFITool's code |
| `examples/` | made-up streams, including the fixed suite in `writer/`; refusals are in `refused/` |
| `tests/` | expected reader answers and the scripts that ask the implementations |
| `python/`, `rust/`, `go/`, `cpp/`, `typescript/`, `c/` | reference implementations, each written from the text |
| `writer/go/` | deterministic writer of the fixed conformance suite |

## Implement or contribute

Each reader has a command `utef-check` as described in [the test guide](tests/README.md). It uses the
standard library of its language only, or says in its own README why it needs more. An image comes from somebody
else, so no stream may crash it, make it read outside of its data, or keep it busy without an end.

- Read the [normative text](spec/utef.md), [schema](schema/utef.schema.json) and [examples](examples/) together.
- Write implementations from the text, not by translating another reader. A disagreement is a finding: add an
  example before changing code.
- See the reader guides for [C](c/README.md), [C++](cpp/README.md), [Go](go/README.md),
  [Python](python/README.md), [Rust](rust/README.md) and [TypeScript](typescript/README.md).
  The fixed suite writer has its own [guide](writer/go/README.md).
- Follow [the contributor rules](AGENTS.md), including the 120-character line limit and the requirement that
  examples remain made up.

The format's versioning and resource-limit rules live in the [long text](spec/utef.md#changing-the-format) and
[its limits section](spec/utef.md#limits). UTEF is distributed under the [BSD-2-Clause license](LICENSE).
