/* SPDX-License-Identifier: BSD-2-Clause */
#include "ids.h"

#define IS_ID UINT32_C(0x80000000)

/* The id that this one is most like, if there is any */
static uint64_t nearest(const utef_ids *U_NONNULL ids, uint64_t id)
{
    uint32_t at = ids->top;
    while (!(at & IS_ID))
        at = ids->forks[at].side[id >> ids->forks[at].bit & 1];
    return ids->ids[at & ~IS_ID];
}

int utef_ids_has(const utef_ids *U_NONNULL ids, uint64_t id)
{
    return ids->count != 0 && nearest(ids, id) == id;
}

static utef_result make_room(utef_ids *U_NONNULL ids, const utef_allocator *U_NONNULL allocator)
{
    if (ids->count == ids->id_room) {
        const utef_block block = utef_memory_grow(allocator, ids->ids, ids->id_room * sizeof *ids->ids,
                                                  (size_t)ids->count + 1, sizeof *ids->ids);
        const size_t room = block.size / sizeof *ids->ids;
        if (block.size == 0)
            return NO_MEMORY;
        ids->ids = (uint64_t *)block.bytes;
        ids->id_room = room;
    }
    if (ids->count == ids->fork_room) {
        const utef_block block = utef_memory_grow(allocator, ids->forks, ids->fork_room * sizeof *ids->forks,
                                                  (size_t)ids->count + 1, sizeof *ids->forks);
        const size_t room = block.size / sizeof *ids->forks;
        if (block.size == 0)
            return NO_MEMORY;
        ids->forks = (utef_ids_fork *)block.bytes;
        ids->fork_room = room;
    }
    return FINE;
}

utef_result utef_ids_add(utef_ids *U_NONNULL ids, const utef_allocator *U_NONNULL allocator, uint64_t id)
{
    const uint32_t added = ids->count | IS_ID;
    uint32_t bit = 0, at = ids->top, from = 0, side = 0, fork;
    uint64_t differs;
    int has_from = 0;
    if (make_room(ids, allocator) != FINE)
        return NO_MEMORY;
    ids->ids[ids->count] = id;
    if (ids->count == 0) {
        ids->top = added;
        ids->count = 1;
        return FINE;
    }
    differs = nearest(ids, id) ^ id;
    while (differs >> bit > 1)
        bit++;
    while (!(at & IS_ID) && ids->forks[at].bit > bit) {
        has_from = 1;
        from = at;
        side = (uint32_t)(id >> ids->forks[at].bit & 1);
        at = ids->forks[at].side[side];
    }
    fork = ids->count - 1;
    ids->forks[fork].bit = bit;
    ids->forks[fork].side[id >> bit & 1] = added;
    ids->forks[fork].side[~id >> bit & 1] = at;
    if (has_from)
        ids->forks[from].side[side] = fork;
    else
        ids->top = fork;
    ids->count++;
    return FINE;
}

void utef_ids_free(utef_ids *U_NONNULL ids, const utef_allocator *U_NONNULL allocator)
{
    utef_memory_free(allocator, ids->ids);
    utef_memory_free(allocator, ids->forks);
}
