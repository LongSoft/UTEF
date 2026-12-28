/* SPDX-License-Identifier: BSD-2-Clause */
/* What an outcome says about the list of changes that it answers, taken from the list itself */
#include "scan.h"

struct utef_list_reader {
    utef_scanner scanner;
    utef_sha256 sha; /* Of all bytes so far */
    utef_list list;
};

utef_list_reader *U_NULLABLE utef_list_reader_new(const utef_allocator *U_NULLABLE allocator)
{
    const utef_allocator own = {NULL, NULL};
    const utef_allocator used = allocator == NULL ? own : *allocator;
    const utef_block block = utef_memory_new(&used, sizeof(utef_list_reader));
    utef_list_reader *reader = (utef_list_reader *)block.bytes;
    if (reader == NULL)
        return NULL;
    utef_scan_start(&reader->scanner, &used);
    utef_sha256_start(&reader->sha);
    return reader;
}

utef_status utef_list_reader_feed(utef_list_reader *U_NONNULL reader, utef_text bytes)
{
    utef_input in = utef_input_of(bytes);
    while (utef_left(&in) != 0) {
        utef_input read = in;
        const utef_event event = utef_scan(&reader->scanner, &in);
        if (event == EVENT_NO_MEMORY)
            return UTEF_NO_MEMORY;
        utef_sha256_add(&reader->sha, utef_take(&read, in.at - read.at));
        if (event == EVENT_START)
            reader->list.start_count++;
        /* The first stream begins with the first byte, so its hash is the one so far */
        if (event == EVENT_END && !reader->list.has_stream) {
            reader->list.has_stream = 1;
            utef_sha256_get(&reader->sha, reader->list.stream);
        }
    }
    return UTEF_OK;
}

void utef_list_reader_finish(utef_list_reader *U_NONNULL reader, utef_list *U_NONNULL list)
{
    utef_sha256_get(&reader->sha, reader->list.file);
    *list = reader->list;
}

void utef_list_reader_free(utef_list_reader *U_NULLABLE reader)
{
    utef_allocator allocator;
    if (reader == NULL)
        return;
    allocator = reader->scanner.allocator;
    utef_scan_free(&reader->scanner);
    utef_memory_free(&allocator, reader);
}
