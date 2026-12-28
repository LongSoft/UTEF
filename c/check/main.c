/* SPDX-License-Identifier: BSD-2-Clause */
/* utef-check: says what is in the streams of a file. tests/README.md describes the options and the answers */
#include <stdio.h>
#include <string.h>

#include "answer.h"

/* The words of a command line end with a zero. The compiler has to be told so, as it takes char pointers for one
   character otherwise */
#if defined(__null_terminated)
#define WORDS __null_terminated
#else
#define WORDS
#endif

enum { EXIT_GOOD = 0, EXIT_REFUSED_ONE = 1, EXIT_UNUSABLE = 2 };

static int complain(const char *U_NONNULL what)
{
    fprintf(stderr, "utef-check: %s\n", what);
    return EXIT_UNUSABLE;
}

static int complain_about_words(void)
{
    return complain("wrong arguments. It is called with\n"
                    "utef-check [--data FILE] [--tree TREE] [--image FILE] [--list FILE] [--no-image] [--many] STREAM");
}

typedef struct names {
    buffer data;
    buffer tree;
    buffer image;
    buffer list;
    buffer stream;
    int has_no_image;
    int is_many;
} names;

/* Returns 0 if an option is there twice, unknown, or without its file */
static int read_words(names *U_NONNULL n, int argc, char *WORDS U_NONNULL *U_COUNTED_BY(argc) U_NONNULL argv)
{
    int i;
    for (i = 1; i < argc; i++) {
        buffer *to = NULL;
        if (strcmp(argv[i], "--data") == 0)
            to = &n->data;
        else if (strcmp(argv[i], "--tree") == 0)
            to = &n->tree;
        else if (strcmp(argv[i], "--image") == 0)
            to = &n->image;
        else if (strcmp(argv[i], "--list") == 0)
            to = &n->list;
        else if (strcmp(argv[i], "--no-image") == 0)
            n->has_no_image = 1;
        else if (strcmp(argv[i], "--many") == 0)
            n->is_many = 1;
        else if (strncmp(argv[i], "--", 2) == 0)
            return 0;
        else
            to = &n->stream;
        if (to == NULL)
            continue;
        if (to != &n->stream && ++i == argc)
            return 0;
        if (to->size != 0 || strlen(argv[i]) == 0)
            return 0;
        buffer_add_words(to, argv[i]);
        if (to->is_lost)
            return 0;
    }
    return n->stream.size != 0 && !(n->has_no_image && n->image.size != 0);
}

/* Writes what is kept, and forgets it. Returns 0 if that fails */
static int put_out(buffer *U_NONNULL out)
{
    const utef_text text = buffer_text(out);
    const int is_out = text.size == 0 || fwrite(text.bytes, 1, text.size, stdout) == text.size;
    out->size = 0;
    return is_out;
}

/* Reads one file. The answer comes out only when all of it was read */
static int check_one(answer *U_NONNULL a, utef_text name)
{
    int code = EXIT_UNUSABLE;
    switch (answer_stream(a, name)) {
    case ANSWER_FINE: code = a->has_refused ? EXIT_REFUSED_ONE : EXIT_GOOD; break;
    case ANSWER_UNREADABLE: return complain("the stream can't be read");
    case ANSWER_NO_MEMORY: return complain("there is not enough memory");
    case ANSWER_TOO_LONG: return complain("the answer would be too long");
    }
    return put_out(&a->out) ? code : complain("the answer can't be written");
}

/* A file that can't be read has only an empty line. But without memory nothing can be said about any file */
static int check_many(answer *U_NONNULL a, utef_text file_of_names)
{
    buffer list;
    size_t at = 0;
    int code = EXIT_GOOD;
    memset(&list, 0, sizeof list);
    if (!answer_read_all(&list, file_of_names))
        code = complain("the list of names can't be read");
    while (code == EXIT_GOOD && at < list.size) {
        const uint8_t *bytes = list.bytes;
        size_t size = 0;
        utef_text name = {NULL, 0};
        answer_state state;
        while (at + size < list.size && bytes[at + size] != '\n')
            size++;
        if (size != 0) {
            name.bytes = bytes + at;
            name.size = size;
        }
        at += size + 1;
        state = answer_stream(a, name);
        if (state == ANSWER_NO_MEMORY)
            code = complain("there is not enough memory");
        else if (!put_out(&a->out) || putchar('\n') == EOF)
            code = complain("the answer can't be written");
    }
    buffer_free(&list);
    return code;
}

int main(int argc, char *WORDS U_NONNULL *U_COUNTED_BY(argc) U_NONNULL argv)
{
    names n;
    answer a;
    int code = EXIT_GOOD;
    files_start();
    memset(&n, 0, sizeof n);
    memset(&a, 0, sizeof a);
    if (!read_words(&n, argc, argv)) {
        code = complain_about_words();
    } else {
        a.data_name = buffer_text(&n.data);
        if (n.image.size != 0) {
            a.has_image = file_identify(buffer_text(&n.image), &a.image);
            if (!a.has_image)
                code = complain("the image can't be read");
        }
        if (code == EXIT_GOOD && n.tree.size != 0 && answer_load_tree(&a, buffer_text(&n.tree)) != ANSWER_FINE)
            code = complain("the tree can't be used");
        if (code == EXIT_GOOD && n.list.size != 0 && answer_load_list(&a, buffer_text(&n.list)) != ANSWER_FINE)
            code = complain("the list can't be read");
        if (n.has_no_image)
            a.has_image = 0;
        if (code == EXIT_GOOD)
            code = n.is_many ? check_many(&a, buffer_text(&n.stream)) : check_one(&a, buffer_text(&n.stream));
    }
    answer_free(&a);
    buffer_free(&n.data);
    buffer_free(&n.tree);
    buffer_free(&n.image);
    buffer_free(&n.list);
    buffer_free(&n.stream);
    if (fflush(stdout) != 0 || ferror(stdout))
        return complain("the answer can't be written");
    return code;
}
