/* SPDX-License-Identifier: BSD-2-Clause */
/* The items of a tree: their fields, places and data, and items in two parts */
#include "test.h"

/* A tree of 100 bytes: a volume with two files, the second with a packed section of 40 bytes inside, which has a
   padding of 10 bytes at 5. The parts are put together by the tests, which change one of them */
static void good_tree(doc *U_NONNULL d)
{
    doc_clear(d);
    start(d, "tree", 100, "");
    item(d, "0", PADDING, 0, 10, 90, "0+100", "");
    item(d, "0.0", VOLUME, 10, 20, 70, "10+90", "");
    item(d, "0.0.0", RAW_FILE, 30, 4, 6, "30+10", ",\"alignment\":2" HAS(GUID("1")));
    item(d, "0.0.1", RAW_FILE, 42, 4, 40, "42+45", ",\"tail\":1");
    item(d, "0.0.1.0", SECTION("2"), 50, 4, 16, "50+20", ",\"packing\":\"lzma\",\"inner\":{\"at\":100,\"size\":40}");
    item(d, "0.0.1.0.0", PADDING, 105, 0, 10, "50+20 5+10", "");
}

/* The good tree with one more line, which is about something behind its last item */
static void refuse_with(const char *U_NONNULL path, const char *U_NONNULL type, int at, int header, int body,
                        const char *U_NONNULL place, const char *U_NONNULL extra, const char *U_NONNULL why)
{
    doc d = {NULL, 0, 0};
    good_tree(&d);
    item(&d, path, type, at, header, body, place, extra);
    end(&d, "done");
    REFUSE(&d, &nothing, why);
    doc_free(&d);
}

static void expect_with(const char *U_NONNULL path, const char *U_NONNULL type, int at, int header, int body,
                        const char *U_NONNULL place, const char *U_NONNULL extra)
{
    doc d = {NULL, 0, 0};
    good_tree(&d);
    item(&d, path, type, at, header, body, place, extra);
    end(&d, "done");
    EXPECT(&d, &nothing, "tree 7");
    doc_free(&d);
}

static void test_places(void)
{
    doc d = {NULL, 0, 0};
    good_tree(&d);
    end(&d, "done");
    EXPECT(&d, &nothing, "tree 6");
    /* Next to the last item, in the inner */
    expect_with("0.0.1.0.1", PADDING, 115, 0, 25, "50+20 15+25", "");
    expect_with("0.0.1.0.1", PADDING, 140, 0, 0, "50+20 40+0", "");
    expect_with("0.0.1.0.1", PADDING, 120, 5, 5, "50+20 20+10", ",\"alignment\":10");
    refuse_with("0.0.1.0.1", PADDING, 114, 0, 5, "50+20 14+5", "", "behind the one before it");
    refuse_with("0.0.1.0.1", PADDING, 105, 0, 5, "50+20 5+5", "", "behind the one before it");
    refuse_with("0.0.1.0.1", PADDING, 110, 0, 0, "50+20 10+0", "", "behind the one before it");
    refuse_with("0.0.1.0.1", PADDING, 115, 0, 26, "50+20 15+26", "", "in the one around it");
    refuse_with("0.0.1.0.1", PADDING, 115, 0, 25, "50+20 15+25", ",\"alignment\":1", "in the one around it");
    refuse_with("0.0.1.0.1", PADDING, 141, 0, 0, "50+20 41+0", "", "in the one around it");
    refuse_with("0.0.1.0.1", PADDING, 99, 0, 1, "50+20 0+1", "", "in the one around it");
    refuse_with("0.0.1.0.1", PADDING, 115, 0, 5, "50+20 115+5", "", "that of the bytes");
    refuse_with("0.0.1.0.1", PADDING, 115, 0, 5, "50+20 15+6", "", "that of the bytes");
    refuse_with("0.0.1.0.1", PADDING, 115, 0, 5, "50+21 15+5", "", "that of the bytes");
    refuse_with("0.0.1.0.1", PADDING, 115, 0, 5, "42+45 15+5", "", "that of the bytes");
    refuse_with("0.0.1.0.1", PADDING, 115, 0, 5, "15+5", "", "number of ranges");
    refuse_with("0.0.1.0.1", PADDING, 115, 0, 5, "50+20 0+40 15+5", "", "number of ranges");
    /* In the image */
    expect_with("0.0.2", PADDING, 87, 0, 13, "87+13", "");
    refuse_with("0.0.2", PADDING, 86, 0, 5, "86+5", "", "behind the one before it");
    refuse_with("0.0.2", PADDING, 87, 0, 14, "87+14", "", "in the one around it");
    expect_with("0.0.0.0", PADDING, 34, 0, 6, "34+6", "");
    refuse_with("0.0.0.0", PADDING, 33, 0, 6, "33+6", "", "in the one around it");
    refuse_with("0.0.1.1", PADDING, 70, 0, 17, "70+17", "", "in the one around it"); /* In the tail */
    /* The order of the rows */
    refuse_with("0.0.1.0.2", PADDING, 115, 0, 5, "50+20 15+5", "", "before the one next to it");
    refuse_with("0.0.1.0.0", PADDING, 115, 0, 5, "50+20 15+5", "", "comes twice");
    refuse_with("0.0.2.0", PADDING, 90, 0, 5, "90+5", "", "before the one around it");
    refuse_with("0", PADDING, 0, 0, 100, "0+100", "", "root comes twice");
    refuse_with("1", PADDING, 0, 0, 100, "0+100", "", "begins with the root");
    refuse_with("0.0.9007199254740991.0", PADDING, 90, 0, 5, "90+5", "", "before the one around it");
    /* The same place */
    expect_with("0.0.1.0.0.0", VOLUME, 105, 0, 10, "50+20 5+10", "");
    refuse_with("0.0.1.0.0.0", PADDING, 105, 0, 10, "50+20 5+10", "", "the same place and type");
    refuse_with("0.0.1.0.0.0.0", PADDING, 105, 0, 10, "50+20 5+10", "", "before the one around it");
    doc_free(&d);
}

static void test_inners(void)
{
    doc d = {NULL, 0, 0};
    expect_with("0.0.2", PADDING, 87, 0, 13, "87+13", ",\"packing\":\"lz4\",\"inner\":{\"at\":140,\"size\":0}");
    expect_with("0.0.2", PADDING, 87, 0, 13, "87+13", ",\"packing\":\"other-one\",\"inner\":{\"at\":140,\"size\":9}");
    refuse_with("0.0.2", PADDING, 87, 0, 13, "87+13", ",\"packing\":\"lz4\",\"inner\":{\"at\":141,\"size\":9}",
                "where the data before it ends");
    refuse_with("0.0.2", PADDING, 87, 0, 13, "87+13", ",\"packing\":\"lz4\",\"inner\":{\"at\":100,\"size\":9}",
                "where the data before it ends");
    expect_with("0.0.2", PADDING, 87, 0, 13, "87+13",
                ",\"packing\":\"lz4\",\"inner\":{\"at\":140,\"size\":4294967156}");
    refuse_with("0.0.2", PADDING, 87, 0, 13, "87+13",
                ",\"packing\":\"lz4\",\"inner\":{\"at\":140,\"size\":4294967157}", "largest size");
    refuse_with("0.0.2", PADDING, 87, 0, 13, "87+13", ",\"packing\":\"Lz4\"", "has another form");
    good_tree(&d);
    item(&d, "0.0.2", PADDING, 87, 0, 13, "87+13", ",\"packing\":\"lz4\",\"inner\":{\"at\":140,\"size\":8}");
    item(&d, "0.0.2.0", VOLUME, 140, 0, 8, "87+13 0+8", ",\"packing\":\"lz4\",\"inner\":{\"at\":148,\"size\":8}");
    end(&d, "done");
    EXPECT(&d, &nothing, "tree 8");
    good_tree(&d);
    item(&d, "0.0.1.1", PADDING, 70, 0, 16, "70+16", ""); /* A gap before it is allowed, and it has no inner */
    item(&d, "0.0.1.1.0", VOLUME, 70, 0, 16, "70+16", ",\"packing\":\"lz4\",\"inner\":{\"at\":140,\"size\":8}");
    end(&d, "done");
    EXPECT(&d, &nothing, "tree 8");
    doc_clear(&d);
    /* data.size and the inners */
#define DATA(size) ",\"data\":{\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\"" \
                   ",\"size\":" size "}"
#define WITH_DATA(size, answer) \
    doc_clear(&d); \
    start(&d, "tree", 10, DATA(size)); \
    item(&d, "0", PADDING, 0, 0, 10, "0+10", ""); \
    item(&d, "0.0", PADDING, 0, 0, 9, "0+9", ",\"packing\":\"xz\",\"inner\":{\"at\":10,\"size\":7}"); \
    end(&d, "done"); \
    EXPECT(&d, &nothing, answer)
    WITH_DATA("17", "tree 2");
    WITH_DATA("16", "no");
    WITH_DATA("18", "no");
    WITH_DATA("9", "no");
    doc_clear(&d);
    start(&d, "tree", 10, DATA("11"));
    item(&d, "0", PADDING, 0, 0, 10, "0+10", "");
    end(&d, "done");
    REFUSE(&d, &nothing, "the data doesn't end where");
    {
        static const utef_data_answer answers[] = {UTEF_DATA_MISSING, UTEF_DATA_NO_FILE, UTEF_DATA_OTHER_SIZE,
                                                   UTEF_DATA_OTHER_HASH, UTEF_DATA_OTHER_IMAGE};
        size_t i;
        for (i = 0; i < sizeof answers / sizeof *answers; i++) {
            holds held = nothing;
            held.data = answers[i];
            doc_clear(&d);
            start(&d, "tree", 10, DATA("10"));
            item(&d, "0", PADDING, 0, 0, 10, "0+10", "");
            end(&d, "done");
            EXPECT(&d, &nothing, "tree 1");
            REFUSE(&d, &held, "the data file");
        }
    }
    doc_free(&d);
}

/* Two items without bytes can have one place in two others next to each other. Only one of them can have an inner */
static void test_empty_items(void)
{
    static const struct {
        const char *U_NONNULL second;
        const char *U_NONNULL inner;
        const char *U_NONNULL why;
    } cases[] = {{"free-space", "", ""}, {VOLUME, "", "the same place and type"},
                 {"free-space", ",\"packing\":\"xz\",\"inner\":{\"at\":65,\"size\":1}", "with an inner has the same"}};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof cases / sizeof *cases; i++) {
        doc_clear(&d);
        start(&d, "tree", 64, "");
        item(&d, "0", PADDING, 0, 0, 64, "0+64", "");
        item(&d, "0.0", PADDING, 0, 0, 10, "0+10", "");
        item(&d, "0.0.0", VOLUME, 10, 0, 0, "10+0", ",\"packing\":\"xz\",\"inner\":{\"at\":64,\"size\":1}");
        item(&d, "0.1", PADDING, 10, 0, 10, "10+10", "");
        item(&d, "0.1.0", cases[i].second, 10, 0, 0, "10+0", cases[i].inner);
        end(&d, "done");
        if (i == 0)
            EXPECT(&d, &nothing, "tree 5");
        else
            REFUSE(&d, &nothing, cases[i].why);
    }
    doc_free(&d);
}

static void test_roots(void)
{
    static const struct {
        const char *U_NONNULL place;
        const char *U_NONNULL extra;
        const char *U_NONNULL answer;
        int at;
        int header;
        int body;
    } roots[] = {{"0+100", "", "tree 1", 0, 28, 72}, {"0+100", ",\"tail\":8", "tree 1", 0, 28, 64},
                 {"0+99", "", "no", 0, 0, 100}, {"0+99", "", "no", 0, 0, 99}, {"1+100", "", "no", 1, 0, 100},
                 {"0+100 0+1", "", "no", 0, 0, 100}, {"0+100", ",\"alignment\":1", "no", 0, 0, 100},
                 {"0+100", ",\"packing\":\"xor\"", "no", 0, 0, 100},
                 {"0+100", ",\"inner\":{\"at\":100,\"size\":100}", "no", 0, 0, 100},
                 {"0+100", ",\"image_ranges\":[{\"at\":0,\"size\":1}]", "no", 0, 0, 100},
                 {"0+100", ",\"continues\":{\"place\":[{\"at\":0,\"size\":100}],\"type\":\"file\"}", "no", 0, 0, 100}};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof roots / sizeof *roots; i++) {
        doc_clear(&d);
        start(&d, "tree", 100, "");
        item(&d, "0", PADDING, roots[i].at, roots[i].header, roots[i].body, roots[i].place, roots[i].extra);
        end(&d, "done");
        EXPECT(&d, &nothing, roots[i].answer);
    }
    doc_clear(&d);
    start(&d, "tree", 0, ""); /* An image without bytes is still one */
    item(&d, "0", PADDING, 0, 0, 0, "0+0", "");
    end(&d, "done");
    EXPECT(&d, &nothing, "tree 1");
    doc_clear(&d);
    start(&d, "tree", 100, "");
    end(&d, "done");
    REFUSE(&d, &nothing, "no items");
    doc_clear(&d);
    start(&d, "tree", 100, "");
    item(&d, "0", PADDING, 0, 0, 100, "0+100", "");
    end(&d, "no-memory");
    REFUSE(&d, &nothing, "was not finished");
    doc_clear(&d);
    start(&d, "tree", -1, "");
    item(&d, "0", PADDING, 0, 0, 100, "0+100", "");
    end(&d, "done");
    REFUSE(&d, &nothing, "names no image");
    doc_free(&d);
}

static void test_types(void)
{
    static const struct {
        const char *U_NONNULL type;
        const char *U_NONNULL answer;
    } types[] = {{"padding", "no"}, {"padding\",\"subtype\":\"other", "tree 2"}, {"other", "tree 2"},
        {"Padding", "no"}, {"other-", "no"}, {"", "no"}, {"free-space\",\"subtype\":\"Data", "no"},
        {"free-space", "tree 2"}, {"free-space\",\"subtype\":\"unknown", "tree 2"},
        {"free-space\",\"subtype\":\"other", "tree 2"}, {"free-space\",\"name\":\"a", "tree 2"},
        {"free-space\",\"number\":1,\"x-\":\"", "no"}, {"section\",\"subtype\":\"raw", "no"},
        {"section\",\"number\":1,\"x-\":\"", "no"}, {"file\",\"number\":1,\"x-\":\"", "no"}, {"volume", "no"},
        {"intel-microcode\",\"microcode\":\"0x1\",\"subtype\":\"other", "tree 2"},
        {"intel-microcode\",\"microcode\":\"0x1\",\"guid\":\"" GUID("1"), "no"},
        /* An unknown type can have each of the four fields, and only their forms are checked */
        {"other\",\"subtype\":\"other", "tree 2"}, {"other\",\"subtype\":\"Other", "no"},
        {"other\",\"number\":255,\"x-\":\"", "tree 2"}, {"other\",\"number\":256,\"x-\":\"", "no"},
        {"other\",\"guid\":\"" GUID("1"), "tree 2"}, {"other\",\"guid\":\"a", "no"},
        {"other\",\"microcode\":\"0x1", "tree 2"}, {"other\",\"microcode\":\"1", "no"},
        {"other\",\"name\":\"a", "tree 2"}, {"other\",\"name\":\"a\",\"guid\":\"" GUID("1"), "no"},
        {"other\",\"number\":1,\"microcode\":\"0x1\",\"subtype\":\"a\",\"guid\":\"" GUID("1"), "tree 2"},
        {"free-space\",\"guid\":\"" GUID("1"), "no"}, {"region\",\"subtype\":\"bios\",\"guid\":\"" GUID("1"), "no"},
        {"volume\",\"subtype\":\"ffs2\",\"guid\":\"" GUID("1"), "tree 2"},
        {"volume\",\"subtype\":\"ffs2\",\"name\":\"a\",\"guid\":\"" GUID("1"), "no"},
        {"volume\",\"subtype\":\"ffs2\",\"number\":1,\"x-\":\"", "no"}, {"file\",\"subtype\":\"raw", "no"},
        {"file\",\"subtype\":\"raw\",\"number\":256,\"x-\":\"", "no"},
        {"file\",\"subtype\":\"raw\",\"number\":255,\"x-\":\"", "tree 2"}, {"intel-microcode", "no"},
        {"intel-microcode\",\"microcode\":\"0x1", "tree 2"}, {"free-space\",\"microcode\":\"0x1", "no"},
        {"amd-microcode\",\"microcode\":\"0x1\",\"address\":\"0xff", "tree 2"},
        {"free-space\",\"coverage\":{\"amount\":\"full\",\"by\":\"hash\",\"result\":\"valid\"},\"x-\":\"", "tree 2"},
        {"free-space\",\"coverage\":{\"amount\":\"full\",\"by\":\"hash\",\"result\":\"unknown\"},\"x-\":\"", "no"},
        {"free-space\",\"coverage\":{\"amount\":\"full\",\"by\":\"hash\"},\"x-\":\"", "no"},
        {"free-space\",\"module\":1,\"x-\":\"", "no"}, {"free-space\",\"line\":1,\"x-\":\"", "no"},
        {"free-space\",\"image\":1,\"x-\":\"", "no"}, {"free-space\",\"module_\":1,\"x-\":\"", "tree 2"},
        {"free-space\",\"which\":1,\"offset\":null,\"x-\":\"", "tree 2"}, {"free-space\",\"tail\":0,\"x-\":\"", "no"},
        {"free-space\",\"alignment\":0,\"x-\":\"", "no"}, {"free-space\",\"text\":\"", "no"}};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof types / sizeof *types; i++) {
        doc_clear(&d);
        start(&d, "tree", 64, "");
        item(&d, "0", PADDING, 0, 0, 64, "0+64", "");
        item(&d, "0.0", types[i].type, 0, 0, 10, "0+10", "");
        end(&d, "done");
        EXPECT(&d, &nothing, types[i].answer);
    }
    doc_free(&d);
}

/* The order of the lines may be another one than that of the paths */
static void test_order_of_lines(void)
{
    doc d = {NULL, 0, 0};
    int round;
    start(&d, "tree", 64, "");
    message(&d, "0+64", "padding");
    item(&d, "0", PADDING, 0, 0, 64, "0+64", "");
    end(&d, "done");
    REFUSE(&d, &nothing, "no item before it");
    for (round = 0; round < 2; round++) {
        doc_clear(&d);
        start(&d, "tree", 64, "");
        doc_add(&d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\"}\n");
        item(&d, "0", PADDING, 0, 0, 64, "0+64", "");
        item(&d, "0.0", PADDING, 0, 0, 10, "0+10", ",\"packing\":\"xz\",\"inner\":{\"at\":64,\"size\":5}");
        item(&d, "0.1", PADDING, 10, 0, 10, "10+10", ",\"packing\":\"xz\",\"inner\":{\"at\":69,\"size\":5}");
        item(&d, "0.0.0", PADDING, 64, 0, 5, "0+10 0+5", "");
        message(&d, "0+10 0+5", "padding");
        item(&d, "0.2", PADDING, 20, 0, 10, "20+10", "");
        item(&d, "0.1.0", PADDING, 69, 0, 5, "10+10 0+5", "");
        message(&d, "10+10", round == 0 ? "padding" : "volume");
        end(&d, "done");
        if (round == 0)
            EXPECT(&d, &nothing, "tree 6");
        else
            REFUSE(&d, &nothing, "no item before it");
    }
    doc_free(&d);
}

/* Two unknown types are the same if their names are */
static void test_unknown_types(void)
{
    static const struct {
        const char *U_NONNULL around;
        const char *U_NONNULL inside;
        const char *U_NONNULL pointed;
        const char *U_NONNULL why;
    } cases[] = {{"other", "another", "other", ""}, {"other", "another", "another", ""},
                 {"other", "sound", "sound", ""}, {"other", "another\",\"subtype\":\"other", "other", ""},
                 {"other", "other", "other", "the same place and type"},
                 {"other\",\"subtype\":\"a", "other\",\"subtype\":\"b", "other", "the same place and type"},
                 {"other", "another", "sound", "no item before it"}, {"other", "another", "othe", "no item before it"},
                 {"other", "sound\",\"subtype\":\"new", "new", "no item before it"}};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof cases / sizeof *cases; i++) {
        doc_clear(&d);
        start(&d, "tree", 64, "");
        item(&d, "0", "new-image", 0, 0, 64, "0+64", "");
        item(&d, "0.0", cases[i].around, 0, 0, 10, "0+10", "");
        item(&d, "0.0.0", cases[i].inside, 0, 0, 10, "0+10", "");
        message(&d, "0+10", cases[i].pointed);
        end(&d, "done");
        if (cases[i].why[0] == 0)
            EXPECT(&d, &nothing, "tree 3");
        else
            REFUSE(&d, &nothing, cases[i].why);
    }
    doc_free(&d);
}

/* What the library tells about an item */
static void test_items(void)
{
    doc d = {NULL, 0, 0};
    utef_tree *tree;
    good_tree(&d);
    item(&d, "0.0.2", "file\",\"subtype\":\"later\",\"number\":240,\"x-\":\"", 87, 4, 6, "87+10", "");
    item(&d, "0.0.2.0", SECTION("2"), 91, 4, 2, "91+6", ",\"packing\":\"later\",\"inner\":{\"at\":140,\"size\":4}");
    item(&d, "0.1", "amd-microcode\",\"microcode\":\"0xa210", 100, 0, 0, "100+0", "");
    end(&d, "done");
    tree = tree_of(&d);
    CHECK(tree != NULL);
    if (tree != NULL) {
        const utef_item volume = utef_tree_item(tree, 1), file = utef_tree_item(tree, 2);
        const utef_item packed = utef_tree_item(tree, 4), later = utef_tree_item(tree, 6);
        const utef_item inside = utef_tree_item(tree, 7), microcode = utef_tree_item(tree, 8);
        CHECK(utef_tree_count(tree) == 9);
        CHECK(volume.number == -1 && volume.child_count == 3 && volume.parent == 0 && !volume.has_inner);
        CHECK(volume.subtype != NULL && strcmp(volume.subtype, "ffs2") == 0 && volume.packing == NULL);
        CHECK(file.number == 1 && file.has_guid && file.alignment == 2 && file.row == 0 && file.microcode == 0);
        CHECK(packed.packing != NULL && strcmp(packed.packing, "lzma") == 0);
        CHECK(packed.has_inner && packed.inner.at == 100 && packed.inner.size == 40);
        CHECK(strcmp(later.type, "file") == 0 && later.number == 240 && !later.has_guid && later.row == 2);
        CHECK(later.subtype != NULL && strcmp(later.subtype, "later") == 0);
        CHECK(inside.packing != NULL && strcmp(inside.packing, "later") == 0);
        CHECK(microcode.subtype == NULL && microcode.microcode == 0xa210 && microcode.number == -1);
        CHECK(microcode.has_microcode && !file.has_microcode && microcode.is_type_known);
        CHECK(utef_tree_child(tree, 1, 2) == 6 && utef_tree_child(tree, 1, 3) == UTEF_NONE);
        CHECK(utef_tree_child(tree, 9, 0) == UTEF_NONE);
    }
    utef_tree_free(tree);
    doc_free(&d);
}

void test_trees(void)
{
    test_places();
    test_inners();
    test_empty_items();
    test_roots();
    test_types();
    test_order_of_lines();
    test_unknown_types();
    test_items();
}

/* Items in two parts. A volume from 10 to 30 goes on from 60 to 80, and has two files of 15 and 20 bytes in it, the
   second of them on both sides of the cut. Each field of the parts can be another one */

typedef struct parts {
    const char *U_NONNULL joined_type;
    const char *U_NONNULL joined;      /* The fields of the first part behind its place */
    const char *U_NONNULL rest_type;
    const char *U_NONNULL rest;        /* The same for the rest */
    const char *U_NONNULL continued;   /* The place that it names, and the type */
    const char *U_NONNULL continued_type;
    const char *U_NONNULL first_ranges;
    const char *U_NONNULL second_ranges;
    int rest_header;
    int rest_tail;
    int rest_first; /* The rest lies before the item, from 0 to 10, and its line too */
} parts;

static const parts good_parts = {VOLUME, ",\"inner\":{\"at\":100,\"size\":40}", VOLUME, "", "10+20", "volume",
                                 ",\"image_ranges\":[{\"at\":10,\"size\":15}]",
                                 ",\"image_ranges\":[{\"at\":25,\"size\":5},{\"at\":60,\"size\":15}]", 0, 0, 0};

static void put_rest(doc *U_NONNULL d, const parts *U_NONNULL p, const char *U_NONNULL path, int at,
                     const char *U_NONNULL place)
{
    doc_add(d, "{\"kind\":\"item\",\"path\":\"%s\",\"type\":\"%s\",\"at\":%d,\"header\":%d,\"body\":%d,\"place\":"
            "[{\"at\":%s}],\"continues\":", path, p->rest_type, at, p->rest_header,
            20 - p->rest_header - p->rest_tail, place);
    pointer(d, p->continued, p->continued_type, "");
    doc_add(d, "%s}\n", p->rest);
}

static void put_parts(doc *U_NONNULL d, const parts *U_NONNULL p)
{
    doc_clear(d);
    start(d, "tree", 100, "");
    item(d, "0", PADDING, 0, 0, 100, "0+100", "");
    if (p->rest_first)
        put_rest(d, p, "0.0", 0, "0,\"size\":20");
    item(d, p->rest_first ? "0.1" : "0.0", p->joined_type, p->rest_first ? 30 : 10, 4, 16,
         p->rest_first ? "30+20" : "10+20", p->joined);
    item(d, p->rest_first ? "0.1.0" : "0.0.0", RAW_FILE, 100, 4, 11, p->rest_first ? "30+20 0+15" : "10+20 0+15",
         p->first_ranges);
    item(d, p->rest_first ? "0.1.1" : "0.0.1", RAW_FILE, 115, 4, 16, p->rest_first ? "30+20 15+20" : "10+20 15+20",
         p->second_ranges);
}

static void split(const parts *U_NONNULL p, const char *U_NONNULL answer, const char *U_NONNULL why)
{
    doc d = {NULL, 0, 0};
    put_parts(&d, p);
    if (!p->rest_first)
        put_rest(&d, p, "0.1", 60, "60,\"size\":20");
    end(&d, "done");
    if (why[0] == 0)
        EXPECT(&d, &nothing, answer);
    else
        REFUSE(&d, &nothing, why);
    doc_free(&d);
}

static void test_parts(void)
{
    parts p = good_parts;
    split(&p, "tree 5", "");
    p.rest_first = 1; /* The line of the rest and its bytes come first */
    p.continued = "30+20";
    p.second_ranges = ",\"image_ranges\":[{\"at\":0,\"size\":15},{\"at\":45,\"size\":5}]";
    split(&p, "tree 5", "");
    p = good_parts;
    p.rest_header = 1;
    split(&p, "", "has only a body");
    p = good_parts;
    p.rest = ",\"tail\":1";
    p.rest_tail = 1;
    split(&p, "", "has only a body");
    p.rest_tail = 0;
    p.rest = ",\"alignment\":1";
    split(&p, "", "has only a body");
    p.rest = ",\"packing\":\"xor\"";
    split(&p, "", "has only a body");
    p.rest = ",\"inner\":{\"at\":140,\"size\":5}";
    split(&p, "", "has only a body");
    p.rest = ",\"image_ranges\":[{\"at\":60,\"size\":20}]";
    split(&p, "", "and no others");
    p = good_parts; /* The rest has another type than its item */
    p.rest_type = "free-space";
    split(&p, "", "of another type");
    p = good_parts; /* Unknown types go by their names */
    p.joined_type = p.rest_type = p.continued_type = "other";
    split(&p, "tree 5", "");
    p.rest_first = 1;
    p.continued = "30+20";
    p.second_ranges = ",\"image_ranges\":[{\"at\":0,\"size\":15},{\"at\":45,\"size\":5}]";
    split(&p, "tree 5", "");
    p.rest_type = "another";
    split(&p, "", "of another type");
    p.continued_type = "another";
    split(&p, "", "that isn't there");
    p = good_parts; /* It points to a type that no item has there */
    p.continued_type = "file";
    split(&p, "", "that isn't there");
    p.rest_type = RAW_FILE;
    split(&p, "", "that isn't there");
    p = good_parts;
    p.continued = "10+19"; /* It fits no item exactly, and there is no other way to find one */
    split(&p, "", "that isn't there");
    p.continued = "10+20 0+15";
    p.continued_type = "file";
    split(&p, "", "directly in the image");
    p = good_parts;
    p.continued = "60+20"; /* Itself */
    split(&p, "", "without joined data");
    p.continued = "0+100";
    p.continued_type = "padding";
    split(&p, "", "without joined data");
    p = good_parts;
    p.joined = ",\"inner\":{\"at\":100,\"size\":41}";
    split(&p, "", "another size than its two parts");
    p.joined = ",\"inner\":{\"at\":100,\"size\":39}";
    split(&p, "", "another size than its two parts");
    p.joined = ",\"packing\":\"xor\",\"inner\":{\"at\":100,\"size\":40}";
    p.first_ranges = p.second_ranges = "";
    split(&p, "", "without joined data");
}

static void test_image_ranges(void)
{
    static const struct {
        const char *U_NONNULL ranges;
        const char *U_NONNULL answer;
    } cases[] = {{"", "no"}, {",\"image_ranges\":[]", "no"}, {",\"image_ranges\":[{\"at\":100,\"size\":0}]", "tree 5"},
                 {",\"image_ranges\":[{\"at\":99,\"size\":2}]", "no"},
                 {",\"image_ranges\":[{\"at\":60,\"size\":15},{\"at\":25,\"size\":5}]", "no"},
                 {",\"image_ranges\":[{\"at\":25,\"size\":5},{\"at\":29,\"size\":5}]", "no"},
                 {",\"image_ranges\":[{\"at\":25,\"size\":0},{\"at\":25,\"size\":5}]", "no"},
                 {",\"image_ranges\":[{\"at\":25,\"size\":5},{\"at\":30,\"size\":5}]", "tree 5"},
                 {",\"image_ranges\":[{\"at\":25,\"size\":5},{\"at\":60,\"size\":41}]", "no"},
                 {",\"image_ranges\":[{\"at\":1,\"size\":1},{\"at\":2,\"size\":1},{\"at\":3,\"size\":1}]", "no"}};
    size_t i;
    for (i = 0; i < sizeof cases / sizeof *cases; i++) {
        parts p = good_parts;
        p.second_ranges = cases[i].ranges;
        split(&p, cases[i].answer, cases[i].answer[0] == 'n' ? "line 5" : "");
    }
}

static void test_other_parts(void)
{
    doc d = {NULL, 0, 0};
    put_parts(&d, &good_parts);
    end(&d, "done");
    REFUSE(&d, &nothing, "none continues it");
    put_parts(&d, &good_parts);
    put_rest(&d, &good_parts, "0.1", 40, "40,\"size\":20");
    put_rest(&d, &good_parts, "0.2", 60, "60,\"size\":20");
    end(&d, "done");
    REFUSE(&d, &nothing, "is continued twice");
    put_parts(&d, &good_parts);
    put_rest(&d, &good_parts, "0.1", 60, "60,\"size\":20");
    item(&d, "0.1.0", RAW_FILE, 60, 4, 6, "60+10", "");
    end(&d, "done");
    REFUSE(&d, &nothing, "has nothing in it");
    /* A packed file in the joined data has an inner of its own, so what is in it has no image_ranges */
    put_parts(&d, &good_parts);
    item(&d, "0.0.0.0", SECTION("1"), 104, 4, 7, "10+20 4+11",
         ",\"packing\":\"xz\",\"inner\":{\"at\":140,\"size\":9},\"image_ranges\":[{\"at\":14,\"size\":11}]");
    item(&d, "0.0.0.0.0", PADDING, 140, 0, 9, "10+20 4+11 0+9", "");
    put_rest(&d, &good_parts, "0.1", 60, "60,\"size\":20");
    end(&d, "done");
    EXPECT(&d, &nothing, "tree 7");
    /* But no other joined data, and no rest */
    put_parts(&d, &good_parts);
    item(&d, "0.0.0.0", SECTION("1"), 104, 4, 7, "10+20 4+11",
         ",\"inner\":{\"at\":140,\"size\":20},\"image_ranges\":[{\"at\":14,\"size\":11}]");
    end(&d, "done");
    REFUSE(&d, &nothing, "in the inner of another one");
    put_parts(&d, &good_parts);
    doc_add(&d, "{\"kind\":\"item\",\"path\":\"0.0.0.0\",\"type\":\"free-space\",\"at\":104,\"header\":0,\"body\":11,"
            "\"place\":[{\"at\":10,\"size\":20},{\"at\":4,\"size\":11}],\"image_ranges\":[{\"at\":14,\"size\":11}],"
            "\"continues\":");
    pointer(&d, "10+20", "volume", "");
    doc_add(&d, "}\n");
    end(&d, "done");
    REFUSE(&d, &nothing, "in the inner of another one");
    doc_free(&d);
}

void test_split_items(void)
{
    test_parts();
    test_image_ranges();
    test_other_parts();
}
