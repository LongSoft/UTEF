/* SPDX-License-Identifier: BSD-2-Clause */
/* Which fields the lines have, and what form each of them has */
#ifndef UTEF_FIELDS_H
#define UTEF_FIELDS_H

#include "names.h"

/* The number under which the reader keeps a field of a line. Fields of one name share it */
enum {
    F_KIND, F_FORMAT, F_VERSION, F_CONTENT, F_PROGRAM, F_PROGRAM_VERSION, F_IMAGE, F_DATA, F_LIST, F_PLAN, F_EXIT,
    F_EXIT_CODE, F_NEW_IMAGE, F_TEXT, F_LEVEL, F_CODE, F_ITEM, F_MODULE, F_PATH, F_PLACE, F_TYPE, F_SUBTYPE, F_NUMBER,
    F_GUID, F_NAME, F_AT, F_HEADER, F_BODY, F_TAIL, F_ALIGNMENT, F_PACKING, F_INNER, F_IMAGE_RANGES, F_CONTINUES,
    F_ADDRESS, F_MICROCODE, F_COVERAGE, F_INFO, F_DO, F_PART, F_POSITION, F_FILE, F_SHA256, F_SIZE, F_BYTES, F_PATCHES,
    F_LINE, F_ITEMS, F_REASON, F_ERROR, F_MISSING, F_TRIED, F_IN_THE_WAY, F_WAYS_OUT, F_RISK, F_ALLOWED, F_RESULT,
    F_CAUSES, F_WRITTEN, F_PACKED_SIZE, F_ID, F_ROLE, F_WANTED_FOR, F_WHAT, F_ENDING, F_STATUS, F_STATUS_NAME,
    F_CHANGE, F_PROVIDER, F_FUNCTION, F_TIMES, F_HOW, F_WHERE, F_FROM, F_PORT, F_VALUE, F_CODE_TYPE, F_BOOT_MODE,
    F_IGNORED_WRITES, F_BUFFER,
    FIELD_COUNT
};

typedef enum utef_form {
    FORM_TEXT,
    FORM_NAME,  /* A fixed name that can be one nobody has written down */
    FORM_ONE_OF, /* One of the names of the field, and no other */
    FORM_CODE,
    FORM_NUMBER,
    FORM_FROM_ONE,
    FORM_BYTE,
    FORM_TWO_BYTES,
    FORM_ADDRESS,
    FORM_GUID,
    FORM_SHA256,
    FORM_BYTES,
    FORM_BYTES_OR_NONE,
    FORM_DIGITS, /* Bytes with dots for digits */
    FORM_BOOLEAN,
    FORM_TRUE,
    FORM_PATH,
    FORM_WHICH,
    FORM_FILE_SIZE,
    FORM_FILE_NAME,
    FORM_RANGE,
    FORM_PLACE,
    FORM_IMAGE_RANGES,
    FORM_RANGES,
    FORM_FILE_ID,
    FORM_LIST,
    FORM_COVERAGE,
    FORM_POINTER,
    FORM_POINTERS,
    FORM_THING, /* An item, a text or both */
    FORM_THINGS,
    FORM_TARGET, /* What a change is about */
    FORM_PATCHES,
    FORM_OLD /* A name from before the first version, which refuses the stream */
} utef_form;

typedef struct utef_field {
    const char *U_NONNULL name;
    uint8_t number;
    uint8_t form;
    uint8_t is_needed;
    const utef_names *U_NULLABLE names; /* For FORM_ONE_OF */
} utef_field;

typedef struct utef_fields {
    const utef_field *U_COUNTED_BY(count) U_NULLABLE fields;
    size_t count;
} utef_fields;

/* The fields of the lines of a kind in this content. None if the content has no such lines */
utef_fields utef_fields_of(uint32_t content, uint32_t kind);

/* The fields of the objects in a line, and their numbers */
enum { RANGE_AT, RANGE_SIZE, RANGE_FIELDS };
enum { ID_SHA256, ID_SIZE, ID_FIELDS };
enum { LIST_FORM, LIST_SHA256, LIST_FIELDS };
enum { COVERAGE_AMOUNT, COVERAGE_BY, COVERAGE_RESULT, COVERAGE_FIELDS };
enum { POINTER_PLACE, POINTER_TYPE, POINTER_GUID, POINTER_PATH, POINTER_FIELDS };
enum { THING_ITEM, THING_TEXT, THING_FIELDS };
enum { PATCH_WRITE, PATCH_FIND, PATCH_OFFSET, PATCH_FIELDS };
enum {
    TARGET_PLACE, TARGET_TYPE, TARGET_GUID, TARGET_PATH, TARGET_NUMBER, TARGET_VOLUME, TARGET_REGION, TARGET_MICROCODE,
    TARGET_WHICH, TARGET_FIELDS
};
utef_fields utef_fields_of_object(utef_form form);

/* The most fields of an object in a line */
#define MOST_OBJECT_FIELDS TARGET_FIELDS

/* Whether this is one of the names that no line may have but where the text lists them */
int utef_is_structural(utef_text name);

#endif
