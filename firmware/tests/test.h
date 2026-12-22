/*
 * test.h - The whole test framework: check something, print the line if it is wrong.
 */
#ifndef TEST_H
#define TEST_H

#include <math.h>
#include <stdio.h>
#include <string.h>

static int test_failures = 0;

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond);    \
            test_failures++;                                             \
        }                                                                \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                            \
    do {                                                                 \
        double a_ = (a), b_ = (b);                                       \
        if (!(fabs(a_ - b_) <= (eps))) {                                 \
            printf("%s:%d: failed: %s is %g, expected %g\n",             \
                   __FILE__, __LINE__, #a, a_, b_);                      \
            test_failures++;                                             \
        }                                                                \
    } while (0)

/* Compares two strings. A NULL is shown as "(none)" and only equals NULL. */
#define CHECK_STR(a, b)                                                  \
    do {                                                                 \
        const char *a_ = (a), *b_ = (b);                                 \
        if ((a_ == NULL) != (b_ == NULL) || (a_ && strcmp(a_, b_) != 0)) {\
            printf("%s:%d: failed: %s is %s, expected %s\n", __FILE__,   \
                   __LINE__, #a, a_ ? a_ : "(none)", b_ ? b_ : "(none)");\
            test_failures++;                                             \
        }                                                                \
    } while (0)

#define TEST_END()                                                       \
    do {                                                                 \
        printf("%s: %s\n", __FILE__, test_failures ? "FAILED" : "ok");   \
        return test_failures != 0;                                       \
    } while (0)

#endif /* TEST_H */
