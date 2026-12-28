// SPDX-License-Identifier: BSD-2-Clause
// Names that came later than this reader: which it takes, that it gives them back as they were written, and which
// changes it refuses in a tree that has them
#include "helpers.h"

using namespace utef;

namespace {

const std::string GUID = "\"guid\":\"000000A1-1111-4111-8111-0000000000A1\"";
const std::string OTHER_GUID = "\"guid\":\"000000B1-1111-4111-8111-0000000000B1\"";
const char* const NO_GUID = "00000000-0000-0000-0000-000000000000";
const std::string ID = "\"microcode\":\"0x906ea\"", SUBTYPE = "\"subtype\":\"new-subtype\"", NUMBER = "\"number\":16";

std::string changes(const std::string& lines) { return start("changes") + lines + "{\"kind\":\"end\"}\n"; }
std::string keep(const std::string& item) {
    return changes("{\"kind\":\"change\",\"do\":\"keep\",\"item\":{" + item + "}}\n");
}

// The names of an item as the stream has them, with a + behind those that are known
std::string names_of_item(const Tree& tree, ItemIndex index) {
    const Item& item = tree[index];
    return string_of(tree.name(item.type_name)) + (item.type == UNKNOWN_TYPE ? "" : "+") + " "
        + string_of(tree.name(item.subtype_name)) + (item.knows_subtype ? "+" : "") + " "
        + string_of(tree.name(item.packing_name)) + (item.knows_packing ? "+" : "");
}

void test_names_of_items() {
    const std::string packing = ",\"packing\":\"new-packing\"";
    const Held held = hold(start("tree") + item("0", "new-type", 0, 0, 1000, {{0, 1000}}, "," + SUBTYPE)
        + item("0.0", "new-type", 0, 0, 500, {{0, 500}}, packing)
        + replaced(item("0.0.0", "volume", 0, 0, 400, {{0, 400}}, packing), "ffs2", "new-subtype")
        + item("0.0.0.0", "free-space", 0, 0, 300, {{0, 300}}, "," + SUBTYPE + ",\"packing\":\"lzma\"")
        + item("0.0.0.0.0", "volume", 0, 0, 200, {{0, 200}}, ",\"packing\":\"unknown\"")
        // What one type has as a subtype is unknown for another one, and so is the name of a type
        + item("0.0.0.0.0.0", "file", 0, 0, 100, {{0, 100}})
        + item("0.0.0.0.0.0.0", "padding", 0, 0, 50, {{0, 50}}, ",\"packing\":\"padding\"")
        + item("0.0.0.0.0.0.0.0", "raw", 0, 0, 20, {{0, 20}}, ",\"subtype\":\"ffs2\"")
        + replaced(item("0.0.0.0.0.0.0.0.0", "padding", 0, 0, 10, {{0, 10}}), "zero", "unknown") + DONE);
    const std::vector<std::string> wanted = {
        "new-type new-subtype ", "new-type  new-packing", "volume+ new-subtype new-packing",
        "free-space+ new-subtype lzma+", "volume+ ffs2+ unknown+", "file+ raw+ ", "padding+ zero+ padding",
        "raw ffs2 ", "padding+ unknown+ "};
    if (!held.finder || held.finder->tree().size() != wanted.size()) {
        return;  // hold() has complained
    }
    const Tree& tree = held.finder->tree();
    for (std::size_t i = 0; i < wanted.size(); ++i) {
        const ItemIndex index = static_cast<ItemIndex>(i);
        const std::string names = names_of_item(tree, index);
        check(names == wanted[i], names, __FILE__, __LINE__);
        CHECK(tree[index].is_packed() == !tree.name(tree[index].packing_name).empty());
    }
    CHECK(tree[0].type_name == tree[1].type_name && tree[2].subtype_name == tree[3].subtype_name);
    CHECK(tree[0].type_name != tree[2].type_name && tree.name(0).empty());
}

void test_words_of_reports() {
    // Whoever is given the lines has the words as they are written
    class Words : public Listener {
    public:
        std::string all;
        void take_line(std::uint64_t, const json::Document& line) override {
            for (const char* const field : {"type", "reason", "error", "risk", "result", "how", "ending"}) {
                const json::Value value = line.root().find(View<char>(field, std::string(field).size()));
                all += value.exists() ? " " + string_of(value.text()) : "";
            }
        }
    };
    const std::string text = start("outcome")
        + "{\"kind\":\"refusal\",\"reason\":\"new-reason\"}\n"
          "{\"kind\":\"refusal\",\"reason\":\"build\",\"error\":\"new-error\"}\n"
          "{\"kind\":\"question\",\"risk\":\"new-risk\",\"text\":\"a\",\"allowed\":false}\n"
          "{\"kind\":\"log\",\"result\":\"new-result\",\"text\":\"a\"}\n"
          "{\"kind\":\"end\",\"exit\":\"refused\",\"exit_code\":1}\n"
        + start("run", "") + "{\"kind\":\"module\",\"id\":1,\"role\":\"main\"}\n"
          "{\"kind\":\"handler\",\"module\":1,\"how\":\"new-how\",\"function\":\"0x1\"}\n"
          "{\"kind\":\"call\",\"module\":1,\"what\":\"entry\",\"ending\":\"new-ending\",\"reason\":\"A text\"}\n"
        + DONE;
    MemoryInput input(view_of(text));
    const Held nothing;
    Reader reader(input, nothing);
    Words words;
    reader.set_listener(&words);
    Result result;
    for (int streams = 0; streams < 2; ++streams) {
        CHECK(reader.next(result) == Reader::Status::Stream && result.is_accepted);
    }
    check(words.all == " new-reason build new-error new-risk new-result new-how A text new-ending", words.all,
          __FILE__, __LINE__);
}

void test_lists_of_types() {
    // The fields that an item has to have are only a question for the first types. What a change finds is a question of
    // the kind, for all types that are known. So this also tests the types that a later schema adds
    const NameList types = names_of(List::Type);
    const std::vector<std::string> fields = {",\"subtype\":\"new-subtype\"", "," + NUMBER, "," + GUID, "," + ID};
    for (std::size_t i = 0; i < types.size(); ++i) {
        const TypeFacts facts = facts_of(static_cast<Type>(i));
        const auto one = [&types, &fields, i](std::size_t choice) {  // In a file with another GUID
            std::string line = item("0.0", "file", 0, 0, 10, {{0, 10}}, "," + OTHER_GUID)
                + "{\"kind\":\"item\",\"path\":\"0.0.0\",\"type\":\"" + string_of(types[i])
                + "\",\"at\":0,\"header\":0,\"body\":5,\"place\":[{\"at\":0,\"size\":5}]";
            for (std::size_t k = 0; k < fields.size(); ++k) {
                line += choice >> k & 1 ? fields[k] : "";
            }
            return tree(line + "}\n");
        };
        for (std::size_t choice = 0; choice < 16; ++choice) {
            const bool is_right = !facts.is_first
                || ((choice & 1 || !facts.has_subtype) && ((choice & 2) != 0) == facts.has_number
                    && (!(choice & 4) || facts.has_guid) && ((choice & 8) != 0) == facts.has_microcode);
            const std::string reason = reason_for(one(choice));
            check(reason.empty() == is_right, string_of(types[i]) + ": " + reason, __FILE__, __LINE__);
        }
        const std::size_t most = facts.is_first ? 1u + 2u * facts.has_number + 4u * facts.has_guid
            + 8u * facts.has_microcode : 15;
        const Held held = hold(one(most));
        const auto finds = [&held](const std::string& item) { return found_in(keep(item), held) == "2: 0.0.0"; };
        CHECK(finds(GUID) == (facts.kind == ItemKind::File));
        CHECK(finds(OTHER_GUID + "," + NUMBER) == (facts.kind == ItemKind::Section));
        CHECK(finds(replaced(GUID, "guid", "volume")) == (facts.kind == ItemKind::Volume));
        CHECK(finds(ID) == (facts.kind == ItemKind::Microcode));
        CHECK(held.finder && !held.finder->is_unsure());
        // Without its fields an item of a known type isn't found, and doesn't hinder others from being found
        if (!facts.is_first) {
            const Held bare = hold(one(0));
            CHECK(bare.finder && !bare.finder->is_unsure());
            for (const char* const item : {"\"guid\":", "\"volume\":"}) {
                REFUSES_WITH(bare, keep(item + ("\"" + std::string(NO_GUID) + "\"")), "no item fits");
            }
            REFUSES_WITH(bare, keep(OTHER_GUID + ",\"number\":0"), "no item fits");
            REFUSES_WITH(bare, keep("\"microcode\":\"0x0\""), "no item fits");
        }
        // A patch by place is only for a section
        const std::string patch = changes("{\"kind\":\"change\",\"do\":\"patch\",\"item\":"
            + pointing({{0, 5}}, string_of(types[i])) + ",\"patches\":[{\"offset\":0,\"write\":\"00\"}]}\n");
        CHECK((found_in(patch, held) == "2: 0.0.0") == (facts.kind == ItemKind::Section));
    }
}

void test_long_names() {
    // Each name is there once, so items share theirs, and long ones that differ only at their end are told apart
    const std::string name(20000, 'a');
    const auto named = [&name](std::size_t i, const std::string& more) {
        return name + "-" + std::to_string(i) + more;
    };
    std::string items;
    const std::size_t COUNT = 300;
    for (std::size_t i = 0; i < COUNT; ++i) {
        items += item("0." + std::to_string(i), named(i, ""), i, 0, 1, {{i, 1}},
                      ",\"subtype\":\"" + named(i, "-b") + "\",\"packing\":\"" + name + "\"");
    }
    const Held held = hold(tree(items));
    if (!held.finder) {
        return;
    }
    const Tree& tree = held.finder->tree();
    unsigned wrong = 0;
    for (std::size_t i = 0; i < COUNT; ++i) {
        const ItemIndex index = static_cast<ItemIndex>(i + 1);
        const Item& one = tree[index];
        wrong += names_of_item(tree, index) != named(i, "") + " " + named(i, "-b") + " " + name;
        wrong += one.packing_name != tree[1].packing_name || one.type_name == one.subtype_name;
        Pointing own;
        own.place = {Range(i, 1)};
        own.type = named(i, "");
        wrong += tree.find_exactly(own) != index;
        own.type = named(i + 1, "");
        wrong += tree.find_exactly(own) != NO_ITEM;
    }
    CHECK(wrong == 0);
    // The last number shows how many names are kept: two of the root, two of each item, and the one that all share
    CHECK(tree[static_cast<ItemIndex>(COUNT)].subtype_name == 2 + 2 * COUNT + 1);
}

void test_fields() {
    // A type that isn't among the first ones has these four fields or doesn't. Only their form counts
    const auto one = [](const std::string& more) {
        return tree(item("0.0", "new-type", 0, 0, 5, {{0, 5}}, more));
    };
    const std::vector<std::string> fields = {SUBTYPE, NUMBER, GUID, ID};
    for (std::size_t choice = 0; choice < 16; ++choice) {
        std::string more;
        for (std::size_t i = 0; i < fields.size(); ++i) {
            more += choice >> i & 1 ? "," + fields[i] : "";
        }
        ACCEPTS(one(more));
    }
    REFUSES(one("," + GUID + ",\"name\":\"a\""), "`name` is there together with `guid`");
    ACCEPTS(one(",\"name\":\"a\"," + NUMBER));
    REFUSES(one(",\"number\":256"), "`number`");
    REFUSES(one(",\"guid\":\"000000a1-1111-4111-8111-0000000000a1\""), "`guid`");
    REFUSES(one(",\"microcode\":\"0x0906ea\""), "`microcode`");
    REFUSES(one(",\"subtype\":\"New\""), "`subtype`");
    REFUSES(one(",\"packing\":\"new_packing\""), "`packing`");
    for (const char* const type : {"", "New", "new_type", "new--type", "-new"}) {
        REFUSES(tree(item("0.0", type, 0, 0, 5, {{0, 5}})), "`type` has to be a fixed name");
    }
    // Also for the root
    ACCEPTS(start("tree") + item("0", "new-type", 0, 0, 1000, {{0, 1000}}, "," + GUID) + DONE);

    // The first types keep their rules, but for a first subtype
    ACCEPTS(tree(item("0.0", "free-space", 0, 0, 5, {{0, 5}}, "," + SUBTYPE)));
    REFUSES(tree(item("0.0", "free-space", 0, 0, 5, {{0, 5}}, "," + NUMBER)), "`number`");
    REFUSES(tree(item("0.0", "free-space", 0, 0, 5, {{0, 5}}, "," + GUID)), "`guid`");
    REFUSES(tree(item("0.0", "free-space", 0, 0, 5, {{0, 5}}, "," + ID)), "`microcode`");
    REFUSES(tree(item("0.0", "region", 0, 0, 5, {{0, 5}})), "`subtype` is missing");
}

void test_same_types() {
    const std::string one = item("0.0", "new-type", 0, 0, 5, {{0, 5}});
    ACCEPTS(tree(one + item("0.0.0", "newer-type", 0, 0, 5, {{0, 5}})));
    REFUSES(tree(one + item("0.0.0", "new-type", 0, 0, 5, {{0, 5}})), "same place and type");
    // A name that is another one only at its end, or longer
    const std::string name(300, 'a');
    ACCEPTS(tree(item("0.0", name + "b", 0, 0, 5, {{0, 5}}) + item("0.0.0", name + "c", 0, 0, 5, {{0, 5}})
                 + item("0.0.0.0", name, 0, 0, 5, {{0, 5}})));
    REFUSES(tree(item("0.0", name + "b", 0, 0, 5, {{0, 5}}) + item("0.0.0", name + "b", 0, 0, 5, {{0, 5}})),
            "same place and type");

    // The two parts of an item
    const auto parts = [](const std::string& type, const std::string& continued, const std::string& rest) {
        return tree(item("0.0", type, 100, 4, 96, {{100, 100}}, ",\"inner\":{\"at\":1000,\"size\":160}")
                    + item("0.1", rest, 500, 0, 60, {{500, 60}},
                           ",\"continues\":" + pointing({{100, 100}}, continued)));
    };
    ACCEPTS(parts("new-type", "new-type", "new-type"));
    REFUSES(parts("new-type", "new-type", "newer-type"), "another type");
    REFUSES(parts("new-type", "new-type", "free-space"), "another type");
    REFUSES(parts("new-type", "newer-type", "new-type"), "fits a `continues`");
}

void test_pointing() {
    const std::string items = item("0.0", "new-type", 0, 0, 50, {{0, 50}}, "," + GUID)
        + item("0.0.0", "file", 0, 0, 50, {{0, 50}}) + item("0.0.0.0", "padding", 10, 0, 5, {{10, 5}});
    const auto about = [](const std::string& type, const std::string& more) {
        return message(",\"item\":" + pointing({{0, 50}}, type, more));
    };
    ACCEPTS(tree(items + about("new-type", "") + about("new-type", "," + GUID)));
    REFUSES(tree(items + about("newer-type", "")), "isn't there before");
    REFUSES(tree(items + about("new-type", "," + replaced(GUID, "A1\"", "A2\""))), "isn't there before");
    const Held held = hold(tree(items));
    const auto find = [&held](const std::string& line) { return found_in(start("findings") + line + DONE, held); };
    CHECK(find(about("new-type", "")) == "2: 0.0" && find(about("file", "")) == "2: 0.0.0");
    // A name that no item has is like any other type that isn't there: the place decides
    CHECK(find(about("newer-type", "")) == "2: 0.0.0" && find(about("volume", "")) == "2: 0.0.0");
    CHECK(find(message(",\"item\":" + pointing({{11, 1}}, "newer-type"))) == "2: 0.0.0.0");
}

void test_reports() {
    const auto outcome = [](const std::string& line, const std::string& exit) {
        const std::string image = exit == "done" ? ",\"new_image\":{\"sha256\":\"" + std::string(ZEROS)
            + "\",\"size\":5}" : "";
        return start("outcome") + line + "\n{\"kind\":\"end\",\"exit\":\"" + exit + "\",\"exit_code\":1" + image
            + "}\n";
    };
    const auto refusal = [&outcome](const std::string& more) {
        return outcome("{\"kind\":\"refusal\"," + more + "}", "refused");
    };
    ACCEPTS(refusal("\"reason\":\"new-word\""));
    REFUSES(refusal("\"reason\":\"new-word\",\"error\":\"no-room\""), "`error`");
    ACCEPTS(refusal("\"reason\":\"build\",\"error\":\"new-word\""));
    REFUSES(refusal("\"reason\":\"build\",\"error\":\"new-word\",\"missing\":1"), "`missing`");
    REFUSES(refusal("\"reason\":\"New word\""), "`reason` has to be a fixed name");
    const std::string question = "{\"kind\":\"question\",\"risk\":\"new-word\",\"text\":\"a\",\"allowed\":true}";
    ACCEPTS(outcome(question, "done"));
    REFUSES(outcome(question, "open-questions"), "no open question");
    ACCEPTS(outcome(replaced(question, "true", "false"), "open-questions"));
    REFUSES(outcome(replaced(question, "true", "false"), "done"), "`done` in spite of");
    ACCEPTS(outcome("{\"kind\":\"log\",\"result\":\"new-word\",\"text\":\"a\"}", "done"));

    const auto run = [](const std::string& line) {
        return start("run", "") + "{\"kind\":\"module\",\"id\":1,\"role\":\"main\"}\n" + line + "\n" + DONE;
    };
    const std::string handler = "{\"kind\":\"handler\",\"module\":1,\"how\":\"new-word\",\"function\":\"0x1\"}";
    ACCEPTS(run(handler));
    ACCEPTS(run(replaced(handler, "}", "," + NUMBER + "}")));
    REFUSES(run(replaced(handler, "}", "," + GUID + "}")), "`guid`");
    const std::string call = "{\"kind\":\"call\",\"module\":1,\"what\":\"entry\",\"ending\":\"new-word\"}";
    ACCEPTS(run(replaced(call, "}", ",\"reason\":\"a\"}")));
    REFUSES(run(call), "`reason`");
    REFUSES(run(replaced(call, "}", ",\"status\":\"0x0\"}")), "`reason`");
    REFUSES(run(replaced(call, "}", ",\"reason\":\"a\",\"status\":\"0x0\"}")), "`status`");

    // Fields with the same names elsewhere, and all others, have only the names of their lists
    REFUSES(run("{\"kind\":\"access\",\"module\":1,\"how\":\"new-word\",\"where\":\"buffer\",\"address\":\"0x1\","
                "\"size\":0,\"from\":\"0x1\",\"times\":0}"), "`how` has the value");
    REFUSES(run(replaced(call, "entry", "new-word")), "`what` has the value");
    REFUSES(tree(item("0.0", "new-type", 0, 0, 5, {{0, 5}},
                      ",\"coverage\":{\"amount\":\"full\",\"by\":\"hash\",\"result\":\"new-word\"}")),
            "`result` has the value");
    REFUSES(start("findings") + replaced(message(""), "\"info\"", "\"new-word\"") + DONE, "`level` has the value");
}

void test_changes_with_new_names() {
    const std::string place = "\"place\":[{\"at\":0,\"size\":5}],\"type\":";
    ACCEPTS(keep(place + "\"region\""));
    REFUSES(keep(place + "\"new-type\""), "`type` has the value");
    REFUSES(keep("\"region\":\"new-region\""), "`region` has the value");
    // An item with a new name isn't in the way, and one with the place of another type isn't meant
    const Held held = hold(tree(item("0.0", "new-type", 0, 0, 5, {{0, 5}})
        + replaced(item("0.1", "region", 5, 0, 5, {{5, 5}}), "\"region\"", "\"region\",\"subtype\":\"new-region\"")
        + replaced(item("0.2", "region", 10, 0, 5, {{10, 5}}), "\"region\"", "\"region\",\"subtype\":\"bios\"")));
    CHECK(found_in(keep("\"region\":\"bios\""), held) == "2: 0.2");
    REFUSES_WITH(held, keep("\"region\":\"me\""), "no item fits");
    REFUSES_WITH(held, keep(place + "\"region\""), "no item fits");
    REFUSES_WITH(held, keep(place + "\"new-type\""), "`type` has the value");
    CHECK(found_in(keep("\"place\":[{\"at\":5,\"size\":5}],\"type\":\"region\""), held) == "2: 0.1");
}

// A file with a GUID and a section in it, a volume, a region and a microcode, and one more item
std::string usual_tree(const std::string& more) {
    return tree(item("0.0", "file", 0, 0, 100, {{0, 100}}, "," + GUID)
        + item("0.0.0", "section", 0, 0, 10, {{0, 10}}) + item("0.1", "volume", 100, 0, 100, {{100, 100}}, "," + GUID)
        + replaced(item("0.2", "region", 200, 0, 100, {{200, 100}}), "\"region\"", "\"region\",\"subtype\":\"bios\"")
        + item("0.3", "intel-microcode", 300, 0, 100, {{300, 100}}, "," + ID) + more);
}

void test_items_that_could_be_meant() {
    const std::string unsure = "of a type that isn't known";
    const std::vector<std::string> all = {GUID, GUID + ",\"number\":25", replaced(GUID, "guid", "volume"),
                                          "\"region\":\"bios\"", ID};
    const auto new_item = [](const std::string& more) {
        return item("0.4", "new-type", 400, 0, 100, {{400, 100}}, more);
    };
    const auto refuses_all = [&all, &unsure](const std::string& more) {
        const Held held = hold(usual_tree(more));
        for (const std::string& one : all) {
            REFUSES_WITH(held, keep(one), unsure);
            REFUSES_WITH(held, keep(one + ",\"which\":\"all\""), unsure);
        }
        // But not one by its place, and nothing without the image
        CHECK(found_in(keep("\"place\":[{\"at\":0,\"size\":10}],\"type\":\"section\""), held) == "2: 0.0.0");
        Held only_tree = held;
        only_tree.has_image = false;
        ACCEPTS_WITH(only_tree, keep(GUID));
        // A report that points to an item is as before
        CHECK(found_in(start("findings") + message(",\"item\":" + pointing({{0, 5}}, "file")) + DONE, held)
              == "2: 0.0.0");
    };
    const auto accepts_all = [&all](const std::string& more) {
        const Held held = hold(usual_tree(more));
        const std::vector<std::string> paths = {"0.0", "0.0.0", "0.1", "0.2", "0.3"};
        for (std::size_t i = 0; i < all.size(); ++i) {
            CHECK(found_in(keep(all[i]), held) == "2: " + paths[i]);
        }
    };
    accepts_all("");
    accepts_all(new_item(""));
    accepts_all(new_item("," + SUBTYPE + ",\"name\":\"a\",\"packing\":\"new-packing\""));
    refuses_all(new_item(",\"number\":0"));
    refuses_all(new_item("," + GUID));
    refuses_all(new_item(",\"microcode\":\"0x0\""));

    // A section in it. Only a file between the two makes it certain whose section it is
    const auto section = [](const std::string& path) {
        return item(path, "section", 410, 0, 10, {{410, 10}}, ",\"name\":\"a\"");
    };
    refuses_all(new_item("") + section("0.4.0"));
    refuses_all(new_item("") + item("0.4.0", "padding", 410, 0, 20, {{410, 20}}) + section("0.4.0.0"));
    refuses_all(new_item("") + item("0.4.0", "newer-type", 410, 0, 20, {{410, 20}}) + section("0.4.0.0"));
    accepts_all(new_item("") + item("0.4.0", "file", 410, 0, 20, {{410, 20}}) + section("0.4.0.0"));
    accepts_all(new_item("") + item("0.4.0", "file", 410, 0, 20, {{410, 20}})
                + item("0.4.0.0", "padding", 410, 0, 15, {{410, 15}}) + section("0.4.0.0.0"));
    refuses_all(item("0.4", "file", 400, 0, 100, {{400, 100}}) + item("0.4.0", "new-type", 410, 0, 20, {{410, 20}})
                + section("0.4.0.0"));
    // A section beside it, and an item of another type in it
    accepts_all(item("0.4", "file", 400, 0, 100, {{400, 100}}) + item("0.4.0", "new-type", 400, 0, 5, {{400, 5}})
                + section("0.4.1"));
    accepts_all(new_item("") + item("0.4.0", "volume", 410, 0, 20, {{410, 20}}));
    // Such a section can come in a later line than all others
    refuses_all(new_item("") + item("0.5", "padding", 500, 0, 100, {{500, 100}}) + section("0.4.0"));

    // The root counts too
    const Held root = hold(start("tree") + item("0", "new-type", 0, 0, 1000, {{0, 1000}})
                           + item("0.0", "section", 0, 0, 10, {{0, 10}}) + DONE);
    REFUSES_WITH(root, keep(GUID), unsure);
}

}  // namespace

void test_new_names() {
    test_names_of_items();
    test_words_of_reports();
    test_lists_of_types();
    test_long_names();
    test_fields();
    test_same_types();
    test_pointing();
    test_reports();
    test_changes_with_new_names();
    test_items_that_could_be_meant();
}
