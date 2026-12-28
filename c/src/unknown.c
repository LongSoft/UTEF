/* SPDX-License-Identifier: BSD-2-Clause */
#include "unknown.h"

#define IS_NAME UINT32_C(0x80000000)
#define SIZE_BITS 32

/* The compiler looks for the zero behind the name here, and nowhere else */
#if defined(__has_feature)
#if __has_feature(bounds_safety)
#define WITH_ZERO(words, zero) __unsafe_null_terminated_from_indexable(words, zero)
#endif
#endif
#ifndef WITH_ZERO
#define WITH_ZERO(words, zero) (words)
#endif

static utef_text name_with(const utef_unknown *U_NONNULL unknown, uint32_t number)
{
    utef_text name = {NULL, 0};
    const uint32_t at = unknown->names[number].at, size = unknown->names[number].size;
    if (size != 0) {
        name.bytes = unknown->text + at;
        name.size = size;
    }
    return name;
}

/* The bits of the size come first, so all names behind a fork at a later bit have one size */
static uint32_t bit_of(utef_text name, uint32_t bit)
{
    if (bit < SIZE_BITS)
        return (uint32_t)(name.size >> (SIZE_BITS - 1 - bit)) & 1;
    bit -= SIZE_BITS;
    return (uint32_t)name.bytes[bit / 8] >> (7 - bit % 8) & 1;
}

/* The first bit in which two different names differ */
static uint32_t first_difference(utef_text first, utef_text second)
{
    uint32_t bit = 0;
    if (first.size == second.size) {
        size_t i = 0;
        while (i < first.size && first.bytes[i] == second.bytes[i])
            i++;
        bit = SIZE_BITS + 8 * (uint32_t)i;
    }
    while (bit_of(first, bit) == bit_of(second, bit))
        bit++;
    return bit;
}

/* The number of the name that this one is most like, if there is any */
static uint32_t nearest(const utef_unknown *U_NONNULL unknown, utef_text name)
{
    uint32_t at = unknown->top;
    while (!(at & IS_NAME)) {
        const utef_unknown_name *fork = &unknown->names[at];
        /* The name that came with a fork is behind it. If it has another size, so have all others there, and a short
           name has no bits to go on with */
        if (fork->bit >= SIZE_BITS && fork->size != name.size)
            return at;
        at = fork->side[bit_of(name, fork->bit)];
    }
    return at & ~IS_NAME;
}

uint32_t utef_unknown_find(const utef_unknown *U_NONNULL unknown, utef_text name)
{
    uint32_t number;
    if (unknown->count == 0)
        return UTEF_NONE;
    number = nearest(unknown, name);
    return utef_text_order(name_with(unknown, number), name) == 0 ? number : UTEF_NONE;
}

static utef_result make_room(utef_unknown *U_NONNULL unknown, const utef_allocator *U_NONNULL allocator, size_t size)
{
    if (unknown->text_room - unknown->text_size < size) {
        const utef_block block = utef_memory_grow(allocator, unknown->text, unknown->text_room,
                                                  unknown->text_size + size, 1);
        if (block.size == 0)
            return NO_MEMORY;
        unknown->text = (uint8_t *)block.bytes;
        unknown->text_room = block.size;
    }
    if (unknown->count == unknown->name_room) {
        const utef_block block = utef_memory_grow(allocator, unknown->names,
                                                  unknown->name_room * sizeof *unknown->names,
                                                  (size_t)unknown->count + 1, sizeof *unknown->names);
        const size_t room = block.size / sizeof *unknown->names;
        if (block.size == 0)
            return NO_MEMORY;
        unknown->names = (utef_unknown_name *)block.bytes;
        unknown->name_room = room;
    }
    return FINE;
}

/* Puts the fork for a new name in front of what differs from it only behind this bit */
static void add_fork(utef_unknown *U_NONNULL unknown, utef_text name, uint32_t added, uint32_t bit)
{
    uint32_t at = unknown->top, from = 0, side = 0;
    int has_from = 0;
    while (!(at & IS_NAME) && unknown->names[at].bit < bit) {
        has_from = 1;
        from = at;
        side = bit_of(name, unknown->names[at].bit);
        at = unknown->names[at].side[side];
    }
    unknown->names[added].bit = bit;
    unknown->names[added].side[bit_of(name, bit)] = added | IS_NAME;
    unknown->names[added].side[bit_of(name, bit) ^ 1] = at;
    if (has_from)
        unknown->names[from].side[side] = added;
    else
        unknown->top = added;
}

/* A stream has at most 2^28 bytes, so all numbers here have room in 31 bits */
utef_result utef_unknown_add(utef_unknown *U_NONNULL unknown, const utef_allocator *U_NONNULL allocator, utef_text name,
                             uint32_t *U_NONNULL number)
{
    const uint32_t added = unknown->count, found = utef_unknown_find(unknown, name);
    uint8_t *text;
    *number = found != UTEF_NONE ? found : added;
    if (found != UTEF_NONE)
        return FINE;
    if (make_room(unknown, allocator, name.size + 1) != FINE)
        return NO_MEMORY;
    memset(&unknown->names[added], 0, sizeof *unknown->names);
    unknown->names[added].at = (uint32_t)unknown->text_size;
    unknown->names[added].size = (uint32_t)name.size;
    text = unknown->text;
    utef_text_copy(text + unknown->text_size, unknown->text_room - unknown->text_size, name);
    unknown->text_size += name.size;
    text[unknown->text_size++] = 0;
    if (added == 0)
        unknown->top = added | IS_NAME;
    else
        add_fork(unknown, name, added, first_difference(name_with(unknown, nearest(unknown, name)), name));
    unknown->count++;
    return FINE;
}

const char *U_NONNULL utef_unknown_words(const utef_unknown *U_NONNULL unknown, uint32_t number)
{
    const char *words = (const char *)unknown->text + unknown->names[number].at;
    return WITH_ZERO(words, words + unknown->names[number].size);
}

void utef_unknown_free(utef_unknown *U_NONNULL unknown, const utef_allocator *U_NONNULL allocator)
{
    utef_memory_free(allocator, unknown->text);
    utef_memory_free(allocator, unknown->names);
}
