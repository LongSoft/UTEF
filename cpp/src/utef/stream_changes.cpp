// SPDX-License-Identifier: BSD-2-Clause
// The lines of a list of changes. Nothing is applied here, and no payload file is opened
#include "stream.h"

#include "bounds.h"

namespace utef {
namespace {

constexpr Rule CHANGE[] = {
    {Key::Kind, Form::Name, NEEDED, List::Kind},
    {Key::Do, Form::Name, NEEDED, List::Do},
    {Key::Item, Form::ChangeItem, NEEDED},
    {Key::Part, Form::Name, OPTIONAL, List::Part},
    {Key::Position, Form::Name, OPTIONAL, List::Position},
    {Key::File, Form::FileName, OPTIONAL},
    {Key::Sha256, Form::Sha256, OPTIONAL},
    {Key::Size, Form::FileSize, OPTIONAL},
    {Key::Bytes, Form::Bytes, OPTIONAL},
    {Key::Patches, Form::Patches, OPTIONAL}
};

// Only for an item of a change that isn't a place, and that passed the check
Selector selector_of(json::Value item) {
    Selector made;
    const json::Value guid = item.find(literal("guid"));
    const json::Value number = item.find(literal("number"));
    const json::Value volume = item.find(literal("volume"));
    const json::Value region = item.find(literal("region"));
    if (guid.exists()) {
        made.form = number.exists() ? Selector::Form::Section : Selector::Form::File;
        made.guid = guid_of(guid.text());
        made.number = number.exists() ? static_cast<std::uint16_t>(number.number()) : std::uint16_t(0);
    } else if (volume.exists()) {
        made.form = Selector::Form::Volume;
        made.guid = guid_of(volume.text());
    } else if (region.exists()) {
        made.form = Selector::Form::Region;
        made.number = static_cast<std::uint16_t>(find_name(names_of(List::SubtypeOfRegion), region.text()));
    } else {
        made.form = Selector::Form::Microcode;
        parse_address(item.find(literal("microcode")).text(), made.microcode);
    }
    return made;
}

}  // namespace

bool Stream::check_change(const json::Document& line) {
    if (!check_fields(line, view_of(CHANGE))) {
        return false;
    }
    const Do what = fields_.name<Do>(Key::Do);
    const bool has_payload = what == Do::Replace || what == Do::Insert;
    if (fields_.has(Key::Part) && what != Do::Replace) {
        return fail("`part` is only for `replace`");
    }
    if (fields_.has(Key::Position) != (what == Do::Insert)) {
        return fail(what == Do::Insert ? "`position` is missing" : "`position` is only for `insert`");
    }
    if (fields_.has(Key::Patches) != (what == Do::Patch)) {
        return fail(what == Do::Patch ? "`patches` is missing" : "`patches` is only for `patch`");
    }
    if (has_payload ? fields_.has(Key::File) == fields_.has(Key::Bytes)
                    : fields_.has(Key::File) || fields_.has(Key::Bytes)) {
        return fail(has_payload ? "the change needs either `file` or `bytes`"
                                : "`file` and `bytes` are only for `replace` and `insert`");
    }
    if ((fields_.has(Key::Sha256) || fields_.has(Key::Size)) && !fields_.has(Key::File)) {
        return fail("`sha256` and `size` are only for `file`");
    }
    if (fields_.has(Key::File) && !held_.has_folder) {
        return fail("the stream comes from a pipe, so `file` has no folder");
    }
    const json::Value item = fields_.value(Key::Item);
    if (what == Do::Patch && !check_patches(item)) {
        return false;
    }
    return !looks_ || check_fit(item, what == Do::Patch);
}

bool Stream::check_patches(json::Value item) {
    const json::Value type = item.find(literal("type"));
    if (type.exists() ? facts_of(type_of(type.text())).kind != ItemKind::Section
                      : !item.find(literal("number")).exists()) {
        return fail("a `patch` is only for a section, by its place or by GUID and number");
    }
    const json::Value patches = fields_.value(Key::Patches);
    patches_ += patches.number();
    for (json::Value patch = patches.first(); patch.exists(); patch = patch.next()) {
        const json::Value wanted = patch.find(literal("find"));
        find_size_ += wanted.exists() ? wanted.text().size() / 2 : 0;
    }
    if (patches_ > MAX_PATCHES_IN_STREAM) {
        return fail("the stream has more than 4096 patches");
    }
    return find_size_ <= MAX_FIND_SIZE_IN_STREAM || fail("the stream has more than 1048576 bytes in `find`");
}

bool Stream::check_fit(json::Value item, bool is_patch) {
    Found entry;
    entry.line = number_;
    if (item.find(literal("place")).exists()) {
        const ItemIndex found = held_.finder->tree().find_exactly(pointing_of(item));
        if (found == NO_ITEM) {
            return fail("no item fits the change");
        }
        entry.at = result_.items.size();
        entry.count = 1;
        result_.items.push_back(found);
        result_.found.push_back(entry);
        return true;
    }

    if (held_.finder->is_unsure()) {
        return fail("the tree has an item of a type that isn't known, which the change could mean too. Only a `place` "
                    "is certain there");
    }
    const Finder::Group group = held_.finder->select(selector_of(item));
    Which which;
    const json::Value given = item.find(literal("which"));
    if (given.exists()) {
        parse_which(given.text(), which);
    }
    entry.is_group = true;
    entry.at = group.at;
    entry.count = group.count;
    if (which.is_given && !which.is_all) {
        if (group.count != which.count) {
            why_ = std::to_string(group.count) + " items fit the change, and not " + std::to_string(which.count);
            return false;
        }
        entry.at += static_cast<std::size_t>(which.number) - 1;
        entry.count = 1;
    } else if (!group.count && (which.is_given || !is_patch)) {
        return fail("no item fits the change");
    } else if (group.count > 1 && !which.is_given && !is_patch) {
        why_ = std::to_string(group.count) + " items fit the change, and no `which` chooses one";
        return false;
    }
    result_.found.push_back(entry);
    return true;
}

}  // namespace utef
