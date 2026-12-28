/* SPDX-License-Identifier: BSD-2-Clause */
/* All memory comes through here, so that each size is checked once and the caller's allocator is asked in one place */
#ifndef UTEF_MEMORY_H
#define UTEF_MEMORY_H

#include "input.h"

/* What came of a step. Only REFUSED says something about the stream */
typedef enum utef_result { FINE = 0, REFUSED, NO_MEMORY } utef_result;

/* A size of 0 means that there is no memory */
typedef struct utef_block {
    void *U_SIZED_BY(size) U_NULLABLE bytes;
    size_t size;
} utef_block;

/* A block of zeros */
utef_block utef_memory_new(const utef_allocator *U_NONNULL allocator, size_t size);

/* Makes a block larger, so that this many elements fit into it and some more, as arrays grow one by one. If that fails
   the block stays as it was */
utef_block utef_memory_grow(const utef_allocator *U_NONNULL allocator, void *U_SIZED_BY(size) U_NULLABLE block,
                            size_t size, size_t count, size_t element);

void utef_memory_free(const utef_allocator *U_NONNULL allocator, void *U_NULLABLE block);

#endif
