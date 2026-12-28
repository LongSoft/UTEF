/* SPDX-License-Identifier: BSD-2-Clause */
/* What the parts of the reader share: the stream that is read, and the line of it that is checked */
#ifndef UTEF_READER_H
#define UTEF_READER_H

#include "fields.h"
#include "forms.h"
#include "ids.h"
#include "scan.h"
#include "tree.h"

#define MOST_STREAM_LINES 1000000
#define MOST_STREAM_BYTES 268435456
#define MOST_FILE_BYTES UINT64_C(4294967296)
#define WHY_SIZE 240

/* What is known about the stream so far. All zeros at its start */
typedef struct utef_stream_state {
    uint32_t content;
    int is_refused;
    int is_strict; /* Unknown fields refuse a list of changes, as each could be a condition */
    int has_image;
    int has_data;
    int has_list;
    int has_plan;
    int looks; /* The items of its lines are looked for */
    int has_problem;
    int has_new_image;
    int has_refusal;
    int has_question; /* One that isn't allowed */
    int has_written;
    int has_state;
    uint32_t patches;
    uint64_t find_bytes;
    uint64_t written_end; /* Behind the last byte that a log says was written */
    uint64_t lines;       /* Without those behind the end */
    utef_file_id image;
    utef_file_id data;
    uint8_t why[WHY_SIZE];
    size_t why_size;
} utef_stream_state;

struct utef_reader {
    utef_options options; /* Without its pointers to an image and a list, which are copied here */
    utef_file_id image;
    utef_list list;
    int has_image;
    int has_list;
    int has_seen_data; /* A stream before this one has data, and only one may */
    utef_status status;
    utef_scanner scanner;
    utef_stream_state stream;
    uint32_t at[FIELD_COUNT]; /* The value of each field of the line, or 0 */
    utef_tree *U_NULLABLE tree; /* Of this stream */
    utef_ids modules;
    uint32_t *U_COUNTED_BY(found_room) U_NULLABLE found; /* The items of the line, one by one */
    size_t found_room;
    size_t found_count;
    utef_run run; /* Or all at once */
    int has_found;
};

/* check.c */

utef_result utef_refuse(utef_reader *U_NONNULL r, const char *U_NONNULL why);
utef_result utef_refuse_about(utef_reader *U_NONNULL r, const char *U_NONNULL before, utef_text about,
                              const char *U_NONNULL behind);
/* The reason alone, without a line. For what is not about a line, and as a start for the others */
void utef_say(utef_reader *U_NONNULL r, const char *U_NULLABLE words);
void utef_say_number(utef_reader *U_NONNULL r, uint64_t number);

/* Checks the forms of all fields of an object, and that it has those that it needs. at gets the value of each field
   at its number. An unknown field is skipped where the text allows it */
utef_result utef_check_object(utef_reader *U_NONNULL r, uint32_t object, utef_fields fields,
                              uint32_t *U_COUNTED_BY(count) U_NONNULL at, size_t count, int is_line);

/* These read values whose form was checked */
utef_text utef_text_at(const utef_reader *U_NONNULL r, uint32_t value);
uint64_t utef_number_at(const utef_reader *U_NONNULL r, uint32_t value); /* 0 if there is no value */
uint32_t utef_name_at(const utef_reader *U_NONNULL r, uint32_t value, const utef_names *U_NONNULL names);
utef_range utef_range_at(const utef_reader *U_NONNULL r, uint32_t value);
utef_file_id utef_file_id_at(const utef_reader *U_NONNULL r, uint32_t value);
/* Its type is good as long as the line */
void utef_pointer_at(const utef_reader *U_NONNULL r, uint32_t value, utef_pointer *U_NONNULL pointer);

/* rules.c: findings, outcomes and runs, and what all contents share */
utef_result utef_rules_start(utef_reader *U_NONNULL r);
utef_result utef_rules_line(utef_reader *U_NONNULL r, uint32_t kind);
utef_result utef_rules_end(utef_reader *U_NONNULL r);
utef_result utef_add_found(utef_reader *U_NONNULL r, uint32_t item);

/* rules_run.c */
utef_result utef_rules_run(utef_reader *U_NONNULL r, uint32_t kind);

/* rules_tree.c */
utef_result utef_rules_item(utef_reader *U_NONNULL r);
utef_result utef_rules_message_of_tree(utef_reader *U_NONNULL r);
utef_result utef_rules_end_of_tree(utef_reader *U_NONNULL r);

/* rules_changes.c */
utef_result utef_rules_change(utef_reader *U_NONNULL r);
utef_result utef_check_target(utef_reader *U_NONNULL r, const uint32_t *U_COUNTED_BY(TARGET_FIELDS) U_NONNULL at);
utef_result utef_check_patches(utef_reader *U_NONNULL r, uint32_t value);

#endif
