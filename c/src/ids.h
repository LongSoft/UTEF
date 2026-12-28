/* SPDX-License-Identifier: BSD-2-Clause */
/* The numbers of the modules of a run. Each is found in as many steps as it has bits, whatever numbers a stranger
   chooses, as the set is a tree that splits at the highest bit in which two of them differ */
#ifndef UTEF_IDS_H
#define UTEF_IDS_H

#include "memory.h"

typedef struct utef_ids_fork {
    uint32_t side[2]; /* A fork, or an id if IS_ID is set */
    uint32_t bit;
} utef_ids_fork;

typedef struct utef_ids {
    uint64_t *U_COUNTED_BY(id_room) U_NULLABLE ids;
    size_t id_room;
    utef_ids_fork *U_COUNTED_BY(fork_room) U_NULLABLE forks; /* One less than ids, so both have one count */
    size_t fork_room;
    uint32_t count;
    uint32_t top;
} utef_ids;

int utef_ids_has(const utef_ids *U_NONNULL ids, uint64_t id);
/* Adds one that is not there yet */
utef_result utef_ids_add(utef_ids *U_NONNULL ids, const utef_allocator *U_NONNULL allocator, uint64_t id);
void utef_ids_free(utef_ids *U_NONNULL ids, const utef_allocator *U_NONNULL allocator);

#endif
