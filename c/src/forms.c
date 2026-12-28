/* SPDX-License-Identifier: BSD-2-Clause */
#include "forms.h"

#include "json.h"
#include "names.h"

uint32_t utef_names_find(const utef_names *U_NONNULL names, utef_text name)
{
    size_t low = 0, high = names->count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        const int order = utef_text_compare(name, names->names[middle]);
        if (order == 0)
            return (uint32_t)middle;
        if (order < 0)
            high = middle;
        else
            low = middle + 1;
    }
    return UTEF_NO_NAME;
}

/* The text is UTF-8, as the parser has checked it, so each character has one byte that is not a later one */
int utef_is_text(utef_text text)
{
    utef_input in = utef_input_of(text);
    size_t characters = 0;
    int c;
    if (text.size <= MOST_CHARACTERS)
        return text.size != 0;
    while ((c = utef_next(&in)) >= 0)
        characters += (c & 0xc0) != 0x80;
    return characters <= MOST_CHARACTERS;
}

/* Words of letters and digits with a hyphen between them */
static int is_name(utef_text text, int has_capitals)
{
    utef_input in = utef_input_of(text);
    int c, before = '-';
    while ((c = utef_next(&in)) >= 0) {
        if (c == '-' ? before == '-' : !utef_is_small(c) && !utef_is_digit(c) && !(has_capitals && utef_is_capital(c)))
            return 0;
        before = c;
    }
    return before != '-';
}

int utef_is_fixed_name(utef_text text)
{
    return is_name(text, 0);
}

int utef_is_code(utef_text text)
{
    return is_name(text, 1);
}

/* The value of a hex digit with letters from this one on, or -1 */
static int digit_of(int c, int letter)
{
    return utef_is_digit(c) ? c - '0' : c >= letter && c < letter + 6 ? c - letter + 10 : -1;
}

int utef_is_hex(utef_text text, int has_dots)
{
    utef_input in = utef_input_of(text);
    int c;
    while ((c = utef_next(&in)) >= 0)
        if (digit_of(c, 'a') < 0 && !(has_dots && c == '.'))
            return 0;
    return text.size % 2 == 0;
}

/* The next two digits as a byte, or -1 */
static int read_byte(utef_input *U_NONNULL in, int letter)
{
    const int high = digit_of(utef_next(in), letter), low = digit_of(utef_next(in), letter);
    return high < 0 || low < 0 ? -1 : high * 16 + low;
}

int utef_read_guid(utef_text text, uint8_t *U_COUNTED_BY(UTEF_GUID_SIZE) U_NONNULL guid)
{
    utef_input in = utef_input_of(text);
    size_t i;
    for (i = 0; i < UTEF_GUID_SIZE; i++) {
        int byte;
        if ((i == 4 || i == 6 || i == 8 || i == 10) && !utef_skip(&in, '-'))
            return 0;
        byte = read_byte(&in, 'A');
        if (byte < 0)
            return 0;
        guid[i] = (uint8_t)byte;
    }
    return utef_left(&in) == 0;
}

int utef_read_sha256(utef_text text, uint8_t *U_COUNTED_BY(UTEF_SHA256_SIZE) U_NONNULL hash)
{
    utef_input in = utef_input_of(text);
    size_t i;
    for (i = 0; i < UTEF_SHA256_SIZE; i++) {
        const int byte = read_byte(&in, 'a');
        if (byte < 0)
            return 0;
        hash[i] = (uint8_t)byte;
    }
    return utef_left(&in) == 0;
}

int utef_read_address(utef_text text, uint64_t *U_NONNULL address)
{
    utef_input in = utef_input_of(text);
    uint64_t value = 0;
    size_t digits;
    if (!utef_skip_word(&in, "0x"))
        return 0;
    digits = utef_left(&in);
    if (digits == 0 || digits > 16 || (digits > 1 && utef_peek(&in) == '0'))
        return 0;
    while (utef_left(&in) != 0) {
        const int digit = digit_of(utef_next(&in), 'a');
        if (digit < 0)
            return 0;
        value = value << 4 | (uint64_t)digit;
    }
    *address = value;
    return 1;
}

/* A number without zeros in front, of at most 2^53 - 1 */
static int read_decimal(utef_input *U_NONNULL in, uint64_t *U_NONNULL number)
{
    uint64_t value = 0;
    if (!utef_is_digit(utef_peek(in)))
        return 0;
    if (utef_skip(in, '0')) {
        *number = 0;
        return !utef_is_digit(utef_peek(in));
    }
    while (utef_is_digit(utef_peek(in))) {
        value = value * 10 + (uint64_t)(utef_next(in) - '0');
        if (value > MOST_NUMBER)
            return 0;
    }
    *number = value;
    return 1;
}

int utef_read_which(utef_text text, utef_which *U_NONNULL which)
{
    utef_input in = utef_input_of(text);
    memset(which, 0, sizeof *which);
    if (utef_text_is(text, "all")) {
        which->is_all = 1;
        return 1;
    }
    return read_decimal(&in, &which->number) && utef_skip(&in, '/') && read_decimal(&in, &which->count) &&
           utef_left(&in) == 0 && which->number >= 1 && which->number <= which->count;
}

int utef_read_path(utef_text text, utef_path *U_NONNULL path)
{
    utef_input in = utef_input_of(text);
    path->count = 0;
    do {
        if (path->count == MOST_ROWS || !read_decimal(&in, &path->rows[path->count]))
            return 0;
        path->count++;
    } while (utef_skip(&in, '.'));
    return utef_left(&in) == 0;
}

/* Whether the next bytes are this word, with letters of ASCII in any case. Goes behind it then */
static int skip_word_in_any_case(utef_input *U_NONNULL in, const char *U_NONNULL word)
{
    utef_input ahead = *in;
    for (; *word != 0; word++) {
        const int c = utef_next(&ahead);
        if ((utef_is_small(c) ? c - 'a' + 'A' : c) != *word)
            return 0;
    }
    *in = ahead;
    return 1;
}

/* Windows opens a device for these names, whatever stands behind a dot or a space after them */
static int is_device(utef_text segment)
{
    utef_input in = utef_input_of(segment);
    utef_input stem = utef_input_of(utef_take(&in, utef_distance(&in, '.')));
    if (skip_word_in_any_case(&stem, "COM") || skip_word_in_any_case(&stem, "LPT")) {
        /* The digits written high, 1 to 3, count too. They are U+00B9, U+00B2 and U+00B3 */
        const int c = utef_next(&stem);
        if (c == 0xc2) {
            const int second = utef_next(&stem);
            if (second != 0xb9 && second != 0xb2 && second != 0xb3)
                return 0;
        } else if (c < '1' || c > '9') {
            return 0;
        }
    } else if (!skip_word_in_any_case(&stem, "NUL") && !skip_word_in_any_case(&stem, "CONIN$") &&
               !skip_word_in_any_case(&stem, "CONOUT$") && !skip_word_in_any_case(&stem, "CON") &&
               !skip_word_in_any_case(&stem, "PRN") && !skip_word_in_any_case(&stem, "AUX") &&
               !skip_word_in_any_case(&stem, "CLOCK$")) {
        return 0;
    }
    while (utef_skip(&stem, ' ')) {
    }
    return utef_left(&stem) == 0;
}

static utef_name_fault check_segment(utef_text segment)
{
    utef_input in = utef_input_of(segment);
    int c, last = '.';
    if (segment.size > MOST_SEGMENT_BYTES)
        return NAME_TOO_LONG;
    while ((c = utef_next(&in)) >= 0) {
        /* The controls from U+0080 to U+009F are the two bytes C2 80 to C2 9F */
        if (c < 0x20 || c == 0x7f || c == '\\' || c == ':' || (last == 0xc2 && c < 0xa0))
            return NAME_CHARACTER;
        last = c;
    }
    if (last == '.' || last == ' ') /* This takes the empty one, one dot and two dots too */
        return NAME_SEGMENT;
    return is_device(segment) ? NAME_DEVICE : NAME_FINE;
}

utef_name_fault utef_check_file_name(utef_text name)
{
    utef_input in = utef_input_of(name);
    if (name.size > MOST_NAME_BYTES)
        return NAME_TOO_LONG;
    for (;;) {
        const utef_name_fault fault = check_segment(utef_take(&in, utef_distance(&in, '/')));
        if (fault != NAME_FINE)
            return fault;
        if (!utef_skip(&in, '/'))
            return NAME_FINE;
    }
}
