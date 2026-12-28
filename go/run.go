// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
)

type runState struct {
	modules  map[uint64]bool // The IDs that a line module has named so far
	hasState bool
}

var runKinds = map[string]lineRule{
	"module": {[]field{
		{"id", always, fromOne},
		{"role", always, oneOf(namesModuleRole)},
		{"item", maybe, pointing},
		{"text", maybe, text},
		{"wanted_for", maybe, guid},
	}, (*stream).module},
	"call": {[]field{
		{"module", always, moduleRef},
		{"what", always, oneOf(namesCallWhat)},
		{"guid", maybe, guid},
		{"number", maybe, count},
		{"ending", always, oneOf(namesCallEnding)},
		{"status", maybe, address},
		{"status_name", maybe, fixedName},
		{"address", maybe, address},
		{"reason", maybe, text},
	}, (*stream).call},
	"interface": {[]field{
		{"change", always, oneOf(namesInterfaceChange)},
		{"guid", always, guid},
		{"module", maybe, moduleRef},
		{"provider", maybe, moduleRef},
		{"function", maybe, count},
		{"times", maybe, count},
	}, nil},
	"variable": {[]field{
		{"module", always, moduleRef},
		{"guid", always, guid},
		{"name", always, text},
		{"change", always, oneOf(namesVariableChange)},
		{"bytes", maybe, maybeBytes},
	}, nil},
	"handler": {[]field{
		{"module", always, moduleRef},
		{"how", always, oneOf(namesHandlerHow)},
		{"guid", maybe, guid},
		{"number", maybe, count},
		{"function", always, address},
	}, (*stream).handler},
	"access": {[]field{
		{"module", always, moduleRef},
		{"how", always, oneOf(namesAccessHow)},
		{"where", always, oneOf(namesAccessWhere)},
		{"address", always, address},
		{"size", always, count},
		{"from", always, address},
		{"times", always, count},
	}, nil},
	"code": {[]field{
		{"code_type", maybe, address},
		{"port", maybe, address},
		{"value", always, address},
		{"type", maybe, oldName},
	}, (*stream).code},
	"hob": {[]field{
		{"number", always, number(0, 65535)},
		{"bytes", always, maybeBytes},
		{"module", maybe, moduleRef},
		{"type", maybe, oldName},
	}, nil},
	"service": {[]field{
		{"name", always, text},
		{"module", maybe, moduleRef},
		{"times", always, count},
	}, nil},
	"made-up": {[]field{
		{"text", always, text},
		{"times", always, count},
	}, nil},
	"state": {[]field{
		{"boot_mode", always, address},
		{"ignored_writes", always, count},
		{"buffer", maybe, maybeBytes},
	}, (*stream).state},
	"message": {append([]field{{"module", maybe, moduleRef}}, messageFields...), nil},
}

// oldName is the form of a field that drafts of the format had here. Anywhere else it would be skipped, and then the
// line would seem to say less than its writer meant.
func oldName(*stream, *Value) error {
	return errors.New("only drafts of the format had this field here")
}

// moduleRef is the form of the ID of a module, which has to be known already.
func moduleRef(s *stream, v *Value) error {
	if err := fromOne(s, v); err != nil {
		return err
	}
	if !s.run.modules[v.number] {
		return fmt.Errorf("no line before has named the module %d", v.number)
	}
	return nil
}

func (s *stream) module(v *Value) error {
	id := v.Field("id").Number()
	if s.run.modules[id] {
		return fmt.Errorf("two modules have the id %d", id)
	}
	if v.Field("wanted_for") != nil && v.Field("role").Text() != "needed" {
		return errors.New("wanted_for belongs only to the role needed")
	}
	if s.run.modules == nil {
		s.run.modules = map[uint64]bool{}
	}
	s.run.modules[id] = true
	return nil
}

func (s *stream) call(v *Value) error {
	what, hasStatus := v.Field("what").Text(), v.Field("status") != nil
	switch {
	case what == "entry" && (v.Field("guid") != nil || v.Field("number") != nil):
		return errors.New("the call of an entry has neither a guid nor a number")
	case what == "notification" && v.Field("guid") == nil:
		return errors.New("a notification needs a guid")
	case hasStatus != (v.Field("ending").Text() == "returned"):
		return errors.New("a call has a status exactly if it returned")
	case hasStatus == (v.Field("reason") != nil):
		return errors.New("a call has a reason exactly if it didn't return")
	case !hasStatus && v.Field("status_name") != nil:
		return errors.New("there is a status_name without a status")
	}
	return nil
}

func (s *stream) handler(v *Value) error {
	byGUID := v.Field("how").Text() == "guid"
	if byGUID != (v.Field("guid") != nil) {
		return errors.New("a handler has a guid exactly if how is guid")
	}
	if byGUID && v.Field("number") != nil {
		return errors.New("a handler with a guid has no number")
	}
	return nil
}

func (s *stream) code(v *Value) error {
	if (v.Field("code_type") == nil) == (v.Field("port") == nil) {
		return errors.New("there has to be either code_type or port")
	}
	return nil
}

func (s *stream) state(*Value) error {
	if s.run.hasState {
		return errors.New("the run has a second state")
	}
	s.run.hasState = true
	return nil
}
