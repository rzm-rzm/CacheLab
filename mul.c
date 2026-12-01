/*
 * mul.c - Matrix multiply C = A * B
 *
 * Each multiply function must have a prototype of the form:
 * void mul(int M, int N, int A[N][M], int B[M][N], int C[N][N]);
 *
 * A multiply function is evaluated by counting the number of misses
 * on a 1KB direct mapped cache with a block size of 32 bytes.
 */
#include <stdio.h>
#include "cachelab.h"

#ifndef K_BLOCK
#define K_BLOCK 8
#endif
#ifndef COL_BLOCK
#define COL_BLOCK 16
#endif

int is_mul(int M, int N, int A[N][M], int B[M][N], int C[N][N]);

/*
 * mul_submit - This is the solution multiply function that you will be
 *     graded on for Part C of the assignment. Do not change the
 *     description string "Multiply submission", as the driver searches
 *     for that string to identify the multiply function to be graded.
 *     C starts out holding garbage, so every element of C must be written.
 */
char mul_submit_desc[] = "Multiply submission";
void mul_submit(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, kk, y;
    int c[COL_BLOCK - 1];
    int a;

    if (M == 32 && N == 32) {
        /* Fifteen sums stay in locals; the last column accumulates in C.
         * Caching A[i][k] avoids repeated conflict misses in the y loop. */
        for (j = 0; j < 32; j += COL_BLOCK) {
            for (kk = 0; kk < 32; kk += K_BLOCK) {
                for (i = 0; i < 32; i++) {
                    for (y = 0; y < COL_BLOCK - 1; y++) {
                        if (kk == 0)
                            c[y] = 0;
                        else
                            c[y] = C[i][j + y];
                    }
                    if (kk == 0)
                        C[i][j + COL_BLOCK - 1] = 0;
                    for (k = kk; k < kk + K_BLOCK; k++) {
                        a = A[i][k];
                        for (y = 0; y < COL_BLOCK - 1; y++)
                            c[y] += a * B[k][j + y];
                        C[i][j + COL_BLOCK - 1] +=
                            a * B[k][j + COL_BLOCK - 1];
                    }
                    for (y = 0; y < COL_BLOCK - 1; y++)
                        C[i][j + y] = c[y];
                }
            }
        }
    } else {
        /* Correct fallback for dimensions outside the graded case. */
        for (i = 0; i < N; i++) {
            for (j = 0; j < N; j++) {
                c[0] = 0;
                for (k = 0; k < M; k++)
                    c[0] += A[i][k] * B[k][j];
                C[i][j] = c[0];
            }
        }
    }
}

/*
 * mul - A simple baseline multiply function, not optimized for the cache.
 */
char mul_desc[] = "Simple i-j-k multiply";
void mul(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, tmp;

    for (i = 0; i < N; i++) {
        for (j = 0; j < N; j++) {
            tmp = 0;
            for (k = 0; k < M; k++)
                tmp += A[i][k] * B[k][j];
            C[i][j] = tmp;
        }
    }
}

/*
 * registerFunctions - This function registers your multiply functions
 *     with the driver. At runtime, the driver will evaluate each of the
 *     registered functions and summarize their performance. This is a
 *     handy way to experiment with different multiply strategies.
 */
void registerFunctions()
{
    /* Register your solution function */
    registerMulFunction(mul_submit, mul_submit_desc);

    /* Register any additional multiply functions */
    registerMulFunction(mul, mul_desc);
}

/*
 * is_mul - This helper function checks if C is the product of A and B.
 *     You can check the correctness of your multiply by calling it
 *     before returning from the multiply function.
 */
int is_mul(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, num;

    for (i = 0; i < N; i++) {
        for (j = 0; j < N; j++) {
            num = 0;
            for (k = 0; k < M; k++)
                num += A[i][k] * B[k][j];
            if (num != C[i][j])
                return 0;
        }
    }
    return 1;
}
