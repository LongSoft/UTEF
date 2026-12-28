/* SPDX-License-Identifier: BSD-2-Clause */
/* The token rules of JSON, which hold for skipped fields too, and the forms of texts */
#include "test.h"

/* A stream with this text as the value of a field that is skipped */
static void with_value(doc *U_NONNULL d, const char *U_NONNULL value)
{
    doc_clear(d);
    start(d, "findings", 64, "");
    doc_add(d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\",\"skipped\":%s}\n", value);
    end(d, "done");
}

static void good(const char *U_NONNULL value)
{
    doc d = {NULL, 0, 0};
    with_value(&d, value);
    EXPECT(&d, &nothing, "findings");
    doc_free(&d);
}

static void bad(const char *U_NONNULL value, const char *U_NONNULL why)
{
    doc d = {NULL, 0, 0};
    with_value(&d, value);
    REFUSE(&d, &nothing, why);
    doc_free(&d);
}

static void test_values(void)
{
    good("0");
    good("9007199254740991");
    good("true");
    good("false");
    good("null");
    good("[]");
    good("{}");
    good("\"\"");
    good("[ ]");
    good("{\t}");
    good(" [\t1 , 2 ,{ \"a\" : [ ] } ]\t");
    good("{\"\":1,\"a\":{\"a\":1}}");
    good("\"\\\"\\\\\\/\\b\\f\\n\\r\\t\\u0000\\uFfFf\"");
    good("\"\\ud83d\\ude00\"");
    good("\"\x7f\"");
    good("\"\xc2\x85\xe2\x80\xa8\xf4\x8f\xbf\xbf\xed\x9f\xbf\xee\x80\x80\"");
    bad("9007199254740992", "above 2^53 - 1");
    bad("99999999999999999999999999999999999999999", "above 2^53 - 1");
    bad("-1", "a sign");
    bad("-0", "a sign");
    bad("+1", "a sign");
    bad("1.0", "a fraction");
    bad("0.5", "a fraction");
    bad("1e2", "an exponent");
    bad("0E0", "an exponent");
    bad("01", "a zero in front");
    bad("00", "a zero in front");
    bad(".5", "no value");
    bad("0x1", "no comma");
    bad("NaN", "no value");
    bad("Infinity", "no value");
    bad("True", "no value");
    bad("nul", "no value");
    bad("nulll", "no comma");
    bad("", "no value");
    bad("[1,]", "no value");
    bad("[,1]", "no value");
    bad("[1 2]", "no comma");
    bad("[1}", "no comma");
    bad("{\"a\":1,}", "no quotes");
    bad("{\"a\"}", "no colon");
    bad("{\"a\" 1}", "no colon");
    bad("{a:1}", "no quotes");
    bad("{1:1}", "no quotes");
    bad("'a'", "no value");
    bad("1 /* a */", "no comma");
    bad("1 // a", "no comma");
    bad("1}", "something behind");
    bad("1\v", "no comma");
    bad("1\xc2\xa0", "no comma");
}

static void test_texts(void)
{
    bad("\"a", "without its end");
    bad("\"\t\"", "a control character");
    bad("\"\x1f\"", "a control character");
    bad("\"\\x\"", "JSON doesn't have");
    bad("\"\\u12g4\"", "four hex digits");
    bad("\"\\u123\"", "four hex digits");
    bad("\"\\U0041\"", "JSON doesn't have");
    bad("\"\\ud800\"", "half a character");
    bad("\"\\udc00\"", "half a character");
    bad("\"\\ud800\\ud800\"", "half a character");
    bad("\"\\udc00\\ud800\"", "half a character");
    bad("\"\\ud800\\n\"", "half a character");
    bad("\"\\ud800 \\udc00\"", "half a character");
    bad("\"\x80\"", "no UTF-8");
    bad("\"\xff\"", "no UTF-8");
    bad("\"\xc0\x80\"", "no UTF-8");
    bad("\"\xc1\xbf\"", "no UTF-8");
    bad("\"\xc3\"", "no UTF-8");
    bad("\"\xc3(\"", "no UTF-8");
    bad("\"\xe0\x9f\xbf\"", "no UTF-8");
    bad("\"\xe2\x82\"", "no UTF-8");
    bad("\"\xed\xa0\x80\"", "no UTF-8");
    bad("\"\xf0\x8f\xbf\xbf\"", "no UTF-8");
    bad("\"\xf4\x90\x80\x80\"", "no UTF-8");
    bad("\"\xf5\x80\x80\x80\"", "no UTF-8");
}

static void test_names_twice(void)
{
    static const int counts[] = {2, 3, 12, 13, 14, 100, 1000};
    doc d = {NULL, 0, 0};
    size_t i;
    bad("{\"a\":1,\"a\":2}", "there twice");
    bad("{\"a\":1,\"\\u0061\":2}", "there twice");
    bad("[[{\"b\":{\"a\":1,\"b\":2,\"a\":1}}]]", "there twice");
    bad("{\"\":1,\"\":2}", "there twice");
    bad("1,\"kind\":\"message\"", "there twice");
    good("{\"a\":1,\"A\":2,\"a \":3,\"aa\":4}");
    good("[{\"a\":1},{\"a\":1}]");
    for (i = 0; i < sizeof counts / sizeof *counts; i++) { /* With few and with many fields */
        const int count = counts[i], same = (int)dice((uint32_t)count - 1);
        int j, round;
        for (round = 0; round < 2; round++) {
            doc_clear(&d);
            start(&d, "findings", 64, "");
            doc_add(&d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\",\"skipped\":{");
            for (j = 0; j < count; j++)
                doc_add(&d, "%s\"%d\":%d", j == 0 ? "" : ",", j == count - 1 && round == 1 ? same * 7 % 1009 :
                        j * 7 % 1009, j);
            doc_add(&d, "}}\n");
            end(&d, "done");
            if (round == 0)
                EXPECT(&d, &nothing, "findings");
            else
                REFUSE(&d, &nothing, "there twice");
        }
    }
    doc_free(&d);
}

static void test_depth(void)
{
    doc d = {NULL, 0, 0};
    int deep;
    for (deep = 62; deep <= 65; deep++) { /* With the object of the line around it */
        doc_clear(&d);
        start(&d, "findings", 64, "");
        doc_add(&d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\",\"x-a\":");
        doc_fill(&d, '[', (size_t)deep);
        doc_fill(&d, ']', (size_t)deep);
        doc_add(&d, "}\n");
        end(&d, "done");
        if (deep + 1 <= 64)
            EXPECT(&d, &nothing, "findings");
        else
            REFUSE(&d, &nothing, "64 deep");
    }
    doc_free(&d);
}

void test_tokens(void)
{
    test_values();
    test_texts();
    test_names_twice();
    test_depth();
}

/* Forms, without a stream around them */

static utef_text text_in(doc *U_NONNULL d, const char *U_NONNULL words)
{
    doc_clear(d);
    doc_add(d, "%s", words);
    return doc_text(d);
}

static void test_file_names(void)
{
    static const struct {
        const char *U_NONNULL name;
        utef_name_fault fault;
    } names[] = {{"a", NAME_FINE}, {"new files/Another.ffs", NAME_FINE}, {".a", NAME_FINE}, {"a.b.c", NAME_FINE},
        {" a", NAME_FINE}, {"x.NUL", NAME_FINE}, {"nula", NAME_FINE}, {"COM0", NAME_FINE}, {"COM10", NAME_FINE},
        {"COM", NAME_FINE}, {"\xc3\xa9", NAME_FINE}, {"a\xc2\xa0", NAME_FINE}, {".nul", NAME_FINE},
        {"\xc2\xb9", NAME_FINE}, {"com\xc2\xb4", NAME_FINE}, {"", NAME_SEGMENT}, {"/a", NAME_SEGMENT},
        {"a/", NAME_SEGMENT}, {"a//b", NAME_SEGMENT}, {".", NAME_SEGMENT}, {"..", NAME_SEGMENT},
        {"a/../b", NAME_SEGMENT}, {"a.", NAME_SEGMENT}, {"a ", NAME_SEGMENT}, {". .", NAME_SEGMENT},
        {"a\\b", NAME_CHARACTER}, {"a:b", NAME_CHARACTER}, {"a\x01", NAME_CHARACTER}, {"a\x7f", NAME_CHARACTER},
        {"a\xc2\x80", NAME_CHARACTER}, {"\xc2\x9f", NAME_CHARACTER}, {"nul", NAME_DEVICE}, {"NUL.a.b", NAME_DEVICE},
        {"nul .txt", NAME_DEVICE}, {"a/Con/b", NAME_DEVICE}, {"prn.x", NAME_DEVICE}, {"AUX", NAME_DEVICE},
        {"conin$", NAME_DEVICE}, {"CONOUT$.a", NAME_DEVICE}, {"Clock$", NAME_DEVICE}, {"com1", NAME_DEVICE},
        {"LPT9.txt", NAME_DEVICE}, {"COM\xc2\xb9", NAME_DEVICE}, {"lpt\xc2\xb2.a", NAME_DEVICE},
        {"com\xc2\xb3 ", NAME_SEGMENT}, {"com\xc2\xb3 .a", NAME_DEVICE}};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof names / sizeof *names; i++)
        CHECK(utef_check_file_name(text_in(&d, names[i].name)) == names[i].fault);
    for (i = 254; i <= 256; i++) {
        doc_clear(&d);
        doc_add(&d, "a/");
        doc_fill(&d, 'b', i);
        CHECK(utef_check_file_name(doc_text(&d)) == (i <= 255 ? NAME_FINE : NAME_TOO_LONG));
    }
    for (i = 4095; i <= 4097; i++) {
        doc_clear(&d);
        while (d.size + 200 < i)
            doc_add(&d, "%0100d/", 1);
        doc_fill(&d, 'b', i - d.size);
        CHECK(utef_check_file_name(doc_text(&d)) == (i <= 4096 ? NAME_FINE : NAME_TOO_LONG));
    }
    doc_free(&d);
}

static void test_words(void)
{
    doc d = {NULL, 0, 0};
    uint8_t guid[UTEF_GUID_SIZE];
    uint64_t address = 0;
    utef_which which;
    utef_path path;
    CHECK(utef_is_fixed_name(text_in(&d, "dxe-driver")) && utef_is_fixed_name(text_in(&d, "16-bit")));
    CHECK(!utef_is_fixed_name(text_in(&d, "")) && !utef_is_fixed_name(text_in(&d, "a-")));
    CHECK(!utef_is_fixed_name(text_in(&d, "-a")) && !utef_is_fixed_name(text_in(&d, "a--b")));
    CHECK(!utef_is_fixed_name(text_in(&d, "A")) && !utef_is_fixed_name(text_in(&d, "a_b")));
    CHECK(!utef_is_fixed_name(text_in(&d, "a\n")) && utef_is_code(text_in(&d, "VOL-012")));
    CHECK(utef_read_guid(text_in(&d, "000000A1-1111-4111-8111-0000000000FF"), guid) && guid[15] == 0xff);
    CHECK(!utef_read_guid(text_in(&d, "000000a1-1111-4111-8111-0000000000A1"), guid));
    CHECK(!utef_read_guid(text_in(&d, "000000A1-1111-4111-8111-0000000000A"), guid));
    CHECK(!utef_read_guid(text_in(&d, "000000A1-1111-4111-8111-0000000000A11"), guid));
    CHECK(!utef_read_guid(text_in(&d, "000000A111114111811100000000000000A1"), guid));
    CHECK(utef_read_address(text_in(&d, "0x0"), &address) && address == 0);
    CHECK(utef_read_address(text_in(&d, "0xffffffffffffffff"), &address) && address == UINT64_MAX);
    CHECK(!utef_read_address(text_in(&d, "0x"), &address) && !utef_read_address(text_in(&d, "0x00"), &address));
    CHECK(!utef_read_address(text_in(&d, "0x1A"), &address) && !utef_read_address(text_in(&d, "1a"), &address));
    CHECK(!utef_read_address(text_in(&d, "0x10000000000000000"), &address));
    CHECK(utef_is_hex(text_in(&d, "0a4."), 1) && !utef_is_hex(text_in(&d, "0a4."), 0));
    CHECK(!utef_is_hex(text_in(&d, "0a4"), 0) && !utef_is_hex(text_in(&d, "0A"), 0));
    CHECK(utef_read_which(text_in(&d, "all"), &which) && which.is_all);
    CHECK(utef_read_which(text_in(&d, "2/3"), &which) && which.number == 2 && which.count == 3);
    CHECK(!utef_read_which(text_in(&d, "3/2"), &which) && !utef_read_which(text_in(&d, "0/1"), &which));
    CHECK(!utef_read_which(text_in(&d, "01/2"), &which) && !utef_read_which(text_in(&d, "1/2/"), &which));
    CHECK(!utef_read_which(text_in(&d, "1"), &which) && !utef_read_which(text_in(&d, "ALL"), &which));
    CHECK(!utef_read_which(text_in(&d, "1/9007199254740992"), &which));
    CHECK(utef_read_path(text_in(&d, "0.10.9007199254740991"), &path) && path.count == 3 && path.rows[1] == 10);
    CHECK(!utef_read_path(text_in(&d, ""), &path) && !utef_read_path(text_in(&d, "0."), &path));
    CHECK(!utef_read_path(text_in(&d, "0.01"), &path) && !utef_read_path(text_in(&d, "0..1"), &path));
    CHECK(!utef_read_path(text_in(&d, "0.9007199254740992"), &path) && !utef_read_path(text_in(&d, "0 "), &path));
    doc_free(&d);
}

static void test_sha256(void)
{
    static const struct {
        size_t count;
        const char *U_NONNULL hash;
    } known[] = { /* Of this many times the letter a */
        {0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
        {1, "ca978112ca1bbdcafac231b39a23dc4da786eff8147c4e72b9807785afee48bb"},
        {1000000, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"}};
    uint8_t hash[UTEF_SHA256_SIZE], right[UTEF_SHA256_SIZE];
    doc d = {NULL, 0, 0}, hex = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof known / sizeof *known; i++) {
        utef_sha256 sha;
        doc_clear(&d);
        doc_fill(&d, 'a', known[i].count);
        utef_sha256_start(&sha);
        utef_sha256_add(&sha, doc_text(&d));
        utef_sha256_get(&sha, hash);
        CHECK(utef_read_sha256(text_in(&hex, known[i].hash), right) && memcmp(hash, right, sizeof hash) == 0);
    }
    for (i = 0; i <= 200; i++) { /* Each size around a block, whole and in two pieces */
        utef_sha256 whole, parts;
        utef_input in;
        doc_clear(&d);
        doc_fill(&d, 'b', i);
        in = utef_input_of(doc_text(&d));
        utef_sha256_start(&whole);
        utef_sha256_add(&whole, doc_text(&d));
        utef_sha256_start(&parts);
        utef_sha256_add(&parts, utef_take(&in, i / 3));
        utef_sha256_add(&parts, utef_take(&in, i));
        utef_sha256_get(&whole, hash);
        utef_sha256_get(&parts, right);
        CHECK(memcmp(hash, right, sizeof hash) == 0);
    }
    doc_free(&d);
    doc_free(&hex);
}

static void test_ids(void)
{
    const utef_allocator allocator = {NULL, NULL};
    utef_ids ids;
    uint64_t i;
    memset(&ids, 0, sizeof ids);
    CHECK(!utef_ids_has(&ids, 1));
    for (i = 1; i <= 2000; i++) /* Small ones, and large ones that differ in their highest bits only */
        CHECK(utef_ids_add(&ids, &allocator, i % 2 == 0 ? i : i << 40) == FINE);
    for (i = 1; i <= 2100; i++) {
        CHECK(utef_ids_has(&ids, i) == (i % 2 == 0 && i <= 2000));
        CHECK(utef_ids_has(&ids, i << 40) == (i % 2 == 1 && i <= 2000));
    }
    utef_ids_free(&ids, &allocator);
}

void test_forms(void)
{
    test_file_names();
    test_words();
    test_sha256();
    test_ids();
}
