/* SPDX-License-Identifier: BSD-2-Clause */
/* Lists of changes: the fields of a change, its item, and which items of a tree it means */
#include "test.h"

/* The line of one change, from the fields behind its kind */
static void with_change(doc *U_NONNULL d, const char *U_NONNULL fields)
{
    doc_clear(d);
    start(d, "changes", 1000, "");
    doc_add(d, "{\"kind\":\"change\",%s}\n", fields);
    end(d, "");
}

static void good(const char *U_NONNULL fields)
{
    doc d = {NULL, 0, 0};
    with_change(&d, fields);
    EXPECT(&d, &nothing, "changes");
    doc_free(&d);
}

static void bad(const char *U_NONNULL fields, const char *U_NONNULL why)
{
    doc d = {NULL, 0, 0};
    with_change(&d, fields);
    REFUSE(&d, &nothing, why);
    doc_free(&d);
}

#define FILE_ITEM "\"item\":{\"guid\":\"" GUID("1") "\"}"
#define SECTION_ITEM "\"item\":{\"guid\":\"" GUID("1") "\",\"number\":16}"
#define REMOVE "\"do\":\"remove\","
#define PATCH "\"do\":\"patch\"," SECTION_ITEM ","
#define PLACE "\"place\":[{\"at\":1,\"size\":2}]"

static void test_fields(void)
{
    good(REMOVE FILE_ITEM);
    good(REMOVE FILE_ITEM ",\"x-a\":{\"b\":1}");
    good("\"do\":\"replace\"," FILE_ITEM ",\"bytes\":\"00ff\"");
    good("\"do\":\"replace\"," FILE_ITEM ",\"part\":\"body\",\"file\":\"a\",\"size\":0");
    good("\"do\":\"replace\"," FILE_ITEM ",\"file\":\"a/b\",\"sha256\":"
         "\"0000000000000000000000000000000000000000000000000000000000000000\"");
    good("\"do\":\"insert\"," FILE_ITEM ",\"position\":\"before\",\"bytes\":\"00\"");
    good(PATCH "\"patches\":[{\"find\":\"0.\",\"write\":\"..\"},{\"offset\":0,\"write\":\"000.\"}]");
    bad(FILE_ITEM, "do is missing");
    bad("\"do\":\"remove\"", "item is missing");
    bad("\"do\":\"other\"," FILE_ITEM, "not known here");
    bad(REMOVE "\"item\":1", "has another form");
    bad(REMOVE FILE_ITEM ",\"bytes\":\"00\"", "either file or bytes");
    bad(REMOVE FILE_ITEM ",\"part\":\"body\"", "part stands only");
    bad(REMOVE FILE_ITEM ",\"position\":\"before\"", "position");
    bad(REMOVE FILE_ITEM ",\"patches\":[{\"offset\":0,\"write\":\"00\"}]", "patches");
    bad(REMOVE FILE_ITEM ",\"size\":0", "stand only with file");
    bad(REMOVE FILE_ITEM ",\"text\":\"a\"", "not known here");
    bad(REMOVE FILE_ITEM ",\"line\":1", "not known here");
    bad(REMOVE FILE_ITEM ",\"X-a\":1", "not known here");
    bad("\"do\":\"replace\"," FILE_ITEM, "either file or bytes");
    bad("\"do\":\"replace\"," FILE_ITEM ",\"file\":\"a\",\"bytes\":\"00\"", "either file or bytes");
    bad("\"do\":\"replace\"," FILE_ITEM ",\"bytes\":\"00\",\"size\":1", "stand only with file");
    bad("\"do\":\"replace\"," FILE_ITEM ",\"bytes\":\"0\"", "has another form");
    bad("\"do\":\"replace\"," FILE_ITEM ",\"bytes\":\"0A\"", "has another form");
    bad("\"do\":\"replace\"," FILE_ITEM ",\"bytes\":\"0.\"", "has another form");
    bad("\"do\":\"replace\"," FILE_ITEM ",\"file\":\"../a\"", "line 2");
    bad("\"do\":\"replace\"," FILE_ITEM ",\"file\":\"a\",\"part\":\"head\"", "not known here");
    bad("\"do\":\"insert\"," FILE_ITEM ",\"bytes\":\"00\"", "position");
    bad("\"do\":\"insert\"," FILE_ITEM ",\"position\":\"into\"", "either file or bytes");
    bad("\"do\":\"patch\"," SECTION_ITEM, "patches");
    bad("\"do\":\"patch\"," FILE_ITEM ",\"patches\":[{\"offset\":0,\"write\":\"00\"}]", "only for a section");
    bad(PATCH "\"patches\":[]", "no list with something in it");
    bad(PATCH "\"patches\":{}", "no list with something in it");
    bad(PATCH "\"patches\":[1]", "line 2");
    bad(PATCH "\"patches\":[{\"write\":\"00\"}]", "either find or offset");
    bad(PATCH "\"patches\":[{\"offset\":0,\"find\":\"00\",\"write\":\"00\"}]", "either find or offset");
    bad(PATCH "\"patches\":[{\"offset\":0}]", "write is missing");
    bad(PATCH "\"patches\":[{\"find\":\"\",\"write\":\"00\"}]", "has another form");
    bad(PATCH "\"patches\":[{\"find\":\"0\",\"write\":\"00\"}]", "has another form");
    bad(PATCH "\"patches\":[{\"offset\":0,\"write\":\"00\",\"count\":1}]", "not known here");
}

static void test_items(void)
{
#define REMOVES(item) REMOVE "\"item\":{" item "}"
    good(REMOVES("\"guid\":\"" GUID("1") "\",\"number\":16,\"which\":\"all\""));
    good(REMOVES("\"volume\":\"" GUID("1") "\",\"which\":\"1/2\""));
    good(REMOVES("\"region\":\"bios\""));
    good(REMOVES("\"microcode\":\"0x906ea\""));
    good(REMOVES(PLACE ",\"type\":\"file\""));
    good(REMOVES(PLACE ",\"type\":\"file\",\"guid\":\"" GUID("1") "\",\"path\":\"0.1\",\"x-a\":1"));
    bad(REMOVES(""), "exactly one way");
    bad(REMOVES("\"x-a\":1"), "exactly one way");
    bad(REMOVES("\"which\":\"all\""), "exactly one way");
    bad(REMOVES("\"number\":16"), "exactly one way");
    bad(REMOVES("\"path\":\"0.1\""), "a path stands only");
    bad(REMOVES("\"path\":\"0.1\",\"guid\":\"" GUID("1") "\""), "a path stands only");
    bad(REMOVES("\"volume\":\"" GUID("1") "\",\"number\":16"), "only with a guid");
    bad(REMOVES("\"volume\":\"" GUID("1") "\",\"guid\":\"" GUID("1") "\""), "exactly one way");
    bad(REMOVES("\"region\":\"bios\",\"microcode\":\"0x1\""), "exactly one way");
    bad(REMOVES("\"region\":\"unknown\""), "not known here");
    bad(REMOVES("\"region\":\"BIOS\""), "line 2");
    bad(REMOVES("\"microcode\":\"906ea\""), "has another form");
    bad(REMOVES("\"guid\":\"" GUID("1") "\",\"number\":256"), "has another form");
    bad(REMOVES("\"guid\":\"" GUID("1") "\",\"which\":\"0/1\""), "has another form");
    bad(REMOVES("\"guid\":\"" GUID("1") "\",\"which\":1"), "has another form");
    bad(REMOVES("\"guid\":\"" GUID("1") "\",\"type\":\"file\""), "only one of place and type");
    bad(REMOVES(PLACE), "only one of place and type");
    bad(REMOVES(PLACE ",\"type\":\"file\",\"which\":\"all\""), "which can't stand with a place");
    bad(REMOVES(PLACE ",\"type\":\"file\",\"number\":1"), "named in two ways");
    bad(REMOVES(PLACE ",\"type\":\"file\",\"region\":\"bios\""), "named in two ways");
    bad(REMOVES(PLACE ",\"type\":\"other\""), "not known here");
    bad(REMOVES(PLACE ",\"type\":\"file\",\"name\":\"a\""), "not known here");
    bad(REMOVES("\"type\":\"file\",\"place\":[]"), "no list with something in it");
    bad(REMOVES("\"type\":\"file\",\"place\":[{\"at\":999,\"size\":2}]"), "image");
    good(REMOVES("\"type\":\"file\",\"place\":[{\"at\":1000,\"size\":0}]"));
    good(REMOVES("\"type\":\"file\",\"place\":[{\"at\":0,\"size\":1000},{\"at\":5000,\"size\":1}]"));
    bad(REMOVES("\"type\":\"file\",\"place\":[{\"at\":0,\"size\":1,\"a\":1}]"), "not known here");
}

static void test_starts_and_ends(void)
{
    static const struct {
        const char *U_NONNULL extra; /* In the start */
        const char *U_NONNULL end;
        const char *U_NONNULL answer;
    } cases[] = {{"", "", "changes"}, {",\"program\":\"a\",\"program_version\":\"1\"", "", "changes"},
        {",\"program\":\"a\"", "", "no"}, {",\"program_version\":\"1\"", "", "no"},
        {",\"x-a\":1", ",\"x-a\":1", "changes"},
        {",\"list\":1", "", "no"}, {",\"plan\":true", "", "no"}, {",\"data\":1", "", "no"}, {",\"a\":1", "", "no"},
        {"", ",\"exit\":\"done\",\"exit_code\":0", "no"}, {"", ",\"exit\":\"ended-otherwise\",\"exit_code\":1", "no"},
        {"", ",\"exit_code\":0", "no"}, {"", ",\"a\":1", "no"}};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof cases / sizeof *cases; i++) {
        doc_clear(&d);
        start(&d, "changes", -1, cases[i].extra);
        doc_add(&d, "{\"kind\":\"end\"%s}\n", cases[i].end); /* A list without a change is one too */
        EXPECT(&d, &nothing, cases[i].answer);
    }
    doc_clear(&d);
    start(&d, "changes", -1, "");
    doc_add(&d, "{\"kind\":\"problem\",\"text\":\"a\"}\n");
    end(&d, "");
    REFUSE(&d, &nothing, "from being finished");
    doc_clear(&d);
    start(&d, "changes", -1, "");
    doc_add(&d, "{\"kind\":\"change\"," REMOVE FILE_ITEM "}\n");
    doc_add(&d, "{\"kind\":\"change\"," REMOVES(PLACE ",\"type\":\"file\"") "}\n");
    end(&d, "");
    REFUSE(&d, &nothing, "line 3");
    doc_free(&d);
}

static void test_payload_without_folder(void)
{
    doc d = {NULL, 0, 0};
    holds held = nothing;
    held.has_no_folder = 1;
    with_change(&d, "\"do\":\"replace\"," FILE_ITEM ",\"file\":\"a\"");
    REFUSE(&d, &held, "folder");
    with_change(&d, "\"do\":\"replace\"," FILE_ITEM ",\"bytes\":\"00\"");
    EXPECT(&d, &held, "changes");
    doc_free(&d);
}

/* A region with two volumes, files and sections, and microcodes. Sections 24 have a GUID of their own */
static void put_image(doc *U_NONNULL d)
{
    doc_clear(d);
    start(d, "tree", 1000, "");
    item(d, "0", PADDING, 0, 0, 1000, "0+1000", "");
    item(d, "0.0", "region\",\"subtype\":\"bios", 0, 0, 900, "0+900", "");
    item(d, "0.0.0", VOLUME, 0, 10, 290, "0+300", HAS(GUID("9")));
    item(d, "0.0.0.0", RAW_FILE, 10, 0, 100, "10+100", HAS(GUID("1")));
    item(d, "0.0.0.0.0", SECTION("16"), 10, 0, 20, "10+20", "");
    item(d, "0.0.0.0.1", SECTION("2"), 30, 0, 40, "30+40", ",\"packing\":\"xz\",\"inner\":{\"at\":1000,\"size\":200}");
    item(d, "0.0.0.0.1.0", SECTION("16"), 1000, 0, 20, "30+40 0+20", "");
    item(d, "0.0.0.0.1.1", RAW_FILE, 1020, 0, 80, "30+40 20+80", HAS(GUID("2")));
    item(d, "0.0.0.0.1.1.0", SECTION("16"), 1020, 0, 20, "30+40 20+20", "");
    item(d, "0.0.0.0.1.1.1", SECTION("24"), 1040, 0, 20, "30+40 40+20", HAS(GUID("1")));
    item(d, "0.0.0.0.1.1.2", SECTION("24"), 1060, 0, 20, "30+40 60+20", HAS(GUID("2")));
    item(d, "0.0.0.0.1.2", RAW_FILE, 1100, 0, 40, "30+40 100+40", ""); /* A file without a GUID */
    item(d, "0.0.0.0.1.2.0", SECTION("16"), 1100, 0, 20, "30+40 100+20", "");
    item(d, "0.0.0.0.2", SECTION("16"), 70, 0, 20, "70+20", HAS(GUID("3"))); /* Its own GUID doesn't count */
    item(d, "0.0.1", VOLUME, 300, 10, 290, "300+300", HAS(GUID("9")));
    item(d, "0.0.1.0", RAW_FILE, 310, 0, 100, "310+100", HAS(GUID("1")));
    item(d, "0.0.2", "intel-microcode\",\"microcode\":\"0xa210", 600, 0, 50, "600+50", "");
    item(d, "0.0.3", "amd-microcode\",\"microcode\":\"0xa210", 650, 0, 50, "650+50", "");
    item(d, "0.0.4", "amd-microcode\",\"microcode\":\"0xa20f10", 700, 0, 50, "700+50", "");
    item(d, "0.0.5", "amd-microcode\",\"microcode\":\"0xffffffffffffffff", 750, 0, 50, "750+50", "");
    item(d, "0.0.6", "directory-region\",\"subtype\":\"microcode", 800, 0, 50, "800+50", "");
    item(d, "0.1", "region\",\"subtype\":\"new-one", 900, 0, 50, "900+50", "");
    item(d, "0.2", "region\",\"subtype\":\"me", 950, 0, 50, "950+50", "");
    end(d, "done");
}

#define FIRST "0.0.0.0"
#define IN_FIRST "0.0.0.0.1"

static void test_selection(void)
{
    static const struct {
        const char *U_NONNULL item;
        const char *U_NONNULL answer;
    } cases[] = {
        {"\"guid\":\"" GUID("1") "\"", "no"},
        {"\"guid\":\"" GUID("1") "\",\"which\":\"all\"", "changes 2:" FIRST ",0.0.1.0"},
        {"\"guid\":\"" GUID("1") "\",\"which\":\"1/2\"", "changes 2:" FIRST},
        {"\"guid\":\"" GUID("1") "\",\"which\":\"2/2\"", "changes 2:0.0.1.0"},
        {"\"guid\":\"" GUID("1") "\",\"which\":\"1/3\"", "no"},
        {"\"guid\":\"" GUID("1") "\",\"which\":\"1/1\"", "no"},
        {"\"guid\":\"" GUID("2") "\"", "changes 2:" IN_FIRST ".1"},
        {"\"guid\":\"" GUID("3") "\"", "no"},
        {"\"guid\":\"" GUID("3") "\",\"which\":\"all\"", "no"},
        {"\"guid\":\"" GUID("9") "\"", "no"},
        {"\"guid\":\"" GUID("1") "\",\"number\":16,\"which\":\"all\"",
         "changes 2:" FIRST ".0," IN_FIRST ".0," FIRST ".2"},
        {"\"guid\":\"" GUID("1") "\",\"number\":16,\"which\":\"3/3\"", "changes 2:" FIRST ".2"},
        {"\"guid\":\"" GUID("2") "\",\"number\":16", "changes 2:" IN_FIRST ".1.0"},
        {"\"guid\":\"" GUID("3") "\",\"number\":16", "no"},
        {"\"guid\":\"" GUID("1") "\",\"number\":2", "changes 2:" IN_FIRST},
        {"\"guid\":\"" GUID("1") "\",\"number\":24", "changes 2:" IN_FIRST ".1.1"},
        {"\"guid\":\"" GUID("2") "\",\"number\":24,\"which\":\"all\"", "changes 2:" IN_FIRST ".1.1," IN_FIRST ".1.2"},
        {"\"volume\":\"" GUID("9") "\",\"which\":\"all\"", "changes 2:0.0.0,0.0.1"},
        {"\"volume\":\"" GUID("9") "\"", "no"},
        {"\"volume\":\"" GUID("1") "\"", "no"},
        {"\"region\":\"bios\"", "changes 2:0.0"},
        {"\"region\":\"me\"", "changes 2:0.2"},
        {"\"region\":\"gbe\"", "no"},
        {"\"region\":\"microcode\"", "no"},
        {"\"microcode\":\"0xa210\",\"which\":\"all\"", "changes 2:0.0.2,0.0.3"},
        {"\"microcode\":\"0xa20f10\",\"which\":\"all\"", "changes 2:0.0.3,0.0.4"},
        {"\"microcode\":\"0xa20f0f10\"", "changes 2:0.0.4"},
        {"\"microcode\":\"0xffffffffffffffff\"", "changes 2:0.0.5"},
        {"\"microcode\":\"0x1\"", "no"},
        {"\"place\":[{\"at\":10,\"size\":100}],\"type\":\"file\"", "changes 2:" FIRST},
        {"\"place\":[{\"at\":10,\"size\":100}],\"type\":\"file\",\"path\":\"0.7\"", "changes 2:" FIRST},
        {"\"place\":[{\"at\":10,\"size\":100}],\"type\":\"file\",\"guid\":\"" GUID("1") "\"", "changes 2:" FIRST},
        {"\"place\":[{\"at\":10,\"size\":100}],\"type\":\"file\",\"guid\":\"" GUID("2") "\"", "no"},
        {"\"place\":[{\"at\":10,\"size\":100}],\"type\":\"volume\"", "no"},
        {"\"place\":[{\"at\":10,\"size\":99}],\"type\":\"file\"", "no"},
        {"\"place\":[{\"at\":650,\"size\":50}],\"type\":\"amd-microcode\",\"guid\":\"" GUID("1") "\"", "no"},
        {"\"place\":[{\"at\":30,\"size\":40},{\"at\":20,\"size\":80}],\"type\":\"file\"", "changes 2:" IN_FIRST ".1"}};
    doc d = {NULL, 0, 0};
    holds held = nothing;
    utef_tree *tree;
    size_t i;
    put_image(&d);
    EXPECT(&d, &nothing, "tree 23");
    tree = tree_of(&d);
    held.tree = tree;
    held.has_image = 1;
    for (i = 0; i < sizeof cases / sizeof *cases; i++) {
        doc_clear(&d);
        start(&d, "changes", 1000, "");
        doc_add(&d, "{\"kind\":\"change\"," REMOVE "\"item\":{%s}}\n", cases[i].item);
        end(&d, "");
        EXPECT(&d, &held, cases[i].answer);
    }
    /* A patch is for all sections that fit, and may fit none */
#define PATCHES ",\"patches\":[{\"offset\":0,\"write\":\"00\"}]"
    with_change(&d, "\"do\":\"patch\"," SECTION_ITEM PATCHES);
    EXPECT(&d, &held, "changes 2:" FIRST ".0," IN_FIRST ".0," FIRST ".2");
    with_change(&d, "\"do\":\"patch\",\"item\":{\"guid\":\"" GUID("4") "\",\"number\":16}" PATCHES);
    EXPECT(&d, &held, "changes 2:");
    with_change(&d, "\"do\":\"patch\",\"item\":{\"guid\":\"" GUID("4") "\",\"number\":16,\"which\":\"all\"}" PATCHES);
    REFUSE(&d, &held, "another number of items");
    with_change(&d, "\"do\":\"patch\",\"item\":{\"place\":[{\"at\":10,\"size\":21}],\"type\":\"section\"}" PATCHES);
    REFUSE(&d, &held, "no item fits");
    with_change(&d, "\"do\":\"patch\",\"item\":{\"place\":[{\"at\":10,\"size\":100}],\"type\":\"file\"}" PATCHES);
    REFUSE(&d, &held, "only for a section");
    /* A list for no image, for another one, and a reader without the image */
    doc_clear(&d);
    start(&d, "changes", -1, "");
    doc_add(&d, "{\"kind\":\"change\"," REMOVE "\"item\":{\"region\":\"me\"}}\n");
    end(&d, "");
    EXPECT(&d, &held, "changes 2:0.2");
    with_change(&d, REMOVE "\"item\":{\"region\":\"gbe\"}");
    held.has_image = 0;
    EXPECT(&d, &held, "changes");
    held.has_other_image = 1;
    REFUSE(&d, &held, "another image");
    if (tree != NULL)
        utef_tree_free(tree);
    doc_free(&d);
}

/* A tree with one more item, or up to three of which each lies in the one before. An unknown type that could be a file,
   a section, a volume or microcode leaves only places to name items by */
static void test_unclear_trees(void)
{
    static const struct {
        const char *U_NONNULL around;
        const char *U_NONNULL inside; /* Empty if there is none */
        const char *U_NONNULL deepest; /* The same */
        int is_unclear;
    } cases[] = {
        {"other", "", "", 0},
        {"other\",\"subtype\":\"bios\",\"name\":\"a", "", "", 0},
        {"other\",\"number\":0,\"x-\":\"", "", "", 1},
        {"other\",\"guid\":\"" GUID("5"), "", "", 1},
        {"other\",\"microcode\":\"0x0", "", "", 1},
        {"region\",\"subtype\":\"other", "", "", 0},
        {"other", PADDING, "", 0},
        {"other", VOLUME, "", 0},
        {"other", RAW_FILE, "", 0},
        {"other", SECTION("16"), "", 1},
        {"other", PADDING, SECTION("16"), 1},
        {"other", "another", SECTION("16"), 1},
        {"other", RAW_FILE, SECTION("16"), 0},
        {RAW_FILE, "other", SECTION("16"), 1},
        {"sound", SECTION("16"), "", 0},
        {PADDING, "other\",\"guid\":\"" GUID("5"), "", 1},
        {RAW_FILE, "other", "", 0}};
    static const char *const by_key[] = {"\"guid\":\"" GUID("1") "\"", "\"guid\":\"" GUID("1") "\",\"number\":16",
        "\"volume\":\"" GUID("9") "\"", "\"region\":\"me\"", "\"microcode\":\"0xa210\"",
        "\"guid\":\"" GUID("1") "\",\"which\":\"all\""};
    static const char *const by_place[] = {"\"place\":[{\"at\":10,\"size\":100}],\"type\":\"file\"",
        "\"place\":[{\"at\":10,\"size\":100}],\"type\":\"file\",\"guid\":\"" GUID("1") "\"",
        "\"place\":[{\"at\":10,\"size\":20}],\"type\":\"section\""};
    doc d = {NULL, 0, 0};
    size_t i, j;
    for (i = 0; i < sizeof cases / sizeof *cases; i++) {
        holds held = nothing;
        utef_tree *tree;
        doc_clear(&d);
        start(&d, "tree", 1000, "");
        item(&d, "0", PADDING, 0, 0, 1000, "0+1000", "");
        item(&d, "0.0", VOLUME, 0, 0, 300, "0+300", HAS(GUID("9")));
        item(&d, "0.0.0", RAW_FILE, 10, 0, 100, "10+100", HAS(GUID("1")));
        item(&d, "0.0.0.0", SECTION("16"), 10, 0, 20, "10+20", "");
        item(&d, "0.1", "region\",\"subtype\":\"me", 300, 0, 100, "300+100", "");
        item(&d, "0.2", "intel-microcode\",\"microcode\":\"0xa210", 400, 0, 100, "400+100", "");
        item(&d, "0.3", cases[i].around, 500, 0, 100, "500+100", "");
        if (cases[i].inside[0] != 0)
            item(&d, "0.3.0", cases[i].inside, 510, 0, 10, "510+10", "");
        if (cases[i].deepest[0] != 0)
            item(&d, "0.3.0.0", cases[i].deepest, 510, 0, 5, "510+5", "");
        end(&d, "done");
        tree = tree_of(&d);
        CHECK(tree != NULL);
        held.tree = tree;
        for (held.has_image = 0; held.has_image < 2; held.has_image++) {
            for (j = 0; j < sizeof by_key / sizeof *by_key; j++) {
                static const char *const found[] = {"0.0.0", "0.0.0.0", "0.0", "0.1", "0.2", "0.0.0"};
                char answer[40];
                doc_clear(&d);
                start(&d, "changes", -1, "");
                doc_add(&d, "{\"kind\":\"change\"," REMOVE "\"item\":{%s}}\n", by_key[j]);
                end(&d, "");
                print_into(answer, sizeof answer, held.has_image ? "changes 2:%s" : "changes", found[j]);
                if (cases[i].is_unclear && held.has_image) /* Without the image nothing is looked for */
                    REFUSE(&d, &held, "only a place is clear");
                else
                    EXPECT(&d, &held, AS_WORDS(answer));
            }
            for (j = 0; j < sizeof by_place / sizeof *by_place; j++) {
                doc_clear(&d);
                start(&d, "changes", 1000, "");
                doc_add(&d, "{\"kind\":\"change\"," REMOVE "\"item\":{%s}}\n", by_place[j]);
                end(&d, "");
                EXPECT(&d, &held, !held.has_image ? "changes" : j == 2 ? "changes 2:0.0.0.0" : "changes 2:0.0.0");
            }
            /* A list names no unknown type, even if the tree has it */
            doc_clear(&d);
            start(&d, "changes", 1000, "");
            doc_add(&d, "{\"kind\":\"change\"," REMOVE
                    "\"item\":{\"place\":[{\"at\":500,\"size\":100}],\"type\":\"other\"}}\n");
            end(&d, "");
            REFUSE(&d, &held, "not known here");
        }
        utef_tree_free(tree);
    }
    doc_free(&d);
}

static void put_patches(doc *U_NONNULL d, int lines, int patches, size_t find)
{
    int i, j;
    doc_clear(d);
    start(d, "changes", -1, "");
    for (i = 0; i < lines; i++) {
        doc_add(d, "{\"kind\":\"change\"," PATCH "\"patches\":[");
        for (j = 0; j < patches; j++) {
            doc_add(d, "%s{\"find\":\"", j == 0 ? "" : ",");
            doc_fill(d, '.', find * 2);
            doc_add(d, "\",\"write\":\"00\"}");
        }
        doc_add(d, "]}\n");
    }
    end(d, "");
}

static void test_many_patches(void)
{
    doc d = {NULL, 0, 0};
    put_patches(&d, 1, 64, 1);
    EXPECT(&d, &nothing, "changes");
    put_patches(&d, 1, 65, 1);
    REFUSE(&d, &nothing, "more than 64 patches");
    put_patches(&d, 64, 64, 1);
    EXPECT(&d, &nothing, "changes");
    put_patches(&d, 65, 64, 1);
    REFUSE(&d, &nothing, "line 66: the list has more than 4096 patches");
    put_patches(&d, 256, 1, 4096);
    EXPECT(&d, &nothing, "changes");
    put_patches(&d, 1, 1, 4097);
    REFUSE(&d, &nothing, "more than 4096 bytes");
    put_patches(&d, 257, 1, 4096);
    REFUSE(&d, &nothing, "more than 1048576 bytes");
    doc_free(&d);
}

void test_changes(void)
{
    test_fields();
    test_items();
    test_starts_and_ends();
    test_payload_without_folder();
    test_selection();
    test_unclear_trees();
    test_many_patches();
}
