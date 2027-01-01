/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2027 clang-retro contributors
 */

/*
 * Compile-time check of the libm word helpers. scripts/check-float-word-order
 * builds this file with -O2 for big- and little-endian targets. The
 * compiler folds each call below into a constant. When a result is
 * wrong, the call to word_order_wrong stays, and its error attribute
 * stops the build. Nothing runs, so no emulator is necessary.
 */

#include "nearest_integer/floor_64.c"
#include "nearest_integer/ceil_64.c"

extern void word_order_wrong(void) __attribute__((error("libm splits a double into the wrong words")));

/*
 * Stop the build when a folded result is not the expected value.
 *
 * got:  the result of the libm call
 * want: the correct result
 */
#define EXPECT(got, want)                  \
    do {                                   \
        if ((got) != (want))               \
            word_order_wrong();            \
    } while (0)

/* The values come from the bug report that found the fault. */
void
check_float_word_order(void)
{
    EXPECT(floor(11.0), 11.0);
    EXPECT(floor(-3.5), -4.0);
    EXPECT(floor(123456.75), 123456.0);
    EXPECT(ceil(-3.5), -3.0);
    EXPECT(ceil(2.25), 3.0);
}
