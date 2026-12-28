/* SPDX-License-Identifier: BSD-2-Clause */
/* Reads UTEF, the lines of JSON in which programs tell each other what is in a firmware image and what to do with it.

   A reader takes the bytes of a file or a pipe in pieces of any size and calls back for each line and each stream.
   What a line says only holds once its stream is accepted, as each later line can still refuse the stream.
   Nothing here opens a file: the caller reads them, and says whether a data file is the one that a tree names.
   Readers share nothing, so each thread can have its own, and all of them can use the same tree. */
#ifndef UTEF_H
#define UTEF_H

#include <stddef.h>
#include <stdint.h>

#include "bounds_safety.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnullability-extension"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define UTEF_NONE UINT32_MAX /* No item */
#define UTEF_MOST_RANGES 32  /* In a place */
#define UTEF_PATH_SIZE 1024  /* Enough for the path of each item, with a zero behind it */
#define UTEF_GUID_SIZE 16
#define UTEF_SHA256_SIZE 32

typedef enum utef_status {
    UTEF_OK = 0,
    UTEF_NO_MEMORY, /* Says nothing about the stream. The reader can only be freed then */
    UTEF_STOPPED    /* A callback asked for it. The reader can only be freed then */
} utef_status;

/* Where all memory comes from. resize works like realloc, frees the block if the size is 0, and returns null if there
   is no memory. Without one it is realloc */
typedef struct utef_allocator {
    void *U_NULLABLE (*U_NULLABLE resize)(void *U_NULLABLE context, void *U_NULLABLE block, size_t size);
    void *U_NULLABLE context;
} utef_allocator;

/* Text in UTF-8 or other bytes, without a zero behind them, and maybe with zeros in them */
typedef struct utef_text {
    const uint8_t *U_COUNTED_BY(size) U_NULLABLE bytes;
    size_t size;
} utef_text;

/* What a stream names a file by */
typedef struct utef_file_id {
    uint8_t sha256[UTEF_SHA256_SIZE];
    uint64_t size;
} utef_file_id;

typedef struct utef_range {
    uint64_t at;
    uint64_t size;
} utef_range;

/* SHA-256 */

typedef struct utef_sha256 {
    uint32_t state[8];
    uint64_t size;
    uint8_t block[64];
} utef_sha256;

void utef_sha256_start(utef_sha256 *U_NONNULL sha);
void utef_sha256_add(utef_sha256 *U_NONNULL sha, utef_text bytes);
/* The hash of what was added so far. More can be added behind it */
void utef_sha256_get(const utef_sha256 *U_NONNULL sha, uint8_t *U_COUNTED_BY(UTEF_SHA256_SIZE) U_NONNULL hash);

/* The values of a line. Each has a number, and 0 is the object of the line itself. As that is in no other value, the
   functions that look for a value return 0 if there is none. Strict JSON has none of the texts and numbers that need
   more than this */

typedef struct utef_json utef_json;

typedef enum utef_json_type {
    UTEF_JSON_NULL,
    UTEF_JSON_FALSE,
    UTEF_JSON_TRUE,
    UTEF_JSON_NUMBER,
    UTEF_JSON_TEXT,
    UTEF_JSON_LIST,
    UTEF_JSON_OBJECT
} utef_json_type;

utef_json_type utef_json_type_of(const utef_json *U_NONNULL json, uint32_t value);
uint32_t utef_json_field(const utef_json *U_NONNULL json, uint32_t object, const char *U_NONNULL name);
uint32_t utef_json_first(const utef_json *U_NONNULL json, uint32_t object_or_list);
uint32_t utef_json_next(const utef_json *U_NONNULL json, uint32_t value);
uint64_t utef_json_number(const utef_json *U_NONNULL json, uint32_t value);
utef_text utef_json_text(const utef_json *U_NONNULL json, uint32_t value);
utef_text utef_json_name(const utef_json *U_NONNULL json, uint32_t value); /* Of a field of an object */

/* A tree that was read. Items are numbered in the order of their lines, and 0 is the root */

typedef struct utef_tree utef_tree;

/* The names are as the stream has them, and good as long as the tree. New ones come with new firmware, so each can be
   one that this version of the library doesn't know */
typedef struct utef_item {
    const char *U_NONNULL type;
    const char *U_NULLABLE subtype; /* Null if it has none */
    const char *U_NULLABLE packing; /* The same */
    int is_type_known;
    int is_subtype_known; /* As a subtype of this type */
    int is_packing_known;
    uint32_t parent;                /* UTEF_NONE for the root */
    uint32_t row;
    uint32_t child_count;
    int number; /* In the header of a file or section, or -1 if it has none */
    int has_guid;
    int has_microcode;
    uint8_t guid[UTEF_GUID_SIZE]; /* In the order in which its text has the digits */
    int has_inner;
    int is_rest;       /* Its bytes go on with those of another item */
    uint64_t at;       /* This and inner are offsets in the data file */
    uint64_t header;
    uint64_t body;
    uint64_t tail;
    uint64_t alignment;
    uint64_t microcode; /* The CPU ID, if it has one */
    utef_range inner;
} utef_item;

/* What a line points to an item with. The type is only borrowed, and can be one that is not known */
typedef struct utef_pointer {
    utef_range place[UTEF_MOST_RANGES];
    uint32_t range_count;
    utef_text type;
    int has_guid;
    uint8_t guid[UTEF_GUID_SIZE];
} utef_pointer;

utef_file_id utef_tree_image(const utef_tree *U_NONNULL tree);
uint32_t utef_tree_count(const utef_tree *U_NONNULL tree);
utef_item utef_tree_item(const utef_tree *U_NONNULL tree, uint32_t item);
uint32_t utef_tree_child(const utef_tree *U_NONNULL tree, uint32_t item, uint32_t row);
/* Writes the path of an item and a zero, and returns its size without the zero */
size_t utef_tree_path(const utef_tree *U_NONNULL tree, uint32_t item,
                      char *U_COUNTED_BY(UTEF_PATH_SIZE) U_NONNULL path);
/* The item that fits exactly, or UTEF_NONE */
uint32_t utef_tree_find(const utef_tree *U_NONNULL tree, const utef_pointer *U_NONNULL pointer);
/* The item that fits, or the smallest one around the place. There is always one if the place begins in the image */
uint32_t utef_tree_find_around(const utef_tree *U_NONNULL tree, const utef_pointer *U_NONNULL pointer);
void utef_tree_free(utef_tree *U_NULLABLE tree);

/* A list of changes that is at hand when its outcome is read */

typedef struct utef_list {
    uint8_t file[UTEF_SHA256_SIZE];   /* The hash of the whole file */
    uint8_t stream[UTEF_SHA256_SIZE]; /* The hash of its first stream, if has_stream says that there is one */
    int has_stream;
    uint64_t start_count; /* Lines that begin a stream */
} utef_list;

typedef struct utef_list_reader utef_list_reader;

utef_list_reader *U_NULLABLE utef_list_reader_new(const utef_allocator *U_NULLABLE allocator);
utef_status utef_list_reader_feed(utef_list_reader *U_NONNULL reader, utef_text bytes);
void utef_list_reader_finish(utef_list_reader *U_NONNULL reader, utef_list *U_NONNULL list);
void utef_list_reader_free(utef_list_reader *U_NULLABLE reader);

/* The reader */

/* A line without a mistake of its own, in a stream without one so far. All of it is only good during the call */
typedef struct utef_line {
    uint64_t number; /* In its stream, where the start is line 1 */
    const char *U_NONNULL content;
    const char *U_NONNULL kind;
    utef_text bytes; /* The line as it was read, without its line feed */
    const utef_json *U_NONNULL json;
    int has_items; /* It names items, and they were looked for */
    const uint32_t *U_COUNTED_BY(item_count) U_NULLABLE items; /* In the tree that the reader was given */
    size_t item_count;
} utef_line;

/* A stream that ended */
typedef struct utef_stream {
    int is_accepted;
    const char *U_NULLABLE content; /* Of an accepted one */
    utef_text why;                  /* Why it is refused: ASCII without control characters */
    uint32_t item_count;            /* Of an accepted tree */
    int is_searched;                /* The items of its lines were looked for */
    utef_tree *U_NULLABLE tree;     /* Of an accepted tree with items, if keeps_trees is set. The callback owns it */
} utef_stream;

typedef enum utef_data_answer {
    UTEF_DATA_FITS = 0,
    UTEF_DATA_MISSING,
    UTEF_DATA_NO_FILE, /* Something else than a regular file */
    UTEF_DATA_OTHER_SIZE,
    UTEF_DATA_OTHER_HASH,
    UTEF_DATA_OTHER_IMAGE /* Its first bytes, as many as the image has, have another hash than the image */
} utef_data_answer;

/* The first three return 0 to go on, and anything else to stop */
typedef struct utef_callbacks {
    int (*U_NULLABLE line)(void *U_NULLABLE context, const utef_line *U_NONNULL line);
    int (*U_NULLABLE stream)(void *U_NULLABLE context, const utef_stream *U_NONNULL stream);
    /* Something stands behind the last stream that is no stream, and nothing of it was read. It refuses nothing */
    int (*U_NULLABLE behind)(void *U_NULLABLE context, utef_text why);
    /* Checks the whole data file of a tree. Without this one, a tree that names data is refused */
    utef_data_answer (*U_NULLABLE data)(void *U_NULLABLE context, const utef_file_id *U_NONNULL data,
                                        const utef_file_id *U_NONNULL image);
    void *U_NULLABLE context;
} utef_callbacks;

/* All zeros is a reader that only reads, has no files, and tells nobody */
typedef struct utef_options {
    utef_allocator allocator;
    utef_callbacks call;
    const utef_tree *U_NULLABLE tree;     /* To look for the items that lines point to. The reader only borrows it */
    const utef_file_id *U_NULLABLE image; /* The image that the reader holds */
    const utef_list *U_NULLABLE list;     /* The changes that an outcome answers */
    int has_folder;                       /* The stream lies in a folder, so changes can name files beside it */
    int keeps_trees;
} utef_options;

typedef struct utef_reader utef_reader;

utef_reader *U_NULLABLE utef_reader_new(const utef_options *U_NONNULL options); /* Null if there is no memory */
utef_status utef_reader_feed(utef_reader *U_NONNULL reader, utef_text bytes);
utef_status utef_reader_finish(utef_reader *U_NONNULL reader); /* Once, behind the last byte */
int utef_reader_is_over(const utef_reader *U_NONNULL reader);  /* Nothing that follows can change the result */
void utef_reader_free(utef_reader *U_NULLABLE reader);

#ifdef __cplusplus
}
#endif

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#endif
