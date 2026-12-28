/* SPDX-License-Identifier: BSD-2-Clause */
/* A line as values that name each other by number. The arrays are used again for the next line */
#ifndef UTEF_JSON_H
#define UTEF_JSON_H

#include "memory.h"

#define MOST_DEPTH 64
#define MOST_NUMBER UINT64_C(9007199254740991) /* 2^53 - 1 */

typedef struct utef_value {
    uint32_t name; /* Where its name begins in the text, if it is in an object */
    uint32_t name_size;
    uint32_t next; /* The one behind it in the same object or list, or 0 */
    uint32_t type;
    union {
        uint64_t number;
        struct {
            uint32_t at;
            uint32_t size;
        } text;
        struct {
            uint32_t first;
            uint32_t count;
        } list; /* Of an object too */
    } is;
} utef_value;

struct utef_json {
    utef_value *U_COUNTED_BY(value_room) U_NULLABLE values;
    size_t value_room;
    uint32_t value_count;
    uint8_t *U_COUNTED_BY(text_room) U_NULLABLE text; /* All names and texts without their escapes */
    size_t text_room;
    uint32_t text_size;
    uint32_t *U_COUNTED_BY(order_room) U_NULLABLE order; /* To find a field that is there twice */
    size_t order_room;
    const char *U_NULLABLE why; /* What is wrong with the line, and before which byte */
    size_t why_at;
};

/* Reads a line of at most 2^30 bytes under the token rules of the text */
utef_result utef_json_read(utef_json *U_NONNULL json, const utef_allocator *U_NONNULL allocator, utef_text line);

void utef_json_free(utef_json *U_NONNULL json, const utef_allocator *U_NONNULL allocator);

/* The number of values in an object or a list */
uint32_t utef_json_count(const utef_json *U_NONNULL json, uint32_t object_or_list);

#endif
