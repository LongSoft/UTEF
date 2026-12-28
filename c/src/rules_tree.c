/* SPDX-License-Identifier: BSD-2-Clause */
/* The rules for the items of a tree. Each item is checked against those before it. Only what a rest continues waits
   for the end, as the item it names can come later */
#include "reader.h"

static int has(const utef_reader *U_NONNULL r, uint32_t field)
{
    return r->at[field] != 0;
}

static int is_joined(const utef_node *U_NONNULL node)
{
    return node->has_inner && !node->has_packing;
}

/* Whether the type has such fields. A type that version 1 was not published with can have them or not, also if it is
   known here, as a reader that doesn't know it has to say the same */
static utef_result check_fields(utef_reader *U_NONNULL r, unsigned rules)
{
    if (has(r, F_GUID) && has(r, F_NAME))
        return utef_refuse(r, "an item with a guid has no name");
    if (!(rules & HAS_RULES))
        return FINE;
    if (has(r, F_NUMBER) != ((rules & HAS_NUMBER) != 0))
        return utef_refuse(r, "a file and a section have a number, and no other type of version 1 has");
    if (has(r, F_MICROCODE) != ((rules & HAS_MICROCODE) != 0))
        return utef_refuse(r, "microcode has the field microcode, and no other type of version 1 has");
    if (has(r, F_GUID) && !(rules & HAS_GUID))
        return utef_refuse(r, "only a file, a volume and a section can have a guid among the types of version 1");
    if (!has(r, F_SUBTYPE) && (rules & HAS_SUBTYPE))
        return utef_refuse(r, "its type always has a subtype");
    return FINE;
}

static utef_result keep_name(utef_reader *U_NONNULL r, utef_tree *U_NONNULL tree, uint32_t field,
                             const utef_names *U_NONNULL known, uint32_t *U_NONNULL number)
{
    *number = UTEF_NO_NAME;
    return has(r, field) ? utef_tree_keep_name(tree, known, utef_text_at(r, r->at[field]), number) : FINE;
}

/* What the line says */
static utef_result read_node(utef_reader *U_NONNULL r, utef_tree *U_NONNULL tree, utef_node *U_NONNULL node)
{
    const utef_type *type = utef_type_with(utef_name_at(r, r->at[F_TYPE], &utef_types));
    const utef_result result = check_fields(r, type->rules);
    memset(node, 0, sizeof *node);
    if (result != FINE)
        return result;
    if (keep_name(r, tree, F_TYPE, &utef_types, &node->type) != FINE ||
        keep_name(r, tree, F_SUBTYPE, &type->subtypes, &node->subtype) != FINE ||
        keep_name(r, tree, F_PACKING, &utef_packings, &node->packing) != FINE)
        return NO_MEMORY;
    node->at = utef_number_at(r, r->at[F_AT]);
    node->header = utef_number_at(r, r->at[F_HEADER]);
    node->body = utef_number_at(r, r->at[F_BODY]);
    node->tail = utef_number_at(r, r->at[F_TAIL]);
    node->alignment = utef_number_at(r, r->at[F_ALIGNMENT]);
    node->number = (uint8_t)utef_number_at(r, r->at[F_NUMBER]);
    node->has_number = (uint8_t)has(r, F_NUMBER);
    node->has_microcode = (uint8_t)has(r, F_MICROCODE);
    node->has_packing = (uint8_t)has(r, F_PACKING);
    node->is_rest = (uint8_t)has(r, F_CONTINUES);
    if (has(r, F_GUID))
        node->has_guid = (uint8_t)utef_read_guid(utef_text_at(r, r->at[F_GUID]), node->guid);
    if (has(r, F_MICROCODE))
        utef_read_address(utef_text_at(r, r->at[F_MICROCODE]), &node->microcode);
    if (has(r, F_INNER)) {
        const utef_range inner = utef_range_at(r, r->at[F_INNER]);
        node->has_inner = 1;
        node->inner_at = inner.at;
        node->inner_size = inner.size;
    }
    return FINE;
}

static utef_result find_parent(utef_reader *U_NONNULL r, const utef_tree *U_NONNULL tree, utef_node *U_NONNULL node)
{
    uint32_t item = 0, i;
    utef_path path;
    uint64_t row;
    node->parent = UTEF_NONE;
    node->space = UTEF_NONE;
    node->file = UTEF_NONE;
    if (!utef_read_path(utef_text_at(r, r->at[F_PATH]), &path) || path.rows[0] != 0)
        return utef_refuse(r, "a path begins with the root, which is 0");
    if (path.count == 1)
        return tree->count == 0 ? FINE : utef_refuse(r, "the root comes twice");
    if (tree->count == 0)
        return utef_refuse(r, "the first item is not the root");
    for (i = 1; i + 1 < path.count; i++) {
        item = path.rows[i] < UTEF_NONE ? utef_tree_child(tree, item, (uint32_t)path.rows[i]) : UTEF_NONE;
        if (item == UTEF_NONE)
            return utef_refuse(r, "the item comes before the one around it");
    }
    row = path.rows[path.count - 1];
    if (row < tree->nodes[item].child_count)
        return utef_refuse(r, "the item comes twice");
    if (row > tree->nodes[item].child_count)
        return utef_refuse(r, "the item comes before the one next to it");
    node->parent = item;
    node->row = (uint32_t)row;
    return FINE;
}

static utef_result check_root(utef_reader *U_NONNULL r, utef_node *U_NONNULL node)
{
    if (node->at != 0 || utef_node_size(node) != r->stream.image.size)
        return utef_refuse(r, "the root is not the whole image");
    if (node->has_packing || node->has_inner || node->alignment != 0)
        return utef_refuse(r, "the root can't have packing, inner or alignment");
    node->range_count = 1;
    return FINE;
}

/* An item lies in the inner of the one around it, or in its body, and behind the one before it */
static utef_result check_extent(utef_reader *U_NONNULL r, const utef_tree *U_NONNULL tree, utef_node *U_NONNULL node)
{
    const utef_node *parent = &tree->nodes[node->parent];
    const uint64_t low = parent->has_inner ? parent->inner_at : parent->at + parent->header;
    const uint64_t high = low + (parent->has_inner ? parent->inner_size : parent->body);
    if (parent->is_rest)
        return utef_refuse(r, "an item that continues another one has nothing in it");
    if (node->at < low || node->at + utef_node_size(node) + node->alignment > high)
        return utef_refuse(r, "the item doesn't lie in the one around it");
    if (parent->child_count != 0) {
        const utef_node *before = &tree->nodes[utef_tree_child(tree, node->parent, parent->child_count - 1)];
        if (node->at <= before->at || node->at < before->at + utef_node_size(before) + before->alignment)
            return utef_refuse(r, "the item doesn't lie behind the one before it");
    }
    node->space = parent->has_inner ? node->parent : parent->space;
    if (utef_type_with(parent->type)->is == IS_FILE) {
        node->file = node->parent;
    } else {
        node->file = parent->file;
        node->is_in_unknown = (parent->type & IS_UNKNOWN) != 0 || parent->is_in_unknown;
    }
    node->range_count = 1;
    node->start = node->at;
    if (node->space != UTEF_NONE) {
        node->range_count = tree->nodes[node->space].range_count + 1;
        node->start -= tree->nodes[node->space].inner_at;
    }
    return FINE;
}

/* The place has to be the one that follows from where the bytes are */
static utef_result check_place(utef_reader *U_NONNULL r, const utef_tree *U_NONNULL tree,
                               const utef_node *U_NONNULL node)
{
    const utef_json *json = &r->scanner.json;
    utef_range place[UTEF_MOST_RANGES];
    const utef_node *lies_in = node;
    uint32_t count = 0, value = utef_json_first(json, r->at[F_PLACE]);
    for (; value != 0 && count < UTEF_MOST_RANGES; value = utef_json_next(json, value))
        place[count++] = utef_range_at(r, value);
    if (count != node->range_count)
        return utef_refuse(r, "the place has another number of ranges than data around the item");
    for (; count != 0; count--) { /* The last range is that of the item, and each one before it that of a space */
        if (place[count - 1].at != lies_in->start || place[count - 1].size != utef_node_size(lies_in))
            return utef_refuse(r, "the place is not that of the bytes");
        if (lies_in->space != UTEF_NONE)
            lies_in = &tree->nodes[lies_in->space];
    }
    return FINE;
}

/* The data of each inner lies behind that of the one before it, and the first one behind the image */
static utef_result check_inner(utef_reader *U_NONNULL r, const utef_tree *U_NONNULL tree,
                               const utef_node *U_NONNULL node)
{
    if (!node->has_inner)
        return FINE;
    if (node->inner_at != tree->data_end)
        return utef_refuse(r, "the inner doesn't begin where the data before it ends");
    if (node->inner_size > MOST_FILE_BYTES - tree->data_end)
        return utef_refuse(r, "the inner ends behind the largest size of a data file");
    if (r->stream.has_data && node->inner_size > r->stream.data.size - tree->data_end)
        return utef_refuse(r, "the inner reaches behind the end of the data");
    return FINE;
}

/* Data that goes on at another place of the image: a joined item has all of it in its inner, and its rest is an item
   of its own */
static utef_result check_split(utef_reader *U_NONNULL r, const utef_tree *U_NONNULL tree,
                               const utef_node *U_NONNULL node)
{
    const int needs_ranges = node->space != UTEF_NONE && is_joined(&tree->nodes[node->space]);
    if ((is_joined(node) || node->is_rest) && node->space != UTEF_NONE)
        return utef_refuse(r, "an item in two parts lies in the inner of another one");
    if (node->is_rest && (node->header != 0 || node->tail != 0 || node->alignment != 0 || node->has_inner ||
                          node->has_packing))
        return utef_refuse(r, "an item that continues another one has only a body");
    if (has(r, F_IMAGE_RANGES) != needs_ranges)
        return utef_refuse(r, "items in joined data have image_ranges, and no others");
    if (needs_ranges) {
        const utef_json *json = &r->scanner.json;
        const uint32_t first = utef_json_first(json, r->at[F_IMAGE_RANGES]), second = utef_json_next(json, first);
        const utef_range one = utef_range_at(r, first);
        const utef_range two = second != 0 ? utef_range_at(r, second) : one;
        if (one.at + one.size > r->stream.image.size || two.at + two.size > r->stream.image.size)
            return utef_refuse(r, "image_ranges reach behind the end of the image");
        if (second != 0 && (two.at <= one.at || two.at < one.at + one.size))
            return utef_refuse(r, "image_ranges are not in their order");
    }
    return FINE;
}

/* No other item with its type has the place, and no other with an inner if it has one. This is what lets a place name
   an item */
static utef_result check_only_one(utef_reader *U_NONNULL r, const utef_tree *U_NONNULL tree,
                                  const utef_node *U_NONNULL node)
{
    utef_walk walk;
    utef_range range;
    uint32_t item;
    range.at = node->start;
    range.size = utef_node_size(node);
    utef_walk_start(&walk, tree, node->space, range);
    while ((item = utef_walk_next(&walk)) != UTEF_NONE) {
        const utef_node *other = &tree->nodes[item];
        if (!utef_node_is_at(other, range))
            continue;
        if (other->type == node->type)
            return utef_refuse(r, "another item has the same place and type");
        if (other->has_inner && node->has_inner)
            return utef_refuse(r, "another item with an inner has the same place");
    }
    return FINE;
}

static utef_result add_rest(utef_reader *U_NONNULL r, utef_tree *U_NONNULL tree)
{
    utef_pointer pointer;
    utef_rest rest;
    utef_pointer_at(r, r->at[F_CONTINUES], &pointer);
    if (pointer.range_count != 1)
        return utef_refuse(r, "it continues an item that doesn't lie directly in the image");
    rest.item = tree->count - 1;
    if (utef_tree_keep_name(tree, &utef_types, pointer.type, &rest.type) != FINE)
        return NO_MEMORY;
    rest.range = pointer.place[0];
    rest.has_guid = pointer.has_guid;
    memcpy(rest.guid, pointer.guid, sizeof rest.guid);
    return utef_tree_add_rest(tree, &rest);
}

utef_result utef_rules_item(utef_reader *U_NONNULL r)
{
    utef_tree *tree = r->tree;
    utef_node node;
    utef_result result;
    if (tree == NULL)
        return utef_refuse(r, "the start names no image");
    result = read_node(r, tree, &node);
    if (result == FINE)
        result = find_parent(r, tree, &node);
    if (result == FINE)
        result = node.parent == UTEF_NONE ? check_root(r, &node) : check_extent(r, tree, &node);
    if (result == FINE)
        result = check_place(r, tree, &node);
    if (result == FINE)
        result = check_inner(r, tree, &node);
    if (result == FINE)
        result = check_split(r, tree, &node);
    if (result == FINE)
        result = check_only_one(r, tree, &node);
    if (result == FINE)
        result = utef_tree_add(tree, &node);
    if (result != FINE)
        return result;
    tree->data_end += node.inner_size;
    return node.is_rest ? add_rest(r, tree) : FINE;
}

/* Such a message is by the program that has the tree itself, so it has to fit exactly, and an item before it */
utef_result utef_rules_message_of_tree(utef_reader *U_NONNULL r)
{
    const utef_tree *tree = r->tree;
    utef_pointer pointer;
    if (!has(r, F_ITEM))
        return FINE;
    utef_pointer_at(r, r->at[F_ITEM], &pointer);
    if (tree == NULL || utef_tree_find(tree, &pointer) == UTEF_NONE)
        return utef_refuse(r, "no item before it fits the one that the message is about");
    return FINE;
}

static utef_result refuse_item(utef_reader *U_NONNULL r, const utef_tree *U_NONNULL tree, uint32_t item,
                               const char *U_NONNULL why)
{
    char path[UTEF_PATH_SIZE];
    utef_text text;
    const size_t size = utef_tree_path(tree, item, path);
    text.bytes = (const uint8_t *)path;
    text.size = size;
    return utef_refuse_about(r, "the item ", text, why);
}

static utef_result check_rest(utef_reader *U_NONNULL r, utef_tree *U_NONNULL tree, const utef_rest *U_NONNULL rest)
{
    const utef_node *node = &tree->nodes[rest->item];
    utef_node *joined;
    utef_pointer pointer;
    uint32_t item;
    memset(&pointer, 0, sizeof pointer);
    pointer.place[0] = rest->range;
    pointer.range_count = 1;
    pointer.has_guid = rest->has_guid;
    memcpy(pointer.guid, rest->guid, sizeof pointer.guid);
    item = utef_tree_find_type(tree, &pointer, rest->type);
    if (item == UTEF_NONE)
        return refuse_item(r, tree, rest->item, " continues one that isn't there");
    joined = &tree->nodes[item];
    if (!is_joined(joined))
        return refuse_item(r, tree, rest->item, " continues one without joined data");
    if (joined->type != node->type)
        return refuse_item(r, tree, rest->item, " continues one of another type");
    if (joined->has_rest)
        return refuse_item(r, tree, item, " is continued twice");
    if (joined->inner_size != utef_node_size(joined) + node->body)
        return refuse_item(r, tree, item, " has an inner of another size than its two parts");
    joined->has_rest = 1;
    return FINE;
}

utef_result utef_rules_end_of_tree(utef_reader *U_NONNULL r)
{
    utef_tree *tree = r->tree;
    uint32_t i;
    if (tree == NULL || tree->count == 0) {
        if (!r->stream.has_problem)
            return utef_refuse(r, "the tree has no items");
        if (tree == NULL)
            return FINE;
    }
    if (r->stream.has_data && tree->data_end != r->stream.data.size)
        return utef_refuse(r, "the data doesn't end where the image and all inner end");
    for (i = 0; i < tree->rest_count; i++) {
        const utef_rest rest = tree->rests[i];
        const utef_result result = check_rest(r, tree, &rest);
        if (result != FINE)
            return result;
    }
    for (i = 0; i < tree->count; i++)
        if (is_joined(&tree->nodes[i]) && !tree->nodes[i].has_rest)
            return refuse_item(r, tree, i, " has joined data, but none continues it");
    return FINE;
}
