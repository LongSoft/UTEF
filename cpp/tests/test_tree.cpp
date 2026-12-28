// SPDX-License-Identifier: BSD-2-Clause
// The items of a tree, and how they have to lie in each other
#include "helpers.h"

using namespace utef;

namespace {

const std::string GUID = ",\"guid\":\"000000A1-1111-4111-8111-0000000000A1\"";

// A section with 200 bytes at 100, unpacked to 400, and what lies in it
std::string packed(const std::string& more = "") {
    return item("0.0", "section", 100, 4, 196, {{100, 200}},
                ",\"packing\":\"lzma\",\"inner\":{\"at\":1000,\"size\":400}") + more;
}

void test_root() {
    ACCEPTS(tree(""));
    REFUSES(start("tree") + DONE, "no items");
    REFUSES(start("tree", "") + root() + DONE, "names no image");
    REFUSES(start("tree") + item("0.0", "padding", 0, 0, 1, {{0, 1}}) + DONE, "isn't the root");
    REFUSES(start("tree") + item("1", "image", 0, 0, 1000, {{0, 1000}}) + DONE, "isn't the root");
    REFUSES(start("tree") + item("0", "image", 0, 0, 999, {{0, 999}}) + DONE, "whole image");
    REFUSES(start("tree") + item("0", "image", 1, 0, 1000, {{0, 1000}}) + DONE, "whole image");
    REFUSES(start("tree") + item("0", "image", 0, 0, 1000, {{0, 1000}, {0, 1000}}) + DONE, "whole image");
    ACCEPTS(start("tree") + item("0", "image", 0, 100, 890, {{0, 1000}}, ",\"tail\":10") + DONE);
    REFUSES(tree(root()), "second root");
    for (const char* const more : {",\"packing\":\"lzma\"", ",\"inner\":{\"at\":1000,\"size\":0}", ",\"alignment\":1",
                                   ",\"image_ranges\":[{\"at\":0,\"size\":1}]"}) {
        REFUSES(start("tree") + item("0", "image", 0, 0, 1000, {{0, 1000}}, more) + DONE, "the root has a field");
    }
    ACCEPTS(start("tree", "," + image(0)) + root(0) + DONE);
}

void test_rows() {
    const std::string first = item("0.0", "padding", 0, 0, 10, {{0, 10}});
    const std::string second = item("0.1", "padding", 10, 0, 10, {{10, 10}});
    const std::string inside = item("0.0.0", "free-space", 0, 0, 10, {{0, 10}});
    ACCEPTS(tree(first + second));
    ACCEPTS(tree(first + inside + second));
    ACCEPTS(tree(first + second + inside));  // An item can come long after the one around it
    REFUSES(tree(second), "left out");
    REFUSES(tree(first + first), "twice");
    REFUSES(tree(second + first), "left out");
    REFUSES(tree(inside + first), "before the one around it");
    REFUSES(tree(first + item("1.0", "padding", 0, 0, 1, {{0, 1}})), "before the one around it");
    REFUSES(tree(first + item("0.9007199254740991", "padding", 10, 0, 1, {{10, 1}})), "left out");
    REFUSES(tree(first + item("0.9007199254740991.0", "padding", 10, 0, 1, {{10, 1}})), "before the one around it");
}

void test_neighbours() {
    const auto two = [](std::uint64_t at, std::uint64_t size, const std::string& more) {
        return tree(item("0.0", "padding", 10, 0, 10, {{10, 10}}, more)
                    + item("0.1", "padding", at, 0, size, {{at, size}}));
    };
    ACCEPTS(two(20, 5, ""));
    ACCEPTS(two(30, 5, ""));  // Gaps are allowed
    ACCEPTS(two(24, 5, ",\"alignment\":4"));
    REFUSES(two(23, 5, ",\"alignment\":4"), "before the end of the one before");
    REFUSES(two(19, 5, ""), "before the end of the one before");
    REFUSES(two(5, 5, ""), "before the end of the one before");
    REFUSES(tree(item("0.0", "padding", 10, 0, 0, {{10, 0}}) + item("0.1", "free-space", 10, 0, 5, {{10, 5}})),
            "before the end of the one before");  // No two begin at the same offset, also if one is empty
    ACCEPTS(tree(item("0.0", "padding", 1000, 0, 0, {{1000, 0}})));
    REFUSES(tree(item("0.0", "padding", 1001, 0, 0, {{1001, 0}})), "doesn't lie in");
    REFUSES(tree(item("0.0", "padding", 990, 0, 11, {{990, 11}})), "doesn't lie in");
    REFUSES(tree(item("0.0", "padding", 990, 0, 10, {{990, 10}}, ",\"alignment\":1")), "doesn't lie in");
    REFUSES(tree(item("0.0", "padding", 9007199254740991, 9007199254740991, 9007199254740991, {{0, 0}})),
            "doesn't lie in");
}

void test_items_in_items() {
    const auto in_file = [](std::uint64_t at, std::uint64_t size) {
        return tree(item("0.0", "file", 100, 24, 176, {{100, 210}}, ",\"tail\":10")
                    + item("0.0.0", "padding", at, 0, size, {{at, size}}));
    };
    ACCEPTS(in_file(124, 176));
    REFUSES(in_file(123, 10), "doesn't lie in");
    REFUSES(in_file(124, 177), "doesn't lie in");
    REFUSES(in_file(301, 5), "doesn't lie in");
    ACCEPTS(in_file(300, 0));

    ACCEPTS(tree(packed(item("0.0.0", "padding", 1000, 0, 400, {{100, 200}, {0, 400}}))));
    REFUSES(tree(packed(item("0.0.0", "padding", 1000, 0, 401, {{100, 200}, {0, 401}}))), "doesn't lie in");
    REFUSES(tree(packed(item("0.0.0", "padding", 104, 0, 10, {{104, 10}}))), "doesn't lie in");
    // Packed, and not unpacked: the items lie in the packed bytes
    ACCEPTS(tree(item("0.0", "section", 100, 4, 196, {{100, 200}}, ",\"packing\":\"unknown\"")
                 + item("0.0.0", "padding", 104, 0, 10, {{104, 10}})));
}

void test_place_of_items() {
    REFUSES(tree(item("0.0", "padding", 10, 0, 5, {{10, 6}})), "`place`");
    REFUSES(tree(item("0.0", "padding", 10, 0, 5, {{11, 5}})), "`place`");
    REFUSES(tree(item("0.0", "padding", 10, 0, 5, {{0, 1000}, {10, 5}})), "`place`");
    // The place has no alignment
    ACCEPTS(tree(item("0.0", "padding", 10, 0, 5, {{10, 5}}, ",\"alignment\":3")));
    REFUSES(tree(item("0.0", "padding", 10, 0, 5, {{10, 8}}, ",\"alignment\":3")), "`place`");
    REFUSES(tree(packed(item("0.0.0", "padding", 1010, 0, 5, {{10, 5}}))), "`place`");
    REFUSES(tree(packed(item("0.0.0", "padding", 1010, 0, 5, {{100, 200}, {1010, 5}}))), "`place`");
    REFUSES(tree(packed(item("0.0.0", "padding", 1010, 0, 5, {{100, 201}, {10, 5}}))), "`place`");
    const std::string twice = packed(item("0.0.0", "section", 1010, 4, 6, {{100, 200}, {10, 10}},
                                          ",\"packing\":\"chunks\",\"inner\":{\"at\":1400,\"size\":7}")
                                     + item("0.0.0.0", "padding", 1401, 0, 6, {{100, 200}, {10, 10}, {1, 6}}));
    ACCEPTS(tree(twice));
    REFUSES(tree(replaced(twice, "{\"at\":10,\"size\":10},{\"at\":1,", "{\"at\":10,\"size\":11},{\"at\":1,")),
            "`place`");

    // One item per place and type, and one `inner` per place
    const std::string around = item("0.0", "volume", 100, 0, 50, {{100, 50}});
    ACCEPTS(tree(around + item("0.0.0", "padding", 100, 0, 50, {{100, 50}})));
    REFUSES(tree(around + item("0.0.0", "volume", 100, 0, 50, {{100, 50}})), "same place and type");
    const std::string more = ",\"packing\":\"lzma\",\"inner\":{\"at\":";
    const std::string outer = item("0.0", "volume", 100, 0, 50, {{100, 50}}, ",\"packing\":\"lzma\"");
    ACCEPTS(tree(outer + item("0.0.0", "file", 100, 0, 50, {{100, 50}}, more + "1000,\"size\":5}")));
}

void test_inner() {
    const auto two = [](std::uint64_t first, std::uint64_t second) {
        const std::string more = ",\"packing\":\"lzma\",\"inner\":{\"size\":100,\"at\":";
        return tree(item("0.0", "padding", 0, 0, 10, {{0, 10}}, more + std::to_string(first) + "}")
                    + item("0.1", "padding", 10, 0, 10, {{10, 10}}, more + std::to_string(second) + "}"));
    };
    ACCEPTS(two(1000, 1100));
    REFUSES(two(1100, 1000), "`inner`");
    REFUSES(two(1000, 1101), "`inner`");
    REFUSES(two(1000, 1099), "`inner`");
    REFUSES(two(0, 100), "`inner`");
    ACCEPTS(tree(item("0.0", "padding", 0, 0, 10, {{0, 10}},
                      ",\"packing\":\"lzma\",\"inner\":{\"at\":1000,\"size\":4294966296}")));
    REFUSES(tree(item("0.0", "padding", 0, 0, 10, {{0, 10}},
                      ",\"packing\":\"lzma\",\"inner\":{\"at\":1000,\"size\":4294966297}")), "4294967296");
}

void test_fields() {
    const auto one = [](const std::string& type, const std::string& more) {
        return tree("{\"kind\":\"item\",\"path\":\"0.0\",\"type\":\"" + type
                    + "\",\"at\":0,\"header\":0,\"body\":5,\"place\":[{\"at\":0,\"size\":5}]" + more + "}\n");
    };
    ACCEPTS(one("free-space", ""));
    ACCEPTS(one("free-space", ",\"subtype\":\"raw\""));  // A type can get its first subtype later
    ACCEPTS(one("free-spaces", ""));
    REFUSES(one("volume", ""), "`subtype` is missing");
    ACCEPTS(one("volume", ",\"subtype\":\"ffs2\""));
    ACCEPTS(one("volume", ",\"subtype\":\"a-later-name\""));
    REFUSES(one("volume", ",\"subtype\":\"No name\""), "`subtype`");
    REFUSES(one("volume", ",\"subtype\":\"ffs2\",\"number\":1"), "`number`");
    REFUSES(one("file", ",\"subtype\":\"raw\""), "`number` is missing");
    ACCEPTS(one("file", ",\"subtype\":\"raw\",\"number\":255"));
    REFUSES(one("file", ",\"subtype\":\"raw\",\"number\":256"), "`number`");
    ACCEPTS(one("volume", ",\"subtype\":\"ffs2\"" + GUID));
    REFUSES(one("free-space", GUID), "`guid`");
    REFUSES(one("volume", ",\"subtype\":\"ffs2\",\"name\":\"a\"" + GUID), "`name`");
    REFUSES(one("intel-microcode", ""), "`microcode` is missing");
    ACCEPTS(one("intel-microcode", ",\"microcode\":\"0x906ea\""));
    REFUSES(one("intel-microcode", ",\"microcode\":\"0x906EA\""), "`microcode`");
    REFUSES(one("free-space", ",\"microcode\":\"0x906ea\""), "`microcode`");
    ACCEPTS(one("free-space", ",\"packing\":\"a-later-name\""));
    REFUSES(one("free-space", ",\"packing\":\"\""), "`packing`");
    REFUSES(one("free-space", ",\"tail\":0"), "`tail`");
    REFUSES(one("free-space", ",\"alignment\":0"), "`alignment`");
    ACCEPTS(one("free-space", ",\"address\":\"0xffffffff\",\"info\":\"a\\nb\",\"text\":\"a\",\"name\":\"b\""));
    REFUSES(one("free-space", ",\"address\":4"), "`address`");
    REFUSES(one("free-space", ",\"info\":\"\""), "`info`");
    REFUSES(one("free-space", ",\"module\":1"), "`module`");
    ACCEPTS(one("free-space", ",\"status\":1,\"x-inner\":7"));
    const std::string coverage = ",\"coverage\":{\"amount\":\"full\",\"by\":\"hash\",\"result\":\"valid\"}";
    ACCEPTS(one("free-space", coverage));
    REFUSES(one("free-space", replaced(coverage, "\"by\":\"hash\",", "")), "`by` is missing");
    REFUSES(one("free-space", replaced(coverage, "\"valid\"", "\"good\"")), "`result`");
    for (const char* const field : {"\"path\":\"0.0\",", "\"at\":0,", "\"header\":0,", "\"body\":5,"}) {
        REFUSES(tree(replaced(item("0.0", "free-space", 0, 0, 5, {{0, 5}}), field, "")), "is missing");
    }
}

void test_messages() {
    const std::string one = item("0.0", "volume", 0, 0, 10, {{0, 10}}, GUID);
    const auto about = [](const std::string& type, const std::string& more) {
        return message(",\"item\":" + pointing({{0, 10}}, type, more));
    };
    ACCEPTS(tree(one + about("volume", "")));
    ACCEPTS(tree(one + about("volume", GUID)));
    REFUSES(tree(one + about("volume", replaced(GUID, "A1\"", "A2\""))), "isn't there before");
    REFUSES(tree(one + about("file", "")), "isn't there before");
    REFUSES(tree(about("volume", "") + one), "isn't there before");
    ACCEPTS(tree(message("") + one + message("")));
    ACCEPTS(start("tree") + message("") + root() + DONE);
    REFUSES(start("tree") + root() + "{\"kind\":\"end\",\"exit\":\"wrong-file\",\"exit_code\":1}\n", "not finished");
}

}  // namespace

void test_tree() {
    test_root();
    test_rows();
    test_neighbours();
    test_items_in_items();
    test_place_of_items();
    test_inner();
    test_fields();
    test_messages();
}
