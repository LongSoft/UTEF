/* SPDX-License-Identifier: BSD-2-Clause */
/* The rules for the lines of a run */
#include "reader.h"

static int has(const utef_reader *U_NONNULL r, uint32_t field)
{
    return r->at[field] != 0;
}

static utef_result check_module(utef_reader *U_NONNULL r)
{
    const uint64_t id = utef_number_at(r, r->at[F_ID]);
    if (has(r, F_WANTED_FOR) && utef_name_at(r, r->at[F_ROLE], &utef_roles) != ROLE_NEEDED)
        return utef_refuse(r, "wanted_for stands only with the role needed");
    if (utef_ids_has(&r->modules, id))
        return utef_refuse(r, "another module has this id");
    return utef_ids_add(&r->modules, &r->options.allocator, id);
}

static utef_result check_call(utef_reader *U_NONNULL r)
{
    const uint32_t what = utef_name_at(r, r->at[F_WHAT], &utef_whats);
    const int has_returned = utef_name_at(r, r->at[F_ENDING], &utef_endings) == ENDING_RETURNED;
    if (has(r, F_STATUS) != has_returned || has(r, F_REASON) == has_returned)
        return utef_refuse(r, "a call that returned has a status, and any other a reason instead");
    if (has(r, F_STATUS_NAME) && !has_returned)
        return utef_refuse(r, "status_name stands only with a status");
    if (what == WHAT_ENTRY && (has(r, F_GUID) || has(r, F_NUMBER)))
        return utef_refuse(r, "the call of an entry has no guid and no number");
    if (what == WHAT_NOTIFICATION && !has(r, F_GUID))
        return utef_refuse(r, "a notification needs its guid");
    return FINE;
}

static utef_result check_handler(utef_reader *U_NONNULL r)
{
    const int is_by_guid = utef_name_at(r, r->at[F_HOW], &utef_hows) == HOW_GUID;
    if (has(r, F_GUID) != is_by_guid)
        return utef_refuse(r, "a handler has a guid if it is registered by one, and only then");
    if (is_by_guid && has(r, F_NUMBER))
        return utef_refuse(r, "a handler registered by a guid has no number");
    return FINE;
}

utef_result utef_rules_run(utef_reader *U_NONNULL r, uint32_t kind)
{
    if ((has(r, F_MODULE) && !utef_ids_has(&r->modules, utef_number_at(r, r->at[F_MODULE]))) ||
        (has(r, F_PROVIDER) && !utef_ids_has(&r->modules, utef_number_at(r, r->at[F_PROVIDER]))))
        return utef_refuse(r, "no line before it has named this module");
    switch (kind) {
    case KIND_MODULE: return check_module(r);
    case KIND_CALL: return check_call(r);
    case KIND_HANDLER: return check_handler(r);
    case KIND_CODE:
        if (has(r, F_CODE_TYPE) == has(r, F_PORT))
            return utef_refuse(r, "a code has either code_type or port");
        return FINE;
    case KIND_STATE:
        if (r->stream.has_state)
            return utef_refuse(r, "a run has only one state");
        r->stream.has_state = 1;
        return FINE;
    default: return FINE;
    }
}
