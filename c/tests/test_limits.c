/* SPDX-License-Identifier: BSD-2-Clause */
/* The limits of the text, each at its bound and one above it. What is too large for a test in memory is made while it
   is read */
#include "test.h"

#define MESSAGE "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\"}\n"

static void test_line(void)
{
    doc d = {NULL, 0, 0};
    size_t size;
    for (size = 1048575; size <= 1048577; size++) {
        size_t before;
        doc_clear(&d);
        start(&d, "findings", 64, "");
        before = d.size;
        doc_add(&d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\",\"x-a\":\"");
        doc_fill(&d, 'a', size - (d.size - before) - 2);
        doc_add(&d, "\"}\n");
        end(&d, "done");
        if (size <= 1048576)
            EXPECT(&d, &nothing, "findings");
        else
            REFUSE(&d, &nothing, "line 2: the line has more than 1048576 bytes");
    }
    /* A line without an end takes no memory for what is too much, and refuses all */
    doc_clear(&d);
    start(&d, "findings", 64, "");
    doc_fill(&d, '{', 3000000);
    REFUSE(&d, &nothing, "line 2: the line has no line feed");
    doc_free(&d);
}

static void test_texts(void)
{
    static const char *const characters[] = {"a", "\\n", "\xc3\xa9", "\\u00e9", "\xf0\x9f\x98\x80"};
    doc d = {NULL, 0, 0};
    size_t i;
    int count;
    for (i = 0; i < sizeof characters / sizeof *characters; i++) {
        for (count = 65535; count <= 65537; count++) {
            int j;
            doc_clear(&d);
            start(&d, "findings", 64, "");
            doc_add(&d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"");
            for (j = 0; j < count; j++)
                doc_add(&d, "%s", characters[i]);
            doc_add(&d, "\"}\n");
            end(&d, "done");
            if (count <= 65536)
                EXPECT(&d, &nothing, "findings");
            else
                REFUSE(&d, &nothing, "line 2");
        }
    }
    doc_free(&d);
}

/* Items in items, each in the inner of the one before it or in its body */
static void put_chain(doc *U_NONNULL d, int depth, int has_inners)
{
    static const char *const types[] = {"padding\",\"subtype\":\"data", "free-space", "sound"};
    int i, j;
    doc_clear(d);
    start(d, "tree", 1000, "");
    for (i = 0; i < depth; i++) {
        doc_add(d, "{\"kind\":\"item\",\"path\":\"0");
        for (j = 0; j < i; j++)
            doc_add(d, ".0");
        doc_add(d, "\",\"type\":\"%s\",\"at\":%d,\"header\":0,\"body\":%d,\"place\":[", types[i % 3],
                has_inners && i > 1 ? 1000 + (i - 2) * 1000 : 0, 1000 - (has_inners ? 0 : i));
        for (j = 0; has_inners && j < i - 1; j++)
            doc_add(d, "{\"at\":0,\"size\":1000},");
        doc_add(d, "{\"at\":0,\"size\":%d}]", 1000 - (has_inners ? 0 : i));
        if (has_inners && i != 0)
            doc_add(d, ",\"packing\":\"xz\",\"inner\":{\"at\":%d,\"size\":1000}", 1000 + (i - 1) * 1000);
        doc_add(d, "}\n");
    }
    end(d, "done");
}

static void test_items(void)
{
    doc d = {NULL, 0, 0};
    utef_tree *tree;
    put_chain(&d, 128, 0);
    EXPECT(&d, &nothing, "tree 128");
    tree = tree_of(&d);
    CHECK(tree != NULL);
    if (tree != NULL) {
        char path[UTEF_PATH_SIZE];
        CHECK(utef_tree_path(tree, 127, path) == 255 && path[254] == '0' && path[255] == 0);
        CHECK(utef_tree_path(tree, UTEF_NONE, path) == 0);
        utef_tree_free(tree);
    }
    put_chain(&d, 129, 0);
    REFUSE(&d, &nothing, "line 130: the field \"path\" has another form");
    put_chain(&d, 33, 1);
    EXPECT(&d, &nothing, "tree 33");
    put_chain(&d, 34, 1);
    REFUSE(&d, &nothing, "line 35");
    doc_free(&d);
}

static void test_sizes(void)
{
    static const struct {
        const char *U_NONNULL size;
        const char *U_NONNULL answer;
    } sizes[] = {{"4294967296", "findings"}, {"4294967297", "no"}, {"0", "findings"}, {"9007199254740991", "no"}};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        doc_clear(&d);
        start(&d, "findings", -1, ",\"image\":{\"sha256\":"
              "\"0000000000000000000000000000000000000000000000000000000000000000\",\"size\":");
        d.size -= 2;
        doc_add(&d, "%s}}\n", sizes[i].size);
        end(&d, "done");
        EXPECT(&d, &nothing, sizes[i].answer);
    }
    /* Sums of the largest numbers */
    doc_clear(&d);
    start(&d, "tree", 64, "");
    item(&d, "0", PADDING, 0, 0, 64, "0+64", "");
    doc_add(&d, "{\"kind\":\"item\",\"path\":\"0.0\",\"type\":\"free-space\",\"at\":9007199254740991,\"header\":"
            "9007199254740991,\"body\":9007199254740991,\"tail\":9007199254740991,\"alignment\":9007199254740991,"
            "\"place\":[{\"at\":9007199254740991,\"size\":9007199254740991}]}\n");
    end(&d, "done");
    REFUSE(&d, &nothing, "line 3");
    doc_clear(&d);
    start(&d, "findings", 64, "");
    message(&d, "9007199254740991+9007199254740991", "file");
    end(&d, "done");
    REFUSE(&d, &nothing, "image");
    doc_free(&d);
}

/* Streams that are made while they are read */

typedef struct counts {
    int accepted;
    int refused;
    uint64_t lines;
} counts;

static int count_line(void *U_NULLABLE context, const utef_line *U_NONNULL line)
{
    counts *c = (counts *)context;
    c->lines = line->number;
    return 0;
}

static int count_stream(void *U_NULLABLE context, const utef_stream *U_NONNULL stream)
{
    counts *c = (counts *)context;
    if (stream->is_accepted)
        c->accepted++;
    else
        c->refused++;
    return 0;
}

static utef_reader *U_NULLABLE counting_reader(counts *U_NONNULL c)
{
    utef_options options;
    memset(c, 0, sizeof *c);
    memset(&options, 0, sizeof options);
    options.call.context = c;
    options.call.line = count_line;
    options.call.stream = count_stream;
    return utef_reader_new(&options);
}

/* Reads a stream of findings with this many lines like this one between its start and its end, and one more */
static counts read_made(const doc *U_NONNULL line, uint32_t times, const doc *U_NONNULL last)
{
    counts c;
    doc d = {NULL, 0, 0}, behind = {NULL, 0, 0};
    utef_reader *reader = counting_reader(&c);
    CHECK(reader != NULL);
    if (reader == NULL)
        return c;
    start(&d, "findings", 64, "");
    end(&behind, "done");
    utef_reader_feed(reader, doc_text(&d));
    for (; times != 0; times--)
        utef_reader_feed(reader, doc_text(line));
    utef_reader_feed(reader, doc_text(last));
    utef_reader_feed(reader, doc_text(&behind));
    CHECK(utef_reader_finish(reader) == UTEF_OK && utef_reader_is_over(reader));
    utef_reader_free(reader);
    doc_free(&d);
    doc_free(&behind);
    return c;
}

static void put_long_line(doc *U_NONNULL d, size_t size)
{
    doc_clear(d);
    doc_add(d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\",\"x-a\":\"");
    doc_fill(d, 'a', size - d->size - 3);
    doc_add(d, "\"}\n");
}

static void test_streams_of_the_largest_size(void)
{
    doc d = {NULL, 0, 0}, line = {NULL, 0, 0}, last = {NULL, 0, 0};
    size_t around;
    uint32_t i;
    counts c;
    doc_add(&line, MESSAGE);
    c = read_made(&line, 999997, &line); /* With the start and the end */
    CHECK(c.accepted == 1 && c.refused == 0 && c.lines == 1000000);
    c = read_made(&line, 999998, &line);
    CHECK(c.accepted == 0 && c.refused == 1);
    start(&d, "findings", 64, "");
    end(&d, "done");
    around = d.size;
    put_long_line(&line, 1 << 20);
    for (i = 0; i <= 1; i++) { /* 268435456 bytes, and one more */
        put_long_line(&last, (1 << 20) - around + i);
        c = read_made(&line, 255, &last);
        CHECK(c.accepted == (i == 0) && c.refused == (i == 1));
    }
    doc_free(&d);
    doc_free(&line);
    doc_free(&last);
}

void test_limits(void)
{
    test_line();
    test_texts();
    test_items();
    test_sizes();
    test_streams_of_the_largest_size();
}
