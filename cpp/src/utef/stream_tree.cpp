// SPDX-License-Identifier: BSD-2-Clause
// The lines of a tree. What the fields of an item have to say together with those of other items is in tree.cpp
#include "stream.h"

namespace utef {
namespace {

constexpr Rule ITEM[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Path, Form::Path, NEEDED},
    {Key::Place, Form::Ranges, NEEDED},
    {Key::Type, Form::OpenName, NEEDED, List::Type},
    {Key::Subtype, Form::AnyName, OPTIONAL},
    {Key::Number, Form::Byte, OPTIONAL},
    {Key::Guid, Form::Guid, OPTIONAL},
    {Key::Name, Form::Text, OPTIONAL},
    {Key::Text, Form::Text, OPTIONAL},
    {Key::At, Form::Number, NEEDED},
    {Key::Header, Form::Number, NEEDED},
    {Key::Body, Form::Number, NEEDED},
    {Key::Tail, Form::Count, OPTIONAL},
    {Key::Alignment, Form::Count, OPTIONAL},
    {Key::Packing, Form::OpenName, OPTIONAL, List::Packing},
    {Key::Inner, Form::Range, OPTIONAL},
    {Key::ImageRanges, Form::OneOrTwoRanges, OPTIONAL},
    {Key::Continues, Form::Pointing, OPTIONAL},
    {Key::Address, Form::Address, OPTIONAL},
    {Key::Microcode, Form::Address, OPTIONAL},
    {Key::Coverage, Form::Coverage, OPTIONAL},
    {Key::Info, Form::Text, OPTIONAL}
};

}  // namespace

bool Stream::check_fields_of_item() {
    const TypeFacts facts = facts_of(fields_.name<Type>(Key::Type));
    // Of all other types only the forms count, so that every reader says the same, whatever types it knows
    if (facts.is_first) {
        if (facts.has_subtype && !fields_.has(Key::Subtype)) {
            return fail("`subtype` is missing");
        }
        if (fields_.has(Key::Number) != facts.has_number) {
            return fail(facts.has_number ? "`number` is missing" : "`number` is there for a type that has none");
        }
        if (fields_.has(Key::Microcode) != facts.has_microcode) {
            return fail(facts.has_microcode ? "`microcode` is missing"
                                            : "`microcode` is there for a type that has none");
        }
        if (fields_.has(Key::Guid) && !facts.has_guid) {
            return fail("`guid` is there for a type that has none");
        }
    }
    return !fields_.has(Key::Guid) || !fields_.has(Key::Name) || fail("`name` is there together with `guid`");
}

bool Stream::check_item(const json::Document& line) {
    if (!has_image_) {
        return fail("the tree names no image");
    }
    if (!check_fields(line, view_of(ITEM)) || !check_fields_of_item()) {
        return false;
    }
    NewItem added;
    Item& item = added.item;
    const auto text_or_none = [this](Key key) { return fields_.has(key) ? fields_.text(key) : View<char>(); };
    added.type = fields_.text(Key::Type);
    added.subtype = text_or_none(Key::Subtype);
    added.packing = text_or_none(Key::Packing);
    const auto number_or_0 = [this](Key key) { return fields_.has(key) ? fields_.number(key) : 0; };
    item.has_number = fields_.has(Key::Number);
    item.number = static_cast<std::uint8_t>(number_or_0(Key::Number));
    item.at = fields_.number(Key::At);
    item.header = fields_.number(Key::Header);
    item.body = fields_.number(Key::Body);
    item.tail = number_or_0(Key::Tail);
    item.alignment = number_or_0(Key::Alignment);
    item.has_guid = fields_.has(Key::Guid);
    if (item.has_guid) {
        item.guid = guid_of(fields_.text(Key::Guid));
    }
    item.has_microcode = fields_.has(Key::Microcode);
    if (item.has_microcode) {
        parse_address(fields_.text(Key::Microcode), item.microcode);
    }
    item.has_inner = fields_.has(Key::Inner);
    if (item.has_inner) {
        item.inner = range_of(fields_.value(Key::Inner));
    }
    item.is_rest = fields_.has(Key::Continues);
    if (item.is_rest) {
        added.continues = pointing_of(fields_.value(Key::Continues));
    }
    if (fields_.has(Key::ImageRanges)) {
        added.image_ranges = ranges_of(fields_.value(Key::ImageRanges));
    }
    parse_path(fields_.text(Key::Path), added.path);
    added.place = ranges_of(fields_.value(Key::Place));
    return tree_->add(added, why_);
}

bool Stream::check_end_of_tree() {
    if (!has_problem_) {
        if (!tree_->size()) {
            return fail("the tree has no items, and no `problem` says why");
        }
        if (!tree_->finish(why_)) {
            return false;
        }
    }
    if (!has_data_) {
        return true;
    }
    if (data_.size != tree_->size_of_data()) {
        return fail("the data file has another size than the image and the data of all `inner`");
    }
    // Last, as this can take long, and only a stream that is right up to here is worth it
    return check_data_file(held_.data_name, data_, image_, why_);
}

}  // namespace utef
