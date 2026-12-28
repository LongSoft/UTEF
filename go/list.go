// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"hash"
	"io"
)

// List is what an outcome can say about the list of changes that it answers.
type List struct {
	starts int    // How many lines begin a stream
	stream string // The hash of the first stream, from its start to its end. Empty if it isn't complete
	whole  string // The hash of the whole file
}

var listFields = []field{
	{"form", always, oneOf(namesStartListForm)},
	{"sha256", maybe, sha256Hex},
}

// ReadList reads a list in either form. Whether its changes are right doesn't matter here.
func ReadList(name string) (*List, error) {
	f, _, err := openRegular(name)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	return readList(f)
}

func readList(r io.Reader) (*List, error) {
	list, whole := &List{}, sha256.New()
	in := io.TeeReader(r, whole)
	lines := newSegmenter(in)
	var stream hash.Hash
	lines.lines.tap = func(part []byte) {
		if stream != nil {
			stream.Write(part)
		}
	}
	for {
		seg, err := lines.next()
		if err != nil {
			return nil, err
		}
		switch seg.event {
		case opens:
			if list.starts++; list.starts == 1 { // The line is read already, and small enough to be here still
				stream = sha256.New()
				stream.Write(lines.lines.buf)
				stream.Write([]byte{'\n'})
			}
		case closes:
			if stream != nil {
				list.stream = hex.EncodeToString(stream.Sum(nil))
				stream = nil
			}
		}
		if seg.event == nothing || seg.event >= breaks {
			break
		}
	}
	if _, err := io.Copy(io.Discard, in); err != nil {
		return nil, err
	}
	list.whole = hex.EncodeToString(whole.Sum(nil))
	return list, nil
}

// check compares the list that is held with the field list of an outcome. Without a list there is nothing to compare.
func (l *List) check(named *Value) error {
	if l == nil {
		return nil
	}
	sum := l.whole
	if named.Field("form").Text() == "utef" {
		if l.starts > 1 {
			return errors.New("the list that the outcome answers has more than one stream")
		}
		sum = l.stream
	}
	if named.Field("sha256") != nil && named.Field("sha256").text != sum {
		return errors.New("the outcome answers another list than the one that is held")
	}
	return nil
}
