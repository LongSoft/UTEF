// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"io"
)

// event says what a line means for the streams in the input, whatever else is in it.
type event int

const (
	nothing event = iota // The input ends, and all streams in it had their end
	opens                // The line begins a stream
	inside               // The line belongs to the open stream. It may be one that can't be trusted
	closes               // The line ends the open stream
	breaks               // The open stream is refused together with everything behind it
	leads                // The input doesn't begin with a stream, so all of it is refused
	trails               // Something else than a stream follows the last one, and isn't read
)

// segment is a line and its event.
type segment struct {
	event  event
	number int64  // Of the line in the input, from 1
	size   int64  // In bytes, with the line feed
	value  *Value // Nil if the line can't be trusted
	why    error  // Why it can't be trusted, or why the event is one of the last three
}

// segmenter divides the input into streams by the chapter Streams. It looks at no more of a line than its kind, so it
// does the same for a stream that was refused long ago.
type segmenter struct {
	lines  *lineReader
	arena  arena
	number int64
	isOpen bool
	isDone bool
}

var (
	errFraming = errors.New("the line is not one JSON object alone, from { to } and with a line feed behind it")
	errLong    = errors.New("the line is longer than 1048576 bytes")
	errCutOff  = errors.New("the input ends before the line end of the stream")
	errNested  = errors.New("a stream begins before the line end of the one before it")
	errNoStart = errors.New("the line is no start of a stream")
)

func newSegmenter(r io.Reader) *segmenter {
	return &segmenter{lines: newLineReader(r)}
}

// next returns an error only if the input can't be read.
func (g *segmenter) next() (segment, error) {
	if g.isDone {
		return segment{}, nil
	}
	raw, err := g.lines.next()
	if err == io.EOF {
		g.isDone = true
		if g.isOpen {
			return segment{event: breaks, number: g.number, why: errCutOff}, nil
		}
		return segment{}, nil
	}
	if err != nil {
		return segment{}, err
	}
	g.number++
	s := segment{number: g.number, size: raw.size}
	kind := ""
	if raw.framed {
		s.value, s.why = g.trust(raw)
		kind = s.value.Field("kind").Text()
	} else {
		s.why = errFraming
	}
	switch {
	case g.isOpen && !raw.framed:
		s.event = breaks
	case g.isOpen && kind == "start":
		s.event, s.why = breaks, errNested
	case g.isOpen && kind == "end":
		s.event = closes
	case g.isOpen:
		s.event = inside
	case kind == "start":
		s.event = opens
	case g.number == 1:
		s.event = leads
	default:
		s.event = trails
	}
	if (s.event == leads || s.event == trails) && s.why == nil {
		s.why = errNoStart
	}
	g.isOpen = s.event == opens || s.event == inside
	g.isDone = s.event >= breaks
	return s, nil
}

// trust parses a line. One that breaks a token rule or a limit is neither a start nor an end, as nobody can tell what
// its writer meant.
func (g *segmenter) trust(raw rawLine) (*Value, error) {
	if raw.long {
		return nil, errLong
	}
	g.arena.reset()
	return parse(string(raw.text), &g.arena)
}
