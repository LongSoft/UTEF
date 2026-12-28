/* SPDX-License-Identifier: BSD-2-Clause */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64 /* An image can have 4 GiB, also where off_t would have 32 bits */
#endif

#include "files.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif

/* The system wants a name with a zero behind it, and the compiler wants to see that there is one: with the checks on
   this looks for it within the bounds. Here are the only names that are put together while the program runs */
#if defined(__has_feature)
#if __has_feature(bounds_safety)
#define AS_WORDS(bytes) __unsafe_null_terminated_from_indexable(bytes)
#endif
#endif
#ifndef AS_WORDS
#define AS_WORDS(bytes) (bytes)
#endif

#if defined(_WIN32)

static int open_named(const char *U_NONNULL name, int only_regular)
{
    struct _stat64 is;
    if (only_regular && (_stat64(name, &is) != 0 || !(is.st_mode & _S_IFREG)))
        return -1; /* A pipe would wait for its other end */
    return _open(name, _O_RDONLY | _O_BINARY);
}

static int identify(file *U_NONNULL f)
{
    struct _stat64 is;
    if (_fstat64(f->handle, &is) != 0 || is.st_size < 0)
        return 0;
    f->is_regular = (is.st_mode & _S_IFREG) != 0;
    f->size = (uint64_t)is.st_size;
    return 1;
}

int file_read(const file *U_NONNULL f, uint8_t *U_COUNTED_BY(PIECE_SIZE) U_NONNULL piece)
{
    return _read(f->handle, piece, PIECE_SIZE);
}

void file_close(const file *U_NONNULL f)
{
    _close(f->handle);
}

void files_start(void)
{
    _setmode(_fileno(stdout), _O_BINARY);
}

#else

static int open_named(const char *U_NONNULL name, int only_regular)
{
    return open(name, only_regular ? O_RDONLY | O_NOCTTY | O_NONBLOCK : O_RDONLY | O_NOCTTY);
}

static int identify(file *U_NONNULL f)
{
    struct stat is;
    if (fstat(f->handle, &is) != 0 || is.st_size < 0 || S_ISDIR(is.st_mode))
        return 0;
    f->is_regular = S_ISREG(is.st_mode);
    f->size = (uint64_t)is.st_size;
    return 1;
}

int file_read(const file *U_NONNULL f, uint8_t *U_COUNTED_BY(PIECE_SIZE) U_NONNULL piece)
{
    ssize_t count;
    do
        count = read(f->handle, piece, PIECE_SIZE);
    while (count < 0 && errno == EINTR);
    return (int)count;
}

void file_close(const file *U_NONNULL f)
{
    close(f->handle);
}

void files_start(void)
{
}

#endif

file_state file_open(file *U_NONNULL f, utef_text name, const char *U_NONNULL suffix, int only_regular)
{
    const size_t room = name.size + strlen(suffix) + 1;
    char *words;
    size_t i;
    memset(f, 0, sizeof *f);
    for (i = 0; i < name.size; i++)
        if (name.bytes[i] == 0)
            return FILE_IS_MISSING;
    words = (char *)calloc(room, 1);
    if (name.size == 0 || words == NULL) {
        free(words);
        return FILE_IS_MISSING;
    }
    memcpy(words, name.bytes, name.size);
    for (i = name.size; *suffix != 0; suffix++)
        words[i++] = *suffix;
    f->handle = open_named(AS_WORDS(words), only_regular);
    free(words);
    if (f->handle < 0)
        return FILE_IS_MISSING;
    if (identify(f) && (f->is_regular || !only_regular))
        return FILE_IS_OPEN;
    file_close(f);
    return only_regular ? FILE_IS_NOT_REGULAR : FILE_IS_MISSING;
}

static utef_text text_of(const uint8_t *U_COUNTED_BY(size) U_NONNULL bytes, size_t size)
{
    utef_text text;
    text.bytes = bytes;
    text.size = size;
    return text;
}

int file_identify(utef_text name, utef_file_id *U_NONNULL id)
{
    uint8_t piece[PIECE_SIZE];
    utef_sha256 sha;
    file f;
    int count;
    if (file_open(&f, name, "", 0) != FILE_IS_OPEN)
        return 0;
    utef_sha256_start(&sha);
    while ((count = file_read(&f, piece)) > 0)
        utef_sha256_add(&sha, text_of(piece, (size_t)count));
    file_close(&f);
    utef_sha256_get(&sha, id->sha256);
    id->size = sha.size;
    return count == 0;
}

/* Hashes all of the file, and on the way as much of it as the image has. It never reads more than one piece behind the
   size that the tree names, however the file grows meanwhile */
static utef_data_answer check_bytes(const file *U_NONNULL f, const utef_file_id *U_NONNULL data,
                                    const utef_file_id *U_NONNULL image)
{
    uint8_t piece[PIECE_SIZE], hash[UTEF_SHA256_SIZE];
    int is_image = 0, count = 1;
    utef_sha256 sha;
    utef_sha256_start(&sha);
    while (sha.size <= data->size) {
        size_t at = 0;
        if (sha.size == image->size) {
            utef_sha256_get(&sha, hash);
            is_image = memcmp(hash, image->sha256, sizeof hash) == 0;
        }
        count = file_read(f, piece);
        if (count <= 0)
            break;
        if (sha.size < image->size && image->size - sha.size < (uint64_t)count) {
            at = (size_t)(image->size - sha.size);
            utef_sha256_add(&sha, text_of(piece, at));
            utef_sha256_get(&sha, hash);
            is_image = memcmp(hash, image->sha256, sizeof hash) == 0;
        }
        utef_sha256_add(&sha, text_of(piece + at, (size_t)count - at));
    }
    if (count < 0)
        return UTEF_DATA_MISSING;
    if (sha.size != data->size)
        return UTEF_DATA_OTHER_SIZE;
    utef_sha256_get(&sha, hash);
    if (memcmp(hash, data->sha256, sizeof hash) != 0)
        return UTEF_DATA_OTHER_HASH;
    return is_image ? UTEF_DATA_FITS : UTEF_DATA_OTHER_IMAGE;
}

utef_data_answer file_check_data(utef_text name, const char *U_NONNULL suffix, const utef_file_id *U_NONNULL data,
                                 const utef_file_id *U_NONNULL image)
{
    utef_data_answer answer;
    file f;
    switch (file_open(&f, name, suffix, 1)) {
    case FILE_IS_MISSING: return UTEF_DATA_MISSING;
    case FILE_IS_NOT_REGULAR: return UTEF_DATA_NO_FILE;
    case FILE_IS_OPEN: break;
    }
    answer = f.size == data->size ? check_bytes(&f, data, image) : UTEF_DATA_OTHER_SIZE;
    file_close(&f);
    return answer;
}
