/* SPDX-License-Identifier: BSD-2-Clause */
/* Cuts the input into lines and streams, by the rules that hold for each content and also for refused streams */
#ifndef UTEF_SCAN_H
#define UTEF_SCAN_H

#include "json.h"

#define MOST_LINE_BYTES 1048576

typedef enum utef_event {
    EVENT_NONE,     /* The bytes are used up */
    EVENT_START,    /* The line begins a stream, and is in json */
    EVENT_LINE,     /* A line inside of the stream, in json */
    EVENT_BAD_LINE, /* A line that refuses the stream, but nothing behind it. json says why */
    EVENT_END,      /* The line ends the stream, and is in json */
    EVENT_BROKEN,   /* The stream and everything behind it is refused */
    EVENT_BEHIND,   /* What stands behind the last stream is none, and nothing of it is read */
    EVENT_NO_MEMORY
} utef_event;

typedef enum utef_scan_state {
    AT_FIRST_LINE = 0,
    IN_STREAM,
    BEHIND_STREAM,
    OVER /* Nothing that follows counts */
} utef_scan_state;

typedef struct utef_scanner {
    utef_allocator allocator;
    utef_scan_state state;
    uint64_t stream_lines; /* Of the stream so far, with the line that was read last */
    uint64_t stream_bytes;
    utef_json json;
    uint8_t *U_COUNTED_BY(line_room) U_NULLABLE line;
    size_t line_room;
    size_t line_size;
    uint64_t line_bytes; /* More than line_size if the line is too long to be kept */
    int first;           /* The first and the last byte of the line so far, or -1 */
    int last;
    int has_return;
    const char *U_NULLABLE why; /* For EVENT_BROKEN, EVENT_BEHIND and EVENT_BAD_LINE */
    size_t why_at;              /* The byte of the line where that is, or 0 */
} utef_scanner;

void utef_scan_start(utef_scanner *U_NONNULL scanner, const utef_allocator *U_NONNULL allocator);

/* Reads up to the end of a line or of the bytes. The event is about what was read, up to where the input is then */
utef_event utef_scan(utef_scanner *U_NONNULL scanner, utef_input *U_NONNULL in);

/* Behind the last byte of the input */
utef_event utef_scan_finish(utef_scanner *U_NONNULL scanner);

void utef_scan_free(utef_scanner *U_NONNULL scanner);

/* The last line without its line feed, for an event with json */
utef_text utef_scan_line(const utef_scanner *U_NONNULL scanner);

#endif
