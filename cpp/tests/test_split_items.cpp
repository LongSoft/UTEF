// SPDX-License-Identifier: BSD-2-Clause
// Items in two parts: a joined item, whose `inner` has all of its data, and its rest elsewhere in the image
#include "helpers.h"

using namespace utef;

namespace {

const std::string RANGES = ",\"image_ranges\":[{\"at\":104,\"size\":50}]";

// A region of 100 bytes at 100 that goes on with 60 bytes at 500, so its `inner` has 160 bytes
std::string joined(const std::string& more = "", const std::string& inner = "{\"at\":1000,\"size\":160}") {
    return item("0.0", "volume", 100, 4, 96, {{100, 100}}, ",\"inner\":" + inner + more);
}
std::string inside(const std::string& more = RANGES) {
    return item("0.0.0", "file", 1004, 24, 100, {{100, 100}, {4, 124}}, more);
}
std::string rest(const std::string& more = "", const std::string& type = "volume", std::uint64_t header = 0) {
    return item("0.1", type, 500, header, 60 - header, {{500, 60}},
                ",\"continues\":" + pointing({{100, 100}}, "volume") + more);
}

void test_good_ones() {
    ACCEPTS(tree(joined() + inside() + rest()));
    ACCEPTS(tree(joined() + rest() + inside()));
    ACCEPTS(tree(joined() + rest()));
    // The rest can lie before its item, and so come before it. It can also be deep in another item
    ACCEPTS(tree(item("0.0", "volume", 0, 0, 60, {{0, 60}}, ",\"continues\":" + pointing({{100, 100}}, "volume"))
                 + replaced(joined(), "0.0", "0.1")));
    ACCEPTS(tree(joined() + item("0.1", "file", 400, 24, 200, {{400, 224}})
                 + replaced(rest(), "\"0.1\"", "\"0.1.0\"")));
    // Two pairs, whose data lies in the order of the lines
    ACCEPTS(tree(joined() + rest()
                 + item("0.2", "volume", 600, 0, 10, {{600, 10}}, ",\"inner\":{\"at\":1160,\"size\":15}")
                 + item("0.3", "volume", 700, 0, 5, {{700, 5}}, ",\"continues\":" + pointing({{600, 10}}, "volume"))));
    // Unpacked data in joined data. Only what lies directly in the joined data has ranges in the image
    const std::string in_joined = item("0.0.0", "section", 1004, 4, 20, {{100, 100}, {4, 24}},
                                       ",\"packing\":\"lzma\",\"inner\":{\"at\":1160,\"size\":40}" + RANGES);
    const std::vector<At> place = {{100, 100}, {4, 24}, {0, 40}};
    ACCEPTS(tree(joined() + in_joined + item("0.0.0.0", "padding", 1160, 0, 40, place) + rest()));
    REFUSES(tree(joined() + in_joined + item("0.0.0.0", "padding", 1160, 0, 40, place, RANGES) + rest()),
            "`image_ranges` is only");
}

void test_parts_that_dont_fit() {
    REFUSES(tree(joined()), "not continued");
    REFUSES(tree(joined() + rest() + replaced(replaced(rest(), "0.1", "0.2"), "\"at\":500,\"header\"",
                                              "\"at\":600,\"header\"")), "`place`");
    REFUSES(tree(joined() + rest() + item("0.2", "volume", 600, 0, 60, {{600, 60}},
                                          ",\"continues\":" + pointing({{100, 100}}, "volume"))), "twice");
    REFUSES(tree(joined("", "{\"at\":1000,\"size\":161}") + rest()), "its two parts");
    REFUSES(tree(joined("", "{\"at\":1000,\"size\":159}") + rest()), "its two parts");
    // The own type of the rest is that of its item, also if `continues` names the item rightly
    REFUSES(tree(joined() + rest("", "file")), "another type");
    REFUSES(tree(joined() + replaced(rest(), "\"type\":\"volume\"}", "\"type\":\"file\"}")), "fits a `continues`");
    REFUSES(tree(joined() + replaced(rest(), "{\"at\":100,\"size\":100}", "{\"at\":100,\"size\":99}")),
            "fits a `continues`");
    // An item without `inner`, one that is packed, and the rest itself
    REFUSES(tree(item("0.0", "volume", 100, 4, 96, {{100, 100}}) + rest()), "fits a `continues`");
    REFUSES(tree(joined(",\"packing\":\"lzma\"") + rest()), "fits a `continues`");
    REFUSES(tree(replaced(rest(), "\"0.1\"", "\"0.0\"")), "fits a `continues`");
    REFUSES(tree(item("0.0", "volume", 500, 0, 60, {{500, 60}}, ",\"continues\":" + pointing({{500, 60}}, "volume"))),
            "fits a `continues`");
    // With a GUID, the item has to have the same one
    const std::string guid = ",\"guid\":\"000000A1-1111-4111-8111-0000000000A1\"";
    const std::string with_guid = replaced(rest(), "\"volume\"}", "\"volume\"" + guid + "}");
    ACCEPTS(tree(joined(guid) + with_guid));
    REFUSES(tree(joined() + with_guid), "fits a `continues`");
}

void test_shape_of_rest() {
    REFUSES(tree(joined() + rest("", "volume", 1)), "more than a body");
    REFUSES(tree(joined() + rest(",\"alignment\":4")), "more than a body");
    REFUSES(tree(joined() + replaced(rest(",\"tail\":10"), "\"body\":60", "\"body\":50")), "more than a body");
    REFUSES(tree(joined() + rest(",\"packing\":\"lzma\"")), "more than a body");
    REFUSES(tree(joined() + rest(",\"inner\":{\"at\":1160,\"size\":5}")), "more than a body");
    REFUSES(tree(joined() + rest() + item("0.1.0", "padding", 500, 0, 5, {{500, 5}})), "can't have items");
    REFUSES(tree(joined() + rest(",\"continues\":7")), "there twice");
    REFUSES(start("tree") + replaced(root(), "}]}\n", "}],\"continues\":" + pointing({{0, 1}}, "image") + "}\n") + DONE,
            "the root has a field");
}

void test_nesting() {
    // Neither part lies in data that is unpacked or joined
    const std::string packed = item("0.0", "section", 0, 4, 96, {{0, 100}},
                                    ",\"packing\":\"lzma\",\"inner\":{\"at\":1000,\"size\":500}");
    REFUSES(tree(packed + item("0.0.0", "volume", 1000, 0, 50, {{0, 100}, {0, 50}},
                               ",\"inner\":{\"at\":1500,\"size\":60}")), "lies in unpacked");
    REFUSES(tree(packed + item("0.0.0", "volume", 1000, 0, 50, {{0, 100}, {0, 50}},
                               ",\"continues\":" + pointing({{100, 100}}, "volume"))), "lies in unpacked");
    REFUSES(tree(joined() + item("0.0.0", "volume", 1004, 0, 50, {{100, 100}, {4, 50}},
                                 ",\"inner\":{\"at\":1160,\"size\":60}" + RANGES)), "lies in unpacked");
}

void test_image_ranges() {
    const auto with = [](const std::string& value) {
        return tree(joined() + inside(",\"image_ranges\":" + value) + rest());
    };
    ACCEPTS(with(ranges({{104, 96}, {500, 28}})));
    ACCEPTS(with(ranges({{500, 28}, {600, 96}})));
    ACCEPTS(with(ranges({{104, 96}, {200, 28}})));
    ACCEPTS(with(ranges({{1000, 0}})));
    REFUSES(tree(joined() + inside("") + rest()), "`image_ranges` is missing");
    REFUSES(with("[]"), "`image_ranges`");
    REFUSES(with(ranges({{1, 1}, {3, 1}, {5, 1}})), "more than 2");
    REFUSES(with(ranges({{500, 28}, {104, 96}})), "order of the image");
    REFUSES(with(ranges({{104, 96}, {199, 28}})), "order of the image");
    REFUSES(with(ranges({{104, 0}, {104, 28}})), "order of the image");
    REFUSES(with(ranges({{990, 11}})), "behind the image");
    REFUSES(tree(joined(RANGES) + rest()), "`image_ranges` is only");
    REFUSES(tree(joined() + rest(RANGES)), "`image_ranges` is only");
    // Not for unpacked data
    REFUSES(tree(joined(",\"packing\":\"lzma\"") + inside()), "`image_ranges` is only");
    ACCEPTS(tree(joined(",\"packing\":\"lzma\"") + inside("")));
}

void test_pointing_into_them() {
    const Held held = hold(tree(joined() + inside() + rest()));
    const auto find = [&held](const std::vector<At>& place, const std::string& type) {
        return found_in(start("findings") + message(",\"item\":" + pointing(place, type)) + DONE, held);
    };
    CHECK(find({{100, 100}, {4, 124}}, "file") == "2: 0.0.0" && find({{100, 100}, {30, 1}}, "file") == "2: 0.0.0");
    CHECK(find({{100, 100}, {130, 10}}, "file") == "2: 0.0" && find({{100, 100}}, "volume") == "2: 0.0");
    CHECK(find({{500, 60}}, "volume") == "2: 0.1" && find({{510, 1}}, "volume") == "2: 0.1");
    CHECK(held.finder->tree()[1].rest == 3);
}

}  // namespace

void test_split_items() {
    test_good_ones();
    test_parts_that_dont_fit();
    test_shape_of_rest();
    test_nesting();
    test_image_ranges();
    test_pointing_into_them();
}
