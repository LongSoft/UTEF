/* SPDX-License-Identifier: BSD-2-Clause */
#include "test.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

const holds nothing = {NULL, NULL, 0, 0, 0, UTEF_DATA_FITS};

static int rights, wrongs;

void check_from(const char *U_NONNULL file, int line, int is_right, const char *U_NONNULL what)
{
    if (is_right) {
        rights++;
        return;
    }
    wrongs++;
    printf("%s:%d: %s\n", file, line, what);
}

/* Streams */

static void make_room(doc *U_NONNULL d, size_t more)
{
    if (d->room - d->size < more) {
        const size_t room = (d->size + more) * 2;
        uint8_t *bytes = (uint8_t *)realloc(d->bytes, room);
        if (bytes == NULL)
            abort();
        d->bytes = bytes;
        d->room = room;
    }
}

void doc_add_bytes(doc *U_NONNULL d, const uint8_t *U_COUNTED_BY(size) U_NONNULL bytes, size_t size)
{
    size_t i;
    make_room(d, size);
    for (i = 0; i < size; i++)
        d->bytes[d->size++] = bytes[i];
}

void print_into(char *U_COUNTED_BY(room) U_NONNULL words, size_t room, const char *U_NONNULL format, ...)
{
    va_list list;
    int size;
    va_start(list, format);
    size = (vsnprintf)(words, room, format, list);
    va_end(list);
    if (size < 0 || (size_t)size >= room)
        abort();
}

void doc_add(doc *U_NONNULL d, const char *U_NONNULL format, ...)
{
    char line[2048];
    va_list list;
    int size;
    va_start(list, format);
    size = (vsnprintf)(line, sizeof line, format, list);
    va_end(list);
    if (size < 0 || (size_t)size >= sizeof line)
        abort();
    doc_add_bytes(d, (const uint8_t *)line, (size_t)size);
}

void doc_fill(doc *U_NONNULL d, char byte, size_t count)
{
    make_room(d, count);
    for (; count != 0; count--)
        d->bytes[d->size++] = (uint8_t)byte;
}

utef_text doc_text(const doc *U_NONNULL d)
{
    utef_text text = {NULL, 0};
    if (d->size != 0) {
        text.bytes = d->bytes;
        text.size = d->size;
    }
    return text;
}

void doc_clear(doc *U_NONNULL d)
{
    d->size = 0;
}

void doc_free(doc *U_NONNULL d)
{
    free(d->bytes);
    memset(d, 0, sizeof *d);
}

#define ZEROS "00000000000000000000000000000000"

void start(doc *U_NONNULL d, const char *U_NONNULL content, int image_size, const char *U_NONNULL extra)
{
    doc_add(d, "{\"kind\":\"start\",\"format\":\"utef\",\"version\":1,\"content\":\"%s\"", content);
    if (content[0] != 'c')
        doc_add(d, ",\"program\":\"test\",\"program_version\":\"1\"");
    if (image_size >= 0)
        doc_add(d, ",\"image\":{\"sha256\":\"" ZEROS ZEROS "\",\"size\":%d}", image_size);
    doc_add(d, "%s}\n", extra);
}

void end(doc *U_NONNULL d, const char *U_NONNULL how)
{
    if (how[0] == 0)
        doc_add(d, "{\"kind\":\"end\"}\n");
    else
        doc_add(d, "{\"kind\":\"end\",\"exit\":\"%s\",\"exit_code\":0}\n", how);
}

static void add_place(doc *U_NONNULL d, const char *U_NONNULL place)
{
    doc_add(d, "\"place\":[{\"at\":");
    for (; *place != 0; place++) {
        if (*place == '+')
            doc_add(d, ",\"size\":");
        else if (*place == ' ')
            doc_add(d, "},{\"at\":");
        else
            doc_add(d, "%c", *place);
    }
    doc_add(d, "}]");
}

void item(doc *U_NONNULL d, const char *U_NONNULL path, const char *U_NONNULL type, int at, int header, int body,
          const char *U_NONNULL place, const char *U_NONNULL extra)
{
    doc_add(d, "{\"kind\":\"item\",\"path\":\"%s\",\"type\":\"%s\",\"at\":%d,\"header\":%d,\"body\":%d,", path, type,
            at, header, body);
    add_place(d, place);
    doc_add(d, "%s}\n", extra);
}

void pointer(doc *U_NONNULL d, const char *U_NONNULL place, const char *U_NONNULL type, const char *U_NONNULL extra)
{
    doc_add(d, "{");
    add_place(d, place);
    doc_add(d, ",\"type\":\"%s\"%s}", type, extra);
}

void message(doc *U_NONNULL d, const char *U_NONNULL place, const char *U_NONNULL type)
{
    doc_add(d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\",\"item\":");
    pointer(d, place, type, "");
    doc_add(d, "}\n");
}

/* Answers */

typedef struct heard {
    doc said;
    doc why; /* Of the last refused stream */
    const holds *U_NONNULL held;
} heard;

static void add_text(doc *U_NONNULL d, utef_text text)
{
    const uint8_t *bytes = text.bytes;
    if (bytes != NULL)
        doc_add_bytes(d, bytes, text.size);
}

static int hear_line(void *U_NULLABLE context, const utef_line *U_NONNULL line)
{
    heard *h = (heard *)context;
    const utef_tree *tree = h->held->tree;
    size_t i;
    if (!line->has_items || tree == NULL)
        return 0;
    doc_add(&h->why, " %d:", (int)line->number); /* Kept there until the stream is accepted */
    for (i = 0; i < line->item_count; i++) {
        char path[UTEF_PATH_SIZE];
        const size_t size = utef_tree_path(tree, line->items[i], path);
        if (i != 0)
            doc_add(&h->why, ",");
        doc_add_bytes(&h->why, (const uint8_t *)path, size);
    }
    return 0;
}

static int hear_stream(void *U_NULLABLE context, const utef_stream *U_NONNULL stream)
{
    heard *h = (heard *)context;
    doc_add(&h->said, "%s", h->said.size == 0 ? "" : "; ");
    if (!stream->is_accepted) {
        doc_add(&h->said, "no");
        doc_clear(&h->why);
            add_text(&h->why, stream->why);
        return 0;
    }
    doc_add(&h->said, "%s", stream->content);
    if (stream->item_count != 0)
        doc_add(&h->said, " %d", (int)stream->item_count);
    if (h->why.size != 0 && stream->is_searched)
        add_text(&h->said, doc_text(&h->why));
    doc_clear(&h->why);
    return 0;
}

static int hear_behind(void *U_NULLABLE context, utef_text why)
{
    heard *h = (heard *)context;
    doc_add(&h->said, "%sbehind", h->said.size == 0 ? "" : "; ");
    return why.size == 0;
}

static utef_data_answer hear_data(void *U_NULLABLE context, const utef_file_id *U_NONNULL data,
                                  const utef_file_id *U_NONNULL image)
{
    const heard *h = (const heard *)context;
    (void)data;
    (void)image;
    return h->held->data;
}

utef_file_id image_of_size(uint64_t size)
{
    utef_file_id image;
    memset(&image, 0, sizeof image);
    image.size = size;
    return image;
}

static utef_status feed_in_pieces(utef_reader *U_NONNULL reader, utef_text bytes, size_t piece)
{
    utef_input in = utef_input_of(bytes);
    utef_status status = UTEF_OK;
    while (utef_left(&in) != 0 && status == UTEF_OK)
        status = utef_reader_feed(reader, utef_take(&in, piece));
    return status == UTEF_OK ? utef_reader_finish(reader) : status;
}

static void hear(heard *U_NONNULL h, const doc *U_NONNULL d, const holds *U_NONNULL held, size_t piece)
{
    const utef_tree *tree = held->tree;
    /* The image that start names has the size of the tree's one, or else 64 */
    utef_file_id image = image_of_size(tree == NULL ? 64 : utef_tree_image(tree).size);
    utef_options options;
    utef_reader *reader;
    memset(h, 0, sizeof *h);
    memset(&options, 0, sizeof options);
    h->held = held;
    if (held->has_other_image)
        image.sha256[31] = 1;
    options.call.context = h;
    options.call.line = hear_line;
    options.call.stream = hear_stream;
    options.call.behind = hear_behind;
    options.call.data = hear_data;
    options.tree = held->tree;
    options.list = held->list;
    options.image = held->has_image || held->has_other_image ? &image : NULL;
    options.has_folder = !held->has_no_folder;
    reader = utef_reader_new(&options);
    if (reader == NULL)
        abort();
    if (feed_in_pieces(reader, doc_text(d), piece) != UTEF_OK)
        doc_add(&h->said, "stopped");
    utef_reader_free(reader);
}

static void print(const char *U_NONNULL before, const doc *U_NONNULL d)
{
    size_t i;
    printf("%s", before);
    for (i = 0; i < d->size && i < 600; i++)
        putchar(d->bytes[i] >= 0x20 && d->bytes[i] < 0x7f ? d->bytes[i] : d->bytes[i] == '\n' ? '\n' : '?');
    printf("\n");
}

/* The answer for one piece, after the others had to say the same */
static void hear_all(const char *U_NONNULL file, int line, heard *U_NONNULL h, const doc *U_NONNULL d,
                     const holds *U_NONNULL held)
{
    static const size_t pieces[] = {1, 7};
    size_t i;
    hear(h, d, held, SIZE_MAX);
    for (i = 0; i < sizeof pieces / sizeof *pieces; i++) {
        heard other;
        hear(&other, d, held, pieces[i]);
        check_from(file, line, utef_text_order(doc_text(&h->said), doc_text(&other.said)) == 0 &&
                   utef_text_order(doc_text(&h->why), doc_text(&other.why)) == 0, "pieces make a difference");
        doc_free(&other.said);
        doc_free(&other.why);
    }
}

void expect_from(const char *U_NONNULL file, int line, const doc *U_NONNULL d, const holds *U_NONNULL held,
                 const char *U_NONNULL answer)
{
    heard h;
    hear_all(file, line, &h, d, held);
    check_from(file, line, utef_text_is(doc_text(&h.said), answer), answer);
    if (!utef_text_is(doc_text(&h.said), answer)) {
        print("  but it says: ", &h.said);
        print("  as ", &h.why);
        print("  about ", d);
    }
    doc_free(&h.said);
    doc_free(&h.why);
}

/* Whether a text has this word anywhere */
static int has_word(utef_text text, const char *U_NONNULL word)
{
    utef_input in = utef_input_of(text);
    do {
        if (utef_skip_word(&in, word))
            return 1;
    } while (utef_next(&in) >= 0);
    return 0;
}

void refuse_from(const char *U_NONNULL file, int line, const doc *U_NONNULL d, const holds *U_NONNULL held,
                 const char *U_NONNULL why)
{
    int is_right;
    heard h;
    hear_all(file, line, &h, d, held);
    is_right = utef_text_is(doc_text(&h.said), "no") && has_word(doc_text(&h.why), why);
    check_from(file, line, is_right, why);
    if (!is_right) {
        print("  but it says: ", &h.said);
        print("  as ", &h.why);
        print("  about ", d);
    }
    doc_free(&h.said);
    doc_free(&h.why);
}

/* In a struct, as a pointer in a field has the same size whether bounds are checked or not */
typedef struct kept {
    utef_tree *U_NULLABLE tree;
} kept;

static int keep_tree(void *U_NULLABLE context, const utef_stream *U_NONNULL stream)
{
    kept *k = (kept *)context;
    k->tree = stream->tree;
    return 0;
}

utef_tree *U_NULLABLE tree_of(const doc *U_NONNULL d)
{
    kept k = {NULL};
    utef_options options;
    utef_reader *reader;
    memset(&options, 0, sizeof options);
    options.call.stream = keep_tree;
    options.call.context = &k;
    options.keeps_trees = 1;
    reader = utef_reader_new(&options);
    if (reader == NULL)
        abort();
    feed_in_pieces(reader, doc_text(d), SIZE_MAX);
    utef_reader_free(reader);
    return k.tree;
}

uint32_t dice(uint32_t sides)
{
    static uint32_t state = 1;
    state = state * UINT32_C(1664525) + UINT32_C(1013904223);
    return (uint32_t)(((uint64_t)state * sides) >> 32);
}

int main(void)
{
    test_tokens();
    test_forms();
    test_streams();
    test_trees();
    test_split_items();
    test_names();
    test_search();
    test_changes();
    test_outcomes();
    test_runs();
    test_limits();
    test_memory();
    printf("%d checks are right, %d wrong\n", rights, wrongs);
    return wrongs != 0;
}
