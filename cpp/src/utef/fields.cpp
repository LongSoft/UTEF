// SPDX-License-Identifier: BSD-2-Clause
#include "fields.h"

#include "bounds.h"

namespace utef {
namespace {

constexpr Rule FILE_ID[] = {{Key::Sha256, Form::Sha256, NEEDED}, {Key::Size, Form::FileSize, NEEDED}};
constexpr Rule LIST_ID[] = {{Key::Form, Form::Name, NEEDED, List::ListForm}, {Key::Sha256, Form::Sha256, OPTIONAL}};
constexpr Rule COVERAGE[] = {
    {Key::Amount, Form::Name, NEEDED, List::Amount},
    {Key::By, Form::Name, NEEDED, List::By},
    {Key::Result, Form::Name, NEEDED, List::Verdict}
};
constexpr Rule RANGE[] = {{Key::At, Form::Number, NEEDED}, {Key::Size, Form::Number, NEEDED}};
constexpr Rule POINTING[] = {
    {Key::Place, Form::Ranges, NEEDED},
    {Key::Type, Form::OpenName, NEEDED, List::Type},
    {Key::Guid, Form::Guid, OPTIONAL},
    {Key::Path, Form::Path, OPTIONAL}
};
// A change is only for an item whose type is known
constexpr Rule POINTING_OF_CHANGE[] = {
    {Key::Place, Form::Ranges, NEEDED},
    {Key::Type, Form::Name, NEEDED, List::Type},
    {Key::Guid, Form::Guid, OPTIONAL},
    {Key::Path, Form::Path, OPTIONAL}
};
constexpr Rule ABOUT[] = {{Key::Item, Form::Pointing, OPTIONAL}, {Key::Text, Form::Text, OPTIONAL}};
constexpr Rule PATCH[] = {
    {Key::Write, Form::Digits, NEEDED}, {Key::Find, Form::Digits, OPTIONAL}, {Key::Offset, Form::Number, OPTIONAL}
};

// The `item` of a change if it isn't a place
constexpr Rule BY_GUID[] = {
    {Key::Guid, Form::Guid, NEEDED}, {Key::Number, Form::Byte, OPTIONAL}, {Key::Which, Form::Which, OPTIONAL}
};
constexpr Rule BY_VOLUME[] = {{Key::Volume, Form::Guid, NEEDED}, {Key::Which, Form::Which, OPTIONAL}};
constexpr Rule BY_REGION[] = {
    {Key::Region, Form::Name, NEEDED, List::SubtypeOfRegion}, {Key::Which, Form::Which, OPTIONAL}
};
constexpr Rule BY_MICROCODE[] = {{Key::Microcode, Form::Address, NEEDED}, {Key::Which, Form::Which, OPTIONAL}};

// Fields that no reader may skip: where they are not listed, they refuse the stream
bool is_structural(Key key) noexcept {
    return key == Key::Data || key == Key::List || key == Key::Plan || key == Key::Line || key == Key::NewImage
        || key == Key::Image || key == Key::Module || key == Key::Continues || key == Key::Alignment;
}

bool is_own(View<char> key) noexcept { return key.size() >= 2 && key[0] == 'x' && key[1] == '-'; }

}  // namespace

std::string name_of(Key key) { return "`" + string_of(names_of(List::Key)[static_cast<std::size_t>(key)]) + "`"; }

bool FieldChecker::fail(const std::string& why) {
    why_ = why;
    return false;
}

bool FieldChecker::other_form(const Rule& rule, const char* form) {
    return fail(name_of(rule.key) + " has to be " + form);
}

bool FieldChecker::check_line(const json::Document& document, View<Rule> rules, Fields& fields, std::string& why) {
    document_ = &document;
    const bool is_good = check(document.root(), rules, true, fields);
    why = is_good ? why : why_;
    return is_good;
}

bool FieldChecker::check(json::Value object, View<Rule> rules, bool is_line, Fields& fields) {
    fields = Fields();
    fields.document_ = document_;
    for (json::Value value = object.first(); value.exists(); value = value.next()) {
        const std::size_t found = find_name(names_of(List::Key), value.key());
        const Rule* rule = nullptr;
        for (const Rule& one : rules) {
            if (static_cast<std::size_t>(one.key) == found) {
                rule = &one;
                break;
            }
        }
        if (rule) {
            Fields::Slot& slot = fields.slots_[found];
            slot.place = value.place();
            if (!check_field(value, *rule, slot)) {
                return false;
            }
        } else if (is_own(value.key())) {
            continue;
        } else if (is_strict_) {
            return fail("the field \"" + shown(value.key()) + "\" is not known here");
        } else if (is_line && found != NO_NAME && is_structural(static_cast<Key>(found))) {
            return fail(name_of(static_cast<Key>(found)) + " can't be in this line");
        }
    }
    for (const Rule& rule : rules) {
        if (rule.is_needed && !fields.has(rule.key)) {
            return fail(name_of(rule.key) + " is missing");
        }
    }
    return true;
}

bool FieldChecker::check_field(json::Value value, const Rule& rule, Fields::Slot& slot) {
    switch (rule.form) {
    case Form::Number:
    case Form::Count:
    case Form::Byte:
    case Form::HobNumber:
    case Form::FileSize:
        return check_number(value, rule);
    case Form::Boolean:
        return value.is(json::Type::True) || value.is(json::Type::False) || other_form(rule, "`true` or `false`");
    case Form::True:
        return value.is(json::Type::True) || other_form(rule, "`true`");
    case Form::Text:
    case Form::Name:
    case Form::OpenName:
    case Form::AnyName:
    case Form::MessageCode:
    case Form::Guid:
    case Form::Sha256:
    case Form::Address:
    case Form::Bytes:
    case Form::BytesOrNone:
    case Form::Digits:
    case Form::Which:
    case Form::Path:
    case Form::FileName:
        return check_string(value, rule, slot);
    case Form::FileId:
    case Form::ListId:
    case Form::Coverage:
    case Form::Range:
    case Form::Pointing:
    case Form::About:
    case Form::ChangeItem:
        return value.is(json::Type::Object) ? check_nested(value, rule) : other_form(rule, "an object");
    case Form::Ranges:
        return check_list(value, rule, Form::Range, rule.key == Key::Place ? MAX_RANGES : MAX_NUMBER);
    case Form::OneOrTwoRanges:
        return check_list(value, rule, Form::Range, 2);
    case Form::Pointings:
        return check_list(value, rule, Form::Pointing, MAX_NUMBER);
    case Form::Abouts:
        return check_list(value, rule, Form::About, MAX_NUMBER);
    case Form::Patches:
        return check_list(value, rule, Form::Patches, MAX_PATCHES);
    case Form::Refused:
        break;
    }
    return fail(name_of(rule.key) + " can't be in this line");
}

bool FieldChecker::check_number(json::Value value, const Rule& rule) {
    if (!value.is(json::Type::Number)) {
        return other_form(rule, "a number");
    }
    const std::uint64_t number = value.number();
    if (rule.form == Form::Count && !number) {
        return other_form(rule, "at least 1");
    }
    if (rule.form == Form::Byte && number > 255) {
        return other_form(rule, "at most 255");
    }
    if (rule.form == Form::HobNumber && number > 65535) {
        return other_form(rule, "at most 65535");
    }
    return rule.form != Form::FileSize || number <= MAX_FILE_SIZE || other_form(rule, "at most 4294967296");
}

bool FieldChecker::check_string(json::Value value, const Rule& rule, Fields::Slot& slot) {
    if (!value.is(json::Type::String)) {
        return other_form(rule, "a string");
    }
    const View<char> text = value.text();
    Guid guid = {{}};
    Hash hash = {{}};
    Which which;
    std::uint64_t number = 0;
    switch (rule.form) {
    case Form::Text:
        return is_text(text) || other_form(rule, "a text of 1 to 65536 characters");
    case Form::Name:
    case Form::OpenName: {
        const std::size_t found = find_name(names_of(rule.names), text);
        if (found == NO_NAME && rule.form == Form::Name) {
            return fail(name_of(rule.key) + " has the value \"" + shown(text) + "\", which isn't known");
        }
        slot.name = found == NO_NAME ? NOT_IN_LIST : static_cast<std::uint16_t>(found);
        return found != NO_NAME || is_fixed_name(text) || other_form(rule, "a fixed name");
    }
    case Form::AnyName:
        return is_fixed_name(text) || other_form(rule, "a fixed name");
    case Form::MessageCode:
        return is_message_code(text) || other_form(rule, "a code such as VOL-012");
    case Form::Guid:
        return parse_guid(text, guid) || other_form(rule, "a GUID in capitals");
    case Form::Sha256:
        return parse_sha256(text, hash) || other_form(rule, "64 lower-case hex digits");
    case Form::Address:
        return parse_address(text, number) || other_form(rule, "0x and lower-case hex digits without leading zeros");
    case Form::Bytes:
        return (is_hex(text, false) && !text.empty()) || other_form(rule, "bytes in lower-case hex digits");
    case Form::BytesOrNone:
        return is_hex(text, false) || other_form(rule, "bytes in lower-case hex digits");
    case Form::Digits:
        return (is_hex(text, true) && !text.empty()) || other_form(rule, "bytes in lower-case hex digits and dots");
    case Form::Which:
        return parse_which(text, which) || other_form(rule, "`all`, or two numbers such as 2/3");
    case Form::Path:
        return parse_path(text, rows_) || other_form(rule, "1 to 128 rows such as 0.0.1");
    case Form::FileName: {
        const View<char> fault = fault_of_file_name(text);
        return fault.empty() || fail(name_of(rule.key) + " " + string_of(fault));
    }
    default:
        return fail("a rule has a form that is no string");
    }
}

bool FieldChecker::check_nested(json::Value value, const Rule& rule) {
    Fields fields;
    switch (rule.form) {
    case Form::FileId:
        return check(value, view_of(FILE_ID), false, fields);
    case Form::ListId:
        return check(value, view_of(LIST_ID), false, fields);
    case Form::Coverage:
        return check(value, view_of(COVERAGE), false, fields);
    case Form::Range:
        return check(value, view_of(RANGE), false, fields);
    case Form::Pointing:
        return check_pointing(value);
    case Form::About:
        return check(value, view_of(ABOUT), false, fields)
            && (fields.has(Key::Item) || fields.has(Key::Text)
                || fail(name_of(rule.key) + " has an object with neither `item` nor `text`"));
    case Form::ChangeItem:
        return check_change_item(value);
    case Form::Patches:
        return check_patch(value);
    default:
        return fail("a rule has a form that is no object");
    }
}

bool FieldChecker::check_list(json::Value value, const Rule& rule, Form form, std::uint64_t most) {
    if (!value.is(json::Type::Array) || !value.number()) {
        return other_form(rule, "a list that isn't empty");
    }
    if (value.number() > most) {
        return fail(name_of(rule.key) + " has more than " + std::to_string(most) + " entries");
    }
    const Rule each(rule.key, form, NEEDED);
    for (json::Value one = value.first(); one.exists(); one = one.next()) {
        if (!one.is(json::Type::Object)) {
            return other_form(rule, "a list of objects");
        }
        if (!check_nested(one, each)) {
            return false;
        }
    }
    return true;
}

bool FieldChecker::check_pointing(json::Value value) {
    Fields fields;
    if (!check(value, is_strict_ ? view_of(POINTING_OF_CHANGE) : view_of(POINTING), false, fields)) {
        return false;
    }
    has_pointed_ = true;
    return !has_image_ || range_of(fields.value(Key::Place).first()).end() <= image_size_
        || fail("a place lies behind the image");
}

bool FieldChecker::check_change_item(json::Value value) {
    // One field shows which of the forms it is, and check() refuses those of the other forms in a stream of changes
    if (value.find(literal("place")).exists() || value.find(literal("type")).exists()) {
        return check_pointing(value);
    }
    Fields fields;
    if (value.find(literal("guid")).exists()) {
        return check(value, view_of(BY_GUID), false, fields);
    }
    if (value.find(literal("volume")).exists()) {
        return check(value, view_of(BY_VOLUME), false, fields);
    }
    if (value.find(literal("region")).exists()) {
        return check(value, view_of(BY_REGION), false, fields)
            && (!(fields.text(Key::Region) == literal("unknown")) || fail("`region` can't be `unknown` in a change"));
    }
    if (value.find(literal("microcode")).exists()) {
        return check(value, view_of(BY_MICROCODE), false, fields);
    }
    return fail("`item` has none of the forms that name an item in a change");
}

bool FieldChecker::check_patch(json::Value value) {
    Fields fields;
    if (!check(value, view_of(PATCH), false, fields)) {
        return false;
    }
    if (fields.has(Key::Find) == fields.has(Key::Offset)) {
        return fail("a patch needs either `find` or `offset`");
    }
    return !fields.has(Key::Find) || fields.text(Key::Find).size() / 2 <= MAX_FIND_SIZE
        || fail("`find` is longer than 4096 bytes");
}

Range range_of(json::Value value) noexcept {
    return Range(value.find(literal("at")).number(), value.find(literal("size")).number());
}

std::vector<Range> ranges_of(json::Value value) {
    std::vector<Range> ranges;
    for (json::Value one = value.first(); one.exists(); one = one.next()) {
        ranges.push_back(range_of(one));
    }
    return ranges;
}

Pointing pointing_of(json::Value value) {
    Pointing made;
    made.place = ranges_of(value.find(literal("place")));
    made.type = string_of(value.find(literal("type")).text());
    const json::Value guid = value.find(literal("guid"));
    made.has_guid = guid.exists();
    if (made.has_guid) {
        made.guid = guid_of(guid.text());
    }
    return made;
}

FileId file_id_of(json::Value value) noexcept {
    FileId made;
    parse_sha256(value.find(literal("sha256")).text(), made.sha256);
    made.size = value.find(literal("size")).number();
    return made;
}

Guid guid_of(View<char> text) noexcept {
    Guid guid = {{}};
    parse_guid(text, guid);
    return guid;
}

}  // namespace utef
