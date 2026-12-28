/* SPDX-License-Identifier: BSD-2-Clause */
/* Findings and outcomes: their lines, the list that an outcome answers, and what each exit needs */
#include "test.h"

#define LIST ",\"list\":{\"form\":\"text\"}"
#define NEW_IMAGE ",\"new_image\":{\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\"" \
                  ",\"size\":100}"
#define ITEM "\"item\":{\"place\":[{\"at\":0,\"size\":1}],\"type\":\"file\"}"
#define TEXT ",\"text\":\"a\""

/* An outcome with one line */
static void with_line(doc *U_NONNULL d, const char *U_NONNULL extra, const char *U_NONNULL line,
                      const char *U_NONNULL how, const char *U_NONNULL new_image)
{
    doc_clear(d);
    start(d, "outcome", 64, extra);
    if (line[0] != 0)
        doc_add(d, "{\"kind\":%s}\n", line);
    doc_add(d, "{\"kind\":\"end\",\"exit\":\"%s\",\"exit_code\":0%s}\n", how, new_image);
}

static void good(const char *U_NONNULL line)
{
    doc d = {NULL, 0, 0};
    with_line(&d, LIST, line, "ended-otherwise", "");
    EXPECT(&d, &nothing, "outcome");
    doc_free(&d);
}

static void bad(const char *U_NONNULL line, const char *U_NONNULL why)
{
    doc d = {NULL, 0, 0};
    with_line(&d, LIST, line, "ended-otherwise", "");
    REFUSE(&d, &nothing, why);
    doc_free(&d);
}

static void test_lines(void)
{
    good("\"remark\",\"level\":\"error\"" TEXT ",\"line\":1,\"items\":[{\"place\":[{\"at\":0,\"size\":1}],"
         "\"type\":\"file\"}]");
    good("\"remark\",\"level\":\"info\"" TEXT ",\"other\":[1]");
    bad("\"remark\",\"level\":\"warning\"" TEXT, "not known here");
    bad("\"remark\",\"level\":\"info\"", "text is missing");
    bad("\"remark\"" TEXT, "level is missing");
    bad("\"remark\",\"level\":\"info\"" TEXT ",\"line\":0", "has another form");
    bad("\"remark\",\"level\":\"info\"" TEXT ",\"items\":[" ITEM "]", "line 2");
    bad("\"remark\",\"level\":\"info\"" TEXT ",\"items\":[]", "line 2");
    bad("\"remark\",\"level\":\"info\"" TEXT ",\"module\":1", "line 2");
    bad("\"resolved\",\"line\":1", "items is missing");
    bad("\"resolved\",\"items\":[{\"place\":[{\"at\":0,\"size\":1}],\"type\":\"file\"}]", "line is missing");
    good("\"refusal\",\"reason\":\"build\"");
    good("\"refusal\",\"reason\":\"build\",\"error\":\"no-room\",\"missing\":5,\"tried\":{" ITEM TEXT "},"
         "\"in_the_way\":{\"text\":\"a\"},\"ways_out\":\"a\"");
    good("\"refusal\",\"reason\":\"build\",\"error\":\"size-too-large\",\"missing\":5");
    bad("\"refusal\"", "reason is missing");
    good("\"refusal\",\"reason\":\"other\",\"tried\":{\"text\":\"a\"}");
    bad("\"refusal\",\"reason\":\"Other\"", "has another form");
    bad("\"refusal\",\"reason\":\"other\",\"error\":\"no-room\"", "only with the reason build");
    bad("\"refusal\",\"reason\":\"container\",\"error\":\"no-room\"", "only with the reason build");
    bad("\"refusal\",\"reason\":\"build\",\"error\":\"overlapping\",\"missing\":5", "only with the errors");
    bad("\"refusal\",\"reason\":\"build\",\"missing\":5", "only with the errors");
    good("\"refusal\",\"reason\":\"build\",\"error\":\"other\"");
    bad("\"refusal\",\"reason\":\"build\",\"error\":\"other\",\"missing\":5", "only with the errors");
    bad("\"refusal\",\"reason\":\"build\",\"error\":\"\"", "has another form");
    bad("\"refusal\",\"reason\":\"build\",\"error\":\"needs-version3\"", "another name today");
    bad("\"refusal\",\"reason\":\"build\",\"tried\":{}", "line 2");
    bad("\"refusal\",\"reason\":\"build\",\"tried\":[{\"text\":\"a\"}]", "line 2");
    bad("\"refusal\",\"reason\":\"build\",\"tried\":\"a\"", "line 2");
    good("\"question\",\"risk\":\"recovery\",\"allowed\":true" TEXT ",\"items\":[{" ITEM "},{\"text\":\"a\"}]");
    bad("\"question\",\"risk\":\"recovery\"" TEXT, "allowed is missing");
    bad("\"question\",\"risk\":\"recovery\",\"allowed\":1" TEXT, "has another form");
    good("\"question\",\"risk\":\"other\",\"allowed\":true" TEXT);
    bad("\"question\",\"risk\":\"other-\",\"allowed\":true" TEXT, "has another form");
    good("\"note\"" TEXT "," ITEM);
    bad("\"note\"", "text is missing");
    good("\"log\",\"result\":\"changed\"" TEXT ",\"packed_size\":1,\"causes\":[{\"place\":[{\"at\":0,\"size\":1}],"
         "\"type\":\"file\"}]");
    bad("\"log\",\"result\":\"changed\"" TEXT ",\"packed_size\":0", "has another form");
    good("\"log\",\"result\":\"other\"" TEXT);
    bad("\"log\",\"result\":1" TEXT, "has another form");
    bad("\"log\",\"result\":\"changed\"", "text is missing");
    good("\"message\",\"level\":\"info\",\"code\":\"a\"" TEXT);
    bad("\"item\"", "can't be in this stream");
    bad("\"change\"", "can't be in this stream");
    bad("\"note\"" TEXT ",\"item\":{\"place\":[{\"at\":64,\"size\":1}],\"type\":\"file\"}", "image");
    bad("\"note\"" TEXT ",\"item\":{\"place\":[{\"at\":0,\"size\":1}]}", "type is missing");
    bad("\"note\"" TEXT ",\"item\":{\"place\":[{\"at\":0,\"size\":1}],\"type\":\"file\",\"path\":\"0.01\"}",
        "has another form");
    bad("\"note\"" TEXT ",\"item\":{\"place\":[{\"at\":0}],\"type\":\"file\"}", "size is missing");
    good("\"note\"" TEXT ",\"item\":{\"place\":[{\"at\":0,\"size\":1}],\"type\":\"file\",\"which\":1,\"line\":1}");
    good("\"note\"" TEXT ",\"item\":{\"place\":[{\"at\":0,\"size\":1}],\"type\":\"other\"}");
    bad("\"note\"" TEXT ",\"item\":{\"place\":[{\"at\":0,\"size\":1}],\"type\":\"Other\"}", "has another form");
}

static void test_exits(void)
{
#define QUESTION(allowed) "\"question\",\"risk\":\"recovery\",\"allowed\":" allowed TEXT
#define NEW_QUESTION(allowed) "\"question\",\"risk\":\"other\",\"allowed\":" allowed TEXT
    static const struct {
        const char *U_NONNULL extra;
        const char *U_NONNULL line;
        const char *U_NONNULL how;
        const char *U_NONNULL new_image;
        const char *U_NONNULL answer;
    } cases[] = {
        {LIST, "", "done", NEW_IMAGE, "outcome"},
        {LIST, "", "done", "", "no"},
        {LIST ",\"plan\":true", "", "done", "", "outcome"},
        {LIST ",\"plan\":true", "", "done", NEW_IMAGE, "no"},
        {LIST ",\"plan\":false", "", "done", "", "no"},
        {"", "", "done", NEW_IMAGE, "outcome"},
        {"", "\"remark\",\"level\":\"info\"" TEXT, "done", NEW_IMAGE, "outcome"},
        {"", "\"remark\",\"level\":\"info\",\"line\":1" TEXT, "done", NEW_IMAGE, "no"},
        {LIST, "", "refused", "", "no"},
        {LIST, "\"refusal\",\"reason\":\"build\"", "refused", "", "outcome"},
        {LIST, "\"refusal\",\"reason\":\"build\"", "refused", NEW_IMAGE, "no"},
        {LIST, "\"refusal\",\"reason\":\"build\"", "done", NEW_IMAGE, "no"},
        {LIST, "\"refusal\",\"reason\":\"build\"", "open-questions", "", "no"},
        {LIST, "\"refusal\",\"reason\":\"build\"", "wrong-list", "", "outcome"},
        {LIST, QUESTION("false"), "open-questions", "", "outcome"},
        {LIST, QUESTION("true"), "open-questions", "", "no"},
        {LIST, QUESTION("true"), "done", NEW_IMAGE, "outcome"},
        {LIST, QUESTION("false"), "done", NEW_IMAGE, "no"},
        {LIST, QUESTION("false"), "refused", "", "no"},
        {LIST, NEW_QUESTION("true"), "done", NEW_IMAGE, "outcome"},
        {LIST, NEW_QUESTION("false"), "open-questions", "", "outcome"},
        {LIST, NEW_QUESTION("false"), "done", NEW_IMAGE, "no"},
        {LIST, "\"refusal\",\"reason\":\"other\"", "refused", "", "outcome"},
        {LIST, "\"refusal\",\"reason\":\"other\"", "done", NEW_IMAGE, "no"},
        {LIST, "", "open-questions", "", "no"},
        {LIST, "", "other", "", "no"},
        {LIST, "\"log\",\"result\":\"changed\"" TEXT ",\"written\":[{\"at\":1,\"size\":99}]", "done", NEW_IMAGE,
         "outcome"},
        {LIST, "\"log\",\"result\":\"changed\"" TEXT ",\"written\":[{\"at\":100,\"size\":0}]", "done", NEW_IMAGE,
         "outcome"},
        {LIST, "\"log\",\"result\":\"changed\"" TEXT ",\"written\":[{\"at\":2,\"size\":99}]", "done", NEW_IMAGE, "no"},
        {LIST, "\"log\",\"result\":\"changed\"" TEXT ",\"written\":[{\"at\":101,\"size\":0}]", "done", NEW_IMAGE, "no"},
        {LIST, "\"log\",\"result\":\"changed\"" TEXT ",\"written\":[{\"at\":1,\"size\":1}]", "no-memory", "", "no"},
        {LIST ",\"plan\":true", "\"log\",\"result\":\"changed\"" TEXT ",\"written\":[{\"at\":1,\"size\":1}]", "done",
         "", "no"},
        {",\"list\":{}", "", "done", NEW_IMAGE, "no"},
        {",\"list\":{\"form\":\"other\"}", "", "done", NEW_IMAGE, "no"},
        {",\"list\":\"text\"", "", "done", NEW_IMAGE, "no"}};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof cases / sizeof *cases; i++) {
        with_line(&d, cases[i].extra, cases[i].line, cases[i].how, cases[i].new_image);
        EXPECT(&d, &nothing, cases[i].answer);
    }
    doc_free(&d);
}

/* Lists that a reader holds */

static utef_list read_list(const doc *U_NONNULL d, size_t piece)
{
    const utef_text text = doc_text(d);
    utef_input in = utef_input_of(text);
    utef_list list;
    utef_list_reader *ONE reader = utef_list_reader_new(NULL);
    memset(&list, 0, sizeof list);
    CHECK(reader != NULL);
    if (reader == NULL)
        return list;
    while (utef_left(&in) != 0)
        CHECK(utef_list_reader_feed(reader, utef_take(&in, piece)) == UTEF_OK);
    utef_list_reader_finish(reader, &list);
    utef_list_reader_free(reader);
    return list;
}

static void write_hash(char *U_COUNTED_BY(65) U_NONNULL hex, const doc *U_NONNULL d)
{
    uint8_t hash[UTEF_SHA256_SIZE];
    utef_sha256 sha;
    size_t i;
    utef_sha256_start(&sha);
    utef_sha256_add(&sha, doc_text(d));
    utef_sha256_get(&sha, hash);
    for (i = 0; i < sizeof hash; i++) {
        hex[2 * i] = "0123456789abcdef"[hash[i] >> 4];
        hex[2 * i + 1] = "0123456789abcdef"[hash[i] & 15];
    }
    hex[64] = 0;
}

/* What an outcome with this list gets as an answer. Without a form it has no hash */
static void answers(const utef_list *U_NONNULL list, const char *U_NONNULL form, const char *U_NONNULL hex,
                    const char *U_NONNULL answer)
{
    doc d = {NULL, 0, 0};
    char extra[200];
    holds held = nothing;
    held.list = list;
    if (hex[0] == 0)
        print_into(extra, sizeof extra, ",\"list\":{\"form\":\"%s\"}", form);
    else
        print_into(extra, sizeof extra, ",\"list\":{\"form\":\"%s\",\"sha256\":\"%s\"}", form, hex);
    with_line(&d, AS_WORDS(extra), "", "ended-otherwise", "");
    EXPECT(&d, &held, answer);
    doc_free(&d);
}

static void put_list(doc *U_NONNULL d, const char *U_NONNULL region)
{
    start(d, "changes", -1, "");
    doc_add(d, "{\"kind\":\"change\",\"do\":\"remove\",\"item\":{\"region\":\"%s\"}}\n", region);
    end(d, "");
}

static void test_lists(void)
{
    static const size_t pieces[] = {1, 10, SIZE_MAX};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof pieces / sizeof *pieces; i++) {
        char hash[65], file_hash[65];
        utef_list list;
        doc_clear(&d);
        put_list(&d, "me");
        write_hash(hash, &d);
        list = read_list(&d, pieces[i]);
        CHECK(list.has_stream && list.start_count == 1);
        answers(&list, "utef", AS_WORDS(hash), "outcome");
        answers(&list, "text", AS_WORDS(hash), "outcome");
        answers(&list, "utef", "", "outcome");
        doc_add(&d, "something behind it\n");
        write_hash(file_hash, &d);
        list = read_list(&d, pieces[i]);
        answers(&list, "utef", AS_WORDS(hash), "outcome"); /* What is behind the stream doesn't count */
        answers(&list, "utef", AS_WORDS(file_hash), "no");
        answers(&list, "text", AS_WORDS(file_hash), "outcome");
        answers(&list, "text", AS_WORDS(hash), "no");
        doc_clear(&d);
        put_list(&d, "me");
        put_list(&d, "bios");
        list = read_list(&d, pieces[i]);
        CHECK(list.start_count == 2);
        write_hash(file_hash, &d);
        answers(&list, "utef", AS_WORDS(hash), "no"); /* Even though this is the hash of the first one */
        answers(&list, "utef", "", "no");
        answers(&list, "text", AS_WORDS(file_hash), "outcome");
        doc_clear(&d);
        doc_add(&d, "region me remove\n");
        list = read_list(&d, pieces[i]);
        CHECK(!list.has_stream && list.start_count == 0);
        write_hash(file_hash, &d);
        answers(&list, "text", AS_WORDS(file_hash), "outcome");
        answers(&list, "utef", AS_WORDS(file_hash), "no");
        doc_clear(&d);
        write_hash(file_hash, &d);
        list = read_list(&d, pieces[i]);
        answers(&list, "text", AS_WORDS(file_hash), "outcome"); /* Without a byte */
    }
    doc_free(&d);
}

static void test_findings(void)
{
    static const struct {
        const char *U_NONNULL line;
        const char *U_NONNULL answer;
    } cases[] = {{"\"message\",\"level\":\"warning\",\"code\":\"FFS-001\"" TEXT, "findings"},
                 {"\"message\",\"level\":\"error\",\"code\":\"a\"" TEXT "," ITEM, "findings"},
                 {"\"message\",\"level\":\"other\",\"code\":\"a\"" TEXT, "no"},
                 {"\"message\",\"level\":\"info\"" TEXT, "no"},
                 {"\"message\",\"level\":\"info\",\"code\":\"a\"", "no"},
                 {"\"message\",\"level\":\"info\",\"code\":\"a\"" TEXT ",\"module\":1", "no"},
                 {"\"message\",\"level\":\"info\",\"code\":\"a\"" TEXT ",\"item\":\"0.1\"", "no"},
                 {"\"note\"" TEXT, "no"}, {"\"item\"", "no"}};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof cases / sizeof *cases; i++) {
        doc_clear(&d);
        start(&d, "findings", 64, "");
        doc_add(&d, "{\"kind\":%s}\n", cases[i].line);
        end(&d, "no-memory");
        EXPECT(&d, &nothing, cases[i].answer);
    }
    doc_free(&d);
}

void test_outcomes(void)
{
    test_lines();
    test_exits();
    test_lists();
    test_findings();
}
