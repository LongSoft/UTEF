/* SPDX-License-Identifier: BSD-2-Clause */
#include "json.h"

#include "sort.h"

/* Up to this many fields are compared each with each, as that is quicker than sorting them */
#define FEW_FIELDS 12

static utef_result wrong(utef_json *U_NONNULL json, const utef_input *U_NONNULL in, const char *U_NONNULL why)
{
    json->why = why;
    json->why_at = in->at;
    return REFUSED;
}

/* There is always room, as no escape is shorter than what it stands for */
static void put(utef_json *U_NONNULL json, unsigned byte)
{
    json->text[json->text_size++] = (uint8_t)byte;
}

static void put_character(utef_json *U_NONNULL json, uint32_t character)
{
    if (character < 0x80) {
        put(json, character);
        return;
    }
    if (character < 0x800) {
        put(json, 0xc0 | character >> 6);
    } else {
        if (character < 0x10000) {
            put(json, 0xe0 | character >> 12);
        } else {
            put(json, 0xf0 | character >> 18);
            put(json, 0x80 | (character >> 12 & 0x3f));
        }
        put(json, 0x80 | (character >> 6 & 0x3f));
    }
    put(json, 0x80 | (character & 0x3f));
}

/* Four hex digits, or -1 */
static int32_t read_unit(utef_input *U_NONNULL in)
{
    int32_t unit = 0;
    int i;
    for (i = 0; i < 4; i++) {
        const int c = utef_next(in);
        const int digit = utef_is_digit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                          c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0)
            return -1;
        unit = unit * 16 + digit;
    }
    return unit;
}

/* What stands behind a backslash */
static utef_result read_escape(utef_json *U_NONNULL json, utef_input *U_NONNULL in)
{
    int32_t unit, second;
    switch (utef_next(in)) {
    case '"': put(json, '"'); return FINE;
    case '\\': put(json, '\\'); return FINE;
    case '/': put(json, '/'); return FINE;
    case 'b': put(json, '\b'); return FINE;
    case 'f': put(json, '\f'); return FINE;
    case 'n': put(json, '\n'); return FINE;
    case 'r': put(json, '\r'); return FINE;
    case 't': put(json, '\t'); return FINE;
    case 'u': break;
    default: return wrong(json, in, "an escape that JSON doesn't have");
    }
    unit = read_unit(in);
    if (unit < 0)
        return wrong(json, in, "an escape without four hex digits");
    if (unit < 0xd800 || unit > 0xdfff) {
        put_character(json, (uint32_t)unit);
        return FINE;
    }
    second = unit < 0xdc00 && utef_skip(in, '\\') && utef_skip(in, 'u') ? read_unit(in) : -1;
    if (second < 0xdc00 || second > 0xdfff)
        return wrong(json, in, "an escape of half a character");
    put_character(json, 0x10000 + ((uint32_t)(unit - 0xd800) << 10) + (uint32_t)(second - 0xdc00));
    return FINE;
}

/* The bytes behind the first one of a character outside of ASCII. The second one has the bounds that keep out
   characters written too long, halves of characters, and what is above U+10FFFF */
static utef_result read_utf8(utef_json *U_NONNULL json, utef_input *U_NONNULL in, int lead)
{
    const int more = lead >= 0xf0 ? 3 : lead >= 0xe0 ? 2 : 1;
    int low = lead == 0xe0 ? 0xa0 : lead == 0xf0 ? 0x90 : 0x80;
    int high = lead == 0xed ? 0x9f : lead == 0xf4 ? 0x8f : 0xbf;
    int i;
    if (lead < 0xc2 || lead > 0xf4)
        return wrong(json, in, "bytes that are no UTF-8");
    put(json, (unsigned)lead);
    for (i = 0; i < more; i++) {
        const int c = utef_next(in);
        if (c < low || c > high)
            return wrong(json, in, "bytes that are no UTF-8");
        put(json, (unsigned)c);
        low = 0x80;
        high = 0xbf;
    }
    return FINE;
}

static utef_result read_text(utef_json *U_NONNULL json, utef_input *U_NONNULL in, uint32_t *U_NONNULL at,
                             uint32_t *U_NONNULL size)
{
    *at = json->text_size;
    if (!utef_skip(in, '"'))
        return wrong(json, in, "no quotes where a name has to be");
    for (;;) {
        const int c = utef_next(in);
        utef_result result = FINE;
        if (c == '"')
            break;
        if (c < 0)
            return wrong(json, in, "a text without its end");
        if (c < 0x20)
            return wrong(json, in, "a control character in a text");
        if (c == '\\')
            result = read_escape(json, in);
        else if (c >= 0x80)
            result = read_utf8(json, in, c);
        else
            put(json, (unsigned)c);
        if (result != FINE)
            return result;
    }
    *size = json->text_size - *at;
    return FINE;
}

static utef_result read_number(utef_json *U_NONNULL json, utef_input *U_NONNULL in, uint64_t *U_NONNULL number)
{
    uint64_t value = 0;
    if (utef_skip(in, '0')) {
        if (utef_is_digit(utef_peek(in)))
            return wrong(json, in, "a number with a zero in front");
    } else {
        while (utef_is_digit(utef_peek(in))) {
            value = value * 10 + (uint64_t)(utef_next(in) - '0');
            if (value > MOST_NUMBER)
                return wrong(json, in, "a number above 2^53 - 1");
        }
    }
    if (utef_peek(in) == '.' || utef_peek(in) == 'e' || utef_peek(in) == 'E')
        return wrong(json, in, "a number with a fraction or an exponent");
    *number = value;
    return FINE;
}

static utef_text name_of(const utef_json *U_NONNULL json, uint32_t value)
{
    utef_text name = {NULL, 0};
    const uint32_t at = json->values[value].name, size = json->values[value].name_size;
    if (size != 0) {
        name.bytes = json->text + at;
        name.size = size;
    }
    return name;
}

static int compare_names(const void *U_NONNULL context, uint32_t first, uint32_t second)
{
    const utef_json *json = (const utef_json *)context;
    return utef_text_order(name_of(json, first), name_of(json, second));
}

/* Refuses an object with two fields of one name */
static utef_result check_names(utef_json *U_NONNULL json, const utef_allocator *U_NONNULL allocator,
                               const utef_input *U_NONNULL in, uint32_t object)
{
    const uint32_t count = json->values[object].is.list.count;
    uint32_t value = json->values[object].is.list.first, other, i;
    if (count <= FEW_FIELDS) {
        for (; value != 0; value = json->values[value].next)
            for (other = json->values[value].next; other != 0; other = json->values[other].next)
                if (compare_names(json, value, other) == 0)
                    return wrong(json, in, "a field that is there twice");
        return FINE;
    }
    if (json->order_room / 2 < count) {
        const utef_block block = utef_memory_grow(allocator, json->order, json->order_room * sizeof *json->order,
                                                  (size_t)count * 2, sizeof *json->order);
        const size_t room = block.size / sizeof *json->order;
        if (block.size == 0)
            return NO_MEMORY;
        json->order = (uint32_t *)block.bytes;
        json->order_room = room;
    }
    {
        uint32_t *order = json->order;
        for (i = 0; i < count; i++, value = json->values[value].next)
            order[i] = value;
        utef_sort(order, json->order_room, count, compare_names, json);
        for (i = 1; i < count; i++)
            if (compare_names(json, order[i - 1], order[i]) == 0)
                return wrong(json, in, "a field that is there twice");
    }
    return FINE;
}

/* Room for one more value, and for the text of the whole line */
static utef_result make_room(utef_json *U_NONNULL json, const utef_allocator *U_NONNULL allocator, size_t line_size)
{
    if (json->value_count == json->value_room) {
        const utef_block block = utef_memory_grow(allocator, json->values, json->value_room * sizeof *json->values,
                                                  (size_t)json->value_count + 1, sizeof *json->values);
        const size_t room = block.size / sizeof *json->values;
        if (block.size == 0)
            return NO_MEMORY;
        json->values = (utef_value *)block.bytes;
        json->value_room = room;
    }
    if (json->text_room < line_size) {
        const utef_block block = utef_memory_grow(allocator, json->text, json->text_room, line_size, 1);
        if (block.size == 0)
            return NO_MEMORY;
        json->text = (uint8_t *)block.bytes;
        json->text_room = block.size;
    }
    return FINE;
}

static void skip_blanks(utef_input *U_NONNULL in)
{
    while (utef_peek(in) == ' ' || utef_peek(in) == '\t')
        utef_next(in);
}

/* Reads what a value begins with: all of it, or the bracket of an object or a list */
static utef_result read_value(utef_json *U_NONNULL json, utef_input *U_NONNULL in, utef_value *U_NONNULL value)
{
    const int c = utef_peek(in);
    if (c == '{' || c == '[') {
        utef_next(in);
        value->type = c == '{' ? UTEF_JSON_OBJECT : UTEF_JSON_LIST;
        value->is.list.first = 0;
        value->is.list.count = 0;
        return FINE;
    }
    if (c == '"') {
        value->type = UTEF_JSON_TEXT;
        return read_text(json, in, &value->is.text.at, &value->is.text.size);
    }
    if (utef_is_digit(c)) {
        value->type = UTEF_JSON_NUMBER;
        return read_number(json, in, &value->is.number);
    }
    if (utef_skip_word(in, "true"))
        value->type = UTEF_JSON_TRUE;
    else if (utef_skip_word(in, "false"))
        value->type = UTEF_JSON_FALSE;
    else if (utef_skip_word(in, "null"))
        value->type = UTEF_JSON_NULL;
    else if (c == '-' || c == '+')
        return wrong(json, in, "a number with a sign");
    else
        return wrong(json, in, "no value where one has to be");
    return FINE;
}

/* Puts a value behind the last one of its object or list */
static uint32_t add_value(utef_json *U_NONNULL json, const utef_value *U_NONNULL value, uint32_t container,
                          uint32_t last)
{
    const uint32_t added = json->value_count++;
    json->values[added] = *value;
    if (added == 0)
        return added;
    if (last == 0)
        json->values[container].is.list.first = added;
    else
        json->values[last].next = added;
    json->values[container].is.list.count++;
    return added;
}

utef_result utef_json_read(utef_json *U_NONNULL json, const utef_allocator *U_NONNULL allocator, utef_text line)
{
    struct {
        uint32_t container;
        uint32_t last;
    } open[MOST_DEPTH]; /* The objects and lists around the next value */
    utef_input in = utef_input_of(line);
    uint32_t depth = 0;
    json->value_count = 0;
    json->text_size = 0;
    if (utef_peek(&in) != '{')
        return wrong(json, &in, "no object");
    for (;;) {
        /* A value, with its name if it is in an object */
        utef_value value;
        utef_result result = make_room(json, allocator, line.size);
        uint32_t added;
        int is_closed = 0;
        memset(&value, 0, sizeof value);
        if (result != FINE)
            return result;
        if (depth != 0) {
            skip_blanks(&in);
            if (json->values[open[depth - 1].container].type == UTEF_JSON_OBJECT) {
                result = read_text(json, &in, &value.name, &value.name_size);
                if (result != FINE)
                    return result;
                skip_blanks(&in);
                if (!utef_skip(&in, ':'))
                    return wrong(json, &in, "no colon behind a name");
                skip_blanks(&in);
            }
        }
        result = read_value(json, &in, &value);
        if (result != FINE)
            return result;
        added = add_value(json, &value, depth == 0 ? 0 : open[depth - 1].container,
                          depth == 0 ? 0 : open[depth - 1].last);
        if (depth != 0)
            open[depth - 1].last = added;
        if (value.type == UTEF_JSON_OBJECT || value.type == UTEF_JSON_LIST) {
            if (depth == MOST_DEPTH)
                return wrong(json, &in, "objects and lists nested more than 64 deep");
            open[depth].container = added;
            open[depth].last = 0;
            depth++;
            skip_blanks(&in);
            is_closed = utef_skip(&in, value.type == UTEF_JSON_OBJECT ? '}' : ']');
            if (!is_closed)
                continue;
            depth--;
        }
        /* What ends behind it */
        while (depth != 0) {
            const uint32_t container = open[depth - 1].container;
            const int is_object = json->values[container].type == UTEF_JSON_OBJECT;
            skip_blanks(&in);
            if (utef_skip(&in, ','))
                break;
            if (!utef_skip(&in, is_object ? '}' : ']'))
                return wrong(json, &in, "no comma or bracket behind a value");
            result = is_object ? check_names(json, allocator, &in, container) : FINE;
            if (result != FINE)
                return result;
            depth--;
        }
        if (depth == 0)
            return utef_left(&in) == 0 ? FINE : wrong(json, &in, "something behind the object");
    }
}

void utef_json_free(utef_json *U_NONNULL json, const utef_allocator *U_NONNULL allocator)
{
    utef_memory_free(allocator, json->values);
    utef_memory_free(allocator, json->text);
    utef_memory_free(allocator, json->order);
}

/* A number from outside may name no value. The object of the line stands in for it, which is no list, text or number */
static const utef_value *U_NONNULL value_with(const utef_json *U_NONNULL json, uint32_t value)
{
    return &json->values[value < json->value_count ? value : 0];
}

utef_json_type utef_json_type_of(const utef_json *U_NONNULL json, uint32_t value)
{
    return (utef_json_type)value_with(json, value)->type;
}

uint32_t utef_json_first(const utef_json *U_NONNULL json, uint32_t object_or_list)
{
    const utef_value *value = value_with(json, object_or_list);
    return value->type == UTEF_JSON_OBJECT || value->type == UTEF_JSON_LIST ? value->is.list.first : 0;
}

uint32_t utef_json_count(const utef_json *U_NONNULL json, uint32_t object_or_list)
{
    const utef_value *value = value_with(json, object_or_list);
    return value->type == UTEF_JSON_OBJECT || value->type == UTEF_JSON_LIST ? value->is.list.count : 0;
}

uint32_t utef_json_next(const utef_json *U_NONNULL json, uint32_t value)
{
    return value_with(json, value)->next;
}

uint64_t utef_json_number(const utef_json *U_NONNULL json, uint32_t value)
{
    const utef_value *found = value_with(json, value);
    return found->type == UTEF_JSON_NUMBER ? found->is.number : 0;
}

utef_text utef_json_text(const utef_json *U_NONNULL json, uint32_t value)
{
    const utef_value *found = value_with(json, value);
    utef_text text = {NULL, 0};
    if (found->type == UTEF_JSON_TEXT && found->is.text.size != 0) {
        const uint32_t at = found->is.text.at, size = found->is.text.size;
        text.bytes = json->text + at;
        text.size = size;
    }
    return text;
}

utef_text utef_json_name(const utef_json *U_NONNULL json, uint32_t value)
{
    return name_of(json, value < json->value_count ? value : 0);
}

uint32_t utef_json_field(const utef_json *U_NONNULL json, uint32_t object, const char *U_NONNULL name)
{
    uint32_t value;
    if (utef_json_type_of(json, object) != UTEF_JSON_OBJECT)
        return 0;
    for (value = utef_json_first(json, object); value != 0; value = utef_json_next(json, value))
        if (utef_text_is(utef_json_name(json, value), name))
            return value;
    return 0;
}
