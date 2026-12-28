/* SPDX-License-Identifier: BSD-2-Clause */
#include "scan.h"

static void forget_line(utef_scanner *U_NONNULL scanner)
{
    scanner->line_size = 0;
    scanner->line_bytes = 0;
    scanner->first = -1;
    scanner->last = -1;
    scanner->has_return = 0;
    scanner->why_at = 0;
}

void utef_scan_start(utef_scanner *U_NONNULL scanner, const utef_allocator *U_NONNULL allocator)
{
    memset(scanner, 0, sizeof *scanner);
    scanner->allocator = *allocator;
    forget_line(scanner);
}

void utef_scan_free(utef_scanner *U_NONNULL scanner)
{
    utef_json_free(&scanner->json, &scanner->allocator);
    utef_memory_free(&scanner->allocator, scanner->line);
}

utef_text utef_scan_line(const utef_scanner *U_NONNULL scanner)
{
    utef_text line = {NULL, 0};
    if (scanner->line_size != 0) {
        line.bytes = scanner->line;
        line.size = scanner->line_size;
    }
    return line;
}

/* Adds a piece without a line feed to the line. Of a line that is too long only what its framing needs is kept */
static utef_result add_piece(utef_scanner *U_NONNULL scanner, utef_text piece)
{
    utef_input in = utef_input_of(piece);
    if (piece.size == 0)
        return FINE;
    if (scanner->first < 0)
        scanner->first = utef_peek(&in);
    if (utef_distance(&in, '\r') != piece.size)
        scanner->has_return = 1;
    scanner->line_bytes += piece.size;
    if (scanner->line_bytes <= MOST_LINE_BYTES) {
        if (scanner->line_room - scanner->line_size < piece.size) {
            const utef_block block = utef_memory_grow(&scanner->allocator, scanner->line, scanner->line_room,
                                                      scanner->line_size + piece.size, 1);
            if (block.size == 0)
                return NO_MEMORY;
            scanner->line = (uint8_t *)block.bytes;
            scanner->line_room = block.size;
        }
        {
            uint8_t *line = scanner->line;
            utef_text_copy(line + scanner->line_size, scanner->line_room - scanner->line_size, piece);
        }
        scanner->line_size += piece.size;
    }
    in.at = piece.size - 1;
    scanner->last = utef_peek(&in);
    return FINE;
}

static utef_event broken(utef_scanner *U_NONNULL scanner, const char *U_NULLABLE why)
{
    const utef_event event = scanner->state == BEHIND_STREAM ? EVENT_BEHIND : EVENT_BROKEN;
    scanner->state = OVER;
    scanner->why = why;
    return event;
}

/* The line can't say what it is, so it is neither a start nor an end */
static utef_event bad(utef_scanner *U_NONNULL scanner, const char *U_NULLABLE why)
{
    if (scanner->state != IN_STREAM)
        return broken(scanner, why);
    scanner->why = why;
    return EVENT_BAD_LINE;
}

/* What a line with its line feed is */
static utef_event classify(utef_scanner *U_NONNULL scanner)
{
    const utef_json *json = &scanner->json;
    utef_result result;
    utef_text kind;
    if (scanner->has_return)
        return broken(scanner, "a carriage return");
    if (scanner->first != '{')
        return broken(scanner, "the line doesn't begin with {");
    if (scanner->last != '}')
        return broken(scanner, "the line doesn't end with }");
    if (scanner->line_bytes > MOST_LINE_BYTES)
        return bad(scanner, "the line has more than 1048576 bytes");
    result = utef_json_read(&scanner->json, &scanner->allocator, utef_scan_line(scanner));
    if (result == NO_MEMORY)
        return EVENT_NO_MEMORY;
    if (result != FINE) {
        scanner->why_at = json->why_at;
        return bad(scanner, json->why);
    }
    kind = utef_json_text(json, utef_json_field(json, 0, "kind"));
    if (utef_text_is(kind, "start")) {
        if (scanner->state == IN_STREAM)
            return broken(scanner, "a start inside of a stream");
        scanner->state = IN_STREAM;
        return EVENT_START;
    }
    if (scanner->state != IN_STREAM)
        return broken(scanner, "no start where a stream has to begin");
    if (utef_text_is(kind, "end")) {
        scanner->state = BEHIND_STREAM;
        return EVENT_END;
    }
    return EVENT_LINE;
}

utef_event utef_scan(utef_scanner *U_NONNULL scanner, utef_input *U_NONNULL in)
{
    if (scanner->state == OVER) {
        utef_take(in, utef_left(in));
        return EVENT_NONE;
    }
    if (scanner->last == '\n') /* The line of the last event was good until now */
        forget_line(scanner);
    if (add_piece(scanner, utef_take(in, utef_distance(in, '\n'))) != FINE)
        return EVENT_NO_MEMORY;
    if (!utef_skip(in, '\n'))
        return EVENT_NONE;
    if (scanner->state != IN_STREAM) {
        scanner->stream_lines = 0;
        scanner->stream_bytes = 0;
    }
    scanner->stream_lines++;
    scanner->stream_bytes += scanner->line_bytes + 1;
    {
        const utef_event event = classify(scanner);
        scanner->last = '\n';
        return event;
    }
}

utef_event utef_scan_finish(utef_scanner *U_NONNULL scanner)
{
    const int has_rest = scanner->line_bytes != 0 && scanner->last != '\n';
    if (scanner->state == OVER || (scanner->state != IN_STREAM && !has_rest)) {
        scanner->state = OVER;
        return EVENT_NONE;
    }
    if (has_rest || scanner->state != IN_STREAM)
        scanner->stream_lines = scanner->state == IN_STREAM ? scanner->stream_lines + 1 : 1;
    return broken(scanner, has_rest ? "the line has no line feed" : "the stream has no end");
}
