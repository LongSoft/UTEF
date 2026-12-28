// SPDX-License-Identifier: BSD-2-Clause
#include "helpers.h"

using namespace utef;

namespace {

const std::string GUID = "\"guid\":\"000000A1-1111-4111-8111-0000000000A1\"";
const std::string MAIN = "{\"kind\":\"module\",\"id\":1,\"role\":\"main\"}\n";

std::string run(const std::string& lines) { return start("run", "") + lines + DONE; }
// A run with one driver and one line about it
std::string with(const std::string& kind, const std::string& fields) {
    return run(MAIN + "{\"kind\":\"" + kind + "\"" + (fields.empty() ? "" : ",") + fields + "}\n");
}

void test_modules() {
    ACCEPTS(run(MAIN + "{\"kind\":\"module\",\"id\":2,\"role\":\"needed\",\"wanted_for\":" + GUID.substr(7) + "}\n"));
    REFUSES(with("module", "\"id\":2,\"role\":\"main\",\"wanted_for\":" + GUID.substr(7)), "`wanted_for`");
    REFUSES(with("module", "\"id\":1,\"role\":\"main\""), "same `id`");
    REFUSES(with("module", "\"id\":0,\"role\":\"main\""), "`id`");
    REFUSES(with("module", "\"id\":2,\"role\":\"other\""), "`role`");
    REFUSES(with("module", "\"id\":2"), "`role` is missing");
    REFUSES(with("module", "\"id\":2,\"role\":\"main\",\"module\":1"), "`module`");
    REFUSES(run("{\"kind\":\"service\",\"name\":\"a\",\"times\":1,\"module\":1}\n" + MAIN), "no line before");
    REFUSES(run(message(",\"module\":1")), "no line before");
    ACCEPTS(run(MAIN + message(",\"module\":1")));
    // The image has to be named as soon as a line points to an item
    const std::string about = message(",\"item\":" + pointing({{0, 1}}, "file"));
    REFUSES(run(about), "names no image");
    ACCEPTS(start("run") + about + DONE);
}

void test_calls() {
    const std::string entry = "\"module\":1,\"what\":\"entry\",", back = "\"ending\":\"returned\",\"status\":\"0x0\"";
    ACCEPTS(with("call", entry + back));
    ACCEPTS(with("call", entry + back + ",\"status_name\":\"success\",\"address\":\"0x1\""));
    ACCEPTS(with("call", entry + "\"ending\":\"fault\",\"reason\":\"a\""));
    REFUSES(with("call", entry + "\"ending\":\"returned\""), "needs `status`");
    REFUSES(with("call", entry + "\"ending\":\"loop\""), "needs `status`");
    REFUSES(with("call", entry + back + ",\"reason\":\"a\""), "needs `status`");
    REFUSES(with("call", entry + "\"ending\":\"loop\",\"reason\":\"a\",\"status\":\"0x0\""), "needs `status`");
    REFUSES(with("call", entry + "\"ending\":\"loop\",\"reason\":\"a\",\"status_name\":\"success\""), "`status_name`");
    REFUSES(with("call", entry + back + ",\"status_name\":\"Success\""), "`status_name`");
    REFUSES(with("call", entry + back + "," + GUID), "call of an entry");
    REFUSES(with("call", entry + back + ",\"number\":1"), "call of an entry");
    const std::string notified = "\"module\":1,\"what\":\"notification\",";
    const std::string handled = "\"module\":1,\"what\":\"handler\",";
    ACCEPTS(with("call", notified + GUID + "," + back));
    ACCEPTS(with("call", notified + GUID + ",\"number\":9007199254740991," + back));
    REFUSES(with("call", notified + back), "`guid` is missing");
    ACCEPTS(with("call", handled + back));
    ACCEPTS(with("call", handled + GUID + ",\"number\":1," + back));
    REFUSES(with("call", "\"what\":\"entry\"," + back), "`module` is missing");
}

void test_other_lines() {
    ACCEPTS(with("interface", GUID + ",\"change\":\"stand-in\""));
    ACCEPTS(with("interface", GUID + ",\"change\":\"called\",\"module\":1,\"provider\":1,\"function\":0,\"times\":0"));
    REFUSES(with("interface", GUID + ",\"change\":\"called\",\"provider\":2"), "`provider` is 2");
    REFUSES(with("interface", "\"change\":\"called\""), "`guid` is missing");
    ACCEPTS(with("variable", "\"module\":1," + GUID + ",\"name\":\"a\",\"change\":\"read\",\"bytes\":\"\""));
    REFUSES(with("variable", "\"module\":1," + GUID + ",\"name\":\"\",\"change\":\"read\""), "`name`");
    REFUSES(with("variable", "\"module\":1," + GUID + ",\"name\":\"a\",\"change\":\"found\""), "`change`");

    const std::string handler = "\"module\":1,\"function\":\"0x1\",\"how\":";
    ACCEPTS(with("handler", handler + "\"software\",\"number\":66"));
    ACCEPTS(with("handler", handler + "\"guid\"," + GUID));
    REFUSES(with("handler", handler + "\"guid\""), "`guid` is missing");
    REFUSES(with("handler", handler + "\"any\"," + GUID), "`guid` is there");
    REFUSES(with("handler", handler + "\"guid\",\"number\":1," + GUID), "`number`");
    REFUSES(with("handler", replaced(handler, "\"0x1\"", "1") + "\"any\""), "`function`");

    const std::string access = "\"module\":1,\"how\":\"run\",\"where\":\"buffer\",\"address\":\"0x1\",\"size\":0,"
                               "\"from\":\"0x1\",\"times\":0";
    ACCEPTS(with("access", access));
    for (const char* const field : {"\"module\":1,", "\"how\":\"run\",", "\"where\":\"buffer\",",
                                    "\"address\":\"0x1\",", "\"size\":0,", "\"from\":\"0x1\",", ",\"times\":0"}) {
        REFUSES(with("access", replaced(access, field, "")), "is missing");
    }

    ACCEPTS(with("code", "\"value\":\"0x1\",\"port\":\"0x80\""));
    REFUSES(with("code", "\"value\":\"0x1\""), "either `code_type` or `port`");
    REFUSES(with("code", "\"value\":\"0x1\",\"port\":\"0x80\",\"code_type\":\"0x80\""), "either `code_type` or `port`");
    REFUSES(with("code", "\"value\":\"0x1\",\"port\":\"0x80\",\"type\":\"0x80\""), "`type`");
    REFUSES(with("code", "\"value\":\"0x1\",\"port\":\"0x80\",\"module\":1"), "`module`");

    ACCEPTS(with("hob", "\"number\":65535,\"bytes\":\"\",\"module\":1"));
    REFUSES(with("hob", "\"number\":65536,\"bytes\":\"\""), "`number`");
    REFUSES(with("hob", "\"number\":1"), "`bytes` is missing");
    REFUSES(with("hob", "\"number\":1,\"bytes\":\"\",\"type\":1"), "`type`");
    REFUSES(with("service", "\"name\":\"a\""), "`times` is missing");
    ACCEPTS(with("made-up", "\"text\":\"a\",\"times\":2"));
    REFUSES(with("made-up", "\"text\":\"a\",\"times\":2,\"module\":1"), "`module`");
    const std::string state = "{\"kind\":\"state\",\"boot_mode\":\"0x0\",\"ignored_writes\":0,\"buffer\":\"\"}\n";
    ACCEPTS(run(state));
    REFUSES(run(state + state), "second `state`");
    REFUSES(run(replaced(state, "\"buffer\"", "\"module\":1,\"buffer\"")), "`module`");
    REFUSES(run(replaced(state, "\"ignored_writes\":0,", "")), "`ignored_writes` is missing");
}

void test_found() {
    const Held held = hold(tree(item("0.0", "file", 0, 0, 50, {{0, 50}})));
    const std::string about = pointing({{0, 50}}, "file");
    CHECK(found_in(start("run") + replaced(MAIN, "}", ",\"item\":" + about + "}")
                   + replaced(MAIN, "\"id\":1", "\"id\":2") + message(",\"item\":" + about) + DONE, held)
          == "2: 0.0; 4: 0.0");
    // Also if the stream names no image: then nothing in it points to an item
    CHECK(found_in(run(MAIN), held).empty());
}

}  // namespace

void test_run() {
    test_modules();
    test_calls();
    test_other_lines();
    test_found();
}
