// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
	"strings"
)

// Tree has the items of an accepted tree, in the order of their lines.
type Tree struct {
	Image FileID
	Items []Item

	places map[placeKey]int // Each item, by what is unique
	inners map[rangeKey]int // Each item with an inner, so that a place leads to the inner it goes on in
	paths  *order           // Made when it is needed first, as is the next one
	picks  *picks
}

// rangeKey stands for a whole place: its last range, and the item in whose inner that lies. As no two items with an
// inner have the same place, two places are equal exactly if these are.
type rangeKey struct {
	space int
	last  Range
}

type placeKey struct {
	rangeKey
	name string // Of the type
}

// treeReader checks the items of a tree one after the other.
type treeReader struct {
	tree      *Tree
	paths     map[string]int
	layoutEnd uint64 // Of the data file, as far as the items so far fill it
	joined    []int
	rests     []rest
}

// rest is an item that continues another one. That can come later, so it is looked for at the end.
type rest struct {
	item  int
	names Pointer
}

func newTreeReader(image FileID) *treeReader {
	return &treeReader{
		tree:      &Tree{Image: image, places: map[placeKey]int{}, inners: map[rangeKey]int{}},
		paths:     map[string]int{},
		layoutEnd: image.Size,
	}
}

// item reads a line of the kind item.
func (s *stream) item(v *Value) error {
	if s.tree == nil {
		return errors.New("there is an item, and start names no image")
	}
	t := s.tree
	item, err := readItem(v)
	if err != nil {
		return err
	}
	if item.Path == "0" {
		err = t.root(&item)
	} else {
		err = t.nest(&item)
	}
	if err != nil {
		return err
	}
	if err := t.tree.checkPlace(&item, v.Field("place")); err != nil {
		return err
	}
	if err := t.checkSplit(&item, v); err != nil {
		return err
	}
	return t.add(item, v)
}

func (t *treeReader) root(item *Item) error {
	switch {
	case len(t.tree.Items) != 0:
		return errors.New("the root comes twice")
	case item.At != 0 || item.extent() != t.tree.Image.Size:
		return errors.New("the root isn't the whole image")
	case item.Packing != "" || item.Inner != nil || item.Alignment != 0 || item.isRest:
		return errors.New("the root has packing, inner, alignment or continues")
	}
	return nil
}

// nest finds the item around this one, and checks that this one lies in it and behind the one before it.
func (t *treeReader) nest(item *Item) error {
	above, row := splitPath(item.Path)
	index, ok := t.paths[above]
	if !ok {
		return fmt.Errorf("the item %s comes before the one around it", show(item.Path))
	}
	parent := &t.tree.Items[index]
	if row != parent.rows {
		return fmt.Errorf("the item %s comes where the row %d belongs", show(item.Path), parent.rows)
	}
	if parent.isRest {
		return errors.New("an item that continues another one has items in it")
	}
	footprint := Range{item.At, item.extent() + item.Alignment}
	if !footprint.lies(parent.inside()) {
		return fmt.Errorf("the item %s doesn't lie in the one around it", show(item.Path))
	}
	if item.At < parent.free {
		return fmt.Errorf("the item %s begins before the end of the one before it", show(item.Path))
	}
	if row > 0 && item.At == t.tree.Items[parent.lastRow].At {
		return fmt.Errorf("the item %s begins where the one before it does", show(item.Path))
	}
	item.Parent = index
	if item.space = parent.space; parent.Inner != nil {
		item.space = index
	}
	return nil
}

// checkPlace compares the declared place with the one that follows from the tree: that of the item whose inner this
// one lies in, and its own range in there.
func (t *Tree) checkPlace(item *Item, place *Value) error {
	var declared [maxRanges]Range
	n := 0
	for r := place.first; r != nil; r = r.next {
		declared[n] = r.toRange()
		n++
	}
	for {
		n--
		if n < 0 || declared[n] != t.lastRange(item) {
			return errors.New("the place isn't where the bytes of the item are")
		}
		if item.space < 0 {
			break
		}
		item = &t.Items[item.space]
	}
	if n != 0 {
		return errors.New("the place has more ranges than the item is deep in unpacked data")
	}
	return nil
}

// lastRange is where the item lies in the image, or in the inner around it.
func (t *Tree) lastRange(item *Item) Range {
	from := uint64(0)
	if item.space >= 0 {
		from = t.Items[item.space].Inner.At
	}
	return Range{item.At - from, item.extent()}
}

// checkSplit checks the rules for an item whose data goes on elsewhere, for the rest of it, and for the items in it.
func (t *treeReader) checkSplit(item *Item, v *Value) error {
	if item.isJoined() && item.space >= 0 {
		return errors.New("an item with joined data lies in an inner")
	}
	if item.isRest {
		if item.space >= 0 {
			return errors.New("an item that continues another one lies in an inner")
		}
		if item.Header != 0 || item.Tail != 0 || item.Alignment != 0 || item.Inner != nil || item.Packing != "" {
			return errors.New("an item that continues another one has more than a body")
		}
	}
	ranges := v.Field("image_ranges")
	if isInJoined := item.space >= 0 && t.tree.Items[item.space].isJoined(); isInJoined != (ranges != nil) {
		return errors.New("only an item in joined data has image_ranges, and each does")
	}
	if ranges == nil {
		return nil
	}
	image, before := Range{0, t.tree.Image.Size}, ranges.first.toRange()
	if !before.lies(image) {
		return errors.New("image_ranges reach beyond the image")
	}
	if second := ranges.first.next; second != nil {
		r := second.toRange()
		if !r.lies(image) {
			return errors.New("image_ranges reach beyond the image")
		}
		if r.At <= before.At || r.At < before.end() {
			return errors.New("image_ranges aren't in the order of the image, or overlap")
		}
	}
	return nil
}

// add puts a checked item into the tree.
func (t *treeReader) add(item Item, v *Value) error {
	index := len(t.tree.Items)
	where := rangeKey{item.space, t.tree.lastRange(&item)}
	key := placeKey{where, item.Type}
	if _, ok := t.tree.places[key]; ok {
		return errors.New("two items have the same place and the same type")
	}
	if item.Inner != nil {
		if _, ok := t.tree.inners[where]; ok {
			return errors.New("two items with an inner have the same place")
		}
		if item.Inner.At != t.layoutEnd {
			return errors.New("the inner doesn't begin where the image or the inner before it ends")
		}
		t.layoutEnd = item.Inner.end()
		if t.layoutEnd > maxFileSize {
			return fmt.Errorf("the inner ends behind %d bytes", uint64(maxFileSize))
		}
		t.tree.inners[where] = index
	}
	if item.isJoined() {
		t.joined = append(t.joined, index)
	}
	if item.isRest {
		names := v.Field("continues").Pointer()
		names.Type, names.GUID = strings.Clone(names.Type), strings.Clone(names.GUID)
		t.rests = append(t.rests, rest{index, names})
	}
	if item.Parent >= 0 {
		parent := &t.tree.Items[item.Parent]
		parent.rows++
		parent.free = item.At + item.extent() + item.Alignment
		parent.lastRow = index
	}
	t.tree.places[key] = index
	t.paths[item.Path] = index
	t.tree.Items = append(t.tree.Items, item)
	return nil
}

func (s *stream) messageOfTree(v *Value) error {
	item := v.Field("item")
	if item == nil {
		return nil
	}
	if s.tree.tree.Find(item.Pointer()) < 0 {
		return errors.New("no item before the message is exactly the one it is about")
	}
	return nil
}

func (s *stream) endOfTree(exit string) error {
	if !s.isProblem && exit != "done" {
		return errors.New("the tree is not finished, and no problem says why")
	}
	if s.tree == nil {
		return nil
	}
	t := s.tree
	if !s.isProblem && len(t.tree.Items) == 0 {
		return errors.New("the tree has neither an item nor a problem")
	}
	if s.data != nil && s.data.Size != t.layoutEnd {
		return fmt.Errorf("the image and the inner of all items fill %d bytes, and the data file has %d",
			t.layoutEnd, s.data.Size)
	}
	return t.checkRests()
}

// checkRests pairs each item of joined data with the one item that continues it.
func (t *treeReader) checkRests() error {
	continued := make(map[int]bool, len(t.rests))
	for _, r := range t.rests {
		wrong := func(why string) error {
			return fmt.Errorf("the item %s continues %s", show(t.tree.Items[r.item].Path), why)
		}
		index := t.tree.Find(r.names)
		if index < 0 {
			return wrong("an item that isn't there")
		}
		item := &t.tree.Items[index]
		body := t.tree.Items[r.item].Body
		switch {
		case !item.isJoined():
			return wrong("an item that has no joined data")
		case item.Type != t.tree.Items[r.item].Type:
			return wrong("an item of another type")
		case continued[index]:
			return wrong("an item that another one continues already")
		case item.Inner.Size != item.extent()+body:
			return wrong("an item whose inner has another size than both together")
		}
		continued[index] = true
	}
	for _, index := range t.joined {
		if !continued[index] {
			return fmt.Errorf("no item continues the joined data of the item %s", show(t.tree.Items[index].Path))
		}
	}
	return nil
}
