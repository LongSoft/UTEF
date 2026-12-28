// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
)

// changesState sums up what is limited for all changes of a stream together.
type changesState struct {
	patches   int
	findBytes int
}

var changeFields = []field{
	{"do", always, oneOf(namesChangeDo)},
	{"item", always, itemOfChange},
	{"part", maybe, oneOf(namesChangePart)},
	{"position", maybe, oneOf(namesChangePosition)},
	{"file", maybe, fileName},
	{"sha256", maybe, sha256Hex},
	{"size", maybe, fileSize},
	{"bytes", maybe, hexBytes},
	{"patches", maybe, listOf(object(patchFields), maxPatches)},
}

var patchFields = []field{
	{"write", always, str(isPattern, "list of bytes, with a dot for a digit that stays")},
	{"find", maybe, str(isPattern, "list of bytes, with a dot for any digit")},
	{"offset", maybe, count},
}

var whichField = field{"which", maybe, str(isWhich, "which, as 2/3 is one")}

func isWhich(s string) bool {
	_, ok := parseWhich(s)
	return ok
}

// namings are the forms of an item in a change apart from a pointing object. As nothing unknown is allowed in changes,
// a mixture of two forms has an unknown field in each.
var namings = []struct {
	name   string
	fields []field
}{
	{"guid", []field{{"guid", always, guid}, {"number", maybe, headerByte}, whichField}},
	{"volume", []field{{"volume", always, guid}, whichField}},
	{"region", []field{{"region", always, oneOf(namesItemNameRegion)}, whichField}},
	{"microcode", []field{{"microcode", always, address}, whichField}},
}

func itemOfChange(s *stream, v *Value) error {
	if isPointing(v) {
		return pointing(s, v)
	}
	for _, naming := range namings {
		if v.Field(naming.name) != nil {
			return s.fields(v, naming.fields, false)
		}
	}
	return errors.New("it is none of the six forms that name an item")
}

func isPointing(item *Value) bool {
	return item.Field("place") != nil || item.Field("type") != nil
}

func (s *stream) change(v *Value) error {
	do, item := v.Field("do").Text(), v.Field("item")
	hasPayload := do == "replace" || do == "insert"
	for _, rule := range []struct {
		field     string
		has, need bool
	}{
		{"part", do == "replace", false},
		{"position", do == "insert", do == "insert"},
		{"patches", do == "patch", do == "patch"},
		{"file", hasPayload, false},
		{"bytes", hasPayload, false},
		{"sha256", v.Field("file") != nil, false},
		{"size", v.Field("file") != nil, false},
	} {
		if isThere := v.Field(rule.field) != nil; isThere && !rule.has {
			return fmt.Errorf("the field %s doesn't belong here", rule.field)
		} else if !isThere && rule.need {
			return fmt.Errorf("the field %s is missing", rule.field)
		}
	}
	if hasPayload && (v.Field("file") == nil) == (v.Field("bytes") == nil) {
		return errors.New("there has to be either file or bytes")
	}
	if do == "patch" {
		if err := s.patches(v.Field("patches"), item); err != nil {
			return err
		}
	}
	if !s.o.canLook() { // Such a reader takes the change without knowing its items
		return nil
	}
	items, err := s.o.Tree.meant(item, do == "patch")
	if err != nil {
		return err
	}
	s.found = append(s.found, Found{s.lines + 1, items})
	return nil
}

// patches checks what the forms of the fields can't tell. The bounds of the body are those of whoever applies them.
func (s *stream) patches(list, item *Value) error {
	if isPointing(item) {
		if !typeNamed(item.Field("type").Text()).isSection {
			return errors.New("only a section can have patches")
		}
	} else if item.Field("guid") == nil || item.Field("number") == nil {
		return errors.New("a patch needs a guid with a number, or a place")
	}
	if s.changes.patches += list.count; s.changes.patches > maxStreamPatches {
		return fmt.Errorf("the stream has more than %d patches", maxStreamPatches)
	}
	for patch := list.first; patch != nil; patch = patch.next {
		find := patch.Field("find")
		if (find == nil) == (patch.Field("offset") == nil) {
			return errors.New("a patch has to have either find or offset")
		}
		size := len(find.Text()) / 2
		if size > maxFind {
			return fmt.Errorf("find has %d bytes and not at most %d", size, maxFind)
		}
		if s.changes.findBytes += size; s.changes.findBytes > maxStreamFind {
			return fmt.Errorf("all find of the stream have more than %d bytes", maxStreamFind)
		}
	}
	return nil
}

// endOfChanges refuses a list that isn't whole. An exit is there only if its writer had to stop.
func (s *stream) endOfChanges(v *Value, exit string) error {
	switch {
	case exit == "done":
		return errors.New("the end of changes has no exit if they are complete, not even done")
	case exit != "" || s.isProblem:
		return errors.New("the changes are not finished")
	case v.Field("exit_code") != nil:
		return errors.New("there is an exit_code without exit")
	}
	return nil
}
