// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"bufio"
	"bytes"
	"io"
)

// rawLine is a line before anything in it is parsed.
type rawLine struct {
	text   []byte // Without the line feed, up to the next read. It is incomplete if the line is too long
	size   int64  // With the line feed
	long   bool   // It is over the limit
	framed bool   // It begins with {, ends with } right before its line feed, and has no carriage return
}

// lineReader reads line by line, and never keeps more of one than the limit allows.
type lineReader struct {
	in  *bufio.Reader
	buf []byte
	tap func([]byte) // Gets all bytes as they are read, if it is set
}

func newLineReader(r io.Reader) *lineReader {
	return &lineReader{in: bufio.NewReaderSize(r, 1<<16)}
}

// next returns io.EOF if nothing is left. What stands behind the last line feed is a line that is not framed.
func (r *lineReader) next() (rawLine, error) {
	var line rawLine
	var first, last byte
	hasReturn, isFed := false, false
	r.buf = r.buf[:0]
	for {
		part, err := r.in.ReadSlice('\n')
		if r.tap != nil {
			r.tap(part)
		}
		if line.size == 0 && len(part) > 0 {
			first = part[0]
		}
		line.size += int64(len(part))
		if err == nil {
			isFed, part = true, part[:len(part)-1]
		}
		if len(part) > 0 {
			last = part[len(part)-1]
			hasReturn = hasReturn || bytes.IndexByte(part, '\r') >= 0
		}
		if line.long = line.long || len(r.buf)+len(part) > maxLine; !line.long {
			r.buf = append(r.buf, part...)
		}
		if err == nil || err == io.EOF {
			break
		}
		if err != bufio.ErrBufferFull {
			return rawLine{}, err
		}
	}
	if line.size == 0 {
		return rawLine{}, io.EOF
	}
	line.text = r.buf
	line.framed = isFed && first == '{' && last == '}' && !hasReturn
	return line, nil
}
