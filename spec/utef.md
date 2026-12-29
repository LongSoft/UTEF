# UTEF, the UEFITool Exchange Format, version 1

**Version 1.** This text is the definition of version 1. The short text that comes with UEFITool is derived from it, and
where the two differ, this one is right. Earlier drafts were never versions of the format, and **readers do not have to
accept streams with the earlier drafts' field names** — `version` stays 1. No stream with the field names of a draft was
ever emitted by a conforming writer, and a stream that carries one **in its old position** refuses — whether or not the
new name is also present: an `insert` change carrying `place` (now `position`), a patch object carrying `at` (now
`offset`), a change item carrying `section` (now `number`), a `code` line carrying `type` (now `code_type`), a `hob`
line carrying `type` (now `number`), a change item carrying `which` as an object with `number`/`of` (now a string), a
refusal `error` of `needs-version3` (now `needs-newer-version`). This is a refuse rule of its own, not a consequence of
the skip rules. The same names in their current positions (`place` on an item or pointing object, `at` on a range or
`inner`, `type` on an item) are ordinary valid fields. The rules of this text bind from the first implementation of
version 1; streams of earlier drafts may be refused forever. `version` is a whole number from 1 to 2^53 - 1, and a
writer gives a stream the lowest version that allows all of its lines (see [Changing the format](#changing-the-format)).

**The additive-name compatibility correction is part of version 1, not a version 2.** It corrects version 1
in place. An earlier edition of this text refused unknown item types and report words, so a reader written
from that edition refuses streams that are right under this correction. Only the open names and rules stated
below change; the draft-field-name refusals above and every unrelated rule stay as they are. From this
corrected text onward, the version's rules freeze again.

The format in which UEFITool, UEFIExtract, UEFIBuild and UEFIEmulate tell each other, and any other program, what
is in an image, what was found in it, what to change, and what came of it. It is made for programs and agents: one
JSON object per line for everything that is said, and one binary file for all bytes.

- **Schema:** `utef.schema.json` lists every kind of line, every field and the fixed values known to its
  writers. Together with this text it is the format: the schema guides writers and records both the frozen
  reader baselines and the growing name and kind lists; this text says what readers accept and do. **Rules
  and frozen baselines are versioned per stream version; open name and kind lists may grow within version
  1.** A stream is read by the rules and frozen baselines of its version, never by treating a later writer
  schema's enums as closed reader-refusal sets. Readers retain the rules and baselines of every version they
  accept. Same-version schema copies may add open names together with their initial item kinds, but may not
  change the meaning or kind of a name they share. A disagreement between text and schema is a bug in the
  format, to be fixed in both.

- **Examples:** `examples/` has a stream of each content, all about one small image, `examples/writer/` has a
  second set about an image of its own, and `examples/refused/` has streams that every reader supporting their
  content refuses. What a reader has to make of them is in [Tests](#tests). It also states what the files must satisfy.

## Terminology

These definitions are informative summaries; the referenced rules control acceptance and application.

- **Stream:** the per-stream JSONL unit under [Streams](#streams), including the stated leading, trailing and
  multi-stream segmentation cases.
- **Item:** a tree row describing firmware structure and its bytes under [Items](#items); a pointing object
  references an item and is not another tree row.
- **Place:** the computed list of byte ranges locating an item's bytes under [Places](#places); a path is only
  a hint.
- **Open name:** a literal name or report word in a field explicitly declared open under [Values](#values).
  A reader preserves and compares its source spelling even when unknown; open names do not make unknown line
  kinds or change instructions acceptable.
- **Frozen baseline:** the versioned rules, closed values and field-presence baselines used for acceptance.
  Later same-version writer schemas do not redefine them; see
  [Changing the format](#changing-the-format).
- **Growing kind:** the item classification assigned atomically with a newly known open type name for pointing
  and patches. A shared name's kind never changes, and field presence alone does not prove a kind.
- **Reader holdings:** the image, tree, list, data and payload inputs, and Unicode tables, available to a reader
  for a stream. Holdings, reader state and reader knowledge change acceptance only where
  [Decisions](#decisions) and the content rules say so.
- **Acceptance:** the per-stream verdict after framing, token, content and applicable holding and knowledge
  rules. It is not verification of every payload or permission to apply a list.
- **Application:** use of a `changes` list to modify an image, distinct from reading or re-saving it; see
  [Changes](#changes).

The key words "MUST", "MUST NOT", "REQUIRED", "SHALL", "SHALL NOT", "SHOULD", "SHOULD NOT",
"RECOMMENDED", "NOT RECOMMENDED", "MAY", and "OPTIONAL" are to be interpreted as described in BCP 14
[RFC 2119](https://www.rfc-editor.org/rfc/rfc2119) and
[RFC 8174](https://www.rfc-editor.org/rfc/rfc8174) when, and only when, they appear in all capitals, as
shown here. Most rules of this text are written without these words and are just as binding, including
rules written in lower-case words. Where a reader has a choice, the text says so, and
[Decisions](#decisions) lists these places.

## Streams

A stream MUST be UTF-8 text without a byte order mark. Each line MUST be exactly one JSON object and
MUST end with a single line feed; the last line MUST end with a line feed too. Whitespace MUST NOT
surround the object; inside the object only space and tab are permitted as token separators, and a
carriage return MUST NOT appear anywhere in the stream.

```
{"kind":"start","format":"utef","version":1,"content":"tree","program":"UEFIExtract",...}
{"kind":"item","path":"0.0.1","type":"file","subtype":"freeform","number":2,"at":544,"header":24,"body":41,...}
{"kind":"message","level":"info","code":"VOL-003","text":"...","item":{...}}
{"kind":"end","exit":"done","exit_code":0}
```

- **First line:** `start`. **Last line:** `end`. Without it the stream was cut off, and a reader refuses it.
- **Order:** in a tree, a message comes behind the item it is about, and in a run, a line comes behind the module
  it is about, and a `problem` line stands directly behind `start` and is followed only by `end`. Apart from
  these rules, the order of the changes within a list, the order of the patches within a change (both apply in
  list order), and the order of the inners in the data file, nothing else depends on the order of the lines, and
  nothing on that of the fields in a line.
- **Several streams:** behind the `end` of a stream the `start` of another one can follow, in a file as in a pipe,
  as from a program that goes on answering. The reader scans the input in one pass and classifies every line by
  **framing, by bytes, before any parsing**: a line is *framing-valid* when it begins with `{`, ends with `}`
  immediately before its line feed, and holds no carriage return anywhere (this excludes empty, whitespace-only,
  whitespace-padded and BOM-led lines). The classification, in precedence order:
  1. A **framing-invalid** line is a **segmentation violation**.
  2. A framing-valid line that is **over the line limit** (raw byte count, checked before any parsing), **over
     the depth limit**, or that the **token rules** refuse (syntax, `NaN`, `1e2`, out-of-range or signed numbers,
     duplicate keys, surrogates, unescaped controls, comments, trailing commas; LF and CR are never in this
     list — framing catches them first; invalid UTF-8 likewise) cannot be trusted to say what it is: it counts
     **neither as a `start` nor as an `end`** and is a **content refusal**. The checks apply in this order:
     framing, then the line-length limit (raw bytes), then parsing under the token rules with the depth limit,
     then the kind rule. Inside a stream it refuses its own stream only and spares the streams after it; behind
     an `end` the trailing rule below governs it like any other non-`start` line (warning class); as the first
     line of the input it leads a refused leading stream; in place of an `end` it makes the next `start` a
     segmentation violation.
  3. A line that passes all of rule 2 — framing-valid, within the line and depth limits, token-valid — whose
     `kind` field is present with the exact fixed value `start` or `end` counts as that `start` or `end` for
     segmentation; a `start` is legal only as the first line of the input or directly behind an `end`, and an
     `end` with no open stream is a segmentation violation — except before the first `start`, where the
     leading-region rule below governs every line, and behind an `end`, where the trailing rule below governs
     it like any other non-`start` line. Value-rule breaks inside such a line (another form of a field, an
     unknown fixed value) are content refusals of the stream it begins or ends.
  4. Any other line — `kind` missing, misspelled or of another form, or an ordinary content line — is read under the
     content rules: inside a stream it is content; behind an `end` it is a line that is not a `start`; as the first line
     of the input it leads the leading region. A missing or wrong-form `kind` is a content refusal. **Segmentation
     violations refuse the offending stream and everything after it, in files and pipes alike; complete streams before
     them stand**, and readers keep applying these rules while scanning any stream, refused or not, so a segmentation
     violation inside an already-refused stream refuses everything after it as usual. A reader may stop scanning at a
     read-time limit of the stream it is scanning, refused or not; everything behind that point is refused with it, and
     in a pipe the reader may close the input. **Every content refusal refuses only its own stream, and a `start`
     directly behind the `end` of a refused stream begins a new, legal stream.** Two regions are spelled out, with
     precedence: **behind an `end`, the trailing rule governs** — once a line that is not a `start` appears there
     (framing-invalid lines included), everything from that line to the end of input is one refused trailing stream,
     `start` lines inside that region do not begin streams, the complete streams before it read normally, and the input
     counts as accepted-with-warning. A trailing `start` whose stream is then cut off (no `end`) is a refused stream, an
     error, with everything after it — in every place (a writer that dies mid-stream and starts again in the same pipe
     cannot be told from two mixed outputs, so refusing is the safe side). **Inside a stream, a segmentation violation
     is an error** refusing the stream and everything after it. Lines before the first `start` are a refused leading
     stream: they and everything after them are refused, since a `start` among them cannot be told from garbage. A file
     or pipe of zero bytes contains zero streams and is accepted. A final line fragment without a line feed is treated
     as a line for the leading and trailing rules (it is framing-invalid, having no line feed to end with `}` before);
     inside an open stream it leaves the stream cut off (no `end`), a segmentation violation; with no stream open it is
     a leading or trailing region line as the rules state. Acceptance never depends on the transport, except that a
     `file` in `changes` needs a folder, which a pipe doesn't have. A reader takes the streams one by one; a program
     that wants only one refuses the second `start` and everything after it.

| Content | What it says | Written by | Meant for | Lines it may carry (besides `start` and `end`, which every stream carries) |
|---|---|---|---|---|
| `tree` | the items of an image, and the messages about them | UEFIExtract, UEFITool | UEFIEmulate | `item`, `message`, `problem` |
| `findings` | only messages | any program | UEFITool | `message`, `problem` |
| `changes` | what to change | UEFITool, any program | UEFIBuild, UEFITool | `change`, `problem` |
| `outcome` | what changes lead to | UEFIBuild | any program | `remark`, `resolved`, `refusal`, `question`, `note`, `log`, `message`, `problem` |
| `run` | what a driver did | UEFIEmulate | UEFITool, for its messages | `module`, `call`, `interface`, `variable`, `handler`, `access`, `code`, `hob`, `service`, `made-up`, `state`, `message`, `problem` |

**Reports and instructions.** `tree`, `findings`, `outcome` and `run` are reports: they say what is, or what
happened. `changes` are instructions. A program may support only some contents; which contents it supports is a
property of the program, not a field in the stream. A reader that does not support a content refuses a stream of
that content because of its `start` line and needs none of the content-specific rules for it. If the stream also
breaks the rules of [Streams](#streams), the reader may name that instead; what it means for the streams behind
it stays the same. This is an unsupported-content refusal, not a statement that the stream is wrong or has been
verified; no new `exit` value is needed for this case — a builder that is given a report as its list ends with
`wrong-list`. Unless the program takes only one stream, it follows the refused stream to its `end` by the rules of
[Streams](#streams) for classifying lines so that a later stream it supports can be taken; a program that takes
only one stream may stop there. Apart from those Streams rules, the content's line, field, fit and apply rules do
not apply to that unsupported stream. The agreement guarantee in [Limits](#limits) is per content: it holds among
readers that support the same content.

For a content the reader supports, a line whose `kind` is not in its content's column refuses the stream.
In particular a `message` never appears in `changes`, and a `remark` about a skipped change belongs to the
`outcome` the builder writes, not to the `changes` stream. `problem` is allowed in every content, under the rules
of Start and end.

### Start and end

| Field of `start` | What it is |
|---|---|
| `format`, `version` | `"utef"` and a whole number from 1 to 2^53 - 1, 1 for this text. Always there |
| `content` | one of the table above; a fixed name. Always there |
| `program`, `program_version` | who wrote the stream, such as `"UEFIExtract"` and `"0.42.0"`; Text. Always there in every content but `changes`; in `changes` they may be missing together or both present, never one alone |
| `image` | `{"sha256","size"}` of the whole image that the stream is about; both fields always there |
| `data` | the same for the data file, if one was written. Only in a `tree`, and only together with `image` |
| `list` | only in an `outcome`: `{"form","sha256"}` — the form (`"utef"` or `"text"`) and the hash of the changes list this outcome answers; `sha256` may be left out when the writer cannot compute it. Required whenever any line of the outcome carries `line` |
| `plan` | only in an `outcome`: the fixed value `true` when the run was a plan (`UEFIBuild --plan --utef`) that writes no image — any other value, `false` included, refuses the stream; the field is left out when there is no plan. Optional. With it, `new_image` and `written` never appear, and `done` without `new_image` is legal only with it |

| Field of `end` | What it is |
|---|---|
| `kind` | `end`. Always there |
| `exit` | the result in a word, see the table below; a fixed name |
| `exit_code` | the exit code of the program; a count number. Only together with `exit` outside `changes`; without `exit` there, or with either field in `changes`, it refuses the stream. The numbers differ between programs, the words don't; a program that keeps running after writing the stream, such as a window, writes `exit_code` 0 with `done` |
| `new_image` | `{"sha256","size"}` of the image that was saved, both fields always there. Only in an `outcome`, and exactly when `exit` is `done` and `start` carries no `plan`; in an `outcome` end, with any other `exit`, with `done` and no `new_image` and no `plan`, or with `plan`, it refuses the stream |

| `exit` | What it means |
|---|---|
| `done` | the work finished; in an outcome an image is always due then, so `done` requires `new_image` — unless `start` carries `plan`, when no image is due and `new_image` never appears |
| `wrong-arguments` | the program was called wrongly |
| `wrong-list` | the changes list has a mistake or names another image |
| `wrong-file` | a file could not be read or written, or a payload of the list isn't the one that its pins name |
| `refused` | the image would be damaged or has no room; no option allows it |
| `open-questions` | questions only the user can decide are open |
| `nothing-to-change` | the list changes nothing |
| `no-memory` | not enough memory |
| `ended-otherwise` | the program ended for another reason, such as an emulator stop |

- **The image** is named in `tree`, `findings` and `outcome`, unless a `problem` line says why there is none. A
  `run` names it whenever any of its lines points to an item. `changes` name it whenever a change points to an
  item by place (GUID-, volume-, region- and microcode-based changes need none). **If `start` names an image, the
  reader compares it before reading any further line.** A reader **has the image** when it holds bytes hashing
  to `image.sha256` of the size `image.size`: the image given for the stream, or bytes taken from a matching
  data file given for that stream or for its tree. **If the reader holds
  SOME image for this stream** (the user's open image, or bytes taken from a data file) **and the named hash/size
  differ, it refuses in every content**, compared before any further line is read. **If the reader holds NO image
  bytes**, a reader that only reads or re-saves may accept the stream unverified, and a reader that applies the
  stream refuses it. A reader that has the tree but not the image bytes does not refuse at the `start` for that
  reason alone: in `findings`, `outcome` and `run` it refuses only when one of its lines points to an item, and
  `changes` are accepted without fit checks. A reader that looks for items but has no tree follows
  [Pointing](#pointing-to-an-item). The data file of a `tree` stream does not give the image for streams behind
  it in the same input. Whether an image had to be named is checked at `end`.

- **`problem`** has a `text`: something kept the program from its work, such as a file that can't be read. It
  appears at most once, directly behind `start`, in any content, and is followed only by `end`; it excuses the
  absence of an `image`, never a mismatch, and no items, changes or run lines may follow it. It may accompany a
  named `image`; the `exit` rule below still holds. **Whenever a `problem` line is present outside `changes`,
  `end` carries an `exit` other than `done`. In `changes`, the `problem` refuses the list and `end` carries
  neither field.**
- **The result:** in every content but `changes`, `end` carries both `exit` and `exit_code`. In `changes`, `end`
  carries neither `exit` nor `exit_code`; either field refuses the stream.
- **An unfinished stream:** a `tree` whose `end` carries an `exit` other than `done` is refused unless it carries
  a `problem` line, which says why the work stopped (a `problem` line stands alone behind `start`, so such a
  tree has no items — the accepted `no_image.utef` shape). In `findings` and `run`,
  the lines before such an `end` stand and are read. An `outcome` is complete whatever its `exit`. A `changes`
  list that wasn't finished is refused, as [Changes](#changes) states. Streams of `findings`, `run` and `changes`
  with no lines between `start` and `end` are accepted, and so is an `outcome` whose `exit` needs no line.

## Values

| Value | Form |
|---|---|
| Size, offset, count | a whole number from 0 to 2^53 - 1, as a plain decimal integer |
| Number of a file or section type | a whole number from 0 to 255 (a header byte; text lists write it as two hex digits) |
| HOB type (`hob.number`) | a whole number from 0 to 65535 |
| SMI or notification number (`call.number`, `handler.number`) | a whole number from 0 to 2^53 - 1 |
| Address, or value of the processor or chipset | `0x` followed by 1 to 16 lower-case hex digits, no leading zeros; zero is `"0x0"` |
| Bytes | an even number of lower-case hex digits, two per byte: `"0001ff"` |
| Patch `find`/`write` | an even number of characters, each a lower-case hex digit or `.`, two per byte |
| SHA-256 | 64 lower-case hex digits |
| GUID | `^[0-9A-F]{8}(-[0-9A-F]{4}){3}-[0-9A-F]{12}$` |
| Fixed name | `^[a-z0-9]+(-[a-z0-9]+)*$`, such as `dxe-driver` |
| Message code | `^[A-Za-z0-9]+(-[A-Za-z0-9]+)*$`, such as `VOL-012` or `no-version` |
| `which` | `"all"`, or `N/M` with N and M decimal numbers from 1 to 2^53 - 1, N ≤ M, no leading zeros: `"2/3"` |
| Path | rows in decimal without leading zeros, each at most 2^53 - 1, joined by `.`: `"0.0.1"`; the root is `"0"` |
| Module `id`, and `module`/`provider` references | a whole number from 1 to 2^53 - 1 |
| `line` of an outcome | a whole number from 1 to 2^53 - 1 (it counts from 1) |
| `code.value` | an address-form hex string (`"0x…"`) |
| Boolean | `true` or `false`; for `allowed`, `false` is written, never left out (`plan` is not a Boolean field — it takes the fixed value `true` only) |
| Text | any string that isn't empty; limits count Unicode code points after escape decoding |

**Which fields use which form.** The Fixed-name form applies to `kind`, `format`, `type`, `subtype`, `packing`,
`region`, `content`, `exit`, `level`, `do`, `part` (`body` only), `position` (`before`, `after`, `into`), `status_name`,
and the run and outcome enum fields listed in their tables (`refusal.reason`, `error`, `risk`, `result` — `log.result`
and `coverage.result` alike —, `coverage.amount`, `coverage.by`, `list.form`, `change`, `what`, `ending`, `how`,
`where`, `role`). The Address form applies to `item.address`, `call.status`, `call.address`, `handler.function`,
`access.address`, `access.from`, `code.port`, `code.code_type`, `state.boot_mode`, `code.value`, the item field
`microcode` and the change item's `microcode`. The GUID form applies to `guid` where the kind of line lists it, to the
change item's `volume`, and to `wanted_for` on a `module` line. A `guid` field that a kind does not list is an unknown
field and is skipped outside `changes`; in `changes` it refuses under the unknown-field rule. The Bytes form applies to
`bytes`, `variable.bytes`, `hob.bytes` and `state.buffer`. `module` and `provider` are Module-`id` numbers. `allowed` is
a Boolean. The two `function` fields differ: `interface.function` is a count number, `handler.function` is an
Address-form hex string. Every remaining numeric field — item `at`, `header`, `body`, `size`, `times`, `exit_code`,
`missing`, `ignored_writes`, patch `offset`, range `at`/`size`, `inner.at`/`inner.size` — is a Size, offset, count
number; `line`, `version`, `tail`, `alignment` and `packed_size` are whole numbers from 1 to 2^53 - 1. `name`,
`variable.name`, `service.name`, `text`, `program`, `program_version`, `file`, `call.reason`, `ways_out` and `info` are
Text (`file` additionally bound by the path rules of Changes; the text limit applies to `info` too); image-sourced names
such as `"UEFI image"` are Text and never checked against the Fixed-name pattern. `guid` and `sha256` are strings with
the patterns of the Values table. `image`, `data`, `new_image`, `list`, `inner`, `place` ranges, `image_ranges`,
`coverage`, `patches`, pointing objects, `tried`/`in_the_way` (single objects, not lists), `items` (a list of pointing
objects on `remark` and `resolved`; a list of `{item, text}` objects on `question`), `causes` (a list of pointing
objects) and `written` (ranges of the new image) have the object forms their tables show.

The Fixed-name form governs spelling only. Whether a particular name is accepted is stated field by field
below; in particular `log.result` is open while `coverage.result` remains closed.

- **What isn't there** is left out. There is no `null`, no empty string, no empty list and no empty object — a
  value rule, so it binds known fields only: an unknown field that is skipped may carry any token-legal value.
  The exceptions are `bytes` of a HOB, `variable.bytes` and `state.buffer`, which can be empty. **Inside fields
  that begin with `x-`, any JSON value is allowed except what the token rules of the JSON profile forbid; `null`
  and empty values are allowed there.**
- **Fixed names** never change their spelling or lexical form, whatever programs show to people. Acceptance
  is field-specific below: a Fixed-name form is not by itself permission for a reader to accept every name.
- **Open item names outside `changes`:** a reader accepts a `type`, `subtype` or `packing` it doesn't know,
  including on the root and in pointing objects. It keeps the name exactly as written, compares it exactly as
  written for pointing and for the one-item-per-place-and-type rule, and never replaces distinct names with
  `unknown`. Whoever hands an open name on, to a caller or into another stream, gives it as written and can
  say beside it whether it is known. Re-emission preserves the source name; interpretation never rewrites it.
- **Frozen item-field rules:** the schema's `first-type` and `first-type-with-subtype` lists are the types
  and subtype requirements of the corrected version 1 publication, and never follow a later schema. For
  those types only, readers enforce which of `number`, `guid`, `microcode` and `subtype` are required or
  forbidden. A type in `first-type` but not in `first-type-with-subtype` may get its first subtype later;
  that subtype remains optional for old streams, never newly required. On every other type, readers check
  only the forms of these four fields and accept them present or absent, even when the reader knows the
  type's name and kind. `name` and `guid` exclude each other on every type. Writer schemas may be stricter;
  readers do not enforce writer-only requiredness.
- **Growing item kinds:** `kinds-of-items` records which types are files, sections, volumes and microcode
  updates for pointing and patches. This classification grows with the types a reader knows, atomically with
  their names, and is not the frozen `first-type` list. A schema addition that gives a new type a kind adds
  name and kind in the same step; a shared name's kind never changes. A field or a missing field alone never
  proves a kind.
- **Open report words:** `reason` and `error` of a `refusal`, `risk` of a `question`, `result` of a `log`,
  `how` of a `handler` and `ending` of a `call` accept later Fixed-name values except the draft names
  explicitly refused at the start, and preserve them literally. The draft `error` `needs-version3` is a known
  wrong value and always refuses, not an unknown word. An unknown word is none of the publication-time words
  named by a rule, and a later word does not activate a
  new condition without a new version. So an unknown `reason` has no `error`, an unknown `error` no `missing`,
  an unknown `how` no `guid`, and an unknown `ending` has `reason` and no `status` or `status_name`. The
  `exit`, `allowed` and `new_image` rules are unchanged for every `risk`: `allowed` reports permission already
  given, and a program restarting a builder asks its user before allowing a risk it doesn't know. A program
  summing or judging a report names unknown words and never counts them as good.
- **Every other fixed-name field stays closed:** an unknown value refuses the stream. For a closed field
  with an enum, the accepted set is that enum in the schema of the stream's version. It is frozen and does not grow
  within that version; lists enumerated in this text remain as written. This includes `kind`, `format`, `content`,
  `level`, `exit`, `role`, `what`, `interface.change`, `variable.change`, `access.how`,
  `access.where`, `coverage.amount`, `coverage.by`, `coverage.result` and `list.form`. `status_name` is not
  closed: any Fixed-name value was accepted there already. Unknown line kinds are always refused.
  Everything unknown in `changes` is refused as before, except `x-`
  fields; optional unknown fields outside `changes` are skipped under the ordinary rule.

- **Texts** are for people, and can be worded differently in any version. A text can come from the image: what
  can't be read as UTF-8 or UTF-16 becomes U+FFFD. So no reader looks for an item by its text, or reads facts out
  of one.
- **The same input gives the same output:** a stream's structure has no dates, nothing random and no absolute
  paths — a `changes` stream can name files relative to its own folder — so streams can be compared and kept.
  Text fields can contain anything (they are for people, and no reader acts on them), so the claim binds the
  structure, not the texts.
- **The name `at`** is an offset in these places: in an `item`, where its bytes begin in the data file; in a range
  of a `place`, in the image or in the `inner` named by the ranges before it; **in a range of `image_ranges`,
  always an absolute offset in the image**; in `inner`, where the unpacked data begins in the data file; in
  `written` of a `log`, in the new image. Fields that could be confused with these have names of their own: the
  `offset` of a patch, the `position` of an insert.
- **The name `number`** means: in an `item`, the type in the header of a file or section; in a change's `item`,
  the section type it selects; in a `hob`, the HOB type; in a `call` or `handler`, the SMI or notification number.
- **Hex case is a value rule,** not a token rule: byte, address and patch hex strings and SHA-256 are lower-case,
  GUIDs are capital, and this is checked on the known hex-string fields only, never on unknown or `x-` fields.
- **Arithmetic is exact.** Readers parse integers exactly and do all arithmetic on sizes and offsets — including
  sums such as `at + header + body + tail` — in exact integer arithmetic, never in floating point.

## ABNF value forms

This section is normative for lexical value forms after JSON tokenization. It does not replace the JSON
profile's duplicate-key, number-token, UTF-8, surrogate or framing rules, and a lexical match is not
field-specific acceptance. Numeric intervals, `N ≤ M`, empty-value rules and exceptions, open and closed
field sets, and draft refusals remain in [Values](#values) and the other cited rules. In particular,
`needs-version3` is lexically a fixed name but is always refused as the draft `error` value. Forms that
this grammar does not list, such as the name in `file`, are described in [Values](#values) and
[Changes](#changes).

```abnf
fixed-name = 1*lower-alnum *( %s"-" 1*lower-alnum )
lower-alnum = %x30-39 / %x61-7a
message-code = 1*code-alnum *( %s"-" 1*code-alnum )
code-alnum = %x30-39 / %x41-5a / %x61-7a
guid = 8upper-hex %s"-" 4upper-hex %s"-" 4upper-hex
       %s"-" 4upper-hex %s"-" 12upper-hex
upper-hex = %x30-39 / %x41-46
address = %s"0x" ( %x30 / nonzero-hex 0*15hex )
nonzero-hex = %x31-39 / %x61-66
hex = %x30-39 / %x61-66
bytes = *( hex hex )
patch-data = *( patch-char patch-char )
patch-char = hex / %s"."
sha256 = 64hex
which = %s"all" / positive-decimal %s"/" positive-decimal
path = decimal-row *( %s"." decimal-row )
decimal-row = %x30 / positive-decimal
positive-decimal = %x31-39 *dec-digit
dec-digit = %x30-39
```

The `bytes` and `patch-data` repetitions describe pair grouping only; they permit an empty string at this
lexical layer. The general no-empty rule refuses empty known values except for `bytes` of a HOB,
`variable.bytes` and `state.buffer`, and except inside `x-` fields as [Values](#values) states.
Change-item `bytes` and patch `find`/`write` have no exception. `positive-decimal` and `decimal-row`
describe decimal spelling without leading zeros; the numeric maxima, including at most 128 `path` rows, and
the `which` ordering comparison are semantic rules, not claims made by this grammar; the path-row limit is
in [Limits](#limits).

## The JSON profile

A stream is strict JSON, and the strictness is part of the format, so that readers supporting the same content refuse
the same streams of that content — except where this text marks a rule may-refuse, reader-state-dependent or
reader-knowledge-dependent (listed in [Decisions](#decisions)). The profile splits into **token rules**, which a real
JSON lexer enforces on every token of the line including inside skipped and `x-` fields, and **value rules**, which are
the forms of [Values](#values) and apply to known fields only. A scan of the raw text that does not skip string contents
is not enough. The readers in the common repository and their per-rule conformance vectors show how. Common libraries
that cannot be used unmodified include Python's `json` (keeps the last of duplicate keys, accepts `NaN`, `Infinity` and
unpaired surrogates), JavaScript's `JSON.parse` (keeps the last of duplicate keys, accepts unpaired surrogates, no depth
limit of its own) and Rust's `serde_json` (keeps the last of duplicate keys by default; Python's `json` and JavaScript's
`JSON.parse` also accept an unpaired surrogate escape such as `\ud800` alone) — any library that collapses duplicate
keys or number literals before user code runs, accepts `NaN`, a BOM or an unpaired surrogate escape, or has no depth
limit cannot read UTEF unmodified.

Token rules:

- No field twice in one object, at any nesting depth, compared on escape-decoded keys: `{"a":1,"\u0061":2}` has a
  field twice. Many JSON libraries keep only the last of two equal fields; a reader uses a parser that reports
  duplicates on decoded keys. A library that cannot do this cannot read UTEF.
- Numbers are plain decimal integer tokens from 0 to 2^53 - 1: no sign, no fraction, no exponent — including
  inside `x-` fields, whose own additions therefore cannot carry floats or negative numbers. This token rule
  bounds every number token (known, unknown and `x-` fields alike); value rules may narrow a known field
  further (`version` at least 1, `line` at least 1). After parsing, `1e2`
  and `100.0` are indistinguishable from `100`, so this rule is enforceable only at token level. All integers up
  to 2^53 - 1 are exact in a double and every larger integer rounds to at least 2^53, which is already too large —
  but readers still parse exactly, so that the boundary comparison and all arithmetic are exact.
- Strings are valid UTF-8 with paired surrogates; the escape of half a character, such as `\ud800` alone, is
  refused. Constants that are no JSON, such as `NaN` and `Infinity`, are refused.
- The grammar is RFC 8259 **restricted as the token rules state**: numbers are plain decimal integer tokens (no
  sign, fraction or exponent, which RFC 8259 allows), insignificant whitespace is space and tab only, none around
  the top-level object, and no byte order mark; there are no extensions: no comments, no trailing commas, no
  single-quoted strings, no unescaped control characters in strings — here "control character" means
  U+0000–U+001F as in RFC 8259 (leading zeros are already excluded by the RFC grammar).
- Framing is only the three byte tests of [Streams](#streams) (first byte `{`, last byte before the line feed `}`, no
  carriage return). A line is exactly one object and one line feed: no byte order mark, no whitespace around the object,
  no carriage return anywhere in the stream (inside the object only space and tab separate tokens), and a line feed on
  the last line too — the framing rules are checked at the raw-line stage as pure byte framing and count as segmentation
  violations, as [Streams](#streams) states; the other token rules (numbers, duplicates, surrogates, `NaN`, controls)
  are content refusals. **Only the line feed U+000A ends a line**; other Unicode line separators (U+0085, U+2028,
  U+2029) are ordinary characters inside strings and never end a line — a reader must not split lines with a helper that
  also splits at those (Python's `str.splitlines` does).

Writers emit only streams that pass these rules; the conformance tests check that. Because no whitespace may surround
the object, the first byte of a UTEF stream is always `{`, which is how [Commands](#commands) tell the two list
forms apart.

## Items

A line `item` for each item of the tree. The first item is the **root**: path `"0"`, `at` 0,
`header`+`body`+`tail` = `image.size` (the split is free — an update capsule's root carries the capsule header
as its `header`), no `packing`, no `inner` and no `alignment`, and a `place` of one range
`{"at":0,"size":image.size}` covering the whole image; the recomputation formula applies to the root too, so
its extent must equal `image.size`. The root's `type` may be any Fixed-name value, known or unknown; the
general root rules always apply, and type-specific rules apply only as [Values](#values) states. An item comes
behind the one around it, and items next to each other come in the order of their rows, which begin at 0 and
have no gaps. **The order of the tree** is that of the paths, compared row by row as numbers, with an item
before all that lie in it. Writers write item lines in this order. A reader accepts item lines only when each
item comes behind the item around it and siblings are in row order, without gaps, from row 0 on. Fallback ties
and `which` counts use this numeric path order, not the accidental order of lines. The `inner` of the items
follow each other in the order of the lines. Every item always carries `path`, `place`, `type`, `at`, `header`
and `body`; presence of `number`, `guid`, `microcode` and `subtype` follows the frozen and growing rules of
[Values](#values), not the reader's current writer schema.

| Field | What it is |
|---|---|
| `path` | the rows that lead to the item, from the root on: `"0.0.1"`. The root is `"0"` |
| `place` | where it lies in the image, see [Places](#places) |
| `type` | what it is, such as `volume`, `file` or `section`; any Fixed-name value, with the schema listing those known to its writers |
| `subtype` | its variant, such as `ffs2`, `dxe-driver` or `pe32`. Required exactly for `first-type-with-subtype`; optional as a first subtype on other `first-type` values and on later types; any Fixed-name value |
| `number` | the type in the header of a file or section, from 0 to 255. Required on the publication-time `file` and `section`, forbidden on other `first-type` values; on later types an optional opaque field with the same form |
| `guid` | allowed on the publication-time `file`, `volume` and `section`, forbidden on other `first-type` values; on later types an optional opaque GUID. On a `volume` it means an extended header. Writers include it whenever the item has one — a file, a volume with an extended header, a GUID-defined section, or the subtype GUID of a freeform section. It excludes `name` on every type, and pointing matches it only when present |
| `name` | what the tree shows as its name. Only for items without a `guid`, on every type; Text, and for a partition or an entry it comes from the image |
| `text` | what the tree shows next to the name, such as the name of a driver |
| `at` | where its bytes begin in the data file. For an item with an `inner`, this is its region in the **parent** space (for `chunks`, the region holding the pieces); the assembled data lies at `inner.at` |
| `header`, `body`, `tail` | the sizes of its parts, which lie one behind the other from `at` on. `tail` is left out if it is 0 — 0 is never written, and an explicit 0 refuses the stream |
| `alignment` | trailing alignment bytes that belong to the item, a whole number from 1 to 2^53 - 1; left out if 0 — 0 is never written, and an explicit 0 refuses the stream. The item's footprint is `header`+`body`+`tail`+`alignment`; `place` keeps its size without the `alignment`. Only on items, never on the root |
| `packing` | how the body is packed. The schema lists methods known to its writers; a reader accepts other Fixed-name values outside `changes` and preserves them literally |
| `inner` | `{"at","size"}` in the data file: where the items in it lie, if that isn't its body; for a joined item it holds all of the item's data in one piece, as the joined-data rule below states |
| `image_ranges` | one or two `{"at","size"}`, **always absolute offsets in the image, in image order** — strictly increasing `at`, non-overlapping ranges — exactly on the items whose nearest ancestor with an `inner` is an item of joined data, and on no other items; **image order is not the order in the `inner`: the continuation can lie before the item it continues, and which range comes first in the data follows from `continues`**; missing, more than two ranges, or another order refuse the stream. Beyond presence, count, order and bounds, readers don't refuse a stream for the values |
| `continues` | on the rest item of a split item, always there: a [pointing object](#pointing-to-an-item) naming the item whose data goes on here |
| `address` | where the processor sees its first byte; an Address-form hex string. Only if it has one address from the start on |
| `microcode` | the CPU ID that the header of a microcode update names, in the form of `address` (such as `"0x906ea"`). Required on the publication-time `intel-microcode` and `amd-microcode`, forbidden on other `first-type` values; on later types an optional opaque field that never proves the item kind |
| `coverage` | what hashes and signatures cover of it: a single object `{"amount","by","result"}`, with all three fields always there; `result` is the worst over all coverings, in the order `invalid` worse than `not-verified` worse than `valid`, and `amount`/`by` are those of the worst covering, ties broken preferring `signature` over `hash`, then `full` over `partial` |
| `info` | the text of the information panel, if it was asked for |

- **Writer markers and reader APIs:** a writer that knows a later type is a file or section emits its
  `number`, a volume with an extended header emits its `guid`, and a microcode update emits its `microcode`;
  the writer schema checks those rules. Readers accept those fields missing on later types and never infer a
  kind from presence or absence. Whoever hands an open name on, to a caller or into another stream, gives it
  as written and can say beside it whether it is known. Re-saving preserves the source names, and uniqueness
  and pointing compare them as written.

- **One item per place and type:** no two items of a tree have the same `place` and the same `type` name as written;
  distinct unknown names never collapse to one value. A writer ensures it, and a reader refuses a tree that breaks it.
  If an item has the place and the type of the one around it, the writer leaves it out, and its children and messages
  become those of the one around it. This is what lets every line point to an item without a `which`. **At most one item
  with an `inner` has any given place** (two items may share a place only when at most one of them has an `inner`), so a
  place prefix names at most one `inner` and the fallback compares ranges numerically, without any lookup.
- **Items in an item** lie in its `inner`, or in its body if there is none — never in its `header` or `tail`: a
  nonempty child's whole footprint lies within `[parent.at + parent.header, parent.at + parent.header + parent.body)`
  when the parent has no `inner`, and within the parent's `inner` range when it has one. An empty child may lie at
  the end of that body or `inner`, by the convention of [Places](#places). An `inner`, the `body` of a rest item
  and any item can have the size 0. Children of an item with
  `packing` and an `inner` lie in that `inner`; children of an item with `packing` and no `inner` lie in its body
  as it is, by the same rules as children of an item without `packing`. Children lie in offset order. A child that
  begins before the end of the one before it, or at the same offset as that one, is refused even when one of them
  is empty; an empty child right at the end of a neighbour with bytes is accepted. Their footprints — extent plus
  declared `alignment` — do not overlap. The bytes no footprint covers are gaps and are allowed, with or without
  `alignment`. Rows begin at 0 and skip no row.
- **The place of an item is computed, not declared, and its last range is exact for every item** — contiguous, `chunks`
  and joined alike. For an item whose bytes are contiguous, its `place` is the `place` of the nearest item above it that
  has an `inner`, followed by one range: its own extent (`header`+`body`+`tail`, without a declared `alignment`) inside
  that `inner`, at `at` minus the `inner`'s `at`. For an item directly in the image, the `place` is one range `{"at":
  at, "size": header+body+tail}` in the image. A `chunks` item's last range is its whole region in the parent space,
  `{"at": at − f, "size": header+body+tail}` — the pieces and the body data between them all lie within that extent,
  which is what differs from a contiguous item —, where `f` is 0 when the range is in the image and otherwise the `at`
  of the `inner` it lies in. A joined item and a rest item follow the formula for contiguous items. As no item around
  them may have an `inner`, their `place` is always one range in the image; that is a consequence of the formula and no
  rule of its own. A reader MUST recompute every `place` and MUST refuse an item whose `place` is not that of its bytes;
  **for every item, the ranges before the last must be exactly the place of the nearest ancestor with an `inner`**.
- **Packed data:** an item with `packing` and `inner` was unpacked. One with `packing` and without `inner`
  wasn't, and a message says why. A method the reader doesn't know keeps its literal name; a reader that
  keeps an interpreted view says in that view that the method is unknown. `unknown` is not a replacement
  spelling. Reading and re-saving need not interpret the method.

- **Packed without compression:** the bytes of `xor` data are combined with a key from the header of the item. Data
  in `chunks` lies in the body in pieces, in another order, with other data of the same body between the pieces
  (page headers, lists, checksums), and `inner` has the pieces put together; the item's region in the parent space
  is exactly its extent, pieces and the data between them alike. **For a `chunks` item, `inner.size` has no fixed
  relation to the item's size**: the assembled data can be smaller (headers and checksums left out, a last piece
  cut to its file's end, unreadable parts missing) or larger (bytes no piece has, such as omitted pages filled
  with FFh) than the item. A reader therefore checks no relation between `inner.size` and the item's extent and
  cannot rebuild `inner` from the tree alone; a writer that changes bytes in it must know the format.
- **Joined data and split items** appear only where no ancestor has an `inner`; a tree that needs otherwise is refused.
  An item with `inner` and with neither `packing` nor `continues` (and not the root) is a **joined item**: its data goes
  on at another place of the image. Its `inner` holds all of its data in one piece — its own bytes at its `place`
  followed by the continuation — so `inner.size` = `header`+`body`+`tail` + the `body` of its rest item (the size
  equation is enforced; that the inner's bytes equal the image bytes at the item's place and the rest item's place is
  checkable by streaming comparison when `data` is named and verified — readers may check it — and is a writer
  assertion, like `continues`, when no data file is held), and its `place` is the one range that the formula above
  gives. The continuation is also an item of its own — the **rest item** — which is a child of the item that contains
  those bytes in the image, has the same `type` as the item it continues (and a different `place`, or the invariant
  above refuses the tree), has `header` 0, `body` the whole continuation, no `tail`, no `alignment`, no `inner`, no
  `packing` and no children, has a `place` of one range in the image covering exactly those bytes, and always carries
  `continues`. An item that carries `continues` is a rest item, and the shape rules just stated are refuse rules, so the
  classification is not circular. Every joined item has **exactly one** rest item continuing it; a second one refuses
  the stream. `continues` must fit an item exactly (no fallback); the item named by `continues` has an `inner` and no
  `packing`, and the same `type` as the rest item. A cycle of `continues` is impossible under these rules — a rest item
  has no `inner`, so no rest item can be named — and a reader may still refuse one defensively. Once `continues` is
  resolved, readers need not check the `image_ranges` values calculated from it. Pointing and the fallback work on
  `place` only; `image_ranges` maps items back to image bytes and is not used to find them. **A writer that cannot
  represent a continuation as a rest item** emits the item without `inner`, without the children that lie in the
  continuation, and with a `message` of level `warning` and code `items-left-out` saying what was left out; the item
  then reads as an ordinary contiguous item.

### The data file

The image as it is, and behind it the data of each `inner`, in the order of the item lines, without anything between
them; the last `inner` ends exactly at `data.size`. When `data` is named and no `inner` exists, `data.size` must
equal `image.size`. These data-file rules also apply to a `tree` with a `problem` that names `data`: a wrong or
missing file refuses it, and with no items `data.size` is `image.size`.

- An `at` is classified by the space of its place's **last** range, not by its numeric value: an item whose last
  range lies in the image has its `at` in the image (an extent-0 item at exactly `image.size` belongs to the
  image); every other `at` lies in the `inner` named by the ranges before the last — unpacked or joined data.
- **Every range of a `tree` lies within its own coordinate space**, under the one convention of [Places](#places) — **a
  range lies within a space of size S when `at` ≥ 0 and `at` + `size` ≤ S**, an empty range included, at `at` = S too —:
  the first range of a `place` within the image (size `image.size`, by the convention above), each further range within
  the size of the `inner` that the ranges before it name through the tree structure (never a place lookup — see
  [Places](#places)), `image_ranges` within the image, and `inner` ranges and item extents within the declared data-file
  layout — the real data file when `data` is named, otherwise the layout implied by the contiguous `inner` ranges behind
  the image. A range beyond its space refuses the stream. In a pointing object outside a `tree` the bound is lighter, as
  Places states.
- The data file is bound to a stream **as the pair is presented to the reader**: the reader is told which data file
  accompanies which stream (by the name convention below, or by an explicit given file), and the hash and size in `data`
  verify that pair. Several streams in different stream files may name identical `data` — the same bytes — and one
  matching data file may serve all of them. **The rule is on the result, not the mechanism: the bytes a reader uses are
  the bytes it verified** — who opens a file again verifies it again. Keeping the bytes in memory (read whole, verify
  those bytes, use those bytes) or verifying per stream are conforming ways to get there; holding the file open alone
  does not satisfy the rule on platforms where another writer can modify the file in place. The data file of a stream
  file named N lies beside it, named N.data unless the writer named it otherwise (`--data FILE`); a stream written to
  standard output has no default data-file name — the writer names it with `--data FILE` — and a stream read from a pipe
  has none unless the reader is given one. The name is a convention, not the binding. A stream that carries `data` is
  refused when an earlier stream in the same stream file or pipe, refused or not, already carries `data`; a first stream
  without `data` does not prevent a later one from carrying it. The data file must be a regular file — checked WITHOUT
  blocking (stat/lstat before the open, or a non-blocking open followed by `fstat`: opening a FIFO must never wait for a
  writer), with `fstat` confirming after opening — and all reads from it are bounded at the declared `data.size` — a
  short read, or any byte beyond it, refuses the stream. A data file that no stream names is ignored (a reader may warn
  about it); only a stream that names `data` and whose file is missing or mismatched is refused.
- When `data` is present, the reader refuses the stream if the data file is missing, has another size or hash, if the
  first `image.size` bytes of it do not hash to `image.sha256`, or if the `inner` ranges are not exactly contiguous
  behind the image in the order of the item lines, ending exactly at `data.size`. A reader hashes a large file in parts,
  or reads it whole and hashes those bytes; the rule above holds in both cases. When no `data` is present, every `at` is
  the one it would have in the data file, and ranges beyond the image are hypothetical: contiguity is checked against
  the declared layout, taking the end of the last `inner` as the implicit `data.size` — itself capped like `data.size` —
  and bytes cannot be checked. Readers never allocate or map from declared sizes without a verified data file.

### Places

A path and an `at` only hold for the same image and the same version of the program that wrote them. A `place` is
meant to hold for every version, and for every program that can unpack the data the same way — writers treat that
as a goal, not a promise. When a reader's tree differs, [pointing](#pointing-to-an-item) says what happens:
findings fall back, changes are refused.

`place` is a list of ranges, each with `at` and `size`, and with all three parts of the item in it:
1. The first one is in the image.
2. Each further one is in the `inner` of the item that the ranges before it name — exactly the place of the
   nearest ancestor that has an `inner`, as [Items](#items) states. **Range chaining always resolves through
   the tree structure**: the `inner` named by the ranges before a range is the `inner` of the nearest ancestor
   with an `inner`, identified by the item's position in the tree (its `path`), never by a place lookup — a
   place alone can name two items (place+type is what is unique), so only the structure identifies the space.

```
"place":[{"at":120,"size":421},{"at":100,"size":686}]
```

This item has 686 bytes at the offset 100 of what the section at the offset 120 of the image is unpacked to.

**Bounds, per range in its own coordinate space.** One convention everywhere: **a range lies within a space of size S
when `at` ≥ 0 and `at` + `size` ≤ S** — the whole half-open range, so an empty range is within any space, including at
`at` = S. In a `tree`: the first range of a `place` lies within the image (size `image.size`, by the convention above);
each further range lies within the size of the `inner` that the ranges before it name through the tree structure (never
a place lookup — see above); an `inner` range and every item's `at` and footprint lie within the data file — the real
one when `data` is named, otherwise the layout implied by the contiguous `inner` ranges behind the image; `image_ranges`
lie within the image; `written` of a `log` lies within `new_image.size`. An item may have extent 0; its place range then
has size 0. In a pointing object outside a `tree` (`findings`, `outcome`, `run`, `changes`, a message): when the stream
names an image, the first range lies within the image (size `image.size`, by the convention above); further ranges are
only checked as valid numbers — a finding may point into data the reader did not unpack, and what fits no item goes to
the fallback, or refuses the list in `changes`. A range beyond its bound refuses the stream. This bound is stated here
and in the data-file section; the refuse list references this one.

### Pointing to an item

Every line that points to an item does it with the same object:

| Field | |
|---|---|
| `place`, `type` | always there. An item and the one around it can have the same place, but not the same type too |
| `guid` | writer guidance: include it whenever the item has one. Readers match on `guid` only when the pointing object carries it |
| `path` | a hint for people only; readers ignore it, and it can be missing. It must have the Path form but need not begin with 0; readers ignore its value, so a wrong one changes nothing |

When a stream names an image or the reader was given one for it, a reader that holds a tree compares that
image's `sha256` and `size` with the `image` of the tree's `start`, without needing image bytes. On a mismatch
the tree is not a tree of the image, and the no-tree rule applies.

If `start` names an image, the reader has already compared it before reading any further line (see Start and end) and
refuses on mismatch, in every content. A reader that looks for items then looks for the item with this place, this type,
and this GUID if the pointing object carries one. A rest item counts as an item of its own in every search: a GUID that
both parts of a file have fits two items. At most one item fits, by the invariant of [Items](#items); a reader that
looks for items and has no tree of the image refuses a `findings`, `outcome` or `run` stream whose lines point to items.
One that only reads or re-saves the stream looks for none, and needs no tree. **Fit checks on a `changes` stream are
made at read time whenever the reader holds BOTH the tree AND the image of the image the stream names — or was given
both for a stream that names none** — and a fit failure refuses the stream; a reader holding only one of the two accepts
the stream without fit checks (this state-dependence is listed in [Decisions](#decisions)); a reader that applies the
list needs the tree and the image either way and checks again at apply time.

- **Literal item names:** exact lookup compares `place`, `type` and any `guid` as written. An unknown `type`
  outside `changes` is accepted and is never normalized before comparison. The fallback below still ignores
  type and GUID. `changes` applies its stricter unknown-name and risky-tree rules below.

- **Findings, outcomes and runs:** if no item fits exactly, the reader applies the fallback. A candidate item contains
  the pointed place when its `place` has **exactly as many ranges** as the pointed place, **the ranges before the last
  are equal** to the pointed ranges at the same positions — equal prefixes resolve through the tree structure to the
  same `inner` (range chaining is structural, as [Places](#places) states), so the last ranges lie in one coordinate
  space; comparing offsets across different inners would be meaningless — **and the last pointed range lies inside the
  candidate's last range** (ranges are half-open `[at, at+size)`; an empty range is contained when its `at` lies within
  the candidate's range, ends included). If no candidate qualifies, the reader drops the last range of the pointed place
  and tries again, down to one range. The root always fits a single range that lies in the image when a reader looks for
  items and has both the tree and the image of the image named by the stream, so the fallback always ends with an item.
  When the stream names no image and the reader holds none for it, a pointing object is not resolved: its first range is
  unbounded (as [Places](#places) states), and the stream is refused at `end` where an image was required. Among the
  candidates it takes the one with the smallest size of **its own** last range (the candidate's place), then the one
  that comes last in the order of their paths, compared row by row as numbers. The fallback ignores type and GUID: the
  line is about something in that item, and can so point to a few bytes in it. Readers bound the fallback's work as they
  see fit (100,000,000 candidate checks per stream is the recommended bound; one check is one (pointed place, candidate
  item) containment test at one retry level). This is an implementation-defined resource bound, not a refusal criterion:
  any refusal threshold here would depend on the reader's own tree, which the agreement guarantee forbids — see
  [Decisions](#decisions). At the bound, a reader that looks for items and has both the tree and the image of the image
  named by the stream answers with the root item for that line — the fallback's last resort — and may record a warning;
  the bound itself remains implementation-defined. A `findings`, `outcome` or `run` stream that points to an item and
  names no image is refused anyway.
- **Messages in a tree** are written by a program that has the tree itself. One that carries `item` must fit that
  item exactly and come behind it; the fallback does not apply to them, and a message about an item that no item
  fits exactly, or that comes before its item, refuses the stream. One without `item` is a general note and may
  stand anywhere in the stream.
- **Changes:** the item has to be there exactly. If none fits, or another number than `which` says (one without
  it, any but zero with `all`), the whole list is refused —
  with the one exception of a `patch` by GUID without `which`, below. Fitting items are counted in the order of
  their paths, compared row by row as numbers, for `which`. **The items of all changes are looked for in the image as it
  was before the first change, and apply-time fit checks use that same image and tree.** The patch byte-state
  rule is in [Changes](#changes).

## Messages

A `message` always carries `level`, `code` and `text`.

| Field of `message` | What it is |
|---|---|
| `level` | `info`: a fact, nothing is wrong. `warning`: something unusual, unknown, or that can't be checked. `error`: data that contradicts itself or its format; a fixed name |
| `code` | says which message it is, such as `VOL-012` (see `common/messages.md`) or `no-version`. It is fixed for the program that wrote the stream, and other programs can use the same one for something else, except `items-left-out`, which every program writes with the same meaning: something that belongs in the stream is missing. A reader acts on a code only together with a `program` name it knows, except that it acts on `items-left-out` in every program; the codes of other programs are text for people |
| `text` | |
| `item` | what it is about, if it is about one item |
| `module` | only in a `run`: the `id` of the module instance the message is about, when several modules share one item |

A finding of any program is such a line. It can be in every content but `changes`.

## Changes

A line `change` does what a line of a list of changes does. Both forms have the same semantic outcome: a change
that fits nothing (except a GUID patch without `which`, which is skipped with an info remark) or a count that
doesn't match means the list changes nothing and the problem is reported; in
UTEF a reader that holds the tree AND the image refuses the stream and says why (fit checks are made at read
time whenever the reader holds the tree of the image the stream names — both are required, since places are
meaningless without the right image; a reader holding only one of them accepts without fit checks, as
[Pointing](#pointing-to-an-item) and [Decisions](#decisions) state), in a text list the builder reports a problem of
the line and changes nothing. The rules of application are in `changelist.md` and are imported into this text
below. In both forms, a GUID patch that fits nothing and a `find` that matches nothing are reported in a
`remark` of level `info`, with `line` when the builder knows the list line and without `line` when the remark
concerns the whole list. The generic `note` of `changelist.md` maps to a UTEF `remark`, never to the kind
`note`. All places are found first and written from the first to the last, `at` finds each item whose `place`
is a single range that begins there, GUID `18` finds freeform sections too, a line feed ends a line, and `O:`
counts from behind the header,
in hex in text lists.

A `change` always carries `kind`, `do` and `item`.

| Line of a list | `do` | Other fields |
|---|---|---|
| `replace` item file | `replace` | `item`, and exactly one of `file` or `bytes` |
| `replace` item `body` file | `replace` | the same with `"part":"body"` |
| `insert before`, `after`, `into` item file | `insert` | `item`, `position` with one of the three words, and exactly one of `file` or `bytes` |
| `remove` item | `remove` | `item` |
| `keep` item | `keep` | `item` |
| GUID type patches | `patch` | `item`, and `patches` |
| `image` SHA-256 | | `image` in the line `start` |

A field that is not listed for a line's kind or `do` refuses the list: `part` only with `replace`, `position` only
with `insert`, `patches` only with `patch`, `file` and `bytes` only with `replace` and `insert` and never both,
and `sha256`/`size` only together with `file`, never with `bytes`. Each object of `patches` carries `write` and
exactly one of `find` or `offset`; both or neither refuses the list. The `item` of a change is **exactly one** of
the six forms below (`which` only on the first five); a mixture such as `{"guid":…,"region":…}` refuses the list.

- **`file`** names a payload file relative to the folder of the stream. **Writers write the name in Unicode NFC and
  never emit a format character (category Cf)**: U+00AD, U+0600–U+0605, U+061C, U+06DD, U+070F, U+0890–U+0891, U+08E2,
  U+180E, U+200B–U+200F, U+202A–U+202E, U+2060–U+2064, U+2066–U+206F, U+FEFF, U+FFF9–U+FFFB, U+110BD, U+110CD,
  U+13430–U+1343F, U+1BCA0–U+1BCA3, U+1D173–U+1D17A, U+E0001, U+E0020–U+E007F. Readers take the bytes as they are and
  **may** refuse a name that is not in NFC or contains a Cf character — a reader that checks Unicode refuses it; one
  without Unicode tables may accept it. Byte limits apply to the UTF-8 bytes of the name: at most 255 bytes per segment
  and 4096 bytes in total, excluding the base folder; a reader may also refuse a name its filesystem cannot open — such
  further refusals are filesystem-level, may vary between platforms, and are not part of conformance. The name is split
  on `/`; a segment that is empty, `.` or `..`, that ends in a space or a period, that consists only of dots and spaces,
  or that is a reserved device name (`NUL`, `CON`, `PRN`, `AUX`, `CONIN$`, `CONOUT$`, `CLOCK$`, `COM1`–`COM9`,
  `LPT1`–`LPT9`, and the superscript forms `COM¹`, `COM²`, `COM³`, `LPT¹`–`LPT³`, case-insensitively in ASCII only
  (A–Z/a–z), with any extension — the stem is the segment up to the first `.`, with trailing dots and spaces stripped
  from the stem, so `NUL.a.b` and `nul .txt` are reserved and `x.NUL` is not) refuses the list, and so do a backslash, a
  colon, a control character (here: any character of Unicode category Cc — C0, C1 and DEL — which is a file-name rule,
  not the JSON profile's meaning), and a leading `/`. A stream read from a pipe has no folder and refuses `file` unless
  the reader was given a base folder. **`bytes`** are the data themselves. **`sha256` and `size`**, each independently
  optional next to `file`, pin what the file must contain. The lexical rules constrain the name only. **Containment** —
  the payload lies inside the base folder, and from that open folder on **no component of the name is a symbolic link, a
  junction or another reparse point that stands for another name, whatever its target; a file that a cloud folder
  fetches when it is opened is no link** — on Windows these are the name-surrogate reparse tags
  (`IsReparseTagNameSurrogate`), and cloud placeholders are not among them — is required of **every** program that
  opens, previews or creates a payload file named by a `changes` stream, whatever the list's origin, with a race-free,
  containment-checked resolution. The base folder itself is opened first, and **its own path may hold links**, as the
  user or the program chose it (on macOS `/tmp` and `/var` are symlinks). The POSIX calls implement exactly this rule
  and are examples, not the rule: an fd-to-fd `openat` walk with `O_NOFOLLOW` on every component including the last
  (`O_DIRECTORY` on the intermediate ones), or `openat2` with `RESOLVE_BENEATH|RESOLVE_NO_SYMLINKS`; any such link
  inside the base folder refuses the list. A platform without these calls uses its equivalent, or the program refuses
  `file` payloads and allows only `bytes` — that fallback is unconditional, a rule of the format and not of a program
  class. Hardlinks are optional hardening: a program **may** also refuse a file with `st_nlink != 1`; this is not
  conformance. Sidecar files are created containment-checked as well (`O_CREAT|O_EXCL|O_NOFOLLOW` per component, never
  following symlinks). **Pins are verified when the payload is opened, at the latest before any change is applied; a
  reader that never opens payload files does not refuse on pins**, and a reader refuses a mismatch before applying
  anything. A program that opens payload files opens each once, requires a regular file — checked WITHOUT blocking
  (stat/lstat before the open, or a non-blocking open followed by `fstat`: opening a FIFO must never wait for a writer)
  — refuses one whose actual size exceeds 4,294,967,296 bytes (checked with `fstat` before reading — apply-time),
  verifies any pins on that same open file before applying anything — the bytes a reader uses are the bytes it verified
  (who opens a file again verifies it again; holding the file open alone does not suffice where in-place modification is
  possible); if it cannot do that, it refuses `file` payloads and allows only `bytes`. Writers should put larger
  payloads into pinned files rather than `bytes` — advice, not a rule; the line limit is the bound.
- **Payload file failures:** a payload file that cannot be read, whose pins do not match, or whose actual size is
  more than 4,294,967,296 bytes ends with `exit` `wrong-file`. A mistake in the pin's shape or value, including
  pins with `bytes` or a declared size above 4,294,967,296, remains `wrong-list`.
- **`patches`** is a list of `{"find","write"}` for `P:` and `{"offset","write"}` for `O:`, at most 64 patches per
  change and 4096 per stream. `offset` is a decimal number counted in the body of the section — "the section's data"
  means this body — from its first byte behind the header; text lists write it in hex with the same base. Lengths of
  `find` and `write` are in bytes: the number of characters divided by two, dots included — a `.` stands for one hex
  DIGIT, half a byte (`4.` is one byte whose lower digit is free, `..` one free byte), as patch files have always worked
  and `changelist.md` has it. `.` in `find` and `write` stands for any digit, or for one that stays as it is; in an `O:`
  `write`, and in the bytes of a `write` beyond its `find`, a `.` keeps that digit of the byte at that place as the
  writes before it left it (the original body for the first patch). In the find-portion of a `P:` `write` (its first as
  many bytes as `find` has), a `.` keeps the digit of the body byte at that offset at the moment that match is written —
  after any earlier overlapping writes; the matches of a patch are looked for in the body as the patches before it left
  it, before this patch writes anything. **Application:** a `P:` patch looks for its `find` in the section's body — a
  match lies entirely within the body; one that would extend past its end does not match — and writes `write` over
  **every** place that fits — all matches, looked for before the patch writes, so they may overlap, and **written in
  increasing offset order**; an `O:` patch writes at `offset` in the body. Both write into the body only, never into the
  header or tail; a `write` may be longer or shorter than its `find` and overwrites, so the size of the section stays,
  and neither may write past the end of the body. A `find` that fits nowhere is no mistake: the line gets a `remark` of
  level `info` in the outcome, with `line` when the builder knows the list line, and the rest is applied. The patches of
  a section apply in the order of the list. A patch sees the original body and what earlier patches of the list wrote,
  never the data of a `replace`. A section is changed by its patches or by another change, not by both, and the same
  holds for every item: a `replace` or `remove` of an item can't be done together with another `replace` or `remove`, or
  with a `patch`, of the same item or of one that lies in it, in either order: `wrong-list`. A `keep` of an item can't
  be done together with a `remove` of the same item, or with a `replace` or `remove` of one that it lies in:
  `wrong-list` too. A `patch` that changes no byte, as it fits nowhere or writes what is there already, doesn't count.
  After the last one the builder corrects the checksum of an ACPI or Video BIOS table in the section, as [Checksums of
  tables](#checksums-of-tables) says. Older lists that patch the checksum too go on working. Bounds are checked when the
  change is applied, not when the stream is read, and **a patch that would write past the end of the body refuses the
  whole list at apply time: the builder applies nothing and writes an outcome with `exit` `wrong-list` and a `remark` of
  level `error` per failing line**. A `find` longer than 4096 bytes is refused at read time, and total `find` bytes per
  stream are capped at 1 MiB, also at read time (both are sums over the stream's own `find` strings). Total `P:`
  comparison work per stream — the sum over (patch, section) applications of the size of the body searched times the
  length of `find` — is capped at 2^36 byte-comparisons; this cap needs the tree and the image, so it is checked **only
  at apply time**: a list that would exceed it is not applied, and the builder writes an outcome with `exit`
  `wrong-list`. Implementations should use an efficient searcher; the cap bounds the work any conforming searcher must
  do.
- **`which`** is a field of the item object of a `change`, allowed exactly on the five forms below and refused anywhere
  else in `changes` — a pointing-object item never carries it, because its `type` already disambiguates. In a pointing
  object of any other content it is an unknown field and is skipped under the ordinary skip rules. Its values are
  `"2/3"` for the second of three, or `"all"`. Without it exactly one item has to fit; with `N/M` the number of fitting
  items must be exactly M; with `all` any number but zero. A count that doesn't match, or zero fitting items, refuses
  the whole list — with the one exception below.

The `item` of a change is one of these (`which` may be added to the first five):

| Item of a list | `item` |
|---|---|
| GUID | `{"guid"}` |
| GUID type | `{"guid","number"}`, with the section type as a number: 16 for a PE32 image |
| `volume` GUID | `{"volume"}` |
| `region` name | `{"region"}`, with the fixed name of the subtype |
| `microcode` CPU ID | `{"microcode"}`, such as `"0x906ea"` |
| any item, by place | a [pointing object](#pointing-to-an-item); its `path` is a hint only |

**What the forms select.** The classes here are the growing `kinds-of-items`, not the frozen `first-type`
list, and no class is inferred from a field alone. `{"guid"}` selects files only. `{"guid","number"}`
selects a section of this type whose nearest file above it has this GUID, however deep it lies in it. When
`number` is 24 (`18` in a text list), a freeform section with this GUID of its own in any file also fits;
`changelist.md` gives GUID type lines the same meaning, so conversion maps directly in both directions.
`{"volume"}` is a volume whose extended header has this GUID. `{"region"}` finds only items whose literal
`type` is `region` and whose `subtype` has this name; a new region gets a new `subtype`, never a type of its
own. Region values in UTEF are Fixed-name values, and a text list has the names that UEFITool shows.
Converters match region names case-insensitively, except for four explicit renames, not case folds: `DevExp1`
is `dev-exp1`, `DevExp2` is `dev-exp2`, `10GbE1` is `tgbe1`, and `10GbE2` is `tgbe2`. These four mappings are
exceptions to case-insensitive matching. `{"microcode"}` fits a known microcode item whose `microcode` field
is equal — checked at read time like the other forms, with the same rules for `which`. A `microcode` field on
padding or on an unknown type is never enough. AMD has two forms of the ID: only the change can have the long
form (such as `"0xa20f10"`), while the field in the tree always has the short one (such as `"0xa210"`); from
short to long: `((id >> 8) << 16) | 0xf00 | (id & 0xff)`. This holds for `amd-microcode` only. Only the header
counts: the processors an Intel update lists in its extended signature table are neither in the field nor
found by a change.
A bare `{"path"}` is not an item of a change: a path holds only for the writer's own tree, so a change names
an item by place and type, never by path alone. A change with a pointing object needs `image` in the line
`start`; the GUID-, volume-, region- and microcode-based changes need none.
- **Unknown names and risky trees in `changes`:** a list that names a type or region the reader doesn't know
  is refused. When the reader holds both the tree and the image for fit checks,
  **every form except a place with a known type**
  is also refused if the tree has an item whose type the reader doesn't know and that carries `number`,
  `guid` or `microcode`, or if a section lies in such an item without an item of the file kind between the two.
  “Known” here
  means the reader's growing name and kind lists, not `first-type`. This deliberately broad rule can refuse
  an unrelated change rather than make six readers implement different ownership guesses. A patch by place
  additionally requires the section kind in the growing classification. A newer reader that knows the name
  and kind may accept a list an older reader refuses; it must resolve exactly the items these rules select,
  never a wrong item. Readers that accept use the same literal names and fit rules.
- **Reading a list is not applying it:** the place-and-known-type exemption above concerns only this
  read-time refusal, and a program that applies a list refuses it if that needs something that it doesn't
  know, such as how to pack the data around an item.

- **A `patch`** is for sections only: its `item` is a GUID with `number`, or a pointing object of a section; any other
  item refuses the list. A patch line without `2/3` or `all` is the exception: it changes every section that fits, and
  none is no mistake. In UTEF this is a GUID patch without `which`; with `2/3` or `all`, the ordinary `which` rules
  apply, so zero fits refuses the list. This is the only change that may fit nothing: then the line is skipped, with a
  `remark` of level `info` in the outcome, with `line` when the builder knows the list line, and the rest of the list is
  applied. **A GUID patch without `which` that fits several is applied to all of them**. Every other change that fits no
  item, or more than one without `which`, refuses the whole list. **A `patch` with a pointing-object item has no
  text-list form: converters refuse the conversion with a remark** rather than re-expressing it as GUID type plus
  `which`.
- **A builder that refuses a list** — at read time or at apply time — applies nothing and writes an outcome
  with `exit` `wrong-list`, or `wrong-file` if the reason is a payload file that can't be read or isn't the one that its
  pins name, with a `remark` of level `error` per line it could read that refused.
- **A list that contains more than one `start` line** — in a file or a pipe, with each `start` counted
  normatively as a line that legally begins a stream under the classification of [Streams](#streams)
  (framing-valid, within the line and depth limits, token-valid, `kind` exactly `start`, in a legal position) —
  is refused as a whole (`exit` `wrong-list`): no single list is meant, and nothing is applied. **For a
  changes list this rule takes precedence over the per-stream leading/trailing rules of [Streams](#streams):**
  the whole input is refused, not just the region after the first violation. Lines behind an `end` that are no
  `start` are the refused trailing region; the outcome says so in a `remark` of level `info` without `line`,
  and the list before them is applied.
- **A list without an `end`, or with a `problem` line, wasn't finished and is refused.** A `changes` end
  carries neither `exit` nor `exit_code`; either field refuses the stream.
- **Back into a text list:** a change with a pointing object whose place is in the image becomes `at` with the offset
  and, when several items begin there — items whose `place` is a single range that begins at that offset —, a `which`
  **in the text line** naming the pointed one among them (computed from the converter's own tree — the UTEF item itself
  never carries `which`); one whose place reaches into unpacked or joined data becomes `item` with its path from the
  converter's own tree. The GUID-, volume-, region- and microcode-based changes map directly, and `start.image` becomes
  an `image` line with its `sha256` alone, as the text form has no size; on the way back, `size` comes from the
  converter's own image file or, when it has no image file, its tree's `start.image`. The image file or tree must have
  the SHA-256 of the list's `image` line, if there is one; a list without an `image` line gets both hash and size from
  there if one of its changes needs them. If the required image identity is absent or differs, conversion is refused
  with a remark. A text `at` or `item` line is converted into UTEF by resolving it against the converter's tree of the
  image named in the list, the `which` being consumed by that resolution; an `at` line that fits several items without
  `which`, a text `at`/`item` line whose count does not match (one with `all` becomes a change for each item that fits),
  a pointing object that fits no item exactly in the converter's tree, or any conversion with no tree available, is
  refused with a remark. Text lines that a text reader skips (a GUID line without patches) are dropped with a remark,
  and a malformed patch is dropped with a remark while the other patches of its line are kept, as the text form reads
  them. **Payloads convert as the text form holds them:** a `file` payload becomes the file name relative to the list's
  folder (a name breaking the `file` rules refuses the conversion with a remark); a `bytes` payload becomes a numbered
  sidecar file beside the list (`changes.txt.1.bin`, …, as `changelist.md`'s Saved lists says) and the text line names
  that file; a sidecar is recognized on back-conversion by its name (`<list-file-name>.<N>.bin` beside the list);
  converting back, the sidecar file becomes `bytes` when it fits the line limit, otherwise a `file` naming the sidecar
  with its `sha256` and `size` as pins. Pins do not survive the text form, and converters say so; rewrites preserve `x-`
  fields and every open name the content allows verbatim — item `type`, `subtype` and `packing`, and the six report
  words; an interpreted `unknown` view never replaces the source name. `changes` still refuses what it does not know.
  Byte, address and patch hex strings are lower-case in UTEF (GUIDs stay capital); text hex digits are case-insensitive,
  and region names are case-insensitive except for the four explicit mappings above, and converters write upper-case hex
  in text lists. For a text list read from a pipe, the `list` hash is of the exact bytes read through the line feed
  where reading stopped; for a list given as single command-line words, it is of the unambiguous encoding defined in
  [Outcomes](#outcomes) — the words behind the program's name, without the image and without `-o`/`--output` and its
  operand (each word as its UTF-8 bytes preceded by its byte length in decimal and a colon) — and the base folder for
  their `file` names is the working directory; a writer that cannot compute the hash leaves `sha256` out.

### Checksums of tables

A builder keeps the checksum of two kinds of tables right when a `patch`, or a `replace` with `part` `body`, changes
the section that has the table as an item in it. It does so only if

- the bytes that the checksum covers added up to 0 modulo 256 before the change, with the checksum among them, and
- the new bytes hold a table of the same kind at the same place, by the conditions below.

Then the checksum gets the value with which these bytes add up to 0 modulo 256 again, whatever the change wrote
there. There is no other start value. In all other cases the checksum stays as the change leaves it: many tables are
wrong already as their vendor made them. All numbers are little-endian, and all offsets count from the start of the
table.

| Table | What makes it one | Checksum | Bytes that it covers |
|---|---|---|---|
| ACPI | It fills the section. Four characters out of `A`-`Z`, `0`-`9` and `!`, then its size in 32 bits, which is that of the whole body, and isn't there a second time at offset 8. `FACS` has no checksum | the byte at 9 | all of the table |
| Video BIOS | `$VBT`, then the name of the platform in 16 characters, which isn't empty. The table's size is in 16 bits at 24, and at 28 is the offset of its data in 32 bits, which begin with `BIOS_DATA_BLOCK ` and lie in the table | the byte at 26 | as many bytes as the table's size says |
| Video BIOS in a block | A block of 4096 bytes that begins with `F0 F6 50 97`, and has the name `VBT` at 16, filled up with zeros. The table begins at 32 in it | the byte at 26 of the table, which is at 58 in the block | all of the block |

One exception: if the change leaves 0 in the checksum of an ACPI table, and it was something else before, it stays 0.
Firmware fills in the checksum of a table that comes with none.

## Outcomes

An outcome points to the items of the image as it was before the changes. With `exit` `refused` it carries one `refusal`
line or more, one for each thing that stands against the image (two changes that both lack room give two lines, both
`reason` `build` with `error` `no-room`), and may carry questions beside them. Its `start` carries `list` whenever any
line carries `line`. A `list` of form `"utef"` refers to the list input, whether it came from a file or a pipe. For form
`"utef"`, more than one `start` line, **as counted in Changes** (a line that legally begins a stream under the
[Streams](#streams) classification), refuses the outcome when the reader holds the list. With `sha256`, the list has to
have one whole stream with this hash: the stream's bytes from its `start` up to and including the line feed of its
`end`, whether the input came from a file or a pipe, and `line` numbers count within that stream, or from the first line
of the input when there is no whole stream. Without `sha256`, nothing more is compared. A builder leaves `sha256` out if
the list has no whole stream, because it was cut off or its first line is no `start`; a reader must not refuse a right
outcome for that reason. For an input with more than one `start` line, the builder writes the form `"text"` with the
hash of the whole input, as no single list is meant. For form `"text"` the hash is of the whole file, or of the exact
bytes read through the line feed where reading stopped for a list from a pipe. For a list given as single command-line
words, the hash is of an unambiguous encoding of **the words behind the program's name, without the image operand (the
first word behind it that is neither an option nor the operand of one) and without `-o`/`--output` and its operand**
(every other word, flags included, is hashed): each word as its UTF-8 bytes preceded by its byte length in decimal and a
colon, concatenated in order (so `"ab"`, `"c"` hashes the bytes `2:ab1:c`). A reader that does not hold the list accepts
it unverified. A reader that holds it applies the rules above: for form `"utef"`, the start-count rule always and the
hash when present; for either form, no `sha256` means no hash comparison.

| Kind | Fields | What it is |
|---|---|---|
| `remark` | `level`, `text`, `line`, `items` | something about a line of the list or about the list as a whole: `level` is `info` (something skipped) or `error` (a mistake) — `warning` is not allowed on a `remark` and refuses the stream; always carries `level` and `text`; `line` is present when the remark concerns one known list line and absent when it concerns the whole list, including a trailing-region remark; `items` is a list of pointing objects |
| `resolved` | `line`, `items` | the items that a line of the list means; appears exactly for list lines that resolved to at least one item (a writer rule; readers holding the list and tree may check it), and then always carries `line` and `items`, a list of pointing objects — a skipped line carries only a `remark` |
| `refusal` | `reason`, `error`, `missing`, `tried`, `in_the_way`, `ways_out` | why the image can't be saved; always carries `reason`; one for each thing that stands against the image, several allowed with `exit` `refused`; `missing` is a count number and may be 0 |
| `question` | `risk`, `text`, `allowed`, `items` | what only the user can decide; always carries `risk`, `text` and `allowed` |
| `note` | `text`, `item` | anything else worth knowing; always carries `text` |
| `log` | `result`, `text`, `item`, `causes`, `written`, `packed_size` | what the build did, if the log was asked for; always carries `result` and `text`; `causes` is a list of pointing objects, `written` ranges of the new image checked against `new_image.size` whenever `new_image` is present — without `new_image`, `written` refuses the stream — `packed_size` a whole number from 1 to 2^53 - 1, the size of the whole item, with its header, after its data was packed again — present exactly when the item's data was packed again in this build, and then always above 0; missing otherwise, never 0 |

- **`line`** counts from 1. In this format the line `start` is one; for a list given as command-line words every
  word is line 1 (the whole list is one line); in a text list every line of the file counts,
  including comments and empty lines; lines are separated by a line feed. The `list` field of `start` says which
  form the numbers refer to, and an
  outcome whose lines carry `line` without `list` refuses the stream.
- **`refusal.reason`** has the publication-time values `build`, `not-parsed`, `other-tree`, `new-message`,
  `not-linked`, `container` and `pfr-capsule`; later Fixed-name values are accepted and preserved. **`error`**
  says more about the reason `build`, appears only with that literal reason, and has the publication-time
  values `no-such-item`, `other-size`, `overlapping`, `items-dont-fill`, `not-packable`, `no-room`,
  `size-too-large`, `places-change`, `not-placeable`, `has-to-stay`, `linked-two-ways`, `other-boot-block`,
  `other-unpacked-size`, `overwrites-itself`, `unusable-stream` and `needs-newer-version`. Later values are
  accepted except the draft names explicitly refused at the start; `needs-version3` always refuses. An unknown
  or later `reason` is not `build` for this condition, so it has no `error`. **`missing`**
  is the count of bytes a change lacks and appears only with the literal `error` `no-room` or
  `size-too-large`; an unknown or later `error` has no `missing`.
- **`tried` and `in_the_way`** are single objects (not lists), each with an `item`, a `text`, or both; the
  `items` of a `question` are a list of such objects.
- **`question.risk`** is the name that `--allow` takes: its publication-time values are `broken-hash`,
  `unverified-hash`, `recovery`, `moved-target`, `wrong-checksum`, `own-file`, `start-order`, `volume-version`
  and `larger-window`; later
  Fixed-name values are accepted and preserved. `allowed` reports whether the user already gave that permission
  — `false` is written, never left out. The `exit`, `allowed` and `new_image` rules below hold for every risk,
  known or not. With a question that isn't allowed there is no new image. A program that starts a builder again
  never allows a risk it doesn't know without asking its user.
- **`log.result`** has the publication-time values `changed`, `not-packed`, `copied`, `kept`, `right-now`,
  `replaced`, `packed`, `moved`, `grown`, `linked`, `inserted`, `removed`, `not-linked`, `unaligned`,
  `renewed`, `passed`, `reordered`, `widened`, `shrunk`, `other-header`, `new-version`, `stays`, `tried`,
  `failed` and `unchanged`; later Fixed-name values are accepted and preserved. A later value activates no new
  condition without a new version.
- **`ways_out`** is text for people, like every text: no reader acts on it. Fixed names for ways out would need
  a new version.
- **`exit` and the lines:** an outcome whose `exit` is `refused` carries one `refusal` line or more, one for
  each thing that stands against the image, and may carry questions beside them; one whose `exit` is
  `open-questions` carries at least one `question` with `allowed` false and no `refusal`; one whose `exit` is
  `done` carries no `refusal` and no `question` with `allowed` false (an allowed question may still be
  recorded); an outcome with any other `exit` may carry both. These rules are identical for known and later
  risk words.
- **Judging a report:** a program that sums up a report or judges by it names the words it doesn't know and
  never counts them as good. A later word receives the same conditional treatment as an unknown one until a
  new version gives it new meaning.

## Runs

A run carries at most one `state` line.

| Kind | Fields | What it is |
|---|---|---|
| `module` | `id`, `role`, `item`, `text`, `wanted_for` | a driver that ran; always carries `id` and `role`. `role` is `main` or `needed`; `wanted_for` is a GUID, only with `needed`. No two `module` lines share an `id` |
| `call` | `module`, `what`, `guid`, `number`, `ending`, `status`, `status_name`, `address`, `reason` | how a call ended; always `module`, `what` and `ending`. `what` is `entry`, `notification` or `handler`; `notification` requires `guid`, `handler` may carry `guid` for a handler registered by GUID, and `entry` carries no `guid`. A notification without a GUID (SignalEvent, CheckEvent, WaitForEvent or a timer) is a `message` line, not a `call`. Publication-time `ending` values are `returned`, `loop`, `waits`, `fault`, `limit`, `reset` and `exit`; later Fixed-name values are accepted. Only literal `returned` carries `status` (Address-form hex) and no `reason`, with `status_name` only beside `status`; every other ending, known or not, carries `reason` and no `status` or `status_name`, and both or neither refuses the stream. `address` is an Address-form hex string |
| `interface` | `change`, `guid`, `module`, `provider`, `function`, `times` | what happened to a PPI or protocol; always carries `guid` and `change`. `change` is `installed`, `removed`, `found`, `called`, `missing`, `unmet`, `waited-for` or `stand-in`. `provider` is the driver it belongs to. When the field is present, it must be named by an earlier `module` line; without the field, the emulator made the interface. `function` is a count number |
| `variable` | `module`, `guid`, `name`, `change`, `bytes` | the use of a variable; always carries `module`, `guid`, `name` and `change`. `change` is `read`, `missing`, `written` or `deleted`; `name` is Text and `bytes` may be empty |
| `handler` | `module`, `how`, `guid`, `number`, `function` | an SMI handler that the driver registered; always `module`, `how` and `function`. Publication-time `how` values are `guid`, `any`, `software`, `sleep`, `io-trap`, `timer`, `gpi`, `power-button`, `standby-button` and `usb`; later Fixed-name values are accepted. Only literal `how` `guid` requires `guid` and forbids `number`; every other how has no `guid` and may have `number`. `function` is an Address-form hex string |
| `access` | `module`, `how`, `where`, `address`, `size`, `from`, `times` | an access of an SMI handler to memory outside of SMRAM (`where` is `outside`) or to the communication buffer (`buffer`), by the code at `from`; always carries all seven fields. `how` is `read`, `write` or `run`; `address` and `from` are Address-form hex strings |
| `code` | `code_type` or `port`, `value` | a status code, or a value written to a port for a display; always carries `value` (an Address-form hex string) and exactly one of `code_type` or `port` (both Address-form hex strings) |
| `hob` | `number`, `bytes`, `module` | a HOB that the driver left, without its header; always carries `number` and `bytes`; `bytes` may be empty and `module` names the driver when known |
| `service` | `name`, `module`, `times` | the use of a service; always carries `name` (Text) and `times` |
| `made-up` | `text`, `times` | what the emulator answered without knowing it; always carries both |
| `state` | `boot_mode`, `ignored_writes`, `buffer` | what was left at the end; always carries `boot_mode` (an Address-form hex string) and `ignored_writes` (a count number); `buffer` may be empty |

Every run line that names a `module` or `provider` names one that an earlier `module` line has named, and a
conditional field appears only where its condition holds (`wanted_for` only with `role` `needed`, `guid` only
where the table requires or allows it, `number` in a `call` only with `what` `notification` or `handler`
(optional in both — presence is restricted, absence is legal), `number` in a `handler` never with the literal
`how` `guid` and otherwise only when the program knows it and it is at most 2^53 - 1 (a missing `number` means
not known or too large), `status_name` only with `status`). A field the tables require under a condition is
missing while its condition holds (`guid` with `what` `notification` or the literal `how` `guid`); a violation
refuses the stream. Every ending other than the literal `returned`, known or not, requires `reason` and forbids
`status` and `status_name`; every how other than the literal `guid`, known or not, forbids `guid`. The other
run fields keep their closed value sets.

- **A verdict** about a driver has to look at `made-up` and at interfaces that are `unmet`, `missing` or a
  `stand-in` too: they say how much of the result rests on the emulator.

## Rules for readers

The content-specific rules below apply to a content the reader supports; an unsupported stream follows the
**Reports and instructions** rule in [Streams](#streams) instead.

- **Refuse** a stream as a whole, and say why, if
  - a violation of the stream segmentation of [Streams](#streams), classified there in precedence order
    (framing-invalid line; `start` out of position; stream without an `end`; leading region; trailing region
    behind an `end`) — every segmentation violation refuses the offending stream and everything after it, in
    files and pipes alike, complete streams before it stand; behind an `end` the trailing rule governs (one
    refused trailing stream, reported as a warning, the streams before it read normally, input accepted with
    warning); a file of zero bytes contains zero streams and is accepted. Token-rule, value-rule and limit
    violations are content refusals and refuse only their own stream;
  - in a content the reader supports, a line has no `kind` field, has a `kind` the reader doesn't know, or has a
    `kind` that doesn't belong to the stream's `content` — unknown kinds are never skipped;
  - its `format` is another one, or its `version` is not a whole number from 1 to 2^53 - 1, or is higher than the
    reader's; lower versions are accepted, and each stream is read by the rules text and frozen baselines of its own
    version; open name and kind lists may grow within a version as [Changing the format](#changing-the-format) states;
  - it doesn't name the image where it has to, names an image whose hash/size differ from an image the reader
    holds for this stream (refused in every content, compared before any further line is read), or names an image
    the reader does not hold at all when the reader applies the stream or looks for an item on a line that points
    to one. The image may be taken from a matching data file given for that stream or its tree, not from a `tree`
    stream's data file for streams behind it in the same input;
  - a `findings`, `outcome` or `run` stream whose lines point to items is read by a reader that looks for items but
    has no tree of the image (a reader that only reads or re-saves looks for none and needs no tree);
  - a field that is always there is missing (the per-kind lists above), a field the kind lists (or that is always there)
    has another form than this text says — form checks apply to listed fields only; unlisted fields are skipped outside
    `changes` as stated —, one of the nine structural fields appears where its kind, `do` or content doesn't list it —
    this list is exhaustive: `data` only in a `tree` start and only together with `image`; `list` and `plan` only in an
    `outcome` start; `line` only on the outcome kinds that list it (`remark`, `resolved`); `new_image` only in an
    `outcome` end and exactly with `exit` `done` and no `plan`; `image` only in a `start`; `module` only on the run
    lines that list it (`call`, `interface`, `variable`, `handler`, `access`, `hob`, `service`) and on run messages;
    `continues` only on rest items; `alignment` only on items and never on the root — every other field a kind doesn't
    list is skipped like an unknown one outside `changes`, and refuses the stream in `changes`; a stream carries a
    draft's field name in its old position (the positions are enumerated in the version note above), whether or not the
    new name is also present; a field is there, or missing, against a condition that [Values](#values), [Items](#items),
    [Outcomes](#outcomes) or [Runs](#runs) states for it, including the frozen `first-type` and
    `first-type-with-subtype` rules for item fields, the global `name`/`guid` exclusion, and the unknown-word conditions
    for reports. An `end` outside `changes` lacks `exit` or `exit_code`, an `end` in `changes` carries either of them,
    or a fixed value is unknown in a field that [Values](#values) keeps closed;
  - a **token rule** of [the JSON profile](#the-json-profile) is broken — in every token of the line, including
    inside skipped and `x-` fields (value rules apply to known fields only);
  - an item comes twice, before the one around it or out of the order of the rows; a `tree` carries no `item` line and
    no `problem` line; the first item is not the root as defined above or carries `packing`, `inner` or `alignment`; an
    item path doesn't begin with the `0` of the root; rows begin above 0 or skip a row; two items have the same place
    and type, or two items with an `inner` have the same place; children overlap (footprints including declared
    `alignment`), a child begins before the end of the one before it or at the same offset as that one, even when one of
    them is empty (an empty child right at the end of a neighbour with bytes is accepted), children lie out of offset
    order, or lie in their parent's `header` or `tail` instead of its body or `inner`, or a message of a tree comes
    before the item it is about; an item doesn't lie in the one around it, its `inner` is not contiguous behind the
    image in the order of the item lines ending exactly at `data.size` (or at the implicit end when no `data` is named),
    a range reaches beyond its own coordinate space as [Places](#places) states, or its place isn't that of its bytes as
    [Items](#items) computes it; `image_ranges` appears where it isn't allowed, is missing where it is required, has
    more than two ranges, or is not in image order (strictly increasing `at`, non-overlapping); a joined item's
    `inner.size` is not `header`+`body`+`tail` plus its rest item's `body`; a joined item or a rest item (together: a
    split item) has an ancestor with an `inner`; a joined item has no rest item or more than one; a `continues` doesn't
    fit exactly, names an item without `inner`, with `packing`, or of another `type`, or the item carrying it has a
    `header` other than 0, a `tail`, an `alignment`, an `inner`, a `packing` or children; the root carries `packing`,
    `inner` or `alignment`;
  - the data file is missing though `data` is named, is not a regular file, has another size or hash than `data`, its
    first `image.size` bytes don't hash to `image.sha256`, or a read from it is short or reaches beyond the declared
    `data.size`; `data` is named with no `inner` and `data.size` != `image.size`; a `plan` carrying any value but
    `true`; or a stream that carries `data` when an earlier stream in the same stream file or pipe — refused or not —
    already carries `data`;
  - a line of a run is about a module or provider, in a field that its kind lists, that no line before it has named, two
    `module` lines share an `id`, a `call` carries both or neither of `status` and `reason` as its `ending` requires, a
    `call` carries `number` without `what` `notification` or `handler` or lacks `guid` with `what` `notification`, or
    carries `guid` with `what` `entry`, a `handler` lacks `guid` with `how` `guid` or carries `number` with `how`
    `guid`, a `code` line carries both or neither of `code_type` and `port`, a run carries a second `state`, an outcome
    whose `exit` is `refused` carries no `refusal`, one whose `exit` is `open-questions` carries no `question` with
    `allowed` false or carries a `refusal`, one whose `exit` is `done` carries a `refusal` or a `question` with
    `allowed` false, a `log` carries `written` without `new_image`, an `end` outside `changes` lacks `exit` or
    `exit_code`, `program` and `program_version` appear without each other, or a message of a tree is about an item that
    no item fits exactly;
  - a `changes` stream whose `end` carries `exit` or `exit_code`, or that carries a `problem` line;
  - a `problem` line appears twice, not directly behind `start`, is followed by anything but `end`, or is present
    outside `changes` while `end` carries no `exit` or `exit` `done`; a `tree` whose `end` carries an `exit` other than
    `done` and no `problem` line; an outcome carries `line` without `list`, a `list` hash that mismatches the list the
    reader holds, a `list` of form `"utef"` whose input holds more than one `start` line, as [Changes](#changes) counts
    them, or a `new_image` with a `plan` in `start`;
  - in `changes`: anything unknown but fields that begin with `x-` — a kind, a field, a fixed value — a change that fits
    no item, or another number of items than `which` says, or than one without it (but not a `patch` by GUID without
    `which`: one that fits nothing is skipped, one that fits several is applied to all) — checked at read time whenever
    the reader holds BOTH the tree and the image, as [Pointing](#pointing-to-an-item) states; a reader holding only one
    of the two accepts without fit checks. Apply-time fit checks use the image and tree as they were before the first
    change —, a bare `{"path"}` item, an `item` that is not exactly one of the six forms, a `patch` whose item is not a
    GUID with `number` or a pointing object of a section, a patch object without `write` or with both or neither of
    `find` and `offset`, more than 64 patches in a change or 4096 in a stream, a `which` on a pointing object or with
    another form than [Values](#values) says, pins next to `bytes` or without `file`, a `size` pin above 4,294,967,296
    (read-time, the declared number), a `find` longer than 4096 bytes or total `find` bytes over 1 MiB (both read-time),
    a `file` that breaks the path rules or lacks its folder — and, in a reader that checks Unicode, a `file` that is not
    in NFC or contains a Cf character; at apply time, two changes that can't be done together, as [Changes](#changes)
    says, a patch that would write past the end of the body, or total `P:` comparison work over 2^36 byte-comparisons —
    the builder applies nothing and writes an outcome with `exit` `wrong-list`;
  - a stream or line is beyond the read-time limits of [Limits](#limits). Pins are verified when the payload is opened,
    at the latest before any change is applied; a reader that never opens payload files does not refuse on pins. Work
    within the limits is not a refusal criterion; the apply-time caps of [Limits](#limits) bind only an applying
    builder, which writes an outcome with `exit` `wrong-list` when they would be exceeded; resource exhaustion beyond
    the caps is implementation-defined and outside conformance.
- **Skip** fields the reader doesn't know, outside `changes`. Unknown fields are not covered by the refuse rule
  above. Skip fields that begin with `x-` everywhere, in `changes` too; the rationale and the residual risk are
  recorded in [Changing the format](#changing-the-format) under Own additions. Open names are not skipped or
  normalized: the reader keeps their literal source spelling, compares the source spelling, and preserves it on
  re-emission; a reader that keeps a separate interpreted/known view records in that view whether each name
  is known. A fixed name in a closed field is refused, not skipped.

- **Never skip anything else in `changes`:** an unknown kind, field or value could be a condition, and a change made
  without it could be a wrong one. The whole list is refused, also if the unknown is in an object of a line, or in
  `start` or `end`.
- **Trust nothing:** a stream can come from anywhere. A reader MUST check every size and offset before using it, in
  exact integer arithmetic. A text can have control characters, which a program MUST take out before it prints it to a
  terminal, and an agent MUST NOT take any text of a stream as an instruction. A `file` in `changes` is constrained by
  the path rules only in its name: containment — the payload inside the base folder, and from that open folder on no
  component a symbolic link, junction or other reparse point that stands for another name, whatever its target (a cloud
  folder's fetched file is no link; the base folder's own path may hold links) — needs a race-free, containment-checked
  resolution in every program that opens a payload file named by a `changes` stream, whatever the list's origin (POSIX
  examples, implementing exactly this rule: an fd-to-fd `openat` walk with `O_NOFOLLOW` on every component including the
  last, or `openat2` with `RESOLVE_BENEATH|RESOLVE_NO_SYMLINKS`); hardlinks are optional hardening (`st_nlink == 1`).
  Such a program opens a payload once, requires a regular file, verifies any pins on that same open file before applying
  anything; if it cannot, it refuses `file` payloads and allows only `bytes`. Parsed structures can exceed the input
  size several-fold, and a `P:` search costs the size of the body times the size of `find` per patch; readers bound
  derived memory and work accordingly, and never allocate from declared sizes without a verified data file.
- **The schema** guides what programs write and records the fixed values known to them; this text says what
  readers accept and do. Its `first-type` and `first-type-with-subtype` lists are the frozen reader baseline;
  `type` and `kinds-of-items` grow with the names and initial kinds known to writers and readers. A reader
  doesn't refuse a line because its schema copy lacks an optional field or an open name, or because copies
  differ within those growing lists. It follows the frozen baseline and the rules above, not a closed enum in
  a later writer schema. Shared names keep their meaning and kind. The meanings of closed fixed values that
  this text doesn't explain are defined by the program that writes them and must be written down here before
  another program acts on them; open names carry no such permission to act. Same-version field additions inside
  nested objects **outside `changes`** (pointing objects in `findings`/`outcome`/`run`, `coverage`) rest on
  writer judgment that readers cannot verify; that is an accepted residual risk. Inside `changes` — including
  `patches` objects — any new field needs a new version, because old readers refuse unknown fields there.
  Because readers skip fields a kind doesn't list outside `changes`, a same-version addition is safe as long as
  it doesn't reuse a name this text restricts by name, or a value-conditional name, for a different meaning.

## Limits

Readers bound what they take, and writers stay within the bounds, so that readers supporting the same content refuse the
same streams of that content — except where this text marks a rule may-refuse, reader-state-dependent or
reader-knowledge-dependent (listed in [Decisions](#decisions)). **Read-time limits** (every reader refuses beyond them):
a line of at most 1,048,576 bytes of UTF-8, excluding its line feed; a stream of at most 1,000,000 lines and at most
268,435,456 bytes including line feeds, however it arrives (per stream, so that acceptance never depends on whether the
stream arrives in a file or a pipe); a line nesting at most 64 objects and arrays deep, the line's own object counting
as depth 1; a `place` of at most 32 ranges; a `path` of at most 128 rows, each row at most 2^53 - 1; a text of at most
65,536 Unicode code points after escape decoding; `image.size`, `data.size`, `new_image.size`, a payload `size` pin and
the implicit end of the last `inner` of at most 4,294,967,296 bytes each; at most 64 patches per change and 4096 per
stream, total `find` bytes per stream at most 1 MiB, each `find` at most 4096 bytes; a `file` name of at most 255 UTF-8
bytes per segment and 4096 bytes in total. **Apply-time caps** (they need the tree and the image, so they bind only an
applying builder, which writes an outcome with `exit` `wrong-list` when they would be exceeded): total `P:` comparison
work per stream — the sum over (patch, section) applications of the size of the body searched times the length of `find`
— at most 2^36 byte-comparisons and patch bounds against the body. Every line, including the last, ends with a line
feed. Writers should put larger payloads into pinned files rather than `bytes` — advice, not a rule. **A writer never
writes a stream that breaks a limit:** it shortens an over-long text by cutting it at a code-point boundary (after
escape decoding, so the line stays token-valid) and appending `...`. Start and end need no special rule: their texts
cannot get that long within the limits. In a `tree`, the first item that has no room and every item behind it are left
out, so no row gap appears, with a `message` of level `warning` and code `items-left-out` at the nearest written item
above. In `findings`, `run` and `outcome`, a writer leaves out either only the lines that have no room, or the first of
them and everything behind it. What remains still follows every rule of this text: a line that names a module is left
out together with the line of that module, and an outcome keeps the `refusal` or `question` that its `exit` asks for,
with a shorter text if need be. One `message` of level `warning` and code `items-left-out`, without `item`, says so. In
`changes`, the writer writes no list, or an unfinished one, and never a shorter one that looks whole. Neither the code
nor the `message` is ever a `note`. A reader that concludes anything from what isn't there looks for this code first.
The writer then truncates the data file at the end of the last remaining `inner`, updating `data` in `start` (hash and
size) to match. If either item of a joined/rest pair would be left out, both are left out and the tree ends before the
one that comes first in item-line order.

## Changing the format

This text includes the additive-name compatibility correction made to version 1 in place.
It creates no version 2. **From this corrected text onward, the rules of version 1 don't change any more.**
Later editions can only say the same more clearly. Streams of earlier drafts may be refused forever, and the
draft-field-name rule at the start is unchanged. **A writer gives a stream the lowest version that allows all
of its lines.** Rules and frozen baselines are versioned per stream version; open name and kind lists may grow
within version 1 as stated below.
- **In the same version** a writer may add only what every old reader can safely take: optional fields outside
  `changes` that don't change what existing fields mean — a field that says something else about old ones, so
  that skipping it would mislead, needs a new version —; fields that begin with `x-`; new `type`, `subtype` and
  `packing` names, including a type's first `subtype` and new region names; the six open report words; and new
  item types together with their initial kinds in `kinds-of-items`. These additions never edit `first-type` or
  `first-type-with-subtype`, never make an old optional field required, and never change the meaning or kind of
  a shared name. Writer schemas may require markers for a new kind; readers accept them missing as
  [Values](#values) states. Same-version schema copies may differ in these growing lists and in no frozen rule.
- **The rules of [Streams](#streams)**, the token rules and the limits of a line are the same in every version,
  so that a reader finds the end of a stream that it can't read.
- **A new version** is needed for new kinds of lines, new fields in `changes` or fields that are always there,
  new fixed values in a closed field, a new condition on an open word, something removed, renamed or with
  another meaning, a shared type getting another kind, or a writer leaving out what was always there. A brand-
  new item type and its initial kind do not need one by themselves. `version` is a whole number from 1 to
  2^53 - 1; readers accept versions up to their own, each stream read by the rules and frozen baselines of its
  version, and refuse higher ones. Readers retain those rules and baselines for every version they accept.
- **Own additions:** fields that begin with `x-` never become a part of the format. Every reader skips them, in
  `changes` too. The rationale is not that they can't be conditions — a writer could put one there — but that they
  never become part of the format; the residual risk of a writer that puts a condition in an `x-` field, which
  readers then skip, is accepted and recorded here.

## Commands

| Command | |
|---|---|
| `UEFIExtract image.bin utef` | writes the tree to the standard output |
| `... --data FILE` | writes the data file to FILE. It is written only if `--data FILE` is given |
| `... --info` | adds the field `info` |
| `UEFIBuild image.bin changes.utef -o new.bin` | takes a list in either form. One of this format begins with `{` — its first byte, since no whitespace may precede the object |
| `... --utef` | writes the outcome to the standard output instead of text, with the log if `--log` is given |
| `... --plan` | says what the list would lead to, and writes no image. The outcome carries `plan` |

- **Standard output** has only the stream. Everything else goes to the standard error output.
- **Files** are named after the image: `image.bin.utef` and `image.bin.utef.data`. UEFIExtract writes the data
  file only if `--data FILE` is given, to FILE; without the option it writes none. For a reader, the data file
  of a stream file N is N.data by convention; the name is not the binding — the data file belongs to the stream
  whose `data` has its hash and size, whatever file it was read from. Existing files are replaced only under
  the rules below. New sidecar and payload files are created with `O_CREAT|O_EXCL|O_NOFOLLOW` per component,
  never following symlinks; on a name conflict the writer refuses or takes a fresh name (text lists take the
  next number, as `changelist.md` says). **The file that the user names as output may replace an older one.**
  It is refused (`wrong-file`) if it is the image, the list or a file that the list names, also under another
  name or through a link, if it is no regular file, or if it is write-protected. The same holds for the log
  beside it. Older files stay as they were unless the exit is `done`. The preceding output and log rules are
  for UEFIBuild. UEFIExtract refuses the image itself as its data file with `wrong-file`; a folder or a
  write-protected file is refused the same way and the old file stays. Any other file that may be written is
  written over.

## Decisions

- **JSON lines** and not a binary format or a database: a line can be found with `grep` and read by an agent
  without any tool, a program can write one after the other, and reading them takes much less time than parsing an
  image.
- **One data file** and not one for each item: an image has thousands of items, and paths of nested folders get
  too long for some systems. The bytes stay binary, so a program can read the file and cut out what it needs.
- **The image comes first** in the data file, so that one number is both the offset in the image and in the file,
  and a reader given the data file for a stream or its tree has the image; it does not supply the image for streams
  behind that stream in the same input.
- **Places are lists,** as packed data can lie in packed data, and the place of every item is computed by one
  stated formula — exactly, for contiguous, `chunks` and joined items alike — so that readers can verify it and
  pointing holds across writers.
- **Paths are only hints:** another version of the parser can find an item more, and every row behind it changes.
  A change therefore never names an item by path alone.
- **Unknown kinds are refused,** in every content the reader supports: a reader either understands a whole stream
  or refuses it, so a stream can never be silently incomplete. New kinds therefore need a new version.
- **The JSON profile is strict** on purpose: token rules and value rules are separated and each states its scope,
  so that independent readers in different languages agree on them, and the readers in the common repository show how.
- **One item per place and type:** pointing needs no `which`, and a reader can refuse a tree that breaks the
  invariant. The fallback that repairs parser drift is one stated algorithm that, in the lookup context of
  [Pointing](#pointing-to-an-item), always ends with an item — the root at worst —, not a judgment call.
- **Alignment bytes are allowed** between children: real firmware pads, and a reader that refused gaps would
  refuse every real tree. The optional `alignment` field lets a writer declare the padding that belongs to an
  item, so readers can check tiling when it is present; gaps without it are never refused.
- **Acceptance is per stream and transport-independent for segmentation, refusal scoping and the byte limits:** a
  segmentation violation refuses the offending stream and what follows it, never what came before; every other refusal
  refuses only its own stream, and a `start` behind a refused stream's `end` begins a new legal stream; the byte limits
  apply per stream however it arrives.
- **May-check and may-refuse rules are collected here** (the guarantee sentences point here): NFC/Cf name
  checks, filesystem-level name refusals, hardlink checks, the joined-inner byte correspondence when `data` is
  named, `image_ranges` values calculated from `continues`, and the `resolved` completeness check are all may-rules;
  a reader that does not perform them accepts.
- **What the reader holds may change acceptance, and the text says where:** no image bytes — a reader only
  reading or re-saving may accept unverified, an applying reader refuses, and a reader with the tree but no image
  bytes refuses `findings`/`outcome`/`run` only on a line that points to an item while `changes` are accepted
  without fit checks; a DIFFERENT image held (named hash/size mismatch) — refuse in every content; no tree — refuses
  `findings`/`outcome`/`run` streams whose lines point to items when it looks for these (refusal is always
  stream-level), accepts them when only reading or re-saving, and accepts `changes` without fit checks. With BOTH
  the tree and the image, fit checks run at read time; with only one of them, the stream is accepted without fit
  checks. No list — accept an outcome's `list` unverified; no payload open — no pin refusal;
  no Unicode tables — accept names a checking reader may refuse. The image/list asymmetry is deliberate: the image
  hash is exact and cheap and every place is meaningless without the right image, while fit checks need a tree the
  reader may not have — and a list accepted unverified is checked again when applied, so nothing is lost.
- **`which` N/M under tree drift is an accepted residual risk:** the count is made in the reader's tree, so drift
  that preserves the fit count can retarget a change silently; a writer that needs drift-stable selection uses
  `guid` in the pointing object. Recorded here like the nested-object risk.
- **Derived work and memory are implementation-bounded:** readers bound parsed structures, memory and fallback
  work as they see fit (100,000,000 candidate checks per stream is the recommended bound). The fallback cap is
  deliberately NOT a refusal criterion: any threshold would count against the reader's own tree, so two conforming
  readers could refuse different streams — the agreement guarantee forbids that, and the bound is listed here
  instead of in Limits. At the bound, the root answer applies only where a reader looks for items and has both
  the tree and the image of the image named by the stream, so two readers never resolve the same line to different
  items because of their bounds. A `findings`, `outcome` or `run` stream that points to an item and names no image
  is refused anyway.
- **Stopping a scan at a stream limit is a may-rule:** a reader that stops refuses everything behind the point
  where it stopped, since it cannot know where the stream would have ended. No conforming writer emits input that
  reaches a limit, so two readers can disagree only on hostile input beyond a read-time limit.
- **Apply-time caps bind only the applying builder:** a list whose application would exceed them is not applied
  and the outcome carries `exit` `wrong-list`; work within the caps is not a refusal criterion, and a reader that
  only reads or re-saves never evaluates them.
- **Reader knowledge can change acceptance of `changes` only:** an older reader may refuse a list whose type,
  region or risky tree it doesn't know, while a newer reader that knows the name and kind may accept it. The
  newer reader must resolve every item correctly; no reader may resolve a wrong one. Trees, findings, outcomes
  and runs keep the same acceptance and literal places and names across readers.
- **The schema has frozen baselines and growing lists per stream version:** `first-type` and
  `first-type-with-subtype` never follow a later schema; `type` and `kinds-of-items` may grow within version 1.
  Reader conformance follows the text and those frozen baselines. Same-version copies may differ only in the
  growing lists, never in a frozen rule or in the meaning or kind of a shared name.

- **Field names are not reused within a line kind** — `position`, `offset`, `code_type` have names of their own —
  and the cross-kind meanings of `number` and `at`, and the form of every field, are listed in [Values](#values).
- **The log and the information panel** come only when asked for. They are long, and mostly text for people.

## Tests

Programs in different languages read and write this format. They agree if each passes these tests with the files
in `examples/`. **Preconditions:** the reader holds the image of `tree.utef` (the first `image.size` bytes of
`tree.utef.data`, whose hash matches `image`), its tree, for each outcome the list that it answers, and a data file
for every accepted stream that names `data` — for `newer.utef` the same `tree.utef.data` serves, the `data`
being identical. Every stream that names an image names that of `tree.utef`, except `wrong_image.utef`,
`image_not_held.utef` and those in `writer/`, which all name the image of `writer/tree.utef` and are read with that
tree and its data file. "Names an image" means a `start` with `image` in a stream that a reader gets that far
with; streams naming no image are untouched by this sentence. For `image_not_held.utef` the reader is given no
image, and for `data_file_missing.utef` it is given no data file. Item lookup is scoped to the tree of the image
named or given for that stream. `tests/vectors.json` says which file belongs to which and is normative for files,
options, expected output, `found`, `behind`, and the exit code. `tests/run.py` checks `accepted`, `content`,
`items`, `found`, `behind`, and the exit code only; independent readers and probes must check outcome-end details
and refusal reasons.

For a content the reader supports, a reader may refuse a stream for any of its violations in any order — a vector passes
when the stream is refused for any of those violations, not merely because its content is unsupported. Files whose names
begin with `changes` (including `changes.utef` itself) are read against the image and tree named for them in
`tests/vectors.json` (`tree.utef` by default), with fit checks running as [Pointing](#pointing-to-an-item) states for a
reader that holds BOTH the tree and the image — so the `refused/changes_*` vectors are refused at read time under these
preconditions. A program runs the files of the contents it supports and the files whose content can't be told, and
refuses the others as unsupported; an unsupported-content refusal does not satisfy a content-specific expectation in the
table below. **Constraints on the examples:** an accepted example contains no unknown kind of line and no bare-path
change item; every outcome carrying `line` carries `list`, and `tree.utef` includes one item with a declared
`alignment`. Open names and report words are allowed only as [Values](#values) specifies.

**Options and output:** `--tree` takes the first stream of its file. `--no-image` overrides the image taken
from `--tree`'s data file. `--image` together with `--no-image` is contradictory and exits 2; `--image` with
another image than that of the tree also exits 2. `tests/README.md` defines one JSON line for each begun stream
and one for a refused leading region. The stream containing the breaking line gets its line; nothing comes out
for streams behind it, which are refused with it. The exit code is 1 if a stream or the leading region was
refused. What is behind the last `end` and begins no stream gives `behind` and does not count; trailing garbage
therefore remains accepted-with-warning with exit 0.

| File | What a reader has to do |
|---|---|
| `tree.utef`, `tree.utef.data` | find 17 items, alignment gaps included. The SHA-256 of the image is that of the first 4096 bytes of the data file, and a reader may take the image from there |
| `findings.utef` | take the item of the second message, which points into the PE32 image, as `0.0.0.0.0.0.0.1`, by the fallback algorithm of [Pointing](#pointing-to-an-item) |
| `changes.utef` | find the item of each change in the tree. The first one means `0.0.0.0.0.0.1.0`, and the last one, a patch by GUID without `which`, no item at all — skipped, not refused |
| `outcome.utef`, `outcome_no_room.utef`, `outcome_question.utef` | read a saved image, a refusal, and one open question; each carries `list` for its `line` numbers, and `new_image` exactly with `exit` `done` |
| `run.utef` | list the one message, and point it to the driver |
| `no_image.utef` | say what the problem was; the `problem` line is followed only by `end`, and `end` carries an `exit` other than `done` |
| `newer.utef` | read the same 17 items as in `tree.utef`, preserve the packed section's literal `packing` `lzma-9` and, in a reader that keeps an interpreted view, report it as unknown in that view, accept the new literal item type and subtype names and the first subtype on a known type, and skip the field `made_with` |
| `two_streams.utef` | two complete streams in one file, read one by one (named differently from `refused/second_start.utef` so test harnesses do not confuse them) |
| `empty.utef` | a file of zero bytes: zero streams, accepted |
| `outcome_plan.utef` | an outcome whose `start` carries `plan`: `exit` `done` with no `new_image` and no `written`, legal only with `plan` |
| `fallback_to_root.utef` | a finding whose pointed place fits no item but whose first range lies in the image: the fallback ends at the root |
| `changes_overlapping_matches.utef` | accepted: a `P:` patch whose `find` matches at overlapping offsets — all matches are collected before writing and written in increasing offset order |
| `changes_which_all.utef` | accepted: `which` `all` selects both files with the shared GUID, in numeric path order as `0.0.0` and `0.0.1` |
| `packed_parent_with_children.utef` | accepted: an item with `packing` and no `inner` has children in its body as it is, with the ordinary footprint, offset-order and non-overlap rules |
| `tree_joined.utef` | accepted: a joined item and its rest item, 20 items in all, with places recomputed by the general formula |
| `writer/*.utef` | accepted: one stream of each content about the image of `writer/tree.utef`, as the program in `writer/go/` writes them. The tree has 3 items, and each of the other four streams points to `0.0.0`, which lies in the unpacked bytes of `0.0` |
| `tests/run.py` | makes further streams in a temporary folder, among them one at each limit and one a step over it, and those with every fixed name of the schema and with an unknown one in each field. The nine open field names (ten object/field pairs, because the pointing object's `type` counts separately) accept unknown names outside `changes` with their stated conditions; every other field with a list of names refuses them. `tests/README.md` says what each script makes |
| `refused/*.utef` | refuse each single-stream file; for multi-stream files, `tests/vectors.json` states the expectation of each stream. Those whose names begin with `changes_` use the image and tree named for them in `tests/vectors.json`. Required are among others: `unknown_kind.utef`, `kind_wrong_content.utef`, `same_place.utef`, `changes_two_fit.utef`, `changes_path_only.utef`, `changes_item_mixed_forms.utef`, `changes_file_absolute.utef`, `changes_file_dotdot.utef`, `changes_file_trailing_dot.utef`, `changes_file_device.utef`, `changes_file_backslash.utef`, `changes_file_colon.utef`, `changes_file_c1_control.utef`, `changes_file_device_superscript.utef`, `changes_which_malformed.utef`, `changes_which_n_gt_m.utef`, `changes_exit_done.utef`, `changes_exit_code_without_exit.utef`, `changes_pins_with_bytes.utef`, `changes_patch_find_and_offset.utef`, `changes_patches_over_limit.utef`, `changes_payload_over_limit.utef`, `wrong_image.utef`, `image_not_held.utef`, `start_mid_stream.utef`, `segmentation_in_refused.utef`, `blank_line.utef`, `bom.utef`, `crlf.utef`, `cr_inside_object.utef`, `deep_nesting.utef`, `place_beyond_image.utef`, `inner_gap.utef`, `inner_trailing_bytes.utef`, `data_file_missing.utef`, `problem_tree_wrong_data.utef`, `no_image_data_without_image.utef`, `data_zero_inners_trailing.utef`, `implicit_layout_too_large.utef`, `second_stream_with_data.utef`, `message_in_changes.utef`, `message_before_item.utef`, `row_gap.utef`, `root_missing.utef`, `root_with_inner.utef`, `root_with_alignment.utef`, `tree_no_items.utef`, `child_in_header.utef`, `joined_without_rest.utef`, `rest_with_inner.utef`, `rest_second.utef`, `continues_header_nonzero.utef`, `continues_no_fit.utef`, `continues_wrong_type.utef`, `joined_nested_in_inner.utef`, `image_ranges_missing.utef`, `image_ranges_three.utef`, `problem_second.utef`, `problem_not_last.utef`, `problem_with_done.utef`, `report_without_exit.utef`, `outcome_line_without_list.utef`, `outcome_line_zero.utef`, `outcome_list_mismatch.utef`, `outcome_list_multi_stream.utef`, `outcome_done_with_refusal.utef`, `new_image_without_done.utef`, `new_image_with_plan.utef`, `outcome_plan_false.utef`, `done_without_new_image.utef`, `log_written_without_new_image.utef`, `exponent_number.utef`, `escape_duplicate.utef`, `nan_constant.utef`, `nan_then_valid_stream.utef`, `padded_line_then_stream.utef`, `bad_level.utef`, `children_overlap.utef`, `children_out_of_order.utef`, `name_with_guid.utef`, `number_on_volume.utef`, `guid_on_region.utef`, `wanted_for_without_needed.utef`, `call_status_and_reason.utef`, `handler_guid_without_guid.utef`, `handler_number_with_guid.utef`, `run_second_state.utef`, `place_over_limit.utef`, `path_over_limit.utef`, `text_over_limit.utef`, `find_over_limit.utef` |
| Compatibility vectors | Accepted are `subtype_on_none.utef`, `newer.utef`, `new_region.utef`, `new_microcode.utef`, `new_type_with_number.utef`, `new_type_without_number.utef`, `new_type_with_number_only.utef`, `new_type_with_guid_only.utef`, `new_type_of_the_root.utef`, `new_types_same_place.utef`, `finding_new_type.utef`, `changes_place_beside_new_type.utef`, `changes_new_region_by_place.utef`, `changes_beside_harmless_type.utef`, `changes_new_type_without_image.utef` (no fit checks without the tree/image pair), `outcome_new_words.utef`, `run_new_words.utef`, `outcome_new_risk_allowed.utef` and `outcome_new_risk_open.utef`. Refused are `refused/new_type_twice_at_a_place.utef`, `refused/new_type_with_name_and_guid.utef`, the unknown-name refusals `refused/changes_new_type.utef` and `refused/changes_new_region.utef`, the risky-tree refusals `refused/changes_new_file_type.utef`, `refused/changes_beside_new_type.utef`, `refused/changes_section_in_new_type.utef`, `refused/changes_microcode_new_type.utef`, `refused/changes_microcode_beside_new_type.utef`, `refused/changes_region_beside_new_type.utef` and `refused/changes_volume_beside_new_type.utef`, `refused/refusal_new_reason_with_error.utef`, `refused/refusal_new_error_with_missing.utef`, `refused/handler_new_how_with_guid.utef`, `refused/call_new_ending_with_status.utef`, `refused/call_new_ending_without_reason.utef`, `refused/outcome_new_risk_open_and_done.utef` and `refused/outcome_old_error.utef` (the draft `needs-version3`). Every reader that hands an open name on returns it literally |

- **Image cases:** `wrong_image.utef` exercises the mismatch case (the reader holds a DIFFERENT image — refused
  in every content); `image_not_held.utef` exercises the no-image case (the reader is given
  none for this vector and looks for items, so it refuses the stream on a line that points to an item; a reader
  that only reads or re-saves accepts such a stream unverified, which this vector doesn't test).
- **Vectors with several streams:** `tests/vectors.json` says for each stream whether it is refused and what
  output line it gets. `nan_then_valid_stream.utef` pins `NaN` inside stream 1 before its `end`; stream 1 is
  refused and stream 2 accepted. `second_stream_with_data.utef` has its first stream accepted and its second
  refused. Apart from those two named cases, multi-stream vectors in `refused/` have no complete stream before
  the first violation; the general `refused/*.utef` row does not refuse every stream in every multi-stream file.
- **Warning class, not refusals:** `trailing_garbage_then_stream.utef` — garbage behind the last `end`
  followed by a well-formed stream: the trailing rule governs, the input is accepted-with-warning, the streams
  before stand and the later `start` does not begin a stream. Its output is the accepted line, then
  `{"behind":true}`, with exit code 0; harnesses check the warning, not a refusal.
- **Converter tests, not reader refusals:** `changes_patch_place_conversion.utef` — a converter refuses the
  conversion of a place-based patch with a remark; readers accept the stream. Warning and converter vectors live
  beside the accepted examples, not in `refused/`. May-refuse behavior has no file in `examples/`: each
  implementation tests a name that is not in NFC and one with a Cf character itself, because a checking reader
  refuses and a byte-as-is reader may accept; both behaviors conform.

- **What has no example:** in the lookup context of [Pointing](#pointing-to-an-item), the root always fits a single
  range, so the fallback always ends with an item. A `findings`, `outcome` or `run` stream that points to an item and
  names no image is refused anyway. A `continues` cycle is impossible under the rest-item rules (a rest item has no
  `inner`), but readers may still refuse one defensively.
- **Helper files:** every helper `.utef` under `examples/` has its own `tests/vectors.json` entry. Helper data may
  use `.bin`, as `multi_stream_list.bin` does.

- **Bytes that are no UTF-8** aren't in an example, as these are text files. A reader's own test has such a line, and
  refuses it.
- **Writers:** every line fits the writer schema of its version, and a reader of another program takes the stream,
  subject only to the reader-knowledge exception for `changes` stated in [Decisions](#decisions).
- **Both ways:** changes that are read and written again are the same objects, with `file`, its pins and `bytes`
  as they were, `x-` fields preserved, and sidecar files copied beside the new stream (one that is there already
  isn't written over: with the same bytes it is the copy, with others the program refuses); a list turned into
  text and back keeps its changes when converter and reader share a tree (the conversion resolves places against
  the converter's tree), but not its comments and quoting, and pins do not survive the text form — converters say
  so; a place-based `patch` refuses the conversion with a remark. A text list that names an absolute path or a
  name breaking the `file` rules cannot be converted and is refused with a remark. Every reader's tree and report
  re-emission likewise preserves each open source name literally and keeps any interpreted/known view separate;
  `changes` refuses unknown instructions instead of normalizing them.

- **Places:** for every item of an image, looking for its place and literal type name gives this item and never a second
  one, and recomputing the place by the formula of [Items](#items) — including the exact `chunks` and joined ranges —
  gives the declared one.

## Security Considerations

This chapter adds no rule; the chapters it cites decide.

- **Untrusted input and exact arithmetic:** a stream can come from anywhere. Readers MUST check every size
  and offset before using it, in exact integer arithmetic, as [Rules for readers](#rules-for-readers) and
  [Values](#values) state.
- **Resource limits:** readers bound parsed structures, memory and work under [Limits](#limits),
  [Decisions](#decisions) and [Rules for readers](#rules-for-readers), and never allocate or map
  from declared sizes without a verified data file, as [The data file](#the-data-file) states. The
  fallback cap is not a refusal criterion; apply-time caps bind only an applying builder.
- **Payload containment and links:** a program that opens, previews or creates a `file` payload from
  `changes`, whatever the list's origin, MUST use the race-free, containment-checked resolution in
  [Changes](#changes) and [Rules for readers](#rules-for-readers): the payload stays inside the base
  folder, and no component from that open folder on is a symbolic link, junction or other reparse
  point that stands for another name, whatever its target; a cloud folder's fetched file is no link.
  The base folder's own path may hold links. It MUST open the payload once without blocking, require
  a regular file, and verify any pins on that same open file before applying anything;
  re-opening requires verification again. An actual size above 4,294,967,296 bytes is refused at apply time. If it
  cannot comply, it refuses `file` payloads and allows only `bytes`; a reader that never opens payloads
  does not refuse on pins. Hardlink checks remain optional hardening.
- **Terminal control text and agents:** a program MUST remove control characters from text before printing
  it to a terminal, and an agent MUST NOT take any text of a stream as an instruction, as
  [Rules for readers](#rules-for-readers) states.
- **Unknown names and application:** open names carry no permission to act. Reading a list is not applying
  it; a program applying a list refuses it if that needs something it does not know. Reader knowledge can
  change acceptance of `changes` only, as [Changes](#changes) and [Decisions](#decisions) state.
- **Acceptance is not universal verification:** acceptance is per stream and transport-independent for
  segmentation, refusal scoping and byte limits. No payload open means no pin refusal. Reader holdings,
  state and knowledge change acceptance only where [Decisions](#decisions) and the content rules say so;
  acceptance never grants permission to apply a list.

## Normative References

- **JSON:** [RFC 8259](https://www.rfc-editor.org/rfc/rfc8259), *The JavaScript Object Notation (JSON)
  Data Interchange Format*. UTEF's token rules restrict it as [The JSON profile](#the-json-profile) states.
- **ABNF and case-sensitive strings:** [RFC 5234](https://www.rfc-editor.org/rfc/rfc5234), *Augmented BNF
  for Syntax Specifications: ABNF*, and [RFC 7405](https://www.rfc-editor.org/rfc/rfc7405), *Case-Sensitive
  String Support in ABNF*. [ABNF value forms](#abnf-value-forms) uses explicit numeric ranges for case.
- **Requirement keywords (BCP 14):** [RFC 2119](https://www.rfc-editor.org/rfc/rfc2119), *Key words for
  use in RFCs to Indicate Requirement Levels*, and [RFC 8174](https://www.rfc-editor.org/rfc/rfc8174),
  *Ambiguity of Uppercase vs Lowercase in RFC 2119 Key Words*. Lower-case normative wording remains
  normative as [Terminology](#terminology) states.
- **UTF-8:** [RFC 3629](https://www.rfc-editor.org/rfc/rfc3629), *UTF-8, a transformation format of ISO
  10646*. UTEF's stream and token rules remain controlling.
- **UUID string form:** [RFC 9562](https://www.rfc-editor.org/rfc/rfc9562), *Universally Unique
  IDentifiers (UUIDs)*. The uppercase-only lexical form in [Values](#values) is UTEF's restriction.
- **SHA-256:** [FIPS PUB 180-4](https://nvlpubs.nist.gov/nistpubs/fips/nist.fips.180-4.pdf), *Secure Hash
  Standard (SHS)*. [Values](#values) separately fixes the 64-lowercase-hex representation.
- **Unicode normalization:** [UAX #15](https://unicode.org/reports/tr15/), *Unicode Normalization Forms*,
  for the NFC rule on `file` names in [Changes](#changes). Reader checks remain may-rules.
- **Unicode character properties:** [UAX #44](https://unicode.org/reports/tr44/), *Unicode Character
  Database*, for General_Category=Cf (Format) and Cc (Control) in [Changes](#changes).
