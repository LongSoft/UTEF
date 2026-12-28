// SPDX-License-Identifier: BSD-2-Clause
#include "tree.h"

#include "bounds.h"

namespace utef {
namespace {

bool fail(std::string& why, const char* text) {
    why = text;
    return false;
}

}  // namespace

bool Tree::Place::operator<(const Place& other) const noexcept {
    return space != other.space ? space < other.space : at != other.at ? at < other.at
        : size != other.size ? size < other.size : type < other.type;
}

NameNumber NamesOfTree::add(View<char> name) {
    const NameNumber found = find(name);
    if (found || name.empty()) {
        return found;
    }
    const NameNumber number = static_cast<NameNumber>(names_.size());
    names_.push_back(string_of(name));
    numbers_.insert(std::make_pair(view_of(names_[number]), number));
    return number;
}

NameNumber NamesOfTree::find(View<char> name) const noexcept {
    const std::map<View<char>, NameNumber, Order>::const_iterator found = numbers_.find(name);
    return found == numbers_.end() ? 0 : found->second;
}

void Tree::take_names(const NewItem& added, Item& item) {
    item.type = type_of(added.type);
    item.type_name = names_.add(added.type);
    item.subtype_name = names_.add(added.subtype);
    item.packing_name = names_.add(added.packing);
    item.knows_subtype = find_name(names_of(facts_of(item.type).subtypes), added.subtype) != NO_NAME;
    item.knows_packing = find_name(names_of(List::Packing), added.packing) != NO_NAME;
}

Range Tree::last_range(ItemIndex index) const noexcept {
    const Item& item = items_[index];
    const std::uint64_t begin = item.space == NO_ITEM ? 0 : items_[item.space].inner.at;
    return Range(item.at - begin, item.extent());
}

bool Tree::add(const NewItem& added, std::string& why) {
    if (items_.size() >= NO_ITEM) {
        return fail(why, "there are too many items");
    }
    Item item = added.item;
    take_names(added, item);
    const ItemIndex self = static_cast<ItemIndex>(items_.size());
    if (items_.empty()) {
        if (!check_root(item, added, why)) {
            return false;
        }
    } else {
        item.parent = find_parent(added.path);
        if (item.parent == NO_ITEM) {
            return fail(why, "the item comes before the one around it, or is a second root");
        }
        const Item& parent = items_[item.parent];
        item.row = added.path[added.path.size() - 1];
        if (item.row != parent.children.size()) {
            return fail(why, item.row < parent.children.size() ? "the item comes twice"
                                                               : "a row before that of the item is left out");
        }
        item.space = parent.has_inner ? item.parent : parent.space;
        if (!fits_into_parent(item, why)) {
            return false;
        }
        if (!has_its_place(item, added.place)) {
            return fail(why, "`place` isn't that of the bytes of the item");
        }
        if (!has_its_image_ranges(item, added.image_ranges, why)) {
            return false;
        }
    }

    if (item.has_inner) {
        if (item.inner.at != end_of_data_) {
            return fail(why, "`inner` doesn't begin where the data before it ends");
        }
        end_of_data_ = item.inner.end();
        if (end_of_data_ > MAX_FILE_SIZE) {
            return fail(why, "`inner` ends behind 4294967296 bytes");
        }
    }
    if ((item.is_joined() || item.is_rest) && item.space != NO_ITEM) {
        return fail(why, "an item in two parts lies in unpacked or joined data");
    }
    if (item.is_rest) {
        if (item.header || item.tail || item.alignment || item.has_inner || item.is_packed()) {
            return fail(why, "an item with `continues` has more than a body");
        }
        Continued continued;
        continued.rest = self;
        continued.item = added.continues;
        continued_.push_back(continued);
    }

    const Range last(item.at - (item.space == NO_ITEM ? 0 : items_[item.space].inner.at), item.extent());
    const Place place(item.space, last, item.type_name);
    if (!by_place_.insert(std::make_pair(place, self)).second) {
        return fail(why, "another item has the same place and type");
    }
    if (item.has_inner && !spaces_.insert(std::make_pair(Place(item.space, last, 0), self)).second) {
        return fail(why, "another item with an `inner` has the same place");
    }
    items_.push_back(item);
    if (item.parent != NO_ITEM) {
        items_[item.parent].children.push_back(self);
    }
    return true;
}

bool Tree::check_root(const Item& item, const NewItem& added, std::string& why) const {
    if (added.path.size() != 1 || added.path[0] != 0) {
        return fail(why, "the first item isn't the root");
    }
    if (item.at || item.extent() != image_.size || added.place.size() != 1
        || !(added.place[0] == Range(0, image_.size))) {
        return fail(why, "the root doesn't cover the whole image");
    }
    if (item.is_packed() || item.has_inner || item.alignment || item.is_rest || !added.image_ranges.empty()) {
        return fail(why, "the root has a field that only other items can have");
    }
    return true;
}

ItemIndex Tree::find_parent(const std::vector<std::uint64_t>& path) const noexcept {
    if (path.size() < 2 || path[0] != 0) {
        return NO_ITEM;
    }
    ItemIndex found = 0;
    for (std::size_t depth = 1; depth + 1 < path.size(); ++depth) {
        const std::vector<ItemIndex>& children = items_[found].children;
        if (path[depth] >= children.size()) {
            return NO_ITEM;
        }
        found = children[static_cast<std::size_t>(path[depth])];
    }
    return found;
}

bool Tree::fits_into_parent(const Item& item, std::string& why) const {
    const Item& parent = items_[item.parent];
    if (parent.is_rest) {
        return fail(why, "the item around it has `continues`, and can't have items");
    }
    const Range space = parent.has_inner ? parent.inner : Range(parent.at + parent.header, parent.body);
    const std::uint64_t end = item.at + item.extent() + item.alignment;
    if (item.at < space.at || end > space.end()) {
        return fail(why, "the item doesn't lie in the one around it");
    }
    if (!parent.children.empty()) {
        const Item& before = items_[parent.children[parent.children.size() - 1]];
        if (item.at <= before.at || item.at < before.at + before.extent() + before.alignment) {
            return fail(why, "the item begins before the end of the one before it");
        }
    }
    return true;
}

bool Tree::has_its_place(const Item& item, const std::vector<Range>& place) const noexcept {
    // From the last range to the first, up through the items with an `inner`
    ItemIndex space = item.space;
    std::uint64_t at = item.at;
    std::uint64_t size = item.extent();
    for (std::size_t left = place.size(); left; --left) {
        const std::uint64_t begin = space == NO_ITEM ? 0 : items_[space].inner.at;
        if (!(place[left - 1] == Range(at - begin, size))) {
            return false;
        }
        if (space == NO_ITEM) {
            return left == 1;
        }
        at = items_[space].at;
        size = items_[space].extent();
        space = items_[space].space;
    }
    return false;
}

bool Tree::has_its_image_ranges(const Item& item, const std::vector<Range>& ranges, std::string& why) const {
    const bool is_in_joined = item.space != NO_ITEM && items_[item.space].is_joined();
    if (is_in_joined == ranges.empty()) {
        return fail(why, is_in_joined ? "`image_ranges` is missing for an item in joined data"
                                      : "`image_ranges` is only for items in joined data");
    }
    for (std::size_t i = 0; i < ranges.size(); ++i) {
        if (ranges[i].end() > image_.size) {
            return fail(why, "a range of `image_ranges` lies behind the image");
        }
        if (i && (ranges[i].at <= ranges[i - 1].at || ranges[i].at < ranges[i - 1].end())) {
            return fail(why, "`image_ranges` isn't in the order of the image");
        }
    }
    return true;
}

bool Tree::finish(std::string& why) {
    for (const Continued& continued : continued_) {
        const ItemIndex index = find_exactly(continued.item);
        if (index == NO_ITEM || !items_[index].is_joined()) {
            return fail(why, "no item with joined data fits a `continues`");
        }
        const Item& rest = items_[continued.rest];
        Item& item = items_[index];
        if (item.type_name != rest.type_name) {
            return fail(why, "an item with `continues` has another type than the item that it continues");
        }
        if (item.rest != NO_ITEM) {
            return fail(why, "an item is continued twice");
        }
        if (item.inner.size != item.extent() + rest.body) {
            return fail(why, "the size of joined data isn't that of its two parts");
        }
        item.rest = continued.rest;
    }
    for (const Item& item : items_) {
        if (item.is_joined() && item.rest == NO_ITEM) {
            return fail(why, "an item with joined data is not continued anywhere");
        }
    }
    return true;
}

ItemIndex Tree::find_space(ItemIndex space, const Range& range) const noexcept {
    const std::map<Place, ItemIndex>::const_iterator found = spaces_.find(Place(space, range, 0));
    return found == spaces_.end() ? NO_ITEM : found->second;
}

ItemIndex Tree::find_exactly(const Pointing& wanted) const noexcept {
    ItemIndex space = NO_ITEM;
    for (std::size_t i = 0; i + 1 < wanted.place.size(); ++i) {
        space = find_space(space, wanted.place[i]);
        if (space == NO_ITEM) {
            return NO_ITEM;
        }
    }
    const NameNumber type = names_.find(view_of(wanted.type));
    if (wanted.place.empty() || !type) {
        return NO_ITEM;
    }
    const Place place(space, wanted.place[wanted.place.size() - 1], type);
    const std::map<Place, ItemIndex>::const_iterator found = by_place_.find(place);
    if (found == by_place_.end()) {
        return NO_ITEM;
    }
    const Item& item = items_[found->second];
    return !wanted.has_guid || (item.has_guid && item.guid == wanted.guid) ? found->second : NO_ITEM;
}

std::string Tree::path_of(ItemIndex index) const {
    std::vector<std::uint64_t> rows;
    for (ItemIndex item = index; item != NO_ITEM; item = items_[item].parent) {
        rows.push_back(items_[item].row);
    }
    std::string path;
    for (std::size_t left = rows.size(); left; --left) {
        path += (path.empty() ? "" : ".") + std::to_string(rows[left - 1]);
    }
    return path;
}

}  // namespace utef
