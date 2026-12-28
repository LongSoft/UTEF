/* SPDX-License-Identifier: BSD-2-Clause */
/* Names that the library doesn't know: the set that keeps them, how they come back, and what the lists say of a type */
#include "test.h"

/* The set */

#define MOST_NAME 40

static utef_text text_of(const uint8_t *U_COUNTED_BY(size) U_NONNULL bytes, size_t size)
{
    utef_text text = {NULL, 0};
    if (size != 0) {
        text.bytes = bytes;
        text.size = size;
    }
    return text;
}

/* Adds a name, and compares with a look at all names before it. Returns whether that says the same */
static int add_name(utef_unknown *U_NONNULL set, utef_text name)
{
    const utef_allocator allocator = {NULL, NULL};
    uint32_t slow = 0, number = UTEF_NONE;
    const uint32_t count = set->count;
    while (slow < count && !utef_text_is(name, utef_unknown_words(set, slow)))
        slow++;
    if (utef_unknown_find(set, name) != (slow == count ? UTEF_NONE : slow))
        return 0;
    if (utef_unknown_add(set, &allocator, name, &number) != FINE || number != slow)
        return 0;
    return set->count == (slow == count ? count + 1 : count) && utef_unknown_find(set, name) == number &&
           utef_text_is(name, utef_unknown_words(set, number));
}

static void test_set(void)
{
    const utef_allocator allocator = {NULL, NULL};
    int round, is_right = 1;
    uint32_t names = 0;
    for (round = 0; round < 60; round++) {
        const uint32_t most = 1 + dice(round % 2 == 0 ? 6 : MOST_NAME), letters = 1 + dice(3);
        uint8_t name[MOST_NAME];
        utef_unknown set;
        int i;
        memset(&set, 0, sizeof set);
        memset(name, 'a', sizeof name);
        CHECK(utef_unknown_find(&set, text_of(name, 1)) == UTEF_NONE);
        for (i = 0; i < 300; i++) {
            const uint32_t size = 1 + dice(most);
            name[dice(size)] = (uint8_t)("abcd"[dice(letters + 1)]);
            is_right = is_right && add_name(&set, text_of(name, size));
        }
        CHECK(utef_unknown_find(&set, text_of(name, 0)) == UTEF_NONE);
        names += set.count;
        utef_unknown_free(&set, &allocator);
    }
    CHECK(is_right && names > 3000);
}

/* Names of one size that differ later and later make a way down with a fork for each of them. A short name doesn't go
   all the way, as it has no bytes to choose a side by */
static void test_long_way(void)
{
    const utef_allocator allocator = {NULL, NULL};
    uint8_t name[MOST_NAME], other[1] = {'b'};
    utef_unknown set;
    size_t i;
    memset(&set, 0, sizeof set);
    memset(name, 'b', sizeof name);
    for (i = 0; i < sizeof name; i++) {
        name[i] = 'c';
        CHECK(add_name(&set, text_of(name, sizeof name)));
        name[i] = 'b';
    }
    CHECK(utef_unknown_find(&set, text_of(name, sizeof name)) == UTEF_NONE);
    CHECK(utef_unknown_find(&set, text_of(other, 1)) == UTEF_NONE);
    for (i = 1; i <= sizeof name; i++)
        CHECK(add_name(&set, text_of(name, i)));
    CHECK(set.count == 2 * MOST_NAME);
    utef_unknown_free(&set, &allocator);
}

/* Names of items */

/* Null is equal to nothing but null */
static int is_word(const char *U_NULLABLE words, const char *U_NULLABLE wanted)
{
    return words == NULL || wanted == NULL ? words == NULL && wanted == NULL : strcmp(words, wanted) == 0;
}

static void test_names_of_items(void)
{
    static const struct {
        const char *U_NONNULL type; /* And the fields behind it */
        const char *U_NONNULL extra;
        const char *U_NONNULL name;
        const char *U_NULLABLE subtype;
        const char *U_NULLABLE packing;
        int knows_type;
        int knows_subtype;
        int knows_packing;
    } cases[] = {
        {"new-type", "", "new-type", NULL, NULL, 0, 0, 0},
        {"new-type\",\"subtype\":\"new-subtype", ",\"packing\":\"new-packing\"", "new-type", "new-subtype",
         "new-packing", 0, 0, 0},
        {"new-type\",\"subtype\":\"new-type", ",\"packing\":\"lzma\"", "new-type", "new-type", "lzma", 0, 0, 1},
        {"new-type\",\"subtype\":\"unknown", ",\"packing\":\"unknown\"", "new-type", "unknown", "unknown", 0, 0, 1},
        {"padding\",\"subtype\":\"new-type", "", "padding", "new-type", NULL, 1, 0, 0},
        {"padding\",\"subtype\":\"unknown", "", "padding", "unknown", NULL, 1, 1, 0},
        {"padding\",\"subtype\":\"padding", "", "padding", "padding", NULL, 1, 0, 0},
        {"free-space\",\"subtype\":\"new-subtype", "", "free-space", "new-subtype", NULL, 1, 0, 0},
        {"unknown", "", "unknown", NULL, NULL, 0, 0, 0},
        {"\\u006eew-type", "", "new-type", NULL, NULL, 0, 0, 0},
        {"new-typ", "", "new-typ", NULL, NULL, 0, 0, 0},
        {"new-type-1", "", "new-type-1", NULL, NULL, 0, 0, 0}};
    enum { COUNT = sizeof cases / sizeof *cases };
    doc d = {NULL, 0, 0};
    utef_tree *tree;
    uint32_t i;
    start(&d, "tree", 1000, "");
    item(&d, "0", "kind-of-image\",\"subtype\":\"new-subtype", 0, 0, 1000, "0+1000", "");
    for (i = 0; i < COUNT; i++) {
        char path[20], place[20];
        print_into(path, sizeof path, "0.%u", (unsigned)i);
        print_into(place, sizeof place, "%u+1", (unsigned)i);
        item(&d, AS_WORDS(path), cases[i].type, (int)i, 0, 1, AS_WORDS(place), cases[i].extra);
    }
    end(&d, "done");
    tree = tree_of(&d);
    CHECK(tree != NULL);
    if (tree != NULL) {
        const utef_item root = utef_tree_item(tree, 0);
        CHECK(is_word(root.type, "kind-of-image") && !root.is_type_known && is_word(root.subtype, "new-subtype"));
        for (i = 0; i < COUNT; i++) {
            const utef_item one = utef_tree_item(tree, 1 + i);
            CHECK(is_word(one.type, cases[i].name) && one.is_type_known == cases[i].knows_type);
            CHECK(is_word(one.subtype, cases[i].subtype) && is_word(one.packing, cases[i].packing));
            CHECK(one.is_subtype_known == cases[i].knows_subtype && one.is_packing_known == cases[i].knows_packing);
        }
    }
    utef_tree_free(tree);
    doc_free(&d);
}

/* The four fields that only some types have come back from every type that is not known */
static void test_fields_of_items(void)
{
    doc d = {NULL, 0, 0};
    utef_tree *tree;
    start(&d, "tree", 100, "");
    item(&d, "0", PADDING, 0, 0, 100, "0+100", "");
    item(&d, "0.0", "new-type\",\"number\":0,\"x-\":\"", 0, 0, 1, "0+1", "");
    item(&d, "0.1", "new-type\",\"microcode\":\"0x0", 1, 0, 1, "1+1", HAS(GUID("1")));
    item(&d, "0.2", "new-type\",\"name\":\"a", 2, 0, 1, "2+1", "");
    end(&d, "done");
    tree = tree_of(&d);
    CHECK(tree != NULL);
    if (tree != NULL) {
        const utef_item first = utef_tree_item(tree, 1), second = utef_tree_item(tree, 2);
        const utef_item third = utef_tree_item(tree, 3);
        CHECK(first.number == 0 && !first.has_guid && !first.has_microcode);
        CHECK(second.number == -1 && second.has_guid && second.guid[3] == 0xa1);
        CHECK(second.has_microcode && second.microcode == 0);
        CHECK(third.number == -1 && !third.has_guid && !third.has_microcode);
    }
    utef_tree_free(tree);
    doc_free(&d);
}

/* Words of reports. They come back in the values of their line */

typedef struct words_said {
    int right;
    int wrong;
} words_said;

static int look_at_words(void *U_NULLABLE context, const utef_line *U_NONNULL line)
{
    static const char *const fields[] = {"reason", "error", "risk", "result", "how", "ending"};
    words_said *said = (words_said *)context;
    uint32_t value;
    size_t i;
    if (strcmp(line->kind, "call") == 0)
        value = utef_json_field(line->json, 0, "ending"); /* Its reason is a text */
    else
        for (i = 0, value = 0; i < sizeof fields / sizeof *fields && value == 0; i++)
            value = utef_json_field(line->json, 0, fields[i]);
    if (value != 0 && utef_text_is(utef_json_text(line->json, value), "new-word"))
        said->right++;
    else if (value != 0)
        said->wrong++;
    return 0;
}

static void test_words_of_reports(void)
{
    words_said said = {0, 0};
    doc d = {NULL, 0, 0};
    utef_options options;
    utef_reader *reader;
    start(&d, "outcome", 64, "");
    doc_add(&d, "{\"kind\":\"refusal\",\"reason\":\"new-word\"}\n");
    doc_add(&d, "{\"kind\":\"question\",\"risk\":\"new-word\",\"text\":\"a\",\"allowed\":true}\n");
    doc_add(&d, "{\"kind\":\"log\",\"result\":\"new-word\",\"text\":\"a\"}\n");
    end(&d, "refused");
    start(&d, "run", 64, "");
    doc_add(&d, "{\"kind\":\"module\",\"id\":1,\"role\":\"main\"}\n");
    doc_add(&d, "{\"kind\":\"handler\",\"module\":1,\"how\":\"new-word\",\"function\":\"0x1\"}\n");
    doc_add(&d, "{\"kind\":\"call\",\"module\":1,\"what\":\"entry\",\"ending\":\"new-word\",\"reason\":\"a\"}\n");
    end(&d, "done");
    EXPECT(&d, &nothing, "outcome; run");
    memset(&options, 0, sizeof options);
    options.call.context = &said;
    options.call.line = look_at_words;
    reader = utef_reader_new(&options);
    CHECK(reader != NULL);
    if (reader == NULL)
        return;
    CHECK(utef_reader_feed(reader, doc_text(&d)) == UTEF_OK && utef_reader_finish(reader) == UTEF_OK);
    CHECK(said.right == 5 && said.wrong == 0);
    utef_reader_free(reader);
    doc_free(&d);
}

/* The lists of types */

/* The rules for fields are those of the types that version 1 was published with, and don't grow with the lists of files
   and the like */
static void test_rules_of_types(void)
{
    uint32_t type, with_number = 0, with_guid = 0, with_microcode = 0, with_subtype = 0, first = 0;
    for (type = 0; type < utef_types.count; type++) {
        const unsigned rules = utef_type_with(type)->rules;
        first += (rules & HAS_RULES) != 0;
        with_number += (rules & HAS_NUMBER) != 0;
        with_guid += (rules & HAS_GUID) != 0;
        with_microcode += (rules & HAS_MICROCODE) != 0;
        with_subtype += (rules & HAS_SUBTYPE) != 0;
        CHECK(rules == 0 || (rules & HAS_RULES) != 0);
    }
    CHECK(first == 196 && with_subtype == 61 && with_number == 2 && with_guid == 3 && with_microcode == 2);
    CHECK(utef_type_with(TYPE_FILE)->rules == (HAS_RULES | HAS_NUMBER | HAS_GUID | HAS_SUBTYPE));
    CHECK(utef_type_with(TYPE_SECTION)->rules == (HAS_RULES | HAS_NUMBER | HAS_GUID | HAS_SUBTYPE));
    CHECK(utef_type_with(TYPE_VOLUME)->rules == (HAS_RULES | HAS_GUID | HAS_SUBTYPE));
    CHECK(utef_type_with(TYPE_INTEL_MICROCODE)->rules == (HAS_RULES | HAS_MICROCODE));
    CHECK(utef_type_with(TYPE_AMD_MICROCODE)->rules == (HAS_RULES | HAS_MICROCODE));
    CHECK(utef_type_with(TYPE_FILE)->is == IS_FILE && utef_type_with(TYPE_SECTION)->is == IS_SECTION);
    CHECK(utef_type_with(TYPE_VOLUME)->is == IS_VOLUME && utef_type_with(TYPE_AMD_MICROCODE)->is == IS_MICROCODE);
    CHECK(utef_type_with(TYPE_INTEL_MICROCODE)->is == IS_MICROCODE && utef_type_with(TYPE_REGION)->is == 0);
    CHECK(utef_type_with(UTEF_NO_NAME)->rules == 0 && utef_type_with(IS_UNKNOWN)->is == 0);
    CHECK(utef_type_with((uint32_t)utef_types.count)->subtypes.count == 0);
}

/* A later type can be a file, a section, a volume or microcode without the fields of these, as no reader refuses that.
   There is nothing to find it by then. It can also have more fields, and is still found by those of what it is. These
   items are put together by hand, as no such type is known today */
static void test_fields_of_later_types(void)
{
    static const uint32_t types[] = {TYPE_PADDING, TYPE_VOLUME, TYPE_FILE, TYPE_SECTION, TYPE_AMD_MICROCODE};
    enum { NONE, OWN, ALL, ROUNDS };
    const uint8_t zeros[UTEF_GUID_SIZE] = {0};
    const utef_allocator allocator = {NULL, NULL};
    const utef_file_id image = image_of_size(0);
    int fields;
    for (fields = NONE; fields < ROUNDS; fields++) {
        utef_tree *tree = utef_tree_new(&allocator, &image);
        size_t i;
        CHECK(tree != NULL);
        if (tree == NULL)
            return;
        for (i = 0; i < sizeof types / sizeof *types; i++) {
            utef_node node;
            memset(&node, 0, sizeof node);
            node.type = types[i];
            node.subtype = node.packing = UTEF_NO_NAME;
            node.parent = i == 0 ? UTEF_NONE : (uint32_t)i - 1;
            node.space = UTEF_NONE;
            node.file = types[i] == TYPE_SECTION ? 2 : UTEF_NONE;
            node.has_guid = types[i] == TYPE_FILE || (types[i] == TYPE_VOLUME && fields == OWN) || fields == ALL;
            node.has_number = types[i] == TYPE_FILE || types[i] == TYPE_SECTION ? fields != NONE : fields == ALL;
            node.has_microcode = types[i] == TYPE_AMD_MICROCODE ? fields != NONE : fields == ALL;
            CHECK(utef_tree_add(tree, &node) == FINE);
        }
        CHECK(utef_tree_index(tree) == FINE && !tree->is_unclear);
        CHECK(utef_tree_select(tree, utef_key_of_file(zeros)).count == 1);
        CHECK(utef_tree_select(tree, utef_key_of_section(zeros, 0)).count == (fields == NONE ? 0 : 1));
        CHECK(utef_tree_select(tree, utef_key_of_volume(zeros)).count == (fields == NONE ? 0 : 1));
        CHECK(utef_tree_select(tree, utef_key_of_microcode(0)).count == (fields == NONE ? 0 : 1));
        utef_tree_free(tree);
    }
}

void test_names(void)
{
    test_set();
    test_long_way();
    test_names_of_items();
    test_fields_of_items();
    test_words_of_reports();
    test_rules_of_types();
    test_fields_of_later_types();
}
