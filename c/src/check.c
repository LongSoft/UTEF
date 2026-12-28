/* SPDX-License-Identifier: BSD-2-Clause */
/* Checks the form of each field of a line, and keeps the reason if one is wrong */
#include "reader.h"

/* The reasons */

static void say_byte(utef_reader *U_NONNULL r, int byte)
{
    if (r->stream.why_size < WHY_SIZE)
        r->stream.why[r->stream.why_size++] = (uint8_t)byte;
}

void utef_say(utef_reader *U_NONNULL r, const char *U_NULLABLE words)
{
    for (; words != NULL && *words != 0; words++)
        say_byte(r, *words);
}

void utef_say_number(utef_reader *U_NONNULL r, uint64_t number)
{
    uint8_t digits[20];
    size_t count = 0;
    do {
        digits[count++] = (uint8_t)('0' + number % 10);
        number /= 10;
    } while (number != 0);
    while (count != 0)
        say_byte(r, digits[--count]);
}

/* A stranger's text gets no control characters, no bytes outside of ASCII and only little room in a reason */
static void say_text(utef_reader *U_NONNULL r, utef_text text)
{
    utef_input in = utef_input_of(text);
    int i, c;
    say_byte(r, '"');
    for (i = 0; i < 40 && (c = utef_next(&in)) >= 0; i++)
        say_byte(r, c < 0x20 || c > 0x7e ? '?' : c);
    say_byte(r, '"');
    if (utef_left(&in) != 0)
        utef_say(r, "...");
}

static void say_line(utef_reader *U_NONNULL r)
{
    r->stream.why_size = 0;
    utef_say(r, "line ");
    utef_say_number(r, r->scanner.stream_lines);
    utef_say(r, ": ");
}

utef_result utef_refuse(utef_reader *U_NONNULL r, const char *U_NONNULL why)
{
    say_line(r);
    utef_say(r, why);
    return REFUSED;
}

utef_result utef_refuse_about(utef_reader *U_NONNULL r, const char *U_NONNULL before, utef_text about,
                              const char *U_NONNULL behind)
{
    say_line(r);
    utef_say(r, before);
    say_text(r, about);
    utef_say(r, behind);
    return REFUSED;
}

/* Values with a known form */

utef_text utef_text_at(const utef_reader *U_NONNULL r, uint32_t value)
{
    return utef_json_text(&r->scanner.json, value);
}

uint64_t utef_number_at(const utef_reader *U_NONNULL r, uint32_t value)
{
    return utef_json_number(&r->scanner.json, value);
}

uint32_t utef_name_at(const utef_reader *U_NONNULL r, uint32_t value, const utef_names *U_NONNULL names)
{
    return value == 0 ? UTEF_NO_NAME : utef_names_find(names, utef_text_at(r, value));
}

utef_range utef_range_at(const utef_reader *U_NONNULL r, uint32_t value)
{
    const utef_json *json = &r->scanner.json;
    utef_range range;
    range.at = utef_json_number(json, utef_json_field(json, value, "at"));
    range.size = utef_json_number(json, utef_json_field(json, value, "size"));
    return range;
}

utef_file_id utef_file_id_at(const utef_reader *U_NONNULL r, uint32_t value)
{
    const utef_json *json = &r->scanner.json;
    utef_file_id id;
    memset(&id, 0, sizeof id);
    utef_read_sha256(utef_json_text(json, utef_json_field(json, value, "sha256")), id.sha256);
    id.size = utef_json_number(json, utef_json_field(json, value, "size"));
    return id;
}

void utef_pointer_at(const utef_reader *U_NONNULL r, uint32_t value, utef_pointer *U_NONNULL pointer)
{
    const utef_json *json = &r->scanner.json;
    const uint32_t guid = utef_json_field(json, value, "guid");
    uint32_t range = utef_json_first(json, utef_json_field(json, value, "place"));
    memset(pointer, 0, sizeof *pointer);
    for (; range != 0 && pointer->range_count < UTEF_MOST_RANGES; range = utef_json_next(json, range))
        pointer->place[pointer->range_count++] = utef_range_at(r, range);
    pointer->type = utef_name_at(r, utef_json_field(json, value, "type"), &utef_types);
    pointer->has_guid = guid != 0 && utef_read_guid(utef_json_text(json, guid), pointer->guid);
}

/* Forms */

static utef_result check_form(utef_reader *U_NONNULL r, uint32_t value, const utef_field *U_NONNULL field);

/* Of a list with this many values at least and at most, which all have one form */
static utef_result check_list(utef_reader *U_NONNULL r, uint32_t list, utef_form form, uint32_t most,
                              const utef_field *U_NONNULL field)
{
    const utef_json *json = &r->scanner.json;
    utef_field one = *field;
    uint32_t value;
    if (utef_json_type_of(json, list) != UTEF_JSON_LIST || utef_json_count(json, list) == 0)
        return utef_refuse_about(r, "the field ", utef_json_name(json, list), " is no list with something in it");
    if (utef_json_count(json, list) > most)
        return utef_refuse_about(r, "the list ", utef_json_name(json, list), " is too long");
    one.form = (uint8_t)form;
    for (value = utef_json_first(json, list); value != 0; value = utef_json_next(json, value)) {
        const utef_result result = check_form(r, value, &one);
        if (result != FINE)
            return result;
    }
    return FINE;
}

/* The first range of a place has to lie in the image. Of the others nobody knows how large their spaces are, as the
   line can be about data that this reader hasn't unpacked */
static utef_result check_first_range(utef_reader *U_NONNULL r, uint32_t place)
{
    const utef_range range = utef_range_at(r, utef_json_first(&r->scanner.json, place));
    if (!r->stream.has_image)
        return utef_refuse(r, "it points to an item, but the start names no image");
    if (range.at + range.size > r->stream.image.size)
        return utef_refuse(r, "a place reaches behind the end of the image");
    if (r->options.tree != NULL && !r->has_image && r->stream.content != CONTENT_TREE &&
        r->stream.content != CONTENT_CHANGES)
        return utef_refuse(r, "its items can't be looked for without the image that it is about");
    return FINE;
}

/* An object in a line, whatever is special about it */
static utef_result check_inside(utef_reader *U_NONNULL r, uint32_t value, utef_form form)
{
    uint32_t at[MOST_OBJECT_FIELDS];
    const utef_result result = utef_check_object(r, value, utef_fields_of_object(form), at, MOST_OBJECT_FIELDS, 0);
    if (result != FINE)
        return result;
    if (form == FORM_POINTER)
        return check_first_range(r, at[POINTER_PLACE]);
    if (form == FORM_TARGET) {
        if (at[TARGET_PLACE] != 0 && check_first_range(r, at[TARGET_PLACE]) != FINE)
            return REFUSED;
        return utef_check_target(r, at);
    }
    if (form == FORM_THING && at[THING_ITEM] == 0 && at[THING_TEXT] == 0)
        return utef_refuse(r, "an object has neither an item nor a text");
    return FINE;
}

static utef_result check_file_name(utef_reader *U_NONNULL r, utef_text name)
{
    switch (utef_check_file_name(name)) {
    case NAME_TOO_LONG: return utef_refuse(r, "the name of a file is too long");
    case NAME_CHARACTER: return utef_refuse_about(r, "the file name ", name, " has a character that is not allowed");
    case NAME_SEGMENT: return utef_refuse_about(r, "the file name ", name, " has a part that is not allowed");
    case NAME_DEVICE: return utef_refuse_about(r, "the file name ", name, " is that of a device");
    case NAME_FINE: break;
    }
    if (!r->options.has_folder)
        return utef_refuse(r, "it names a file, but the stream lies in no folder");
    return FINE;
}

static int is_number_of(uint64_t number, utef_form form)
{
    switch (form) {
    case FORM_FROM_ONE: return number >= 1;
    case FORM_BYTE: return number <= 255;
    case FORM_TWO_BYTES: return number <= 65535;
    case FORM_FILE_SIZE: return number <= MOST_FILE_BYTES;
    default: return 1;
    }
}

static int is_text_of(utef_text text, const utef_field *U_NONNULL field)
{
    uint8_t bytes[UTEF_SHA256_SIZE];
    uint64_t number;
    utef_which which;
    utef_path path;
    switch (field->form) {
    case FORM_NAME: return utef_is_fixed_name(text);
    case FORM_CODE: return utef_is_code(text);
    case FORM_ADDRESS: return utef_read_address(text, &number);
    case FORM_GUID: return utef_read_guid(text, bytes);
    case FORM_SHA256: return utef_read_sha256(text, bytes);
    case FORM_BYTES: return text.size != 0 && utef_is_hex(text, 0);
    case FORM_BYTES_OR_NONE: return utef_is_hex(text, 0);
    case FORM_DIGITS: return text.size != 0 && utef_is_hex(text, 1);
    case FORM_PATH: return utef_read_path(text, &path);
    case FORM_WHICH: return utef_read_which(text, &which);
    default: return utef_is_text(text);
    }
}

static utef_result check_form(utef_reader *U_NONNULL r, uint32_t value, const utef_field *U_NONNULL field)
{
    const utef_json *json = &r->scanner.json;
    const utef_json_type type = utef_json_type_of(json, value);
    const utef_form form = (utef_form)field->form;
    int is_right = 0;
    switch (form) {
    case FORM_PLACE: return check_list(r, value, FORM_RANGE, UTEF_MOST_RANGES, field);
    case FORM_IMAGE_RANGES: return check_list(r, value, FORM_RANGE, 2, field);
    case FORM_RANGES: return check_list(r, value, FORM_RANGE, UINT32_MAX, field);
    case FORM_POINTERS: return check_list(r, value, FORM_POINTER, UINT32_MAX, field);
    case FORM_THINGS: return check_list(r, value, FORM_THING, UINT32_MAX, field);
    case FORM_PATCHES: return utef_check_patches(r, value);
    case FORM_RANGE:
    case FORM_FILE_ID:
    case FORM_LIST:
    case FORM_COVERAGE:
    case FORM_POINTER:
    case FORM_THING:
    case FORM_TARGET: return check_inside(r, value, form);
    case FORM_OLD: return utef_refuse_about(r, "the field ", utef_json_name(json, value), " has another name today");
    case FORM_NUMBER:
    case FORM_FROM_ONE:
    case FORM_BYTE:
    case FORM_TWO_BYTES:
    case FORM_FILE_SIZE:
        is_right = type == UTEF_JSON_NUMBER && is_number_of(utef_json_number(json, value), form);
        break;
    case FORM_BOOLEAN: is_right = type == UTEF_JSON_TRUE || type == UTEF_JSON_FALSE; break;
    case FORM_TRUE: is_right = type == UTEF_JSON_TRUE; break;
    case FORM_ONE_OF:
        if (type == UTEF_JSON_TEXT && field->names != NULL) {
            const utef_names *names = field->names;
            if (utef_names_find(names, utef_json_text(json, value)) != UTEF_NO_NAME)
                return FINE;
            return utef_refuse_about(r, "the name ", utef_json_text(json, value), " is not known here");
        }
        break;
    case FORM_FILE_NAME:
        if (type == UTEF_JSON_TEXT && utef_is_text(utef_json_text(json, value)))
            return check_file_name(r, utef_json_text(json, value));
        break;
    default: is_right = type == UTEF_JSON_TEXT && is_text_of(utef_json_text(json, value), field);
    }
    if (is_right)
        return FINE;
    return utef_refuse_about(r, "the field ", utef_json_name(json, value), " has another form");
}

static int is_own(utef_text name)
{
    utef_input in = utef_input_of(name);
    return utef_skip_word(&in, "x-");
}

utef_result utef_check_object(utef_reader *U_NONNULL r, uint32_t object, utef_fields fields,
                              uint32_t *U_COUNTED_BY(count) U_NONNULL at, size_t count, int is_line)
{
    const utef_json *json = &r->scanner.json;
    uint32_t value;
    size_t i;
    memset(at, 0, count * sizeof *at);
    if (utef_json_type_of(json, object) != UTEF_JSON_OBJECT)
        return utef_refuse_about(r, "the field ", utef_json_name(json, object), " has another form");
    for (value = utef_json_first(json, object); value != 0; value = utef_json_next(json, value)) {
        const utef_text name = utef_json_name(json, value);
        for (i = 0; i < fields.count; i++)
            if (utef_text_is(name, fields.fields[i].name))
                break;
        if (i < fields.count) {
            const utef_result result = check_form(r, value, &fields.fields[i]);
            if (result != FINE)
                return result;
            at[fields.fields[i].number] = value;
        } else if (!is_own(name)) {
            if (r->stream.is_strict)
                return utef_refuse_about(r, "the field ", name, " is not known here");
            if (is_line && utef_is_structural(name))
                return utef_refuse_about(r, "the field ", name, " can't be in such a line");
        }
    }
    for (i = 0; i < fields.count; i++)
        if (fields.fields[i].is_needed && at[fields.fields[i].number] == 0) {
            say_line(r);
            utef_say(r, "the field ");
            utef_say(r, fields.fields[i].name);
            utef_say(r, " is missing");
            return REFUSED;
        }
    return FINE;
}
