// SPDX-License-Identifier: BSD-2-Clause
// Gives any bytes to the reader, with nothing at hand and with a tree to look in. README.md says how to build this
#include "utef/finder.h"
#include "utef/reader.h"

#include <cstdint>
#include <cstdlib>
#include <string>

using namespace utef;

namespace {

void require(bool is_right) {
    if (!is_right) {
        std::abort();
    }
}

// Reads all streams, and asks for everything that a program could ask for
std::shared_ptr<const Tree> read_all(const std::string& text, const Held& held) {
    MemoryInput input(view_of(text));
    Reader reader(input, held);
    std::shared_ptr<const Tree> first;
    for (;;) {
        Result result;
        const Reader::Status status = reader.next(result);
        require(status != Reader::Status::Failed);
        if (status == Reader::Status::Finished) {
            return first;
        }
        require(result.is_accepted == result.reason.empty());
        std::size_t shown = 0;
        for (const Found& entry : result.found) {
            for (std::size_t i = 0; i < entry.count && shown < 10000; ++i, ++shown) {
                const ItemIndex item = result.item_of(entry, i);
                require(!result.finder->tree().path_of(item).empty());
            }
        }
        if (result.tree && result.tree->size() && !first) {
            first = result.tree;
        }
    }
}

// Each item of a tree is found by its own place and type
void look_for_each(const Finder& finder) {
    const Tree& tree = finder.tree();
    for (std::size_t i = 0; i < tree.size(); ++i) {
        Pointing own;
        const Item& item = tree[static_cast<ItemIndex>(i)];
        own.type = string_of(tree.name(item.type_name));
        require(is_fixed_name(view_of(own.type)) && type_of(view_of(own.type)) == item.type);
        require(tree.name(item.packing_name).empty() != item.is_packed());
        require(!item.knows_subtype || is_fixed_name(tree.name(item.subtype_name)));
        for (ItemIndex at = static_cast<ItemIndex>(i); at != NO_ITEM; at = tree[at].space) {
            own.place.insert(own.place.begin(), tree.last_range(at));
        }
        require(finder.locate(own) == i);
    }
}

Held hold(const std::shared_ptr<const Tree>& tree) {
    Held held;
    held.finder = std::make_shared<const Finder>(tree);
    held.image = tree->image();
    held.has_image = true;
    return held;
}

// The tree of the examples, if the program is started in the folder of the repository
const Held& example() {
    static const Held HELD = [] {
        std::shared_ptr<const Finder> finder;
        bool has_data = false;
        std::string why;
        Held held;
        if (read_tree("examples/tree.utef", finder, has_data, why)) {
            held.finder = finder;
            held.image = finder->tree().image();
            held.has_image = true;
        }
        return held;
    }();
    return HELD;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const View<std::uint8_t> bytes(data, size);
    const std::string text(bytes.begin(), bytes.end());
    // An input can bring its own tree along, in a stream before the others
    const std::shared_ptr<const Tree> own = read_all(text, Held());
    if (own) {
        const Held held = hold(own);
        look_for_each(*held.finder);
        read_all(text, held);
    }
    read_all(text, example());
    MemoryInput input{View<char>(text.data(), text.size())};
    ListFacts facts;
    std::string why;
    require(read_list(input, facts, why));
    return 0;
}
