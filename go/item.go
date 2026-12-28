// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
	"strings"
)

// Item is an item of a tree. Its type, subtype and packing are the names that its line has, also those that this reader
// doesn't know. An item of an unknown type can have a number, a GUID and a microcode, or none of them.
type Item struct {
	Path      string
	Type      string
	Subtype   string // Empty if it has none, as are the next three
	GUID      string
	Packing   string
	Microcode string
	HasNumber bool
	Number    uint8
	At        uint64
	Header    uint64
	Body      uint64
	Tail      uint64
	Alignment uint64
	Inner     *Range // In the data file, or nil if its items lie in its body
	Parent    int    // The index of the item around it, or -1 for the root

	kind   *itemType // Its type is never looked up again, as many items can lie in one with a very long name
	space  int       // The nearest item above it with an inner, or -1 if it lies in the image
	isRest bool      // It continues another item

	// What is needed to check the next item in it
	rows    uint64 // How many there are
	lastRow int    // The index of the last one
	free    uint64 // Where that ends
}

// IsTypeKnown is false for a type that isn't in the schema of this reader. The item is right all the same, but nobody
// can say here what the name means.
func (i *Item) IsTypeKnown() bool { return typeNamed(i.Type) != unknownType }

// IsSubtypeKnown is true if there is no subtype. A subtype of an unknown type is never known.
func (i *Item) IsSubtypeKnown() bool { return i.Subtype == "" || typeNamed(i.Type).subtypes[i.Subtype] }

// IsPackingKnown is true if nothing is packed.
func (i *Item) IsPackingKnown() bool { return i.Packing == "" || namesItemPacking[i.Packing] }

func (i *Item) extent() uint64 { return i.Header + i.Body + i.Tail }

// isJoined is true for an item whose data goes on at another place of the image.
func (i *Item) isJoined() bool { return i.Inner != nil && i.Packing == "" }

// inside is where the items in it have to lie.
func (i *Item) inside() Range {
	if i.Inner != nil {
		return *i.Inner
	}
	return Range{i.At + i.Header, i.Body}
}

// itemFields are those of the table in the chapter Items. Which of them a type has is checked in checkFirstType.
var itemFields = []field{
	{"path", always, path},
	{"place", always, aPlace},
	{"type", always, fixedName},
	{"subtype", maybe, fixedName},
	{"number", maybe, headerByte},
	{"guid", maybe, guid},
	{"name", maybe, text},
	{"text", maybe, text},
	{"at", always, count},
	{"header", always, count},
	{"body", always, count},
	{"tail", maybe, fromOne},
	{"alignment", maybe, fromOne},
	{"packing", maybe, fixedName},
	{"inner", maybe, aRange},
	{"image_ranges", maybe, listOf(aRange, 2)},
	{"continues", maybe, pointing},
	{"address", maybe, address},
	{"microcode", maybe, address},
	{"coverage", maybe, object(coverageFields)},
	{"info", maybe, text},
}

var coverageFields = []field{
	{"amount", always, oneOf(namesItemCoverageAmount)},
	{"by", always, oneOf(namesItemCoverageBy)},
	{"result", always, oneOf(namesItemCoverageResult)},
}

// typedFields are the fields that only some types have. These sets never change, whatever later types are files or
// sections, so they are written here and don't come from those in the schema that grow.
var typedFields = []struct {
	name      string
	has, need nameSet // The types that can have it, and those that always do
}{
	{"number", names("file", "section"), names("file", "section")},
	{"guid", names("file", "section", "volume"), nil},
	{"microcode", names("intel-microcode", "amd-microcode"), names("intel-microcode", "amd-microcode")},
	{"subtype", namesFirstType, namesFirstTypeWithSubtype}, // Any type can get its first one later
}

// checkFirstType checks whether an item has the fields of its type. It does so only for the types that version 1 began
// with, so all readers say the same about an item, whatever types they know.
func checkFirstType(v *Value) error {
	name := v.Field("type").Text()
	if !namesFirstType[name] {
		return nil
	}
	for _, f := range typedFields {
		if isThere := v.Field(f.name) != nil; isThere && !f.has[name] {
			return fmt.Errorf("an item of the type %s has no %s", name, f.name)
		} else if !isThere && f.need[name] {
			return fmt.Errorf("an item of the type %s without %s", name, f.name)
		}
	}
	return nil
}

// readItem takes the fields of an item, and checks which of them its type and the other fields allow.
func readItem(v *Value) (Item, error) {
	if err := checkFirstType(v); err != nil {
		return Item{}, err
	}
	if v.Field("guid") != nil && v.Field("name") != nil {
		return Item{}, errors.New("an item with a guid has a name too")
	}
	kind := typeNamed(v.Field("type").Text())
	name := kind.name // Without a copy, as most types are known
	if kind == unknownType {
		name = v.Field("type").keep()
	}
	item := Item{
		Path:      v.Field("path").keep(),
		Type:      name,
		Subtype:   v.Field("subtype").keep(),
		GUID:      v.Field("guid").keep(),
		Packing:   v.Field("packing").keep(),
		Microcode: v.Field("microcode").keep(),
		HasNumber: v.Field("number") != nil,
		Number:    uint8(v.Field("number").Number()),
		At:        v.Field("at").Number(),
		Header:    v.Field("header").Number(),
		Body:      v.Field("body").Number(),
		Tail:      v.Field("tail").Number(),
		Alignment: v.Field("alignment").Number(),
		Parent:    -1,
		kind:      kind,
		space:     -1,
		isRest:    v.Field("continues") != nil,
	}
	if inner := v.Field("inner"); inner != nil {
		r := inner.toRange()
		item.Inner = &r
	}
	item.free = item.inside().At
	return item, nil
}

// splitPath divides a path into that of the item around it and the row in that. The path of the root has no parent.
func splitPath(path string) (parent string, row uint64) {
	dot := strings.LastIndexByte(path, '.')
	if dot < 0 {
		return "", 0
	}
	row, _ = decimal(path[dot+1:])
	return path[:dot], row
}
