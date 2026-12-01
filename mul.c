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

int is_mul(int M, int N, int A[N][M], int B[M][N], int C[N][N]);

/*
 * mul_submit - Part C.
 *
 * A, B and C are 32x32 ints behind a 32-set, one-way, 32-byte cache, so
 * A[i][k] lives in set 4i + k/8 and C[i][j] in set 4i + j/8: A's block for
 * column chunk kk and C's block for chunk jj alias whenever kk == jj, and a
 * plain i-k-j loop makes them evict each other over and over.
 *
 * Keeping one row of C in registers (c[8]) and staging A's eight values
 * (a[8]) before B is touched removes that alternation: A is read once per
 * row and C's block never has to be reloaded.  What is left is B, which is
 * swept once per row of C -- 32 blocks per (row, 8-column block).
 */
char mul_submit_desc[] = "Multiply submission";
void mul_submit(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, kk, x;
    int c[8];
    int a[8];

    for (i = 0; i < N; i++)
        for (j = 0; j < N; j += 8) {
            for (x = 0; x < 8 && j + x < N; x++)
                c[x] = 0;
            for (kk = 0; kk < M; kk += 8) {
                for (k = 0; k < 8 && kk + k < M; k++)
                    a[k] = A[i][kk + k];
                for (k = 0; k < 8 && kk + k < M; k++)
                    for (x = 0; x < 8 && j + x < N; x++)
                        c[x] += a[k] * B[kk + k][j + x];
            }
            for (x = 0; x < 8 && j + x < N; x++)
                C[i][j + x] = c[x];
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
 *     with the driver.
 */
void registerFunctions()
{
    registerMulFunction(mul_submit, mul_submit_desc);
    registerMulFunction(mul, mul_desc);
}

/*
 * is_mul - This helper function checks if C is the product of A and B.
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
