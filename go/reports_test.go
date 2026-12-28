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
		{"", `{"kind":"refusal","reason":"build","error":"needs-version3"}`, end("refused", ""), "error"},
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
