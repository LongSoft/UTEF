// SPDX-License-Identifier: BSD-2-Clause
#include "helpers.h"

#include <cstdio>

int main() {
    struct Test {
        const char* name;
        void (*run)();
    };
    static const Test TESTS[] = {
        {"hardening", test_hardening}, {"forms", test_forms}, {"json", test_json}, {"streams", test_streams},
        {"tree", test_tree}, {"places", test_places}, {"split items", test_split_items}, {"outcome", test_outcome},
        {"run", test_run}, {"changes", test_changes}, {"new names", test_new_names}, {"held", test_held},
        {"limits", test_limits}
    };
    for (const Test& test : TESTS) {
        const unsigned checks = count_of_checks(), failures = count_of_failures();
        test.run();
        std::printf("%-12s %5u checks, %u failed\n", test.name, count_of_checks() - checks,
                    count_of_failures() - failures);
        std::fflush(stdout);
    }
    std::printf("%-12s %5u checks, %u failed\n", "all", count_of_checks(), count_of_failures());
    return count_of_failures() != 0;
}
