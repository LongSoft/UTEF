/* SPDX-License-Identifier: BSD-2-Clause */
/* The only place that reads bytes of the input, or of text out of it. Each read is checked against the size */
#ifndef UTEF_INPUT_H
#define UTEF_INPUT_H

#include <string.h>

#include "../utef.h"

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wnullability-extension"
#endif

typedef struct utef_input {
    const uint8_t *U_COUNTED_BY(size) U_NULLABLE bytes;
    size_t size;
    size_t at;
} utef_input;

static inline utef_input utef_input_of(utef_text text)
{
    utef_input in;
    in.bytes = text.bytes;
    in.size = text.size;
    in.at = 0;
    return in;
}

static inline size_t utef_left(const utef_input *U_NONNULL in)
{
    return in->size - in->at;
}

/* The next byte, or -1 at the end */
static inline int utef_peek(const utef_input *U_NONNULL in)
{
    return in->at < in->size ? in->bytes[in->at] : -1;
}

/* The same, and goes behind it */
static inline int utef_next(utef_input *U_NONNULL in)
{
    return in->at < in->size ? in->bytes[in->at++] : -1;
}

/* Goes behind the next byte if it is this one, and says whether it was */
static inline int utef_skip(utef_input *U_NONNULL in, int byte)
{
    if (utef_peek(in) != byte)
        return 0;
    in->at++;
    return 1;
}

static inline int utef_is_digit(int byte)
{
    return byte >= '0' && byte <= '9';
}

static inline int utef_is_small(int byte)
{
    return byte >= 'a' && byte <= 'z';
}

static inline int utef_is_capital(int byte)
{
    return byte >= 'A' && byte <= 'Z';
}

/* Goes behind this word if it comes next, and says whether it did */
int utef_skip_word(utef_input *U_NONNULL in, const char *U_NONNULL word);

/* The next bytes, at most this many. Goes behind them */
utef_text utef_take(utef_input *U_NONNULL in, size_t size);

/* How many bytes come before the next one with this value, or before the end */
size_t utef_distance(const utef_input *U_NONNULL in, int byte);

int utef_text_is(utef_text text, const char *U_NONNULL word);

/* Less than 0, 0 or more than 0, in the order of the bytes */
int utef_text_compare(utef_text text, const char *U_NONNULL word);

/* The same for two texts, but a shorter one comes first, as this is quicker */
int utef_text_order(utef_text first, utef_text second);

/* Copies all of the text to a place that has room for it */
void utef_text_copy(uint8_t *U_COUNTED_BY(room) U_NONNULL to, size_t room, utef_text text);

#endif
