// SPDX-License-Identifier: BSD-2-Clause
// The token rules, which hold in every field of a line, also in those that nobody knows
#include "helpers.h"

using namespace utef;

namespace {

std::string fault_of(const std::string& line) {
    json::Document document;
    std::string why;
    return document.parse(view_of(line), why) ? "" : why;
}

bool is_good(const std::string& value) { return fault_of("{\"x-a\":" + value + "}").empty(); }

std::string text_of(const std::string& value) {
    json::Document document;
    std::string why;
    const std::string line = "{\"x-a\":" + value + "}";
    return document.parse(view_of(line), why) ? string_of(document.root().first().text()) : "refused: " + why;
}

void test_numbers() {
    CHECK(is_good("0") && is_good("1") && is_good("10") && is_good("9007199254740991"));
    CHECK(!is_good("9007199254740992") && !is_good("99999999999999999999999999999999999999999"));
    CHECK(!is_good("-1") && !is_good("-0") && !is_good("+1") && !is_good("01") && !is_good("00"));
    CHECK(!is_good("1.0") && !is_good("1.") && !is_good(".5") && !is_good("1e2") && !is_good("1E2") && !is_good("0x1"));
    CHECK(fault_of("{\"a\":1e2}") == "the number 1e2 is not allowed");
}

void test_words() {
    CHECK(is_good("true") && is_good("false") && is_good("null"));
    CHECK(!is_good("True") && !is_good("NaN") && !is_good("Infinity") && !is_good("-Infinity") && !is_good("nul"));
    CHECK(!is_good("nulll") && !is_good("undefined") && !is_good("") && !is_good("'a'"));
}

void test_escapes() {
    CHECK(text_of("\"\"").empty() && text_of("\"a b\"") == "a b" && text_of("\"\x7f\"") == "\x7f");
    CHECK(text_of("\"\\\"\\\\\\/\\b\\f\\n\\r\\t\"") == "\"\\/\b\f\n\r\t");
    CHECK(text_of("\"\\u0061\\u00e9\\u20AC\"") == "a\xc3\xa9\xe2\x82\xac");
    CHECK(text_of("\"\\ud83d\\ude00\"") == "\xf0\x9f\x98\x80" && text_of("\"\\uDBFF\\uDFFF\"") == "\xf4\x8f\xbf\xbf");
    CHECK(text_of("\"\\u0000\"") == std::string(1, '\0'));
    CHECK(text_of("\"\xe2\x80\xa8\xc2\x85\"") == "\xe2\x80\xa8\xc2\x85");  // Line ends elsewhere, but not here
    CHECK(!is_good("\"\\ud800\"") && !is_good("\"\\udc00\"") && !is_good("\"\\ud800x\"") && !is_good("\"\\ud800\\n\""));
    CHECK(!is_good("\"\\ud800\\ud800\"") && !is_good("\"\\udc00\\ud800\"") && !is_good("\"\\ud800\\u0061\""));
    CHECK(!is_good("\"\\a\"") && !is_good("\"\\u12\"") && !is_good("\"\\u12g4\"") && !is_good("\"\\U0061\""));
    CHECK(!is_good("\"\t\"") && !is_good(std::string("\"\0\"", 3)) && !is_good("\"\x1f\""));
    CHECK(!is_good("\"a") && !is_good("\"\\") && !is_good("\"\\\"") && !is_good("\"\\u"));
    CHECK(!is_good("\"\xff\"") && !is_good("\"\xc3\"") && !is_good("\"\xed\xa0\x80\"") && !is_good("\"\xc0\xaf\""));
}

void test_structure() {
    CHECK(is_good("[]") && is_good("{}") && is_good("[1,[2],{\"a\":[]}]") && is_good("[ \t1 , 2\t]"));
    CHECK(!is_good("[1,]") && !is_good("[,1]") && !is_good("[1 2]") && !is_good("[1") && !is_good("[1}"));
    CHECK(!is_good("{\"a\":1,}") && !is_good("{\"a\"}") && !is_good("{\"a\" 1}") && !is_good("{a:1}"));
    CHECK(!is_good("{,}") && !is_good("{1:1}") && !is_good("/**/1") && !is_good("1//") && !is_good("\xef\xbb\xbf" "1"));
    CHECK(!is_good("\v1") && !is_good("\xc2\xa0" "1") && !is_good("[1;2]"));
    CHECK(fault_of("{}").empty() && !fault_of("{}{}").empty() && !fault_of("[]").empty() && !fault_of("").empty());
    CHECK(!fault_of("{} ").empty() && !fault_of("{").empty() && !fault_of("{\"a\":{}").empty());
}

void test_fields_twice() {
    CHECK(!fault_of("{\"a\":1,\"a\":2}").empty() && !fault_of("{\"a\":1,\"\\u0061\":2}").empty());
    CHECK(!is_good("[{\"b\":{\"a\":1,\"c\":1,\"a\":1}}]"));
    CHECK(is_good("[{\"a\":1},{\"a\":1}]") && is_good("{\"a\":{\"a\":{\"a\":1}}}") && is_good("{\"a\":1,\"A\":1}"));
    CHECK(!is_good("{\"\":1,\"\":2}") && is_good("{\"\":1}"));
    std::string many = "{";
    for (int i = 0; i < 1000; ++i) {
        many += "\"" + std::to_string(i) + "\":1,";
    }
    CHECK(is_good(many + "\"last\":1}") && !is_good(many + "\"517\":1}"));
}

void test_depth() {
    // The line itself is the first level
    const auto nested = [](std::size_t levels, const std::string& open, const std::string& close) {
        return "{\"x-a\":" + repeated(open, levels - 1) + "1" + repeated(close, levels - 1) + "}";
    };
    CHECK(fault_of(nested(64, "[", "]")).empty() && fault_of(nested(64, "{\"a\":", "}")).empty());
    CHECK(fault_of(nested(65, "[", "]")) == "it is nested deeper than 64 levels");
    CHECK(fault_of(nested(65, "{\"a\":", "}")) == "it is nested deeper than 64 levels");
    CHECK(!fault_of("{\"x-a\":" + repeated("[", 500000)).empty());
}

void test_document() {
    json::Document document;
    std::string why;
    const std::string line = "{\"a\":[1,\"b\",{\"c\":true}],\"d\":{}}";
    CHECK(document.parse(view_of(line), why));
    const json::Value list = document.root().find(literal("a"));
    CHECK(list.is(json::Type::Array) && list.number() == 3 && list.key() == literal("a"));
    CHECK(list.first().number() == 1 && list.first().next().text() == literal("b"));
    const json::Value last = list.first().next().next();
    CHECK(last.find(literal("c")).is(json::Type::True) && !last.next().exists() && !last.find(literal("d")).exists());
    const json::Value empty = document.root().find(literal("d"));
    CHECK(empty.is(json::Type::Object) && !empty.first().exists() && !empty.next().exists());
    CHECK(document.at(list.place()).number() == 3);
    CHECK(document.parse(literal("{}"), why) && !document.root().first().exists());
}

}  // namespace

void test_json() {
    test_numbers();
    test_words();
    test_escapes();
    test_structure();
    test_fields_twice();
    test_depth();
    test_document();
}
