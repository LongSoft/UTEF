/* SPDX-License-Identifier: BSD-2-Clause */
#include "sort.h"

/* Merges sorted runs of one length into runs of twice that length */
void utef_sort(uint32_t *U_COUNTED_BY(room) U_NONNULL numbers, size_t room, size_t count,
               int (*U_NONNULL compare)(const void *U_NONNULL context, uint32_t first, uint32_t second),
               const void *U_NONNULL context)
{
    uint32_t *from = numbers, *to = numbers + count;
    size_t length, i;
    if (count > room / 2)
        return;
    for (length = 1; length < count; length *= 2) {
        size_t start;
        for (start = 0; start < count; start += 2 * length) {
            const size_t middle = count - start < length ? count : start + length;
            const size_t end = count - middle < length ? count : middle + length;
            size_t first = start, second = middle, out;
            for (out = start; out < end; out++)
                if (second == end || (first < middle && compare(context, from[first], from[second]) <= 0))
                    to[out] = from[first++];
                else
                    to[out] = from[second++];
        }
        {
            uint32_t *other = from;
            from = to;
            to = other;
        }
    }
    if (from != numbers)
        for (i = 0; i < count; i++)
            numbers[i] = from[i];
}
