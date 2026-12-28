/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef UTEF_SORT_H
#define UTEF_SORT_H

#include "input.h"

/* Sorts the first count numbers, and uses as many behind them. What compares equal keeps its order. The time never
   depends on what a stranger wrote, as it does for some versions of qsort, and compare gets a context, which that of
   qsort has none of */
void utef_sort(uint32_t *U_COUNTED_BY(room) U_NONNULL numbers, size_t room, size_t count,
               int (*U_NONNULL compare)(const void *U_NONNULL context, uint32_t first, uint32_t second),
               const void *U_NONNULL context);

#endif
