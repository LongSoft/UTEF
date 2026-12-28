// SPDX-License-Identifier: BSD-2-Clause
// Each limit, with the last value that is allowed and the first one that isn't
#include "helpers.h"

#include "utef/bounds.h"

using namespace utef;

namespace {

// A piece of text before many times the same line and one behind them, without having it all in memory
class Repeating : public Input {
public:
    Repeating(const std::string& first, const std::string& line, std::uint64_t times, const std::string& last)
        : now_(first), line_(line), last_(last), times_(times) {}

    Got read(std::vector<char>& bytes, std::size_t most, std::size_t& got) override {
        got = 0;
        while (got < most) {
            if (at_ == now_.size()) {
                if (times_) {
                    --times_;
                    now_ = line_;
                } else if (!last_.empty()) {
                    now_ = last_;
                    last_.clear();
                } else {
                    return got ? Got::Bytes : Got::End;
                }
                at_ = 0;
            }
            for (; got < most && at_ < now_.size(); ++at_) {
                bytes[got++] = now_[at_];
            }
        }
        return Got::Bytes;
    }

private:
    std::string now_, line_, last_;
    std::uint64_t times_;
    std::size_t at_ = 0;
};

std::string signs(Input& input) {
    const Held held;
    Reader reader(input, held);
    Result result;
    std::string made;
    for (Reader::Status status = reader.next(result); status != Reader::Status::Finished;
         status = reader.next(result)) {
        made += status == Reader::Status::Behind ? '?' : result.is_accepted ? '+' : '-';
    }
    return made;
}

const std::string FIRST = start("findings"), NEXT = FIRST + DONE;

void test_line_size() {
    const std::string line = message(",\"x-a\":[ ]");
    const auto padded = [&line](std::size_t size) {  // Without the line feed
        return replaced(line, "[ ]", "[" + std::string(size - line.size() + 2, ' ') + "]");
    };
    CHECK(padded(MAX_LINE_SIZE).size() == MAX_LINE_SIZE + 1);
    CHECK(reason_for(FIRST + padded(MAX_LINE_SIZE) + DONE).empty());
    CHECK(reason_for(FIRST + padded(MAX_LINE_SIZE + 1) + DONE) == "line 2: it is longer than 1048576 bytes");
    // Such a line refuses its stream, and not the next one. Its framing counts nevertheless
    const std::string longer = padded(3 * MAX_LINE_SIZE);
    CHECK(read(FIRST + longer + NEXT + NEXT).streams.size() == 1);  // The next `start` is in the same stream
    const Said said = read(FIRST + longer + DONE + NEXT);
    CHECK(said.streams.size() == 2 && !said.streams[0].is_accepted && said.streams[1].is_accepted);
    CHECK(read(FIRST + replaced(longer, "}\n", "} \n") + DONE + NEXT).streams.size() == 1);
    CHECK(read(FIRST + replaced(longer, "}\n", "\r}\n") + DONE + NEXT).streams.size() == 1);
    CHECK(read(NEXT + longer + NEXT).has_behind);
    // An `end` that is too long is none
    const std::string end = replaced(DONE, "}", std::string(MAX_LINE_SIZE, ' ') + "}");
    CHECK(read(FIRST + end + NEXT).streams.size() == 1 && read(FIRST + end + DONE + NEXT).streams.size() == 2);
}

void test_stream_size() {
    const std::string line = message("");
    {
        Repeating input(FIRST, line, MAX_STREAM_LINES - 2, DONE + NEXT);
        CHECK(signs(input) == "++");
    }
    {
        Repeating input(FIRST, line, MAX_STREAM_LINES - 1, DONE + NEXT);
        CHECK(signs(input) == "-+");  // The `end` is the line too many, and ends the stream all the same
    }
    // Lines of 1 MiB each with their line feed, and one that fills the rest up to the limit
    const std::string full = replaced(line, "\"Something\"", "\"Something\",\"x-a\":\""
                                      + std::string(1048576 - line.size() - 9, 'a') + "\"");
    CHECK(full.size() == 1048576);
    const std::size_t left = 1048576 - FIRST.size() - DONE.size();
    const std::string rest = replaced(line, "\"Something\"", "\"Something\",\"x-a\":\""
                                      + std::string(left - line.size() - 9, 'a') + "\"");
    {
        Repeating input(FIRST + rest, full, MAX_STREAM_SIZE / 1048576 - 1, DONE + NEXT);
        CHECK(signs(input) == "++");
    }
    {
        Repeating input(FIRST + rest, full, MAX_STREAM_SIZE / 1048576 - 1, replaced(DONE, "0}", "10}") + NEXT);
        CHECK(signs(input) == "-+");
    }
}

void test_depth() {
    const auto nested = [](std::size_t depth) {
        return FIRST + message(",\"x-a\":" + repeated("[", depth - 1) + repeated("]", depth - 1)) + DONE;
    };
    ACCEPTS(nested(MAX_DEPTH));
    REFUSES(nested(MAX_DEPTH + 1), "nested deeper");
    CHECK(read(nested(MAX_DEPTH + 1) + NEXT).streams.size() == 2);
}

void test_text() {
    const auto with = [](const std::string& text) { return FIRST + replaced(message(""), "Something", text) + DONE; };
    CHECK(reason_for(with(std::string(MAX_TEXT, 'a'))).empty());
    CHECK(!reason_for(with(std::string(MAX_TEXT + 1, 'a'))).empty());
    // Code points count, after escapes are resolved
    CHECK(reason_for(with(repeated("\xf0\x9f\x98\x80", MAX_TEXT))).empty());
    CHECK(!reason_for(with(repeated("\xf0\x9f\x98\x80", MAX_TEXT) + "a")).empty());
    CHECK(reason_for(with(repeated("\\ud83d\\ude00", MAX_TEXT))).empty());
    CHECK(!reason_for(with(repeated("\\u0061", MAX_TEXT + 1))).empty());
    // Not in a field that nobody knows
    CHECK(reason_for(FIRST + message(",\"other\":\"" + std::string(2 * MAX_TEXT, 'a') + "\"") + DONE).empty());
}

void test_places_and_paths() {
    const auto place = [](std::size_t count) {
        return FIRST + message(",\"item\":" + pointing(std::vector<At>(count, At(0, 5)), "file")) + DONE;
    };
    ACCEPTS(place(MAX_RANGES));
    REFUSES(place(MAX_RANGES + 1), "more than 32");
    const auto path = [](std::size_t rows) {
        const std::string more = ",\"path\":\"0" + repeated(".1", rows - 1) + "\"";
        return FIRST + message(",\"item\":" + pointing({{0, 5}}, "file", more)) + DONE;
    };
    ACCEPTS(path(MAX_ROWS));
    REFUSES(path(MAX_ROWS + 1), "`path`");

    // Items as deep as a path can say, and data unpacked as often as a place can say
    std::string items;
    for (std::size_t depth = 1; depth < MAX_ROWS; ++depth) {
        items += item("0" + repeated(".0", depth), "padding", depth, 0, 1000 - depth, {{depth, 1000 - depth}});
    }
    ACCEPTS(tree(items));
    std::string packed;
    std::vector<At> ranges;
    for (std::size_t depth = 1; depth <= MAX_RANGES + 1; ++depth) {
        ranges.push_back(At(0, 1000));
        packed += item("0" + repeated(".0", depth), "padding", (depth - 1) * 1000, 0, 1000, ranges,
                       ",\"packing\":\"xor\",\"inner\":{\"at\":" + std::to_string(depth * 1000) + ",\"size\":1000}");
        const std::string whole = tree(packed);
        if (depth <= MAX_RANGES) {
            ACCEPTS(whole);
        } else {
            REFUSES(whole, "more than 32");
        }
    }
}

void test_patches() {
    const std::string item = "\"item\":{\"guid\":\"000000A1-1111-4111-8111-0000000000A1\",\"number\":16}";
    const auto patch = [&item](std::size_t count, const std::string& one) {
        std::string patches = repeated(one + ",", count);
        patches.erase(patches.size() - 1);
        return "{\"kind\":\"change\",\"do\":\"patch\"," + item + ",\"patches\":[" + patches + "]}\n";
    };
    const auto changes = [](const std::string& lines) { return start("changes") + lines + "{\"kind\":\"end\"}\n"; };
    const std::string by_offset = "{\"offset\":0,\"write\":\"00\"}";
    const auto by_find = [](std::size_t bytes) {
        return "{\"find\":\"" + std::string(2 * bytes, 'a') + "\",\"write\":\"00\"}";
    };
    ACCEPTS(changes(patch(MAX_PATCHES, by_offset)));
    REFUSES(changes(patch(MAX_PATCHES + 1, by_offset)), "more than 64");
    ACCEPTS(changes(repeated(patch(MAX_PATCHES, by_offset), 64)));
    REFUSES(changes(repeated(patch(MAX_PATCHES, by_offset), 64) + patch(1, by_offset)), "more than 4096 patches");
    ACCEPTS(changes(patch(1, by_find(MAX_FIND_SIZE))));
    REFUSES(changes(patch(1, by_find(MAX_FIND_SIZE + 1))), "longer than 4096");
    ACCEPTS(changes(repeated(patch(64, by_find(MAX_FIND_SIZE)), 4)));
    REFUSES(changes(repeated(patch(64, by_find(MAX_FIND_SIZE)), 4) + patch(1, by_find(1))), "1048576 bytes in `find`");
}

}  // namespace

void test_limits() {
    test_line_size();
    test_stream_size();
    test_depth();
    test_text();
    test_places_and_paths();
    test_patches();
}
