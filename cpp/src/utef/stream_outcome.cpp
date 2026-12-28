// SPDX-License-Identifier: BSD-2-Clause
// The lines of an outcome
#include "stream.h"

#include <algorithm>

namespace utef {
namespace {

constexpr Rule REMARK[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Level, Form::Name, NEEDED, List::RemarkLevel},
    {Key::Text, Form::Text, NEEDED},
    {Key::Line, Form::Count, OPTIONAL},
    {Key::Items, Form::Pointings, OPTIONAL}
};
constexpr Rule RESOLVED[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Line, Form::Count, NEEDED},
    {Key::Items, Form::Pointings, NEEDED}
};
constexpr Rule REFUSAL[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Reason, Form::OpenName, NEEDED, List::Reason},
    {Key::Error, Form::OpenName, OPTIONAL, List::BuildError},
    {Key::Missing, Form::Number, OPTIONAL},
    {Key::Tried, Form::About, OPTIONAL},
    {Key::InTheWay, Form::About, OPTIONAL},
    {Key::WaysOut, Form::Text, OPTIONAL}
};
constexpr Rule QUESTION[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Risk, Form::OpenName, NEEDED, List::Risk},
    {Key::Text, Form::Text, NEEDED},
    {Key::Allowed, Form::Boolean, NEEDED},
    {Key::Items, Form::Abouts, OPTIONAL}
};
constexpr Rule NOTE[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Text, Form::Text, NEEDED},
    {Key::Item, Form::Pointing, OPTIONAL}
};
constexpr Rule LOG[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Result, Form::OpenName, NEEDED, List::LogResult},
    {Key::Text, Form::Text, NEEDED},
    {Key::Item, Form::Pointing, OPTIONAL},
    {Key::Causes, Form::Pointings, OPTIONAL},
    {Key::Written, Form::Ranges, OPTIONAL},
    {Key::PackedSize, Form::Count, OPTIONAL}
};

}  // namespace

bool Stream::check_outcome_line(Kind kind, const json::Document& line) {
    switch (kind) {
    case Kind::Remark:
    case Kind::Resolved:
        if (!check_fields(line, kind == Kind::Remark ? view_of(REMARK) : view_of(RESOLVED))) {
            return false;
        }
        if (fields_.has(Key::Line) && !has_list_) {
            return fail("`line` is there, and `start` has no `list`");
        }
        find_items();
        return true;
    case Kind::Refusal:
        return check_refusal(line);
    case Kind::Question:
        if (!check_fields(line, view_of(QUESTION))) {
            return false;
        }
        has_open_question_ = has_open_question_ || fields_.value(Key::Allowed).is(json::Type::False);
        find_items_of_question();
        return true;
    case Kind::Note:
        if (!check_fields(line, view_of(NOTE))) {
            return false;
        }
        find_item();
        return true;
    default:
        return check_log(line);
    }
}

bool Stream::check_refusal(const json::Document& line) {
    if (!check_fields(line, view_of(REFUSAL))) {
        return false;
    }
    if (fields_.has(Key::Error) && fields_.text(Key::Error) == literal("needs-version3")) {
        // That is no later name, but the one that drafts of the format had
        return fail("`error` is `needs-version3`, which is `needs-newer-version` in version 1");
    }
    if (fields_.has(Key::Error) && !fields_.is(Key::Reason, Reason::Build)) {
        return fail("`error` is there with another `reason` than `build`");
    }
    if (fields_.has(Key::Missing) && !fields_.is(Key::Error, BuildError::NoRoom)
        && !fields_.is(Key::Error, BuildError::SizeTooLarge)) {
        return fail("`missing` is there with another `error` than `no-room` and `size-too-large`");
    }
    has_refusal_ = true;
    return true;
}

bool Stream::check_log(const json::Document& line) {
    if (!check_fields(line, view_of(LOG))) {
        return false;
    }
    if (fields_.has(Key::Written)) {
        // The size of the new image is only known at the end
        has_written_ = true;
        for (json::Value one = fields_.value(Key::Written).first(); one.exists(); one = one.next()) {
            end_of_written_ = std::max(end_of_written_, range_of(one).end());
        }
    }
    find_item();
    return true;
}

bool Stream::check_lines_of_outcome(Exit exit) {
    if (exit == Exit::Refused) {
        return has_refusal_ || fail("`exit` is `refused`, and no line is a `refusal`");
    }
    if (exit == Exit::OpenQuestions) {
        return (has_open_question_ && !has_refusal_)
            || fail("`exit` is `open-questions`, and there is no open question, or a `refusal`");
    }
    return exit != Exit::Done || (!has_open_question_ && !has_refusal_)
        || fail("`exit` is `done` in spite of a `refusal` or an open question");
}

bool Stream::check_new_image() {
    const bool has_new_image = fields_.has(Key::NewImage);
    if (has_new_image != (fields_.is(Key::Exit, Exit::Done) && !has_plan_)) {
        return fail(has_new_image ? "`new_image` is there without `done`, or for a plan" : "`new_image` is missing");
    }
    if (!has_written_) {
        return true;
    }
    if (!has_new_image) {
        return fail("a line has `written`, and there is no `new_image`");
    }
    return end_of_written_ <= file_id_of(fields_.value(Key::NewImage)).size
        || fail("a range of `written` lies behind the new image");
}

}  // namespace utef
