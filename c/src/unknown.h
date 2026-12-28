/* SPDX-License-Identifier: BSD-2-Clause */
/* The names of items that this version of the library doesn't know. Each is kept once and as it was written, and gets a
   number, so two of them are equal if their numbers are. One is found in as many steps as its size and its bytes have
   bits, whatever names a stranger chooses, as the set is a tree like that of ids.h */
#ifndef UTEF_UNKNOWN_H
#define UTEF_UNKNOWN_H

#include "memory.h"

typedef struct utef_unknown_name {
    uint32_t at; /* Where it begins in the text */
    uint32_t size;
    uint32_t side[2]; /* Of the fork that came with it: another fork, or a name if IS_NAME is set. The first has none */
    uint32_t bit;
} utef_unknown_name;

typedef struct utef_unknown {
    uint8_t *U_COUNTED_BY(text_room) U_NULLABLE text; /* All names, each with a zero behind it */
    size_t text_room;
    utef_unknown_name *U_COUNTED_BY(name_room) U_NULLABLE names;
    size_t name_room;
    size_t text_size;
    uint32_t count;
    uint32_t top;
} utef_unknown;

/* The number of this name, or UTEF_NONE */
uint32_t utef_unknown_find(const utef_unknown *U_NONNULL unknown, utef_text name);
/* The same, but adds the name if it is not there yet */
utef_result utef_unknown_add(utef_unknown *U_NONNULL unknown, const utef_allocator *U_NONNULL allocator, utef_text name,
                             uint32_t *U_NONNULL number);
/* The name with this number, which stays where it is until another one is added */
const char *U_NONNULL utef_unknown_words(const utef_unknown *U_NONNULL unknown, uint32_t number);
void utef_unknown_free(utef_unknown *U_NONNULL unknown, const utef_allocator *U_NONNULL allocator);

#endif
