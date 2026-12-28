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

// itemType is what the schema says about a type of an item. Later types get here with a new schema, so all of this only
// decides what a change can mean, and never whether an item is right.
type itemType struct {
	name        string
	isFile      bool
	isSection   bool
	isVolume    bool
	isMicrocode bool    // An update of it
	subtypes    nameSet // Those known so far. Nil if it has none
}

// unknownType stands for each type that this reader doesn't know.
var unknownType = &itemType{}

func typeNamed(name string) *itemType {
	if kind := itemTypes[name]; kind != nil {
		return kind
	}
	return unknownType
}

// openWords are the names known so far for those fields of reports that can have new ones, by the kind of the line and
// the field.
var openWords = map[[2]string]nameSet{
	{"refusal", "reason"}: namesRefusalReason,
	{"refusal", "error"}:  namesRefusalError,
	{"question", "risk"}:  namesQuestionRisk,
	{"log", "result"}:     namesLogResult,
	{"handler", "how"}:    namesHandlerHow,
	{"call", "ending"}:    namesCallEnding,
}

// IsWordKnown is false if a line of a report has a word in this field that isn't in the schema of this reader. That can
// be so for reason and error of a refusal, risk of a question, result of a log, how of a handler and ending of a call.
// It is true if the line doesn't have the field, and false for all other fields, as it says nothing about them.
func (v *Value) IsWordKnown(field string) bool {
	known, isOpen := openWords[[2]string{v.Field("kind").Text(), field}]
	word := v.Field(field)
	return isOpen && (word == nil || known[word.text])
}
