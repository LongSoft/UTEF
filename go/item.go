// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
	"strings"
)

// Item is an item of a tree.
type Item struct {
	Path      string
	Type      string
	Subtype   string // "unknown" for a name that this reader doesn't know, and empty if the type has none
	GUID      string // Empty if it has none, as are Packing and Microcode
	Packing   string // "unknown" for a name that this reader doesn't know
	Microcode string
	Number    uint8 // Of a file or a section
	At        uint64
	Header    uint64
	Body      uint64
	Tail      uint64
	Alignment uint64
	Inner     *Range // In the data file, or nil if its items lie in its body
	Parent    int    // The index of the item around it, or -1 for the root

	kind   *itemType
	space  int  // The nearest item above it with an inner, or -1 if it lies in the image
	isRest bool // It continues another item

	// What is needed to check the next item in it
	rows    uint64 // How many there are
	lastRow int    // The index of the last one
	free    uint64 // Where that ends
}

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

// itemFields are those of the table in the chapter Items. Which of them a type has is checked in readItem.
var itemFields = []field{
	{"path", always, path},
	{"place", always, aPlace},
	{"type", always, str(isType, "type of an item")},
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

// readItem takes the fields of an item, and checks which of them its type and the other fields allow.
func readItem(v *Value) (Item, error) {
	kind := itemTypes[v.Field("type").Text()]
	for _, rule := range []struct {
		field     string
		has, need bool
	}{
		{"number", kind.numbered, kind.numbered},
		{"guid", kind.hasGUID, false},
		{"subtype", kind.subtypes != nil, kind.subtypes != nil},
		{"microcode", kind.isMicrocode, kind.isMicrocode},
	} {
		if isThere := v.Field(rule.field) != nil; isThere && !rule.has {
			return Item{}, fmt.Errorf("an item of the type %s has no %s", kind.name, rule.field)
		} else if !isThere && rule.need {
			return Item{}, fmt.Errorf("an item of the type %s without %s", kind.name, rule.field)
		}
	}
	if v.Field("guid") != nil && v.Field("name") != nil {
		return Item{}, errors.New("an item with a guid has a name too")
	}
	item := Item{
		Path:      v.Field("path").keep(),
		Type:      kind.name,
		Subtype:   known(v.Field("subtype"), kind.subtypes),
		GUID:      v.Field("guid").keep(),
		Packing:   known(v.Field("packing"), namesItemPacking),
		Microcode: v.Field("microcode").keep(),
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

// known takes a name that a later writer added as unknown.
func known(v *Value, set nameSet) string {
	if v != nil && !set[v.text] {
		return "unknown"
	}
	return v.keep()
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
