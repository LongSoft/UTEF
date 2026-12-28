/* SPDX-License-Identifier: BSD-2-Clause */
/* Finds items by their place. As the children of an item lie in it in their order and don't overlap, a search goes
   down from the top of a space and looks at a few items only, however many the tree has */
#include "tree.h"

/* The range comes from anywhere, so its end may be more than fits into a number */
static int contains(const utef_node *U_NONNULL node, utef_range range)
{
    const uint64_t end = node->start + utef_node_size(node);
    return node->start <= range.at && range.at <= end && range.size <= end - range.at;
}

static void go_to(utef_walk *U_NONNULL walk, uint32_t item)
{
    if (contains(&walk->tree->nodes[item], walk->range) && walk->count < sizeof walk->left / sizeof *walk->left)
        walk->left[walk->count++] = item;
}

/* The last child that begins at or before the range, and the one before it if that ends where an empty range is. No
   other can contain the range */
static void go_to_children(utef_walk *U_NONNULL walk, uint32_t item)
{
    const utef_tree *tree = walk->tree;
    const uint32_t slots = tree->nodes[item].slots;
    uint32_t low = 0, high = tree->nodes[item].child_count;
    while (low < high) { /* All before low begin at or before the range, and all from high on behind it */
        const uint32_t middle = low + (high - low) / 2;
        if (tree->nodes[tree->slots[slots + middle]].start <= walk->range.at)
            low = middle + 1;
        else
            high = middle;
    }
    if (low >= 1)
        go_to(walk, tree->slots[slots + low - 1]);
    if (low >= 2 && walk->range.size == 0) /* On top, so that it comes first */
        go_to(walk, tree->slots[slots + low - 2]);
}

void utef_walk_start(utef_walk *U_NONNULL walk, const utef_tree *U_NONNULL tree, uint32_t space, utef_range range)
{
    walk->tree = tree;
    walk->range = range;
    walk->count = 0;
    if (space != UTEF_NONE)
        go_to_children(walk, space);
    else if (tree->count != 0)
        go_to(walk, 0);
}

uint32_t utef_walk_next(utef_walk *U_NONNULL walk)
{
    uint32_t item;
    if (walk->count == 0)
        return UTEF_NONE;
    item = walk->left[--walk->count];
    if (!walk->tree->nodes[item].has_inner) /* What is in an inner lies in another space */
        go_to_children(walk, item);
    return item;
}

uint32_t utef_find_inner(const utef_tree *U_NONNULL tree, uint32_t space, utef_range range)
{
    utef_walk walk;
    uint32_t item;
    utef_walk_start(&walk, tree, space, range);
    while ((item = utef_walk_next(&walk)) != UTEF_NONE)
        if (tree->nodes[item].has_inner && utef_node_is_at(&tree->nodes[item], range))
            return item;
    return UTEF_NONE;
}

uint32_t utef_tree_find_type(const utef_tree *U_NONNULL tree, const utef_pointer *U_NONNULL pointer, uint32_t type)
{
    uint32_t space = UTEF_NONE, item, i;
    utef_walk walk;
    if (pointer->range_count == 0 || pointer->range_count > UTEF_MOST_RANGES)
        return UTEF_NONE;
    for (i = 0; i + 1 < pointer->range_count; i++) {
        space = utef_find_inner(tree, space, pointer->place[i]);
        if (space == UTEF_NONE)
            return UTEF_NONE;
    }
    utef_walk_start(&walk, tree, space, pointer->place[i]);
    while ((item = utef_walk_next(&walk)) != UTEF_NONE) {
        const utef_node *node = &tree->nodes[item];
        if (node->type == type && utef_node_is_at(node, pointer->place[i]) &&
            (!pointer->has_guid || (node->has_guid && memcmp(node->guid, pointer->guid, UTEF_GUID_SIZE) == 0)))
            return item;
    }
    return UTEF_NONE;
}

uint32_t utef_tree_find(const utef_tree *U_NONNULL tree, const utef_pointer *U_NONNULL pointer)
{
    const uint32_t type = utef_tree_name(tree, &utef_types, pointer->type);
    return type == UTEF_NO_NAME ? UTEF_NONE : utef_tree_find_type(tree, pointer, type);
}

/* The smallest item around a range. Of several the last one, as the walk follows the order of the paths */
static uint32_t smallest(const utef_tree *U_NONNULL tree, uint32_t space, utef_range range)
{
    uint32_t best = UTEF_NONE, item;
    utef_walk walk;
    utef_walk_start(&walk, tree, space, range);
    while ((item = utef_walk_next(&walk)) != UTEF_NONE)
        if (best == UTEF_NONE || utef_node_size(&tree->nodes[item]) <= utef_node_size(&tree->nodes[best]))
            best = item;
    return best;
}

uint32_t utef_tree_find_around(const utef_tree *U_NONNULL tree, const utef_pointer *U_NONNULL pointer)
{
    uint32_t spaces[UTEF_MOST_RANGES], known, item;
    const uint32_t exact = utef_tree_find(tree, pointer);
    if (exact != UTEF_NONE || pointer->range_count == 0 || pointer->range_count > UTEF_MOST_RANGES)
        return exact;
    /* The ranges before the last one have to be exact, so the first that is not leaves all behind it without items */
    spaces[0] = UTEF_NONE;
    for (known = 1; known < pointer->range_count; known++) {
        const uint32_t inner = utef_find_inner(tree, spaces[known - 1], pointer->place[known - 1]);
        if (inner == UTEF_NONE)
            break;
        spaces[known] = inner;
    }
    do {
        known--;
        item = smallest(tree, spaces[known], pointer->place[known]);
    } while (item == UTEF_NONE && known != 0);
    return item;
}
