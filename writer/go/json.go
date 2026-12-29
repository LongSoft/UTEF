// SPDX-License-Identifier: BSD-2-Clause

package utefwrite

import (
	"bytes"
	"encoding/json"
	"fmt"
	"unicode/utf8"
)

// validateText checks one text before it is encoded: the format writes no empty string, and Go's
// encoder would silently replace invalid UTF-8 with U+FFFD, which must never reach a stream.
func validateText(s string) error {
	if !utf8.ValidString(s) {
		return fmt.Errorf("text is not valid UTF-8")
	}
	if s == "" {
		return fmt.Errorf("text is empty")
	}
	return nil
}

// encodeLine encodes one value as one compact JSON object followed by exactly one line feed, which
// is the framing of every line. HTML escaping is off so text bytes stay as they are; struct field
// order fixes the key order, which makes the output deterministic and duplicate keys impossible.
// Callers validate every text with validateText before encoding.
func encodeLine(v any) ([]byte, error) {
	var buf bytes.Buffer
	enc := json.NewEncoder(&buf)
	enc.SetEscapeHTML(false)
	if err := enc.Encode(v); err != nil {
		return nil, fmt.Errorf("encode line: %w", err)
	}
	return buf.Bytes(), nil
}
