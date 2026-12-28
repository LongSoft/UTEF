/* SPDX-License-Identifier: BSD-2-Clause */
/* The only code that knows about the system it runs on */
#ifndef CHECK_FILES_H
#define CHECK_FILES_H

#include "buffer.h"

#define PIECE_SIZE 65536

typedef struct file {
    int handle;
    int is_regular; /* And no pipe, device or something else */
    uint64_t size;  /* Of a regular one, when it was opened */
} file;

typedef enum file_state { FILE_IS_OPEN = 0, FILE_IS_MISSING, FILE_IS_NOT_REGULAR } file_state;

/* Opens a file for reading. The suffix is added to the name. With only_regular it never waits for the other end of a
   pipe */
file_state file_open(file *U_NONNULL f, utef_text name, const char *U_NONNULL suffix, int only_regular);

/* The next bytes, 0 at the end, or -1 if they can't be read */
int file_read(const file *U_NONNULL f, uint8_t *U_COUNTED_BY(PIECE_SIZE) U_NONNULL piece);

void file_close(const file *U_NONNULL f);

/* Makes the standard output write a line feed as it is */
void files_start(void);

/* Reads all of a file, and gives its hash and size. Returns 0 if it can't be read */
int file_identify(utef_text name, utef_file_id *U_NONNULL id);

/* Whether the file is the data file that a tree names, and begins with its image */
utef_data_answer file_check_data(utef_text name, const char *U_NONNULL suffix, const utef_file_id *U_NONNULL data,
                                 const utef_file_id *U_NONNULL image);

#endif
