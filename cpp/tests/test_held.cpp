// SPDX-License-Identifier: BSD-2-Clause
// What the reader has besides the stream: a data file, the image, a tree of it, and the list of an outcome
#include "helpers.h"

#include "utef/files.h"
#include "utef/held.h"

#include <cstdio>

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

using namespace utef;

namespace {

// A file in the working folder, which is that of the build. It goes away with this
class TestFile {
public:
    TestFile(const std::string& name, const std::string& bytes) : name_("utef-test-" + name) {
        std::FILE* const file = std::fopen(name_.c_str(), "wb");
        CHECK(file != nullptr);
        if (file) {
            CHECK(std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size());
            CHECK(std::fclose(file) == 0);
        }
    }
    ~TestFile() { std::remove(name_.c_str()); }
    TestFile(const TestFile&) = delete;
    TestFile& operator=(const TestFile&) = delete;
    const std::string& name() const { return name_; }

private:
    std::string name_;
};

std::string sha256(const std::string& bytes) {
    Sha256 hash;
    hash.add(view_of(bytes));
    std::string made;
    for (const unsigned char byte : hash.hash()) {
        made += literal("0123456789abcdef")[byte >> 4];
        made += literal("0123456789abcdef")[byte & 15];
    }
    return made;
}
std::string id_of(const std::string& bytes) {
    return "{\"sha256\":\"" + sha256(bytes) + "\",\"size\":" + std::to_string(bytes.size()) + "}";
}

const std::string IMAGE = "an image", DATA = IMAGE + "unpacked";

// A tree of IMAGE with a data file, whose second item is unpacked to what lies behind the image
std::string tree_with_data(const std::string& image, const std::string& data) {
    return start("tree", ",\"image\":" + id_of(image) + ",\"data\":" + id_of(data)) + root(IMAGE.size())
        + item("0.0", "padding", 0, 0, 5, {{0, 5}}, ",\"packing\":\"xor\",\"inner\":{\"at\":8,\"size\":"
               + std::to_string(data.size() - IMAGE.size()) + "}") + DONE;
}

void test_data_file() {
    const std::string text = tree_with_data(IMAGE, DATA);
    Held held;
    REFUSES_WITH(held, text, "the data file is missing");
    const TestFile data("data", DATA);
    held.data_name = data.name();
    ACCEPTS_WITH(held, text);
    REFUSES_WITH(held, tree_with_data("an imagE", DATA), "doesn't begin with the image");
    REFUSES_WITH(held, tree_with_data(IMAGE, IMAGE + "unpackeD"), "another hash");
    REFUSES_WITH(held, tree_with_data(IMAGE, DATA + "x"), "another size");
    REFUSES_WITH(held, tree_with_data(IMAGE, IMAGE + "unpacke"), "another size");
    // The size has to be that of the image and of all `inner`
    REFUSES_WITH(held, replaced(text, "\"at\":8,\"size\":8", "\"at\":8,\"size\":7"), "the data of all `inner`");
    const std::string without_inner = start("tree", ",\"image\":" + id_of(IMAGE) + ",\"data\":" + id_of(DATA))
        + root(IMAGE.size()) + DONE;
    REFUSES_WITH(held, without_inner, "the data of all `inner`");
    // A tree with a problem has no items, so only the image can be in its data file
    const std::string problem = "{\"kind\":\"problem\",\"text\":\"a\"}\n"
        "{\"kind\":\"end\",\"exit\":\"wrong-file\",\"exit_code\":1}\n";
    const std::string only_image = start("tree", ",\"image\":" + id_of(IMAGE) + ",\"data\":" + id_of(IMAGE)) + problem;
    REFUSES_WITH(held, start("tree", ",\"image\":" + id_of(IMAGE) + ",\"data\":" + id_of(DATA)) + problem,
                 "the data of all `inner`");
    REFUSES_WITH(held, only_image, "another size");
    REFUSES_WITH(Held(), only_image, "the data file is missing");
    const TestFile bytes("image", IMAGE);
    held.data_name = bytes.name();
    ACCEPTS_WITH(held, only_image);
    held.data_name = data.name();
    // One input can have only one stream with data. Any `start` before counts, also that of a refused stream
    CHECK(read(text + text, held).streams.size() == 2 && !read(text + text, held).streams[1].is_accepted);
    const std::string refused = replaced(text, "\"version\":1", "\"version\":2");
    CHECK(!read(refused + text, held).streams[1].is_accepted);
    CHECK(read(tree("") + text, held).streams[1].is_accepted);
    held.data_name = ".";
    REFUSES_WITH(held, text, "no regular file");
#ifndef _WIN32
    // This may not wait until somebody writes into it
    if (mkfifo("utef-test-pipe", 0600) == 0) {
        held.data_name = "utef-test-pipe";
        REFUSES_WITH(held, text, "no regular file");
        std::remove("utef-test-pipe");
    }
#endif
}

void test_reading_a_tree() {
    std::shared_ptr<const Finder> finder;
    bool has_data = false;
    std::string why;
    const std::string text = tree_with_data(IMAGE, DATA);
    const TestFile file("tree.utef", text + "something behind it"), data("tree.utef.data", DATA);
    CHECK(read_tree(file.name(), finder, has_data, why) && has_data && finder->tree().size() == 2);
    const TestFile without("other.utef", tree(""));
    CHECK(read_tree(without.name(), finder, has_data, why) && !has_data);
    const TestFile refused("refused.utef", tree("x\n")), empty("empty.utef", ""), other("findings.utef",
                                                                                        start("findings") + DONE);
    CHECK(!read_tree(refused.name(), finder, has_data, why) && !read_tree(empty.name(), finder, has_data, why));
    CHECK(!read_tree(other.name(), finder, has_data, why) && !read_tree("utef-test-nothing", finder, has_data, why));
    const TestFile problem("problem.utef", start("tree") + "{\"kind\":\"problem\",\"text\":\"a\"}\n"
                           "{\"kind\":\"end\",\"exit\":\"wrong-file\",\"exit_code\":1}\n");
    CHECK(!read_tree(problem.name(), finder, has_data, why) && why == "the tree has no items");
    FileId image;
    const TestFile bytes("image", IMAGE);
    CHECK(read_image(bytes.name(), image, why) && image.size == IMAGE.size());
    CHECK(!read_image("utef-test-nothing", image, why) && !read_image(".", image, why));
    CHECK(!read_image(std::string("utef-test-image\0x", 17), image, why));
}

void test_image() {
    const Held held = hold(tree(item("0.0", "file", 0, 0, 50, {{0, 50}})));
    const std::string points = message(",\"item\":" + pointing({{0, 50}}, "file"));
    const std::string findings = start("findings") + points + DONE;
    const std::string other = replaced(findings, ZEROS, std::string(63, '0') + "1");
    CHECK(found_in(findings, held) == "2: 0.0" && found_in(findings, Held()) == "nothing looked for");
    // Another image than the one at hand refuses each content, by its hash and by its size
    REFUSES_WITH(held, other, "another image");
    REFUSES_WITH(held, replaced(findings, "\"size\":1000", "\"size\":1001"), "another image");
    REFUSES_WITH(held, tree("", 1001), "another image");
    ACCEPTS_WITH(held, tree(""));
    // A tree without its image: no items can be looked up, so a report that points to one is refused. All else is read
    // without looking for items
    Held only_tree = held;
    only_tree.has_image = false;
    REFUSES_WITH(only_tree, findings, "not at hand");
    REFUSES_WITH(only_tree, start("run") + "{\"kind\":\"module\",\"id\":1,\"role\":\"main\",\"item\":"
                 + pointing({{0, 50}}, "file") + "}\n" + DONE, "not at hand");
    CHECK(found_in(start("findings") + message("") + DONE, only_tree) == "nothing looked for");
    CHECK(found_in(start("run", "") + DONE, only_tree) == "nothing looked for");
    const std::string keep = start("changes") + "{\"kind\":\"change\",\"do\":\"keep\",\"item\":"
        + pointing({{1, 1}}, "file") + "}\n{\"kind\":\"end\"}\n";
    CHECK(found_in(keep, only_tree) == "nothing looked for" && found_in(keep, Held()) == "nothing looked for");
    REFUSES_WITH(held, keep, "no item fits");
    ACCEPTS_WITH(only_tree, tree(""));
    // The image without a tree of it: it is compared, and no items are looked for
    Held only_image;
    only_image.has_image = true;
    only_image.image = held.image;
    CHECK(found_in(findings, only_image) == "nothing looked for" && found_in(keep, only_image) == "nothing looked for");
    REFUSES_WITH(only_image, other, "another image");
    // The image and a tree of another one
    Held mixed = held;
    mixed.image.sha256[31] = 1;
    CHECK(found_in(other, mixed) == "nothing looked for");
    REFUSES_WITH(mixed, findings, "another image");
}

void test_list() {
    const std::string first = start("changes") + "{\"kind\":\"end\"}\n";
    const auto facts_of_list = [](const std::string& text) {
        Held held;
        std::string why;
        MemoryInput input(view_of(text));
        held.has_list = read_list(input, held.list, why);
        CHECK(held.has_list);
        return held;
    };
    const auto outcome = [](const std::string& form, const std::string& hash) {
        return start("outcome", "," + image() + ",\"plan\":true,\"list\":{\"form\":\"" + form + "\""
                     + (hash.empty() ? "" : ",\"sha256\":\"" + hash + "\"") + "}") + DONE;
    };
    const std::string wrong = "another list", several = "several streams";
    const Held one = facts_of_list(first);
    ACCEPTS_WITH(one, outcome("utef", sha256(first)));
    ACCEPTS_WITH(one, outcome("utef", ""));
    ACCEPTS_WITH(one, outcome("text", sha256(first)));
    REFUSES_WITH(one, outcome("utef", ZEROS), wrong);
    REFUSES_WITH(one, outcome("text", ZEROS), wrong);
    ACCEPTS_WITH(Held(), outcome("utef", ZEROS));
    // What lies behind the only stream has no part in its hash, but in that of the whole file
    const Held behind = facts_of_list(first + "x\n" + first);
    ACCEPTS_WITH(behind, outcome("utef", sha256(first)));
    ACCEPTS_WITH(behind, outcome("text", sha256(first + "x\n" + first)));
    REFUSES_WITH(behind, outcome("text", sha256(first)), wrong);
    const Held two = facts_of_list(first + first);
    REFUSES_WITH(two, outcome("utef", sha256(first)), several);
    REFUSES_WITH(two, outcome("utef", ""), several);
    ACCEPTS_WITH(two, outcome("text", sha256(first + first)));
    // Also if the first of them is refused, or the second one is cut off
    REFUSES_WITH(facts_of_list(replaced(first, "utef", "other") + first), outcome("utef", ""), several);
    REFUSES_WITH(facts_of_list(first + start("changes")), outcome("utef", ""), several);
    // Something that is no whole stream has no hash of this form
    const Held text = facts_of_list("insert before 0.1 a.bin\n"), cut = facts_of_list(start("changes") + first);
    ACCEPTS_WITH(text, outcome("text", sha256("insert before 0.1 a.bin\n")));
    REFUSES_WITH(text, outcome("utef", sha256("insert before 0.1 a.bin\n")), wrong);
    ACCEPTS_WITH(text, outcome("utef", ""));
    REFUSES_WITH(cut, outcome("utef", sha256(start("changes"))), wrong);
    // Lines that can't be read are a part of the hash too
    const std::string unread = start("changes") + "{" + std::string(1048576, ' ') + "}\n" + "{\"kind\":\"end\"}\n";
    ACCEPTS_WITH(facts_of_list(unread), outcome("utef", sha256(unread)));
}

}  // namespace

void test_held() {
    test_data_file();
    test_reading_a_tree();
    test_image();
    test_list();
}
