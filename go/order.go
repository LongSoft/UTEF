// SPDX-License-Identifier: BSD-2-Clause

package utef

// order has what follows from the paths of a tree. The lines can come in another order than the paths, as long as an
// item comes behind the one around it and the one before it.
type order struct {
	starts []int32 // Where the items in each item begin in all
	all    []int32 // The items without the root, grouped by the one around them
	sorted []int32 // All items by their paths, an item before those in it
	rank   []int32 // The index of each item in sorted
}

func newOrder(items []Item) *order {
	n := len(items)
	o := &order{make([]int32, n+1), make([]int32, max(n-1, 0)), make([]int32, 0, n), make([]int32, n)}
	for i := range items {
		if parent := items[i].Parent; parent >= 0 {
			o.starts[parent+1]++
		}
	}
	for i := range items {
		o.starts[i+1] += o.starts[i]
	}
	filled := make([]int32, n)
	for i := range items {
		if parent := items[i].Parent; parent >= 0 {
			o.all[o.starts[parent]+filled[parent]] = int32(i)
			filled[parent]++
		}
	}
	if n == 0 {
		return o
	}
	for next := []int32{0}; len(next) > 0; {
		i := next[len(next)-1]
		next = next[:len(next)-1]
		o.rank[i] = int32(len(o.sorted))
		o.sorted = append(o.sorted, i)
		for in, k := o.children(int(i)), 1; k <= len(in); k++ { // The first one has to be the next one taken
			next = append(next, in[len(in)-k])
		}
	}
	return o
}

// children returns the items in an item by their rows.
func (o *order) children(i int) []int32 {
	return o.all[o.starts[i]:o.starts[i+1]:o.starts[i+1]]
}

func (t *Tree) order() *order {
	if t.paths == nil {
		t.paths = newOrder(t.Items)
	}
	return t.paths
}
