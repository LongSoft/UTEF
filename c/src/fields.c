/* SPDX-License-Identifier: BSD-2-Clause */
#include "fields.h"

#define NEEDS(name, number, form) {name, number, form, 1, NULL}
#define TAKES(name, number, form) {name, number, form, 0, NULL}
#define NEEDS_ONE_OF(name, number, names) {name, number, FORM_ONE_OF, 1, &names}
#define TAKES_ONE_OF(name, number, names) {name, number, FORM_ONE_OF, 0, &names}

#define FIELDS(line, ...) static const utef_field line[] = {NEEDS("kind", F_KIND, FORM_TEXT), __VA_ARGS__}

/* The form of the first three is checked before anything else, as they say how to read the stream */
#define FIRST_FIELDS NEEDS("format", F_FORMAT, FORM_TEXT), NEEDS("version", F_VERSION, FORM_NUMBER), \
    NEEDS("content", F_CONTENT, FORM_TEXT), TAKES("image", F_IMAGE, FORM_FILE_ID)
#define PROGRAM_FIELDS NEEDS("program", F_PROGRAM, FORM_TEXT), \
    NEEDS("program_version", F_PROGRAM_VERSION, FORM_TEXT)

FIELDS(start, FIRST_FIELDS, PROGRAM_FIELDS);
FIELDS(start_of_tree, FIRST_FIELDS, PROGRAM_FIELDS, TAKES("data", F_DATA, FORM_FILE_ID));
FIELDS(start_of_outcome, FIRST_FIELDS, PROGRAM_FIELDS, TAKES("list", F_LIST, FORM_LIST),
       TAKES("plan", F_PLAN, FORM_TRUE));
FIELDS(start_of_changes, FIRST_FIELDS, TAKES("program", F_PROGRAM, FORM_TEXT),
       TAKES("program_version", F_PROGRAM_VERSION, FORM_TEXT));

FIELDS(end, NEEDS_ONE_OF("exit", F_EXIT, utef_exits), NEEDS("exit_code", F_EXIT_CODE, FORM_NUMBER));
FIELDS(end_of_outcome, NEEDS_ONE_OF("exit", F_EXIT, utef_exits), NEEDS("exit_code", F_EXIT_CODE, FORM_NUMBER),
       TAKES("new_image", F_NEW_IMAGE, FORM_FILE_ID));
FIELDS(end_of_changes, TAKES_ONE_OF("exit", F_EXIT, utef_exits), TAKES("exit_code", F_EXIT_CODE, FORM_NUMBER));

FIELDS(problem, NEEDS("text", F_TEXT, FORM_TEXT));

#define MESSAGE_FIELDS NEEDS_ONE_OF("level", F_LEVEL, utef_levels), NEEDS("code", F_CODE, FORM_CODE), \
    NEEDS("text", F_TEXT, FORM_TEXT), TAKES("item", F_ITEM, FORM_POINTER)
FIELDS(message, MESSAGE_FIELDS);
FIELDS(message_of_run, MESSAGE_FIELDS, TAKES("module", F_MODULE, FORM_FROM_ONE));

FIELDS(item, NEEDS("path", F_PATH, FORM_PATH), NEEDS("place", F_PLACE, FORM_PLACE),
       NEEDS_ONE_OF("type", F_TYPE, utef_types), TAKES("subtype", F_SUBTYPE, FORM_NAME),
       TAKES("number", F_NUMBER, FORM_BYTE), TAKES("guid", F_GUID, FORM_GUID), TAKES("name", F_NAME, FORM_TEXT),
       TAKES("text", F_TEXT, FORM_TEXT), NEEDS("at", F_AT, FORM_NUMBER), NEEDS("header", F_HEADER, FORM_NUMBER),
       NEEDS("body", F_BODY, FORM_NUMBER), TAKES("tail", F_TAIL, FORM_FROM_ONE),
       TAKES("alignment", F_ALIGNMENT, FORM_FROM_ONE), TAKES("packing", F_PACKING, FORM_NAME),
       TAKES("inner", F_INNER, FORM_RANGE), TAKES("image_ranges", F_IMAGE_RANGES, FORM_IMAGE_RANGES),
       TAKES("continues", F_CONTINUES, FORM_POINTER), TAKES("address", F_ADDRESS, FORM_ADDRESS),
       TAKES("microcode", F_MICROCODE, FORM_ADDRESS), TAKES("coverage", F_COVERAGE, FORM_COVERAGE),
       TAKES("info", F_INFO, FORM_TEXT));

FIELDS(change, NEEDS_ONE_OF("do", F_DO, utef_dos), NEEDS("item", F_ITEM, FORM_TARGET),
       TAKES_ONE_OF("part", F_PART, utef_parts), TAKES_ONE_OF("position", F_POSITION, utef_positions),
       TAKES("file", F_FILE, FORM_FILE_NAME), TAKES("sha256", F_SHA256, FORM_SHA256),
       TAKES("size", F_SIZE, FORM_FILE_SIZE), TAKES("bytes", F_BYTES, FORM_BYTES),
       TAKES("patches", F_PATCHES, FORM_PATCHES));

FIELDS(remark, NEEDS_ONE_OF("level", F_LEVEL, utef_remark_levels), NEEDS("text", F_TEXT, FORM_TEXT),
       TAKES("line", F_LINE, FORM_FROM_ONE), TAKES("items", F_ITEMS, FORM_POINTERS));
FIELDS(resolved, NEEDS("line", F_LINE, FORM_FROM_ONE), NEEDS("items", F_ITEMS, FORM_POINTERS));
FIELDS(refusal, NEEDS_ONE_OF("reason", F_REASON, utef_reasons), TAKES_ONE_OF("error", F_ERROR, utef_errors),
       TAKES("missing", F_MISSING, FORM_NUMBER), TAKES("tried", F_TRIED, FORM_THING),
       TAKES("in_the_way", F_IN_THE_WAY, FORM_THING), TAKES("ways_out", F_WAYS_OUT, FORM_TEXT));
FIELDS(question, NEEDS_ONE_OF("risk", F_RISK, utef_risks), NEEDS("text", F_TEXT, FORM_TEXT),
       NEEDS("allowed", F_ALLOWED, FORM_BOOLEAN), TAKES("items", F_ITEMS, FORM_THINGS));
FIELDS(note, NEEDS("text", F_TEXT, FORM_TEXT), TAKES("item", F_ITEM, FORM_POINTER));
FIELDS(log_line, NEEDS_ONE_OF("result", F_RESULT, utef_results), NEEDS("text", F_TEXT, FORM_TEXT),
       TAKES("item", F_ITEM, FORM_POINTER), TAKES("causes", F_CAUSES, FORM_POINTERS),
       TAKES("written", F_WRITTEN, FORM_RANGES), TAKES("packed_size", F_PACKED_SIZE, FORM_FROM_ONE));

FIELDS(module, NEEDS("id", F_ID, FORM_FROM_ONE), NEEDS_ONE_OF("role", F_ROLE, utef_roles),
       TAKES("item", F_ITEM, FORM_POINTER), TAKES("text", F_TEXT, FORM_TEXT),
       TAKES("wanted_for", F_WANTED_FOR, FORM_GUID));
FIELDS(call, NEEDS("module", F_MODULE, FORM_FROM_ONE), NEEDS_ONE_OF("what", F_WHAT, utef_whats),
       NEEDS_ONE_OF("ending", F_ENDING, utef_endings), TAKES("guid", F_GUID, FORM_GUID),
       TAKES("number", F_NUMBER, FORM_NUMBER), TAKES("status", F_STATUS, FORM_ADDRESS),
       TAKES("status_name", F_STATUS_NAME, FORM_NAME), TAKES("address", F_ADDRESS, FORM_ADDRESS),
       TAKES("reason", F_REASON, FORM_TEXT));
FIELDS(interface_line, NEEDS("guid", F_GUID, FORM_GUID), NEEDS_ONE_OF("change", F_CHANGE, utef_interface_changes),
       TAKES("module", F_MODULE, FORM_FROM_ONE), TAKES("provider", F_PROVIDER, FORM_FROM_ONE),
       TAKES("function", F_FUNCTION, FORM_NUMBER), TAKES("times", F_TIMES, FORM_NUMBER));
FIELDS(variable, NEEDS("module", F_MODULE, FORM_FROM_ONE), NEEDS("guid", F_GUID, FORM_GUID),
       NEEDS("name", F_NAME, FORM_TEXT), NEEDS_ONE_OF("change", F_CHANGE, utef_variable_changes),
       TAKES("bytes", F_BYTES, FORM_BYTES_OR_NONE));
FIELDS(handler, NEEDS("module", F_MODULE, FORM_FROM_ONE), NEEDS_ONE_OF("how", F_HOW, utef_hows),
       NEEDS("function", F_FUNCTION, FORM_ADDRESS), TAKES("guid", F_GUID, FORM_GUID),
       TAKES("number", F_NUMBER, FORM_NUMBER));
FIELDS(access_line, NEEDS("module", F_MODULE, FORM_FROM_ONE), NEEDS_ONE_OF("how", F_HOW, utef_access_hows),
       NEEDS_ONE_OF("where", F_WHERE, utef_wheres), NEEDS("address", F_ADDRESS, FORM_ADDRESS),
       NEEDS("size", F_SIZE, FORM_NUMBER), NEEDS("from", F_FROM, FORM_ADDRESS), NEEDS("times", F_TIMES, FORM_NUMBER));
FIELDS(code, NEEDS("value", F_VALUE, FORM_ADDRESS), TAKES("code_type", F_CODE_TYPE, FORM_ADDRESS),
       TAKES("port", F_PORT, FORM_ADDRESS), TAKES("type", F_TYPE, FORM_OLD));
FIELDS(hob, NEEDS("number", F_NUMBER, FORM_TWO_BYTES), NEEDS("bytes", F_BYTES, FORM_BYTES_OR_NONE),
       TAKES("module", F_MODULE, FORM_FROM_ONE), TAKES("type", F_TYPE, FORM_OLD));
FIELDS(service, NEEDS("name", F_NAME, FORM_TEXT), NEEDS("times", F_TIMES, FORM_NUMBER),
       TAKES("module", F_MODULE, FORM_FROM_ONE));
FIELDS(made_up, NEEDS("text", F_TEXT, FORM_TEXT), NEEDS("times", F_TIMES, FORM_NUMBER));
FIELDS(state, NEEDS("boot_mode", F_BOOT_MODE, FORM_ADDRESS),
       NEEDS("ignored_writes", F_IGNORED_WRITES, FORM_NUMBER), TAKES("buffer", F_BUFFER, FORM_BYTES_OR_NONE));

/* Gives the array its count. A macro, as a function would lose the size of the array */
#define RETURN_FIELDS(list) do { \
        utef_fields found; \
        found.fields = list; \
        found.count = sizeof list / sizeof *list; \
        return found; \
    } while (0)

static utef_fields no_fields(void)
{
    const utef_fields none = {NULL, 0};
    return none;
}

static utef_fields fields_of_outcome(uint32_t kind)
{
    switch (kind) {
    case KIND_REMARK: RETURN_FIELDS(remark);
    case KIND_RESOLVED: RETURN_FIELDS(resolved);
    case KIND_REFUSAL: RETURN_FIELDS(refusal);
    case KIND_QUESTION: RETURN_FIELDS(question);
    case KIND_NOTE: RETURN_FIELDS(note);
    case KIND_LOG: RETURN_FIELDS(log_line);
    case KIND_MESSAGE: RETURN_FIELDS(message);
    default: return no_fields();
    }
}

static utef_fields fields_of_run(uint32_t kind)
{
    switch (kind) {
    case KIND_MODULE: RETURN_FIELDS(module);
    case KIND_CALL: RETURN_FIELDS(call);
    case KIND_INTERFACE: RETURN_FIELDS(interface_line);
    case KIND_VARIABLE: RETURN_FIELDS(variable);
    case KIND_HANDLER: RETURN_FIELDS(handler);
    case KIND_ACCESS: RETURN_FIELDS(access_line);
    case KIND_CODE: RETURN_FIELDS(code);
    case KIND_HOB: RETURN_FIELDS(hob);
    case KIND_SERVICE: RETURN_FIELDS(service);
    case KIND_MADE_UP: RETURN_FIELDS(made_up);
    case KIND_STATE: RETURN_FIELDS(state);
    case KIND_MESSAGE: RETURN_FIELDS(message_of_run);
    default: return no_fields();
    }
}

utef_fields utef_fields_of(uint32_t content, uint32_t kind)
{
    if (kind == KIND_PROBLEM)
        RETURN_FIELDS(problem);
    switch (content) {
    case CONTENT_TREE:
        if (kind == KIND_START)
            RETURN_FIELDS(start_of_tree);
        if (kind == KIND_ITEM)
            RETURN_FIELDS(item);
        break;
    case CONTENT_CHANGES:
        if (kind == KIND_START)
            RETURN_FIELDS(start_of_changes);
        if (kind == KIND_END)
            RETURN_FIELDS(end_of_changes);
        if (kind == KIND_CHANGE)
            RETURN_FIELDS(change);
        return no_fields();
    case CONTENT_OUTCOME:
        if (kind == KIND_START)
            RETURN_FIELDS(start_of_outcome);
        if (kind == KIND_END)
            RETURN_FIELDS(end_of_outcome);
        return fields_of_outcome(kind);
    default:
        break;
    }
    if (kind == KIND_START)
        RETURN_FIELDS(start);
    if (kind == KIND_END)
        RETURN_FIELDS(end);
    if (content == CONTENT_RUN)
        return fields_of_run(kind);
    if (kind == KIND_MESSAGE) /* Of a tree or findings */
        RETURN_FIELDS(message);
    return no_fields();
}

static const utef_field range[] = {NEEDS("at", RANGE_AT, FORM_NUMBER), NEEDS("size", RANGE_SIZE, FORM_NUMBER)};
static const utef_field file_id[] = {NEEDS("sha256", ID_SHA256, FORM_SHA256), NEEDS("size", ID_SIZE, FORM_FILE_SIZE)};
static const utef_field list[] = {NEEDS_ONE_OF("form", LIST_FORM, utef_list_forms),
                                  TAKES("sha256", LIST_SHA256, FORM_SHA256)};
static const utef_field coverage[] = {NEEDS_ONE_OF("amount", COVERAGE_AMOUNT, utef_amounts),
                                      NEEDS_ONE_OF("by", COVERAGE_BY, utef_covers),
                                      NEEDS_ONE_OF("result", COVERAGE_RESULT, utef_verdicts)};
static const utef_field pointer[] = {NEEDS("place", POINTER_PLACE, FORM_PLACE),
                                     NEEDS_ONE_OF("type", POINTER_TYPE, utef_types),
                                     TAKES("guid", POINTER_GUID, FORM_GUID), TAKES("path", POINTER_PATH, FORM_PATH)};
static const utef_field thing[] = {TAKES("item", THING_ITEM, FORM_POINTER), TAKES("text", THING_TEXT, FORM_TEXT)};
static const utef_field patch[] = {NEEDS("write", PATCH_WRITE, FORM_DIGITS), TAKES("find", PATCH_FIND, FORM_DIGITS),
                                   TAKES("offset", PATCH_OFFSET, FORM_NUMBER)};
static const utef_field target[] = {
    TAKES("place", TARGET_PLACE, FORM_PLACE), TAKES_ONE_OF("type", TARGET_TYPE, utef_types),
    TAKES("guid", TARGET_GUID, FORM_GUID), TAKES("path", TARGET_PATH, FORM_PATH),
    TAKES("number", TARGET_NUMBER, FORM_BYTE), TAKES("volume", TARGET_VOLUME, FORM_GUID),
    TAKES_ONE_OF("region", TARGET_REGION, utef_regions), TAKES("microcode", TARGET_MICROCODE, FORM_ADDRESS),
    TAKES("which", TARGET_WHICH, FORM_WHICH)};

utef_fields utef_fields_of_object(utef_form form)
{
    switch (form) {
    case FORM_RANGE: RETURN_FIELDS(range);
    case FORM_FILE_ID: RETURN_FIELDS(file_id);
    case FORM_LIST: RETURN_FIELDS(list);
    case FORM_COVERAGE: RETURN_FIELDS(coverage);
    case FORM_POINTER: RETURN_FIELDS(pointer);
    case FORM_THING: RETURN_FIELDS(thing);
    case FORM_PATCHES: RETURN_FIELDS(patch);
    case FORM_TARGET: RETURN_FIELDS(target);
    default: return no_fields();
    }
}

int utef_is_structural(utef_text name)
{
    return utef_text_is(name, "data") || utef_text_is(name, "list") || utef_text_is(name, "plan") ||
           utef_text_is(name, "line") || utef_text_is(name, "new_image") || utef_text_is(name, "image") ||
           utef_text_is(name, "module") || utef_text_is(name, "continues") || utef_text_is(name, "alignment");
}
