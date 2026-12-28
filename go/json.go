// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
	"strings"
	"unicode/utf16"
	"unicode/utf8"
)

// parser applies the token rules of the JSON profile. encoding/json can't do that, as it takes a field twice, half a
// character and bytes that are no UTF-8.
type parser struct {
	s     string
	at    int
	arena *arena
}

var (
	errOpenString = errors.New("the line ends within a string")
	errNoUTF8     = errors.New("a string is no valid UTF-8")
	errHalf       = errors.New("the escape of half a character is not allowed")
)

// parse reads a line without its line feed. Its values are taken from the arena.
func parse(line string, a *arena) (*Value, error) {
	p := parser{s: line, arena: a}
	v, err := p.value(1)
	if err != nil {
		return nil, err
	}
	if p.at != len(p.s) {
		return nil, fmt.Errorf("behind the object there is %s", p.word())
	}
	return v, nil
}

// value reads one value. An object or a list has the given depth. It calls itself, but never deeper than the limit.
func (p *parser) value(depth int) (*Value, error) {
	if p.at == len(p.s) {
		return nil, errors.New("the line ends where a value belongs")
	}
	v := p.arena.take()
	var err error
	switch c := p.s[p.at]; {
	case c == '{' || c == '[':
		if depth > maxDepth {
			return nil, fmt.Errorf("the line is nested more than %d deep", maxDepth)
		}
		p.at++
		if c == '{' {
			err = p.object(v, depth)
		} else {
			err = p.list(v, depth)
		}
	case c == '"':
		v.shape = isString
		v.text, err = p.str()
	case c == '-' || isDigit(c):
		v.shape = isNumber
		v.number, err = p.num()
	case p.eatWord("true"):
		v.shape = isTrue
	case p.eatWord("false"):
		v.shape = isFalse
	case p.eatWord("null"):
		v.shape = isNull
	default:
		err = fmt.Errorf("%s is no value of JSON", p.word())
	}
	return v, err
}

func (p *parser) object(v *Value, depth int) error {
	v.shape = isObject
	p.space()
	if p.eat('}') {
		return nil
	}
	last := &v.first
	for {
		p.space()
		if p.at == len(p.s) || p.s[p.at] != '"' {
			return errors.New("the name of a field is missing")
		}
		key, err := p.str()
		if err != nil {
			return err
		}
		p.space()
		if !p.eat(':') {
			return fmt.Errorf("behind the field name %s there is no colon", show(key))
		}
		p.space()
		member, err := p.value(depth + 1)
		if err != nil {
			return err
		}
		member.key = key
		*last, last = member, &member.next
		v.count++
		p.space()
		if p.eat('}') {
			return checkTwice(v)
		}
		if !p.eat(',') {
			return fmt.Errorf("behind the field %s there is neither a comma nor the end of the object", show(key))
		}
	}
}

func (p *parser) list(v *Value, depth int) error {
	v.shape = isList
	p.space()
	if p.eat(']') {
		return nil
	}
	last := &v.first
	for {
		p.space()
		element, err := p.value(depth + 1)
		if err != nil {
			return err
		}
		*last, last = element, &element.next
		v.count++
		p.space()
		if p.eat(']') {
			return nil
		}
		if !p.eat(',') {
			return errors.New("behind a value of a list there is neither a comma nor the end of the list")
		}
	}
}

// checkTwice looks for a field that is twice in an object. A large object needs a map, or the time would grow with the
// square of its size.
func checkTwice(v *Value) error {
	const few = 16
	if v.count <= few {
		for m := v.first; m != nil; m = m.next {
			for other := v.first; other != m; other = other.next {
				if other.key == m.key {
					return errTwice(m.key)
				}
			}
		}
		return nil
	}
	seen := make(map[string]struct{}, v.count)
	for m := v.first; m != nil; m = m.next {
		if _, ok := seen[m.key]; ok {
			return errTwice(m.key)
		}
		seen[m.key] = struct{}{}
	}
	return nil
}

func errTwice(key string) error {
	return fmt.Errorf("the field %s is twice in an object", show(key))
}

// num reads a number. All forms but a plain decimal one are refused, as after parsing nobody can tell 1e2 from 100.
func (p *parser) num() (uint64, error) {
	start, n := p.at, uint64(0)
	for ; p.at < len(p.s) && isDigit(p.s[p.at]); p.at++ {
		if n = n*10 + uint64(p.s[p.at]-'0'); n > maxNumber {
			p.at = start
			return 0, fmt.Errorf("the number %s is larger than 2^53 - 1", p.word())
		}
	}
	hasZero := p.at > start+1 && p.s[start] == '0'
	if hasZero || p.at == start || p.at < len(p.s) && strings.IndexByte(".eE+-", p.s[p.at]) >= 0 {
		p.at = start
		return 0, fmt.Errorf("the number %s is not allowed, only plain decimal ones are", p.word())
	}
	return n, nil
}

// str reads a string or the name of a field, and decodes its escapes.
func (p *parser) str() (string, error) {
	p.at++
	start := p.at
	if err := p.plain(); err != nil {
		return "", err
	}
	if p.s[p.at] == '"' { // Without an escape it is a part of the line, and needs no memory of its own
		p.at++
		return p.s[start : p.at-1], nil
	}
	decoded := []byte(p.s[start:p.at])
	for p.s[p.at] == '\\' {
		r, err := p.escape()
		if err != nil {
			return "", err
		}
		decoded = utf8.AppendRune(decoded, r)
		start = p.at
		if err := p.plain(); err != nil {
			return "", err
		}
		decoded = append(decoded, p.s[start:p.at]...)
	}
	p.at++
	return string(decoded), nil
}

// plain passes all characters before the next quote or backslash. Without an error there is one of them.
func (p *parser) plain() error {
	for p.at < len(p.s) {
		c := p.s[p.at]
		switch {
		case c == '"' || c == '\\':
			return nil
		case c < ' ':
			return fmt.Errorf("a string has the control character U+%04X without an escape", c)
		case c < utf8.RuneSelf:
			p.at++
		default:
			r, size := utf8.DecodeRuneInString(p.s[p.at:])
			if r == utf8.RuneError && size == 1 {
				return errNoUTF8
			}
			p.at += size
		}
	}
	return errOpenString
}

func (p *parser) escape() (rune, error) {
	if p.at+1 == len(p.s) {
		return 0, errOpenString
	}
	c := p.s[p.at+1]
	p.at += 2
	switch c {
	case '"', '\\', '/':
		return rune(c), nil
	case 'b':
		return '\b', nil
	case 'f':
		return '\f', nil
	case 'n':
		return '\n', nil
	case 'r':
		return '\r', nil
	case 't':
		return '\t', nil
	case 'u':
		return p.unicode()
	}
	return 0, errors.New("a string has a backslash before a character that needs none")
}

// unicode reads the digits behind \u, and the whole second escape if the first one is half a character.
func (p *parser) unicode() (rune, error) {
	r, err := p.fourDigits()
	if err != nil || !utf16.IsSurrogate(r) {
		return r, err
	}
	if !strings.HasPrefix(p.s[p.at:], `\u`) {
		return 0, errHalf
	}
	p.at += 2
	low, err := p.fourDigits()
	if err != nil {
		return 0, err
	}
	if r = utf16.DecodeRune(r, low); r == utf8.RuneError {
		return 0, errHalf
	}
	return r, nil
}

func (p *parser) fourDigits() (rune, error) {
	if len(p.s)-p.at < 4 {
		return 0, errOpenString
	}
	r := rune(0)
	for _, c := range []byte(p.s[p.at : p.at+4]) {
		switch {
		case isDigit(c):
			r = r<<4 | rune(c-'0')
		case 'a' <= c|0x20 && c|0x20 <= 'f':
			r = r<<4 | rune(c|0x20-'a'+10)
		default:
			return 0, errors.New("a string has \\u without four hex digits")
		}
	}
	p.at += 4
	return r, nil
}

func (p *parser) space() {
	for p.at < len(p.s) && (p.s[p.at] == ' ' || p.s[p.at] == '\t') {
		p.at++
	}
}

func (p *parser) eat(c byte) bool {
	if p.at < len(p.s) && p.s[p.at] == c {
		p.at++
		return true
	}
	return false
}

func (p *parser) eatWord(word string) bool {
	if strings.HasPrefix(p.s[p.at:], word) {
		p.at += len(word)
		return true
	}
	return false
}

// word returns what stands here, for a reason that is told to people.
func (p *parser) word() string {
	rest := p.s[p.at:]
	if end := strings.IndexAny(rest[:min(len(rest), 40)], ",:]} \t"); end > 0 {
		rest = rest[:end]
	}
	return show(rest)
}

// show quotes a string of the input, and cuts it if it is long. Nothing in it can reach a terminal as it is.
func show(s string) string {
	const most = 40
	if len(s) > most {
		return fmt.Sprintf("%+q...", s[:most])
	}
	return fmt.Sprintf("%+q", s)
}

func isDigit(c byte) bool {
	return '0' <= c && c <= '9'
}
