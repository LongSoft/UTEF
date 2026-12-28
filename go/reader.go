// SPDX-License-Identifier: BSD-2-Clause

// Package utef reads UTEF, the UEFITool Exchange Format: streams of JSON lines about a firmware image. The rules are
// those of spec/utef.md, version 1. It takes nothing on trust, never applies changes and never opens a payload.
package utef

import (
	"errors"
	"fmt"
	"io"
)

// Options says what the reader holds, as that decides which streams it can take.
type Options struct {
	Image    *FileID // The image, or nil if none is held
	Tree     *Tree   // The tree of this image, to look for items in, or nil to only read
	List     *List   // The list that an outcome answers, or nil
	DataFile string  // The data file of the input, or empty. It is opened only if a stream names one
	IsPipe   bool    // The input has no folder, so changes can't name a payload in it

	// Line gets each line that was read without a fault, if it is set. A stream can still be refused by a later one,
	// so what is done with a line must wait for the result of Next.
	Line func(*Value)
}

// Result is what the reader says about one stream.
type Result struct {
	Refused error  // Nil if the stream is accepted
	Content string // Empty if the line start doesn't say it
	Image   *FileID
	HasData bool  // The stream named a data file, and that is the right one
	Tree    *Tree // Only of an accepted tree
	Found   []Found
}

// Found has the items that a line is about, as indexes into the tree that is held: those of item and items, but not
// those that a line names in another way. For a change these can be none or many. It must not be changed.
type Found struct {
	Line  int // In its stream, where the line start is 1
	Items []int
}

// canLook is true if the reader holds what is needed to look for items: a place says nothing without its image.
func (o *Options) canLook() bool { return o.Tree != nil && o.Image != nil }

// Reader takes the streams of an input one by one.
type Reader struct {
	o       Options
	lines   *segmenter
	behind  error
	hasData bool
}

// NewReader returns a reader of this input.
func NewReader(r io.Reader, o Options) *Reader {
	return &Reader{o: o, lines: newSegmenter(r)}
}

// Behind says why something behind the last stream was not read, once Next has returned io.EOF. It is nil if nothing
// was left out.
func (r *Reader) Behind() error { return r.behind }

// Next returns the next stream, accepted or refused, and io.EOF behind the last one. Other errors are those of reading
// the input.
func (r *Reader) Next() (*Result, error) {
	seg, err := r.lines.next()
	if err != nil {
		return nil, err
	}
	switch seg.event {
	case nothing:
		return nil, io.EOF
	case trails:
		r.behind = atLine(seg.number, seg.why)
		return nil, io.EOF
	case leads:
		return &Result{Refused: atLine(seg.number, seg.why)}, nil
	}
	s := &stream{o: &r.o}
	var refused error
	lines, bytes := 0, int64(0)
	for {
		lines, bytes = lines+1, bytes+seg.size
		if refused == nil {
			if err := r.read(s, seg, lines, bytes); err != nil {
				refused = atLine(seg.number, err)
			} else if r.o.Line != nil {
				r.o.Line(seg.value)
			}
		} else if seg.event == breaks { // It counts more than the first fault, as nothing behind it is read
			refused = atLine(seg.number, seg.why)
		}
		if seg.event == closes || seg.event == breaks {
			break
		}
		if seg, err = r.lines.next(); err != nil {
			return nil, err
		}
	}
	result := &Result{Refused: refused, Content: s.content, Image: s.image, HasData: s.data != nil}
	if refused == nil {
		result.Found = s.found
		if s.tree != nil {
			result.Tree = s.tree.tree
		}
	}
	return result, nil
}

// read reads a line of the stream that is open.
func (r *Reader) read(s *stream, seg segment, lines int, bytes int64) error {
	switch {
	case seg.why != nil:
		return seg.why
	case lines > maxStreamLines:
		return fmt.Errorf("the stream has more than %d lines", maxStreamLines)
	case bytes > maxStreamBytes:
		return fmt.Errorf("the stream has more than %d bytes", maxStreamBytes)
	}
	s.lines = lines - 1
	switch seg.event {
	case opens:
		if seg.value.Field("data") != nil {
			if r.hasData {
				return errors.New("a second stream of the input names a data file")
			}
			r.hasData = true
		}
		return s.start(seg.value)
	case closes:
		return s.end(seg.value)
	}
	return s.read(seg.value)
}

func atLine(number int64, err error) error {
	return fmt.Errorf("line %d: %w", number, err)
}

// checkImage compares the image that a stream names with the one that is held.
func (o *Options) checkImage(named *FileID) error {
	if named != nil && o.Image != nil && *named != *o.Image {
		return errors.New("the stream is about another image than the one that is held")
	}
	return nil
}
