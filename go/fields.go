// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
	"strings"
)

// form checks the value of a field. It gets the stream, as an object in changes can't have unknown fields, and a
// place has to lie in the image.
type form func(s *stream, v *Value) error

// field is a field that a line or an object can have.
type field struct {
	name string
	need bool // It is always there
	form form
}

const (
	always = true
	maybe  = false
)

// structural are the fields that a line can't have if its kind doesn't list them. All others are skipped then, but
// not in changes.
var structural = names("data", "list", "plan", "line", "new_image", "image", "module", "continues", "alignment")

// line checks the fields of a whole line.
func (s *stream) line(v *Value, known []field) error {
	return s.fields(v, known, true)
}

func (s *stream) fields(v *Value, known []field, isLine bool) error {
	if v.shape != isObject {
		return errors.New("it is no object")
	}
	found := uint64(0)
	for m := v.first; m != nil; m = m.next {
		i := find(known, m.key)
		switch {
		case i >= 0:
			found |= 1 << i
			if err := known[i].form(s, m); err != nil {
				return within(m.key, err)
			}
		case isLine && m.key == "kind" || strings.HasPrefix(m.key, "x-"):
		case s.isChanges():
			return fmt.Errorf("the field %s is unknown, and nothing unknown is allowed in changes", show(m.key))
		case isLine && structural[m.key]:
			return fmt.Errorf("the field %s doesn't belong into this line", m.key)
		}
	}
	for i, f := range known {
		if f.need && found&(1<<i) == 0 {
			return fmt.Errorf("the field %s is missing", f.name)
		}
	}
	return nil
}

func find(known []field, name string) int {
	for i := range known {
		if known[i].name == name {
			return i
		}
	}
	return -1
}

// fieldError says in which field something is wrong. The names are joined for an object in an object.
type fieldError struct {
	path string
	err  error
}

func (e *fieldError) Error() string { return e.path + ": " + e.err.Error() }
func (e *fieldError) Unwrap() error { return e.err }

func within(name string, err error) error {
	if inner, ok := err.(*fieldError); ok {
		return &fieldError{name + "." + inner.path, inner.err}
	}
	return &fieldError{name, err}
}

func number(least, most uint64) form {
	return func(_ *stream, v *Value) error {
		if v.shape != isNumber {
			return errors.New("it is no number")
		}
		if v.number < least || v.number > most {
			return fmt.Errorf("%d is not from %d to %d", v.number, least, most)
		}
		return nil
	}
}

func str(is func(string) bool, what string) form {
	return func(_ *stream, v *Value) error {
		if v.shape != isString {
			return errors.New("it is no string")
		}
		if !is(v.text) {
			return fmt.Errorf("%s is no %s", show(v.text), what)
		}
		return nil
	}
}

// oneOf is the form of a field whose names are all known. A field that can get new ones within the version has the form
// fixedName, and an unknown one there is none of those that a rule names.
func oneOf(set nameSet) form {
	return str(func(s string) bool { return set[s] }, "value that this field can have")
}

func object(known []field) form {
	return func(s *stream, v *Value) error { return s.fields(v, known, false) }
}

// listOf checks each element of a list, which is never empty.
func listOf(of form, most int) form {
	return func(s *stream, v *Value) error {
		if v.shape != isList {
			return errors.New("it is no list")
		}
		if v.count == 0 {
			return errors.New("the list is empty")
		}
		if v.count > most {
			return fmt.Errorf("the list has %d elements and not at most %d", v.count, most)
		}
		for e := v.first; e != nil; e = e.next {
			if err := of(s, e); err != nil {
				return err
			}
		}
		return nil
	}
}

func boolean(_ *stream, v *Value) error {
	if v.shape != isTrue && v.shape != isFalse {
		return errors.New("it is neither true nor false")
	}
	return nil
}

func onlyTrue(_ *stream, v *Value) error {
	if v.shape != isTrue {
		return errors.New("it is not true, which is its only value")
	}
	return nil
}

const anyCount = maxLine // More elements than a line can have

var (
	count      = number(0, maxNumber)
	fromOne    = number(1, maxNumber)
	headerByte = number(0, 255)
	fileSize   = number(0, maxFileSize)
	text       = str(isText, "text of 1 to 65536 characters")
	fixedName  = str(isFixedName, "fixed name")
	guid       = str(isGUID, "GUID in capital letters")
	sha256Hex  = str(isSHA256, "SHA-256 in lower-case letters")
	address    = str(isAddress, "address, as 0x906ea is one")
	hexBytes   = str(func(s string) bool { return s != "" && isBytes(s) }, "list of bytes in lower-case hex digits")
	maybeBytes = str(isBytes, "list of bytes in lower-case hex digits")
	path       = str(isPath, "path of at most 128 rows")

	fileFields = []field{{"sha256", always, sha256Hex}, {"size", always, fileSize}}
	aFile      = object(fileFields)

	rangeFields = []field{{"at", always, count}, {"size", always, count}}
	aRange      = object(rangeFields)
	aPlace      = listOf(aRange, maxRanges)
)
