/* SPDX-License-Identifier: BSD-2-Clause */
/* A libFuzzer target. The first byte says how the rest is read: in pieces of which size, and whether the streams behind
   a tree are read with that tree. Each input is read twice, whole and in pieces, and both have to say the same */
#include "test.h"

#include <stdlib.h>

int LLVMFuzzerTestOneInput(const uint8_t *U_COUNTED_BY(size) U_NONNULL data, size_t size);

typedef struct heard {
    utef_sha256 sha; /* Of all that was said */
    utef_tree *U_NULLABLE tree;
} heard;

static void hear_bytes(heard *U_NONNULL h, utef_text text)
{
    const uint8_t zero[1] = {0};
    const utef_text end = {zero, 1};
    utef_sha256_add(&h->sha, text);
    utef_sha256_add(&h->sha, end);
}

static void hear_number(heard *U_NONNULL h, uint64_t number)
{
    uint8_t bytes[8];
    utef_text text;
    size_t i;
    for (i = 0; i < 8; i++)
        bytes[i] = (uint8_t)(number >> 8 * i);
    text.bytes = bytes;
    text.size = sizeof bytes;
    utef_sha256_add(&h->sha, text);
}

static int hear_line(void *U_NULLABLE context, const utef_line *U_NONNULL line)
{
    heard *h = (heard *)context;
    size_t i;
    hear_number(h, line->number);
    hear_bytes(h, line->bytes);
    for (i = 0; i < line->item_count; i++)
        hear_number(h, line->items[i]);
    return 0;
}

/* Each item of an accepted tree can be found by its path, and lies in the image */
static void check_tree(const utef_tree *U_NONNULL tree)
{
    uint32_t item;
    for (item = 0; item < utef_tree_count(tree); item++) {
        const utef_item one = utef_tree_item(tree, item);
        char path[UTEF_PATH_SIZE];
        if (utef_tree_path(tree, item, path) == 0 || path[0] != '0')
            abort();
        if (item != 0 && utef_tree_child(tree, one.parent, one.row) != item)
            abort();
    }
}

static int hear_stream(void *U_NULLABLE context, const utef_stream *U_NONNULL stream)
{
    heard *h = (heard *)context;
    utef_tree *tree = stream->tree;
    hear_number(h, (uint64_t)stream->is_accepted);
    hear_bytes(h, stream->why);
    if (tree != NULL) {
        check_tree(tree);
        utef_tree_free(h->tree);
        h->tree = tree;
    }
    return 0;
}

static int hear_behind(void *U_NULLABLE context, utef_text why)
{
    hear_bytes((heard *)context, why);
    return 0;
}

static utef_data_answer hear_data(void *U_NULLABLE context, const utef_file_id *U_NONNULL data,
                                 const utef_file_id *U_NONNULL image)
{
    (void)context;
    (void)image;
    return data->sha256[0] == 0xff ? UTEF_DATA_OTHER_HASH : UTEF_DATA_FITS;
}

/* Reads the bytes in pieces, and returns the last tree in them */
static utef_tree *U_NULLABLE read_all(utef_text bytes, size_t piece, const utef_tree *U_NULLABLE tree,
                                      uint8_t *U_COUNTED_BY(UTEF_SHA256_SIZE) U_NONNULL hash)
{
    const utef_tree *held = tree;
    utef_input in = utef_input_of(bytes);
    utef_options options;
    utef_reader *reader;
    utef_file_id image;
    heard h;
    memset(&h, 0, sizeof h);
    memset(&options, 0, sizeof options);
    utef_sha256_start(&h.sha);
    options.call.context = &h;
    options.call.line = hear_line;
    options.call.stream = hear_stream;
    options.call.behind = hear_behind;
    options.call.data = hear_data;
    options.keeps_trees = 1;
    options.has_folder = 1;
    if (held != NULL) {
        image = utef_tree_image(held);
        options.image = &image;
        options.tree = held;
    }
    reader = utef_reader_new(&options);
    if (reader == NULL)
        abort();
    while (utef_left(&in) != 0)
        if (utef_reader_feed(reader, utef_take(&in, piece)) != UTEF_OK)
            abort();
    if (utef_reader_finish(reader) != UTEF_OK)
        abort();
    utef_reader_free(reader);
    utef_sha256_get(&h.sha, hash);
    return h.tree;
}

int LLVMFuzzerTestOneInput(const uint8_t *U_COUNTED_BY(size) U_NONNULL data, size_t size)
{
    uint8_t whole[UTEF_SHA256_SIZE], pieces[UTEF_SHA256_SIZE];
    utef_text bytes;
    utef_tree *tree, *other;
    utef_input in;
    int how;
    bytes.bytes = data;
    bytes.size = size;
    in = utef_input_of(bytes);
    how = utef_next(&in);
    if (how < 0)
        return 0;
    bytes = utef_take(&in, size);
    tree = read_all(bytes, SIZE_MAX, NULL, whole);
    other = read_all(bytes, (size_t)(how & 15) + 1, NULL, pieces);
    if (memcmp(whole, pieces, sizeof whole) != 0 || (tree == NULL) != (other == NULL))
        abort();
    utef_tree_free(other);
    if (tree != NULL && (how & 16) != 0) { /* All again, now looking for the items */
        utef_tree_free(read_all(bytes, SIZE_MAX, tree, whole));
        utef_tree_free(read_all(bytes, (size_t)(how & 15) + 1, tree, pieces));
        if (memcmp(whole, pieces, sizeof whole) != 0)
            abort();
    }
    utef_tree_free(tree);
    {
        utef_list_reader *ONE reader = utef_list_reader_new(NULL);
        utef_list list;
        if (reader == NULL || utef_list_reader_feed(reader, bytes) != UTEF_OK)
            abort();
        utef_list_reader_finish(reader, &list);
        utef_list_reader_free(reader);
    }
    return 0;
}
