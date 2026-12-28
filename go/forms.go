// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"strings"
	"unicode/utf8"
)

// The forms of the chapter Values. Those of strings are written out, as a regular expression can't tell the limits.

func isLowerHex(c byte) bool {
	return isDigit(c) || 'a' <= c && c <= 'f'
}

// isAddress also stands for a value of the processor or the chipset.
func isAddress(s string) bool {
	digits, ok := strings.CutPrefix(s, "0x")
	return ok && len(digits) >= 1 && len(digits) <= 16 && all(digits, isLowerHex) && (digits[0] != '0' || digits == "0")
}

func isBytes(s string) bool {
	return len(s)%2 == 0 && all(s, isLowerHex)
}

func isPattern(s string) bool {
	return s != "" && len(s)%2 == 0 && all(s, func(c byte) bool { return c == '.' || isLowerHex(c) })
}

func isSHA256(s string) bool {
	return len(s) == 64 && all(s, isLowerHex)
}

func isGUID(s string) bool {
	if len(s) != 36 {
		return false
	}
	for i := 0; i < len(s); i++ {
		if i == 8 || i == 13 || i == 18 || i == 23 {
			if s[i] != '-' {
				return false
			}
		} else if !isDigit(s[i]) && (s[i] < 'A' || s[i] > 'F') {
			return false
		}
	}
	return true
}

func isFixedName(s string) bool {
	return isWords(s, func(c byte) bool { return isDigit(c) || 'a' <= c && c <= 'z' })
}

func isMessageCode(s string) bool {
	return isWords(s, func(c byte) bool { return isDigit(c) || 'a' <= c|0x20 && c|0x20 <= 'z' })
}

// isWords is true for words of these characters that are joined by single hyphens.
func isWords(s string, is func(byte) bool) bool {
	for {
		word, rest, more := strings.Cut(s, "-")
		if word == "" || !all(word, is) {
			return false
		}
		if !more {
			return true
		}
		s = rest
	}
}

func isText(s string) bool {
	return s != "" && (len(s) <= maxText || utf8.RuneCountInString(s) <= maxText)
}

func isPath(s string) bool {
	for rows := 1; rows <= maxRows; rows++ {
		row, rest, more := strings.Cut(s, ".")
		if _, ok := decimal(row); !ok {
			return false
		}
		if !more {
			return true
		}
		s = rest
	}
	return false
}

// which is the choice among several items that fit: all of them, or one of exactly so many.
type which struct {
	all   bool
	n, of uint64
}

func parseWhich(s string) (which, bool) {
	if s == "all" {
		return which{all: true}, true
	}
	first, second, _ := strings.Cut(s, "/")
	n, ok := decimal(first)
	of, ok2 := decimal(second)
	return which{n: n, of: of}, ok && ok2 && n >= 1 && n <= of
}

// decimal reads a number in a string, such as a row of a path.
func decimal(s string) (uint64, bool) {
	if s == "" || len(s) > 16 || s[0] == '0' && s != "0" || !all(s, isDigit) {
		return 0, false
	}
	n := uint64(0)
	for i := 0; i < len(s); i++ {
		n = n*10 + uint64(s[i]-'0')
	}
	return n, n <= maxNumber
}

func all(s string, is func(byte) bool) bool {
	for i := 0; i < len(s); i++ {
		if !is(s[i]) {
			return false
		}
	}
	return true
}
