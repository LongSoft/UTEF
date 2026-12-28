// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
	"strings"
	"unicode"
)

// devices are names that mean a device on Windows, in each folder and with each extension.
var devices = func() nameSet {
	set := names("NUL", "CON", "PRN", "AUX", "CONIN$", "CONOUT$", "CLOCK$")
	for _, digit := range []string{"1", "2", "3", "4", "5", "6", "7", "8", "9", "\u00b9", "\u00b2", "\u00b3"} {
		set["COM"+digit], set["LPT"+digit] = true, true
	}
	return set
}()

// fileName is the form of the name of a payload. The checks for NFC and for format characters are left to whoever has
// the tables of Unicode for both, as the format allows it: the standard library has none for NFC.
func fileName(s *stream, v *Value) error {
	if err := text(s, v); err != nil {
		return err
	}
	if s.o.IsPipe {
		return errors.New("the stream comes from a pipe, so there is no folder for it")
	}
	if len(v.text) > maxFileName {
		return fmt.Errorf("the name has %d bytes and not at most %d", len(v.text), maxFileName)
	}
	for _, r := range v.text {
		if r == '\\' || r == ':' || unicode.IsControl(r) {
			return fmt.Errorf("the name has the character %+q", r)
		}
	}
	for _, segment := range strings.Split(v.text, "/") {
		if err := checkSegment(segment); err != nil {
			return err
		}
	}
	return nil
}

func checkSegment(segment string) error {
	if segment == "" {
		return errors.New("a part of the name is empty")
	}
	if len(segment) > maxSegment {
		return fmt.Errorf("a part of the name has %d bytes and not at most %d", len(segment), maxSegment)
	}
	if last := segment[len(segment)-1]; last == ' ' || last == '.' { // Also . and .. and names of nothing else
		return errors.New("a part of the name ends with a space or a period")
	}
	stem, _, _ := strings.Cut(segment, ".")
	if devices[upper(strings.TrimRight(stem, " "))] {
		return fmt.Errorf("%s is the name of a device", show(segment))
	}
	return nil
}

// upper changes ASCII letters only, as other ones aren't compared without their case.
func upper(s string) string {
	b := []byte(s)
	for i, c := range b {
		if 'a' <= c && c <= 'z' {
			b[i] = c - 'a' + 'A'
		}
	}
	return string(b)
}
