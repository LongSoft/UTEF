/* SPDX-License-Identifier: BSD-2-Clause */
#include "memory.h"

#include <stdlib.h>

/* The caller's allocator returns a bare pointer. It gets its bounds here, and nowhere else */
#if defined(__has_feature)
#if __has_feature(bounds_safety)
#define WITH_BOUNDS(block, size) __unsafe_forge_bidi_indexable(void *, block, size)
#endif
#endif
#ifndef WITH_BOUNDS
#define WITH_BOUNDS(block, size) (block)
#endif

static utef_block resized(const utef_allocator *U_NONNULL allocator, void *U_NULLABLE block, size_t size)
{
    utef_block none = {NULL, 0}, made;
    void *bytes = allocator->resize != NULL ? allocator->resize(allocator->context, block, size) : realloc(block, size);
    if (bytes == NULL)
        return none;
    made.bytes = WITH_BOUNDS(bytes, size);
    made.size = size;
    return made;
}

utef_block utef_memory_new(const utef_allocator *U_NONNULL allocator, size_t size)
{
    const utef_block made = resized(allocator, NULL, size);
    if (made.size != 0)
        memset(made.bytes, 0, made.size);
    return made;
}

utef_block utef_memory_grow(const utef_allocator *U_NONNULL allocator, void *U_SIZED_BY(size) U_NULLABLE block,
                            size_t size, size_t count, size_t element)
{
    const utef_block none = {NULL, 0};
    size_t wanted;
    if (count > SIZE_MAX / element)
        return none;
    wanted = count * element;
    if (size <= SIZE_MAX / 2 && size + size / 2 > wanted)
        wanted = size + size / 2;
    if (wanted < 64)
        wanted = 64;
    return resized(allocator, block, wanted);
}

void utef_memory_free(const utef_allocator *U_NONNULL allocator, void *U_NULLABLE block)
{
    if (block == NULL)
        return;
    if (allocator->resize != NULL)
        allocator->resize(allocator->context, block, 0);
    else
        free(block);
}
