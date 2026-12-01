/*
 * trans.c - Matrix transpose B = A^T
 *
 * Each transpose function must have a prototype of the form:
 * void trans(int M, int N, int A[N][M], int B[M][N]);
 *
 * A transpose function is evaluated by counting the number of misses
 * on a 1KB direct mapped cache with a block size of 32 bytes.
 */
#include <stdio.h>
#include "cachelab.h"

int is_transpose(int M, int N, int A[N][M], int B[M][N]);

/*
 * transpose_submit - Part B.
 *
 * The cache is 32 sets, one line per set, 32-byte blocks, so one block holds
 * eight ints.  For an int matrix of width M, A[i][j] sits in block
 * i*M/8 + j/8 and therefore in set (i*M/8 + j/8) mod 32.
 *
 *   M = 32: a row is 4 blocks, so the eight rows of a tile land in eight
 *           distinct sets (stride 4) and so do the eight rows of B.  Only the
 *           diagonal tile (i == j) makes an A block and a B block share a set;
 *           that one is copied first and transposed in place.
 *   M = 64: a row is 8 blocks and 8*4 = 32, so rows i and i+4 share all their
 *           sets: eight rows only cover four sets, two blocks each.  Working on
 *           four B rows at a time keeps four blocks in flight, and the second
 *           pass walks A backwards so the four A blocks still resident are
 *           hits.  Diagonal tiles cannot avoid the clash at all (A's and B's
 *           sets coincide), so they are done as four 4x4 quadrants.
 *   other:  8x8 tiles with bounds checks; a 61-int row is not block aligned,
 *           so the conflicts are irregular and small tiles are safest.
 */
char transpose_submit_desc[] = "Transpose submission";
void transpose_submit(int M, int N, int A[N][M], int B[M][N])
{
    int i, j, k, c, x;
    int t0, t1, t2, t3, t4, t5, t6, t7;

    if (M == 32 && N == 32) {
        for (i = 0; i < 32; i += 8) {
            for (j = 0; j < 32; j += 8) {
                if (i != j) {
                    for (k = i; k < i + 8; k++) {
                        t0 = A[k][j + 0]; t1 = A[k][j + 1];
                        t2 = A[k][j + 2]; t3 = A[k][j + 3];
                        t4 = A[k][j + 4]; t5 = A[k][j + 5];
                        t6 = A[k][j + 6]; t7 = A[k][j + 7];
                        B[j + 0][k] = t0; B[j + 1][k] = t1;
                        B[j + 2][k] = t2; B[j + 3][k] = t3;
                        B[j + 4][k] = t4; B[j + 5][k] = t5;
                        B[j + 6][k] = t6; B[j + 7][k] = t7;
                    }
                } else {
                    /* Diagonal tile: A row k and B row k share a set.  Copy the
                       tile into B untransposed, then swap inside B: all eight
                       blocks stay resident during the swap phase. */
                    for (k = 0; k < 8; k++) {
                        t0 = A[i + k][j + 0]; t1 = A[i + k][j + 1];
                        t2 = A[i + k][j + 2]; t3 = A[i + k][j + 3];
                        t4 = A[i + k][j + 4]; t5 = A[i + k][j + 5];
                        t6 = A[i + k][j + 6]; t7 = A[i + k][j + 7];
                        B[j + k][i + 0] = t0; B[j + k][i + 1] = t1;
                        B[j + k][i + 2] = t2; B[j + k][i + 3] = t3;
                        B[j + k][i + 4] = t4; B[j + k][i + 5] = t5;
                        B[j + k][i + 6] = t6; B[j + k][i + 7] = t7;
                    }
                    for (k = 0; k < 8; k++) {
                        for (x = k + 1; x < 8; x++) {
                            t0 = B[j + k][i + x];
                            B[j + k][i + x] = B[j + x][i + k];
                            B[j + x][i + k] = t0;
                        }
                    }
                }
            }
        }
    } else if (M == 64 && N == 64) {
        for (i = 0; i < 64; i += 8) {
            for (j = 0; j < 64; j += 8) {
                if (i != j) {
                    for (k = i; k < i + 8; k++) {
                        t0 = A[k][j + 0]; t1 = A[k][j + 1];
                        t2 = A[k][j + 2]; t3 = A[k][j + 3];
                        B[j + 0][k] = t0; B[j + 1][k] = t1;
                        B[j + 2][k] = t2; B[j + 3][k] = t3;
                    }
                    for (k = i + 7; k >= i; k--) {
                        t4 = A[k][j + 4]; t5 = A[k][j + 5];
                        t6 = A[k][j + 6]; t7 = A[k][j + 7];
                        B[j + 4][k] = t4; B[j + 5][k] = t5;
                        B[j + 6][k] = t6; B[j + 7][k] = t7;
                    }
                } else {
                    /* Diagonal tile: A's rows and B's rows live in the same
                       four sets, so eight blocks never fit at once.  Two
                       passes of four B columns keep only four blocks of each
                       family in flight. */
                    for (c = 0; c < 8; c += 4) {
                        for (k = i; k < i + 8; k++) {
                            t0 = A[k][j + c + 0]; t1 = A[k][j + c + 1];
                            t2 = A[k][j + c + 2]; t3 = A[k][j + c + 3];
                            B[j + c + 0][k] = t0; B[j + c + 1][k] = t1;
                            B[j + c + 2][k] = t2; B[j + c + 3][k] = t3;
                        }
                    }
                }
            }
        }
    } else {
        for (j = 0; j < M; j += 8) {
            for (i = 0; i < N; i += 8) {
                for (k = i; k < i + 8 && k < N; k++) {
                    t0 = (j + 0 < M) ? A[k][j + 0] : 0;
                    t1 = (j + 1 < M) ? A[k][j + 1] : 0;
                    t2 = (j + 2 < M) ? A[k][j + 2] : 0;
                    t3 = (j + 3 < M) ? A[k][j + 3] : 0;
                    t4 = (j + 4 < M) ? A[k][j + 4] : 0;
                    t5 = (j + 5 < M) ? A[k][j + 5] : 0;
                    t6 = (j + 6 < M) ? A[k][j + 6] : 0;
                    t7 = (j + 7 < M) ? A[k][j + 7] : 0;
                    if (j + 0 < M) B[j + 0][k] = t0;
                    if (j + 1 < M) B[j + 1][k] = t1;
                    if (j + 2 < M) B[j + 2][k] = t2;
                    if (j + 3 < M) B[j + 3][k] = t3;
                    if (j + 4 < M) B[j + 4][k] = t4;
                    if (j + 5 < M) B[j + 5][k] = t5;
                    if (j + 6 < M) B[j + 6][k] = t6;
                    if (j + 7 < M) B[j + 7][k] = t7;
                }
            }
        }
    }
}

/*
 * trans - A simple baseline transpose function, not optimized for the cache.
 */
char trans_desc[] = "Simple row-wise scan transpose";
void trans(int M, int N, int A[N][M], int B[M][N])
{
    int i, j, tmp;

    for (i = 0; i < N; i++) {
        for (j = 0; j < M; j++) {
            tmp = A[i][j];
            B[j][i] = tmp;
        }
    }
}

/*
 * registerFunctions - This function registers your transpose functions with
 *     the driver.  At runtime the driver evaluates each of the registered
 *     functions and summarizes their performance.
 */
void registerFunctions()
{
    registerTransFunction(transpose_submit, transpose_submit_desc);
    registerTransFunction(trans, trans_desc);
}

/*
 * is_transpose - This helper function checks if B is the transpose of A.
 */
int is_transpose(int M, int N, int A[N][M], int B[M][N])
{
    int i, j;

    for (i = 0; i < N; i++) {
        for (j = 0; j < M; ++j) {
            if (A[i][j] != B[j][i]) {
                return 0;
            }
        }
    }
    return 1;
}
