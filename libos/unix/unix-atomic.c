/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2026 clang-retro contributors
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials provided
 *    with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
 * STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED
 * OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * The atomic operations that the CPU cannot do in one instruction. clang
 * calls these functions for them: on a 386 or i486 for 64-bit values, on
 * SPARC V8 (which has no compare-and-swap) for all sizes, and on all CPUs
 * for the generic calls on values of other sizes.
 *
 * The threads of the library are cooperative (unix-pthread.c, and
 * thread.c for 32-bit DOS), or the system has one thread only. No other
 * thread runs during a call, so a plain operation is atomic. Do not use
 * these operations on a value that a signal handler or an interrupt
 * handler also changes.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* The generic calls have the names of builtins, so the C functions get
   other names here. */
#pragma redefine_extname __atomic_load_c __atomic_load
#pragma redefine_extname __atomic_store_c __atomic_store
#pragma redefine_extname __atomic_exchange_c __atomic_exchange
#pragma redefine_extname __atomic_compare_exchange_c __atomic_compare_exchange

/* Defines a FETCH_OP function: __atomic_fetch_NAME_N applies OP with v to
   the value at p and gives the earlier value. */
#define FETCH_OP(n, type, name, expr)                                     \
    type __atomic_fetch_##name##_##n(volatile void *p, type v, int order) \
    {                                                                     \
        type old = *(volatile type *)p;                                   \
        (void)order;                                                      \
        *(volatile type *)p = (expr);                                     \
        return old;                                                       \
    }

/* Defines the atomic operations on values of n bytes, of the type TYPE:
   load, store, exchange, compare-exchange and the fetch operations. */
#define SIZED_OPS(n, type)                                                                        \
    /* Gives the value at p. */                                                                   \
    type __atomic_load_##n(const volatile void *p, int order)                                     \
    {                                                                                             \
        (void)order;                                                                              \
        return *(const volatile type *)p;                                                         \
    }                                                                                             \
    /* Writes the value v at p. */                                                                \
    void __atomic_store_##n(volatile void *p, type v, int order)                                  \
    {                                                                                             \
        (void)order;                                                                              \
        *(volatile type *)p = v;                                                                  \
    }                                                                                             \
    /* Writes v at p and gives the earlier value. */                                              \
    type __atomic_exchange_##n(volatile void *p, type v, int order)                               \
    {                                                                                             \
        type old = *(volatile type *)p;                                                           \
        (void)order;                                                                              \
        *(volatile type *)p = v;                                                                  \
        return old;                                                                               \
    }                                                                                             \
    /* Writes desired at p if p holds *expected, and tells if it did. Else                        \
       writes the value at p to *expected. */                                                     \
    bool __atomic_compare_exchange_##n(volatile void *p, void *expected, type desired, bool weak, \
                                       int success, int failure)                                  \
    {                                                                                             \
        type old = *(volatile type *)p;                                                           \
        bool same = old == *(type *)expected;                                                     \
        (void)weak;                                                                               \
        (void)success;                                                                            \
        (void)failure;                                                                            \
        if (same)                                                                                 \
            *(volatile type *)p = desired;                                                        \
        else                                                                                      \
            *(type *)expected = old;                                                              \
        return same;                                                                              \
    }                                                                                             \
    FETCH_OP(n, type, add, old + v)                                                               \
    FETCH_OP(n, type, sub, old - v)                                                               \
    FETCH_OP(n, type, and, old &v)                                                                \
    FETCH_OP(n, type, or, old | v)                                                                \
    FETCH_OP(n, type, xor, old ^ v)                                                               \
    FETCH_OP(n, type, nand, ~(old & v))

SIZED_OPS(1, uint8_t)
SIZED_OPS(2, uint16_t)
SIZED_OPS(4, uint32_t)
SIZED_OPS(8, uint64_t)

/* The generic calls, for objects of any size. */

/* Copies size bytes from src to dest. */
void
__atomic_load_c(size_t size, const volatile void *src, void *dest, int order)
{
    (void)order;
    memcpy(dest, (const void *)src, size);
}

/* Copies size bytes from src to dest. */
void
__atomic_store_c(size_t size, volatile void *dest, void *src, int order)
{
    (void)order;
    memcpy((void *)dest, src, size);
}

/* Writes val at p and copies the earlier bytes to old. */
void
__atomic_exchange_c(size_t size, volatile void *p, void *val, void *old, int order)
{
    (void)order;
    memcpy(old, (const void *)p, size);
    memcpy((void *)p, val, size);
}

/* Writes desired at p if p holds the bytes at expected, and tells if it
   did. Else copies the bytes at p to expected. */
bool
__atomic_compare_exchange_c(size_t size, volatile void *p, void *expected, void *desired,
                            int success, int failure)
{
    bool same = memcmp((const void *)p, expected, size) == 0;
    (void)success;
    (void)failure;
    if (same)
        memcpy((void *)p, desired, size);
    else
        memcpy(expected, (const void *)p, size);
    return same;
}
