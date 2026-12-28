// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"strings"
	"testing"
)

func TestTokenRules(t *testing.T) {
	good := []string{
		`{}`, `{ }`, "{\t\"a\"\t: [ ] , \"b\" :{ }\t}",
		`{"a":0,"b":9007199254740991,"c":true,"d":false,"e":null,"f":[1,[2],{}]}`,
		`{"a":"\"\\\/\b\f\n\r\t\u0000\u00e9\uD83D\ude00"}`,
		"{\"a\":\"\u0085\u2028\u2029\ufeff\U0010ffff\x7f\"}",
		`{"a":{"a":{"a":1}},"A":1,"":2}`,
		`{"a":1,"\u00e9":2,"e":3}`,
	}
	for _, line := range good {
		if _, err := parse(line, &arena{}); err != nil {
			t.Errorf("%q: %v", line, err)
		}
	}
	bad := map[string][]string{
		"number": {`{"a":-1}`, `{"a":-0}`, `{"a":01}`, `{"a":00}`, `{"a":1.0}`, `{"a":1e2}`, `{"a":1E2}`,
			`{"a":9007199254740992}`, `{"a":99999999999999999999999999999999}`, `{"x-a":[1.5]}`, `{"a":1-1}`},
		"twice": {`{"a":1,"a":1}`, `{"a":1,"\u0061":2}`, `{"b":[{"a":1,"c":2,"a":3}]}`, `{"x-a":{"":1,"":2}}`,
			`{"1":0,"2":0,"3":0,"4":0,"5":0,"6":0,"7":0,"8":0,"9":0,"a":0,"b":0,"c":0,"d":0,"e":0,"f":0,` +
				`"g":0,"h":0,"8":0}`},
		"character": {`{"a":"\ud800"}`, `{"a":"\udc00"}`, `{"a":"\ud800x"}`, `{"a":"\ud800\n"}`, `{"a":"\ud800\ud800"}`,
			`{"a":"\udc00\ud800"}`, `{"\ud800":1}`, `{"a":"\ud83d\u0041"}`},
		"UTF-8": {"{\"a\":\"\xff\"}", "{\"a\":\"\xc3\"}", "{\"a\":\"\xc0\x80\"}", "{\"a\":\"\xed\xa0\x80\"}",
			"{\"a\":\"\xf4\x90\x80\x80\"}", "{\"\x80\":1}", "{\"a\":\"\\n\xe2\x82\"}"},
		"control": {"{\"a\":\"\x00\"}", "{\"a\":\"\t\"}", "{\"\x1f\":1}", "{\"a\":\"\\n\x01\"}"},
		"JSON": {`{"a":NaN}`, `{"a":Infinity}`, `{"a":True}`, `{"a":'b'}`, `{"a":nul}`, `{"a":}`, `{"a":[1,]}`,
			`{"a":[,]}`, `{"a":+1}`},
		"field": {`{a:1}`, `{"a":0x1}`, `{"a":1,}`, `{,}`, `{"a":1/**/}`, `{"a":1 "b":2}`, `{"a":truex}`, `{"a" 1}`,
			"{\v\"a\":1}", "{\u00a0}"},
		"list":   {`{"a":[1 2]}`, `{"a":[1}`, `{"a":[1:2]}`},
		"behind": {`{}{}`, `{} {}`, `{}}`, `{"a":1}}`},
		"ends": {`{"a":"}`, `{"a":"\u12}`, `{"a":"\}`, `{"a":"\`, `{"a":`, `{"a":"\u`, `{"a":"\ud800\u`, `{"a`,
			`{"a":[`},
		"hex":        {`{"a":"\u12g4"}`, `{"a":"\u 123"}`, `{"a":"\u+123"}`},
		"needs none": {`{"a":"\x"}`, `{"a":"\'"}`, `{"a":"\U0041"}`},
	}
	for words, all := range bad {
		for _, line := range all {
			_, err := parse(line, &arena{})
			if err == nil {
				t.Errorf("%q is taken", line)
			} else if words != "ends" && !strings.Contains(err.Error(), words) {
				t.Errorf("%q: the reason %q doesn't have %q", line, err, words)
			}
		}
	}
}

func TestDecodedText(t *testing.T) {
	v, err := parse(`{"a\u0062":"x\ud83d\ude00\ty","n":[1,{"b":"c"}]}`, &arena{})
	if err != nil {
		t.Fatal(err)
	}
	if got := v.Field("ab").Text(); got != "x\U0001f600\ty" {
		t.Errorf("%q", got)
	}
	if e := v.Field("n").Elements(); len(e) != 2 || e[0].Number() != 1 || e[1].Field("b").Text() != "c" {
		t.Error(e)
	}
}

// The values of a line must not show anything of the line before.
func TestArenaIsClean(t *testing.T) {
	a := &arena{}
	long := `{"a":[` + strings.Repeat(`{"b":"c","d":7},`, 2000) + `1]}`
	for i := 0; i < 3; i++ {
		a.reset()
		if _, err := parse(long, a); err != nil {
			t.Fatal(err)
		}
	}
	a.reset()
	for _, slab := range a.slabs {
		for _, v := range slab {
			if v != (Value{}) {
				t.Fatal(v)
			}
		}
	}
}

func TestForms(t *testing.T) {
	for _, one := range []struct {
		name      string
		is        func(string) bool
		good, bad []string
	}{
		{"address", isAddress, []string{"0x0", "0x906ea", "0xffffffffffffffff"},
			[]string{"", "0x", "0", "0x00", "0x01", "0xA", "0X1", "0x10000000000000000", "0xg", "906ea"}},
		{"bytes", isBytes, []string{"", "00", "0001ff"}, []string{"0", "0G", "FF", "..", "0x00"}},
		{"pattern", isPattern, []string{"00", "4.", "..", ".f"}, []string{"", ".", "4F", "4 "}},
		{"guid", isGUID, []string{guidA}, []string{"", strings.ToLower(guidA), "{" + guidA + "}", guidA[1:] + "-",
			"AAAAAAAA00000-0000-0000-000000000000"}},
		{"name", isFixedName, []string{"a", "16-bit", "dxe-driver"},
			[]string{"", "-a", "a-", "a--b", "A", "a_b", "a b"}},
		{"code", isMessageCode, []string{"VOL-012", "no-version", "a"}, []string{"", "-", "A_B", "A-", "A--B", "@"}},
		{"path", isPath, []string{"0", "0.0.1", "0.9007199254740991", "0" + strings.Repeat(".1", 127)},
			[]string{"", ".", "0.", ".0", "00", "0.01", "0..1", "a", "0.9007199254740992", "0.-1",
				"0" + strings.Repeat(".1", 128)}},
		{"which", isWhich, []string{"all", "1/1", "2/3", "9007199254740991/9007199254740991"},
			[]string{"", "All", "0/1", "1/0", "3/2", "01/2", "1", "1/", "/1", "1/2/3", "1/9007199254740992", " 1/2"}},
		{"text", isText, []string{"a", strings.Repeat("\u20ac", maxText)},
			[]string{"", strings.Repeat("a", maxText+1)}},
	} {
		for _, s := range one.good {
			if !one.is(s) {
				t.Errorf("%q is no %s", s[:min(len(s), 50)], one.name)
			}
		}
		for _, s := range one.bad {
			if one.is(s) {
				t.Errorf("%q is a %s", s[:min(len(s), 50)], one.name)
			}
		}
	}
}
