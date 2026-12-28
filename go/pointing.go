// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
)

// Range is a part of the image, of an inner or of the data file.
type Range struct {
	At, Size uint64
}

// end can't overflow, as both numbers are below 2^53.
func (r Range) end() uint64 { return r.At + r.Size }

// lies is true for an empty range at the end too.
func (r Range) lies(in Range) bool { return r.At >= in.At && r.end() <= in.end() }

func (v *Value) toRange() Range {
	return Range{v.Field("at").Number(), v.Field("size").Number()}
}

// Pointer names an item by its place and its type. The path of a pointing object is only a hint, so it isn't here.
type Pointer struct {
	Place []Range
	Type  string
	GUID  string // Empty if the object carries none
}

// Pointer returns what a pointing object says, for a value that was checked.
func (v *Value) Pointer() Pointer {
	p := Pointer{Type: v.Field("type").Text(), GUID: v.Field("guid").Text()}
	place := v.Field("place")
	if place != nil {
		p.Place = make([]Range, 0, place.count)
		for r := place.first; r != nil; r = r.next {
			p.Place = append(p.Place, r.toRange())
		}
	}
	return p
}

var pointingFields = []field{
	{"place", always, aPlace},
	{"type", always, pointedType},
	{"guid", maybe, guid},
	{"path", maybe, path},
}

// pointedType takes a type that this reader doesn't know everywhere but in changes.
func pointedType(s *stream, v *Value) error {
	if err := fixedName(s, v); err != nil {
		return err
	}
	if s.isChanges() && typeNamed(v.text) == unknownType {
		return fmt.Errorf("the type %s is unknown, and nothing unknown is allowed in changes", show(v.text))
	}
	return nil
}

// pointing is the form of an object that points to an item. In a tree its lines are looked for anyway, so only the
// other contents need the bound of the image here.
func pointing(s *stream, v *Value) error {
	if err := s.fields(v, pointingFields, false); err != nil {
		return err
	}
	if s.image == nil {
		return errors.New("a line points to an item, and start names no image")
	}
	first := v.Field("place").first.toRange()
	if !first.lies(Range{0, s.image.Size}) {
		return errors.New("the first range of the place reaches beyond the image")
	}
	s.points = true
	return nil
}
