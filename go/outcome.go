// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"errors"
	"fmt"
)

// outcomeState is what the line end has to fit to.
type outcomeState struct {
	refusals   int
	open       int // Questions that nobody has allowed
	hasWritten bool
	writtenEnd uint64 // The highest end of all ranges
}

var itemOrText = []field{{"item", maybe, pointing}, {"text", maybe, text}}

// besides is the form of an object with an item, a text or both.
func besides(s *stream, v *Value) error {
	if err := s.fields(v, itemOrText, false); err != nil {
		return err
	}
	if v.Field("item") == nil && v.Field("text") == nil {
		return errors.New("it has neither an item nor a text")
	}
	return nil
}

var outcomeKinds = map[string]lineRule{
	"remark": {[]field{
		{"level", always, oneOf(namesRemarkLevel)},
		{"text", always, text},
		{"line", maybe, lineOfList},
		{"items", maybe, listOf(pointing, anyCount)},
	}, nil},
	"resolved": {[]field{
		{"line", always, lineOfList},
		{"items", always, listOf(pointing, anyCount)},
	}, nil},
	"refusal": {[]field{
		{"reason", always, fixedName},
		{"error", maybe, errorOfRefusal},
		{"missing", maybe, count},
		{"tried", maybe, besides},
		{"in_the_way", maybe, besides},
		{"ways_out", maybe, text},
	}, (*stream).refusal},
	"question": {[]field{
		{"risk", always, fixedName},
		{"text", always, text},
		{"allowed", always, boolean},
		{"items", maybe, listOf(besides, anyCount)},
	}, (*stream).question},
	"note": {[]field{
		{"text", always, text},
		{"item", maybe, pointing},
	}, nil},
	"log": {[]field{
		{"result", always, fixedName},
		{"text", always, text},
		{"item", maybe, pointing},
		{"causes", maybe, listOf(pointing, anyCount)},
		{"written", maybe, listOf(aRange, anyCount)},
		{"packed_size", maybe, fromOne},
	}, (*stream).log},
	"message": {messageFields, nil},
}

// lineOfList is the form of the number of a line in the list that the outcome answers.
func lineOfList(s *stream, v *Value) error {
	if !s.hasList {
		return errors.New("it is about a line of a list, and start names no list")
	}
	return fromOne(s, v)
}

// errorOfRefusal takes new names, but not the one that drafts of the format had for needs-newer-version.
func errorOfRefusal(s *stream, v *Value) error {
	if v.text == "needs-version3" {
		return errors.New("only drafts of the format had this name")
	}
	return fixedName(s, v)
}

func (s *stream) refusal(v *Value) error {
	s.outcome.refusals++
	problem := v.Field("error")
	if problem != nil && v.Field("reason").Text() != "build" {
		return errors.New("there is an error, and the reason isn't build")
	}
	if lacks := problem.Text(); v.Field("missing") != nil && lacks != "no-room" && lacks != "size-too-large" {
		return errors.New("missing belongs only to the errors no-room and size-too-large")
	}
	return nil
}

func (s *stream) question(v *Value) error {
	if v.Field("allowed").shape == isFalse {
		s.outcome.open++
	}
	return nil
}

func (s *stream) log(v *Value) error {
	if written := v.Field("written"); written != nil {
		s.outcome.hasWritten = true
		for r := written.first; r != nil; r = r.next {
			s.outcome.writtenEnd = max(s.outcome.writtenEnd, r.toRange().end())
		}
	}
	return nil
}

func (s *stream) endOfOutcome(v *Value, exit string) error {
	image, state := v.Field("new_image"), &s.outcome
	if isDue := exit == "done" && !s.isPlan; isDue != (image != nil) {
		return errors.New("new_image has to be there exactly if exit is done and the run is no plan")
	}
	if state.hasWritten {
		if image == nil {
			return errors.New("a log has written, and there is no new_image")
		}
		if size := image.toFileID().Size; state.writtenEnd > size {
			return fmt.Errorf("written reaches beyond the %d bytes of the new image", size)
		}
	}
	switch {
	case exit == "refused" && state.refusals == 0:
		return errors.New("exit is refused, and no refusal says why")
	case exit == "open-questions" && state.open == 0:
		return errors.New("exit is open-questions, and no question is open")
	case (exit == "open-questions" || exit == "done") && state.refusals > 0:
		return fmt.Errorf("exit is %s, and there is a refusal", exit)
	case exit == "done" && state.open > 0:
		return errors.New("exit is done, and a question is open")
	}
	return nil
}
