# UTEF, the UEFITool Exchange Format

UTEF is how UEFITool, UEFIExtract, UEFIBuild, UEFIEmulate and other programs tell each other what is in a firmware
image, what to change in it, and what came of that. A stream is lines of JSON, and the bytes of the items lie in one
file beside it.

This repository is the common ground of all programs that read or write UTEF:

| Folder | What is in it |
|---|---|
| `spec/` | the text that defines the format |
| `schema/` | the JSON Schema of a line, with all fixed names, and the script that makes it from UEFITool's code |
| `examples/` | streams of each content, all about one small image. A reader has to refuse those in `refused/` |
| `tests/` | what a reader has to say about each example, and the script that asks the implementations |
| `python/`, `rust/`, `go/`, `cpp/`, `typescript/`, `c/` | reference implementations, each written from the text |

If the text and anything else here differ, the text is right, and the difference is a fault to report.

## An implementation

Each has a command `utef-check` that reads a file and says what it found, as described in `tests/README.md`. It uses
the standard library of its language only, or says in its own README why it needs more. An image comes from somebody
else, so no stream may crash it, make it read outside of its data, or keep it busy without an end.

    python3 -I tests/run.py             # asks all implementations that are built
    python3 -I tests/run.py python go   # asks these two
