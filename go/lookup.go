// SPDX-License-Identifier: BSD-2-Clause

package utef

// Find returns the index of the item with exactly this place and this type, and with this GUID if there is one. It is
// -1 if there is none.
func (t *Tree) Find(p Pointer) int {
	last := len(p.Place) - 1
	kind := itemTypes[p.Type]
	if last < 0 || kind == nil {
		return -1
	}
	space, ok := t.follow(p.Place[:last])
	if !ok {
		return -1
	}
	index, ok := t.places[placeKey{rangeKey{space, p.Place[last]}, kind}]
	if !ok || p.GUID != "" && t.Items[index].GUID != p.GUID {
		return -1
	}
	return index
}

// follow goes from inner to inner, and returns the item in whose inner the next range would lie, or -1 for the image.
func (t *Tree) follow(place []Range) (space int, ok bool) {
	space = -1
	for _, r := range place {
		if space, ok = t.inners[rangeKey{space, r}]; !ok {
			return -1, false
		}
	}
	return space, true
}

// Locate returns the index of the item that a line of findings, an outcome or a run is about. If no item is exactly
// that, it is the smallest one around the place, and at last the root. It is -1 only for a place that isn't in the
// image, or for a tree without items.
func (t *Tree) Locate(p Pointer) int {
	if index := t.Find(p); index >= 0 {
		return index
	}
	for n := len(p.Place); n > 0; n-- {
		if space, ok := t.follow(p.Place[:n-1]); ok {
			if index := t.around(space, p.Place[n-1]); index >= 0 {
				return index
			}
		}
	}
	return -1
}

// around returns the smallest item of a space that contains the range, and among equally small ones the last one by
// their paths. An item lies in the one around it, so it goes down from there and never has to ask all items.
func (t *Tree) around(space int, r Range) int {
	if len(t.Items) == 0 {
		return -1
	}
	best, size, rank := -1, uint64(0), t.order().rank
	next := []int32{0}
	if space >= 0 { // It needs a slice of its own, as more is appended to it
		next = append([]int32(nil), t.containing(space, space, r)...)
	}
	for len(next) > 0 {
		index := int(next[len(next)-1])
		next = next[:len(next)-1]
		item := &t.Items[index]
		own := t.lastRange(item)
		if !r.lies(own) {
			continue
		}
		if best < 0 || own.Size < size || own.Size == size && rank[index] > rank[best] {
			best, size = index, own.Size
		}
		if item.Inner == nil { // Or the items in it lie in another space
			next = append(next, t.containing(index, space, r)...)
		}
	}
	return best
}

// containing returns those items in an item that can contain the range. As they don't overlap, these are at most two:
// the last one that begins no later than the range, and the one before that, if an empty range lies between both.
func (t *Tree) containing(index, space int, r Range) []int32 {
	in := t.order().children(index)
	low, high := 0, len(in)
	for low < high { // Finds how many begin no later than the range
		middle := (low + high) / 2
		if t.lastRange(&t.Items[in[middle]]).At > r.At {
			high = middle
		} else {
			low = middle + 1
		}
	}
	return in[max(low-2, 0):low]
}
