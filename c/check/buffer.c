/* SPDX-License-Identifier: BSD-2-Clause */
#include "buffer.h"

#include <stdlib.h>
#include <string.h>

/* Room for this many more bytes. Returns 0 if there is none */
static int make_room(buffer *U_NONNULL to, size_t more)
{
    size_t room = to->room < 128 ? 128 : to->room;
    uint8_t *bytes;
    if (to->is_lost)
        return 0;
    if (more <= to->room - to->size)
        return 1;
    if (more > MOST_BUFFER_BYTES - to->size) {
        to->is_lost = 1;
        return 0;
    }
    while (room - to->size < more)
        room *= 2;
    bytes = (uint8_t *)realloc(to->bytes, room);
    if (bytes == NULL) {
        to->is_lost = 1;
        return 0;
    }
    to->bytes = bytes;
    to->room = room;
    return 1;
}

void buffer_add(buffer *U_NONNULL to, utef_text text)
{
    uint8_t *bytes;
    if (text.size == 0 || !make_room(to, text.size))
        return;
    bytes = to->bytes;
    memcpy(bytes + to->size, text.bytes, text.size);
    to->size += text.size;
}

void buffer_add_words(buffer *U_NONNULL to, const char *U_NONNULL words)
{
    for (; *words != 0 && make_room(to, 1); words++)
        to->bytes[to->size++] = (uint8_t)*words;
}

void buffer_add_number(buffer *U_NONNULL to, uint64_t number)
{
    uint8_t digits[20];
    size_t count = 0;
    do {
        digits[count++] = (uint8_t)('0' + number % 10);
        number /= 10;
    } while (number != 0);
    for (; count != 0 && make_room(to, 1); count--)
        to->bytes[to->size++] = digits[count - 1];
}

utef_text buffer_text(const buffer *U_NONNULL from)
{
    utef_text text = {NULL, 0};
    if (from->size != 0) {
        text.bytes = from->bytes;
        text.size = from->size;
    }
    return text;
}

void buffer_free(buffer *U_NONNULL to)
{
    free(to->bytes);
    memset(to, 0, sizeof *to);
}
