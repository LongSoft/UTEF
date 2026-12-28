/* SPDX-License-Identifier: BSD-2-Clause */
/* The caller's side: an allocator that fails, callbacks that stop the reader, and the values of a line */
#include "test.h"

#include <stdlib.h>

/* Each block moves whenever its size changes, so that nobody goes on using the old one */
typedef struct memory {
    uint32_t asked;     /* Blocks that were asked for */
    uint32_t good;      /* As many of them are given out */
    int fails_once;     /* Only the first one behind them fails, and not all */
    uint32_t live;
    size_t bytes; /* In the blocks that are live, and the most that there were at a time */
    size_t most_bytes;
} memory;

typedef struct block_head {
    size_t size;
    uint64_t rest; /* Keeps what is behind it aligned */
} block_head;

#if defined(__has_feature)
#if __has_feature(bounds_safety)
#define HEAD_OF(block) __unsafe_forge_single(block_head *, (char *)__unsafe_forge_bidi_indexable(void *, block, 0) - \
                                             sizeof(block_head))
#define BYTES_OF(head, size) __unsafe_forge_bidi_indexable(uint8_t *, (head) + 1, size)
#define WHOLE(block, size) __unsafe_forge_bidi_indexable(void *, block, size)
#endif
#endif
#ifndef HEAD_OF
#define HEAD_OF(block) ((block_head *)(block) - 1)
#define BYTES_OF(head, size) ((uint8_t *)((head) + 1))
#define WHOLE(block, size) (block)
#endif

static void *U_NULLABLE resize(void *U_NULLABLE context, void *U_NULLABLE block, size_t size)
{
    memory *m = (memory *)context;
    block_head *old = block == NULL ? NULL : HEAD_OF(block), *made;
    if (size == 0) {
        if (old != NULL) {
            m->live--;
            m->bytes -= old->size;
        }
        free(old);
        return NULL;
    }
    m->asked++;
    if (m->fails_once ? m->asked == m->good + 1 : m->asked > m->good)
        return NULL;
    made = (block_head *)malloc(sizeof *made + size);
    if (made == NULL)
        abort();
    made->size = size;
    m->bytes += size;
    if (m->bytes > m->most_bytes)
        m->most_bytes = m->bytes;
    memset(BYTES_OF(made, size), 0xa5, size);
    if (old != NULL) {
        memcpy(BYTES_OF(made, size), BYTES_OF(old, old->size), old->size < size ? old->size : size);
        m->bytes -= old->size;
        free(old);
    } else {
        m->live++;
    }
    return BYTES_OF(made, size);
}

typedef struct told {
    int accepted;
    int refused;
    utef_tree *U_NULLABLE tree;
} told;

static int tell(void *U_NULLABLE context, const utef_stream *U_NONNULL stream)
{
    told *t = (told *)context;
    if (stream->is_accepted)
        t->accepted++;
    else
        t->refused++;
    if (t->tree != NULL)
        utef_tree_free(t->tree);
    t->tree = stream->tree;
    return 0;
}

static utef_data_answer say_fits(void *U_NULLABLE context, const utef_file_id *U_NONNULL data,
                                 const utef_file_id *U_NONNULL image)
{
    (void)context;
    return data->size >= image->size ? UTEF_DATA_FITS : UTEF_DATA_OTHER_SIZE;
}

/* A tree that needs each of the arrays, and more than once */
static void put_tree(doc *U_NONNULL d)
{
    char path[100], place[100], packing[100];
    int i;
    start(d, "tree", 1000, "");
    item(d, "0", PADDING, 0, 0, 1000, "0+1000", "");
    item(d, "0.0", VOLUME, 0, 0, 10, "0+10", ",\"inner\":{\"at\":1000,\"size\":20}" HAS(GUID("9")));
    item(d, "0.0.0", RAW_FILE, 1000, 0, 20, "0+10 0+20", ",\"image_ranges\":[{\"at\":0,\"size\":20}]" HAS(GUID("1")));
    doc_add(d, "{\"kind\":\"item\",\"path\":\"0.1\",\"type\":\"volume\",\"subtype\":\"ffs2\",\"at\":10,\"header\":0,"
            "\"body\":10,\"place\":[{\"at\":10,\"size\":10}],\"continues\":{\"place\":[{\"at\":0,\"size\":10}],"
            "\"type\":\"volume\"}}\n");
    for (i = 2; i < 200; i++) {
        print_into(path, sizeof path, "0.%d", i);
        print_into(place, sizeof place, "%d+1", 100 + i);
        print_into(packing, sizeof packing, HAS(GUID("2")) ",\"packing\":\"a-new-one-%d\"", i);
        item(d, AS_WORDS(path), SECTION("24"), 100 + i, 0, 1, AS_WORDS(place), AS_WORDS(packing));
    }
    end(d, "done");
}

static void put_others(doc *U_NONNULL d)
{
    int i;
    start(d, "run", 1000, "");
    for (i = 1; i < 100; i++)
        doc_add(d, "{\"kind\":\"module\",\"id\":%d,\"role\":\"main\",\"item\":{\"place\":[{\"at\":%d,\"size\":1}],"
                "\"type\":\"section\"}}\n", i * 1000, 100 + i);
    end(d, "done");
    start(d, "changes", 1000, "");
    doc_add(d, "{\"kind\":\"change\",\"do\":\"remove\",\"item\":{\"guid\":\"" GUID("2") "\",\"number\":24,"
            "\"which\":\"all\"},\"x-a\":[");
    for (i = 0; i < 200; i++)
        doc_add(d, "{\"a%d\":1,\"%d\\n\":[2]},", i, i);
    doc_add(d, "{");
    for (i = 0; i < 200; i++)
        doc_add(d, "%s\"\\u0061%d\":1", i == 0 ? "" : ",", i);
    doc_add(d, "}]}\n");
    end(d, "");
}

/* Reads with this allocator and frees all. Returns how it ended */
static utef_status read_with(memory *U_NONNULL m, const doc *U_NONNULL d, const utef_tree *U_NULLABLE tree,
                             told *U_NONNULL t)
{
    const utef_file_id image = image_of_size(1000);
    utef_status status = UTEF_NO_MEMORY;
    utef_options options;
    utef_reader *reader;
    memset(t, 0, sizeof *t);
    memset(&options, 0, sizeof options);
    options.allocator.resize = resize;
    options.allocator.context = m;
    options.call.context = t;
    options.call.stream = tell;
    options.call.data = say_fits;
    options.tree = tree;
    options.image = tree != NULL ? &image : NULL;
    options.keeps_trees = 1;
    reader = utef_reader_new(&options);
    if (reader != NULL) {
        const utef_text text = doc_text(d);
        utef_input in = utef_input_of(text);
        status = UTEF_OK;
        while (utef_left(&in) != 0 && status == UTEF_OK)
            status = utef_reader_feed(reader, utef_take(&in, 1000));
        if (status == UTEF_OK)
            status = utef_reader_finish(reader);
        else
            CHECK(utef_reader_feed(reader, text) == status && utef_reader_finish(reader) == status);
    }
    utef_reader_free(reader);
    if (t->tree != NULL)
        utef_tree_free(t->tree);
    return status;
}

/* Lets each allocation fail in turn, alone and with all behind it. That must never look like a wrong stream */
static void fail_at_each(const doc *U_NONNULL d, const utef_tree *U_NULLABLE tree, int streams)
{
    const memory all = {0, UINT32_MAX, 0, 0, 0, 0};
    memory m = all;
    uint32_t count, i;
    int is_right = 1;
    told t;
    CHECK(read_with(&m, d, tree, &t) == UTEF_OK && t.accepted == streams && t.refused == 0 && m.live == 0);
    count = m.asked;
    CHECK(count > 5);
    for (i = 0; i < 2 * count; i++) {
        memset(&m, 0, sizeof m);
        m.good = i / 2;
        m.fails_once = i % 2;
        is_right = is_right && read_with(&m, d, tree, &t) == UTEF_NO_MEMORY && t.refused == 0 && m.live == 0;
    }
    CHECK(is_right);
}

static void test_allocator(void)
{
    doc trees = {NULL, 0, 0}, others = {NULL, 0, 0};
    utef_tree *tree;
    put_tree(&trees);
    tree = tree_of(&trees);
    CHECK(tree != NULL);
    put_tree(&trees); /* The second one begins with what the first one left behind */
    fail_at_each(&trees, NULL, 2);
    put_others(&others);
    fail_at_each(&others, tree, 2);
    if (tree != NULL)
        utef_tree_free(tree);
    doc_free(&trees);
    doc_free(&others);
}

static void test_list_allocator(void)
{
    const doc empty = {NULL, 0, 0};
    doc d = {NULL, 0, 0};
    uint32_t i, asked = 1;
    put_others(&d);
    for (i = 0; i <= asked; i++) {
        memory m = {0, UINT32_MAX, 0, 0, 0, 0};
        utef_allocator allocator;
        utef_list_reader *ONE reader;
        utef_status status = UTEF_NO_MEMORY;
        utef_list list;
        m.good = i == 0 ? UINT32_MAX : i - 1; /* First all of them, to count them */
        allocator.resize = resize;
        allocator.context = &m;
        reader = utef_list_reader_new(&allocator);
        if (reader != NULL) {
            status = utef_list_reader_feed(reader, doc_text(&d));
            if (status == UTEF_OK)
                status = utef_list_reader_feed(reader, doc_text(&empty));
            utef_list_reader_finish(reader, &list);
        }
        utef_list_reader_free(reader);
        CHECK(status == (i == 0 ? UTEF_OK : UTEF_NO_MEMORY) && m.live == 0);
        if (i == 0)
            asked = m.asked;
    }
    doc_free(&d);
}

/* Unknown names */

static void put_name(doc *U_NONNULL d, const char *U_NONNULL field, int number, size_t size)
{
    doc_add(d, ",\"%s\":\"", field);
    doc_fill(d, 'a', size);
    doc_add(d, "%d\"", number);
}

/* Items with three unknown names each, which have this many letters and a number behind them */
static void put_names(doc *U_NONNULL d, int count, size_t size, int are_different)
{
    int i;
    doc_clear(d);
    start(d, "tree", 1000000, "");
    item(d, "0", PADDING, 0, 0, 1000000, "0+1000000", "");
    for (i = 0; i < count; i++) {
        const int number = are_different ? 3 * i : 0;
        doc_add(d, "{\"kind\":\"item\",\"path\":\"0.%d\",\"at\":%d,\"header\":0,\"body\":1,\"place\":[{\"at\":%d,"
                "\"size\":1}]", i, i, i);
        put_name(d, "type", number, size);
        put_name(d, "subtype", number + 1, size);
        put_name(d, "packing", number + 2, size);
        doc_add(d, "}\n");
    }
    end(d, "done");
}

/* A name is kept once, whatever uses it, so all of them take no more than the stream, and arrays that grow */
static void test_memory_of_names(void)
{
    static const struct {
        int count;
        size_t size;
        int are_different;
        size_t most; /* Bytes for each byte of the stream, in hundredths */
    } cases[] = {{300, 10000, 1, 260}, {300, 10000, 0, 5}, {10, 300000, 1, 260}, {20000, 1, 1, 320},
                 {20000, 1, 0, 280}};
    doc d = {NULL, 0, 0};
    size_t i;
    int j;
    for (i = 0; i < sizeof cases / sizeof *cases; i++) {
        memory m = {0, UINT32_MAX, 0, 0, 0, 0};
        told t;
        put_names(&d, cases[i].count, cases[i].size, cases[i].are_different);
        CHECK(read_with(&m, &d, NULL, &t) == UTEF_OK && t.accepted == 1 && m.live == 0 && m.bytes == 0);
        CHECK(m.most_bytes / cases[i].most <= d.size / 100);
    }
    /* Those in pointers are not kept at all */
    doc_clear(&d);
    start(&d, "findings", 1000, "");
    for (j = 0; j < 300; j++) {
        doc_add(&d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\","
                "\"item\":{\"place\":[{\"at\":0,\"size\":1}]");
        put_name(&d, "type", j, 10000);
        doc_add(&d, "}}\n");
    }
    end(&d, "done");
    {
        memory m = {0, UINT32_MAX, 0, 0, 0, 0};
        told t;
        CHECK(read_with(&m, &d, NULL, &t) == UTEF_OK && t.accepted == 1 && m.most_bytes < d.size / 20);
    }
    doc_free(&d);
}

/* Callbacks that stop */

static int stop_at_line(void *U_NULLABLE context, const utef_line *U_NONNULL line)
{
    int *lines = (int *)context;
    ++*lines;
    return line->number == 2;
}

static int stop_at_stream(void *U_NULLABLE context, const utef_stream *U_NONNULL stream)
{
    int *streams = (int *)context;
    ++*streams;
    return stream->is_accepted;
}

static int stop_behind(void *U_NULLABLE context, utef_text why)
{
    int *times = (int *)context;
    ++*times;
    return why.size != 0;
}

static void test_stops(void)
{
    doc d = {NULL, 0, 0};
    int i;
    start(&d, "findings", 64, "");
    message(&d, "0+64", "padding");
    message(&d, "0+64", "padding");
    end(&d, "done");
    doc_add(&d, "behind\n");
    for (i = 0; i < 3; i++) {
        int count = 0;
        utef_options options;
        utef_reader *reader;
        memset(&options, 0, sizeof options);
        options.call.context = &count;
        if (i == 0)
            options.call.line = stop_at_line;
        else if (i == 1)
            options.call.stream = stop_at_stream;
        else
            options.call.behind = stop_behind;
        reader = utef_reader_new(&options);
        CHECK(reader != NULL);
        if (reader == NULL)
            continue;
        CHECK(utef_reader_feed(reader, doc_text(&d)) == UTEF_STOPPED && count == (i == 0 ? 2 : 1));
        CHECK(utef_reader_feed(reader, doc_text(&d)) == UTEF_STOPPED && utef_reader_finish(reader) == UTEF_STOPPED);
        CHECK(utef_reader_is_over(reader) && count == (i == 0 ? 2 : 1));
        utef_reader_free(reader);
    }
    utef_reader_free(NULL);
    utef_tree_free(NULL);
    utef_list_reader_free(NULL);
    doc_free(&d);
}

/* The values of a line */

static int look_at_line(void *U_NULLABLE context, const utef_line *U_NONNULL line)
{
    const utef_json *json = line->json;
    int *lines = (int *)context;
    uint32_t list, value;
    if (++*lines != 2)
        return 0;
    CHECK(utef_text_is(line->bytes, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"\\u0000\\n"
                       "\\ud83d\\ude00\\\"\",\"x-\\u0061\":[1,{\"b\":true},[],null,false]}"));
    CHECK(utef_json_type_of(json, 0) == UTEF_JSON_OBJECT && utef_json_field(json, 0, "text") == 4);
    CHECK(utef_text_order(utef_json_text(json, 4), doc_text(&(const doc){NULL, 0, 0})) > 0);
    CHECK(utef_json_text(json, 4).size == 7 && utef_json_field(json, 0, "x") == 0);
    list = utef_json_field(json, 0, "x-a");
    CHECK(utef_json_type_of(json, list) == UTEF_JSON_LIST && utef_text_is(utef_json_name(json, list), "x-a"));
    CHECK(utef_json_next(json, list) == 0 && utef_json_text(json, list).size == 0);
    value = utef_json_first(json, list);
    CHECK(utef_json_type_of(json, value) == UTEF_JSON_NUMBER && utef_json_number(json, value) == 1);
    CHECK(utef_json_first(json, value) == 0 && utef_json_field(json, value, "b") == 0);
    value = utef_json_next(json, value);
    CHECK(utef_json_type_of(json, utef_json_field(json, value, "b")) == UTEF_JSON_TRUE);
    CHECK(utef_json_number(json, value) == 0 && utef_json_name(json, value).size == 0);
    value = utef_json_next(json, value);
    CHECK(utef_json_type_of(json, value) == UTEF_JSON_LIST && utef_json_first(json, value) == 0);
    value = utef_json_next(json, value);
    CHECK(utef_json_type_of(json, value) == UTEF_JSON_NULL);
    value = utef_json_next(json, value);
    CHECK(utef_json_type_of(json, value) == UTEF_JSON_FALSE && utef_json_next(json, value) == 0);
    CHECK(utef_json_next(json, UTEF_NONE) == 0 && utef_json_text(json, 1000).size == 0);
    return 0;
}

static void test_values(void)
{
    doc d = {NULL, 0, 0};
    utef_options options;
    utef_reader *reader;
    int lines = 0;
    start(&d, "findings", 64, "");
    doc_add(&d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"\\u0000\\n\\ud83d\\ude00\\\"\","
            "\"x-\\u0061\":[1,{\"b\":true},[],null,false]}\n");
    end(&d, "done");
    memset(&options, 0, sizeof options);
    options.call.context = &lines;
    options.call.line = look_at_line;
    reader = utef_reader_new(&options);
    CHECK(reader != NULL);
    if (reader == NULL)
        return;
    CHECK(utef_reader_feed(reader, doc_text(&d)) == UTEF_OK && utef_reader_finish(reader) == UTEF_OK && lines == 3);
    utef_reader_free(reader);
    doc_free(&d);
}

void test_memory(void)
{
    test_allocator();
    test_list_allocator();
    test_memory_of_names();
    test_stops();
    test_values();
}
