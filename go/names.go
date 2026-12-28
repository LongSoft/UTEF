// SPDX-License-Identifier: BSD-2-Clause

package utef

//go:generate go run ./internal/gennames ../schema/utef.schema.json names_gen.go

// nameSet is the set of the fixed names that a field can have.
type nameSet map[string]bool

func names(all ...string) nameSet {
	set := make(nameSet, len(all))
	for _, name := range all {
		set[name] = true
	}
	return set
}

// itemType is what the schema says about a type of an item.
type itemType struct {
	name        string
	numbered    bool    // Its items carry a number, as only files and sections do
	hasGUID     bool    // Its items can carry a GUID, as only files, volumes and sections do
	isMicrocode bool    // Its items carry the ID of a processor
	subtypes    nameSet // Nil if it has none
}
