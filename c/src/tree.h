/* SPDX-License-Identifier: BSD-2-Clause */
/* The items of a tree. They name each other by number, as the arrays grow while the tree is read.

   Each item lies in a space: the image, or the inner of an item. Its place is the place of that space's item and one
   range more, so only this last range is kept, and two places are equal if their spaces and last ranges are. */
#ifndef UTEF_TREE_H
#define UTEF_TREE_H

#include "names.h"
#include "unknown.h"

/* A name that is known has its number in its list, and another one that among the unknown names of the tree, with this
   bit. So two items have the same type if the numbers of their types are equal */
#define IS_UNKNOWN UINT32_C(0x80000000)

typedef struct utef_node {
    uint64_t at;
    uint64_t header;
    uint64_t body;
    uint64_t tail;
    uint64_t alignment;
    uint64_t start; /* Of its last range: at, counted from where its space begins */
    uint64_t inner_at;
    uint64_t inner_size;
    uint64_t microcode;
    uint32_t parent; /* UTEF_NONE for the root */
    uint32_t row;
    uint32_t space;       /* The item whose inner it lies in, or UTEF_NONE for the image */
    uint32_t range_count; /* Of its place */
    uint32_t file;        /* The nearest file above it, or UTEF_NONE */
    uint32_t slots;       /* Where the numbers of its children are, in their order */
    uint32_t slot_room;
    uint32_t child_count;
    uint32_t type;
    uint32_t subtype; /* UTEF_NO_NAME if there is none */
    uint32_t packing; /* The same */
    uint8_t number;
    uint8_t has_number;
    uint8_t has_guid;
    uint8_t has_microcode;
    uint8_t has_inner;
    uint8_t has_packing;
    uint8_t is_rest; /* It has the field continues */
    uint8_t has_rest;
    uint8_t is_in_unknown; /* An item of an unknown type is above it, without a file between the two */
    uint8_t guid[UTEF_GUID_SIZE];
} utef_node;

/* An item with continues, and what that points to. The item it names can come behind it, so it waits for the end */
typedef struct utef_rest {
    uint32_t item;
    uint32_t type;
    utef_range range;
    int has_guid;
    uint8_t guid[UTEF_GUID_SIZE];
} utef_rest;

#define KEY_SIZE 18

/* What a change can name items by, without a place. Equal keys fit */
typedef struct utef_key {
    uint8_t bytes[KEY_SIZE];
} utef_key;

typedef struct utef_entry {
    utef_key key;
    uint32_t item;
} utef_entry;

struct utef_tree {
    utef_allocator allocator;
    utef_file_id image;
    uint64_t data_end; /* Behind the last inner so far */
    utef_node *U_COUNTED_BY(node_room) U_NULLABLE nodes;
    size_t node_room;
    uint32_t *U_COUNTED_BY(slot_room) U_NULLABLE slots;
    size_t slot_room;
    utef_rest *U_COUNTED_BY(rest_room) U_NULLABLE rests;
    size_t rest_room;
    uint32_t count;
    uint32_t slot_count;
    uint32_t rest_count;
    utef_unknown unknown; /* The names of types, subtypes and ways of packing that are not known here */
    /* What utef_tree_index makes: entries in no order, order with their numbers sorted by key and by path, and
       selected with the items in that order */
    utef_entry *U_COUNTED_BY(entry_room) U_NULLABLE entries;
    size_t entry_room;
    uint32_t *U_COUNTED_BY(order_room) U_NULLABLE order;
    size_t order_room;
    uint32_t *U_COUNTED_BY(selected_room) U_NULLABLE selected;
    size_t selected_room;
    uint32_t entry_count;
    int is_unclear; /* An unknown type could be a file, a section, a volume or microcode, so no key is safe */
};

/* Some items next to each other in the array selected */
typedef struct utef_run {
    const uint32_t *U_COUNTED_BY(count) U_NULLABLE items;
    size_t count;
} utef_run;

static inline uint64_t utef_node_size(const utef_node *U_NONNULL node)
{
    return node->header + node->body + node->tail;
}

static inline int utef_node_is_at(const utef_node *U_NONNULL node, utef_range range)
{
    return node->start == range.at && utef_node_size(node) == range.size;
}

/* tree.c */
utef_tree *U_NULLABLE utef_tree_new(const utef_allocator *U_NONNULL allocator, const utef_file_id *U_NONNULL image);
/* Puts an item behind the last child of its parent. Everything about it has to be checked before */
utef_result utef_tree_add(utef_tree *U_NONNULL tree, const utef_node *U_NONNULL node);
utef_result utef_tree_add_rest(utef_tree *U_NONNULL tree, const utef_rest *U_NONNULL rest);
/* The number that a name has in the items of this tree, or UTEF_NO_NAME if it is in neither the list nor the tree */
uint32_t utef_tree_name(const utef_tree *U_NONNULL tree, const utef_names *U_NONNULL known, utef_text name);
/* The same, but keeps a name that is in neither */
utef_result utef_tree_keep_name(utef_tree *U_NONNULL tree, const utef_names *U_NONNULL known, utef_text name,
                                uint32_t *U_NONNULL number);

/* search.c */

/* Does what utef_tree_find does, but goes by the number of a type and not by that in the pointer */
uint32_t utef_tree_find_type(const utef_tree *U_NONNULL tree, const utef_pointer *U_NONNULL pointer, uint32_t type);

/* Goes over the items of a space that contain a range, down from the top, each before those in it and the first of two
   siblings before the second. An item next to a range without bytes contains it, so there can be two ways down */
typedef struct utef_walk {
    const utef_tree *U_NONNULL tree;
    utef_range range;
    uint32_t left[2 * 128 + 2]; /* Those to go to. No item is more than 128 deep, and each level adds one at most */
    uint32_t count;
} utef_walk;

void utef_walk_start(utef_walk *U_NONNULL walk, const utef_tree *U_NONNULL tree, uint32_t space, utef_range range);
uint32_t utef_walk_next(utef_walk *U_NONNULL walk); /* UTEF_NONE at the end */

/* The item with an inner that has exactly this range in the space, or UTEF_NONE. A tree has one at most */
uint32_t utef_find_inner(const utef_tree *U_NONNULL tree, uint32_t space, utef_range range);

/* select.c */
utef_result utef_tree_index(utef_tree *U_NONNULL tree);
utef_key utef_key_of_file(const uint8_t *U_COUNTED_BY(UTEF_GUID_SIZE) U_NONNULL guid);
utef_key utef_key_of_volume(const uint8_t *U_COUNTED_BY(UTEF_GUID_SIZE) U_NONNULL guid);
utef_key utef_key_of_section(const uint8_t *U_COUNTED_BY(UTEF_GUID_SIZE) U_NONNULL guid, uint8_t number);
utef_key utef_key_of_region(uint32_t subtype);
utef_key utef_key_of_microcode(uint64_t cpu);
utef_run utef_tree_select(const utef_tree *U_NONNULL tree, utef_key key);

#endif
