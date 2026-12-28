// SPDX-License-Identifier: BSD-2-Clause
#include "finder.h"

#include <algorithm>
#include <tuple>
#include <utility>

namespace utef {

namespace {
const std::uint16_t FREEFORM_SECTION = 24;
}

bool Selector::operator<(const Selector& other) const noexcept {
    return std::tie(form, guid, number, microcode)
        < std::tie(other.form, other.guid, other.number, other.microcode);
}

Finder::Finder(std::shared_ptr<const Tree> tree) : tree_(std::move(tree)) {
    number_items();
    collect_empty_items();
    collect_selectors();
}

void Finder::number_items() {
    // An item comes behind the one around it, so two passes do without going down into the tree
    const std::size_t count = tree_->size();
    std::vector<std::uint32_t> sizes(count, 1);  // Of each item with all in it
    for (std::size_t i = count; i > 1; --i) {
        const ItemIndex item = static_cast<ItemIndex>(i - 1);
        sizes[(*tree_)[item].parent] += sizes[item];
    }
    order_.assign(count, 0);
    for (std::size_t i = 0; i < count; ++i) {
        std::uint32_t next = order_[i] + 1;
        for (const ItemIndex child : (*tree_)[static_cast<ItemIndex>(i)].children) {
            order_[child] = next;
            next += sizes[child];
        }
    }
}

void Finder::collect_empty_items() {
    for (std::size_t i = 0; i < tree_->size(); ++i) {
        const Item& item = (*tree_)[static_cast<ItemIndex>(i)];
        if (!item.extent()) {
            Empty empty;
            empty.space = item.space;
            empty.at = item.at;
            empty.order = order_[i];
            empty.item = static_cast<ItemIndex>(i);
            empty_.push_back(empty);
        }
    }
    std::sort(empty_.begin(), empty_.end(), [](const Empty& one, const Empty& other) {
        return std::tie(one.space, one.at, one.order) < std::tie(other.space, other.at, other.order);
    });
}

void Finder::collect_selectors() {
    // The nearest item above each one that is a file or could be one, as its type isn't known
    std::vector<ItemIndex> files(tree_->size(), NO_ITEM);
    for (std::size_t i = 0; i < tree_->size(); ++i) {
        const Item& item = (*tree_)[static_cast<ItemIndex>(i)];
        const ItemKind kind = facts_of(item.type).kind;
        if (item.parent != NO_ITEM) {
            const Type above = (*tree_)[item.parent].type;
            const bool can_be_file = above == UNKNOWN_TYPE || facts_of(above).kind == ItemKind::File;
            files[i] = can_be_file ? item.parent : files[item.parent];
        }
        const bool has_file = files[i] != NO_ITEM && (*tree_)[files[i]].type != UNKNOWN_TYPE;
        if (item.type == UNKNOWN_TYPE ? item.has_number || item.has_guid || item.has_microcode
                                      : kind == ItemKind::Section && files[i] != NO_ITEM && !has_file) {
            is_unsure_ = true;
        }
        Entry entry;
        entry.item = static_cast<ItemIndex>(i);
        entry.order = order_[i];
        const auto add = [this, &entry](Selector::Form form) {
            entry.selector.form = form;
            entries_.push_back(entry);
        };
        // A selector has only what its form names an item by, as an item can have more fields than those
        if (kind == ItemKind::File && item.has_guid) {
            entry.selector.guid = item.guid;
            add(Selector::Form::File);
        } else if (kind == ItemKind::Volume && item.has_guid) {
            entry.selector.guid = item.guid;
            add(Selector::Form::Volume);
        } else if (kind == ItemKind::Section && item.has_number) {
            entry.selector.number = item.number;
            if (item.number == FREEFORM_SECTION && item.has_guid) {  // By a GUID of its own
                entry.selector.guid = item.guid;
                add(Selector::Form::Section);
            }
            if (has_file && (*tree_)[files[i]].has_guid) {
                entry.selector.guid = (*tree_)[files[i]].guid;
                add(Selector::Form::Section);
            }
        } else if (item.type == Type::Region && item.knows_subtype) {
            const std::size_t region = find_name(names_of(List::SubtypeOfRegion), tree_->name(item.subtype_name));
            entry.selector.number = static_cast<std::uint16_t>(region);
            add(Selector::Form::Region);
        } else if (kind == ItemKind::Microcode && item.has_microcode) {
            entry.selector.microcode = item.microcode;
            add(Selector::Form::Microcode);
            const std::uint64_t family = item.microcode >> 8;
            if (item.type == Type::AmdMicrocode && family >> 48 == 0) {  // Else the long form has over 64 bits
                entry.selector.microcode = family << 16 | 0xf00 | (item.microcode & 0xff);
                add(Selector::Form::Microcode);
            }
        }
    }
    const auto is_before = [](const Entry& one, const Entry& other) {
        return std::tie(one.selector, one.order) < std::tie(other.selector, other.order);
    };
    std::sort(entries_.begin(), entries_.end(), is_before);
    // A section in a file with the same GUID fits twice, and counts once
    const auto is_same = [is_before](const Entry& one, const Entry& other) {
        return !is_before(one, other) && !is_before(other, one);
    };
    entries_.erase(std::unique(entries_.begin(), entries_.end(), is_same), entries_.end());
    for (const Entry& entry : entries_) {
        members_.push_back(entry.item);
    }
}

Finder::Group Finder::select(const Selector& selector) const noexcept {
    const auto first = std::lower_bound(entries_.begin(), entries_.end(), selector,
        [](const Entry& entry, const Selector& wanted) { return entry.selector < wanted; });
    const auto behind = std::upper_bound(first, entries_.end(), selector,
        [](const Selector& wanted, const Entry& entry) { return wanted < entry.selector; });
    Group group;
    group.at = static_cast<std::size_t>(first - entries_.begin());
    group.count = static_cast<std::size_t>(behind - first);
    return group;
}

ItemIndex Finder::locate(const Pointing& wanted) const noexcept {
    const ItemIndex exact = tree_->find_exactly(wanted);
    if (exact != NO_ITEM) {
        return exact;
    }
    // The `inner` that each range lies in, as far as the ranges before it name one. A place with more ranges than that
    // has no candidate, so the ranges behind them are dropped at once
    std::size_t last = 0;
    const std::size_t ranges = wanted.place.size();
    ItemIndex space = NO_ITEM, space_before = NO_ITEM;
    while (last + 1 < ranges) {
        const ItemIndex next = tree_->find_space(space, wanted.place[last]);
        if (next == NO_ITEM) {
            break;
        }
        space_before = space;
        space = next;
        ++last;
    }
    if (!ranges) {
        return 0;
    }
    ItemIndex found = find_smallest(space, wanted.place[last]);
    if (found == NO_ITEM && last) {
        // Without that range the place is that of the item with this `inner`, so there is a candidate now
        found = find_smallest(space_before, wanted.place[last - 1]);
    }
    return found == NO_ITEM ? 0 : found;
}

ItemIndex Finder::find_empty(ItemIndex space, std::uint64_t at) const noexcept {
    // The last one there. All are equally small, so the order of the paths decides
    const auto behind = std::upper_bound(empty_.begin(), empty_.end(), std::make_pair(space, at),
        [](const std::pair<ItemIndex, std::uint64_t>& wanted, const Empty& empty) {
            return wanted < std::make_pair(empty.space, empty.at);
        });
    if (behind == empty_.begin()) {
        return NO_ITEM;
    }
    const Empty& last = empty_[static_cast<std::size_t>(behind - empty_.begin()) - 1];
    return last.space == space && last.at == at ? last.item : NO_ITEM;
}

ItemIndex Finder::child_at(ItemIndex parent, std::uint64_t at) const noexcept {
    // The last one that begins at `at` or before it
    const std::vector<ItemIndex>& children = (*tree_)[parent].children;
    const auto behind = std::upper_bound(children.begin(), children.end(), at,
        [this](std::uint64_t wanted, ItemIndex child) { return wanted < (*tree_)[child].at; });
    return behind == children.begin() ? NO_ITEM : children[static_cast<std::size_t>(behind - children.begin()) - 1];
}

bool Finder::contains(ItemIndex index, const Range& range) const noexcept {
    const Item& item = (*tree_)[index];
    return range.at >= item.at && range.end() <= item.at + item.extent();
}

ItemIndex Finder::go_down(ItemIndex from, const Range& range) const noexcept {
    // Children lie in their parent and don't overlap, so whatever is around the range is one line of items, and the
    // last of them is the smallest. An item with an `inner` has its children in another space
    for (ItemIndex found = from;;) {
        const ItemIndex child = (*tree_)[found].has_inner ? NO_ITEM : child_at(found, range.at);
        if (child == NO_ITEM || !contains(child, range)) {
            return found;
        }
        found = child;
    }
}

ItemIndex Finder::find_smallest(ItemIndex space, const Range& range) const noexcept {
    // From here on with offsets in the data file, as the items have them
    const Range wanted((space == NO_ITEM ? 0 : (*tree_)[space].inner.at) + range.at, range.size);
    if (!wanted.size) {
        const ItemIndex empty = find_empty(space, wanted.at);
        if (empty != NO_ITEM) {
            return empty;
        }
    }
    ItemIndex found = NO_ITEM;  // The smallest one so far
    ItemIndex above = space;    // The one to look for smaller ones in
    if (space == NO_ITEM) {
        if (!contains(0, wanted)) {
            return NO_ITEM;
        }
        found = above = 0;
    }
    for (;;) {
        const ItemIndex child = child_at(above, wanted.at);
        if (child == NO_ITEM) {
            return found;
        }
        const Item& item = (*tree_)[child];
        if (!wanted.size && item.at == wanted.at && item.row) {
            // An empty range between two items belongs to both. That can happen once on the way down: below the first
            // one are only items that end there, and below the second one only items that begin there
            const ItemIndex before = (*tree_)[item.parent].children[static_cast<std::size_t>(item.row) - 1];
            if (contains(before, wanted)) {
                const ItemIndex one = go_down(before, wanted);
                const ItemIndex other = go_down(child, wanted);
                // The second one comes later in the order of the paths, so it is taken if both are equally small
                return (*tree_)[one].extent() < (*tree_)[other].extent() ? one : other;
            }
        }
        if (!contains(child, wanted)) {
            return found;
        }
        if (item.has_inner) {
            return child;
        }
        found = above = child;
    }
}

}  // namespace utef
