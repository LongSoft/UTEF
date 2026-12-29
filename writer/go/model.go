// SPDX-License-Identifier: BSD-2-Clause

package utefwrite

import (
	"fmt"
	"math/bits"
	"slices"
	"strconv"
	"strings"
)

// The made-up sizes are constants, so every run emits the same bytes.
const (
	imageSize = 256 // image.bin: byte i has value i
	innerSize = 128 // the inner byte string: byte i has value 255-i
)

// maxRow bounds a path row, which the text limits to 2^53-1.
const maxRow = 1<<53 - 1

type byteRange struct {
	At   uint64 `json:"at"`
	Size uint64 `json:"size"`
}

type itemPointer struct {
	Place []byteRange `json:"place"`
	Type  string      `json:"type"`
	Path  string      `json:"path"`
}

type item struct {
	Path    string      `json:"path"`
	Type    string      `json:"type"`
	Subtype string      `json:"subtype"`
	Number  *uint64     `json:"number,omitempty"`
	At      uint64      `json:"at"`
	Header  uint64      `json:"header"`
	Body    uint64      `json:"body"`
	Packing string      `json:"packing,omitempty"`
	Inner   *byteRange  `json:"inner,omitempty"`
	Place   []byteRange `json:"place"`
}

type model struct {
	Image []byte
	Inner []byte
	Items []item
}

// addExact returns a+b and whether the sum fits uint64. The text requires exact integer arithmetic on
// sizes and offsets; a wrapped sum would silently satisfy every bound built on it, so a wrap is
// refused as an error rather than treated as a value.
func addExact(a, b uint64) (uint64, bool) {
	sum, carry := bits.Add64(a, b, 0)
	return sum, carry == 0
}

// madeUpModel returns the fixed values of the suite: a 256-byte image, 128 inner bytes and three items in
// root, child, grandchild order, so that tests can mutate the row order.
func madeUpModel() model {
	image := make([]byte, imageSize)
	for i := range image {
		image[i] = byte(i)
	}
	inner := make([]byte, innerSize)
	for i := range inner {
		inner[i] = byte(255 - i)
	}
	number := func(v uint64) *uint64 { return &v }
	return model{
		Image: image,
		Inner: inner,
		Items: []item{
			{
				Path:    "0",
				Type:    "image",
				Subtype: "uefi",
				At:      0,
				Header:  0,
				Body:    imageSize,
				Place:   []byteRange{{At: 0, Size: imageSize}},
			},
			{
				Path:    "0.0",
				Type:    "file",
				Subtype: "freeform",
				Number:  number(2),
				At:      32,
				Header:  4,
				Body:    28,
				Packing: "lzma",
				Inner:   &byteRange{At: imageSize, Size: innerSize},
				Place:   []byteRange{{At: 32, Size: 32}},
			},
			{
				Path:    "0.0.0",
				Type:    "section",
				Subtype: "raw",
				Number:  number(25),
				At:      imageSize,
				Header:  0,
				Body:    innerSize,
				Place:   []byteRange{{At: 32, Size: 32}, {At: 0, Size: innerSize}},
			},
		},
	}
}

// validate checks the model invariants before any emission: image and data sizes, root extent, item
// order, footprint containment, inner contiguity, place recomputation and pointer uniqueness. An invalid
// model fails rather than emitting a stream that merely looks complete.
func (m model) validate() error {
	if len(m.Image) != imageSize {
		return fmt.Errorf("image has %d bytes, want %d", len(m.Image), imageSize)
	}
	if len(m.Inner) != innerSize {
		return fmt.Errorf("inner data has %d bytes, want %d", len(m.Inner), innerSize)
	}
	if len(m.Items) == 0 {
		return fmt.Errorf("model has no items")
	}
	if err := m.checkRoot(); err != nil {
		return err
	}
	index, err := m.checkOrder()
	if err != nil {
		return err
	}
	if err := m.checkContainment(index); err != nil {
		return err
	}
	if err := m.checkInnerContiguity(); err != nil {
		return err
	}
	if err := m.checkPlaces(index); err != nil {
		return err
	}
	return m.checkPointerUniqueness()
}

// checkRoot enforces the root rules of the text: path "0", at 0, an extent equal to the image size, one
// place range covering the whole image, and no packing, inner or alignment.
func (m model) checkRoot() error {
	root := m.Items[0]
	if root.Path != "0" {
		return fmt.Errorf("first item path = %q, want the root %q", root.Path, "0")
	}
	if root.At != 0 {
		return fmt.Errorf("root at = %d, want 0", root.At)
	}
	extent, ok := addExact(root.Header, root.Body)
	if !ok {
		return fmt.Errorf("root extent overflows uint64: header %d + body %d", root.Header, root.Body)
	}
	if extent != uint64(len(m.Image)) {
		return fmt.Errorf("root extent = %d, want the image size %d", extent, len(m.Image))
	}
	if root.Packing != "" || root.Inner != nil {
		return fmt.Errorf("root carries packing or inner, which the root never has")
	}
	want := []byteRange{{At: 0, Size: uint64(len(m.Image))}}
	if !slices.Equal(root.Place, want) {
		return fmt.Errorf("root place = %v, want %v", root.Place, want)
	}
	return nil
}

// checkOrder enforces the tree order of the text: every item comes behind the item around it, and
// siblings come in the order of their rows, which begin at 0 and have no gaps. It returns the map from
// item path to item index that the later checks use to find parents and ancestors.
func (m model) checkOrder() (map[string]int, error) {
	index := make(map[string]int, len(m.Items))
	children := make(map[string]int) // parent path -> children seen so far
	for i, it := range m.Items {
		rows, err := parsePath(it.Path)
		if err != nil {
			return nil, fmt.Errorf("item %d: %w", i, err)
		}
		if i == 0 {
			if it.Path != "0" {
				return nil, fmt.Errorf("first item path = %q, want the root %q", it.Path, "0")
			}
		} else {
			parent := parentPath(it.Path)
			if _, ok := index[parent]; !ok {
				return nil, fmt.Errorf("item %q comes before the item around it %q", it.Path, parent)
			}
			if row, want := rows[len(rows)-1], uint64(children[parent]); row != want {
				return nil, fmt.Errorf("item %q has row %d, want row %d: rows begin at 0 without gaps",
					it.Path, row, want)
			}
			children[parent]++
		}
		index[it.Path] = i
	}
	return index, nil
}

// checkContainment keeps every child's whole footprint inside its parent's inner when the parent has
// one, and inside the parent's body otherwise, never in its header or tail. Siblings lie in offset
// order and their footprints do not overlap. Every footprint also lies within the data file, which is
// the image followed by the inner bytes. All sums are exact: a wrapped extent or window end is refused.
func (m model) checkContainment(index map[string]int) error {
	dataSize := uint64(len(m.Image) + len(m.Inner))
	type span struct{ at, end uint64 }
	lastChild := make(map[string]span) // parent path -> previous child's footprint
	for i, it := range m.Items {
		extent, ok := addExact(it.Header, it.Body)
		if !ok {
			return fmt.Errorf("item %q extent overflows uint64: header %d + body %d",
				it.Path, it.Header, it.Body)
		}
		end, ok := addExact(it.At, extent)
		if !ok {
			return fmt.Errorf("item %q footprint end overflows uint64: at %d + extent %d",
				it.Path, it.At, extent)
		}
		if end > dataSize {
			return fmt.Errorf("item %q footprint end %d lies beyond the data size %d",
				it.Path, end, dataSize)
		}
		if i == 0 {
			continue
		}
		key := parentPath(it.Path)
		pi, ok := index[key]
		if !ok {
			return fmt.Errorf("item %q has no parent %q", it.Path, key)
		}
		parent := m.Items[pi]
		var lo, hi uint64
		if parent.Inner != nil {
			lo = parent.Inner.At
			hi, ok = addExact(parent.Inner.At, parent.Inner.Size)
			if !ok {
				return fmt.Errorf("item %q inner end overflows uint64: at %d + size %d",
					parent.Path, parent.Inner.At, parent.Inner.Size)
			}
		} else {
			lo, ok = addExact(parent.At, parent.Header)
			if !ok {
				return fmt.Errorf("item %q body start overflows uint64: at %d + header %d",
					parent.Path, parent.At, parent.Header)
			}
			hi, ok = addExact(lo, parent.Body)
			if !ok {
				return fmt.Errorf("item %q body end overflows uint64: start %d + body %d",
					parent.Path, lo, parent.Body)
			}
		}
		if it.At < lo || end > hi {
			return fmt.Errorf("item %q footprint [%d,%d) lies outside the space [%d,%d) of its parent %q",
				it.Path, it.At, end, lo, hi, parent.Path)
		}
		// A child may not begin before the end of the previous one or at the same offset, even when
		// one of them is empty; an empty child right at the end of a neighbour with bytes is accepted.
		if prev, ok := lastChild[key]; ok && (it.At < prev.end || it.At == prev.at) {
			return fmt.Errorf("item %q at %d overlaps or matches the previous child of %q at %d",
				it.Path, it.At, key, prev.at)
		}
		lastChild[key] = span{at: it.At, end: end}
	}
	return nil
}

// checkInnerContiguity requires the inners to lie in the data file contiguous behind the image, in the
// order of the item lines, without anything between them, the last inner ending exactly at the data
// size. Inner ends are exact sums; a wrap is refused.
func (m model) checkInnerContiguity() error {
	dataSize := uint64(len(m.Image) + len(m.Inner))
	next := uint64(len(m.Image))
	for _, it := range m.Items {
		if it.Inner == nil {
			continue
		}
		if it.Inner.At != next {
			return fmt.Errorf("item %q inner at = %d, want %d: inners lie contiguous behind the image",
				it.Path, it.Inner.At, next)
		}
		end, ok := addExact(it.Inner.At, it.Inner.Size)
		if !ok {
			return fmt.Errorf("item %q inner end overflows uint64: at %d + size %d",
				it.Path, it.Inner.At, it.Inner.Size)
		}
		if end > dataSize {
			return fmt.Errorf("item %q inner end %d lies beyond the data size %d", it.Path, end, dataSize)
		}
		next = end
	}
	if next != dataSize {
		return fmt.Errorf("inners end at %d, want the data size %d", next, dataSize)
	}
	return nil
}

// checkPlaces recomputes every place from the tree structure, as the text does: an item directly in the
// image has one range with its own extent; any other item has the place of the nearest ancestor with an
// inner, followed by one range with its own extent inside that inner, at its at minus the inner's at.
// A declared place that is not the place of its bytes is refused, and every range must lie within its
// own coordinate space. Extents and range ends are exact sums; a wrap is refused.
func (m model) checkPlaces(index map[string]int) error {
	imageLen := uint64(len(m.Image))
	computed := make([][]byteRange, len(m.Items))
	for i, it := range m.Items {
		extent, ok := addExact(it.Header, it.Body)
		if !ok {
			return fmt.Errorf("item %q extent overflows uint64: header %d + body %d",
				it.Path, it.Header, it.Body)
		}
		ancestor := -1
		for key := parentPath(it.Path); key != ""; key = parentPath(key) {
			j, found := index[key]
			if !found {
				return fmt.Errorf("item %q has no ancestor item %q", it.Path, key)
			}
			if m.Items[j].Inner != nil {
				ancestor = j
				break
			}
		}
		var want []byteRange
		if ancestor < 0 {
			// Directly in the image: one range, which must lie within the image.
			end, ok := addExact(it.At, extent)
			if !ok {
				return fmt.Errorf("item %q place end overflows uint64: at %d + extent %d",
					it.Path, it.At, extent)
			}
			if end > imageLen {
				return fmt.Errorf("item %q place range end %d lies beyond the image size %d",
					it.Path, end, imageLen)
			}
			want = []byteRange{{At: it.At, Size: extent}}
		} else {
			a := m.Items[ancestor]
			if it.At < a.Inner.At {
				return fmt.Errorf("item %q at = %d lies before the inner at %d of %q",
					it.Path, it.At, a.Inner.At, a.Path)
			}
			off := it.At - a.Inner.At
			end, ok := addExact(off, extent)
			if !ok {
				return fmt.Errorf("item %q place end overflows uint64: offset %d + extent %d",
					it.Path, off, extent)
			}
			if end > a.Inner.Size {
				return fmt.Errorf("item %q place range end %d lies beyond the inner size %d of %q",
					it.Path, end, a.Inner.Size, a.Path)
			}
			want = make([]byteRange, 0, len(computed[ancestor])+1)
			want = append(want, computed[ancestor]...)
			want = append(want, byteRange{At: off, Size: extent})
		}
		computed[i] = want
		if !slices.Equal(it.Place, want) {
			return fmt.Errorf("item %q place = %v, want the place of its bytes %v", it.Path, it.Place, want)
		}
	}
	return nil
}

// checkPointerUniqueness keeps every pointer unambiguous: no two items have the same place and the same
// type, and at most one item with an inner has any given place, so a place prefix names at most one
// inner and a pointer fits at most one item.
func (m model) checkPointerUniqueness() error {
	for i := range m.Items {
		for j := i + 1; j < len(m.Items); j++ {
			a, b := m.Items[i], m.Items[j]
			if !slices.Equal(a.Place, b.Place) {
				continue
			}
			if a.Type == b.Type {
				return fmt.Errorf("items %q and %q have the same place and the same type %q",
					a.Path, b.Path, a.Type)
			}
			if a.Inner != nil && b.Inner != nil {
				return fmt.Errorf("items %q and %q both have an inner at the same place", a.Path, b.Path)
			}
		}
	}
	return nil
}

// pointer returns the grandchild pointer as a copy. The items are in root, child, grandchild order, so
// the grandchild is last; the place slice is copied so that a caller cannot mutate the model through
// the returned pointer.
func (m model) pointer() itemPointer {
	g := m.Items[len(m.Items)-1]
	p := itemPointer{Place: make([]byteRange, len(g.Place)), Type: g.Type, Path: g.Path}
	copy(p.Place, g.Place)
	return p
}

// parentPath returns the path of the item around the item with the given path, or "" for the root.
func parentPath(path string) string {
	if i := strings.LastIndex(path, "."); i >= 0 {
		return path[:i]
	}
	return ""
}

// parsePath splits a path into its numeric rows. A row with leading zeros, a sign or another
// non-decimal form is refused, because the text writes rows in decimal without leading zeros.
func parsePath(path string) ([]uint64, error) {
	parts := strings.Split(path, ".")
	rows := make([]uint64, len(parts))
	for i, part := range parts {
		n, err := strconv.ParseUint(part, 10, 64)
		if err != nil || n > maxRow || strconv.FormatUint(n, 10) != part {
			return nil, fmt.Errorf("path %q has a bad row %q", path, part)
		}
		rows[i] = n
	}
	return rows, nil
}
