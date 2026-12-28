/* SPDX-License-Identifier: BSD-2-Clause */
/* A few functions to write streams, and to compare what the reader says about them */
#ifndef TEST_H
#define TEST_H

#include "../src/reader.h"

/* What a list reader has inside is not known here, so a local pointer to one has to say that it is for one only */
#if defined(__single)
#define ONE __single
#else
#define ONE
#endif

/* An array that holds words with a zero behind them, for a function that takes words */
#if defined(__unsafe_null_terminated_from_indexable)
#define AS_WORDS(array) __unsafe_null_terminated_from_indexable(array)
#else
#define AS_WORDS(array) (array)
#endif

/* The bytes of a stream that a test puts together */
typedef struct doc {
    uint8_t *U_COUNTED_BY(room) U_NULLABLE bytes;
    size_t room;
    size_t size;
} doc;

#if defined(__GNUC__)
#define LIKE_PRINTF(words, first) __attribute__((format(printf, words, first)))
#else
#define LIKE_PRINTF(words, first)
#endif

void print_into(char *U_COUNTED_BY(room) U_NONNULL words, size_t room, const char *U_NONNULL format, ...)
    LIKE_PRINTF(3, 4);

void doc_add(doc *U_NONNULL d, const char *U_NONNULL format, ...) LIKE_PRINTF(2, 3);
void doc_add_bytes(doc *U_NONNULL d, const uint8_t *U_COUNTED_BY(size) U_NONNULL bytes, size_t size);
void doc_fill(doc *U_NONNULL d, char byte, size_t count);
utef_text doc_text(const doc *U_NONNULL d);
void doc_clear(doc *U_NONNULL d);
void doc_free(doc *U_NONNULL d);

/* Lines. A place is written as "120+421 100+686", and extra fields as they are, each with a comma in front */
void start(doc *U_NONNULL d, const char *U_NONNULL content, int image_size, const char *U_NONNULL extra);
void end(doc *U_NONNULL d, const char *U_NONNULL how); /* Without an exit if this is empty */
void item(doc *U_NONNULL d, const char *U_NONNULL path, const char *U_NONNULL type, int at, int header, int body,
          const char *U_NONNULL place, const char *U_NONNULL extra);
void pointer(doc *U_NONNULL d, const char *U_NONNULL place, const char *U_NONNULL type, const char *U_NONNULL extra);
void message(doc *U_NONNULL d, const char *U_NONNULL place, const char *U_NONNULL type);

#define PADDING "padding\",\"subtype\":\"data"
#define RAW_FILE "file\",\"subtype\":\"raw\",\"number\":1,\"x-\":\""
#define SECTION(number) "section\",\"subtype\":\"raw\",\"number\":" number ",\"x-\":\""
#define VOLUME "volume\",\"subtype\":\"ffs2"
#define GUID(digit) "000000A" digit "-1111-4111-8111-0000000000A" digit
#define HAS(guid) ",\"guid\":\"" guid "\""

/* What the reader holds. All zeros is nothing */
typedef struct holds {
    const utef_tree *U_NULLABLE tree;
    const utef_list *U_NULLABLE list;
    int has_image; /* The one that start names */
    int has_other_image;
    int has_no_folder;
    utef_data_answer data;
} holds;

/* Reads the stream whole, byte by byte, and in pieces of 7, and fails if that makes a difference. The answer has a word
   for each stream, such as "tree 17", "findings 2:0.0.1 3:0,0.1", "no" or "behind", with "; " between them */
void expect_from(const char *U_NONNULL file, int line, const doc *U_NONNULL d, const holds *U_NONNULL held,
                 const char *U_NONNULL answer);
/* The stream is refused, for a reason that has these words in it */
void refuse_from(const char *U_NONNULL file, int line, const doc *U_NONNULL d, const holds *U_NONNULL held,
                 const char *U_NONNULL why);
void check_from(const char *U_NONNULL file, int line, int is_right, const char *U_NONNULL what);

#define EXPECT(d, held, answer) expect_from(__FILE__, __LINE__, d, held, answer)
#define REFUSE(d, held, why) refuse_from(__FILE__, __LINE__, d, held, why)
#define CHECK(is_right) check_from(__FILE__, __LINE__, (is_right) != 0, #is_right)

/* The tree of a stream that has to be accepted */
utef_tree *U_NULLABLE tree_of(const doc *U_NONNULL d);
utef_file_id image_of_size(uint64_t size);
uint32_t dice(uint32_t sides); /* The same row of numbers in each run */

extern const holds nothing;

void test_tokens(void);
void test_forms(void);
void test_streams(void);
void test_trees(void);
void test_split_items(void);
void test_names(void);
void test_search(void);
void test_changes(void);
void test_outcomes(void);
void test_runs(void);
void test_limits(void);
void test_memory(void);

#endif
