// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
)

// FileID is what a stream says about a file: its hash and its size.
type FileID struct {
	SHA256 string
	Size   uint64
}

func (v *Value) toFileID() *FileID {
	if v == nil {
		return nil
	}
	return &FileID{v.Field("sha256").keep(), v.Field("size").Number()}
}

// stream is what the reader knows about the open stream.
type stream struct {
	o         *Options
	content   string
	image     *FileID
	data      *FileID
	list      *Value // Only its form and hash are used, and only while the line start is read
	hasList   bool
	isPlan    bool
	isProblem bool // The line behind start says why there is nothing else
	lines     int  // Read before this one
	points    bool // A line points to an item
	found     []Found

	tree    *treeReader
	changes changesState
	outcome outcomeState
	run     runState
}

func (s *stream) isChanges() bool { return s.content == "changes" }

// lineRule is what a line of a kind has to be: the fields it can have, and what else has to hold.
type lineRule struct {
	fields []field
	check  func(*stream, *Value) error // Nil if the fields say it all
}

var messageFields = []field{
	{"level", always, oneOf(namesMessageLevel)},
	{"code", always, str(isMessageCode, "message code")},
	{"text", always, text},
	{"item", maybe, pointing},
}

var problemFields = []field{{"text", always, text}}

// contents has the kinds of lines of each content, without start, end and problem, which all of them have.
var contents = map[string]map[string]lineRule{
	"tree":     {"item": {itemFields, (*stream).item}, "message": {messageFields, (*stream).messageOfTree}},
	"findings": {"message": {messageFields, nil}},
	"changes":  {"change": {changeFields, (*stream).change}},
	"outcome":  outcomeKinds,
	"run":      runKinds,
}

// start reads the first line. The image is compared before anything else, so a stream about another one says nothing.
func (s *stream) start(v *Value) error {
	if format := v.Field("format"); format.Text() != "utef" {
		return errors.New("the format is not utef")
	}
	version := v.Field("version")
	if version == nil {
		return errors.New("the field version is missing")
	}
	if err := fromOne(s, version); err != nil {
		return within("version", err)
	}
	if version.number > 1 {
		return fmt.Errorf("the version %d is higher than 1, the one of this reader", version.number)
	}
	content := v.Field("content")
	if content == nil {
		return errors.New("the field content is missing")
	}
	if err := oneOf(namesStartContent)(s, content); err != nil {
		return within("content", err)
	}
	s.content = content.keep()
	if err := s.line(v, startFields(s.content)); err != nil {
		return err
	}
	if (v.Field("program") == nil) != (v.Field("program_version") == nil) {
		return errors.New("only one of program and program_version is there")
	}
	s.image, s.data = v.Field("image").toFileID(), v.Field("data").toFileID()
	if s.data != nil && s.image == nil {
		return errors.New("there is data without an image")
	}
	s.isPlan = v.Field("plan") != nil
	if err := s.o.checkImage(s.image); err != nil {
		return err
	}
	if s.data != nil {
		if err := checkData(s.o.DataFile, *s.data, *s.image); err != nil {
			return err
		}
	}
	if list := v.Field("list"); list != nil {
		s.hasList = true
		if err := s.o.List.check(list); err != nil {
			return err
		}
	}
	if s.content == "tree" && s.image != nil {
		s.tree = newTreeReader(*s.image)
	}
	return nil
}

func startFields(content string) []field {
	hasProgram := content != "changes"
	known := []field{
		{"format", always, text},
		{"version", always, fromOne},
		{"content", always, fixedName},
		{"program", hasProgram, text},
		{"program_version", hasProgram, text},
		{"image", maybe, aFile},
	}
	switch content {
	case "tree":
		known = append(known, field{"data", maybe, aFile})
	case "outcome":
		known = append(known, field{"list", maybe, object(listFields)}, field{"plan", maybe, onlyTrue})
	}
	return known
}

// read reads a line between start and end.
func (s *stream) read(v *Value) error {
	kind := v.Field("kind")
	if kind == nil {
		return errors.New("the line has no kind")
	}
	if s.isProblem {
		return errors.New("behind a problem there is something else than end")
	}
	if kind.shape == isString && kind.text == "problem" {
		if s.lines != 1 {
			return errors.New("a problem doesn't stand directly behind start")
		}
		s.isProblem = true
		return s.line(v, problemFields)
	}
	rule, ok := contents[s.content][kind.Text()]
	if !ok {
		return fmt.Errorf("a line of the kind %s doesn't belong into the content %s", show(kind.Text()), s.content)
	}
	if err := s.line(v, rule.fields); err != nil {
		return err
	}
	if rule.check != nil {
		if err := rule.check(s, v); err != nil {
			return err
		}
	}
	if s.content != "tree" && !s.isChanges() && s.o.canLook() {
		s.look(v, rule.fields)
	}
	return nil
}

// look finds the items that a line of a report is about. Each has one, as at least the root is around every place in
// the image.
func (s *stream) look(v *Value, known []field) {
	var items []int
	if item := v.Field("item"); item != nil && find(known, "item") >= 0 {
		items = append(items, s.o.Tree.Locate(item.Pointer()))
	}
	if list := v.Field("items"); list != nil && find(known, "items") >= 0 {
		for e := list.first; e != nil; e = e.next {
			item := e
			if v.Field("kind").Text() == "question" { // There they are objects around the pointing ones
				if item = e.Field("item"); item == nil {
					continue
				}
			}
			items = append(items, s.o.Tree.Locate(item.Pointer()))
		}
	}
	if items != nil {
		s.found = append(s.found, Found{s.lines + 1, items})
	}
}

func endFields(content string) []field {
	need := content != "changes"
	known := []field{{"exit", need, oneOf(namesEndExit)}, {"exit_code", need, count}}
	if content == "outcome" {
		known = append(known, field{"new_image", maybe, aFile})
	}
	return known
}

// end reads the last line, and checks what can only be said about a whole stream.
func (s *stream) end(v *Value) error {
	if err := s.line(v, endFields(s.content)); err != nil {
		return err
	}
	exit := v.Field("exit").Text()
	if s.isChanges() {
		return s.endOfChanges(v, exit)
	}
	if s.isProblem && exit == "done" {
		return errors.New("the program had a problem, and exit is done")
	}
	if s.image == nil && !s.isProblem && s.content != "run" {
		return errors.New("start names no image, and no line says why")
	}
	switch s.content {
	case "tree":
		return s.endOfTree(exit)
	case "outcome":
		if err := s.endOfOutcome(v, exit); err != nil {
			return err
		}
	}
	if s.points && s.o.Tree != nil && s.o.Image == nil {
		return errors.New("a line points to an item to look for, and the image is not held")
	}
	return nil
}
