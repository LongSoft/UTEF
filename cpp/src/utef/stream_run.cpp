// SPDX-License-Identifier: BSD-2-Clause
// The lines of a run
#include "stream.h"

namespace utef {
namespace {

constexpr Rule MODULE[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Id, Form::Count, NEEDED},
    {Key::Role, Form::Name, NEEDED, List::Role},
    {Key::Item, Form::Pointing, OPTIONAL},
    {Key::Text, Form::Text, OPTIONAL},
    {Key::WantedFor, Form::Guid, OPTIONAL}
};
constexpr Rule CALL[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Module, Form::Count, NEEDED},
    {Key::What, Form::Name, NEEDED, List::What},
    {Key::Ending, Form::OpenName, NEEDED, List::Ending},
    {Key::Guid, Form::Guid, OPTIONAL},
    {Key::Number, Form::Number, OPTIONAL},
    {Key::Status, Form::Address, OPTIONAL},
    {Key::StatusName, Form::AnyName, OPTIONAL},
    {Key::Address, Form::Address, OPTIONAL},
    {Key::Reason, Form::Text, OPTIONAL}
};
constexpr Rule INTERFACE[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Guid, Form::Guid, NEEDED},
    {Key::Change, Form::Name, NEEDED, List::InterfaceChange},
    {Key::Module, Form::Count, OPTIONAL},
    {Key::Provider, Form::Count, OPTIONAL},
    {Key::Function, Form::Number, OPTIONAL},
    {Key::Times, Form::Number, OPTIONAL}
};
constexpr Rule VARIABLE[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Module, Form::Count, NEEDED},
    {Key::Guid, Form::Guid, NEEDED},
    {Key::Name, Form::Text, NEEDED},
    {Key::Change, Form::Name, NEEDED, List::VariableChange},
    {Key::Bytes, Form::BytesOrNone, OPTIONAL}
};
constexpr Rule HANDLER[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Module, Form::Count, NEEDED},
    {Key::How, Form::OpenName, NEEDED, List::How},
    {Key::Function, Form::Address, NEEDED},
    {Key::Guid, Form::Guid, OPTIONAL},
    {Key::Number, Form::Number, OPTIONAL}
};
constexpr Rule ACCESS[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Module, Form::Count, NEEDED},
    {Key::How, Form::Name, NEEDED, List::AccessHow},
    {Key::Where, Form::Name, NEEDED, List::Where},
    {Key::Address, Form::Address, NEEDED},
    {Key::Size, Form::Number, NEEDED},
    {Key::From, Form::Address, NEEDED},
    {Key::Times, Form::Number, NEEDED}
};
constexpr Rule CODE[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Value, Form::Address, NEEDED},
    {Key::CodeType, Form::Address, OPTIONAL},
    {Key::Port, Form::Address, OPTIONAL},
    {Key::Type, Form::Refused, OPTIONAL}
};
constexpr Rule HOB[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Number, Form::HobNumber, NEEDED},
    {Key::Bytes, Form::BytesOrNone, NEEDED},
    {Key::Module, Form::Count, OPTIONAL},
    {Key::Type, Form::Refused, OPTIONAL}
};
constexpr Rule SERVICE[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Name, Form::Text, NEEDED},
    {Key::Times, Form::Number, NEEDED},
    {Key::Module, Form::Count, OPTIONAL}
};
constexpr Rule MADE_UP[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Text, Form::Text, NEEDED},
    {Key::Times, Form::Number, NEEDED}
};
constexpr Rule STATE[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::BootMode, Form::Address, NEEDED},
    {Key::IgnoredWrites, Form::Number, NEEDED},
    {Key::Buffer, Form::BytesOrNone, OPTIONAL}
};

}  // namespace

bool Stream::check_run_fields(const json::Document& line, View<Rule> rules) {
    if (!check_fields(line, rules)) {
        return false;
    }
    for (const Key key : {Key::Module, Key::Provider}) {
        if (fields_.has(key) && !modules_.count(fields_.number(key))) {
            why_ = name_of(key) + " is " + std::to_string(fields_.number(key)) + ", which no line before has named";
            return false;
        }
    }
    return true;
}

bool Stream::check_run_line(Kind kind, const json::Document& line) {
    switch (kind) {
    case Kind::Module:
        return check_module(line);
    case Kind::Call:
        return check_call(line);
    case Kind::Interface:
        return check_run_fields(line, view_of(INTERFACE));
    case Kind::Variable:
        return check_run_fields(line, view_of(VARIABLE));
    case Kind::Handler:
        return check_handler(line);
    case Kind::Access:
        return check_run_fields(line, view_of(ACCESS));
    case Kind::Code:
        return check_run_fields(line, view_of(CODE))
            && (fields_.has(Key::CodeType) != fields_.has(Key::Port)
                || fail("a `code` needs either `code_type` or `port`"));
    case Kind::Hob:
        return check_run_fields(line, view_of(HOB));
    case Kind::Service:
        return check_run_fields(line, view_of(SERVICE));
    case Kind::MadeUp:
        return check_run_fields(line, view_of(MADE_UP));
    default:
        if (has_state_) {
            return fail("a run has a second `state`");
        }
        has_state_ = true;
        return check_run_fields(line, view_of(STATE));
    }
}

bool Stream::check_module(const json::Document& line) {
    if (!check_run_fields(line, view_of(MODULE))) {
        return false;
    }
    if (fields_.has(Key::WantedFor) && !fields_.is(Key::Role, Role::Needed)) {
        return fail("`wanted_for` is there with another `role` than `needed`");
    }
    if (!modules_.insert(fields_.number(Key::Id)).second) {
        return fail("another `module` has the same `id`");
    }
    find_item();
    return true;
}

bool Stream::check_call(const json::Document& line) {
    if (!check_run_fields(line, view_of(CALL))) {
        return false;
    }
    if (fields_.is(Key::What, What::Entry)) {
        if (fields_.has(Key::Guid) || fields_.has(Key::Number)) {
            return fail("the call of an entry has a `guid` or a `number`");
        }
    } else if (fields_.is(Key::What, What::Notification) && !fields_.has(Key::Guid)) {
        return fail("`guid` is missing for a notification");
    }
    const bool has_returned = fields_.is(Key::Ending, Ending::Returned);
    if (fields_.has(Key::Status) != has_returned || fields_.has(Key::Reason) == has_returned) {
        return fail("a call that returned needs `status`, and any other one `reason`, and none has both");
    }
    return !fields_.has(Key::StatusName) || has_returned || fail("`status_name` is there without `status`");
}

bool Stream::check_handler(const json::Document& line) {
    if (!check_run_fields(line, view_of(HANDLER))) {
        return false;
    }
    const bool is_by_guid = fields_.is(Key::How, How::Guid);
    if (fields_.has(Key::Guid) != is_by_guid) {
        return fail(is_by_guid ? "`guid` is missing for a handler" : "`guid` is there with another `how` than `guid`");
    }
    return !is_by_guid || !fields_.has(Key::Number) || fail("`number` is there with the `how` `guid`");
}

}  // namespace utef
