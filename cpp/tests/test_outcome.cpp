// SPDX-License-Identifier: BSD-2-Clause
#include "helpers.h"

using namespace utef;

namespace {

const std::string LIST = ",\"list\":{\"form\":\"utef\"}";
const std::string NEW_IMAGE = ",\"new_image\":{\"sha256\":\"" + std::string(ZEROS) + "\",\"size\":500}";
const std::string ITEM = pointing({{0, 5}}, "file");

std::string end(const std::string& exit, const std::string& more = "") {
    return "{\"kind\":\"end\",\"exit\":\"" + exit + "\",\"exit_code\":1" + more + "}\n";
}
std::string outcome(const std::string& lines, const std::string& last = end("done", NEW_IMAGE)) {
    return start("outcome", "," + image() + LIST) + lines + last;
}
std::string line(const std::string& kind, const std::string& more) {
    return "{\"kind\":\"" + kind + "\"," + more + "}\n";
}

void test_lines() {
    const std::string remark = line("remark", "\"level\":\"info\",\"text\":\"a\",\"line\":1,\"items\":[" + ITEM + "]");
    ACCEPTS(outcome(remark));
    REFUSES(outcome(replaced(remark, "\"info\"", "\"warning\"")), "`level`");
    REFUSES(outcome(replaced(remark, "\"line\":1", "\"line\":0")), "`line`");
    REFUSES(outcome(replaced(remark, "[" + ITEM + "]", "[]")), "`items`");
    REFUSES(outcome(replaced(remark, "[" + ITEM + "]", "[7]")), "`items`");
    REFUSES(outcome(replaced(remark, "\"text\":\"a\",", "")), "`text`");
    const std::string without_list = start("outcome") + remark + end("done", NEW_IMAGE);
    REFUSES(without_list, "no `list`");
    ACCEPTS(replaced(without_list, "\"line\":1,", ""));

    ACCEPTS(outcome(line("resolved", "\"line\":1,\"items\":[" + ITEM + "," + ITEM + "]")));
    REFUSES(outcome(line("resolved", "\"line\":1")), "`items` is missing");
    REFUSES(outcome(line("resolved", "\"items\":[" + ITEM + "]")), "`line` is missing");

    ACCEPTS(outcome(line("note", "\"text\":\"a\",\"item\":" + ITEM)));
    REFUSES(outcome(line("note", "\"text\":\"a\",\"line\":1")), "`line`");
    ACCEPTS(outcome(line("log", "\"result\":\"changed\",\"text\":\"a\",\"packed_size\":1,\"causes\":[" + ITEM + "]")));
    REFUSES(outcome(line("log", "\"result\":\"changed\",\"text\":\"a\",\"packed_size\":0")), "`packed_size`");
    REFUSES(outcome(line("log", "\"result\":\"Eaten\",\"text\":\"a\"")), "`result`");
    REFUSES(outcome(line("log", "\"result\":\"changed\",\"text\":\"a\",\"causes\":[]")), "`causes`");
    ACCEPTS(outcome(message("")));
}

void test_refusals_and_questions() {
    const auto refusal = [](const std::string& more) { return outcome(line("refusal", more), end("refused")); };
    ACCEPTS(refusal("\"reason\":\"not-parsed\""));
    ACCEPTS(refusal("\"reason\":\"build\",\"error\":\"no-room\",\"missing\":0,\"ways_out\":\"a\""));
    ACCEPTS(refusal("\"reason\":\"build\",\"error\":\"size-too-large\",\"missing\":7"));
    ACCEPTS(refusal("\"reason\":\"build\""));
    REFUSES(refusal("\"reason\":\"container\",\"error\":\"no-room\""), "`error`");
    REFUSES(refusal("\"reason\":\"build\",\"error\":\"overlapping\",\"missing\":7"), "`missing`");
    REFUSES(refusal("\"reason\":\"build\",\"missing\":7"), "`missing`");
    REFUSES(refusal("\"reason\":\"build\",\"error\":\"needs-version3\""), "`error`");
    ACCEPTS(refusal("\"reason\":\"build\",\"tried\":{\"text\":\"a\"},\"in_the_way\":{\"item\":" + ITEM + "}"));
    REFUSES(refusal("\"reason\":\"build\",\"tried\":{}"), "neither");
    REFUSES(refusal("\"reason\":\"build\",\"tried\":{\"other\":1}"), "neither");
    REFUSES(refusal("\"reason\":\"build\",\"tried\":[{\"text\":\"a\"}]"), "`tried`");

    const std::string open = line("question", "\"risk\":\"recovery\",\"text\":\"a\",\"allowed\":false");
    const std::string allowed = replaced(open, "false", "true");
    const std::string refused = line("refusal", "\"reason\":\"build\"");
    ACCEPTS(outcome(allowed));
    REFUSES(outcome(open), "`done` in spite of");
    REFUSES(outcome(refused), "`done` in spite of");
    ACCEPTS(outcome(open, end("open-questions")));
    REFUSES(outcome(allowed, end("open-questions")), "no open question");
    REFUSES(outcome(open + refused, end("open-questions")), "or a `refusal`");
    ACCEPTS(outcome(open + refused, end("refused")));
    REFUSES(outcome(open, end("refused")), "no line is a `refusal`");
    ACCEPTS(outcome(open + refused, end("ended-otherwise")));
    ACCEPTS(outcome("", end("nothing-to-change")));
    REFUSES(outcome(replaced(open, ",\"allowed\":false", ""), end("open-questions")), "`allowed` is missing");
    REFUSES(outcome(replaced(open, "false", "0"), end("open-questions")), "`allowed`");
    REFUSES(outcome(replaced(open, "recovery", "a danger"), end("open-questions")), "`risk`");
    // An outcome with a `problem` has no such lines
    const std::string problem = line("problem", "\"text\":\"a\"");
    REFUSES(outcome(problem, end("refused")), "no line is a `refusal`");
    REFUSES(outcome(problem, end("open-questions")), "no open question");
}

void test_new_image() {
    ACCEPTS(outcome(""));
    REFUSES(outcome("", end("done")), "`new_image` is missing");
    REFUSES(outcome("", end("nothing-to-change", NEW_IMAGE)), "`new_image` is there");
    const std::string plan = start("outcome", "," + image() + ",\"plan\":true");
    ACCEPTS(plan + end("done"));
    ACCEPTS(plan + end("nothing-to-change"));
    REFUSES(plan + end("done", NEW_IMAGE), "for a plan");
    REFUSES(replaced(plan, "true", "false") + end("done"), "`plan`");
    REFUSES(replaced(plan, "true", "1") + end("done"), "`plan`");

    const auto written = [](const std::string& value) {
        return line("log", "\"result\":\"changed\",\"text\":\"a\",\"written\":" + value);
    };
    ACCEPTS(outcome(written(ranges({{0, 5}, {490, 10}, {500, 0}, {0, 5}}))));
    REFUSES(outcome(written(ranges({{490, 11}, {0, 5}}))), "behind the new image");
    REFUSES(outcome(written("[]")), "`written`");
    REFUSES(outcome(written(ranges({{0, 5}})), end("wrong-file")), "no `new_image`");
    REFUSES(plan + written(ranges({{0, 5}})) + end("done"), "no `new_image`");
}

void test_found() {
    const Held held = hold(tree(item("0.0", "file", 0, 0, 50, {{0, 50}})
                                + item("0.1", "file", 50, 0, 50, {{50, 50}})));
    const std::string one = pointing({{0, 50}}, "file"), other = pointing({{60, 5}}, "section");
    const std::string all = start("outcome", "," + image() + LIST)
        + line("resolved", "\"line\":1,\"items\":[" + one + "," + other + "," + one + "]")
        + line("remark", "\"level\":\"info\",\"text\":\"a\"")
        + line("question", "\"risk\":\"recovery\",\"text\":\"a\",\"allowed\":true,"
                           "\"items\":[{\"text\":\"a\"},{\"item\":" + other + "}]")
        + line("question", "\"risk\":\"recovery\",\"text\":\"a\",\"allowed\":true,\"items\":[{\"text\":\"a\"}]")
        + line("log", "\"result\":\"changed\",\"text\":\"a\",\"causes\":[" + one + "]")
        + line("log", "\"result\":\"changed\",\"text\":\"a\",\"item\":" + one)
        + line("note", "\"text\":\"a\",\"item\":" + pointing({{500, 5}}, "file"))
        + line("refusal", "\"reason\":\"build\",\"tried\":{\"item\":" + one + "}") + end("wrong-file");
    CHECK(found_in(all, held) == "2: 0.0 0.1 0.0; 4: 0.1; 7: 0.0; 8: 0");
    CHECK(found_in(all, Held()) == "nothing looked for");
}

}  // namespace

void test_outcome() {
    test_lines();
    test_refusals_and_questions();
    test_new_image();
    test_found();
}
