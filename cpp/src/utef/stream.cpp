// SPDX-License-Identifier: BSD-2-Clause
// The lines that all contents have: `start`, `end`, `problem` and `message`
#include "stream.h"

#include "bounds.h"

#include <algorithm>
#include <utility>

namespace utef {
namespace {

constexpr Rule START[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Format, Form::Text, NEEDED},
    {Key::Version, Form::Count, NEEDED},
    {Key::Content, Form::Name, NEEDED, List::Content},
    {Key::Program, Form::Text, OPTIONAL},
    {Key::ProgramVersion, Form::Text, OPTIONAL},
    {Key::Image, Form::FileId, OPTIONAL},
    {Key::Data, Form::FileId, OPTIONAL},
    {Key::List, Form::ListId, OPTIONAL},
    {Key::Plan, Form::True, OPTIONAL}
};
constexpr Rule END[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Exit, Form::Name, OPTIONAL, List::Exit},
    {Key::ExitCode, Form::Number, OPTIONAL},
    {Key::NewImage, Form::FileId, OPTIONAL}
};
constexpr Rule PROBLEM[] = {{Key::Kind, Form::Name, NEEDED, List::Kind}, {Key::Text, Form::Text, NEEDED}};
constexpr Rule MESSAGE[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Level, Form::Name, NEEDED, List::Level},
    {Key::Code, Form::MessageCode, NEEDED},
    {Key::Text, Form::Text, NEEDED},
    {Key::Item, Form::Pointing, OPTIONAL},
    {Key::Module, Form::Count, OPTIONAL}
};

// The content that a kind of line belongs to, for those that belong to one only
bool is_kind_of(Kind kind, Content content) noexcept {
    switch (kind) {
    case Kind::Start:
    case Kind::End:
        return false;  // The segments take these
    case Kind::Problem:
        return true;
    case Kind::Message:
        return content != Content::Changes;
    case Kind::Item:
        return content == Content::Tree;
    case Kind::Change:
        return content == Content::Changes;
    case Kind::Remark:
    case Kind::Resolved:
    case Kind::Refusal:
    case Kind::Question:
    case Kind::Note:
    case Kind::Log:
        return content == Content::Outcome;
    case Kind::Module:
    case Kind::Call:
    case Kind::Interface:
    case Kind::Variable:
    case Kind::Handler:
    case Kind::Access:
    case Kind::Code:
    case Kind::Hob:
    case Kind::Service:
    case Kind::MadeUp:
    case Kind::State:
        return content == Content::Run;
    }
    return false;
}

}  // namespace

void Stream::refuse(std::uint64_t number, const std::string& why) {
    if (!is_refused_) {
        is_refused_ = true;
        result_.reason = "line " + std::to_string(number) + ": " + why;
        tree_.reset();
    }
}

void Stream::check_size(std::uint64_t number, std::uint64_t size) {
    if (number > MAX_STREAM_LINES) {
        refuse(number, "the stream has more than 1000000 lines");
    } else if (size > MAX_STREAM_SIZE) {
        refuse(number, "the stream has more than 268435456 bytes");
    }
}

void Stream::take_start(const json::Document& line) {
    number_ = 1;
    if (!check_start(line)) {
        refuse(1, why_);
    }
}

void Stream::take_line(const json::Document& line, std::uint64_t number) {
    number_ = number;
    if (!is_refused_ && !check_line(line, number)) {
        refuse(number, why_);
    }
}

void Stream::take_end(const json::Document& line, std::uint64_t number) {
    number_ = number;
    if (!is_refused_ && !check_end(line)) {
        refuse(number, why_);
    }
}

Result Stream::take_result() {
    result_.is_accepted = !is_refused_;
    if (is_refused_) {
        result_.found.clear();
        result_.items.clear();
    } else {
        result_.content = content_;
        result_.tree = tree_;
        result_.has_data = has_data_;
        result_.has_found = looks_ && content_ != Content::Tree;
        result_.finder = result_.has_found ? held_.finder : nullptr;
    }
    return std::move(result_);
}

bool Stream::check_start(const json::Document& line) {
    // The content decides how the fields are read, and a later version could have others, so these two come first
    const json::Value version = line.root().find(literal("version"));
    if (version.is(json::Type::Number) && version.number() > 1) {
        why_ = "version " + std::to_string(version.number()) + " is later than version 1";
        return false;
    }
    const json::Value content = line.root().find(literal("content"));
    checker_.set_strict(content.is(json::Type::String) && content.text() == literal("changes"));
    if (!check_fields(line, view_of(START))) {
        return false;
    }
    if (!(fields_.text(Key::Format) == literal("utef"))) {
        return fail("`format` is not `utef`");
    }
    content_ = fields_.name<Content>(Key::Content);
    if (fields_.has(Key::Program) != fields_.has(Key::ProgramVersion)) {
        return fail("only one of `program` and `program_version` is there");
    }
    if (content_ != Content::Changes && !fields_.has(Key::Program)) {
        return fail("`program` is missing");
    }
    has_image_ = fields_.has(Key::Image);
    has_data_ = fields_.has(Key::Data);
    has_list_ = fields_.has(Key::List);
    has_plan_ = fields_.has(Key::Plan);
    if (has_data_ && (content_ != Content::Tree || !has_image_)) {
        return fail(has_image_ ? "`data` is only for a tree" : "`data` is there without `image`");
    }
    if ((has_list_ || has_plan_) && content_ != Content::Outcome) {
        return fail("`list` and `plan` are only for an outcome");
    }
    if (has_data_ && has_data_before_) {
        return fail("a stream before this one in the same file has a data file too");
    }
    if (has_image_) {
        image_ = file_id_of(fields_.value(Key::Image));
        checker_.set_image_size(image_.size);
    }
    if (has_data_) {
        data_ = file_id_of(fields_.value(Key::Data));
    }
    if (content_ == Content::Tree) {
        tree_ = std::make_shared<Tree>(image_);
    }
    return check_image(has_image_) && (!has_list_ || check_list(fields_.value(Key::List)));
}

bool Stream::check_image(bool is_named) {
    if (is_named && held_.has_image && !(image_ == held_.image)) {
        return fail("the stream is about another image than the one at hand");
    }
    looks_ = held_.finder && held_.has_image && held_.finder->tree().image() == held_.image;
    return true;
}

bool Stream::check_list(json::Value list) {
    if (!held_.has_list) {
        return true;
    }
    const json::Value sha256 = list.find(literal("sha256"));
    Hash hash = {{}};
    if (sha256.exists()) {
        parse_sha256(sha256.text(), hash);
    }
    if (list.find(literal("form")).text() == literal("text")) {
        return !sha256.exists() || hash == held_.list.whole || fail("the outcome answers another list");
    }
    if (held_.list.has_several) {
        return fail("the file of the list has several streams");
    }
    return !sha256.exists() || (held_.list.has_stream && hash == held_.list.stream)
        || fail("the outcome answers another list");
}

bool Stream::check_line(const json::Document& line, std::uint64_t number) {
    const json::Value value = line.root().find(literal("kind"));
    if (!value.is(json::Type::String)) {
        return fail("the line has no `kind`");
    }
    const std::size_t found = find_name(names_of(List::Kind), value.text());
    if (found == NO_NAME) {
        why_ = "the kind \"" + shown(value.text()) + "\" isn't known";
        return false;
    }
    const Kind kind = static_cast<Kind>(found);
    if (!is_kind_of(kind, content_)) {
        why_ = "the kind \"" + shown(value.text()) + "\" doesn't belong to this content";
        return false;
    }
    if (has_problem_) {
        return fail("something other than `end` is behind a `problem`");
    }
    if (kind == Kind::Problem) {
        return number == 2 ? check_problem(line) : fail("a `problem` is not directly behind `start`");
    }
    switch (content_) {
    case Content::Tree:
        return kind == Kind::Item ? check_item(line) : check_message(line);
    case Content::Findings:
        return check_message(line);
    case Content::Outcome:
        return kind == Kind::Message ? check_message(line) : check_outcome_line(kind, line);
    case Content::Run:
        return kind == Kind::Message ? check_message(line) : check_run_line(kind, line);
    case Content::Changes:
        return check_change(line);
    }
    return false;
}

bool Stream::check_problem(const json::Document& line) {
    has_problem_ = true;
    if (content_ == Content::Changes) {
        return fail("a list with a `problem` is not finished");
    }
    return check_fields(line, view_of(PROBLEM));
}

bool Stream::check_message(const json::Document& line) {
    if (content_ == Content::Run) {
        if (!check_run_fields(line, view_of(MESSAGE))) {
            return false;
        }
    } else if (!check_fields(line, view_of(MESSAGE))) {
        return false;
    } else if (fields_.has(Key::Module)) {
        return fail("`module` is only for a run");
    }
    if (content_ != Content::Tree) {
        find_item();
        return true;
    }
    return !fields_.has(Key::Item) || tree_->find_exactly(pointing_of(fields_.value(Key::Item))) != NO_ITEM
        || fail("the message is about an item that isn't there before it");
}

void Stream::find_item() {
    if (!looks_ || !fields_.has(Key::Item)) {
        return;
    }
    Found entry;
    add_found(pointing_of(fields_.value(Key::Item)), entry);
    result_.found.push_back(entry);
}

void Stream::find_items() {
    if (!looks_ || !fields_.has(Key::Items)) {
        return;
    }
    Found entry;
    for (json::Value one = fields_.value(Key::Items).first(); one.exists(); one = one.next()) {
        add_found(pointing_of(one), entry);
    }
    result_.found.push_back(entry);
}

void Stream::find_items_of_question() {
    if (!looks_ || !fields_.has(Key::Items)) {
        return;
    }
    Found entry;
    for (json::Value one = fields_.value(Key::Items).first(); one.exists(); one = one.next()) {
        const json::Value item = one.find(literal("item"));
        if (item.exists()) {
            add_found(pointing_of(item), entry);
        }
    }
    if (entry.count) {
        result_.found.push_back(entry);
    }
}

void Stream::add_found(const Pointing& pointing, Found& entry) {
    if (!entry.count) {
        entry.line = number_;
        entry.at = result_.items.size();
    }
    result_.items.push_back(held_.finder->locate(pointing));
    ++entry.count;
}

bool Stream::check_end(const json::Document& line) {
    if (!check_fields(line, view_of(END))) {
        return false;
    }
    if (fields_.has(Key::NewImage) && content_ != Content::Outcome) {
        return fail("`new_image` is only for an outcome");
    }
    const bool has_exit = fields_.has(Key::Exit);
    if (has_exit != fields_.has(Key::ExitCode) && (!has_exit || content_ != Content::Changes)) {
        return fail(has_exit ? "`exit_code` is missing" : "`exit_code` is there without `exit`");
    }
    const bool is_done = fields_.is(Key::Exit, Exit::Done);
    if (content_ == Content::Changes) {
        if (has_exit) {
            return fail(is_done ? "`exit` of a list can't be `done`" : "the list was not finished");
        }
        return has_image_ || !checker_.has_pointed()
            || fail("a change points to an item by its place, and the stream names no image");
    }
    if (!has_exit) {
        return fail("`exit` is missing");
    }
    if (has_problem_ && is_done) {
        return fail("`exit` is `done` in spite of a `problem`");
    }
    if (!has_image_ && !has_problem_ && (content_ != Content::Run || checker_.has_pointed())) {
        return fail("the stream names no image");
    }
    if (content_ == Content::Tree) {
        return is_done || has_problem_ ? check_end_of_tree()
                                       : fail("the tree is not finished, and no `problem` says why");
    }
    // A tree in the reader is for looking up items, which can't be done without the image
    if (checker_.has_pointed() && held_.finder && !held_.has_image) {
        return fail("the stream points to items, and the image that it is about is not at hand");
    }
    return content_ != Content::Outcome
        || (check_lines_of_outcome(fields_.name<Exit>(Key::Exit)) && check_new_image());
}

}  // namespace utef
