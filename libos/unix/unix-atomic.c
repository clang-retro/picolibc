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
 * SPARC V8 (which has no compare-and-swap) for all sizes, on the 68000
 * (which has no compare-and-swap) for the __sync_* calls, and on all CPUs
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
#pragma redefine_extname __atomic_is_lock_free_c __atomic_is_lock_free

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

/* Tells if an object of size bytes at p is lock-free: true for 1, 2, 4
   and 8 bytes at an address that is a multiple of the size. No call
   takes a lock. */
bool
__atomic_is_lock_free_c(size_t size, const volatile void *p)
{
    if (size != 1 && size != 2 && size != 4 && size != 8)
        return false;
    return ((uintptr_t)p & (size - 1)) == 0;
}

/*
 * The __sync_* calls. clang calls them for read-modify-write operations
 * on the 68000. They have the names of builtins, so each C function has
 * the name sync_NAME_N and gets its library name from an assembler label.
 */
#define SYNC_FN(ret, name, n, args)                             \
    ret sync_##name##_##n args __asm__("__sync_" #name "_" #n); \
    ret sync_##name##_##n args

/* Defines __sync_fetch_and_NAME_N: writes expr at p and gives the
   earlier value. */
#define SYNC_RMW(n, type, name, expr)                               \
    SYNC_FN(type, fetch_and_##name, n, (volatile type * p, type v)) \
    {                                                               \
        type old = *p;                                              \
        *p = (expr);                                                \
        return old;                                                 \
    }

/* Defines all the __sync_* calls for N bytes: stype is the signed type
   and type the unsigned type. */
#define SYNC_OPS(n, stype, type)                                                              \
    SYNC_RMW(n, type, add, old + v)                                                           \
    SYNC_RMW(n, type, sub, old - v)                                                           \
    SYNC_RMW(n, type, and, old &v)                                                            \
    SYNC_RMW(n, type, or, old | v)                                                            \
    SYNC_RMW(n, type, xor, old ^ v)                                                           \
    SYNC_RMW(n, type, nand, ~(old & v))                                                       \
    SYNC_RMW(n, stype, min, v < old ? v : old)                                                \
    SYNC_RMW(n, stype, max, v > old ? v : old)                                                \
    SYNC_RMW(n, type, umin, v < old ? v : old)                                                \
    SYNC_RMW(n, type, umax, v > old ? v : old)                                                \
    /* Writes v at p and gives the earlier value. */                                          \
    SYNC_FN(type, lock_test_and_set, n, (volatile type * p, type v))                          \
    {                                                                                         \
        type old = *p;                                                                        \
        *p = v;                                                                               \
        return old;                                                                           \
    }                                                                                         \
    /* Writes 0 at p. */                                                                      \
    SYNC_FN(void, lock_release, n, (volatile type * p))                                       \
    {                                                                                         \
        *p = 0;                                                                               \
    }                                                                                         \
    /* Writes desired at p if p holds expected. Gives the earlier value. */                   \
    SYNC_FN(type, val_compare_and_swap, n, (volatile type * p, type expected, type desired))  \
    {                                                                                         \
        type old = *p;                                                                        \
        if (old == expected)                                                                  \
            *p = desired;                                                                     \
        return old;                                                                           \
    }                                                                                         \
    /* Writes desired at p if p holds expected, and tells if it did. */                       \
    SYNC_FN(bool, bool_compare_and_swap, n, (volatile type * p, type expected, type desired)) \
    {                                                                                         \
        if (*p != expected)                                                                   \
            return false;                                                                     \
        *p = desired;                                                                         \
        return true;                                                                          \
    }

SYNC_OPS(1, int8_t, uint8_t)
SYNC_OPS(2, int16_t, uint16_t)
SYNC_OPS(4, int32_t, uint32_t)
