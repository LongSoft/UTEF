// SPDX-License-Identifier: BSD-2-Clause
// Looks for items in a finished tree, for the lines of other streams that point to them
#ifndef UTEF_FINDER_H
#define UTEF_FINDER_H

#include "tree.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace utef {

// What a change names its items by, apart from a place
struct Selector {
    enum class Form : unsigned char { File, Section, Volume, Region, Microcode };

    Form form = Form::File;
    Guid guid = {{}};             // Of a file, of the file around a section, or of a volume
    std::uint16_t number = 0;     // The type of a section, or the place of a region's name in its list
    std::uint64_t microcode = 0;

    bool operator<(const Selector& other) const noexcept;
};

class Finder {
public:
    // Items that a selector means, in the order of their paths: a part of members()
    struct Group {
        std::size_t at = 0;
        std::size_t count = 0;
    };

    // Takes a tree that finish() was successful for
    explicit Finder(std::shared_ptr<const Tree> tree);

    const Tree& tree() const noexcept { return *tree_; }
    const std::vector<ItemIndex>& members() const noexcept { return members_; }

    // The item that a finding, an outcome or a run points to: the one that fits exactly, or the smallest one around
    // that place. Always finds one if the first range lies in the image
    ItemIndex locate(const Pointing& wanted) const noexcept;
    // The items that a change means. They are only certain without is_unsure()
    Group select(const Selector& selector) const noexcept;
    // Whether the type of an item isn't known, and it could be a file, a section, a volume or a microcode. Then a
    // selector could mean other items than those that are found
    bool is_unsure() const noexcept { return is_unsure_; }

private:
    struct Entry {
        Selector selector;
        std::uint32_t order = 0;
        ItemIndex item = NO_ITEM;
    };
    struct Empty {
        std::uint64_t at = 0;  // In the data file, which has a stretch of its own for each `inner`
        ItemIndex space = NO_ITEM;
        std::uint32_t order = 0;
        ItemIndex item = NO_ITEM;
    };

    void number_items();
    void collect_empty_items();
    void collect_selectors();

    ItemIndex find_smallest(ItemIndex space, const Range& range) const noexcept;
    ItemIndex find_empty(ItemIndex space, std::uint64_t at) const noexcept;
    ItemIndex child_at(ItemIndex parent, std::uint64_t at) const noexcept;
    bool contains(ItemIndex index, const Range& range) const noexcept;
    ItemIndex go_down(ItemIndex from, const Range& range) const noexcept;

    std::shared_ptr<const Tree> tree_;
    std::vector<std::uint32_t> order_;  // The place of each item in the order of the paths
    std::vector<Empty> empty_;          // Items without a byte, sorted
    std::vector<Entry> entries_;        // Sorted. Those with the same selector are a group
    std::vector<ItemIndex> members_;    // The item of each entry
    bool is_unsure_ = false;
};

}  // namespace utef

#endif
