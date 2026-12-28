/* SPDX-License-Identifier: BSD-2-Clause */
#include "tree.h"

utef_tree *U_NULLABLE utef_tree_new(const utef_allocator *U_NONNULL allocator, const utef_file_id *U_NONNULL image)
{
    const utef_block block = utef_memory_new(allocator, sizeof(utef_tree));
    utef_tree *tree = (utef_tree *)block.bytes;
    if (tree == NULL)
        return NULL;
    tree->allocator = *allocator;
    tree->image = *image;
    tree->data_end = image->size;
    return tree;
}

void utef_tree_free(utef_tree *U_NULLABLE tree)
{
    utef_allocator allocator;
    if (tree == NULL)
        return;
    allocator = tree->allocator;
    utef_memory_free(&allocator, tree->nodes);
    utef_memory_free(&allocator, tree->slots);
    utef_memory_free(&allocator, tree->rests);
    utef_unknown_free(&tree->unknown, &allocator);
    utef_memory_free(&allocator, tree->entries);
    utef_memory_free(&allocator, tree->order);
    utef_memory_free(&allocator, tree->selected);
    utef_memory_free(&allocator, tree);
}

/* Moves the children of an item to twice as many slots behind all others. The old ones stay unused, so there are never
   more than four slots for each item */
static utef_result make_slots(utef_tree *U_NONNULL tree, uint32_t item)
{
    utef_node *node = &tree->nodes[item];
    const uint32_t room = node->slot_room == 0 ? 1 : node->slot_room * 2;
    uint32_t i;
    if (tree->slot_room - tree->slot_count < room) {
        const utef_block block = utef_memory_grow(&tree->allocator, tree->slots, tree->slot_room * sizeof *tree->slots,
                                                  (size_t)tree->slot_count + room, sizeof *tree->slots);
        const size_t slot_room = block.size / sizeof *tree->slots;
        if (block.size == 0)
            return NO_MEMORY;
        tree->slots = (uint32_t *)block.bytes;
        tree->slot_room = slot_room;
    }
    for (i = 0; i < node->child_count; i++)
        tree->slots[tree->slot_count + i] = tree->slots[node->slots + i];
    node->slots = tree->slot_count;
    node->slot_room = room;
    tree->slot_count += room;
    return FINE;
}

utef_result utef_tree_add(utef_tree *U_NONNULL tree, const utef_node *U_NONNULL node)
{
    if (tree->count == tree->node_room) {
        const utef_block block = utef_memory_grow(&tree->allocator, tree->nodes, tree->node_room * sizeof *tree->nodes,
                                                  (size_t)tree->count + 1, sizeof *tree->nodes);
        const size_t room = block.size / sizeof *tree->nodes;
        if (block.size == 0)
            return NO_MEMORY;
        tree->nodes = (utef_node *)block.bytes;
        tree->node_room = room;
    }
    if (node->parent != UTEF_NONE) {
        utef_node *parent = &tree->nodes[node->parent];
        if (parent->child_count == parent->slot_room && make_slots(tree, node->parent) != FINE)
            return NO_MEMORY;
        tree->slots[parent->slots + parent->child_count++] = tree->count;
    }
    tree->nodes[tree->count++] = *node;
    return FINE;
}

utef_result utef_tree_add_rest(utef_tree *U_NONNULL tree, const utef_rest *U_NONNULL rest)
{
    if (tree->rest_count == tree->rest_room) {
        const utef_block block = utef_memory_grow(&tree->allocator, tree->rests, tree->rest_room * sizeof *tree->rests,
                                                  (size_t)tree->rest_count + 1, sizeof *tree->rests);
        const size_t room = block.size / sizeof *tree->rests;
        if (block.size == 0)
            return NO_MEMORY;
        tree->rests = (utef_rest *)block.bytes;
        tree->rest_room = room;
    }
    tree->rests[tree->rest_count++] = *rest;
    return FINE;
}

uint32_t utef_tree_name(const utef_tree *U_NONNULL tree, const utef_names *U_NONNULL known, utef_text name)
{
    uint32_t number = utef_names_find(known, name);
    if (number == UTEF_NO_NAME) {
        number = utef_unknown_find(&tree->unknown, name);
        if (number != UTEF_NONE)
            number |= IS_UNKNOWN;
    }
    return number;
}

utef_result utef_tree_keep_name(utef_tree *U_NONNULL tree, const utef_names *U_NONNULL known, utef_text name,
                                uint32_t *U_NONNULL number)
{
    uint32_t added = 0;
    *number = utef_names_find(known, name);
    if (*number != UTEF_NO_NAME)
        return FINE;
    if (utef_unknown_add(&tree->unknown, &tree->allocator, name, &added) != FINE)
        return NO_MEMORY;
    *number = added | IS_UNKNOWN;
    return FINE;
}

/* What a caller asks for */

utef_file_id utef_tree_image(const utef_tree *U_NONNULL tree)
{
    return tree->image;
}

uint32_t utef_tree_count(const utef_tree *U_NONNULL tree)
{
    return tree->count;
}

static const char *U_NONNULL words_of(const utef_tree *U_NONNULL tree, const utef_names *U_NONNULL known,
                                      uint32_t number)
{
    return number < known->count ? known->names[number] : utef_unknown_words(&tree->unknown, number & ~IS_UNKNOWN);
}

utef_item utef_tree_item(const utef_tree *U_NONNULL tree, uint32_t item)
{
    const utef_node *node = &tree->nodes[item < tree->count ? item : 0];
    const utef_type *type = utef_type_with(node->type);
    utef_item found;
    memset(&found, 0, sizeof found);
    found.type = words_of(tree, &utef_types, node->type);
    found.is_type_known = node->type < utef_types.count;
    if (node->subtype != UTEF_NO_NAME)
        found.subtype = words_of(tree, &type->subtypes, node->subtype);
    found.is_subtype_known = node->subtype < type->subtypes.count;
    if (node->packing != UTEF_NO_NAME)
        found.packing = words_of(tree, &utef_packings, node->packing);
    found.is_packing_known = node->packing < utef_packings.count;
    found.parent = node->parent;
    found.row = node->row;
    found.child_count = node->child_count;
    found.number = node->has_number ? node->number : -1;
    found.has_guid = node->has_guid;
    memcpy(found.guid, node->guid, sizeof found.guid);
    found.has_microcode = node->has_microcode;
    found.has_inner = node->has_inner;
    found.is_rest = node->is_rest;
    found.at = node->at;
    found.header = node->header;
    found.body = node->body;
    found.tail = node->tail;
    found.alignment = node->alignment;
    found.microcode = node->microcode;
    found.inner.at = node->inner_at;
    found.inner.size = node->inner_size;
    return found;
}

uint32_t utef_tree_child(const utef_tree *U_NONNULL tree, uint32_t item, uint32_t row)
{
    if (item >= tree->count || row >= tree->nodes[item].child_count)
        return UTEF_NONE;
    return tree->slots[tree->nodes[item].slots + row];
}

/* From the back, as an item knows only the one around it. No row has more than 6 digits, as a stream has at most a
   million lines, and there are at most 128, so UTEF_PATH_SIZE is enough */
size_t utef_tree_path(const utef_tree *U_NONNULL tree, uint32_t item,
                      char *U_COUNTED_BY(UTEF_PATH_SIZE) U_NONNULL path)
{
    size_t from = UTEF_PATH_SIZE - 1, size;
    path[from] = 0;
    while (item < tree->count && from >= 12) {
        uint32_t row = tree->nodes[item].row;
        do {
            path[--from] = (char)('0' + row % 10);
            row /= 10;
        } while (row != 0);
        item = tree->nodes[item].parent;
        if (item != UTEF_NONE)
            path[--from] = '.';
    }
    size = UTEF_PATH_SIZE - 1 - from;
    memmove(path, path + from, size + 1);
    return size;
}
