// SPDX-License-Identifier: BSD-2-Clause
#include "helpers.h"

using namespace utef;

namespace {

std::string guid(const std::string& last, const std::string& name = "guid") {
    return "\"" + name + "\":\"000000A1-1111-4111-8111-0000000000" + last + "\"";
}
std::string changes(const std::string& lines, const std::string& more = "," + image()) {
    return start("changes", more) + lines + "{\"kind\":\"end\"}\n";
}
std::string change(const std::string& what, const std::string& item, const std::string& more = "") {
    return "{\"kind\":\"change\",\"do\":\"" + what + "\",\"item\":{" + item + "}" + more + "}\n";
}
std::string keep(const std::string& item) { return changes(change("keep", item)); }

const std::string FILE = guid("A1"), SECTION = FILE + ",\"number\":16";
const std::string PLACE = "\"place\":[{\"at\":0,\"size\":5}],\"type\":\"section\"";
const std::string PATCH = ",\"patches\":[{\"offset\":0,\"write\":\"0.\"}]";

void test_whole_lists() {
    ACCEPTS(changes(""));
    ACCEPTS(replaced(changes(""), "\"program\":\"Test\",\"program_version\":\"1\",", ""));
    REFUSES(replaced(changes(""), "\"program\":\"Test\",", ""), "only one of");
    const auto with_end = [](const std::string& more) {
        return replaced(changes(""), "{\"kind\":\"end\"", "{\"kind\":\"end\"" + more);
    };
    ACCEPTS(with_end(",\"x-exit\":null"));
    REFUSES(with_end(",\"exit\":\"done\",\"exit_code\":0"), "can't be `done`");
    REFUSES(with_end(",\"exit\":\"done\""), "can't be `done`");
    REFUSES(with_end(",\"exit\":\"wrong-file\",\"exit_code\":0"), "not finished");
    REFUSES(with_end(",\"exit_code\":0"), "without `exit`");
    REFUSES(with_end(",\"other\":0"), "not known");
    REFUSES(changes("", ",\"other\":0"), "not known");
    REFUSES(changes("", ",\"image\":{\"sha256\":\"" + std::string(ZEROS) + "\",\"size\":1,\"a\":1}"), "not known");
    REFUSES(changes("", "," + image() + ",\"data\":{\"sha256\":\"" + ZEROS + "\",\"size\":1}"), "`data`");
    // Several lists in one file are read one by one
    CHECK(read(changes("") + changes("") + changes("{\"kind\":\"other\"}\n")).streams.size() == 3);
    // Only a change by place needs an image
    ACCEPTS(changes(change("keep", FILE), ""));
    REFUSES(changes(change("keep", PLACE), ""), "names no image");
}

void test_items() {
    for (const std::string& good : {FILE, SECTION, guid("A1", "volume"), std::string("\"region\":\"bios\""),
                                    std::string("\"microcode\":\"0x906ea\"")}) {
        ACCEPTS(keep(good));
        ACCEPTS(keep(good + ",\"which\":\"all\",\"x-a\":[]"));
        ACCEPTS(keep(good + ",\"which\":\"2/3\""));
        REFUSES(keep(good + ",\"which\":\"3/2\""), "`which`");
        REFUSES(keep(good + ",\"which\":\"02/3\""), "`which`");
        REFUSES(keep(good + ",\"which\":{\"number\":1,\"of\":2}"), "`which`");
        REFUSES(keep(good + ",\"path\":\"0\""), "not known");
        REFUSES(keep(good + ",\"a\":1"), "not known");
    }
    ACCEPTS(keep(PLACE));
    ACCEPTS(keep(PLACE + "," + FILE + ",\"path\":\"0.0\",\"x-a\":1"));
    REFUSES(keep(PLACE + ",\"which\":\"all\""), "not known");
    REFUSES(keep(PLACE + ",\"number\":16"), "not known");
    REFUSES(keep(FILE + ",\"region\":\"bios\""), "not known");
    REFUSES(keep("\"region\":\"bios\"," + guid("A1", "volume")), "not known");
    REFUSES(keep(FILE + ",\"section\":16"), "not known");
    REFUSES(keep("\"path\":\"0.0\""), "none of the forms");
    REFUSES(keep("\"which\":\"all\""), "none of the forms");
    REFUSES(keep(""), "none of the forms");
    REFUSES(keep("\"number\":16"), "none of the forms");
    REFUSES(keep("\"type\":\"section\""), "`place` is missing");
    REFUSES(keep("\"region\":\"unknown\""), "`region`");
    REFUSES(keep("\"region\":\"BIOS\""), "`region`");
    REFUSES(keep(FILE + ",\"number\":256"), "`number`");
    REFUSES(keep(replaced(PLACE, "\"size\":5", "\"size\":5,\"a\":1")), "not known");
    REFUSES(keep(replaced(PLACE, "\"size\":5", "\"size\":1001")), "behind the image");
}

void test_fields() {
    const std::string bytes = ",\"bytes\":\"00ff\"", file = ",\"file\":\"a/b.bin\"";
    ACCEPTS(changes(change("replace", FILE, bytes)));
    ACCEPTS(changes(change("replace", FILE, file + ",\"part\":\"body\",\"size\":4294967296,\"sha256\":\"" + ZEROS
                           + "\"")));
    ACCEPTS(changes(change("replace", FILE, file + ",\"size\":0")));
    REFUSES(changes(change("replace", FILE)), "either `file` or `bytes`");
    REFUSES(changes(change("replace", FILE, bytes + file)), "either `file` or `bytes`");
    REFUSES(changes(change("replace", FILE, bytes + ",\"size\":2")), "only for `file`");
    REFUSES(changes(change("replace", FILE, bytes + ",\"part\":\"header\"")), "`part`");
    REFUSES(changes(change("replace", FILE, bytes + ",\"position\":\"into\"")), "`position`");
    REFUSES(changes(change("replace", FILE, ",\"bytes\":\"\"")), "`bytes`");
    REFUSES(changes(change("replace", FILE, ",\"file\":\"../a\"")), "`file`");
    REFUSES(changes(change("replace", FILE, file + ",\"size\":4294967297")), "`size`");
    ACCEPTS(changes(change("insert", FILE, bytes + ",\"position\":\"before\"")));
    REFUSES(changes(change("insert", FILE, bytes)), "`position` is missing");
    REFUSES(changes(change("insert", FILE, bytes + ",\"place\":\"into\"")), "not known");
    REFUSES(changes(change("insert", FILE, bytes + ",\"position\":\"into\",\"part\":\"body\"")), "`part`");
    for (const char* const what : {"remove", "keep"}) {
        ACCEPTS(changes(change(what, FILE, ",\"x-a\":\"\"")));
        REFUSES(changes(change(what, FILE, bytes)), "only for `replace` and `insert`");
        REFUSES(changes(change(what, FILE, ",\"size\":1")), "only for `file`");
        REFUSES(changes(change(what, FILE, PATCH)), "`patches`");
        REFUSES(changes(change(what, FILE, ",\"text\":\"a\"")), "not known");
    }
    REFUSES(changes(change("rename", FILE)), "`do`");
    REFUSES(changes("{\"kind\":\"change\",\"do\":\"keep\"}\n"), "`item` is missing");
    // A pipe has no folder
    Held held;
    held.has_folder = false;
    REFUSES_WITH(held, changes(change("replace", FILE, file)), "no folder");
    ACCEPTS_WITH(held, changes(change("replace", FILE, bytes)));
}

void test_patches() {
    const auto patch = [](const std::string& patches) {
        return changes(change("patch", SECTION, ",\"patches\":" + patches));
    };
    ACCEPTS(patch("[{\"offset\":0,\"write\":\"0.\"},{\"find\":\"..ff\",\"write\":\"00\",\"x-a\":0}]"));
    REFUSES(patch("[]"), "`patches`");
    REFUSES(patch("[{\"offset\":0}]"), "`write` is missing");
    REFUSES(patch("[{\"write\":\"00\"}]"), "either `find` or `offset`");
    REFUSES(patch("[{\"write\":\"00\",\"find\":\"00\",\"offset\":0}]"), "either `find` or `offset`");
    REFUSES(patch("[{\"write\":\"00\",\"at\":0}]"), "not known");
    REFUSES(patch("[{\"write\":\"0\",\"offset\":0}]"), "`write`");
    REFUSES(patch("[{\"write\":\"0A\",\"offset\":0}]"), "`write`");
    REFUSES(patch("[{\"write\":\"\",\"offset\":0}]"), "`write`");
    REFUSES(patch("[{\"write\":\"00\",\"find\":\"\"}]"), "`find`");
    REFUSES(changes(change("patch", SECTION)), "`patches` is missing");
    ACCEPTS(changes(change("patch", PLACE, PATCH)));
    REFUSES(changes(change("patch", replaced(PLACE, "section", "file"), PATCH)), "only for a section");
    REFUSES(changes(change("patch", FILE, PATCH)), "only for a section");
    REFUSES(changes(change("patch", guid("A1", "volume"), PATCH)), "only for a section");
    REFUSES(changes(change("patch", "\"region\":\"bios\"", PATCH)), "only for a section");
}

// A tree with two files of the same GUID. The first one has a volume in it, with a file that has two sections
Held held_tree() {
    const auto section = [](const std::string& path, int number, std::uint64_t at, std::uint64_t size,
                            const std::string& more = "") {
        return replaced(item(path, "section", at, 0, size, {{at, size}}, more), "\"number\":25",
                        "\"number\":" + std::to_string(number));
    };
    const auto microcode = [](const std::string& path, const std::string& type, std::uint64_t at,
                              const std::string& id) {
        return item(path, type, at, 0, 10, {{at, 10}}, ",\"microcode\":\"" + id + "\"");
    };
    const auto region = [](const std::string& path, std::uint64_t at, const std::string& name) {
        return replaced(item(path, "region", at, 0, 10, {{at, 10}}), "\"region\"",
                        "\"region\",\"subtype\":\"" + name + "\"");
    };
    return hold(tree(
        item("0.0", "file", 0, 0, 300, {{0, 300}}, "," + guid("A1"))
        + section("0.0.0", 16, 0, 10) + section("0.0.1", 23, 10, 200)
        + item("0.0.1.0", "volume", 10, 0, 200, {{10, 200}}, "," + guid("B1"))
        + item("0.0.1.0.0", "file", 10, 0, 100, {{10, 100}}, "," + guid("A2"))
        + section("0.0.1.0.0.0", 16, 10, 10) + section("0.0.1.0.0.1", 24, 20, 10, "," + guid("C1"))
        + section("0.0.1.0.0.2", 24, 30, 10, "," + guid("A2"))
        + item("0.0.1.0.1", "file", 110, 0, 10, {{110, 10}}, "," + guid("A1")) + section("0.0.1.0.1.0", 16, 110, 5)
        + section("0.0.2", 16, 210, 10)
        + region("0.1", 300, "bios") + region("0.2", 310, "bios") + region("0.3", 320, "a-later-name")
        + microcode("0.4", "intel-microcode", 400, "0xa20f10") + microcode("0.5", "amd-microcode", 410, "0xa210")
        + microcode("0.6", "amd-microcode", 420, "0xffffffffffffffff")
        + microcode("0.7", "intel-microcode", 430, "0x906ea") + item("0.8", "file", 440, 0, 10, {{440, 10}})
        + section("0.8.0", 16, 440, 10)));
}

void test_fit() {
    const Held held = held_tree();
    const auto find = [&held](const std::string& item) { return found_in(keep(item), held); };
    const std::string all = ",\"which\":\"all\"", none = "line 2: no item fits the change";
    CHECK(find(guid("A2")) == "2: 0.0.1.0.0");
    CHECK(find(guid("A1")) == "line 2: 2 items fit the change, and no `which` chooses one");
    CHECK(find(guid("A1") + all) == "2: 0.0 0.0.1.0.1" && find(guid("A1") + ",\"which\":\"2/2\"") == "2: 0.0.1.0.1");
    CHECK(find(guid("A1") + ",\"which\":\"1/3\"") == "line 2: 2 items fit the change, and not 3");
    CHECK(find(guid("A3") + all) == none && find(guid("B1")) == none && find(guid("C1")) == none);
    CHECK(find(guid("B1", "volume")) == "2: 0.0.1.0" && find(guid("A1", "volume")) == none);
    // The nearest file above a section counts, however deep the section lies in it
    CHECK(find(guid("A1") + ",\"number\":16" + all) == "2: 0.0.0 0.0.1.0.1.0 0.0.2");
    CHECK(find(guid("A2") + ",\"number\":16") == "2: 0.0.1.0.0.0" && find(guid("A1") + ",\"number\":23") == "2: 0.0.1");
    // A freeform section by its own GUID, only as a section of type 24, and only once
    CHECK(find(guid("C1") + ",\"number\":24") == "2: 0.0.1.0.0.1" && find(guid("C1") + ",\"number\":16") == none);
    CHECK(find(guid("A2") + ",\"number\":24" + all) == "2: 0.0.1.0.0.1 0.0.1.0.0.2");
    CHECK(find("\"region\":\"bios\",\"which\":\"1/2\"") == "2: 0.1" && find("\"region\":\"me\"") == none);
    // The long form of an ID is only for AMD
    CHECK(find("\"microcode\":\"0xa20f10\"" + all) == "2: 0.4 0.5" && find("\"microcode\":\"0xa210\"") == "2: 0.5");
    CHECK(find("\"microcode\":\"0x906ea\"") == "2: 0.7" && find("\"microcode\":\"0x90f6fea\"") == none);
    CHECK(find("\"microcode\":\"0xffffffffffffffff\"") == "2: 0.6");
    // By place it has to be exactly this one
    const auto by_place = [&find](std::uint64_t at, std::uint64_t size, const std::string& type,
                                  const std::string& more) {
        const std::string item = pointing({{at, size}}, type, more);
        return find(item.substr(1, item.size() - 2));
    };
    CHECK(by_place(10, 100, "file", "") == "2: 0.0.1.0.0");
    CHECK(by_place(10, 100, "file", "," + guid("A2")) == "2: 0.0.1.0.0");
    CHECK(by_place(10, 100, "file", "," + guid("A1")) == none && by_place(10, 100, "section", "") == none);
    CHECK(by_place(10, 99, "file", "") == none && by_place(440, 10, "file", "," + guid("A1")) == none);
}

void test_fit_of_patches() {
    const Held held = held_tree();
    const auto find = [&held](const std::string& item) {
        return found_in(changes(change("keep", guid("A2")) + change("patch", item, PATCH)), held);
    };
    // By GUID and without `which` it can fit none or several
    CHECK(find(guid("A1") + ",\"number\":16") == "2: 0.0.1.0.0; 3: 0.0.0 0.0.1.0.1.0 0.0.2");
    CHECK(find(guid("A1") + ",\"number\":17") == "2: 0.0.1.0.0; 3:");
    CHECK(find(guid("A1") + ",\"number\":17,\"which\":\"all\"") == "line 3: no item fits the change");
    CHECK(find(guid("A1") + ",\"number\":17,\"which\":\"1/1\"") == "line 3: 0 items fit the change, and not 1");
    CHECK(find(guid("A1") + ",\"number\":16,\"which\":\"3/3\"") == "2: 0.0.1.0.0; 3: 0.0.2");
    CHECK(find("\"place\":[{\"at\":0,\"size\":10}],\"type\":\"section\"") == "2: 0.0.1.0.0; 3: 0.0.0");
    CHECK(find("\"place\":[{\"at\":0,\"size\":9}],\"type\":\"section\"") == "line 3: no item fits the change");
}

}  // namespace

void test_changes() {
    test_whole_lists();
    test_items();
    test_fields();
    test_patches();
    test_fit();
    test_fit_of_patches();
}
