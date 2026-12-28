// SPDX-License-Identifier: BSD-2-Clause
// The items of an image. A tree takes one item after the other and checks each against those before it, so whatever
// is in a finished tree fits together.
#ifndef UTEF_TREE_H
#define UTEF_TREE_H

#include "forms.h"
#include "names.h"
#include "sha256.h"

#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace utef {

struct Range {
    std::uint64_t at = 0;
    std::uint64_t size = 0;

    Range() noexcept {}
    Range(std::uint64_t begin, std::uint64_t bytes) noexcept : at(begin), size(bytes) {}
    std::uint64_t end() const noexcept { return at + size; }  // No overflow, as both are below 2^53
};

inline bool operator==(const Range& one, const Range& other) noexcept {
    return one.at == other.at && one.size == other.size;
}

// The hash and the size of a file
struct FileId {
    Hash sha256 = {{}};
    std::uint64_t size = 0;
};

inline bool operator==(const FileId& one, const FileId& other) noexcept {
    return one.size == other.size && one.sha256 == other.sha256;
}

// What a line says about an item that it points to
struct Pointing {
    std::vector<Range> place;
    std::string type;  // As it is written there, as only the names decide which types are the same
    bool has_guid = false;
    Guid guid = {{}};
};

// Items refer to each other by their places in the tree, which is the order of their lines
typedef std::uint32_t ItemIndex;
const ItemIndex NO_ITEM = 0xffffffff;

// The number of a name in its tree, or 0 if there is none. Two names in a tree are the same if their numbers are
typedef std::uint32_t NameNumber;

// The names that the items of a tree have, as they are written. Each is there once, so that comparing two of them costs
// nothing, however long they are
class NamesOfTree {
public:
    NamesOfTree() : names_(1) {}
    // A copy would have views of the names of the other one
    NamesOfTree(const NamesOfTree&) = delete;
    NamesOfTree& operator=(const NamesOfTree&) = delete;

    // The number of a name, which is added if it isn't there. That of an empty one is 0
    NameNumber add(View<char> name);
    // 0 also stands for a name that isn't there
    NameNumber find(View<char> name) const noexcept;
    View<char> operator[](NameNumber number) const noexcept { return view_of(names_[number]); }

private:
    struct Order {
        bool operator()(View<char> one, View<char> other) const noexcept { return compare(one, other) < 0; }
    };
    std::deque<std::string> names_;  // Adding one to its end doesn't move the others
    std::map<View<char>, NameNumber, Order> numbers_;
};

struct Item {
    ItemIndex parent = NO_ITEM;
    ItemIndex space = NO_ITEM;  // The nearest item above it with an `inner`, or none if it lies in the image
    ItemIndex rest = NO_ITEM;   // Where the data of a joined item goes on
    std::uint64_t row = 0;      // In its parent
    std::uint64_t at = 0;       // In the data file, as `inner` is
    std::uint64_t header = 0;
    std::uint64_t body = 0;
    std::uint64_t tail = 0;
    std::uint64_t alignment = 0;
    Range inner;
    NameNumber type_name = 0;     // These are for Tree::name(), also if the names are later ones than this reader knows
    NameNumber subtype_name = 0;
    NameNumber packing_name = 0;  // 0 if it isn't packed
    Type type = UNKNOWN_TYPE;     // What the name of the type means, if it is known
    bool knows_subtype = false;   // Whether the name is in the list for this type. Else it means as much as `unknown`
    bool knows_packing = false;
    bool has_number = false;
    std::uint8_t number = 0;
    bool has_inner = false;
    bool is_rest = false;         // Whether it has `continues`
    bool has_guid = false;
    bool has_microcode = false;
    Guid guid = {{}};
    std::uint64_t microcode = 0;
    std::vector<ItemIndex> children;

    std::uint64_t extent() const noexcept { return header + body + tail; }
    bool is_packed() const noexcept { return packing_name != 0; }
    // An item in two parts: its `inner` has its own bytes and those of its rest
    bool is_joined() const noexcept { return has_inner && !is_packed(); }
};

// An item as its line has it
struct NewItem {
    Item item;                          // Without what the tree finds out: where it belongs, and all about its names
    View<char> type, subtype, packing;  // These have to be there until the item is added. Empty if there is none
    std::vector<std::uint64_t> path;
    std::vector<Range> place;
    std::vector<Range> image_ranges;  // Empty if there are none
    Pointing continues;               // Only for a rest
};

class Tree {
public:
    explicit Tree(const FileId& image) : image_(image), end_of_data_(image.size) {}

    // Adds the item of the next line. Says in `why` what is wrong with it otherwise, and the tree is of no use then
    bool add(const NewItem& added, std::string& why);
    // Checks what only all items together show
    bool finish(std::string& why);

    const FileId& image() const noexcept { return image_; }
    // The size that a data file has to have: the image and the data of each `inner`
    std::uint64_t size_of_data() const noexcept { return end_of_data_; }
    std::size_t size() const noexcept { return items_.size(); }
    const Item& operator[](ItemIndex index) const noexcept { return items_[index]; }
    // A name of an item in this tree as its line has it, or nothing for 0
    View<char> name(NameNumber number) const noexcept { return names_[number]; }

    // The last range of the place of an item
    Range last_range(ItemIndex index) const noexcept;
    // The item with exactly this place, this type, and this GUID if there is one, or NO_ITEM
    ItemIndex find_exactly(const Pointing& wanted) const noexcept;
    // The item with an `inner` that has this last range in the `inner` of `space`, or NO_ITEM
    ItemIndex find_space(ItemIndex space, const Range& range) const noexcept;
    // The rows that lead to an item, such as 0.0.1
    std::string path_of(ItemIndex index) const;

private:
    // As no two items with an `inner` have the same place, the item whose `inner` a range lies in stands for all ranges
    // before the last one. So a place is as short as this, and comparing two of them costs the same for all
    struct Place {
        ItemIndex space;
        std::uint64_t at;
        std::uint64_t size;
        NameNumber type;  // 0 for items with an `inner`, which are in a map of their own

        Place(ItemIndex in, const Range& range, NameNumber of) noexcept
            : space(in), at(range.at), size(range.size), type(of) {}
        bool operator<(const Place& other) const noexcept;
    };

    void take_names(const NewItem& added, Item& item);
    bool check_root(const Item& item, const NewItem& added, std::string& why) const;
    ItemIndex find_parent(const std::vector<std::uint64_t>& path) const noexcept;
    bool fits_into_parent(const Item& item, std::string& why) const;
    bool has_its_place(const Item& item, const std::vector<Range>& place) const noexcept;
    bool has_its_image_ranges(const Item& item, const std::vector<Range>& ranges, std::string& why) const;

    FileId image_;
    std::vector<Item> items_;
    NamesOfTree names_;
    // Ordered maps, as an input can choose places that all fall together in a hashed one
    std::map<Place, ItemIndex> by_place_;
    std::map<Place, ItemIndex> spaces_;
    std::uint64_t end_of_data_;
    struct Continued {
        ItemIndex rest = NO_ITEM;
        Pointing item;
    };
    std::vector<Continued> continued_;
};

}  // namespace utef

#endif
