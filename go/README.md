# The reader in Go

Written from `spec/utef.md` alone. It reads all five contents, needs nothing but the standard library of Go 1.22 or
later, never applies changes and never opens the payload files that they name.

    cd go
    go build -o utef-check ./cmd/utef-check
    go test ./...
    go test -run '^$' -fuzz FuzzRead -fuzztime 60s .
    go generate ./...       # after a change of the schema: writes names_gen.go

`go test -short` leaves out the limits of a whole stream, which need some hundred megabytes of made-up input.

| File | What is in it |
|---|---|
| `reader.go` | what other programs use: `NewReader`, `Next`, `Options`, `Result` |
| `lines.go`, `segments.go` | the bytes of a line, and where streams begin and end |
| `json.go`, `value.go` | the token rules, and the values of a line |
| `forms.go`, `fields.go`, `limits.go` | the value rules, what an object with fields has to be, and the limits |
| `stream.go` | the lines `start`, `end` and `problem`, and which kinds of lines a content has |
| `item.go`, `tree.go`, `order.go` | the items of a tree, their places and their order |
| `pointing.go`, `lookup.go` | objects that point to an item, and how that is found |
| `changes.go`, `filename.go`, `picks.go` | changes, the names of payloads, and the items that a change means |
| `outcome.go`, `run.go` | the lines of an outcome and of a run |
| `files.go`, `list.go` | the data file, the image, and the list that an outcome answers |
| `names.go`, `names_gen.go` | the fixed names. The second file is made from the schema by `internal/gennames` |
| `cmd/utef-check/` | the command that `tests/README.md` describes |

What the format leaves to a reader:

- **Names of payloads** in another form than NFC or with format characters are taken, as the standard library has no
  tables for NFC.
- **The bytes of joined data** are not compared with those of the image, and `resolved` lines not with the list.
- **The fallback** needs no bound, as it goes down the tree from item to item. Only the answer of `utef-check` can be
  much larger than its input: a list of changes can mean each item of a large tree in every line, and `found` has all
  of them.
