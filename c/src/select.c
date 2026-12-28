/* SPDX-License-Identifier: BSD-2-Clause */
/* Finds the items that a change names by a GUID, a region or a CPU ID. All of them lie next to each other in one
   array, so a list of many changes doesn't go over all items for each of them */
#include "sort.h"
#include "tree.h"

enum { BY_FILE = 1, BY_VOLUME, BY_SECTION, BY_REGION, BY_MICROCODE };

static utef_key key_of(unsigned kind, const uint8_t *U_COUNTED_BY(UTEF_GUID_SIZE) U_NONNULL guid, uint8_t number)
{
    utef_key key;
    size_t i;
    key.bytes[0] = (uint8_t)kind;
    key.bytes[1] = number;
    for (i = 0; i < UTEF_GUID_SIZE; i++)
        key.bytes[2 + i] = guid[i];
    return key;
}

/* A number has the place of the GUID */
static utef_key key_with(unsigned kind, uint64_t number)
{
    uint8_t bytes[UTEF_GUID_SIZE] = {0};
    size_t i;
    for (i = 0; i < 8; i++)
        bytes[i] = (uint8_t)(number >> 8 * i);
    return key_of(kind, bytes, 0);
}

utef_key utef_key_of_file(const uint8_t *U_COUNTED_BY(UTEF_GUID_SIZE) U_NONNULL guid)
{
    return key_of(BY_FILE, guid, 0);
}

utef_key utef_key_of_volume(const uint8_t *U_COUNTED_BY(UTEF_GUID_SIZE) U_NONNULL guid)
{
    return key_of(BY_VOLUME, guid, 0);
}

utef_key utef_key_of_section(const uint8_t *U_COUNTED_BY(UTEF_GUID_SIZE) U_NONNULL guid, uint8_t number)
{
    return key_of(BY_SECTION, guid, number);
}

utef_key utef_key_of_region(uint32_t subtype)
{
    return key_with(BY_REGION, subtype);
}

utef_key utef_key_of_microcode(uint64_t cpu)
{
    return key_with(BY_MICROCODE, cpu);
}

static utef_result add_entry(utef_tree *U_NONNULL tree, uint32_t item, utef_key key)
{
    if (tree->entry_count == tree->entry_room) {
        const utef_block block = utef_memory_grow(&tree->allocator, tree->entries,
                                                  tree->entry_room * sizeof *tree->entries,
                                                  (size_t)tree->entry_count + 1, sizeof *tree->entries);
        const size_t room = block.size / sizeof *tree->entries;
        if (block.size == 0)
            return NO_MEMORY;
        tree->entries = (utef_entry *)block.bytes;
        tree->entry_room = room;
    }
    tree->entries[tree->entry_count].key = key;
    tree->entries[tree->entry_count++].item = item;
    return FINE;
}

#define FREEFORM_SECTION 24

/* A section goes by the GUID of the nearest file above it, and a freeform one by its own too */
static utef_result add_section(utef_tree *U_NONNULL tree, uint32_t item)
{
    const utef_node *node = &tree->nodes[item];
    const utef_node *file = node->file == UTEF_NONE ? NULL : &tree->nodes[node->file];
    const int has_file = file != NULL && file->has_guid;
    if (!node->has_number)
        return FINE;
    if (has_file && add_entry(tree, item, utef_key_of_section(file->guid, node->number)) != FINE)
        return NO_MEMORY;
    if (node->number != FREEFORM_SECTION || !node->has_guid)
        return FINE;
    if (has_file && memcmp(file->guid, node->guid, UTEF_GUID_SIZE) == 0) /* It would count twice */
        return FINE;
    return add_entry(tree, item, utef_key_of_section(node->guid, node->number));
}

/* A change can give the long form of the CPU ID of an AMD update, which is the long form of the field */
static utef_result add_microcode(utef_tree *U_NONNULL tree, uint32_t item)
{
    const uint64_t cpu = tree->nodes[item].microcode;
    const uint64_t high = cpu >> 8, low = cpu & 0xff;
    const uint64_t in_long = high << 16 | 0xf00 | low;
    if (!tree->nodes[item].has_microcode)
        return FINE;
    if (add_entry(tree, item, utef_key_of_microcode(cpu)) != FINE)
        return NO_MEMORY;
    if (tree->nodes[item].type != TYPE_AMD_MICROCODE || high >> 48 != 0 || in_long == cpu)
        return FINE; /* No text has room for the long form of more than 48 bits */
    return add_entry(tree, item, utef_key_of_microcode(in_long));
}

static utef_result add_item(utef_tree *U_NONNULL tree, uint32_t item)
{
    const utef_node *node = &tree->nodes[item];
    switch (utef_type_with(node->type)->is) {
    case IS_FILE: return node->has_guid ? add_entry(tree, item, utef_key_of_file(node->guid)) : FINE;
    case IS_VOLUME: return node->has_guid ? add_entry(tree, item, utef_key_of_volume(node->guid)) : FINE;
    case IS_SECTION: return add_section(tree, item);
    case IS_MICROCODE: return add_microcode(tree, item);
    default: return node->type == TYPE_REGION ? add_entry(tree, item, utef_key_of_region(node->subtype)) : FINE;
    }
}

/* Whether an unknown type could be one that a change finds by a key: this item has a field that only those have, or it
   is a section, and what is around it could be its file */
static int is_unclear(const utef_node *U_NONNULL node)
{
    if (node->type & IS_UNKNOWN)
        return node->has_number || node->has_guid || node->has_microcode;
    return node->is_in_unknown && utef_type_with(node->type)->is == IS_SECTION;
}

/* The item behind this one in the order of the paths, or UTEF_NONE */
static uint32_t next_item(const utef_tree *U_NONNULL tree, uint32_t item)
{
    if (tree->nodes[item].child_count != 0)
        return utef_tree_child(tree, item, 0);
    while (tree->nodes[item].parent != UTEF_NONE) {
        const uint32_t next = utef_tree_child(tree, tree->nodes[item].parent, tree->nodes[item].row + 1);
        if (next != UTEF_NONE)
            return next;
        item = tree->nodes[item].parent;
    }
    return UTEF_NONE;
}

static int compare_entries(const void *U_NONNULL context, uint32_t first, uint32_t second)
{
    const utef_tree *tree = (const utef_tree *)context;
    return memcmp(tree->entries[first].key.bytes, tree->entries[second].key.bytes, KEY_SIZE);
}

utef_result utef_tree_index(utef_tree *U_NONNULL tree)
{
    uint32_t item, i;
    for (item = tree->count == 0 ? UTEF_NONE : 0; item != UTEF_NONE; item = next_item(tree, item)) {
        if (add_item(tree, item) != FINE)
            return NO_MEMORY;
        if (is_unclear(&tree->nodes[item]))
            tree->is_unclear = 1;
    }
    if (tree->entry_count == 0)
        return FINE;
    {
        const utef_block block = utef_memory_grow(&tree->allocator, NULL, 0, (size_t)tree->entry_count * 2,
                                                  sizeof *tree->order);
        const size_t room = block.size / sizeof *tree->order;
        if (block.size == 0)
            return NO_MEMORY;
        tree->order = (uint32_t *)block.bytes;
        tree->order_room = room;
    }
    {
        const utef_block block = utef_memory_grow(&tree->allocator, NULL, 0, tree->entry_count, sizeof *tree->selected);
        const size_t room = block.size / sizeof *tree->selected;
        if (block.size == 0)
            return NO_MEMORY;
        tree->selected = (uint32_t *)block.bytes;
        tree->selected_room = room;
    }
    {
        uint32_t *order = tree->order;
        for (i = 0; i < tree->entry_count; i++)
            order[i] = i;
        utef_sort(order, tree->order_room, tree->entry_count, compare_entries, tree);
        for (i = 0; i < tree->entry_count; i++)
            tree->selected[i] = tree->entries[order[i]].item;
    }
    return FINE;
}

/* The number of entries whose key comes before this one, or also those with the same key */
static uint32_t entries_before(const utef_tree *U_NONNULL tree, const utef_key *U_NONNULL key, int with_equal)
{
    uint32_t low = 0, high = tree->entry_count;
    while (low < high) {
        const uint32_t middle = low + (high - low) / 2;
        const int order = memcmp(tree->entries[tree->order[middle]].key.bytes, key->bytes, KEY_SIZE);
        if (order < 0 || (with_equal && order == 0))
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

utef_run utef_tree_select(const utef_tree *U_NONNULL tree, utef_key key)
{
    const uint32_t first = entries_before(tree, &key, 0), end = entries_before(tree, &key, 1);
    utef_run run = {NULL, 0};
    if (first != end) {
        run.items = tree->selected + first;
        run.count = end - first;
    }
    return run;
}
