/* SPDX-License-Identifier: BSD-2-Clause */
/* The search down the tree against one that looks at each item, as the text describes it. The trees are made up, with
   items without bytes, gaps, alignments, and data inside of data */
#include "test.h"

#define MOST_ITEMS 400

typedef struct made {
    doc lines;
    uint64_t data_end;
    int count;
} made;

#define TYPES 13

/* Some of them are not known */
static const char *const types[TYPES] = {"free-space", "sound", "nsdb-store", "ftw-store", "fdc-store", "gpnv-store",
    "lenv-store", "vss2-store", "option-rom", "new-type", "new-table", "new-type-1", "other"};

/* Adds an item with children, each of another type than its parent and the ones next to it. place is that of the space
   around it with a space behind it, and start_at is where the item is in it */
static void make_item(made *U_NONNULL m, const char *U_NONNULL path, const char *U_NONNULL place, uint32_t type,
                      uint32_t from, uint32_t start_at, uint32_t size, int depth)
{
    const uint32_t header = dice(3) == 0 ? dice(size / 4 + 1) : 0, tail = dice(4) == 0 ? dice(size / 4 + 1) : 0;
    const uint32_t body = size - header - tail;
    const int has_inner = depth != 0 && dice(4) == 0;
    const uint32_t inner_size = 1 + dice(600), inner_at = (uint32_t)m->data_end;
    const uint32_t child_from = has_inner ? inner_at : from + header;
    const uint32_t child_start = has_inner ? 0 : start_at + header;
    const uint32_t room = has_inner ? inner_size : body;
    char own_place[1000], inner_place[1000], own_path[300], tail_field[40] = "", extra[200] = "";
    uint32_t at = 0;
    int row = 0;
    if (tail != 0)
        print_into(tail_field, sizeof tail_field, ",\"tail\":%u", (unsigned)tail);
    if (has_inner) {
        print_into(extra, sizeof extra, "%s,\"packing\":\"xz\",\"inner\":{\"at\":%u,\"size\":%u}", AS_WORDS(tail_field),
                 (unsigned)inner_at, (unsigned)inner_size);
        m->data_end += inner_size;
    } else {
        print_into(extra, sizeof extra, "%s", AS_WORDS(tail_field));
    }
    print_into(own_place, sizeof own_place, "%s%u+%u", place, (unsigned)start_at, (unsigned)size);
    print_into(inner_place, sizeof inner_place, "%s ", AS_WORDS(own_place));
    item(&m->lines, path, depth == 0 ? PADDING : types[type], (int)from, (int)header, (int)body, AS_WORDS(own_place),
         AS_WORDS(extra));
    m->count++;
    while (at <= room && m->count < MOST_ITEMS && depth < 12 && dice(room == 0 ? 2 : 6) != 0) {
        const uint32_t child_size = dice(10) == 0 ? 0 : dice(room - at + 1);
        if (strlen(path) + 12 > sizeof own_path)
            break;
        print_into(own_path, sizeof own_path, "%s.%d", path, row++);
        make_item(m, AS_WORDS(own_path), has_inner ? AS_WORDS(inner_place) : place,
                  (type + 1 + dice(TYPES - 1)) % TYPES, child_from + at, child_start + at, child_size, depth + 1);
        at += child_size;
        if (child_size == 0 || dice(3) == 0) /* No two can begin at one place */
            at += 1 + dice(4);
    }
}

static utef_text words(const char *U_NONNULL text)
{
    static uint8_t bytes[100];
    utef_text sized = {NULL, 0};
    size_t size = 0;
    for (; *text != 0 && size < sizeof bytes; text++)
        bytes[size++] = (uint8_t)*text;
    if (size != 0) {
        sized.bytes = bytes;
        sized.size = size;
    }
    return sized;
}

/* What the text says, word for word */

static uint64_t size_of(const utef_item *U_NONNULL one)
{
    return one->header + one->body + one->tail;
}

/* The place of an item, by the formula of the text */
static uint32_t place_of(const utef_tree *U_NONNULL tree, uint32_t number,
                         utef_range *U_COUNTED_BY(UTEF_MOST_RANGES) U_NONNULL place)
{
    utef_range back[32];
    uint32_t count = 0, i;
    while (number != UTEF_NONE) {
        const utef_item one = utef_tree_item(tree, number);
        uint32_t above = one.parent;
        back[count].at = one.at;
        back[count].size = size_of(&one);
        while (above != UTEF_NONE && !utef_tree_item(tree, above).has_inner)
            above = utef_tree_item(tree, above).parent;
        if (above != UTEF_NONE)
            back[count].at -= utef_tree_item(tree, above).inner.at;
        count++;
        number = above;
    }
    for (i = 0; i < count; i++)
        place[i] = back[count - 1 - i];
    return count;
}

/* Whether the path of the first item comes before that of the second one: row by row, and an item before its own */
static int comes_before(const utef_tree *U_NONNULL tree, uint32_t first, uint32_t second)
{
    uint32_t rows[2][128], counts[2] = {0, 0}, items[2], i, j;
    items[0] = first;
    items[1] = second;
    for (j = 0; j < 2; j++)
        for (; items[j] != UTEF_NONE; items[j] = utef_tree_item(tree, items[j]).parent)
            rows[j][counts[j]++] = utef_tree_item(tree, items[j]).row;
    for (i = 1; i <= counts[0] && i <= counts[1]; i++)
        if (rows[0][counts[0] - i] != rows[1][counts[1] - i])
            return rows[0][counts[0] - i] < rows[1][counts[1] - i];
    return counts[0] < counts[1];
}

static int has_same_ranges(const utef_range *U_COUNTED_BY(count) U_NONNULL one,
                           const utef_range *U_COUNTED_BY(count) U_NONNULL other, uint32_t count)
{
    uint32_t i;
    for (i = 0; i < count; i++)
        if (one[i].at != other[i].at || one[i].size != other[i].size)
            return 0;
    return 1;
}

static uint32_t find_slowly(const utef_tree *U_NONNULL tree, const utef_pointer *U_NONNULL p)
{
    uint32_t number;
    for (number = 0; number < utef_tree_count(tree); number++) {
        const utef_item one = utef_tree_item(tree, number);
        utef_range place[UTEF_MOST_RANGES];
        if (place_of(tree, number, place) == p->range_count && has_same_ranges(place, p->place, p->range_count) &&
            utef_text_is(p->type, one.type))
            return number;
    }
    return UTEF_NONE;
}

static uint32_t find_around_slowly(const utef_tree *U_NONNULL tree, const utef_pointer *U_NONNULL p)
{
    const uint32_t exact = find_slowly(tree, p);
    uint32_t ranges, number;
    if (exact != UTEF_NONE)
        return exact;
    for (ranges = p->range_count; ranges != 0; ranges--) {
        const utef_range last = p->place[ranges - 1];
        uint32_t best = UTEF_NONE;
        uint64_t best_size = 0;
        for (number = 0; number < utef_tree_count(tree); number++) {
            const utef_item one = utef_tree_item(tree, number);
            utef_range place[UTEF_MOST_RANGES];
            if (place_of(tree, number, place) != ranges || !has_same_ranges(place, p->place, ranges - 1) ||
                last.at < place[ranges - 1].at ||
                last.at + last.size > place[ranges - 1].at + place[ranges - 1].size)
                continue;
            if (best == UTEF_NONE || size_of(&one) < best_size ||
                (size_of(&one) == best_size && comes_before(tree, best, number))) {
                best = number;
                best_size = size_of(&one);
            }
        }
        if (best != UTEF_NONE)
            return best;
    }
    return UTEF_NONE;
}

/* The place of an item, and then maybe a bit beside it */
static utef_pointer make_pointer(const utef_tree *U_NONNULL tree)
{
    const uint32_t number = dice(utef_tree_count(tree));
    const utef_item one = utef_tree_item(tree, number);
    utef_pointer p;
    uint32_t changed;
    memset(&p, 0, sizeof p);
    p.range_count = place_of(tree, number, p.place);
    p.type = words(dice(3) == 0 ? types[dice(TYPES)] : one.type);
    if (dice(8) == 0 && p.range_count < UTEF_MOST_RANGES) {
        p.place[p.range_count].at = dice(60);
        p.place[p.range_count++].size = dice(10);
    }
    changed = dice(4) == 0 ? dice(p.range_count) : p.range_count - 1;
    switch (dice(6)) {
    case 0: p.place[changed].size = 0; break;
    case 1: p.place[changed].size = dice(20); break;
    case 2: p.place[changed].at += dice(20); break;
    case 3:
        p.place[changed].at += p.place[changed].size;
        p.place[changed].size = 0;
        break;
    case 4:
        p.place[changed].size /= 2;
        p.place[changed].at += dice((uint32_t)p.place[changed].size + 1);
        break;
    default: break;
    }
    return p;
}

static void test_made_trees(void)
{
    int round, accepted = 0, is_same = 1, exact = 0, around = 0, none = 0;
    uint32_t items = 0;
    for (round = 0; round < 300; round++) {
        made m;
        utef_tree *tree;
        int i;
        memset(&m, 0, sizeof m);
        m.data_end = 4000;
        start(&m.lines, "tree", 4000, "");
        make_item(&m, "0", "", 0, 0, 0, 4000, 0);
        end(&m.lines, "done");
        tree = tree_of(&m.lines); /* Null if two items happen to have the same place and type */
        doc_free(&m.lines);
        if (tree == NULL)
            continue;
        accepted++;
        items += utef_tree_count(tree);
        for (i = 0; i < 200; i++) {
            const utef_pointer p = make_pointer(tree);
            const uint32_t found = utef_tree_find(tree, &p), near = utef_tree_find_around(tree, &p);
            is_same = is_same && found == find_slowly(tree, &p) && near == find_around_slowly(tree, &p);
            if (found != UTEF_NONE)
                exact++;
            else if (near != UTEF_NONE)
                around++;
            else
                none++;
        }
        utef_tree_free(tree);
    }
    CHECK(is_same);
    CHECK(accepted >= 80 && items >= 8000 && exact >= 2000 && around >= 8000 && none >= 500);
}

/* The rules of the fallback one by one, in lines of findings */
static void expect_finding(const utef_tree *U_NONNULL tree, const char *U_NONNULL place, const char *U_NONNULL type,
                           const char *U_NONNULL extra, const char *U_NONNULL answer)
{
    doc d = {NULL, 0, 0};
    holds held = nothing;
    held.tree = tree;
    held.has_image = 1;
    start(&d, "findings", (int)utef_tree_image(tree).size, "");
    doc_add(&d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\",\"item\":");
    pointer(&d, place, type, extra);
    doc_add(&d, "}\n");
    end(&d, "done");
    EXPECT(&d, &held, answer);
    doc_free(&d);
}

/* A tree without the image can't be used, which only matters to a report that points to an item */
static void test_missing_image(const utef_tree *U_NONNULL tree)
{
    doc d = {NULL, 0, 0};
    holds held = nothing;
    held.tree = tree;
    start(&d, "findings", 100, "");
    doc_add(&d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\"}\n");
    end(&d, "done");
    EXPECT(&d, &held, "findings");
    doc_clear(&d);
    start(&d, "findings", 100, "");
    message(&d, "10+40", "volume");
    end(&d, "done");
    REFUSE(&d, &held, "without the image");
    EXPECT(&d, &nothing, "findings");
    doc_free(&d);
}

static void test_fallback(void)
{
    doc d = {NULL, 0, 0};
    utef_tree *tree;
    utef_pointer p;
    start(&d, "tree", 100, "");
    item(&d, "0", PADDING, 0, 0, 100, "0+100", "");
    item(&d, "0.0", VOLUME, 10, 4, 36, "10+40", HAS(GUID("1")));
    item(&d, "0.0.0", RAW_FILE, 14, 0, 36, "14+36", ",\"packing\":\"xz\",\"inner\":{\"at\":100,\"size\":50}");
    item(&d, "0.0.0.0", "free-space", 120, 0, 10, "14+36 20+10", "");
    item(&d, "0.0.0.0.0", "sound", 120, 0, 10, "14+36 20+10", "");
    item(&d, "0.1", "sound", 50, 0, 0, "50+0", "");
    item(&d, "0.2", "sound", 60, 0, 10, "60+10", "");
    item(&d, "0.3", "free-space", 70, 0, 10, "70+10", "");
    item(&d, "0.3.0", "new-type", 70, 0, 10, "70+10", "");
    item(&d, "0.3.0.0", "sound", 70, 0, 10, "70+10", "");
    end(&d, "done");
    tree = tree_of(&d);
    CHECK(tree != NULL);
    if (tree == NULL)
        return;
    expect_finding(tree, "10+40", "volume", "", "findings 2:0.0");
    expect_finding(tree, "10+40", "volume", HAS(GUID("1")), "findings 2:0.0");
    expect_finding(tree, "10+40", "volume", HAS(GUID("2")), "findings 2:0.0"); /* Falls back to itself */
    expect_finding(tree, "10+40", "file", "", "findings 2:0.0");
    expect_finding(tree, "14+36", "volume", "", "findings 2:0.0.0");
    expect_finding(tree, "13+37", "file", "", "findings 2:0.0");
    expect_finding(tree, "14+37", "file", "", "findings 2:0");
    expect_finding(tree, "14+36 20+10", "sound", "", "findings 2:0.0.0.0.0");
    expect_finding(tree, "14+36 20+10", "free-space", "", "findings 2:0.0.0.0");
    expect_finding(tree, "14+36 20+10", "volume", "", "findings 2:0.0.0.0.0"); /* The last of two */
    expect_finding(tree, "14+36 19+10", "sound", "", "findings 2:0.0.0"); /* Only its item is around it */
    expect_finding(tree, "14+36 20+10 0+5", "sound", "", "findings 2:0.0.0.0.0");
    expect_finding(tree, "14+35 20+10", "sound", "", "findings 2:0.0.0");
    expect_finding(tree, "60+10 20+10", "free-space", "", "findings 2:0.2");
    expect_finding(tree, "50+0", "free-space", "", "findings 2:0.1");
    expect_finding(tree, "70+0", "free-space", "", "findings 2:0.3.0.0"); /* The end of one and the begin of another */
    expect_finding(tree, "70+10", "free-space", "", "findings 2:0.3");
    expect_finding(tree, "70+10", "new-type", "", "findings 2:0.3.0");
    expect_finding(tree, "70+10", "newer-type", "", "findings 2:0.3.0.0"); /* That is in no item */
    expect_finding(tree, "71+1", "new-type", "", "findings 2:0.3.0.0");
    expect_finding(tree, "70+10", "New-type", "", "no");
    expect_finding(tree, "50+0", "sound", "", "findings 2:0.1");
    expect_finding(tree, "80+0", "sound", "", "findings 2:0.3.0.0");
    expect_finding(tree, "100+0", "sound", "", "findings 2:0");
    expect_finding(tree, "0+100 5+5", "padding", "", "findings 2:0");
    expect_finding(tree, "95+10", "sound", "", "no");
    expect_finding(tree, "14+36 999+10", "sound", "", "findings 2:0.0.0"); /* The bound is about the first range */
    test_missing_image(tree);
    /* The functions take anything */
    memset(&p, 0, sizeof p);
    CHECK(utef_tree_find(tree, &p) == UTEF_NONE && utef_tree_find_around(tree, &p) == UTEF_NONE);
    p.range_count = UTEF_MOST_RANGES + 1;
    CHECK(utef_tree_find(tree, &p) == UTEF_NONE && utef_tree_find_around(tree, &p) == UTEF_NONE);
    p.range_count = 1;
    p.place[0].size = 100; /* That of the root, but without a type */
    CHECK(utef_tree_find(tree, &p) == UTEF_NONE && utef_tree_find_around(tree, &p) == 0);
    p.type = words("padding");
    CHECK(utef_tree_find(tree, &p) == 0);
    p.type = words("nothing");
    CHECK(utef_tree_find(tree, &p) == UTEF_NONE && utef_tree_find_around(tree, &p) == 0);
    p.place[0].at = 1;
    p.place[0].size = UINT64_MAX;
    CHECK(utef_tree_find(tree, &p) == UTEF_NONE && utef_tree_find_around(tree, &p) == UTEF_NONE);
    CHECK(utef_tree_child(tree, 0, 1) == 5 && utef_tree_child(tree, 0, 4) == UTEF_NONE);
    utef_tree_free(tree);
    doc_free(&d);
}

void test_search(void)
{
    test_made_trees();
    test_fallback();
}
