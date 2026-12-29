// SPDX-License-Identifier: BSD-2-Clause

package utefwrite

import (
	"crypto/sha256"
	"encoding/hex"
	"fmt"
)

// The program identity and the made-up texts are constants, so every run emits the same bytes; all of
// them are ASCII.
const (
	programName    = "ExampleWriter"
	programVersion = "1.0.0"
	findingCode    = "EXAMPLE-001"
	findingText    = "Made-up finding."
	planNoteText   = "Made-up plan note."
)

// hashFact is an image or data fact object; sha256 before size is the canonical field order.
type hashFact struct {
	SHA256 string `json:"sha256"`
	Size   uint64 `json:"size"`
}

// listFact is the outcome start's list object; form before sha256 is the canonical field order.
type listFact struct {
	Form   string `json:"form"`
	SHA256 string `json:"sha256"`
}

// startLine lists the start fields in canonical order. Data, list and plan appear only in the
// contents that allow them; leaving them out keeps the remaining fields in their canonical order.
type startLine struct {
	Kind           string    `json:"kind"`
	Format         string    `json:"format"`
	Version        uint64    `json:"version"`
	Content        string    `json:"content"`
	Program        string    `json:"program"`
	ProgramVersion string    `json:"program_version"`
	Image          hashFact  `json:"image"`
	Data           *hashFact `json:"data,omitempty"`
	List           *listFact `json:"list,omitempty"`
	Plan           bool      `json:"plan,omitempty"`
}

// endLine carries exit and exit_code only outside changes, where either field refuses the stream.
// ExitCode is a pointer so the required zero is emitted instead of being dropped as empty.
type endLine struct {
	Kind     string  `json:"kind"`
	Exit     string  `json:"exit,omitempty"`
	ExitCode *uint64 `json:"exit_code,omitempty"`
}

// itemLine puts kind ahead of the item fields; embedding reuses the item's declared field order.
type itemLine struct {
	Kind string `json:"kind"`
	item
}

// messageLine carries item only when the message is about one item.
type messageLine struct {
	Kind  string       `json:"kind"`
	Level string       `json:"level"`
	Code  string       `json:"code"`
	Text  string       `json:"text"`
	Item  *itemPointer `json:"item,omitempty"`
}

type changeLine struct {
	Kind string      `json:"kind"`
	Do   string      `json:"do"`
	Item itemPointer `json:"item"`
}

type resolvedLine struct {
	Kind  string        `json:"kind"`
	Line  uint64        `json:"line"`
	Items []itemPointer `json:"items"`
}

type noteLine struct {
	Kind string `json:"kind"`
	Text string `json:"text"`
}

type moduleLine struct {
	Kind string      `json:"kind"`
	ID   uint64      `json:"id"`
	Role string      `json:"role"`
	Item itemPointer `json:"item"`
}

// callLine carries status because this call returned; another ending would carry reason instead.
type callLine struct {
	Kind   string `json:"kind"`
	Module uint64 `json:"module"`
	What   string `json:"what"`
	Ending string `json:"ending"`
	Status string `json:"status"`
}

// sha256Hex returns the lower-case hex SHA-256 of b, the form the text requires.
func sha256Hex(b []byte) string {
	sum := sha256.Sum256(b)
	return hex.EncodeToString(sum[:])
}

// encodeLines encodes each value as one line and joins the lines into one stream.
func encodeLines(values ...any) ([]byte, error) {
	var out []byte
	for _, v := range values {
		line, err := encodeLine(v)
		if err != nil {
			return nil, err
		}
		out = append(out, line...)
	}
	return out, nil
}

// startFor builds the start every stream shares; the caller adds data, list or plan where the
// content allows them.
func startFor(content string, image hashFact) startLine {
	return startLine{
		Kind:           "start",
		Format:         "utef",
		Version:        1,
		Content:        content,
		Program:        programName,
		ProgramVersion: programVersion,
		Image:          image,
	}
}

// doneEnd is the end every report stream of the suite carries; a changes end carries neither field.
func doneEnd() endLine {
	zero := uint64(0)
	return endLine{Kind: "end", Exit: "done", ExitCode: &zero}
}

func treeStream(m model, image, data hashFact) ([]byte, error) {
	start := startFor("tree", image)
	start.Data = &data
	values := []any{start}
	for _, it := range m.Items {
		values = append(values, itemLine{Kind: "item", item: it})
	}
	values = append(values, doneEnd())
	return encodeLines(values...)
}

func findingsStream(image hashFact, ptr itemPointer) ([]byte, error) {
	return encodeLines(
		startFor("findings", image),
		messageLine{Kind: "message", Level: "info", Code: findingCode, Text: findingText, Item: &ptr},
		doneEnd(),
	)
}

func changesStream(image hashFact, ptr itemPointer) ([]byte, error) {
	return encodeLines(
		startFor("changes", image),
		changeLine{Kind: "change", Do: "keep", Item: ptr},
		endLine{Kind: "end"},
	)
}

// outcomeStream answers the exact changes bytes: their hash is the list the outcome names, so the
// changes stream is built before this one and the hash cannot be circular.
func outcomeStream(image hashFact, changesHash string, ptr itemPointer) ([]byte, error) {
	start := startFor("outcome", image)
	start.List = &listFact{Form: "utef", SHA256: changesHash}
	start.Plan = true
	return encodeLines(
		start,
		resolvedLine{Kind: "resolved", Line: 2, Items: []itemPointer{ptr}},
		noteLine{Kind: "note", Text: planNoteText},
		doneEnd(),
	)
}

func runStream(image hashFact, ptr itemPointer) ([]byte, error) {
	return encodeLines(
		startFor("run", image),
		moduleLine{Kind: "module", ID: 1, Role: "main", Item: ptr},
		callLine{Kind: "call", Module: 1, What: "entry", Ending: "returned", Status: "0x0"},
		doneEnd(),
	)
}

// validateModelText checks every string the model contributes before anything is encoded: Go's
// encoder silently replaces invalid UTF-8, and the format writes no empty string. The item struct
// always emits subtype, so an empty one would be written as an illegal empty string.
func validateModelText(m model) error {
	for _, it := range m.Items {
		if err := validateText(it.Path); err != nil {
			return fmt.Errorf("item path: %w", err)
		}
		if err := validateText(it.Type); err != nil {
			return fmt.Errorf("item %q type: %w", it.Path, err)
		}
		if err := validateText(it.Subtype); err != nil {
			return fmt.Errorf("item %q subtype: %w", it.Path, err)
		}
		if it.Packing != "" {
			if err := validateText(it.Packing); err != nil {
				return fmt.Errorf("item %q packing: %w", it.Path, err)
			}
		}
	}
	return nil
}

// buildFiles validates the model and emits the seven files of the suite in the fixed order. The
// changes bytes are built before the outcome so the outcome's list hash covers the exact changes
// file. The returned files copy the model's bytes so that callers cannot mutate the model through
// them; validate's inner-contiguity check pins the data file to image followed by the inner bytes.
func buildFiles(m model) ([]File, error) {
	if err := m.validate(); err != nil {
		return nil, fmt.Errorf("model: %w", err)
	}
	if err := validateModelText(m); err != nil {
		return nil, err
	}
	for _, s := range []string{programName, programVersion, findingCode, findingText, planNoteText} {
		if err := validateText(s); err != nil {
			return nil, fmt.Errorf("fixed text %q: %w", s, err)
		}
	}

	image := append([]byte(nil), m.Image...)
	data := make([]byte, 0, len(m.Image)+len(m.Inner))
	data = append(data, m.Image...)
	data = append(data, m.Inner...)

	imageFact := hashFact{SHA256: sha256Hex(image), Size: uint64(len(image))}
	dataFact := hashFact{SHA256: sha256Hex(data), Size: uint64(len(data))}
	ptr := m.pointer()

	tree, err := treeStream(m, imageFact, dataFact)
	if err != nil {
		return nil, err
	}
	findings, err := findingsStream(imageFact, ptr)
	if err != nil {
		return nil, err
	}
	changes, err := changesStream(imageFact, ptr)
	if err != nil {
		return nil, err
	}
	outcome, err := outcomeStream(imageFact, sha256Hex(changes), ptr)
	if err != nil {
		return nil, err
	}
	run, err := runStream(imageFact, ptr)
	if err != nil {
		return nil, err
	}

	return []File{
		{Name: "image.bin", Data: image},
		{Name: "tree.utef", Data: tree},
		{Name: "tree.utef.data", Data: data},
		{Name: "findings.utef", Data: findings},
		{Name: "changes.utef", Data: changes},
		{Name: "outcome.utef", Data: outcome},
		{Name: "run.utef", Data: run},
	}, nil
}
