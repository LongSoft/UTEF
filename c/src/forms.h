/* SPDX-License-Identifier: BSD-2-Clause */
/* The forms that the texts of known fields have. Each function says whether a text has the form */
#ifndef UTEF_FORMS_H
#define UTEF_FORMS_H

#include "input.h"

#define MOST_ROWS 128
#define MOST_CHARACTERS 65536
#define MOST_NAME_BYTES 4096
#define MOST_SEGMENT_BYTES 255

/* What a change means of several items that fit. All zeros is no word about it */
typedef struct utef_which {
    int is_all;
    uint64_t number; /* From 1 on */
    uint64_t count;
} utef_which;

typedef struct utef_path {
    uint64_t rows[MOST_ROWS];
    uint32_t count;
} utef_path;

int utef_is_text(utef_text text);
int utef_is_fixed_name(utef_text text);
int utef_is_code(utef_text text);
int utef_is_hex(utef_text text, int has_dots); /* Two digits for each byte, and dots for digits if has_dots is set */
int utef_read_guid(utef_text text, uint8_t *U_COUNTED_BY(UTEF_GUID_SIZE) U_NONNULL guid);
int utef_read_sha256(utef_text text, uint8_t *U_COUNTED_BY(UTEF_SHA256_SIZE) U_NONNULL hash);
int utef_read_address(utef_text text, uint64_t *U_NONNULL address);
int utef_read_which(utef_text text, utef_which *U_NONNULL which);
int utef_read_path(utef_text text, utef_path *U_NONNULL path);

typedef enum utef_name_fault {
    NAME_FINE = 0,
    NAME_TOO_LONG,
    NAME_CHARACTER, /* A backslash, a colon or a control character */
    NAME_SEGMENT,   /* Empty, a dot, two dots, or a dot or a space at its end */
    NAME_DEVICE
} utef_name_fault;

/* What is wrong with the name of a payload file. Unicode's tables are not at hand, so a name that is not in NFC or has
   a format character is taken as it is */
utef_name_fault utef_check_file_name(utef_text name);

#endif
