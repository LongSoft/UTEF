// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"strings"
	"testing"
)

func TestOutcome(t *testing.T) {
	end := func(exit, more string) string {
		return `{"kind":"end","exit":"` + exit + `","exit_code":1` + more + `}`
	}
	image := `,"new_image":{"sha256":"` + hash1 + `","size":100}`
	list, plan := `,"list":{"form":"text"}`, `,"plan":true`
	refusal := `{"kind":"refusal","reason":"build","error":"no-room","missing":0}`
	question := func(allowed string) string {
		return `{"kind":"question","risk":"recovery","text":"a","allowed":` + allowed + `}`
	}
	log := func(more string) string { return `{"kind":"log","result":"changed","text":"a"` + more + `}` }
	remark := `{"kind":"remark","level":"error","text":"a"`
	for _, one := range []struct {
		more  string // Of the line start
		line  string
		end   string
		words string
	}{
		{"", question("true"), end("done", image), ""},
		{plan, log(""), end("done", ""), ""},
		{plan, question("false"), end("open-questions", ""), ""},
		{"", refusal, end("refused", ""), ""},
		{"", refusal, end("wrong-list", ""), ""},
		{list, remark + `,"line":1}`, end("wrong-list", ""), ""},
		{list, `{"kind":"resolved","line":2,"items":[` + pointer("file", 0, 9) + `]}`, end("nothing-to-change", ""),
			""},
		{"", log(`,"written":[{"at":0,"size":100},{"at":100,"size":0}],"packed_size":1`), end("done", image), ""},
		{"", `{"kind":"message","level":"info","code":"a","text":"b"}`, end("no-memory", ""), ""},

		{"", log(""), end("done", ""), "new_image"},
		{"", log(""), end("wrong-file", image), "new_image"},
		{plan, log(""), end("done", image), "new_image"},
		{`,"plan":false`, log(""), end("done", image), "plan"},
		{"", log(`,"written":[{"at":1,"size":100}]`), end("done", image), "written"},
		{"", log(`,"written":[{"at":1,"size":1}]`), end("wrong-file", ""), "written"},
		{plan, log(`,"written":[{"at":1,"size":1}]`), end("done", ""), "written"},
		{"", log(`,"written":[]`), end("done", image), "empty"},
		{"", log(`,"packed_size":0`), end("done", image), "packed_size"},
		{"", log(`,"line":1`), end("done", image), "line"},
		{"", log(""), end("refused", ""), "no refusal"},
		{"", log(""), end("open-questions", ""), "no question"},
		{"", question("true"), end("open-questions", ""), "no question"},
		{"", refusal, end("open-questions", ""), "no question"},
		{"", refusal, end("done", image), "refusal"},
		{"", question("false"), end("done", image), "open"},
		{"", question("null"), end("done", image), "allowed"},
		{"", remark + `,"line":1}`, end("wrong-list", ""), "names no list"},
		{list, remark + `,"line":0}`, end("wrong-list", ""), "line"},
		{list, strings.Replace(remark, "error", "warning", 1) + `}`, end("wrong-list", ""), "level"},
		{list, remark + `,"items":[]}`, end("wrong-list", ""), "empty"},
		{list, `{"kind":"resolved","line":2}`, end("wrong-list", ""), "items is missing"},
		{"", `{"kind":"refusal","reason":"container","error":"no-room"}`, end("refused", ""), "reason isn't build"},
		{"", `{"kind":"refusal","reason":"build","error":"no-such-item","missing":1}`, end("refused", ""), "missing"},
		{"", `{"kind":"refusal","reason":"build","missing":1}`, end("refused", ""), "missing"},
		{"", `{"kind":"refusal","reason":"build","error":"needs-version3"}`, end("refused", ""), "drafts"},
		{"", `{"kind":"refusal","reason":"build","error":"needs-version4"}`, end("refused", ""), ""},
		{"", `{"kind":"refusal","reason":"build","error":"needs-version4","missing":1}`, end("refused", ""), "missing"},
		{"", `{"kind":"refusal","reason":"built","error":"no-room"}`, end("refused", ""), "reason isn't build"},
		{"", `{"kind":"refusal","reason":"Build"}`, end("refused", ""), "reason"},
		{"", strings.Replace(question("true"), "recovery", "new-risk", 1), end("done", image), ""},
		{"", strings.Replace(question("false"), "recovery", "new-risk", 1), end("open-questions", ""), ""},
		{"", strings.Replace(question("false"), "recovery", "new-risk", 1), end("done", image), "open"},
		{"", `{"kind":"refusal","reason":"container","tried":{"x-a":1}}`, end("refused", ""), "neither an item"},
		{"", `{"kind":"message","level":"info","code":"a","text":"b","module":1}`, end("no-memory", ""), "module"},
		{`,"list":{"form":"xml"}`, log(""), end("no-memory", ""), "form"},
	} {
		short := "n"
		if one.words == "" {
			short = "Y"
		}
		want(t, one.more+one.line+one.end, lines(startOf("outcome", one.more), one.line, one.end), Options{}, short,
			one.words)
	}
}

func TestRun(t *testing.T) {
	module := `{"kind":"module","id":1,"role":"main"}`
	g := `,"guid":"` + guidA + `"`
	call := func(more string) string { return `{"kind":"call","module":1,` + more + `}` }
	for _, one := range []struct{ line, words string }{
		{call(`"what":"entry","ending":"returned","status":"0x0","status_name":"success","address":"0x1"`), ""},
		{call(`"what":"entry","ending":"fault","reason":"a"`), ""},
		{call(`"what":"notification","ending":"fault","reason":"a","number":0` + g), ""},
		{call(`"what":"handler","ending":"fault","reason":"a"`), ""},
		{call(`"what":"entry","ending":"returned"`), "status"},
		{call(`"what":"entry","ending":"returned","status":"0x0","reason":"a"`), "reason"},
		{call(`"what":"entry","ending":"loop","status":"0x0"`), "status"},
		{call(`"what":"entry","ending":"loop"`), "reason"},
		{call(`"what":"entry","ending":"loop","reason":"a","status_name":"a"`), "status_name"},
		{call(`"what":"entry","ending":"loop","reason":"a","number":1`), "neither a guid nor"},
		{call(`"what":"entry","ending":"loop","reason":"a"` + g), "neither a guid nor"},
		{call(`"what":"notification","ending":"loop","reason":"a"`), "needs a guid"},
		{call(`"what":"entry","ending":"ended","reason":"a"`), ""},
		{call(`"what":"entry","ending":"ended"`), "reason"},
		{call(`"what":"entry","ending":"ended","status":"0x0"`), "status"},
		{call(`"what":"exit","ending":"loop","reason":"a"`), "what"},
		{strings.Replace(call(`"what":"entry","ending":"loop","reason":"a"`), "1", "2", 1), "module 2"},

		{`{"kind":"module","id":2,"role":"needed","wanted_for":"` + guidA + `"}`, ""},
		{`{"kind":"module","id":2,"role":"main","wanted_for":"` + guidA + `"}`, "wanted_for"},
		{`{"kind":"module","id":0,"role":"main"}`, "id"},
		{module, "two modules"},
		{`{"kind":"module","id":2,"role":"main","module":1}`, "module"},

		{`{"kind":"interface","change":"called","provider":1,"times":0,"function":0` + g + `}`, ""},
		{`{"kind":"interface","change":"called","provider":2` + g + `}`, "module 2"},
		{`{"kind":"interface","change":"called"}`, "guid is missing"},
		{`{"kind":"variable","module":1,"name":"a","change":"read","bytes":""` + g + `}`, ""},
		{`{"kind":"variable","module":1,"name":"","change":"read"` + g + `}`, "name"},
		{`{"kind":"handler","module":1,"how":"guid","function":"0x1"` + g + `}`, ""},
		{`{"kind":"handler","module":1,"how":"software","number":1,"function":"0x1"}`, ""},
		{`{"kind":"handler","module":1,"how":"guid","function":"0x1"}`, "exactly if how is guid"},
		{`{"kind":"handler","module":1,"how":"software","function":"0x1"` + g + `}`, "exactly if how is guid"},
		{`{"kind":"handler","module":1,"how":"guid","number":1,"function":"0x1"` + g + `}`, "no number"},
		{`{"kind":"handler","module":1,"how":"new-way","number":1,"function":"0x1"}`, ""},
		{`{"kind":"handler","module":1,"how":"new-way","function":"0x1"` + g + `}`, "exactly if how is guid"},
		{`{"kind":"access","module":1,"how":"new-way","where":"buffer","address":"0x1","size":1,"from":"0x1",` +
			`"times":1}`, "how"},
		{`{"kind":"access","module":1,"how":"run","where":"buffer","address":"0x1","size":1,"from":"0x1"}`,
			"times is missing"},
		{`{"kind":"code","code_type":"0x1","value":"0x1"}`, ""},
		{`{"kind":"code","value":"0x1"}`, "either code_type or port"},
		{`{"kind":"code","port":"0x1","code_type":"0x1","value":"0x1"}`, "either code_type or port"},
		{`{"kind":"code","code_type":"0x1","value":"0x1","type":"0x1"}`, "drafts"},
		{`{"kind":"code","port":"0x1","value":"0x1","module":1}`, "module"},
		{`{"kind":"hob","number":65535,"bytes":""}`, ""},
		{`{"kind":"hob","number":65536,"bytes":""}`, "number"},
		{`{"kind":"hob","number":1,"type":1,"bytes":""}`, "drafts"},
		{`{"kind":"service","name":"a","times":1,"provider":9}`, ""},
		{`{"kind":"made-up","text":"a"}`, "times is missing"},
		{`{"kind":"state","boot_mode":"0x0","ignored_writes":0}`, "second state"},
		{`{"kind":"message","level":"info","code":"a","text":"b","module":1}`, ""},
		{`{"kind":"message","level":"info","code":"a","text":"b","module":2}`, "module 2"},
	} {
		short := "n"
		if one.words == "" {
			short = "Y"
		}
		state := `{"kind":"state","boot_mode":"0x0","ignored_writes":0}`
		want(t, one.line, lines(startOf("run", ""), module, state, one.line, endDone), Options{}, short, one.words)
	}
	bare := `{"kind":"start","format":"utef","version":1,"content":"run","program":"a","program_version":"b"}`
	want(t, "item without an image", lines(bare, strings.Replace(module, "}", `,"item":`+pointer("file", 0, 9)+"}", 1),
		endDone), Options{}, "n", "no image")
}

// The words of a report that can be new ones reach whoever reads it as they were written, and it can ask for each
// whether this reader knows it.
func TestWordsOfReportsAreKept(t *testing.T) {
	long := strings.Repeat("long-", 20_000) + "word"
	outcome, run := startOf("outcome", ""), startOf("run", "")
	module := `{"kind":"module","id":1,"role":"main"}`
	refused, stopped := `{"kind":"end","exit":"refused","exit_code":1}`, `{"kind":"end","exit":"wrong-file","exit_code":1}`
	for _, one := range []struct {
		field string
		known nameSet
		lines []string
	}{
		{"reason", namesRefusalReason, []string{outcome, `{"kind":"refusal","reason":"WORD"}`, refused}},
		{"error", namesRefusalError, []string{outcome, `{"kind":"refusal","reason":"build","error":"WORD"}`, refused}},
		{"risk", namesQuestionRisk, []string{outcome,
			`{"kind":"question","risk":"WORD","text":"a","allowed":true}`, stopped}},
		{"result", namesLogResult, []string{outcome, `{"kind":"log","result":"WORD","text":"a"}`, stopped}},
		{"how", namesHandlerHow, []string{run, module,
			`{"kind":"handler","module":1,"how":"WORD","function":"0x1"}`, endDone}},
		{"ending", namesCallEnding, []string{run, module,
			`{"kind":"call","module":1,"what":"entry","ending":"WORD","reason":"a"}`, endDone}},
	} {
		with := func(word string) (short, got string) {
			o := Options{Line: func(v *Value) {
				if v.Field(one.field) == nil {
					return
				}
				got = v.Field(one.field).Text()
				if v.IsWordKnown(one.field) != one.known[word] {
					t.Errorf("%s: %.99q is known or not", one.field, word)
				}
			}}
			short, _ = say(t, strings.NewReader(strings.Replace(lines(one.lines...), "WORD", word, 1)), o)
			return short, got
		}
		words := []string{"no-such-word", "unknown", long}
		for word := range one.known {
			if word != "guid" && word != "returned" { // These need other fields
				words = append(words, word)
			}
		}
		for _, word := range words {
			if short, got := with(word); short != "Y" || got != word {
				t.Errorf("%s: %.99q is %s, %.99q", one.field, word, short, got)
			}
		}
		for _, word := range []string{"", "No-such-word", "no_such_word", "no-such-word-"} {
			if short, _ := with(word); short != "n" {
				t.Errorf("%s: %q is taken", one.field, word)
			}
		}
	}
}

func TestIsWordKnown(t *testing.T) {
	for _, one := range []struct {
		line, field string
		isKnown     bool
	}{
		{`{"kind":"refusal","reason":"build"}`, "reason", true},
		{`{"kind":"refusal","reason":"build"}`, "error", true}, // It has none
		{`{"kind":"refusal","reason":"build","error":"no-room"}`, "error", true},
		{`{"kind":"refusal","reason":"no-room"}`, "reason", false},
		{`{"kind":"handler","how":"any"}`, "how", true},
		{`{"kind":"access","how":"read"}`, "how", false}, // No field that can have new words
		{`{"kind":"question","risk":"recovery"}`, "risks", false},
		{`{"risk":"recovery"}`, "risk", false},
	} {
		line, err := parse(one.line, &arena{})
		if err != nil {
			t.Fatal(err)
		}
		if got := line.IsWordKnown(one.field); got != one.isKnown {
			t.Errorf("%s of %s: %v", one.field, one.line, got)
		}
	}
}
