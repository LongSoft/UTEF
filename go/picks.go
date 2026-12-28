// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"fmt"
	"strconv"
)

// picks has the items that each name in a change can mean, so that a long list of changes needs no search through the
// whole tree for each. The items of a name are in the order of their paths, as which counts them so.
type picks struct {
	files     map[string][]int
	sections  map[sectionKey][]int
	volumes   map[string][]int
	regions   map[string][]int
	microcode map[uint64][]int

	unclear int // An item that could be or hide what a change means, as nobody knows its type. Or -1
}

type sectionKey struct {
	guid   string
	number uint8
}

const freeformSection = 24 // A section of this type has a GUID of its own that a change can name

// newPicks stops at the first unclear item, as only the places of items are of use then.
func newPicks(items []Item, sorted []int32) *picks {
	p := &picks{map[string][]int{}, map[sectionKey][]int{}, map[string][]int{}, map[string][]int{}, map[uint64][]int{},
		-1}
	above := make([]int, len(items)) // The nearest item above each that is a file or of an unknown type, or -1
	for _, index := range sorted {
		i := int(index)
		item := &items[i]
		above[i] = -1
		if item.Parent >= 0 {
			if kind := items[item.Parent].kind; kind.isFile || kind == unknownType {
				above[i] = item.Parent
			} else {
				above[i] = above[item.Parent]
			}
		}
		switch kind := item.kind; {
		case kind == unknownType && (item.HasNumber || item.GUID != "" || item.Microcode != ""):
			p.unclear = i
			return p
		case kind.isSection && above[i] >= 0 && items[above[i]].kind == unknownType:
			p.unclear = above[i]
			return p
		case kind.isFile:
			p.files[item.GUID] = append(p.files[item.GUID], i)
		case kind.isVolume:
			p.volumes[item.GUID] = append(p.volumes[item.GUID], i)
		case kind.isSection && item.HasNumber: // A later kind of section can come without
			p.addSection(items, i, above[i])
		case kind.isMicrocode && item.Microcode != "":
			id := parseAddress(item.Microcode)
			p.microcode[id] = append(p.microcode[id], i)
			if long, ok := longID(id); ok && item.Type == "amd-microcode" {
				p.microcode[long] = append(p.microcode[long], i)
			}
		case item.Type == "region":
			p.regions[item.Subtype] = append(p.regions[item.Subtype], i)
		}
	}
	return p
}

// addSection adds a section below the GUID of its file and below its own one, but not twice below the same.
func (p *picks) addSection(items []Item, i, file int) {
	item, above := &items[i], ""
	if file >= 0 {
		above = items[file].GUID
	}
	key := sectionKey{above, item.Number}
	p.sections[key] = append(p.sections[key], i)
	if item.Number == freeformSection && item.GUID != above {
		key.guid = item.GUID
		p.sections[key] = append(p.sections[key], i)
	}
}

// parseAddress reads a string that was checked to be one.
func parseAddress(s string) uint64 {
	n, _ := strconv.ParseUint(s[2:], 16, 64)
	return n
}

// longID returns the other form of the ID of an AMD processor: 0xa20f10 for 0xa210. An ID that is too large for it has
// none.
func longID(id uint64) (uint64, bool) {
	return (id>>8)<<16 | 0xf00 | id&0xff, id>>56 == 0
}

// Pick returns the indexes of all items that the item of a change means, before its which is looked at. The value has
// to be checked, and the result must not be changed. There is an error if no place names the item, and one in the tree
// has an unknown type and could be what is meant, or hide it.
func (t *Tree) Pick(item *Value) ([]int, error) {
	if isPointing(item) {
		if i := t.Find(item.Pointer()); i >= 0 {
			return []int{i}, nil
		}
		return nil, nil
	}
	if t.picks == nil {
		t.picks = newPicks(t.Items, t.order().sorted)
	}
	if t.picks.unclear >= 0 {
		unclear := &t.Items[t.picks.unclear]
		return nil, fmt.Errorf("only a place tells what a change means, as the item %s of the tree has the type %s, "+
			"which this reader doesn't know", show(unclear.Path), show(unclear.Type))
	}
	guid, number := item.Field("guid"), item.Field("number")
	switch {
	case number != nil:
		return t.picks.sections[sectionKey{guid.Text(), uint8(number.number)}], nil
	case guid != nil:
		return t.picks.files[guid.text], nil
	case item.Field("volume") != nil:
		return t.picks.volumes[item.Field("volume").text], nil
	case item.Field("region") != nil:
		return t.picks.regions[item.Field("region").text], nil
	case item.Field("microcode") != nil:
		return t.picks.microcode[parseAddress(item.Field("microcode").text)], nil
	}
	return nil, nil
}

// meant returns the items that a change is about, or an error if another number of them fits than it needs. A patch by
// GUID without which is the only change that can fit nothing, as one list can be for several images.
func (t *Tree) meant(item *Value, isPatch bool) ([]int, error) {
	fit, err := t.Pick(item)
	if err != nil {
		return nil, err
	}
	if field := item.Field("which"); field != nil {
		which, _ := parseWhich(field.text)
		if which.all && len(fit) > 0 {
			return fit, nil
		}
		if !which.all && uint64(len(fit)) == which.of {
			return fit[which.n-1 : which.n], nil
		}
	} else if len(fit) == 1 || isPatch && !isPointing(item) {
		return fit, nil
	}
	return nil, fmt.Errorf("%d items fit, and the change needs another number of them", len(fit))
}
