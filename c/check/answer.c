/* SPDX-License-Identifier: BSD-2-Clause */
#include "answer.h"

#include <string.h>

static utef_text text_of(const uint8_t *U_COUNTED_BY(size) U_NONNULL bytes, size_t size)
{
    utef_text text;
    text.bytes = bytes;
    text.size = size;
    return text;
}

/* What is read of a file goes to a reader or to a list reader */
static answer_state state_of(utef_status status)
{
    return status == UTEF_NO_MEMORY ? ANSWER_NO_MEMORY : ANSWER_FINE;
}

static answer_state read_through(const file *U_NONNULL f, utef_reader *U_NONNULL reader)
{
    uint8_t piece[PIECE_SIZE];
    utef_status status = UTEF_OK;
    int count = 0;
    while (!utef_reader_is_over(reader) && status == UTEF_OK && (count = file_read(f, piece)) > 0)
        status = utef_reader_feed(reader, text_of(piece, (size_t)count));
    if (status == UTEF_OK && count >= 0)
        status = utef_reader_finish(reader);
    return count < 0 ? ANSWER_UNREADABLE : state_of(status);
}

int answer_read_all(buffer *U_NONNULL to, utef_text name)
{
    uint8_t piece[PIECE_SIZE];
    file f;
    int count;
    if (file_open(&f, name, "", 0) != FILE_IS_OPEN)
        return 0;
    while ((count = file_read(&f, piece)) > 0)
        buffer_add(to, text_of(piece, (size_t)count));
    file_close(&f);
    return count == 0 && !to->is_lost;
}

/* The tree */

static utef_data_answer check_data_of_tree(void *U_NULLABLE context, const utef_file_id *U_NONNULL data,
                                           const utef_file_id *U_NONNULL image)
{
    answer *a = (answer *)context;
    utef_data_answer said;
    if (a == NULL || !a->is_regular)
        return UTEF_DATA_MISSING;
    said = file_check_data(a->name, ".data", data, image);
    if (said == UTEF_DATA_FITS) {
        a->image = *image;
        a->has_image = 1;
    }
    return said;
}

/* Only the first stream counts, so it stops there */
static int take_tree(void *U_NULLABLE context, const utef_stream *U_NONNULL stream)
{
    answer *a = (answer *)context;
    if (a != NULL)
        a->tree = stream->tree;
    return 1;
}

answer_state answer_load_tree(answer *U_NONNULL a, utef_text name)
{
    utef_options options;
    utef_reader *ONE reader;
    answer_state state;
    const utef_file_id held = a->image;
    file f;
    if (file_open(&f, name, "", 0) != FILE_IS_OPEN)
        return ANSWER_UNREADABLE;
    a->name = name;
    a->is_regular = f.is_regular;
    memset(&options, 0, sizeof options);
    options.call.context = a;
    options.call.data = check_data_of_tree;
    options.call.stream = take_tree;
    options.keeps_trees = 1;
    if (a->has_image)
        options.image = &held;
    reader = utef_reader_new(&options);
    state = reader == NULL ? ANSWER_NO_MEMORY : read_through(&f, reader);
    utef_reader_free(reader);
    file_close(&f);
    return state == ANSWER_FINE && a->tree == NULL ? ANSWER_UNREADABLE : state;
}

/* The list */

answer_state answer_load_list(answer *U_NONNULL a, utef_text name)
{
    uint8_t piece[PIECE_SIZE];
    utef_status status = UTEF_NO_MEMORY;
    utef_list_reader *ONE reader;
    int count = 0;
    file f;
    if (file_open(&f, name, "", 0) != FILE_IS_OPEN)
        return ANSWER_UNREADABLE;
    reader = utef_list_reader_new(NULL);
    if (reader != NULL) {
        status = UTEF_OK;
        while (status == UTEF_OK && (count = file_read(&f, piece)) > 0)
            status = utef_list_reader_feed(reader, text_of(piece, (size_t)count));
        utef_list_reader_finish(reader, &a->list);
        a->has_list = 1;
    }
    utef_list_reader_free(reader);
    file_close(&f);
    return count < 0 ? ANSWER_UNREADABLE : state_of(status);
}

/* A stream. As nobody knows how it ends, its answer is written as if it is accepted, and thrown away if it is not */

static utef_data_answer check_data(void *U_NULLABLE context, const utef_file_id *U_NONNULL data,
                                   const utef_file_id *U_NONNULL image)
{
    const answer *a = (const answer *)context;
    if (a == NULL)
        return UTEF_DATA_MISSING;
    if (a->data_name.size != 0)
        return file_check_data(a->data_name, "", data, image);
    return a->is_regular ? file_check_data(a->name, ".data", data, image) : UTEF_DATA_MISSING;
}

static int say_line(void *U_NULLABLE context, const utef_line *U_NONNULL line)
{
    answer *a = (answer *)context;
    size_t i;
    if (a == NULL || !line->has_items)
        return 0;
    buffer_add_words(&a->out, a->has_found ? ",{\"line\":" : "{\"line\":");
    buffer_add_number(&a->out, line->number);
    buffer_add_words(&a->out, ",\"items\":[");
    for (i = 0; i < line->item_count && !a->out.is_lost; i++) {
        const utef_tree *ONE tree = a->tree;
        char path[UTEF_PATH_SIZE];
        size_t size;
        if (tree == NULL)
            break;
        size = utef_tree_path(tree, line->items[i], path);
        buffer_add_words(&a->out, i == 0 ? "\"" : ",\"");
        buffer_add(&a->out, text_of((const uint8_t *)path, size));
        buffer_add_words(&a->out, "\"");
    }
    buffer_add_words(&a->out, "]}");
    a->has_found = 1;
    return a->out.is_lost;
}

/* A text in quotes. The reasons of the library have only characters that JSON takes as they are, but for these two */
static void say_text(buffer *U_NONNULL out, utef_text text)
{
    size_t i;
    buffer_add_words(out, "\"");
    for (i = 0; i < text.size; i++) {
        const uint8_t *bytes = text.bytes;
        if (bytes[i] == '"' || bytes[i] == '\\')
            buffer_add_words(out, "\\");
        buffer_add(out, text_of(bytes + i, 1));
    }
    buffer_add_words(out, "\"");
}

/* Puts what comes before the found items in front of them, now that it is known */
static void add_in_front(buffer *U_NONNULL out, size_t at, const char *U_NULLABLE words)
{
    const size_t moved = out->size - at;
    uint8_t *bytes;
    size_t size, i;
    if (words == NULL)
        return;
    size = strlen(words);
    for (i = 0; i < size; i++)
        buffer_add_words(out, " ");
    if (out->is_lost)
        return;
    bytes = out->bytes;
    memmove(bytes + at + size, bytes + at, moved);
    for (i = 0; i < size; i++, words++)
        bytes[at + i] = (uint8_t)*words;
}

static int say_stream(void *U_NULLABLE context, const utef_stream *U_NONNULL stream)
{
    answer *a = (answer *)context;
    if (a == NULL)
        return 1;
    if (!stream->is_accepted) {
        a->has_refused = 1;
        a->out.size = a->stream_begin;
        buffer_add_words(&a->out, "{\"accepted\":false,\"reason\":");
        say_text(&a->out, stream->why);
    } else {
        const int is_tree = stream->content != NULL && strcmp(stream->content, "tree") == 0;
        if (stream->is_searched) {
            add_in_front(&a->out, a->stream_begin, "\",\"found\":[");
            buffer_add_words(&a->out, "]");
        } else {
            a->out.size = a->stream_begin;
            buffer_add_words(&a->out, is_tree ? "\",\"items\":" : "\"");
            if (is_tree)
                buffer_add_number(&a->out, stream->item_count);
        }
        add_in_front(&a->out, a->stream_begin, stream->content);
        add_in_front(&a->out, a->stream_begin, "{\"accepted\":true,\"content\":\"");
    }
    buffer_add_words(&a->out, "}\n");
    a->stream_begin = a->out.size;
    a->has_found = 0;
    return a->out.is_lost;
}

static int say_behind(void *U_NULLABLE context, utef_text why)
{
    answer *a = (answer *)context;
    if (a == NULL)
        return 1;
    buffer_add_words(&a->out, "{\"behind\":");
    say_text(&a->out, why);
    buffer_add_words(&a->out, "}\n");
    return a->out.is_lost;
}

answer_state answer_stream(answer *U_NONNULL a, utef_text name)
{
    utef_options options;
    utef_reader *ONE reader;
    answer_state state;
    file f;
    a->has_refused = 0;
    a->has_found = 0;
    a->stream_begin = 0;
    a->out.size = 0;
    a->out.is_lost = 0;
    if (file_open(&f, name, "", 0) != FILE_IS_OPEN)
        return ANSWER_UNREADABLE;
    a->name = name;
    a->is_regular = f.is_regular;
    memset(&options, 0, sizeof options);
    options.call.context = a;
    options.call.data = check_data;
    options.call.line = say_line;
    options.call.stream = say_stream;
    options.call.behind = say_behind;
    options.tree = a->tree;
    options.has_folder = f.is_regular;
    if (a->has_image)
        options.image = &a->image;
    if (a->has_list)
        options.list = &a->list;
    reader = utef_reader_new(&options);
    state = reader == NULL ? ANSWER_NO_MEMORY : read_through(&f, reader);
    utef_reader_free(reader);
    file_close(&f);
    if (state == ANSWER_FINE && a->out.is_lost)
        state = a->out.size > MOST_BUFFER_BYTES / 2 ? ANSWER_TOO_LONG : ANSWER_NO_MEMORY;
    if (state != ANSWER_FINE)
        a->out.size = 0;
    return state;
}

void answer_free(answer *U_NONNULL a)
{
    utef_tree_free(a->tree);
    a->tree = NULL;
    buffer_free(&a->out);
}
