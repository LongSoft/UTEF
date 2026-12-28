// SPDX-License-Identifier: BSD-2-Clause
// Looking for the item that a line points to. The quick way down the tree is compared with the slow one that the text
// describes, on many small trees
#include "helpers.h"

using namespace utef;

namespace {

// Numbers that look random, and are the same in each run
class Dice {
public:
    explicit Dice(std::uint32_t seed) : state_(seed) {}
    std::uint64_t below(std::uint64_t limit) {
        state_ = state_ * 6364136223846793005u + 1442695040888963407u;
        return (state_ >> 33) % limit;
    }

private:
    std::uint64_t state_;
};

std::vector<Range> place_of(const Tree& tree, ItemIndex index) {
    std::vector<Range> place;
    for (ItemIndex one = index; one != NO_ITEM; one = tree[one].space) {
        place.insert(place.begin(), tree.last_range(one));
    }
    return place;
}

// Whether the first item comes before the second one in the order of the paths: row by row as numbers, and an item
// before those in it
bool is_before(const Tree& tree, ItemIndex one, ItemIndex other) {
    const auto rows = [&tree](ItemIndex index) {
        std::vector<std::uint64_t> made;
        for (ItemIndex at = index; at != NO_ITEM; at = tree[at].parent) {
            made.insert(made.begin(), tree[at].row);
        }
        return made;
    };
    return rows(one) < rows(other);
}

// The fallback word by word, over all items
ItemIndex locate_slowly(const Tree& tree, const std::vector<std::vector<Range>>& places, const Pointing& wanted) {
    for (std::size_t i = 0; i < tree.size(); ++i) {
        const Item& item = tree[static_cast<ItemIndex>(i)];
        if (places[i] == wanted.place && string_of(tree.name(item.type_name)) == wanted.type
            && (!wanted.has_guid || (item.has_guid && item.guid == wanted.guid))) {
            return static_cast<ItemIndex>(i);
        }
    }
    for (std::vector<Range> place = wanted.place; !place.empty(); place.pop_back()) {
        ItemIndex best = NO_ITEM;
        for (std::size_t i = 0; i < tree.size(); ++i) {
            const std::vector<Range>& own = places[i];
            bool fits = own.size() == place.size();
            for (std::size_t k = 0; fits && k + 1 < own.size(); ++k) {
                fits = own[k] == place[k];
            }
            const Range last = own[own.size() - 1], pointed = place[place.size() - 1];
            fits = fits && pointed.at >= last.at && pointed.at + pointed.size <= last.at + last.size;
            const ItemIndex index = static_cast<ItemIndex>(i);
            if (fits && (best == NO_ITEM || last.size < tree.last_range(best).size
                         || (last.size == tree.last_range(best).size && is_before(tree, best, index)))) {
                best = index;
            }
        }
        if (best != NO_ITEM) {
            return best;
        }
    }
    return NO_ITEM;
}

// A tree of small items, so that empty ones, equal ones and neighbours are frequent
std::shared_ptr<Tree> random_tree(Dice& dice, unsigned& wrong) {
    FileId image;
    image.size = 12 + dice.below(12);
    std::shared_ptr<Tree> tree = std::make_shared<Tree>(image);
    std::string why;
    NewItem root;
    root.item.body = image.size;
    root.type = literal("image");
    root.path = {0};
    root.place = {Range(0, image.size)};
    wrong += !tree->add(root, why);
    std::vector<std::vector<std::uint64_t>> paths = {{0}};
    const std::vector<std::string> types = {"volume", "file", "section", "new-type", "newer-type"};
    for (int tries = 0; tries < 60; ++tries) {
        const ItemIndex parent = static_cast<ItemIndex>(dice.below(tree->size()));
        const Item& above = (*tree)[parent];
        const Range space = above.has_inner ? above.inner : Range(above.at + above.header, above.body);
        std::uint64_t begin = space.at;
        if (!above.children.empty()) {
            const Item& before = (*tree)[above.children[above.children.size() - 1]];
            begin = std::max(before.at + before.extent(), before.at + 1);
        }
        begin += dice.below(3) / 2;
        if (begin > space.end()) {
            continue;
        }
        NewItem added;
        const std::uint64_t size = dice.below(3) ? dice.below(space.end() - begin + 1) : 0;
        const std::string& type = types[dice.below(types.size())];
        added.type = view_of(type);
        added.item.at = begin;
        added.item.header = dice.below(2) ? 0 : dice.below(size + 1);
        added.item.body = size - added.item.header;
        const ItemIndex in = above.has_inner ? parent : above.space;
        added.place = in == NO_ITEM ? std::vector<Range>() : place_of(*tree, in);
        added.place.push_back(Range(begin - (in == NO_ITEM ? 0 : (*tree)[in].inner.at), size));
        if (dice.below(4) == 0 && tree->find_space(in, added.place[added.place.size() - 1]) == NO_ITEM) {
            added.packing = literal("xor");
            added.item.has_inner = true;
            added.item.inner = Range(tree->size_of_data(), dice.below(12));
        }
        Pointing same;
        same.place = added.place;
        same.type = type;
        if (tree->find_exactly(same) != NO_ITEM) {
            continue;
        }
        added.path = paths[parent];
        added.path.push_back(above.children.size());
        const std::vector<std::uint64_t> path = added.path;
        wrong += !tree->add(added, why);
        paths.push_back(path);
    }
    wrong += !tree->finish(why);
    return tree;
}

void test_against_the_slow_way() {
    Dice dice(1);
    unsigned wrong = 0, with_fallback = 0;
    for (int round = 0; round < 400; ++round) {
        const std::shared_ptr<Tree> tree = random_tree(dice, wrong);
        const Finder finder(tree);
        std::vector<std::vector<Range>> places;
        for (std::size_t i = 0; i < tree->size(); ++i) {
            places.push_back(place_of(*tree, static_cast<ItemIndex>(i)));
            Pointing exact;
            exact.place = places[i];
            exact.type = string_of(tree->name((*tree)[static_cast<ItemIndex>(i)].type_name));
            wrong += finder.locate(exact) != i || tree->find_exactly(exact) != i;
        }
        for (int count = 0; count < 200; ++count) {
            // The place of an item with its last range altered, or cut off, or with one more
            Pointing wanted;
            wanted.place = places[dice.below(places.size())];
            wanted.type = "image";
            const std::uint64_t what = dice.below(4);
            if (what == 0) {
                wanted.place.push_back(Range(dice.below(14), dice.below(4)));
            }
            Range& last = wanted.place[wanted.place.size() - 1];
            if (what == 1) {
                last = Range(last.at + dice.below(last.size + 1), 0);
            } else if (what == 2) {
                last.at += dice.below(last.size + 1);
                last.size = dice.below(last.at < 12 ? 12 - last.at : 1);
            }
            if (wanted.place[0].end() > tree->image().size) {
                continue;
            }
            const ItemIndex found = finder.locate(wanted);
            wrong += found != locate_slowly(*tree, places, wanted);
            with_fallback += tree->find_exactly(wanted) == NO_ITEM;
        }
    }
    CHECK(wrong == 0);
    CHECK(with_fallback > 10000);
}

void test_fallback() {
    const std::string packed = ",\"packing\":\"lzma\",\"inner\":{\"at\":1000,\"size\":400}";
    const std::string guid = ",\"guid\":\"000000A1-1111-4111-8111-0000000000A1\"";
    const std::string items = item("0.0", "volume", 100, 0, 200, {{100, 200}})
        + item("0.0.0", "file", 100, 0, 200, {{100, 200}}, guid)
        + item("0.0.0.0", "section", 110, 10, 90, {{110, 100}}, packed)
        + item("0.0.0.0.0", "padding", 1050, 0, 50, {{110, 100}, {50, 50}})
        + item("0.0.0.0.1", "padding", 1100, 0, 50, {{110, 100}, {100, 50}});
    const Held held = hold(tree(items));
    const auto find = [&held](const std::vector<At>& place, const std::string& type, const std::string& more) {
        return found_in(start("findings") + message(",\"item\":" + pointing(place, type, more)) + DONE, held);
    };
    CHECK(find({{100, 200}}, "volume", "") == "2: 0.0");
    CHECK(find({{100, 200}}, "file", guid) == "2: 0.0.0");
    // Equally large ones: the last one in the order of the paths. The type and the GUID don't count then
    CHECK(find({{100, 200}}, "section", "") == "2: 0.0.0");
    CHECK(find({{100, 200}}, "volume", guid) == "2: 0.0.0");
    CHECK(find({{110, 100}, {60, 5}}, "file", "") == "2: 0.0.0.0.0");
    CHECK(find({{110, 100}, {90, 20}}, "file", "") == "2: 0.0.0.0");  // Over the border of two items
    CHECK(find({{110, 100}, {100, 0}}, "file", "") == "2: 0.0.0.0.1");
    CHECK(find({{110, 100}, {0, 5}}, "file", "") == "2: 0.0.0.0");
    CHECK(find({{110, 99}, {60, 5}}, "file", "") == "2: 0.0.0.0");   // No such prefix
    CHECK(find({{111, 5}, {1, 1}, {2, 2}}, "file", "") == "2: 0.0.0.0");
    CHECK(find({{0, 5}}, "file", "") == "2: 0" && find({{1000, 0}}, "file", "") == "2: 0");
    CHECK(find({{110, 100}, {50, 50}, {7, 7}}, "file", "") == "2: 0.0.0.0.0");
}

void test_order_of_lines() {
    // The same tree, with its lines in two orders. The paths decide, so both find the same
    const std::string guid = ",\"guid\":\"000000A1-1111-4111-8111-0000000000A1\"";
    const std::string volume = item("0.0", "volume", 0, 0, 50, {{0, 50}});
    const std::string other = item("0.1", "volume", 50, 0, 50, {{50, 50}});
    const std::string first = item("0.0.0", "file", 10, 0, 0, {{10, 0}}, guid);
    const std::string last = item("0.0.1", "file", 50, 0, 0, {{50, 0}}, guid);
    const std::string next = item("0.1.0", "file", 60, 0, 40, {{60, 40}}, guid);
    const Held one = hold(tree(volume + first + last + other + next));
    const Held two = hold(tree(volume + other + next + first + last));
    const std::string changes = start("changes") + "{\"kind\":\"change\",\"do\":\"keep\",\"item\":{" + guid.substr(1)
        + ",\"which\":\"WHICH\"}}\n{\"kind\":\"end\"}\n";
    for (const Held& held : {one, two}) {
        CHECK(found_in(replaced(changes, "WHICH", "all"), held) == "2: 0.0.0 0.0.1 0.1.0");
        CHECK(found_in(replaced(changes, "WHICH", "2/3"), held) == "2: 0.0.1");
        const std::string finding = start("findings") + message(",\"item\":" + pointing({{50, 0}}, "image")) + DONE;
        CHECK(found_in(finding, held) == "2: 0.0.1");
    }
}

}  // namespace

void test_places() {
    test_fallback();
    test_order_of_lines();
    test_against_the_slow_way();
}
