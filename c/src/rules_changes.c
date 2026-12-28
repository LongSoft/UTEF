/* SPDX-License-Identifier: BSD-2-Clause */
/* The rules for a list of changes. What is unknown refuses it, as that could be a condition */
#include "reader.h"

#define MOST_PATCHES 64
#define MOST_STREAM_PATCHES 4096
#define MOST_FIND_BYTES 4096
#define MOST_STREAM_FIND_BYTES 1048576

static int has(const utef_reader *U_NONNULL r, uint32_t field)
{
    return r->at[field] != 0;
}

/* The item of a change has exactly one of six forms */
utef_result utef_check_target(utef_reader *U_NONNULL r, const uint32_t *U_COUNTED_BY(TARGET_FIELDS) U_NONNULL at)
{
    const int names = (at[TARGET_GUID] != 0) + (at[TARGET_VOLUME] != 0) + (at[TARGET_REGION] != 0) +
                      (at[TARGET_MICROCODE] != 0);
    if (at[TARGET_PLACE] != 0 || at[TARGET_TYPE] != 0) {
        if (at[TARGET_PLACE] == 0 || at[TARGET_TYPE] == 0)
            return utef_refuse(r, "the item has only one of place and type");
        if (at[TARGET_NUMBER] != 0 || at[TARGET_VOLUME] != 0 || at[TARGET_REGION] != 0 || at[TARGET_MICROCODE] != 0)
            return utef_refuse(r, "the item is named in two ways");
        if (at[TARGET_WHICH] != 0)
            return utef_refuse(r, "which can't stand with a place");
        return FINE;
    }
    if (at[TARGET_PATH] != 0)
        return utef_refuse(r, "a path stands only with a place and a type");
    if (names != 1)
        return utef_refuse(r, "the item has to be named in exactly one way");
    if (at[TARGET_NUMBER] != 0 && at[TARGET_GUID] == 0)
        return utef_refuse(r, "the number of a section stands only with a guid");
    return FINE;
}

utef_result utef_check_patches(utef_reader *U_NONNULL r, uint32_t value)
{
    const utef_json *json = &r->scanner.json;
    uint32_t patch;
    if (utef_json_type_of(json, value) != UTEF_JSON_LIST || utef_json_count(json, value) == 0)
        return utef_refuse(r, "the patches are no list with something in it");
    if (utef_json_count(json, value) > MOST_PATCHES)
        return utef_refuse(r, "a change has more than 64 patches");
    r->stream.patches += utef_json_count(json, value);
    if (r->stream.patches > MOST_STREAM_PATCHES)
        return utef_refuse(r, "the list has more than 4096 patches");
    for (patch = utef_json_first(json, value); patch != 0; patch = utef_json_next(json, patch)) {
        uint32_t at[PATCH_FIELDS];
        size_t find;
        const utef_result result = utef_check_object(r, patch, utef_fields_of_object(FORM_PATCHES), at, PATCH_FIELDS,
                                                     0);
        if (result != FINE)
            return result;
        if ((at[PATCH_FIND] != 0) == (at[PATCH_OFFSET] != 0))
            return utef_refuse(r, "a patch needs either find or offset");
        find = utef_text_at(r, at[PATCH_FIND]).size / 2;
        if (find > MOST_FIND_BYTES)
            return utef_refuse(r, "a patch looks for more than 4096 bytes");
        r->stream.find_bytes += find;
        if (r->stream.find_bytes > MOST_STREAM_FIND_BYTES)
            return utef_refuse(r, "the patches look for more than 1048576 bytes");
    }
    return FINE;
}

/* Which fields stand with what is done */
static utef_result check_do(utef_reader *U_NONNULL r, uint32_t what)
{
    const int has_payload = what == DO_REPLACE || what == DO_INSERT;
    if (has(r, F_PART) && what != DO_REPLACE)
        return utef_refuse(r, "part stands only with replace");
    if (has(r, F_POSITION) != (what == DO_INSERT))
        return utef_refuse(r, "an insert needs a position, and no other change has one");
    if (has(r, F_PATCHES) != (what == DO_PATCH))
        return utef_refuse(r, "a patch needs patches, and no other change has them");
    if (has(r, F_FILE) + has(r, F_BYTES) != has_payload)
        return utef_refuse(r, "a replace and an insert need either file or bytes, and no other change has them");
    if ((has(r, F_SHA256) || has(r, F_SIZE)) && !has(r, F_FILE))
        return utef_refuse(r, "sha256 and size stand only with file");
    return FINE;
}

/* What the item names without a place */
static utef_key key_of(const utef_reader *U_NONNULL r, uint32_t item)
{
    const utef_json *json = &r->scanner.json;
    const uint32_t volume = utef_json_field(json, item, "volume"), region = utef_json_field(json, item, "region");
    const uint32_t microcode = utef_json_field(json, item, "microcode"), number = utef_json_field(json, item, "number");
    uint8_t guid[UTEF_GUID_SIZE] = {0};
    if (region != 0)
        return utef_key_of_region(utef_name_at(r, region, &utef_type_with(TYPE_REGION)->subtypes));
    if (microcode != 0) {
        uint64_t cpu = 0;
        utef_read_address(utef_text_at(r, microcode), &cpu);
        return utef_key_of_microcode(cpu);
    }
    utef_read_guid(utef_text_at(r, volume != 0 ? volume : utef_json_field(json, item, "guid")), guid);
    if (volume != 0)
        return utef_key_of_volume(guid);
    return number != 0 ? utef_key_of_section(guid, (uint8_t)utef_number_at(r, number)) : utef_key_of_file(guid);
}

/* Looks for the items that the change means. The count has to be right */
static utef_result look_for_target(utef_reader *U_NONNULL r, const utef_tree *U_NONNULL tree, int is_patch)
{
    const uint32_t item = r->at[F_ITEM];
    const uint32_t word = utef_json_field(&r->scanner.json, item, "which");
    utef_which which;
    utef_run run;
    if (utef_json_field(&r->scanner.json, item, "place") != 0) {
        utef_pointer pointer;
        uint32_t found;
        utef_pointer_at(r, item, &pointer);
        found = utef_tree_find(tree, &pointer);
        return found == UTEF_NONE ? utef_refuse(r, "no item fits the change") : utef_add_found(r, found);
    }
    if (tree->is_unclear)
        return utef_refuse(r, "only a place is clear in this tree, as it has an item of an unknown type that could be "
                              "a file, a section, a volume or microcode");
    run = utef_tree_select(tree, key_of(r, item));
    if (word != 0) {
        utef_read_which(utef_text_at(r, word), &which);
        if (which.is_all ? run.count == 0 : run.count != which.count)
            return utef_refuse(r, "another number of items fits the change than it says");
        if (!which.is_all) {
            const uint32_t *one = run.items + (size_t)(which.number - 1);
            run.items = one;
            run.count = 1;
        }
    } else if (!is_patch && run.count != 1) { /* A patch is for all that fit, and one list can be for many images */
        return utef_refuse(r, run.count == 0 ? "no item fits the change" : "more than one item fits the change");
    }
    r->run = run;
    r->has_found = 1;
    return FINE;
}

utef_result utef_rules_change(utef_reader *U_NONNULL r)
{
    const utef_json *json = &r->scanner.json;
    const uint32_t what = utef_name_at(r, r->at[F_DO], &utef_dos), item = r->at[F_ITEM];
    const utef_tree *tree = r->options.tree;
    const utef_result result = check_do(r, what);
    if (result != FINE)
        return result;
    if (what == DO_PATCH && utef_json_field(json, item, "number") == 0 &&
        utef_type_with(utef_name_at(r, utef_json_field(json, item, "type"), &utef_types))->is != IS_SECTION)
        return utef_refuse(r, "a patch is only for a section");
    if (!r->stream.looks || tree == NULL)
        return FINE;
    return look_for_target(r, tree, what == DO_PATCH);
}
