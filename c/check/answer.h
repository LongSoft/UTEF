/* SPDX-License-Identifier: BSD-2-Clause */
/* Reads streams, and puts together what is said about them */
#ifndef CHECK_ANSWER_H
#define CHECK_ANSWER_H

#include "files.h"

/* What a reader or a tree has inside is not known here, so a local pointer to one has to say that it is for one only */
#if defined(__single)
#define ONE __single
#else
#define ONE
#endif

typedef enum answer_state { ANSWER_FINE = 0, ANSWER_UNREADABLE, ANSWER_NO_MEMORY, ANSWER_TOO_LONG } answer_state;

/* All zeros is a reader that holds nothing */
typedef struct answer {
    /* What the reader holds */
    utef_tree *U_NULLABLE tree;
    utef_file_id image;
    utef_list list;
    int has_image;
    int has_list;
    utef_text data_name; /* That of the option, if there is one */
    /* The file that is read */
    utef_text name;
    int is_regular;
    /* What came of it */
    buffer out;
    size_t stream_begin; /* Where the answer about this stream begins */
    int has_found;
    int has_refused;
} answer;

/* Reads the tree with the data file beside it. If that names data and no image is held yet, its image is held then */
answer_state answer_load_tree(answer *U_NONNULL a, utef_text name);
answer_state answer_load_list(answer *U_NONNULL a, utef_text name);

/* Reads all streams of a file. The answers are in out, which is empty if this fails */
answer_state answer_stream(answer *U_NONNULL a, utef_text name);

int answer_read_all(buffer *U_NONNULL to, utef_text name);
void answer_free(answer *U_NONNULL a);

#endif
