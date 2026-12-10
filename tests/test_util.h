/* test_util.h - tiny test helpers (same style as the earlier projects). */
#ifndef TEST_UTIL_H
#define TEST_UTIL_H

#include <stdio.h>
#include <string.h>

static int g_checks, g_failures;

#define CHECK(cond) do {                                                    \
        g_checks++;                                                         \
        if (!(cond)) {                                                      \
            g_failures++;                                                   \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
        }                                                                   \
    } while (0)

#define CHECK_INT(a, b) do {                                                \
        long long a_ = (long long)(a), b_ = (long long)(b);                 \
        g_checks++;                                                         \
        if (a_ != b_) {                                                     \
            g_failures++;                                                   \
            printf("  FAIL %s:%d: %s == %lld, expected %lld\n",             \
                   __FILE__, __LINE__, #a, a_, b_);                         \
        }                                                                   \
    } while (0)

#define CHECK_STR(a, b) do {                                                \
        g_checks++;                                                         \
        if (strcmp((a), (b)) != 0) {                                        \
            g_failures++;                                                   \
            printf("  FAIL %s:%d: \"%s\", expected \"%s\"\n",               \
                   __FILE__, __LINE__, (a), (b));                           \
        }                                                                   \
    } while (0)

#define TEST_REPORT(name) (printf("%s: %d checks, %d failed\n",             \
                                  (name), g_checks, g_failures),            \
                           g_failures ? 1 : 0)

#endif
