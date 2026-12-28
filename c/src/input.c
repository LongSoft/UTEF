/* SPDX-License-Identifier: BSD-2-Clause */
#include "input.h"

int utef_skip_word(utef_input *U_NONNULL in, const char *U_NONNULL word)
{
    size_t at = in->at;
    for (; *word != 0; word++, at++)
        if (at >= in->size || in->bytes[at] != (uint8_t)*word)
            return 0;
    in->at = at;
    return 1;
}

utef_text utef_take(utef_input *U_NONNULL in, size_t size)
{
    utef_text taken = {NULL, 0};
    if (size > utef_left(in))
        size = utef_left(in);
    if (size == 0)
        return taken;
    taken.bytes = in->bytes + in->at;
    taken.size = size;
    in->at += size;
    return taken;
}

size_t utef_distance(const utef_input *U_NONNULL in, int byte)
{
    const size_t left = utef_left(in);
    const uint8_t *from, *found;
    if (left == 0)
        return 0;
    from = in->bytes + in->at;
    found = (const uint8_t *)memchr(from, byte, left);
    return found == NULL ? left : (size_t)(found - from);
}

int utef_text_compare(utef_text text, const char *U_NONNULL word)
{
    size_t i;
    for (i = 0; i < text.size; i++, word++)
        if (*word == 0 || text.bytes[i] != (uint8_t)*word)
            return *word == 0 || text.bytes[i] > (uint8_t)*word ? 1 : -1;
    return *word == 0 ? 0 : -1;
}

int utef_text_is(utef_text text, const char *U_NONNULL word)
{
    return utef_text_compare(text, word) == 0;
}

int utef_text_order(utef_text first, utef_text second)
{
    if (first.size != second.size)
        return first.size < second.size ? -1 : 1;
    return first.size == 0 ? 0 : memcmp(first.bytes, second.bytes, first.size);
}

void utef_text_copy(uint8_t *U_COUNTED_BY(room) U_NONNULL to, size_t room, utef_text text)
{
    if (text.size != 0 && text.size <= room)
        memcpy(to, text.bytes, text.size);
}
