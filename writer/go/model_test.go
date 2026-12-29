// SPDX-License-Identifier: BSD-2-Clause

package utefwrite

import (
	"encoding/json"
	"reflect"
	"testing"
)

func u64(v uint64) *uint64 { return &v }

// The made-up byte strings are fixed, so every emitted suite is byte-identical.
func TestMadeUpModelBytes(t *testing.T) {
	m := madeUpModel()
	if len(m.Image) != 256 {
		t.Fatalf("image length = %d, want 256", len(m.Image))
	}
	for i, b := range m.Image {
		if int(b) != i {
			t.Fatalf("image byte %d = %d, want %d", i, b, i)
		}
	}
	if len(m.Inner) != 128 {
		t.Fatalf("inner length = %d, want 128", len(m.Inner))
	}
	for i, b := range m.Inner {
		if int(b) != 255-i {
			t.Fatalf("inner byte %d = %d, want %d", i, b, 255-i)
		}
	}
}

// Items come in root, child, grandchild order with the fixed values, so tests can mutate rows.
func TestMadeUpModelItems(t *testing.T) {
	m := madeUpModel()
	want := []item{
		{
			Path:    "0",
			Type:    "image",
			Subtype: "uefi",
			Number:  nil,
			At:      0,
			Header:  0,
			Body:    256,
			Packing: "",
			Inner:   nil,
			Place:   []byteRange{{At: 0, Size: 256}},
		},
		{
			Path:    "0.0",
			Type:    "file",
			Subtype: "freeform",
			Number:  u64(2),
			At:      32,
			Header:  4,
			Body:    28,
			Packing: "lzma",
			Inner:   &byteRange{At: 256, Size: 128},
			Place:   []byteRange{{At: 32, Size: 32}},
		},
		{
			Path:    "0.0.0",
			Type:    "section",
			Subtype: "raw",
			Number:  u64(25),
			At:      256,
			Header:  0,
			Body:    128,
			Packing: "",
			Inner:   nil,
			Place:   []byteRange{{At: 32, Size: 32}, {At: 0, Size: 128}},
		},
	}
	if !reflect.DeepEqual(m.Items, want) {
		t.Errorf("items = %+v, want %+v", m.Items, want)
	}
}

// The extent of an item is header + body, and is fixed per item.
func TestMadeUpModelExtents(t *testing.T) {
	m := madeUpModel()
	want := []uint64{256, 32, 128}
	if len(m.Items) != len(want) {
		t.Fatalf("item count = %d, want %d", len(m.Items), len(want))
	}
	for i, it := range m.Items {
		if got := it.Header + it.Body; got != want[i] {
			t.Errorf("item %q extent = %d, want %d", it.Path, got, want[i])
		}
	}
}

func TestMadeUpModelPointer(t *testing.T) {
	m := madeUpModel()
	want := itemPointer{
		Place: []byteRange{{At: 32, Size: 32}, {At: 0, Size: 128}},
		Type:  "section",
		Path:  "0.0.0",
	}
	p := m.pointer()
	if !reflect.DeepEqual(p, want) {
		t.Fatalf("pointer = %+v, want %+v", p, want)
	}
	// The pointer is a copy: mutating it must not alias the model's place slice.
	p.Place[0].At = 999
	p.Place[1].Size = 999
	if !reflect.DeepEqual(m.pointer(), want) {
		t.Error("mutating the returned pointer changed the model")
	}
	if m.Items[2].Place[0].At != 32 || m.Items[2].Place[1].Size != 128 {
		t.Error("mutating the returned pointer changed the grandchild's place")
	}
}

func TestValidateAcceptsMadeUpModel(t *testing.T) {
	if err := madeUpModel().validate(); err != nil {
		t.Fatalf("validate() = %v, want nil", err)
	}
}

// Each mutation breaks one invariant; validate must refuse the model before anything is emitted.
func TestValidateRefusesMutations(t *testing.T) {
	tests := []struct {
		name   string
		mutate func(m *model)
	}{
		{"image size", func(m *model) { m.Image = m.Image[:255] }},
		{"inner size", func(m *model) { m.Inner = m.Inner[:127] }},
		{"root extent", func(m *model) { m.Items[0].Body = 255 }},
		{"root place", func(m *model) { m.Items[0].Place[0].Size = 255 }},
		{"child place", func(m *model) { m.Items[1].Place[0].Size = 33 }},
		{"grandchild place", func(m *model) { m.Items[2].Place[1].Size = 127 }},
		{"inner position", func(m *model) { m.Items[1].Inner.At = 257 }},
		{"inner extent", func(m *model) { m.Items[1].Inner.Size = 200 }},
		{"row order", func(m *model) { m.Items[1], m.Items[2] = m.Items[2], m.Items[1] }},
		{"row gap", func(m *model) { m.Items[2].Path = "0.0.1" }},
	}
	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			m := madeUpModel()
			tc.mutate(&m)
			if err := m.validate(); err == nil {
				t.Error("validate() = nil, want an error")
			}
		})
	}
}

// marshalItem marshals one item and unmarshals the object into its own top-level keys, so assertions
// anchor on the item's fields: a place range's "at" nests inside "place" and is not a top-level key.
func marshalItem(t *testing.T, it item) map[string]json.RawMessage {
	t.Helper()
	data, err := json.Marshal(it)
	if err != nil {
		t.Fatalf("marshal %s: %v", it.Path, err)
	}
	var obj map[string]json.RawMessage
	if err := json.Unmarshal(data, &obj); err != nil {
		t.Fatalf("unmarshal %s: %v", it.Path, err)
	}
	return obj
}

// wantUint asserts that the item's own key is present and holds the wanted unsigned value.
func wantUint(t *testing.T, obj map[string]json.RawMessage, key string, want uint64) {
	t.Helper()
	raw, ok := obj[key]
	if !ok {
		t.Errorf("item JSON missing its own %q key", key)
		return
	}
	var got uint64
	if err := json.Unmarshal(raw, &got); err != nil {
		t.Errorf("item JSON key %q is not an unsigned integer: %v", key, err)
		return
	}
	if got != want {
		t.Errorf("item JSON %q = %d, want %d", key, got, want)
	}
}

// Required zero numeric fields carry no omitempty, so they are emitted; optional fields are left out.
func TestItemJSONKeepsRequiredZeros(t *testing.T) {
	m := madeUpModel()
	root := marshalItem(t, m.Items[0])
	for _, key := range []string{"path", "type", "subtype", "at", "header", "body", "place"} {
		if _, ok := root[key]; !ok {
			t.Errorf("root item JSON missing its own %q key", key)
		}
	}
	for _, key := range []string{"number", "packing", "inner"} {
		if _, ok := root[key]; ok {
			t.Errorf("root item JSON carries %q, want it left out", key)
		}
	}
	wantUint(t, root, "at", 0)
	wantUint(t, root, "header", 0)
	wantUint(t, root, "body", 256)
	var place []byteRange
	if err := json.Unmarshal(root["place"], &place); err != nil {
		t.Fatalf("root place is not a range list: %v", err)
	}
	if !reflect.DeepEqual(place, []byteRange{{At: 0, Size: 256}}) {
		t.Errorf("root place = %v, want [{0 256}]", place)
	}
	grandchild := marshalItem(t, m.Items[2])
	wantUint(t, grandchild, "at", 256)
	wantUint(t, grandchild, "header", 0)
	wantUint(t, grandchild, "body", 128)
	wantUint(t, grandchild, "number", 25)
	for _, key := range []string{"packing", "inner"} {
		if _, ok := grandchild[key]; ok {
			t.Errorf("grandchild item JSON carries %q, want it left out", key)
		}
	}
}
