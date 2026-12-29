// SPDX-License-Identifier: BSD-2-Clause

package utefwrite

import (
	"bytes"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"reflect"
	"sort"
	"testing"
)

// suiteOrder is the exact file order buildFiles must return; suiteSHA256 pins each file's bytes.
// Both are fixed literals of the suite, not values produced by the writer's own hash function.
var suiteOrder = []string{
	"image.bin",
	"tree.utef",
	"tree.utef.data",
	"findings.utef",
	"changes.utef",
	"outcome.utef",
	"run.utef",
}

var suiteSHA256 = map[string]string{
	"image.bin":      "40aff2e9d2d8922e47afd4648e6967497158785fbd1da870e7110266bf944880",
	"tree.utef":      "665e9f89e0ce448ba43e38c1b77ea505a8e1fbb98f9ef565e523399c6179e4ab",
	"tree.utef.data": "3e65b264d61707df43fb5c5ca08a0164da410f5036a7cea2bdef667cca7904e6",
	"findings.utef":  "c93b8feb11fc8de5e22cddc6f77ff85351ad550a0a1ada700cf0b7ff4c4aaa10",
	"changes.utef":   "9b0a8dd3b1b486ea9f0fb25dc9dc2e701021e8d77924eeb5e2e15d9bcb7f4b8c",
	"outcome.utef":   "0ed7931d4718958fda6f2ca2ce0bba924c5c5580718c66bd7ab997a7cc8e16ff",
	"run.utef":       "00159e64f2ccd9a5b31982681379f4cd361c788442ba870f76165747c155357c",
}

// streamContents names the content each stream file must declare in its start line.
var streamContents = map[string]string{
	"tree.utef":     "tree",
	"findings.utef": "findings",
	"changes.utef":  "changes",
	"outcome.utef":  "outcome",
	"run.utef":      "run",
}

func hashHex(b []byte) string {
	sum := sha256.Sum256(b)
	return hex.EncodeToString(sum[:])
}

// buildSuite builds the made-up suite and fails the test on any error.
func buildSuite(t *testing.T) []File {
	t.Helper()
	files, err := buildFiles(madeUpModel())
	if err != nil {
		t.Fatalf("buildFiles() = %v, want no error", err)
	}
	return files
}

func fileNamed(t *testing.T, files []File, name string) []byte {
	t.Helper()
	for _, f := range files {
		if f.Name == name {
			return f.Data
		}
	}
	t.Fatalf("no file named %q", name)
	return nil
}

// streamLines splits a stream into its lines and asserts the framing of the text: no BOM, no
// carriage return anywhere, and every line exactly one compact JSON object followed by one LF,
// the last line ended by its line feed too.
func streamLines(t *testing.T, name string, data []byte) []map[string]json.RawMessage {
	t.Helper()
	if len(data) == 0 {
		t.Fatalf("%s is empty", name)
	}
	if data[0] != '{' {
		t.Errorf("%s begins with byte %#x, want '{': no BOM or whitespace may precede the object", name, data[0])
	}
	if bytes.Contains(data, []byte{'\r'}) {
		t.Errorf("%s contains a carriage return", name)
	}
	if data[len(data)-1] != '\n' {
		t.Errorf("%s does not end with a line feed", name)
	}
	raw := bytes.Split(data, []byte{'\n'})
	raw = raw[:len(raw)-1] // the final empty part after the last line feed
	lines := make([]map[string]json.RawMessage, len(raw))
	for i, line := range raw {
		if len(line) == 0 || line[0] != '{' || line[len(line)-1] != '}' {
			t.Errorf("%s line %d is not one object: %q", name, i+1, line)
			continue
		}
		// Compactness: re-compacting must not change a single byte, so no whitespace surrounds or
		// separates tokens beyond what the object itself needs.
		var compact bytes.Buffer
		if err := json.Compact(&compact, line); err != nil {
			t.Errorf("%s line %d is not one JSON object: %v", name, i+1, err)
			continue
		}
		if !bytes.Equal(compact.Bytes(), line) {
			t.Errorf("%s line %d is not compact: %q", name, i+1, line)
		}
		var obj map[string]json.RawMessage
		if err := json.Unmarshal(line, &obj); err != nil {
			t.Errorf("%s line %d does not parse: %v", name, i+1, err)
			continue
		}
		lines[i] = obj
	}
	return lines
}

func wantString(t *testing.T, obj map[string]json.RawMessage, key, want string) {
	t.Helper()
	raw, ok := obj[key]
	if !ok {
		t.Errorf("line missing %q", key)
		return
	}
	var got string
	if err := json.Unmarshal(raw, &got); err != nil {
		t.Errorf("%q is not a string: %v", key, err)
		return
	}
	if got != want {
		t.Errorf("%q = %q, want %q", key, got, want)
	}
}

// wantFact asserts a nested image/data fact object's sha256 and size.
func wantFact(t *testing.T, obj map[string]json.RawMessage, key, wantHash string, wantSize uint64) {
	t.Helper()
	raw, ok := obj[key]
	if !ok {
		t.Errorf("line missing %q", key)
		return
	}
	var inner map[string]json.RawMessage
	if err := json.Unmarshal(raw, &inner); err != nil {
		t.Errorf("%q is not an object: %v", key, err)
		return
	}
	wantString(t, inner, "sha256", wantHash)
	wantUint(t, inner, "size", wantSize)
	if len(inner) != 2 {
		t.Errorf("%q has %d fields, want exactly sha256 and size", key, len(inner))
	}
}

func wantAbsent(t *testing.T, obj map[string]json.RawMessage, keys ...string) {
	t.Helper()
	for _, k := range keys {
		if _, ok := obj[k]; ok {
			t.Errorf("line carries %q, want it absent", k)
		}
	}
}

// wantKeys asserts the line carries exactly the wanted number of fields, so no field is added or
// dropped without the test noticing.
func wantKeys(t *testing.T, obj map[string]json.RawMessage, want int, what string) {
	t.Helper()
	if len(obj) != want {
		keys := make([]string, 0, len(obj))
		for k := range obj {
			keys = append(keys, k)
		}
		sort.Strings(keys)
		t.Errorf("%s has keys %v, want exactly %d fields", what, keys, want)
	}
}

// wantPointer asserts the line's key holds exactly the grandchild pointer of the made-up model.
func wantPointer(t *testing.T, obj map[string]json.RawMessage, key string) {
	t.Helper()
	raw, ok := obj[key]
	if !ok {
		t.Errorf("line missing %q", key)
		return
	}
	var got itemPointer
	if err := json.Unmarshal(raw, &got); err != nil {
		t.Errorf("%q is not a pointing object: %v", key, err)
		return
	}
	if want := madeUpModel().pointer(); !reflect.DeepEqual(got, want) {
		t.Errorf("%q = %+v, want the grandchild pointer %+v", key, got, want)
	}
}

// TestBuildFilesFixedSuite compares every returned file's SHA-256 with the suite table and asserts
// the exact seven names in the exact order.
func TestBuildFilesFixedSuite(t *testing.T) {
	files := buildSuite(t)
	if len(files) != len(suiteOrder) {
		t.Fatalf("buildFiles returned %d files, want %d", len(files), len(suiteOrder))
	}
	for i, name := range suiteOrder {
		if files[i].Name != name {
			t.Errorf("file %d is %q, want %q", i, files[i].Name, name)
		}
	}
	for _, f := range files {
		want, ok := suiteSHA256[f.Name]
		if !ok {
			t.Errorf("unexpected file %q", f.Name)
			continue
		}
		if got := hashHex(f.Data); got != want {
			t.Errorf("%s sha256 = %s, want %s", f.Name, got, want)
		}
	}
}

// TestBuildFilesDeterministic builds the suite twice; the same model must give the same bytes.
func TestBuildFilesDeterministic(t *testing.T) {
	a := buildSuite(t)
	b := buildSuite(t)
	for i := range a {
		if a[i].Name != b[i].Name || !bytes.Equal(a[i].Data, b[i].Data) {
			t.Errorf("file %d differs between two builds", i)
		}
	}
}

// TestStreamFraming asserts one LF per JSON object, no BOM and no CR in every stream.
func TestStreamFraming(t *testing.T) {
	files := buildSuite(t)
	for name := range streamContents {
		streamLines(t, name, fileNamed(t, files, name))
	}
}

// TestStartsNameTheImage asserts that every start carries the image facts of image.bin, that the
// tree also carries the data facts of tree.utef.data, and that the outcome carries the list hash
// of the exact changes bytes plus plan true; the other streams carry neither data, list nor plan.
func TestStartsNameTheImage(t *testing.T) {
	files := buildSuite(t)
	imageHash := hashHex(fileNamed(t, files, "image.bin"))
	dataHash := hashHex(fileNamed(t, files, "tree.utef.data"))
	changesHash := hashHex(fileNamed(t, files, "changes.utef"))

	for name, content := range streamContents {
		lines := streamLines(t, name, fileNamed(t, files, name))
		start := lines[0]
		wantString(t, start, "kind", "start")
		wantString(t, start, "format", "utef")
		wantUint(t, start, "version", 1)
		wantString(t, start, "content", content)
		wantString(t, start, "program", "ExampleWriter")
		wantString(t, start, "program_version", "1.0.0")
		wantFact(t, start, "image", imageHash, 256)
		switch content {
		case "tree":
			wantFact(t, start, "data", dataHash, 384)
			wantAbsent(t, start, "list", "plan")
			wantKeys(t, start, 8, name+" start")
		case "outcome":
			wantAbsent(t, start, "data")
			raw, ok := start["list"]
			if !ok {
				t.Errorf("%s start missing \"list\"", name)
			} else {
				var list map[string]json.RawMessage
				if err := json.Unmarshal(raw, &list); err != nil {
					t.Errorf("%s start list is not an object: %v", name, err)
				} else {
					wantString(t, list, "form", "utef")
					wantString(t, list, "sha256", changesHash)
					wantKeys(t, list, 2, name+" start list")
				}
			}
			rawPlan, ok := start["plan"]
			if !ok {
				t.Errorf("%s start missing \"plan\"", name)
			} else {
				var plan bool
				if err := json.Unmarshal(rawPlan, &plan); err != nil || !plan {
					t.Errorf("%s start plan = %s, want exactly true", name, rawPlan)
				}
			}
			wantKeys(t, start, 9, name+" start")
		default:
			wantAbsent(t, start, "data", "list", "plan")
			wantKeys(t, start, 7, name+" start")
		}
	}
}

// TestTreeItems asserts the item lines in root, child, grandchild order, with the required zeros
// emitted (at 0, header 0) and the optional fields left out where they do not apply.
func TestTreeItems(t *testing.T) {
	files := buildSuite(t)
	lines := streamLines(t, "tree.utef", fileNamed(t, files, "tree.utef"))
	if len(lines) != 5 {
		t.Fatalf("tree.utef has %d lines, want 5: start, three items, end", len(lines))
	}

	root := lines[1]
	wantString(t, root, "kind", "item")
	wantString(t, root, "path", "0")
	wantString(t, root, "type", "image")
	wantString(t, root, "subtype", "uefi")
	wantUint(t, root, "at", 0)
	wantUint(t, root, "header", 0)
	wantUint(t, root, "body", 256)
	wantAbsent(t, root, "number", "packing", "inner")
	wantKeys(t, root, 8, "root item")
	var rootPlace []byteRange
	if err := json.Unmarshal(root["place"], &rootPlace); err != nil {
		t.Errorf("root place is not a range list: %v", err)
	} else if !reflect.DeepEqual(rootPlace, []byteRange{{At: 0, Size: 256}}) {
		t.Errorf("root place = %v, want [{0 256}]", rootPlace)
	}

	child := lines[2]
	wantString(t, child, "kind", "item")
	wantString(t, child, "path", "0.0")
	wantString(t, child, "type", "file")
	wantString(t, child, "subtype", "freeform")
	wantUint(t, child, "number", 2)
	wantUint(t, child, "at", 32)
	wantUint(t, child, "header", 4)
	wantUint(t, child, "body", 28)
	wantString(t, child, "packing", "lzma")
	wantKeys(t, child, 11, "child item")
	var inner byteRange
	if err := json.Unmarshal(child["inner"], &inner); err != nil {
		t.Errorf("child inner is not a range: %v", err)
	} else if inner != (byteRange{At: 256, Size: 128}) {
		t.Errorf("child inner = %v, want {256 128}", inner)
	}
	var childPlace []byteRange
	if err := json.Unmarshal(child["place"], &childPlace); err != nil {
		t.Errorf("child place is not a range list: %v", err)
	} else if !reflect.DeepEqual(childPlace, []byteRange{{At: 32, Size: 32}}) {
		t.Errorf("child place = %v, want [{32 32}]", childPlace)
	}

	grand := lines[3]
	wantString(t, grand, "kind", "item")
	wantString(t, grand, "path", "0.0.0")
	wantString(t, grand, "type", "section")
	wantString(t, grand, "subtype", "raw")
	wantUint(t, grand, "number", 25)
	wantUint(t, grand, "at", 256)
	wantUint(t, grand, "header", 0)
	wantUint(t, grand, "body", 128)
	wantAbsent(t, grand, "packing", "inner")
	wantKeys(t, grand, 9, "grandchild item")
	var grandPlace []byteRange
	if err := json.Unmarshal(grand["place"], &grandPlace); err != nil {
		t.Errorf("grandchild place is not a range list: %v", err)
	} else if want := []byteRange{{At: 32, Size: 32}, {At: 0, Size: 128}}; !reflect.DeepEqual(grandPlace, want) {
		t.Errorf("grandchild place = %v, want %v", grandPlace, want)
	}

	end := lines[4]
	wantString(t, end, "kind", "end")
	wantString(t, end, "exit", "done")
	wantUint(t, end, "exit_code", 0)
	wantKeys(t, end, 3, "tree end")
}

// TestFindingsMessage asserts the one info message with its code, text and grandchild pointer.
func TestFindingsMessage(t *testing.T) {
	files := buildSuite(t)
	lines := streamLines(t, "findings.utef", fileNamed(t, files, "findings.utef"))
	if len(lines) != 3 {
		t.Fatalf("findings.utef has %d lines, want 3: start, message, end", len(lines))
	}
	msg := lines[1]
	wantString(t, msg, "kind", "message")
	wantString(t, msg, "level", "info")
	wantString(t, msg, "code", "EXAMPLE-001")
	wantString(t, msg, "text", "Made-up finding.")
	wantPointer(t, msg, "item")
	wantAbsent(t, msg, "module")
	wantKeys(t, msg, 5, "findings message")
	end := lines[2]
	wantString(t, end, "kind", "end")
	wantString(t, end, "exit", "done")
	wantUint(t, end, "exit_code", 0)
}

// TestChangesChange asserts the one keep change with the grandchild pointer.
func TestChangesChange(t *testing.T) {
	files := buildSuite(t)
	lines := streamLines(t, "changes.utef", fileNamed(t, files, "changes.utef"))
	if len(lines) != 3 {
		t.Fatalf("changes.utef has %d lines, want 3: start, change, end", len(lines))
	}
	ch := lines[1]
	wantString(t, ch, "kind", "change")
	wantString(t, ch, "do", "keep")
	wantPointer(t, ch, "item")
	wantKeys(t, ch, 3, "changes change")
}

// TestChangesEndHasNoExit asserts the changes end carries only kind, byte-exactly: either exit
// field would refuse the stream.
func TestChangesEndHasNoExit(t *testing.T) {
	files := buildSuite(t)
	data := fileNamed(t, files, "changes.utef")
	lines := streamLines(t, "changes.utef", data)
	end := lines[len(lines)-1]
	wantString(t, end, "kind", "end")
	wantAbsent(t, end, "exit", "exit_code", "new_image")
	wantKeys(t, end, 1, "changes end")
	if !bytes.HasSuffix(data, []byte("{\"kind\":\"end\"}\n")) {
		t.Errorf("changes end line is not exactly {\"kind\":\"end\"} plus one LF")
	}
}

// TestOutcomeLines asserts the resolved line with line 2 and the grandchild pointer, the note,
// and the planned end: done with exit_code 0 and no new_image, which is legal only with plan.
func TestOutcomeLines(t *testing.T) {
	files := buildSuite(t)
	lines := streamLines(t, "outcome.utef", fileNamed(t, files, "outcome.utef"))
	if len(lines) != 4 {
		t.Fatalf("outcome.utef has %d lines, want 4: start, resolved, note, end", len(lines))
	}
	res := lines[1]
	wantString(t, res, "kind", "resolved")
	wantUint(t, res, "line", 2)
	wantKeys(t, res, 3, "outcome resolved")
	var items []itemPointer
	if err := json.Unmarshal(res["items"], &items); err != nil {
		t.Errorf("resolved items is not a pointer list: %v", err)
	} else if len(items) != 1 || !reflect.DeepEqual(items[0], madeUpModel().pointer()) {
		t.Errorf("resolved items = %+v, want the grandchild pointer alone", items)
	}
	note := lines[2]
	wantString(t, note, "kind", "note")
	wantString(t, note, "text", "Made-up plan note.")
	wantKeys(t, note, 2, "outcome note")
	end := lines[3]
	wantString(t, end, "kind", "end")
	wantString(t, end, "exit", "done")
	wantUint(t, end, "exit_code", 0)
	wantAbsent(t, end, "new_image")
	wantKeys(t, end, 3, "outcome end")
}

// TestRunModuleAndCall asserts the exact module and call conditions: the module carries id, role
// and the grandchild pointer; the returned call carries status and none of the fields that only
// other endings or whats allow.
func TestRunModuleAndCall(t *testing.T) {
	files := buildSuite(t)
	lines := streamLines(t, "run.utef", fileNamed(t, files, "run.utef"))
	if len(lines) != 4 {
		t.Fatalf("run.utef has %d lines, want 4: start, module, call, end", len(lines))
	}
	module := lines[1]
	wantString(t, module, "kind", "module")
	wantUint(t, module, "id", 1)
	wantString(t, module, "role", "main")
	wantPointer(t, module, "item")
	wantAbsent(t, module, "text", "wanted_for")
	wantKeys(t, module, 4, "run module")
	call := lines[2]
	wantString(t, call, "kind", "call")
	wantUint(t, call, "module", 1)
	wantString(t, call, "what", "entry")
	wantString(t, call, "ending", "returned")
	wantString(t, call, "status", "0x0")
	wantAbsent(t, call, "guid", "number", "status_name", "address", "reason")
	wantKeys(t, call, 5, "run call")
	end := lines[3]
	wantString(t, end, "kind", "end")
	wantString(t, end, "exit", "done")
	wantUint(t, end, "exit_code", 0)
}

// TestValidateText pins the text rules emission relies on: valid UTF-8 and nonempty, without
// over-refusing legal text such as spaces or punctuation.
func TestValidateText(t *testing.T) {
	for _, s := range []string{"Made-up finding.", "ExampleWriter", "1.0.0", " ", "0x0", "EXAMPLE-001"} {
		if err := validateText(s); err != nil {
			t.Errorf("validateText(%q) = %v, want nil", s, err)
		}
	}
	for _, s := range []string{"", "\xff", "bad\xfftext", "\xfe\xff\x00"} {
		if err := validateText(s); err == nil {
			t.Errorf("validateText(%q) = nil, want an error", s)
		}
	}
}

// TestEncodeLine asserts one compact object plus exactly one LF, keys in declared field order,
// and no HTML escaping of text bytes.
func TestEncodeLine(t *testing.T) {
	type sample struct {
		A uint64 `json:"a"`
		B string `json:"b"`
	}
	got, err := encodeLine(sample{A: 1, B: "<x>&"})
	if err != nil {
		t.Fatalf("encodeLine() = %v, want no error", err)
	}
	want := "{\"a\":1,\"b\":\"<x>&\"}\n"
	if string(got) != want {
		t.Errorf("encodeLine() = %q, want %q", got, want)
	}
}

// TestBuildFilesRefusesInvalidModel asserts buildFiles validates the model before returning files.
func TestBuildFilesRefusesInvalidModel(t *testing.T) {
	m := madeUpModel()
	m.Items[2].Place[1].Size = 127 // the declared place is not that of its bytes
	if _, err := buildFiles(m); err == nil {
		t.Error("buildFiles() = nil error for a broken place, want an error")
	}
}

// TestBuildFilesRefusesBadText asserts invalid UTF-8 and empty required text are refused before
// encoding, because Go's encoder would silently replace invalid UTF-8 and the format writes no
// empty string. The text-field mutations pass model.validate, so their refusal provably comes from
// the text checks; the path mutation is already refused by model validation, and buildFiles must
// refuse it too.
func TestBuildFilesRefusesBadText(t *testing.T) {
	tests := []struct {
		name           string
		mutate         func(m *model)
		wantValidateOK bool
	}{
		{"invalid UTF-8 type", func(m *model) { m.Items[2].Type = "sect\xffion" }, true},
		{"empty type", func(m *model) { m.Items[1].Type = "" }, true},
		{"empty subtype", func(m *model) { m.Items[0].Subtype = "" }, true},
		{"invalid UTF-8 packing", func(m *model) { m.Items[1].Packing = "lz\xffma" }, true},
		{"invalid UTF-8 path", func(m *model) { m.Items[2].Path = "0.0.\xff" }, false},
	}
	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			m := madeUpModel()
			tc.mutate(&m)
			if err := m.validate(); tc.wantValidateOK && err != nil {
				t.Fatalf("validate() = %v, want nil so the refusal comes from the text checks", err)
			}
			if _, err := buildFiles(m); err == nil {
				t.Error("buildFiles() = nil error, want an error")
			}
		})
	}
}
