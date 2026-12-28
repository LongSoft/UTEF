// SPDX-License-Identifier: BSD-2-Clause
// What stands before, between and behind streams, and the lines that all of them have
#include "helpers.h"

#include "utef/bounds.h"

using namespace utef;

namespace {

// `+` for each accepted stream, `-` for each refused one, and `?` if something is behind the last one
std::string signs(const std::string& text) {
    const Said said = read(text);
    std::string made;
    for (const Result& one : said.streams) {
        made += one.is_accepted ? '+' : '-';
    }
    return made + (said.has_behind ? "?" : "");
}

const std::string START = start("findings"), GOOD = START + DONE;
const std::string BAD = START + "{\"kind\":\"nothing\"}\n" + DONE;  // Refused for its content
const std::string UNREAD = "{\"a\":1e2}\n";                         // Breaks a token rule

void test_order() {
    CHECK(signs("").empty() && signs(GOOD) == "+" && signs(GOOD + GOOD) == "++" && signs(GOOD + BAD + GOOD) == "+-+");
    // Without an end
    CHECK(signs(START) == "-" && signs(GOOD + START) == "+-" && signs(START + message("")) == "-");
    CHECK(signs(START + GOOD) == "-" && signs(START + START + DONE + GOOD) == "-");
    // A `start` in a stream that is refused already breaks it up too
    CHECK(signs(START + "{\"kind\":\"nothing\"}\n" + GOOD + GOOD) == "-");
    // Lines before the first `start`
    CHECK(signs(DONE) == "-" && signs(DONE + GOOD) == "-" && signs(message("") + GOOD) == "-");
    CHECK(signs(UNREAD + GOOD) == "-" && signs("\n" + GOOD) == "-" && signs("\xef\xbb\xbf" + GOOD) == "-");
    // Lines behind an `end`
    CHECK(signs(GOOD + "\n") == "+?" && signs(GOOD + "x") == "+?" && signs(GOOD + DONE) == "+?");
    CHECK(signs(GOOD + message("") + GOOD) == "+?" && signs(GOOD + UNREAD + GOOD) == "+?");
    CHECK(signs(BAD + "\n" + GOOD) == "-?" && signs(GOOD + "{\"kind\":\"start\"}") == "+?");
}

void test_framing() {
    const std::string line = message("");
    const std::string without_feed = line.substr(0, line.size() - 1);
    CHECK(signs(START + line + DONE + GOOD) == "++");
    for (const std::string& broken : {" " + line, without_feed + " \n", without_feed + "\r\n", std::string("\n"),
                                      std::string("  \n"), "\xef\xbb\xbf" + line, std::string("[]\n"),
                                      std::string("{\"a\":\r1}\n"), std::string("{\"a\":1\n"), std::string("}\n")}) {
        CHECK(signs(START + broken + DONE + GOOD) == "-");
        CHECK(signs(GOOD + START + broken + DONE + GOOD) == "+-");
        CHECK(signs(GOOD + broken + GOOD) == "+?");
        CHECK(signs(broken + GOOD) == "-");
    }
    // The last line needs its line feed
    CHECK(signs(GOOD.substr(0, GOOD.size() - 1)) == "-");
    CHECK(signs(GOOD + START.substr(0, START.size() - 1)) == "+?");
    // A line that breaks a token rule refuses its own stream only, and is neither a `start` nor an `end`
    CHECK(signs(START + UNREAD + DONE + GOOD) == "-+");
    CHECK(signs(START + "{\"kind\":\"end\",\"exit\":\"done\",\"exit_code\":1e2}\n" + DONE + GOOD) == "-+");
    CHECK(signs(START + "{\"kind\":\"end\",\"exit\":\"done\",\"exit_code\":1e2}\n" + GOOD) == "-");
    CHECK(signs(START + "{\"kind\":\"start\",\"kind\":\"start\"}\n" + DONE + GOOD) == "-+");
    CHECK(signs(START + "{\"a\":\"\xff\"}\n" + DONE + GOOD) == "-+");
    CHECK(signs("{\"a\":1e2,\"kind\":\"start\"}\n" + DONE) == "-");
    // One whose values are wrong is a `start` or an `end` all the same
    CHECK(signs(START + "{\"kind\":\"end\",\"exit\":7}\n" + GOOD) == "-+");
    CHECK(signs("{\"kind\":\"start\"}\n" + DONE + GOOD) == "-+");
    CHECK(signs(START + "{\"kind\":\"start\"}\n" + DONE + GOOD) == "-");
    CHECK(signs(START + "{\"\\u006bind\":\"\\u0065nd\",\"exit\":\"done\",\"exit_code\":0}\n" + GOOD) == "++");
}

void test_small_reads() {
    // The same input in pieces of any size says the same
    class Slowly : public Input {
    public:
        Slowly(View<char> bytes, std::size_t piece) : input_(bytes), piece_(piece) {}
        Got read(std::vector<char>& bytes, std::size_t most, std::size_t& got) override {
            return input_.read(bytes, most < piece_ ? most : piece_, got);
        }

    private:
        MemoryInput input_;
        std::size_t piece_;
    };
    const std::string text = GOOD + BAD + START + message("") + DONE + "x";
    for (std::size_t piece = 1; piece < 300; ++piece) {
        Slowly input(view_of(text), piece);
        const Held held;
        Reader reader(input, held);
        std::string made;
        Result result;
        for (Reader::Status status = reader.next(result); status != Reader::Status::Finished;
             status = reader.next(result)) {
            made += status == Reader::Status::Behind ? '?' : result.is_accepted ? '+' : '-';
        }
        CHECK(made == "+-+?");
        CHECK(reader.next(result) == Reader::Status::Finished);
    }
}

void test_failures() {
    class Failing : public Input {
    public:
        explicit Failing(bool throws) : throws_(throws) {}
        Got read(std::vector<char>& bytes, std::size_t, std::size_t& got) override {
            if (throws_) {
                throw 1;
            }
            got = 1;
            bytes[0] = '{';
            return ++reads_ > 3 ? Got::Failed : Got::Bytes;
        }

    private:
        bool throws_;
        int reads_ = 0;
    };
    for (const bool throws : {false, true}) {
        Failing input(throws);
        const Held held;
        Reader reader(input, held);
        Result result;
        CHECK(reader.next(result) == Reader::Status::Failed && reader.next(result) == Reader::Status::Finished);
    }
}

void test_listener() {
    class Counting : public Listener {
    public:
        void take_line(std::uint64_t number, const json::Document& line) override {
            numbers += std::to_string(number) + string_of(line.root().find(literal("kind")).text()) + " ";
        }
        std::string numbers;
    };
    Counting counting;
    const std::string text = GOOD + START + message("") + UNREAD + DONE;
    MemoryInput input(view_of(text));
    const Held held;
    Reader reader(input, held);
    reader.set_listener(&counting);
    Result result;
    while (reader.next(result) != Reader::Status::Finished) {
    }
    CHECK(counting.numbers == "1start 2end 1start 2message ");
}

void test_start() {
    const std::string plain = start("findings");
    const auto with = [&plain](const std::string& from, const std::string& to) {
        return replaced(plain, from, to) + DONE;
    };
    ACCEPTS(plain + DONE);
    REFUSES(with("\"utef\"", "\"UTEF\""), "`format`");
    REFUSES(with("\"format\":\"utef\",", ""), "`format` is missing");
    REFUSES(with("\"version\":1", "\"version\":2"), "later than version 1");
    REFUSES(with("\"version\":1", "\"version\":0"), "`version`");
    REFUSES(with("\"version\":1", "\"version\":\"1\""), "`version`");
    REFUSES(with("\"version\":1,", ""), "`version` is missing");
    REFUSES(with("\"findings\"", "\"Findings\""), "`content`");
    REFUSES(with("\"program\":\"Test\",", ""), "`program`");
    REFUSES(with(",\"program_version\":\"1\"", ""), "`program");
    REFUSES(with("\"program\":\"Test\",\"program_version\":\"1\",", ""), "`program` is missing");
    REFUSES(with("\"Test\"", "\"\""), "`program`");
    REFUSES(with(ZEROS, "00"), "`sha256`");
    REFUSES(with(ZEROS, std::string(64, 'A')), "`sha256`");
    REFUSES(with(",\"size\":1000", ""), "`size` is missing");
    ACCEPTS(with("\"size\":1000", "\"size\":4294967296"));
    REFUSES(with("\"size\":1000", "\"size\":4294967297"), "`size`");
    // Fields that nobody knows are skipped, also in objects, and nine names are not
    ACCEPTS(with("\"size\":1000", "\"size\":1000,\"more\":null,\"module\":7"));
    ACCEPTS(with("\"version\":1", "\"version\":1,\"made_with\":[],\"x-a\":null,\"exit\":0"));
    REFUSES(with("\"version\":1", "\"version\":1,\"line\":1"), "`line`");
    REFUSES(with("\"version\":1", "\"version\":1,\"new_image\":1"), "`new_image`");
    REFUSES(with("\"version\":1", "\"version\":1,\"module\":1"), "`module`");
    REFUSES(with("\"version\":1", "\"version\":1,\"continues\":1"), "`continues`");
    REFUSES(with("\"version\":1", "\"version\":1,\"alignment\":1"), "`alignment`");
    REFUSES(with("\"version\":1", "\"version\":1,\"list\":{\"form\":\"text\"}"), "`list`");
    REFUSES(with("\"version\":1", "\"version\":1,\"plan\":true"), "`plan`");
    REFUSES(with("\"image\"", "\"data\""), "`data`");
}

void test_end() {
    const auto with_end = [](const std::string& end) { return start("findings") + "{\"kind\":\"end\"" + end + "}\n"; };
    ACCEPTS(with_end(",\"exit\":\"done\",\"exit_code\":0"));
    ACCEPTS(with_end(",\"exit\":\"ended-otherwise\",\"exit_code\":9007199254740991"));
    REFUSES(with_end(""), "`exit` is missing");
    REFUSES(with_end(",\"exit\":\"done\""), "`exit_code` is missing");
    REFUSES(with_end(",\"exit_code\":0"), "without `exit`");
    REFUSES(with_end(",\"exit\":\"fine\",\"exit_code\":0"), "`exit`");
    REFUSES(with_end(",\"exit\":\"done\",\"exit_code\":0,\"image\":1"), "`image`");
    REFUSES(with_end(",\"exit\":\"done\",\"exit_code\":0,\"new_image\":{\"sha256\":\"" + std::string(ZEROS)
                     + "\",\"size\":1}"), "`new_image`");
    REFUSES(start("findings", "") + DONE, "names no image");
}

void test_problem() {
    const std::string problem = "{\"kind\":\"problem\",\"text\":\"No file\"}\n";
    const std::string failed = "{\"kind\":\"end\",\"exit\":\"wrong-file\",\"exit_code\":5}\n";
    for (const char* const content : {"tree", "findings", "outcome", "run"}) {
        ACCEPTS(start(content, "") + problem + failed);
        ACCEPTS(start(content) + problem + failed);
        REFUSES(start(content) + problem + DONE, "in spite of a `problem`");
        REFUSES(start(content) + problem + problem + failed, "behind a `problem`");
        REFUSES(start(content) + problem + "{\"kind\":\"end\"}\n", "`exit`");
    }
    REFUSES(start("findings") + message("") + problem + failed, "directly behind `start`");
    REFUSES(start("findings") + problem + message("") + failed, "behind a `problem`");
    REFUSES(start("findings") + "{\"kind\":\"problem\"}\n" + failed, "`text` is missing");
    REFUSES(start("changes") + problem + "{\"kind\":\"end\"}\n", "not finished");
}

void test_kinds_and_messages() {
    REFUSES(START + "{\"text\":\"a\"}\n" + DONE, "no `kind`");
    REFUSES(START + "{\"kind\":1}\n" + DONE, "no `kind`");
    REFUSES(START + "{\"kind\":\"Message\"}\n" + DONE, "isn't known");
    REFUSES(START + root() + DONE, "doesn't belong");
    REFUSES(start("tree") + "{\"kind\":\"state\"}\n" + DONE, "doesn't belong");
    REFUSES(start("changes") + message("") + "{\"kind\":\"end\"}\n", "doesn't belong");

    ACCEPTS(START + message(",\"made_with\":1,\"file\":\"\"") + DONE);
    REFUSES(START + message(",\"module\":1") + DONE, "`module`");
    REFUSES(START + message(",\"line\":1") + DONE, "`line`");
    REFUSES(START + replaced(message(""), "\"info\"", "\"bad\"") + DONE, "`level`");
    REFUSES(START + replaced(message(""), "A-1", "A 1") + DONE, "`code`");
    REFUSES(START + replaced(message(""), "Something", "") + DONE, "`text`");
    REFUSES(START + replaced(message(""), "\"Something\"", "null") + DONE, "`text`");
    ACCEPTS(START + message(",\"item\":" + pointing({{0, 5}}, "file")) + DONE);
    REFUSES(START + message(",\"item\":{}") + DONE, "`place` is missing");
    REFUSES(START + message(",\"item\":{\"path\":\"0\"}") + DONE, "`place` is missing");
    REFUSES(START + message(",\"item\":{\"place\":[{\"at\":0,\"size\":5}]}") + DONE, "`type` is missing");
    REFUSES(START + message(",\"item\":" + pointing({}, "file")) + DONE, "`place`");
    REFUSES(START + message(",\"item\":" + pointing({{0, 5}}, "files")) + DONE, "`type`");
    REFUSES(START + message(",\"item\":" + pointing({{0, 5}}, "file", ",\"guid\":\"\"")) + DONE, "`guid`");
    // The value of a path is ignored, and its form isn't
    ACCEPTS(START + message(",\"item\":" + pointing({{0, 5}}, "file", ",\"path\":\"7.7\"")) + DONE);
    REFUSES(START + message(",\"item\":" + pointing({{0, 5}}, "file", ",\"path\":\"00\"")) + DONE, "`path`");
    // The first range lies in the image, and the others are only numbers
    ACCEPTS(START + message(",\"item\":" + pointing({{1000, 0}}, "file")) + DONE);
    REFUSES(START + message(",\"item\":" + pointing({{1000, 1}}, "file")) + DONE, "behind the image");
    REFUSES(START + message(",\"item\":" + pointing({{1001, 0}}, "file")) + DONE, "behind the image");
    ACCEPTS(START + message(",\"item\":" + pointing({{0, 5}, {MAX_NUMBER, MAX_NUMBER}}, "file")) + DONE);
}

}  // namespace

void test_streams() {
    test_order();
    test_framing();
    test_small_reads();
    test_failures();
    test_listener();
    test_start();
    test_end();
    test_problem();
    test_kinds_and_messages();
}
