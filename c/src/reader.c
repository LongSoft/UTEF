/* SPDX-License-Identifier: BSD-2-Clause */
/* Takes the bytes, and tells the caller about lines and streams */
#include "reader.h"

utef_reader *U_NULLABLE utef_reader_new(const utef_options *U_NONNULL options)
{
    const utef_block block = utef_memory_new(&options->allocator, sizeof(utef_reader));
    utef_reader *r = (utef_reader *)block.bytes;
    if (r == NULL)
        return NULL;
    r->options = *options;
    if (options->image != NULL) {
        r->has_image = 1;
        r->image = *options->image;
        /* A tree of another image is of no use here */
        if (options->tree != NULL && (options->tree->image.size != r->image.size ||
            memcmp(options->tree->image.sha256, r->image.sha256, UTEF_SHA256_SIZE) != 0))
            r->options.tree = NULL;
    }
    if (options->list != NULL) {
        r->has_list = 1;
        r->list = *options->list;
    }
    r->options.image = NULL;
    r->options.list = NULL;
    utef_scan_start(&r->scanner, &r->options.allocator);
    return r;
}

void utef_reader_free(utef_reader *U_NULLABLE reader)
{
    utef_allocator allocator;
    if (reader == NULL)
        return;
    allocator = reader->options.allocator;
    utef_scan_free(&reader->scanner);
    utef_tree_free(reader->tree);
    utef_ids_free(&reader->modules, &allocator);
    utef_memory_free(&allocator, reader->found);
    utef_memory_free(&allocator, reader);
}

int utef_reader_is_over(const utef_reader *U_NONNULL reader)
{
    return reader->scanner.state == OVER || reader->status != UTEF_OK;
}

static utef_text why_of(const utef_reader *U_NONNULL r)
{
    utef_text why = {NULL, 0};
    if (r->stream.why_size != 0) {
        why.bytes = r->stream.why;
        why.size = r->stream.why_size;
    }
    return why;
}

/* Keeps what the scanner says about a line */
static void say_why(utef_reader *U_NONNULL r)
{
    r->stream.why_size = 0;
    utef_say(r, "line ");
    utef_say_number(r, r->scanner.stream_lines);
    utef_say(r, ": ");
    utef_say(r, r->scanner.why);
    if (r->scanner.why_at != 0) {
        utef_say(r, ", at byte ");
        utef_say_number(r, r->scanner.why_at);
    }
}

static void forget_stream(utef_reader *U_NONNULL r)
{
    memset(&r->stream, 0, sizeof r->stream);
    utef_tree_free(r->tree);
    r->tree = NULL;
    r->modules.count = 0;
}

/* The end of a stream, whatever it was worth */
static utef_status tell_stream(utef_reader *U_NONNULL r)
{
    utef_stream stream;
    memset(&stream, 0, sizeof stream);
    stream.is_accepted = !r->stream.is_refused;
    stream.why = why_of(r);
    if (stream.is_accepted) {
        stream.content = utef_contents.names[r->stream.content];
        stream.item_count = r->tree == NULL ? 0 : r->tree->count;
        stream.is_searched = r->stream.looks;
        if (r->options.keeps_trees && r->options.call.stream != NULL && stream.item_count != 0) {
            utef_tree *tree = r->tree;
            if (tree != NULL && utef_tree_index(tree) != FINE)
                return UTEF_NO_MEMORY;
            stream.tree = tree;
            r->tree = NULL;
        }
    }
    if (r->options.call.stream != NULL && r->options.call.stream(r->options.call.context, &stream) != 0)
        return UTEF_STOPPED;
    forget_stream(r);
    return UTEF_OK;
}

static utef_status tell_line(utef_reader *U_NONNULL r, uint32_t kind)
{
    utef_line line;
    if (r->options.call.line == NULL)
        return UTEF_OK;
    memset(&line, 0, sizeof line);
    line.number = r->scanner.stream_lines;
    line.content = utef_contents.names[r->stream.content];
    line.kind = utef_kinds.names[kind];
    line.bytes = utef_scan_line(&r->scanner);
    line.json = &r->scanner.json;
    line.has_items = r->has_found;
    if (r->run.count != 0) {
        line.items = r->run.items;
        line.item_count = r->run.count;
    } else if (r->found_count != 0) {
        line.items = r->found;
        line.item_count = r->found_count;
    }
    return r->options.call.line(r->options.call.context, &line) != 0 ? UTEF_STOPPED : UTEF_OK;
}

/* Checks the line of an event, if nothing has refused the stream before */
static utef_status take_line(utef_reader *U_NONNULL r, utef_event event)
{
    uint32_t kind = KIND_START;
    utef_result result = REFUSED;
    if (r->stream.is_refused)
        return UTEF_OK;
    r->has_found = 0;
    r->found_count = 0;
    r->run.items = NULL;
    r->run.count = 0;
    if (r->scanner.stream_lines > MOST_STREAM_LINES) {
        utef_refuse(r, "the stream has more than 1000000 lines");
    } else if (r->scanner.stream_bytes > MOST_STREAM_BYTES) {
        utef_refuse(r, "the stream has more than 268435456 bytes");
    } else if (event == EVENT_BAD_LINE) {
        say_why(r);
    } else if (event == EVENT_START) {
        result = utef_rules_start(r);
    } else if (event == EVENT_END) {
        kind = KIND_END;
        result = utef_rules_end(r);
    } else {
        kind = utef_name_at(r, utef_json_field(&r->scanner.json, 0, "kind"), &utef_kinds);
        result = utef_rules_line(r, kind);
    }
    if (result == NO_MEMORY)
        return UTEF_NO_MEMORY;
    if (result == REFUSED) {
        r->stream.is_refused = 1;
        utef_tree_free(r->tree); /* The rest of a refused stream needs no memory for it */
        r->tree = NULL;
        return UTEF_OK;
    }
    return tell_line(r, kind);
}

static utef_status take_event(utef_reader *U_NONNULL r, utef_event event)
{
    utef_status status;
    switch (event) {
    case EVENT_NONE: return UTEF_OK;
    case EVENT_NO_MEMORY: return UTEF_NO_MEMORY;
    case EVENT_START:
        forget_stream(r);
        return take_line(r, event);
    case EVENT_LINE:
    case EVENT_BAD_LINE: return take_line(r, event);
    case EVENT_END:
        status = take_line(r, event);
        return status == UTEF_OK ? tell_stream(r) : status;
    case EVENT_BROKEN:
        if (!r->stream.is_refused)
            say_why(r);
        r->stream.is_refused = 1;
        return tell_stream(r);
    case EVENT_BEHIND: break;
    }
    forget_stream(r);
    say_why(r);
    if (r->options.call.behind != NULL && r->options.call.behind(r->options.call.context, why_of(r)) != 0)
        return UTEF_STOPPED;
    return UTEF_OK;
}

utef_status utef_reader_feed(utef_reader *U_NONNULL reader, utef_text bytes)
{
    utef_input in = utef_input_of(bytes);
    while (utef_left(&in) != 0 && reader->status == UTEF_OK)
        reader->status = take_event(reader, utef_scan(&reader->scanner, &in));
    return reader->status;
}

utef_status utef_reader_finish(utef_reader *U_NONNULL reader)
{
    if (reader->status == UTEF_OK)
        reader->status = take_event(reader, utef_scan_finish(&reader->scanner));
    return reader->status;
}
