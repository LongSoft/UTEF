// SPDX-License-Identifier: BSD-2-Clause

package utef

import "strings"

type shape uint8

const (
	isNull shape = iota
	isFalse
	isTrue
	isNumber
	isString
	isList
	isObject
)

// Value is a JSON value of a line. The values of a line are valid only until the next line is read.
type Value struct {
	shape  shape
	count  int    // How many values are in it
	key    string // The name of the field that it is the value of
	text   string
	number uint64
	first  *Value // Of those in it, which are chained by next
	next   *Value
}

// Field returns the value of a field, or nil if the value is no object or doesn't have it.
func (v *Value) Field(name string) *Value {
	if v == nil || v.shape != isObject {
		return nil
	}
	for m := v.first; m != nil; m = m.next {
		if m.key == name {
			return m
		}
	}
	return nil
}

// Text returns a string, and "" for anything else.
func (v *Value) Text() string {
	if v == nil {
		return ""
	}
	return v.text
}

// Number returns a number, and 0 for anything else.
func (v *Value) Number() uint64 {
	if v == nil {
		return 0
	}
	return v.number
}

// Elements returns what is in a list, and nothing for anything else.
func (v *Value) Elements() []*Value {
	if v == nil || v.shape != isList {
		return nil
	}
	all := make([]*Value, 0, v.count)
	for e := v.first; e != nil; e = e.next {
		all = append(all, e)
	}
	return all
}

// keep returns a copy of a string, as one of a line would keep the whole line in memory.
func (v *Value) keep() string {
	return strings.Clone(v.Text())
}

// arena hands out the values of a line, and takes them back all at once.
type arena struct {
	slabs [][]Value
	used  int
}

const slabSize = 256

func (a *arena) take() *Value {
	slab, i := a.used/slabSize, a.used%slabSize
	if slab == len(a.slabs) {
		a.slabs = append(a.slabs, make([]Value, slabSize))
	}
	a.used++
	return &a.slabs[slab][i]
}

// reset clears the values too, or strings of old lines would stay in memory.
func (a *arena) reset() {
	for slab := 0; a.used > 0; slab++ {
		n := min(a.used, slabSize)
		clear(a.slabs[slab][:n])
		a.used -= n
	}
}
