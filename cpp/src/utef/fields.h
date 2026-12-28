// SPDX-License-Identifier: BSD-2-Clause
// Checks the fields of an object against a table: which it may have, which it has to have, and the form of each
#ifndef UTEF_FIELDS_H
#define UTEF_FIELDS_H

#include "json.h"
#include "names.h"
#include "tree.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace utef {

enum class Form : unsigned char {
    Number,       // From 0 to 2^53 - 1
    Count,        // From 1 on
    Byte,         // To 255
    HobNumber,    // To 65535
    Boolean,
    True,         // Only `true`
    Text,
    Name,         // One of a list of fixed names
    OpenName,     // Any fixed name, as later ones can come. One that isn't in the list is none that a rule names
    AnyName,      // Any fixed name, without a list
    MessageCode,
    Guid,
    Sha256,
    Address,
    Bytes,
    BytesOrNone,
    Digits,       // Hex digits and dots
    Which,        // `all`, or such as 2/3
    Path,
    FileName,
    FileSize,     // To 4 GiB
    FileId,       // {"sha256","size"}
    ListId,       // {"form","sha256"}
    Coverage,     // {"amount","by","result"}
    Range,        // {"at","size"}
    Ranges,
    OneOrTwoRanges,
    Pointing,     // {"place","type","guid","path"}
    Pointings,
    About,        // {"item","text"}, or one of the two
    Abouts,
    ChangeItem,   // One of the six forms that the `item` of a change can have
    Patches,      // {"find","write"} or {"offset","write"}
    Refused       // A name that drafts of the format had here
};

struct Rule {
    Key key;
    Form form;
    bool is_needed;
    List names;  // For Name and OpenName

    constexpr Rule(Key of, Form with, bool needed, List list = List::Key) noexcept
        : key(of), form(with), is_needed(needed), names(list) {}
};

const bool NEEDED = true;
const bool OPTIONAL = false;

// The fields of an object that passed the check. It refers to the document, and holds as long as its line
class Fields {
public:
    Fields() noexcept { slots_.fill(Slot()); }

    bool has(Key key) const noexcept { return slot(key).place != 0; }
    // Only for a field that is there
    json::Value value(Key key) const noexcept { return document_->at(slot(key).place); }
    std::uint64_t number(Key key) const noexcept { return value(key).number(); }
    View<char> text(Key key) const noexcept { return value(key).text(); }
    // For Form::Name and Form::OpenName, with the enum that belongs to the list. An open name that isn't in it has
    // NOT_IN_LIST, which is none of the enum
    template <class Names>
    Names name(Key key) const noexcept { return static_cast<Names>(slot(key).name); }
    // Whether a field is there and has this name
    template <class Names>
    bool is(Key key, Names wanted) const noexcept { return has(key) && name<Names>(key) == wanted; }

private:
    friend class FieldChecker;
    struct Slot {
        std::uint32_t place = 0;  // In the document, where only the line itself has 0
        std::uint16_t name = 0;   // In its list, or NOT_IN_LIST
    };
    const Slot& slot(Key key) const noexcept { return slots_[static_cast<std::size_t>(key)]; }

    const json::Document* document_ = nullptr;
    std::array<Slot, KEY_COUNT> slots_;
};

class FieldChecker {
public:
    // In `changes` a field or a type that isn't known refuses the stream. Elsewhere such a field is skipped
    void set_strict(bool is_strict) noexcept { is_strict_ = is_strict; }
    // From now on the first range of a place has to lie in an image of this size
    void set_image_size(std::uint64_t size) noexcept {
        has_image_ = true;
        image_size_ = size;
    }

    // Checks a line with all that is in it. Says in `why` what is wrong
    bool check_line(const json::Document& document, View<Rule> rules, Fields& fields, std::string& why);
    bool check_line(const json::Document&& document, View<Rule> rules, Fields& fields, std::string& why) = delete;

    // Whether anything so far points to an item by its place
    bool has_pointed() const noexcept { return has_pointed_; }

private:
    bool check(json::Value object, View<Rule> rules, bool is_line, Fields& fields);
    bool check_field(json::Value value, const Rule& rule, Fields::Slot& slot);
    bool check_string(json::Value value, const Rule& rule, Fields::Slot& slot);
    bool check_number(json::Value value, const Rule& rule);
    bool check_nested(json::Value value, const Rule& rule);
    bool check_list(json::Value value, const Rule& rule, Form form, std::uint64_t most);
    bool check_pointing(json::Value value);
    bool check_change_item(json::Value value);
    bool check_patch(json::Value value);
    bool other_form(const Rule& rule, const char* form);
    bool fail(const std::string& why);

    const json::Document* document_ = nullptr;
    std::string why_;
    std::vector<std::uint64_t> rows_;  // Of the last path, kept for its memory
    bool is_strict_ = false;
    bool has_image_ = false;
    bool has_pointed_ = false;
    std::uint64_t image_size_ = 0;
};

// The name of a field in backquotes, for messages
std::string name_of(Key key);

// The values of fields that passed the check
Range range_of(json::Value value) noexcept;
std::vector<Range> ranges_of(json::Value value);
Pointing pointing_of(json::Value value);
FileId file_id_of(json::Value value) noexcept;
Guid guid_of(View<char> text) noexcept;

}  // namespace utef

#endif
