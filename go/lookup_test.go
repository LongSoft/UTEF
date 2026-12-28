// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"fmt"
	"math/rand"
	"slices"
	"strconv"
	"strings"
	"testing"
)

func (t *Tree) placeOf(i int) []Range {
	var place []Range
	for item := &t.Items[i]; ; item = &t.Items[item.space] {
		place = append([]Range{t.lastRange(item)}, place...)
		if item.space < 0 {
			return place
		}
	}
}

func comparePaths(a, b string) int {
	rows := func(path string) (all []int) {
		for _, row := range strings.Split(path, ".") {
			n, _ := strconv.Atoi(row)
			all = append(all, n)
		}
		return all
	}
	return slices.Compare(rows(a), rows(b))
}

// simple is the fallback word by word as the chapter about pointing has it: it asks each item at each step.
func simple(t *Tree, p Pointer) int {
	if i := t.Find(p); i >= 0 {
		return i
	}
	for n := len(p.Place); n > 0; n-- {
		best, size := -1, uint64(0)
		for i := range t.Items {
			place := t.placeOf(i)
			if len(place) != n || !slices.Equal(place[:n-1], p.Place[:n-1]) || !p.Place[n-1].lies(place[n-1]) {
				continue
			}
			own := place[n-1].Size
			if best < 0 || own < size || own == size && comparePaths(t.Items[i].Path, t.Items[best].Path) > 0 {
				best, size = i, own
			}
		}
		if best >= 0 {
			return best
		}
	}
	return -1
}

// randomTree is a right tree whose lines come in any order that is allowed. Its items are small, so that empty ones
// and equal places are frequent.
func randomTree(r *rand.Rand) string {
	const size, unpacked = 60, 20
	type open struct { // An item that can get more items
		path         string
		at, to, base int
		row, depth   int
		place        []int
	}
	kinds := []string{"bios-id", "sound", "public-key", "certificate", "apcb-group", "gpnv-block", "smbios-table"}
	all := []string{strings.Replace(startOf("tree", ""), `"size":1000`, `"size":60`, 1),
		strings.ReplaceAll(rootItem, "1000", "60")}
	end, opens, used := size, []*open{{path: "0", to: size}}, map[string]bool{}
	for count := 0; count < 40 && len(opens) > 0; count++ {
		k := r.Intn(len(opens))
		in := opens[k]
		at := in.at + r.Intn(3)
		if at > in.to || in.depth == len(kinds) {
			opens = append(opens[:k], opens[k+1:]...)
			continue
		}
		header, body := 0, r.Intn(in.to-at+1)
		if body > 0 && r.Intn(2) == 0 {
			header, body = 1, body-1
		}
		own := append(slices.Clone(in.place), at-in.base, header+body)
		if key := fmt.Sprint(in.depth, own); used[key] { // Two empty items at the end of one and the begin of another
			in.at = at + 1
			continue
		} else {
			used[key] = true
		}
		next, more := &open{path: fmt.Sprintf("%s.%d", in.path, in.row), depth: in.depth + 1}, ""
		if key := fmt.Sprint(own); r.Intn(4) == 0 && !used[key] {
			used[key] = true
			more = fmt.Sprintf(`,"packing":"lzma","inner":{"at":%d,"size":%d}`, end, unpacked)
			next.at, next.to, next.base, next.place = end, end+unpacked, end, own
			end += unpacked
		} else {
			next.at, next.to, next.base, next.place = at+header, at+header+body, in.base, in.place
		}
		all = append(all, itemOf(kinds[in.depth], next.path, at, header, body, more, own...))
		opens = append(opens, next)
		in.row++
		in.at = at + max(header+body, 1)
	}
	return lines(append(all, endDone)...)
}

func TestFallback(t *testing.T) {
	r := rand.New(rand.NewSource(1))
	exact, deep := 0, 0
	for range 300 {
		tree := readTree(t, randomTree(r))
		for range 100 {
			p := Pointer{Type: "bios-id"}
			if i := tree.Items[r.Intn(len(tree.Items))].space; i >= 0 { // Points to any range in some inner
				p.Place = tree.placeOf(i)
			}
			at := r.Intn(61)
			p.Place = append(p.Place, Range{uint64(at), uint64(r.Intn(61 - at))})
			got, should := tree.Locate(p), simple(tree, p)
			if got != should {
				t.Fatalf("%v is %d and not %d", p, got, should)
			}
			if tree.Find(p) >= 0 {
				exact++
			} else if len(p.Place) > 1 {
				deep++
			}
		}
	}
	if exact == 0 || deep == 0 {
		t.Error("the random places say nothing", exact, deep)
	}
	tree := readTree(t, treeOf())
	for _, p := range []Pointer{{}, {Type: "image"}, {Place: []Range{{0, 1001}}}, {Place: []Range{{1001, 0}}}} {
		if got := tree.Locate(p); got != -1 {
			t.Errorf("%v is %d", p, got)
		}
	}
}

// The paths decide among equally small items, whatever the order of the lines is.
func TestFallbackByPath(t *testing.T) {
	tree := readTree(t, treeOf(item("0.0", 0, 0, 10, "", 0, 10), item("0.1", 10, 0, 10, "", 10, 10),
		itemOf("sound", "0.1.0", 10, 0, 5, "", 10, 5), itemOf("sound", "0.0.0", 5, 0, 5, "", 5, 5)))
	if got := tree.Items[tree.Locate(Pointer{Type: "file", Place: []Range{{10, 0}}})].Path; got != "0.1.0" {
		t.Error(got)
	}
}

// For every item, looking for its place and type gives this item.
func TestFindEachItem(t *testing.T) {
	for _, tree := range []*Tree{exampleOptions(t).Tree, readTree(t, randomTree(rand.New(rand.NewSource(7))))} {
		for i := range tree.Items {
			if got := tree.Find(Pointer{Place: tree.placeOf(i), Type: tree.Items[i].Type}); got != i {
				t.Errorf("%d is %d", i, got)
			}
		}
	}
}

func TestOrder(t *testing.T) {
	r := rand.New(rand.NewSource(3))
	for range 50 {
		tree := readTree(t, randomTree(r))
		order := tree.order()
		for k, i := range order.sorted {
			if order.rank[i] != int32(k) {
				t.Fatal("the rank doesn't fit", k, i)
			}
			if k > 0 && comparePaths(tree.Items[order.sorted[k-1]].Path, tree.Items[i].Path) >= 0 {
				t.Fatal("the order is wrong", k, i)
			}
		}
		if len(order.sorted) != len(tree.Items) {
			t.Fatal("an item is missing")
		}
	}
}
