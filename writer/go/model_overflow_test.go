// SPDX-License-Identifier: BSD-2-Clause

package utefwrite

import (
	"strings"
	"testing"
)

// These cases wrap an extent addition so that the wrapped sum satisfies the extent invariant;
// validate must refuse them with an explicit overflow error, neither accepting the model nor
// refusing it only incidentally downstream. Each case is a Go mutation of the made-up model that
// exercises the exact addition path.
func TestValidateRefusesOverflowingExtents(t *testing.T) {
	tests := []struct {
		name   string
		mutate func(m *model)
	}{
		// Root header 2^64-1 + body 257 wraps to the image size 256.
		{"root extent wraps to image size", func(m *model) {
			m.Items[0].Header = 1<<64 - 1
			m.Items[0].Body = 257
		}},
		// Child header 2^64-1 + body 33 wraps to its extent 32.
		{"child extent wraps to 32", func(m *model) {
			m.Items[1].Header = 1<<64 - 1
			m.Items[1].Body = 33
		}},
		// Grandchild header 2^64-1 + body 129 wraps to its extent 128.
		{"grandchild extent wraps to 128", func(m *model) {
			m.Items[2].Header = 1<<64 - 1
			m.Items[2].Body = 129
		}},
		// Child header = body = 2^63 wraps the extent to 0, places adjusted to match.
		{"child extent wraps to zero", func(m *model) {
			m.Items[1].Header = 1 << 63
			m.Items[1].Body = 1 << 63
			m.Items[1].Place = []byteRange{{At: 32, Size: 0}}
			m.Items[2].Place = []byteRange{{At: 32, Size: 0}, {At: 0, Size: 128}}
		}},
	}
	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			m := madeUpModel()
			tc.mutate(&m)
			err := m.validate()
			if err == nil {
				t.Fatal("validate() = nil, want an explicit overflow error")
			}
			if !strings.Contains(err.Error(), "overflow") {
				t.Errorf("validate() = %q, want an explicit overflow error", err)
			}
		})
	}
}

// A stale place without overflow: child body 29 overflows nothing; the refusal must stay a place
// mismatch, so the overflow checks must not turn into a refuse-everything gate.
func TestValidateRefusesStalePlaceWithoutOverflow(t *testing.T) {
	m := madeUpModel()
	m.Items[1].Body = 29
	err := m.validate()
	if err == nil {
		t.Fatal("validate() = nil, want a place mismatch error")
	}
	if strings.Contains(err.Error(), "overflow") {
		t.Errorf("validate() = %q, want a place mismatch, not an overflow error", err)
	}
	if !strings.Contains(err.Error(), "place") {
		t.Errorf("validate() = %q, want a place mismatch error", err)
	}
}
