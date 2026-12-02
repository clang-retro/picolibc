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

#include "local-unix.h"
#include <string.h>
#include <unistd.h>

/*
 * The Data Encryption Standard (FIPS 46): setkey, encrypt and the
 * traditional crypt for passwords. Each bit is one byte, as in the XSI
 * interface of setkey and encrypt.
 */

/* The initial permutation. */
static const unsigned char IP[64] = {
    58, 50, 42, 34, 26, 18, 10, 2, 60, 52, 44, 36, 28, 20, 12, 4,
    62, 54, 46, 38, 30, 22, 14, 6, 64, 56, 48, 40, 32, 24, 16, 8,
    57, 49, 41, 33, 25, 17, 9,  1, 59, 51, 43, 35, 27, 19, 11, 3,
    61, 53, 45, 37, 29, 21, 13, 5, 63, 55, 47, 39, 31, 23, 15, 7,
};

/* The final permutation. */
static const unsigned char FP[64] = {
    40, 8, 48, 16, 56, 24, 64, 32, 39, 7, 47, 15, 55, 23, 63, 31,
    38, 6, 46, 14, 54, 22, 62, 30, 37, 5, 45, 13, 53, 21, 61, 29,
    36, 4, 44, 12, 52, 20, 60, 28, 35, 3, 43, 11, 51, 19, 59, 27,
    34, 2, 42, 10, 50, 18, 58, 26, 33, 1, 41, 9,  49, 17, 57, 25,
};

/* The key permutation, choice 1. */
static const unsigned char PC1[56] = {
    57, 49, 41, 33, 25, 17, 9,  1,  58, 50, 42, 34, 26, 18,
    10, 2,  59, 51, 43, 35, 27, 19, 11, 3,  60, 52, 44, 36,
    63, 55, 47, 39, 31, 23, 15, 7,  62, 54, 46, 38, 30, 22,
    14, 6,  61, 53, 45, 37, 29, 21, 13, 5,  28, 20, 12, 4,
};

/* The key permutation, choice 2. */
static const unsigned char PC2[48] = {
    14, 17, 11, 24, 1,  5,  3,  28, 15, 6,  21, 10,
    23, 19, 12, 4,  26, 8,  16, 7,  27, 20, 13, 2,
    41, 52, 31, 37, 47, 55, 30, 40, 51, 45, 33, 48,
    44, 49, 39, 56, 34, 53, 46, 42, 50, 36, 29, 32,
};

/* The left shifts of the key halves in each round. */
static const unsigned char shifts[16] = { 1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 2, 2, 2, 2, 1 };

/* The expansion. crypt changes a copy of it with the salt. */
static const unsigned char E0[48] = {
    32, 1,  2,  3,  4,  5,  4,  5,  6,  7,  8,  9,
    8,  9,  10, 11, 12, 13, 12, 13, 14, 15, 16, 17,
    16, 17, 18, 19, 20, 21, 20, 21, 22, 23, 24, 25,
    24, 25, 26, 27, 28, 29, 28, 29, 30, 31, 32, 1,
};

/* The permutation after the S-boxes. */
static const unsigned char P[32] = {
    16, 7, 20, 21, 29, 12, 28, 17, 1,  15, 23, 26, 5,  18, 31, 10,
    2,  8, 24, 14, 32, 27, 3,  9,  19, 13, 30, 6,  22, 11, 4,  25,
};

/* The S-boxes. */
static const unsigned char S[8][64] = {
    { 14, 4,  13, 1, 2,  15, 11, 8,  3,  10, 6,  12, 5,  9,  0, 7,
      0,  15, 7,  4, 14, 2,  13, 1,  10, 6,  12, 11, 9,  5,  3, 8,
      4,  1,  14, 8, 13, 6,  2,  11, 15, 12, 9,  7,  3,  10, 5, 0,
      15, 12, 8,  2, 4,  9,  1,  7,  5,  11, 3,  14, 10, 0,  6, 13 },
    { 15, 1,  8,  14, 6,  11, 3,  4,  9,  7, 2,  13, 12, 0, 5,  10,
      3,  13, 4,  7,  15, 2,  8,  14, 12, 0, 1,  10, 6,  9, 11, 5,
      0,  14, 7,  11, 10, 4,  13, 1,  5,  8, 12, 6,  9,  3, 2,  15,
      13, 8,  10, 1,  3,  15, 4,  2,  11, 6, 7,  12, 0,  5, 14, 9 },
    { 10, 0,  9,  14, 6, 3,  15, 5,  1,  13, 12, 7,  11, 4,  2,  8,
      13, 7,  0,  9,  3, 4,  6,  10, 2,  8,  5,  14, 12, 11, 15, 1,
      13, 6,  4,  9,  8, 15, 3,  0,  11, 1,  2,  12, 5,  10, 14, 7,
      1,  10, 13, 0,  6, 9,  8,  7,  4,  15, 14, 3,  11, 5,  2,  12 },
    { 7,  13, 14, 3, 0,  6,  9,  10, 1,  2, 8, 5,  11, 12, 4,  15,
      13, 8,  11, 5, 6,  15, 0,  3,  4,  7, 2, 12, 1,  10, 14, 9,
      10, 6,  9,  0, 12, 11, 7,  13, 15, 1, 3, 14, 5,  2,  8,  4,
      3,  15, 0,  6, 10, 1,  13, 8,  9,  4, 5, 11, 12, 7,  2,  14 },
    { 2,  12, 4,  1,  7,  10, 11, 6,  8,  5,  3,  15, 13, 0, 14, 9,
      14, 11, 2,  12, 4,  7,  13, 1,  5,  0,  15, 10, 3,  9, 8,  6,
      4,  2,  1,  11, 10, 13, 7,  8,  15, 9,  12, 5,  6,  3, 0,  14,
      11, 8,  12, 7,  1,  14, 2,  13, 6,  15, 0,  9,  10, 4, 5,  3 },
    { 12, 1,  10, 15, 9, 2,  6,  8,  0,  13, 3,  4,  14, 7,  5,  11,
      10, 15, 4,  2,  7, 12, 9,  5,  6,  1,  13, 14, 0,  11, 3,  8,
      9,  14, 15, 5,  2, 8,  12, 3,  7,  0,  4,  10, 1,  13, 11, 6,
      4,  3,  2,  12, 9, 5,  15, 10, 11, 14, 1,  7,  6,  0,  8,  13 },
    { 4,  11, 2,  14, 15, 0, 8,  13, 3,  12, 9, 7,  5,  10, 6, 1,
      13, 0,  11, 7,  4,  9, 1,  10, 14, 3,  5, 12, 2,  15, 8, 6,
      1,  4,  11, 13, 12, 3, 7,  14, 10, 15, 6, 8,  0,  5,  9, 2,
      6,  11, 13, 8,  1,  4, 10, 7,  9,  5,  0, 15, 14, 2,  3, 12 },
    { 13, 2,  8,  4, 6,  15, 11, 1,  10, 9,  3,  14, 5,  0,  12, 7,
      1,  15, 13, 8, 10, 3,  7,  4,  12, 5,  6,  11, 0,  14, 9,  2,
      7,  11, 4,  1, 9,  12, 14, 2,  0,  6,  10, 13, 15, 3,  5,  8,
      2,  1,  14, 7, 4,  10, 8,  13, 15, 12, 9,  0,  3,  5,  6,  11 },
};

/* The key schedule that setkey makes. */
static unsigned char KS[16][48];

/* The expansion with the salt of the last crypt. */
static unsigned char E[48];

/* Make the key schedule from key, 64 bits of one byte each. */
void
setkey(const char *key)
{
    unsigned char CD[56], t;
    int           i, j, k;

    for (i = 0; i < 56; i++)
        CD[i] = (unsigned char)(key[PC1[i] - 1] & 1);
    for (i = 0; i < 16; i++) {
        for (k = 0; k < shifts[i]; k++) {
            t = CD[0];
            for (j = 0; j < 27; j++)
                CD[j] = CD[j + 1];
            CD[27] = t;
            t = CD[28];
            for (j = 28; j < 55; j++)
                CD[j] = CD[j + 1];
            CD[55] = t;
        }
        for (j = 0; j < 48; j++)
            KS[i][j] = CD[PC2[j] - 1];
    }
    memcpy(E, E0, sizeof(E));
}

/* Encrypt (edflag 0) or decrypt (edflag 1) the 64-bit block in place,
 * with the key of setkey. */
static void
des_block(unsigned char *block, int edflag)
{
    unsigned char LR[64], preS[48], f[32], t;
    int           i, j, k, r;

    for (j = 0; j < 64; j++)
        LR[j] = block[IP[j] - 1];
    for (i = 0; i < 16; i++) {
        unsigned char *L = LR, *R = LR + 32;
        r = edflag ? 15 - i : i;
        for (j = 0; j < 48; j++)
            preS[j] = R[E[j] - 1] ^ KS[r][j];
        for (j = 0; j < 8; j++) {
            unsigned char *b = preS + 6 * j;
            k = S[j][(b[0] << 5) | (b[5] << 4) | (b[1] << 3) | (b[2] << 2) | (b[3] << 1) | b[4]];
            f[4 * j + 0] = (k >> 3) & 1;
            f[4 * j + 1] = (k >> 2) & 1;
            f[4 * j + 2] = (k >> 1) & 1;
            f[4 * j + 3] = k & 1;
        }
        for (j = 0; j < 32; j++) {
            t = R[j];
            R[j] = L[j] ^ f[P[j] - 1];
            L[j] = t;
        }
    }
    /* Undo the last swap of the halves. */
    for (j = 0; j < 32; j++) {
        t = LR[j];
        LR[j] = LR[32 + j];
        LR[32 + j] = t;
    }
    for (j = 0; j < 64; j++)
        block[j] = LR[FP[j] - 1];
}

/* Encrypt or decrypt block, 64 bits of one byte each, in place. */
void
encrypt(char *block, int edflag)
{
    unsigned char b[64];
    int           i;
    if (!E[0])
        memcpy(E, E0, sizeof(E));
    for (i = 0; i < 64; i++)
        b[i] = (unsigned char)(block[i] & 1);
    des_block(b, edflag);
    for (i = 0; i < 64; i++)
        block[i] = (char)b[i];
}

/* Return the value of a salt or output character. */
static int
ascii64(int c)
{
    if (c > 'Z')
        c -= 6;
    if (c > '9')
        c -= 7;
    return (c - '.') & 0x3f;
}

/* Encrypt the password key with the two-character salt. The result is
 * the salt and 11 characters. */
char *
crypt(const char *key, const char *salt)
{
    static char   out[14];
    char          kb[64];
    unsigned char block[66];
    int           i, j, c;

    memset(kb, 0, sizeof(kb));
    for (i = 0; *key && i < 64; key++) {
        for (j = 0; j < 7; j++, i++)
            kb[i] = (char)((*key >> (6 - j)) & 1);
        i++;
    }
    setkey(kb);
    for (i = 0; i < 2; i++) {
        c = salt[i] ? salt[i] : (i ? out[0] : 'A');
        out[i] = (char)c;
        c = ascii64(c);
        for (j = 0; j < 6; j++) {
            if ((c >> j) & 1) {
                unsigned char t = E[6 * i + j];
                E[6 * i + j] = E[6 * i + j + 24];
                E[6 * i + j + 24] = t;
            }
        }
    }
    memset(block, 0, sizeof(block));
    for (i = 0; i < 25; i++)
        des_block(block, 0);
    for (i = 0; i < 11; i++) {
        c = 0;
        for (j = 0; j < 6; j++)
            c = (c << 1) | block[6 * i + j];
        c += '.';
        if (c > '9')
            c += 7;
        if (c > 'Z')
            c += 6;
        out[i + 2] = (char)c;
    }
    out[13] = '\0';
    memcpy(E, E0, sizeof(E));
    return out;
}
