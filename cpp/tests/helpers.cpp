// SPDX-License-Identifier: BSD-2-Clause
#include "helpers.h"

#include <cstdio>

using namespace utef;

namespace {
unsigned checks = 0;
unsigned failures = 0;
}

const std::string DONE = "{\"kind\":\"end\",\"exit\":\"done\",\"exit_code\":0}\n";

void check(bool is_right, const std::string& what, const char* file, int line) {
    ++checks;
    if (!is_right) {
        ++failures;
        std::printf("%s:%d: %s\n", file, line, what.c_str());
    }
}

void check_reason(const std::string& reason, const std::string& wanted, const char* file, int line) {
    check(reason.find(wanted) != std::string::npos,
          "wanted \"" + wanted + "\", and it is " + (reason.empty() ? "accepted" : "\"" + reason + "\""), file, line);
}

unsigned count_of_checks() { return checks; }
unsigned count_of_failures() { return failures; }

Said read(const std::string& text, const Held& held) {
    MemoryInput input(view_of(text));
    Reader reader(input, held);
    Said said;
    for (;;) {
        Result result;
        switch (reader.next(result)) {
        case Reader::Status::Stream:
            said.streams.push_back(result);
            break;
        case Reader::Status::Behind:
            said.has_behind = true;
            break;
        case Reader::Status::Finished:
            return said;
        case Reader::Status::Failed:
            check(false, "the reader failed", __FILE__, __LINE__);
            return said;
        }
    }
}

std::string reason_for(const std::string& text, const Held& held) {
    const Said said = read(text, held);
    if (said.streams.size() != 1 || said.has_behind) {
        return "not one stream, but " + std::to_string(said.streams.size());
    }
    return said.streams[0].is_accepted ? "" : said.streams[0].reason;
}

Held hold(const std::string& text) {
    const Said said = read(text);
    Held held;
    CHECK(said.streams.size() == 1 && said.streams[0].is_accepted && said.streams[0].tree);
    if (said.streams.size() == 1 && said.streams[0].tree) {
        held.finder = std::make_shared<const Finder>(said.streams[0].tree);
        held.image = held.finder->tree().image();
        held.has_image = true;
    }
    return held;
}

std::string found_in(const std::string& text, const Held& held) {
    const Said said = read(text, held);
    if (said.streams.size() != 1 || !said.streams[0].is_accepted) {
        return said.streams.empty() ? "no stream" : said.streams[0].reason;
    }
    const Result& result = said.streams[0];
    std::string made = result.has_found ? "" : "nothing looked for";
    for (const Found& entry : result.found) {
        made += (made.empty() ? "" : "; ") + std::to_string(entry.line) + ":";
        for (std::size_t i = 0; i < entry.count; ++i) {
            made += " " + result.finder->tree().path_of(result.item_of(entry, i));
        }
    }
    return made;
}

std::string repeated(const std::string& piece, std::size_t times) {
    std::string made;
    for (std::size_t i = 0; i < times; ++i) {
        made += piece;
    }
    return made;
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
    const std::size_t at = text.find(from);
    CHECK(at != std::string::npos);
    return at == std::string::npos ? text : text.replace(at, from.size(), to);
}

std::string image(std::uint64_t size) {
    return "\"image\":{\"sha256\":\"" + std::string(ZEROS) + "\",\"size\":" + std::to_string(size) + "}";
}

std::string start(const std::string& content, const std::string& more) {
    return "{\"kind\":\"start\",\"format\":\"utef\",\"version\":1,\"content\":\"" + content
        + "\",\"program\":\"Test\",\"program_version\":\"1\"" + more + "}\n";
}

std::string message(const std::string& more) {
    return "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"A-1\",\"text\":\"Something\"" + more + "}\n";
}

std::string ranges(const std::vector<At>& all) {
    std::string made;
    for (const At& one : all) {
        made += (made.empty() ? "{\"at\":" : ",{\"at\":") + std::to_string(one.at) + ",\"size\":"
            + std::to_string(one.size) + "}";
    }
    return "[" + made + "]";
}

std::string pointing(const std::vector<At>& place, const std::string& type, const std::string& more) {
    return "{\"place\":" + ranges(place) + ",\"type\":\"" + type + "\"" + more + "}";
}

std::string item(const std::string& path, const std::string& kind, std::uint64_t at, std::uint64_t header,
                 std::uint64_t body, const std::vector<At>& place, const std::string& more) {
    static const std::string FILE = "\"subtype\":\"raw\",\"number\":1,", SECTION = "\"subtype\":\"raw\",\"number\":25,";
    const std::string needed = kind == "file" ? FILE : kind == "section" ? SECTION
        : kind == "volume" ? "\"subtype\":\"ffs2\"," : kind == "image" ? "\"subtype\":\"uefi\","
        : kind == "padding" ? "\"subtype\":\"zero\"," : "";
    return "{\"kind\":\"item\",\"path\":\"" + path + "\",\"type\":\"" + kind + "\"," + needed + "\"at\":"
        + std::to_string(at) + ",\"header\":" + std::to_string(header) + ",\"body\":" + std::to_string(body)
        + ",\"place\":" + ranges(place) + more + "}\n";
}

std::string root(std::uint64_t size) { return item("0", "image", 0, 0, size, {{0, size}}); }

std::string tree(const std::string& items, std::uint64_t size) {
    return start("tree", "," + image(size)) + root(size) + items + DONE;
}
