/* SPDX-License-Identifier: BSD-2-Clause */
/* The rules for the start and the end of a stream, and for the lines of findings and outcomes */
#include "reader.h"

static int has(const utef_reader *U_NONNULL r, uint32_t field)
{
    return r->at[field] != 0;
}

/* Items that lines point to */

utef_result utef_add_found(utef_reader *U_NONNULL r, uint32_t item)
{
    if (r->found_count == r->found_room) {
        const utef_block block = utef_memory_grow(&r->options.allocator, r->found, r->found_room * sizeof *r->found,
                                                  r->found_count + 1, sizeof *r->found);
        const size_t room = block.size / sizeof *r->found;
        if (block.size == 0)
            return NO_MEMORY;
        r->found = (uint32_t *)block.bytes;
        r->found_room = room;
    }
    r->found[r->found_count++] = item;
    r->has_found = 1;
    return FINE;
}

/* The item that a pointing object is about, or the smallest one around its place */
static utef_result look_for(utef_reader *U_NONNULL r, uint32_t value)
{
    const utef_tree *tree = r->options.tree;
    utef_pointer pointer;
    if (value == 0 || !r->stream.looks || tree == NULL)
        return FINE;
    utef_pointer_at(r, value, &pointer);
    return utef_add_found(r, utef_tree_find_around(tree, &pointer));
}

/* The same for a list of them, or of objects that have one in their field item */
static utef_result look_for_all(utef_reader *U_NONNULL r, uint32_t list, int has_things)
{
    const utef_json *json = &r->scanner.json;
    uint32_t value;
    if (list == 0)
        return FINE;
    for (value = utef_json_first(json, list); value != 0; value = utef_json_next(json, value)) {
        const utef_result result = look_for(r, has_things ? utef_json_field(json, value, "item") : value);
        if (result != FINE)
            return result;
    }
    return FINE;
}

/* The start */

static int is_same_file(const utef_file_id *U_NONNULL first, const utef_file_id *U_NONNULL second)
{
    return first->size == second->size && memcmp(first->sha256, second->sha256, UTEF_SHA256_SIZE) == 0;
}

static utef_result check_held_image(utef_reader *U_NONNULL r)
{
    if (r->stream.has_image && r->has_image && !is_same_file(&r->image, &r->stream.image))
        return utef_refuse(r, "it is about another image");
    return FINE;
}

/* The list of changes that an outcome answers, if the reader holds it */
static utef_result check_held_list(utef_reader *U_NONNULL r)
{
    const utef_json *json = &r->scanner.json;
    const uint32_t list = r->at[F_LIST], sha256 = utef_json_field(json, list, "sha256");
    const int is_utef = utef_name_at(r, utef_json_field(json, list, "form"), &utef_list_forms) == LIST_UTEF;
    uint8_t hash[UTEF_SHA256_SIZE];
    if (!r->has_list)
        return FINE;
    if (is_utef && r->list.start_count > 1)
        return utef_refuse(r, "the list of changes has more than one stream");
    if (sha256 == 0 || !utef_read_sha256(utef_text_at(r, sha256), hash))
        return FINE;
    if (is_utef && !r->list.has_stream)
        return utef_refuse(r, "the list of changes has no stream, but the outcome names one");
    if (memcmp(hash, is_utef ? r->list.stream : r->list.file, sizeof hash) != 0)
        return utef_refuse(r, "it answers another list of changes");
    return FINE;
}

static utef_result check_data(utef_reader *U_NONNULL r, int is_second)
{
    utef_data_answer answer = UTEF_DATA_MISSING;
    r->stream.data = utef_file_id_at(r, r->at[F_DATA]);
    if (!r->stream.has_image)
        return utef_refuse(r, "it names data without an image");
    if (is_second)
        return utef_refuse(r, "a stream before this one has data, and only one can");
    if (r->stream.data.size < r->stream.image.size)
        return utef_refuse(r, "the data is smaller than the image that it begins with");
    if (r->options.call.data != NULL)
        answer = r->options.call.data(r->options.call.context, &r->stream.data, &r->stream.image);
    switch (answer) {
    case UTEF_DATA_FITS: return FINE;
    case UTEF_DATA_NO_FILE: return utef_refuse(r, "the data file is no regular file");
    case UTEF_DATA_OTHER_SIZE: return utef_refuse(r, "the data file has another size");
    case UTEF_DATA_OTHER_HASH: return utef_refuse(r, "the data file has another hash");
    case UTEF_DATA_OTHER_IMAGE: return utef_refuse(r, "the data file begins with another image");
    case UTEF_DATA_MISSING: break;
    }
    return utef_refuse(r, "the data file is missing");
}

utef_result utef_rules_start(utef_reader *U_NONNULL r)
{
    const utef_json *json = &r->scanner.json;
    utef_stream_state *s = &r->stream;
    const uint32_t version = utef_json_field(json, 0, "version");
    const int is_second_data = r->has_seen_data;
    utef_result result;
    /* This counts for the streams behind it, whatever is wrong with this one */
    if (utef_json_field(json, 0, "data") != 0)
        r->has_seen_data = 1;
    if (!utef_text_is(utef_text_at(r, utef_json_field(json, 0, "format")), "utef"))
        return utef_refuse(r, "it is not in the format utef");
    if (utef_json_type_of(json, version) != UTEF_JSON_NUMBER || utef_json_number(json, version) == 0)
        return utef_refuse(r, "it has no version");
    if (utef_json_number(json, version) != 1)
        return utef_refuse(r, "it is of a later version than 1");
    s->content = utef_name_at(r, utef_json_field(json, 0, "content"), &utef_contents);
    if (s->content == UTEF_NO_NAME)
        return utef_refuse(r, "it has no content that is known here");
    s->is_strict = s->content == CONTENT_CHANGES;
    result = utef_check_object(r, 0, utef_fields_of(s->content, KIND_START), r->at, FIELD_COUNT, 1);
    if (result != FINE)
        return result;
    if (has(r, F_PROGRAM) != has(r, F_PROGRAM_VERSION))
        return utef_refuse(r, "it has only one of program and program_version");
    s->has_image = has(r, F_IMAGE);
    s->has_data = has(r, F_DATA);
    s->has_list = has(r, F_LIST);
    s->has_plan = has(r, F_PLAN);
    if (s->has_image)
        s->image = utef_file_id_at(r, r->at[F_IMAGE]);
    result = check_held_image(r);
    if (result == FINE && s->has_list)
        result = check_held_list(r);
    if (result == FINE && s->has_data)
        result = check_data(r, is_second_data);
    if (result != FINE)
        return result;
    s->looks = r->options.tree != NULL && r->has_image && s->content != CONTENT_TREE;
    if (s->content == CONTENT_TREE && s->has_image) {
        r->tree = utef_tree_new(&r->options.allocator, &s->image);
        if (r->tree == NULL)
            return NO_MEMORY;
    }
    return FINE;
}

/* Lines */

static utef_result check_problem(utef_reader *U_NONNULL r)
{
    if (r->scanner.stream_lines != 2)
        return utef_refuse(r, "a problem has to stand directly behind the start");
    if (r->stream.content == CONTENT_CHANGES)
        return utef_refuse(r, "a problem kept the list of changes from being finished");
    r->stream.has_problem = 1;
    return FINE;
}

/* A word that is not known here is none of those that these rules name */
static utef_result check_refusal(utef_reader *U_NONNULL r)
{
    const uint32_t error = utef_name_at(r, r->at[F_ERROR], &utef_errors);
    if (utef_text_is(utef_text_at(r, r->at[F_ERROR]), "needs-version3")) /* From before the first version */
        return utef_refuse(r, "the error needs-version3 has another name today");
    if (has(r, F_ERROR) && utef_name_at(r, r->at[F_REASON], &utef_reasons) != REASON_BUILD)
        return utef_refuse(r, "an error stands only with the reason build");
    if (has(r, F_MISSING) && error != ERROR_NO_ROOM && error != ERROR_SIZE_TOO_LARGE)
        return utef_refuse(r, "missing stands only with the errors no-room and size-too-large");
    r->stream.has_refusal = 1;
    return FINE;
}

/* The size of the new image is in the last line only, so the bound waits for it */
static void take_written(utef_reader *U_NONNULL r)
{
    const utef_json *json = &r->scanner.json;
    uint32_t value = utef_json_first(json, r->at[F_WRITTEN]);
    for (; value != 0; value = utef_json_next(json, value)) {
        const utef_range range = utef_range_at(r, value);
        r->stream.has_written = 1;
        if (range.at + range.size > r->stream.written_end)
            r->stream.written_end = range.at + range.size;
    }
}

static utef_result check_outcome(utef_reader *U_NONNULL r, uint32_t kind)
{
    if (has(r, F_LINE) && !r->stream.has_list)
        return utef_refuse(r, "it has the number of a line, but the start names no list");
    switch (kind) {
    case KIND_REFUSAL: return check_refusal(r);
    case KIND_QUESTION:
        if (utef_json_type_of(&r->scanner.json, r->at[F_ALLOWED]) == UTEF_JSON_FALSE)
            r->stream.has_question = 1;
        return look_for_all(r, r->at[F_ITEMS], 1);
    case KIND_LOG:
        if (has(r, F_WRITTEN))
            take_written(r);
        break;
    default: break;
    }
    if (has(r, F_ITEMS))
        return look_for_all(r, r->at[F_ITEMS], 0);
    return look_for(r, r->at[F_ITEM]);
}

utef_result utef_rules_line(utef_reader *U_NONNULL r, uint32_t kind)
{
    const uint32_t value = utef_json_field(&r->scanner.json, 0, "kind");
    const uint32_t content = r->stream.content;
    utef_fields fields;
    utef_result result;
    if (value == 0)
        return utef_refuse(r, "it has no kind");
    if (r->stream.has_problem)
        return utef_refuse(r, "only the end can stand behind a problem");
    fields = utef_fields_of(content, kind);
    if (kind == UTEF_NO_NAME || fields.count == 0)
        return utef_refuse_about(r, "the kind ", utef_text_at(r, value), " can't be in this stream");
    result = utef_check_object(r, 0, fields, r->at, FIELD_COUNT, 1);
    if (result != FINE)
        return result;
    if (kind == KIND_PROBLEM)
        return check_problem(r);
    switch (content) {
    case CONTENT_TREE: return kind == KIND_ITEM ? utef_rules_item(r) : utef_rules_message_of_tree(r);
    case CONTENT_CHANGES: return utef_rules_change(r);
    case CONTENT_OUTCOME: return check_outcome(r, kind);
    case CONTENT_RUN:
        result = utef_rules_run(r, kind);
        break;
    default: break;
    }
    if (result != FINE)
        return result;
    /* Findings and runs have one item in a line. An unknown field of that name doesn't get this far */
    return look_for(r, r->at[F_ITEM]);
}

/* The end */

static utef_result check_end_of_outcome(utef_reader *U_NONNULL r, uint32_t exit)
{
    const utef_stream_state *s = &r->stream;
    const int has_new_image = has(r, F_NEW_IMAGE);
    if (has_new_image && (exit != EXIT_DONE || s->has_plan))
        return utef_refuse(r, "there is a new image only when the work is done and was no plan");
    if (!has_new_image && exit == EXIT_DONE && !s->has_plan)
        return utef_refuse(r, "the work is done, but there is no new image");
    if (exit == EXIT_REFUSED && !s->has_refusal)
        return utef_refuse(r, "the image is refused, but no line says why");
    if (exit == EXIT_OPEN_QUESTIONS && (!s->has_question || s->has_refusal))
        return utef_refuse(r, "with open questions there has to be one, and no refusal");
    if (exit == EXIT_DONE && (s->has_question || s->has_refusal))
        return utef_refuse(r, "the work is done, but there is a refusal or an open question");
    if (s->has_written && !has_new_image)
        return utef_refuse(r, "something was written, but there is no new image");
    if (s->has_written && s->written_end > utef_file_id_at(r, r->at[F_NEW_IMAGE]).size)
        return utef_refuse(r, "something was written behind the end of the new image");
    return FINE;
}

utef_result utef_rules_end(utef_reader *U_NONNULL r)
{
    const utef_stream_state *s = &r->stream;
    uint32_t exit;
    const utef_result result = utef_check_object(r, 0, utef_fields_of(s->content, KIND_END), r->at, FIELD_COUNT, 1);
    if (result != FINE)
        return result;
    exit = utef_name_at(r, r->at[F_EXIT], &utef_exits);
    if (s->content == CONTENT_CHANGES)
        return has(r, F_EXIT) || has(r, F_EXIT_CODE) ? utef_refuse(r, "the list of changes was not finished") : FINE;
    if (s->has_problem && exit == EXIT_DONE)
        return utef_refuse(r, "the work is done, but there was a problem");
    if (!s->has_image && !s->has_problem && s->content != CONTENT_RUN)
        return utef_refuse(r, "the start names no image");
    if (s->content == CONTENT_OUTCOME)
        return check_end_of_outcome(r, exit);
    if (s->content == CONTENT_TREE) {
        if (exit != EXIT_DONE && !s->has_problem)
            return utef_refuse(r, "the tree was not finished, but no line says why");
        return utef_rules_end_of_tree(r);
    }
    return FINE;
}
