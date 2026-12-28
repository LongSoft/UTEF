/* SPDX-License-Identifier: BSD-2-Clause */
/* The lines of a run, and which of their fields stand together */
#include "test.h"

/* A run in which the modules 1 and 9007199254740991 are named before the line */
static void with_line(doc *U_NONNULL d, const char *U_NONNULL line)
{
    doc_clear(d);
    start(d, "run", -1, "");
    doc_add(d, "{\"kind\":\"module\",\"id\":1,\"role\":\"main\"}\n");
    doc_add(d, "{\"kind\":\"module\",\"id\":9007199254740991,\"role\":\"needed\",\"wanted_for\":\"" GUID("1") "\"}\n");
    doc_add(d, "{\"kind\":%s}\n", line);
    end(d, "done");
}

static void good(const char *U_NONNULL line)
{
    doc d = {NULL, 0, 0};
    with_line(&d, line);
    EXPECT(&d, &nothing, "run");
    doc_free(&d);
}

static void bad(const char *U_NONNULL line, const char *U_NONNULL why)
{
    doc d = {NULL, 0, 0};
    with_line(&d, line);
    REFUSE(&d, &nothing, why);
    doc_free(&d);
}

#define ID(guid) ",\"guid\":\"" GUID(guid) "\""
#define CALL(what) "\"call\",\"module\":1,\"what\":\"" what "\""
#define RETURNED ",\"ending\":\"returned\",\"status\":\"0x0\""
#define HANDLER(how) "\"handler\",\"module\":1,\"function\":\"0x1\",\"how\":\"" how "\""

static void test_modules(void)
{
    good("\"module\",\"id\":2,\"role\":\"needed\"");
    good("\"module\",\"id\":3,\"role\":\"main\",\"text\":\"a\"");
    bad("\"module\",\"id\":0,\"role\":\"main\"", "has another form");
    bad("\"module\",\"id\":1,\"role\":\"main\"", "another module has this id");
    bad("\"module\",\"id\":9007199254740991,\"role\":\"main\"", "another module has this id");
    bad("\"module\",\"id\":2", "role is missing");
    bad("\"module\",\"role\":\"main\"", "id is missing");
    bad("\"module\",\"id\":2,\"role\":\"other\"", "not known here");
    bad("\"module\",\"id\":2,\"role\":\"main\",\"wanted_for\":\"" GUID("1") "\"", "only with the role needed");
    bad("\"module\",\"id\":2,\"role\":\"main\",\"item\":{\"place\":[{\"at\":0,\"size\":1}],\"type\":\"file\"}",
        "names no image");
    good("\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"a\",\"module\":1");
    bad("\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"a\",\"module\":2", "has named this module");
    good("\"service\",\"name\":\"a\",\"times\":1,\"module\":9007199254740991");
    bad("\"service\",\"name\":\"a\",\"times\":1,\"module\":9007199254740990", "has named this module");
}

static void test_calls(void)
{
    good(CALL("entry") RETURNED);
    good(CALL("entry") RETURNED ",\"status_name\":\"success\",\"address\":\"0x1\"");
    good(CALL("entry") ",\"ending\":\"loop\",\"reason\":\"a\"");
    good(CALL("notification") RETURNED ID("1") ",\"number\":1");
    good(CALL("handler") RETURNED ID("1") ",\"number\":1");
    good(CALL("handler") RETURNED);
    bad("\"call\",\"what\":\"entry\"" RETURNED, "module is missing");
    bad(CALL("entry"), "ending is missing");
    bad(CALL("other") RETURNED, "not known here");
    bad(CALL("entry") ",\"ending\":\"returned\"", "has a status");
    bad(CALL("entry") RETURNED ",\"reason\":\"a\"", "has a status");
    bad(CALL("entry") ",\"ending\":\"loop\"", "has a status");
    bad(CALL("entry") ",\"ending\":\"loop\",\"reason\":\"a\",\"status\":\"0x0\"", "has a status");
    bad(CALL("entry") ",\"ending\":\"loop\",\"reason\":\"a\",\"status_name\":\"a\"", "only with a status");
    bad(CALL("entry") RETURNED ID("1"), "no guid");
    bad(CALL("entry") RETURNED ",\"number\":1", "no number");
    bad(CALL("notification") RETURNED, "needs its guid");
    good(CALL("entry") ",\"ending\":\"other\",\"reason\":\"a\"");
    bad(CALL("entry") ",\"ending\":\"other\"", "has a status");
    bad(CALL("entry") ",\"ending\":\"other\",\"status\":\"0x0\"", "has a status");
    bad(CALL("entry") ",\"ending\":\"other\",\"reason\":\"a\",\"status_name\":\"a\"", "only with a status");
    bad(CALL("entry") ",\"ending\":\"Other\",\"reason\":\"a\"", "has another form");
}

static void test_handlers(void)
{
    good(HANDLER("guid") ID("1"));
    good(HANDLER("software") ",\"number\":1");
    good(HANDLER("any"));
    bad(HANDLER("guid"), "registered by one");
    bad(HANDLER("any") ID("1"), "registered by one");
    bad(HANDLER("guid") ID("1") ",\"number\":1", "has no number");
    good(HANDLER("other"));
    good(HANDLER("other") ",\"number\":1");
    bad(HANDLER("other") ID("1"), "registered by one");
    bad(HANDLER("other-"), "has another form");
    bad("\"handler\",\"module\":1,\"how\":\"any\"", "function is missing");
    bad("\"handler\",\"module\":1,\"how\":\"any\",\"function\":1", "has another form");
}

static void test_others(void)
{
    good("\"interface\",\"change\":\"stand-in\"" ID("1") ",\"provider\":1,\"function\":0,\"times\":1");
    bad("\"interface\",\"change\":\"called\"", "guid is missing");
    bad("\"interface\",\"change\":\"called\"" ID("1") ",\"provider\":2", "has named this module");
    good("\"interface\",\"change\":\"called\"" ID("1") ",\"times\":0");
    good("\"variable\",\"module\":1,\"name\":\"a\",\"change\":\"read\",\"bytes\":\"\"" ID("1"));
    bad("\"variable\",\"module\":1,\"name\":\"a\",\"change\":\"read\",\"bytes\":\"0\"" ID("1"), "has another form");
    bad("\"variable\",\"module\":1,\"change\":\"read\"" ID("1"), "name is missing");
    bad("\"variable\",\"module\":1,\"name\":\"\",\"change\":\"read\"" ID("1"), "has another form");
#define ACCESS "\"access\",\"module\":1,\"how\":\"read\",\"where\":\"buffer\",\"address\":\"0x1\",\"from\":\"0x1\""
    good(ACCESS ",\"times\":1,\"size\":0");
    bad(ACCESS ",\"times\":1", "size is missing");
    bad("\"access\",\"module\":1,\"how\":\"other\",\"where\":\"buffer\",\"address\":\"0x1\",\"from\":\"0x1\"",
        "not known here");
    bad(ACCESS ",\"size\":1", "times is missing");
    good("\"code\",\"value\":\"0x1\",\"port\":\"0x80\"");
    good("\"code\",\"value\":\"0x1\",\"code_type\":\"0x80\"");
    bad("\"code\",\"value\":\"0x1\"", "either code_type or port");
    bad("\"code\",\"value\":\"0x1\",\"port\":\"0x80\",\"code_type\":\"0x80\"", "either code_type or port");
    bad("\"code\",\"value\":\"0x1\",\"port\":\"0x80\",\"module\":1", "module");
    bad("\"code\",\"value\":\"0x1\",\"port\":\"0x80\",\"type\":\"0x1\"", "type");
    good("\"hob\",\"number\":1,\"bytes\":\"\"");
    bad("\"hob\",\"number\":1", "bytes is missing");
    bad("\"hob\",\"number\":1,\"bytes\":\"\",\"type\":1", "type");
    bad("\"service\",\"name\":\"a\"", "times is missing");
    good("\"made-up\",\"text\":\"a\",\"times\":1");
    bad("\"made-up\",\"text\":\"a\",\"times\":1,\"module\":1", "module");
    good("\"state\",\"boot_mode\":\"0x0\",\"ignored_writes\":0,\"buffer\":\"\"");
    bad("\"state\",\"boot_mode\":\"0x0\"", "ignored_writes is missing");
    bad("\"state\",\"boot_mode\":\"0x0\",\"ignored_writes\":0,\"module\":1", "module");
    bad("\"item\"", "can't be in this stream");
}

static void test_whole_runs(void)
{
    doc d = {NULL, 0, 0};
    int i;
    for (i = 0; i < 2; i++) {
        start(&d, "run", -1, "");
        doc_add(&d, "{\"kind\":\"state\",\"boot_mode\":\"0x0\",\"ignored_writes\":0}\n");
        end(&d, "done");
    }
    EXPECT(&d, &nothing, "run; run");
    doc_clear(&d);
    start(&d, "run", -1, "");
    doc_add(&d, "{\"kind\":\"state\",\"boot_mode\":\"0x0\",\"ignored_writes\":0}\n");
    doc_add(&d, "{\"kind\":\"state\",\"boot_mode\":\"0x0\",\"ignored_writes\":0}\n");
    end(&d, "done");
    REFUSE(&d, &nothing, "only one state");
    doc_clear(&d); /* The modules of a stream are not those of the next one */
    start(&d, "run", -1, "");
    doc_add(&d, "{\"kind\":\"module\",\"id\":1,\"role\":\"main\"}\n");
    end(&d, "done");
    start(&d, "run", -1, "");
    doc_add(&d, "{\"kind\":\"service\",\"name\":\"a\",\"times\":1,\"module\":1}\n");
    end(&d, "done");
    EXPECT(&d, &nothing, "run; no");
    doc_free(&d);
}

void test_runs(void)
{
    test_modules();
    test_calls();
    test_handlers();
    test_others();
    test_whole_runs();
}
