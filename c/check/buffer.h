/* SPDX-License-Identifier: BSD-2-Clause */
/* Bytes that grow: names of files, and what will be written */
#ifndef CHECK_BUFFER_H
#define CHECK_BUFFER_H

#include "../utef.h"

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wnullability-extension"
#endif

/* An answer longer than this is given up, as a small list can mean all items of a large tree in each of its lines */
#define MOST_BUFFER_BYTES ((size_t)1 << 30)

/* All zeros is an empty one */
typedef struct buffer {
    uint8_t *U_COUNTED_BY(room) U_NULLABLE bytes;
    size_t room;
    size_t size;
    int is_lost; /* There was no memory, or too much to keep, and nothing more is added */
} buffer;

void buffer_add(buffer *U_NONNULL to, utef_text text);
void buffer_add_words(buffer *U_NONNULL to, const char *U_NONNULL words);
void buffer_add_number(buffer *U_NONNULL to, uint64_t number);
utef_text buffer_text(const buffer *U_NONNULL from);
void buffer_free(buffer *U_NONNULL to);

#endif
