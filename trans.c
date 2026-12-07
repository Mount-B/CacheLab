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
 * transpose_submit - This is the solution transpose function that you
 *     will be graded on for Part B of the assignment. Do not change
 *     the description string "Transpose submission", as the driver
 *     searches for that string to identify the transpose function to
 *     be graded.
 *
 * 缓存：s=5（32 组）、E=1（直接映射）、b=5（32 字节块 = 8 个 int）。
 *
 * 32x32：一行 32 个 int = 4 个块，所以 A[i][j] 落在组
 *        (A_off/32 + 4*i + j/8) % 32。用 8x8 分块，并把 A 的一整行
 *        （8 个 int，正好一个块）先读进 8 个局部变量，再去写 B 的 8 列。
 *        这样即使 A 的块被 B 的写操作挤出缓存，也不需要再读 A，
 *        只有对角线上那些 8x8 块会出现额外的冲突缺失。
 *
 * 64x64：一行 64 个 int = 8 个块，A[i][j] 落在
 *        (A_off/32 + 8*i + j/8) % 32，同一个 8x8 块里 A 和 B 的块
 *        会两两同组冲突。这里把 8x8 拆成 4 个 4x4 小块：先搬 A 的
 *        上半 4 行，把每行的后 4 个元素暂存到 B 的对应位置，再整体挪到
 *        最终位置，最后处理下半 4 行。
 *
 * 61x67：维度不对齐，直接 16x16 分块（每次仍把 A 的 8 个元素先取到
 *        局部变量里）。
 */
char transpose_submit_desc[] = "Transpose submission";
void transpose_submit(int M, int N, int A[N][M], int B[M][N])
{
    int i, j, ii, jj;
    int v0, v1, v2, v3, v4, v5, v6, v7;

    if (M == 32 && N == 32) {
        for (i = 0; i < 32; i += 8) {
            for (j = 0; j < 32; j += 8) {
                for (ii = i; ii < i + 8; ii++) {
                    v0 = A[ii][j + 0];
                    v1 = A[ii][j + 1];
                    v2 = A[ii][j + 2];
                    v3 = A[ii][j + 3];
                    v4 = A[ii][j + 4];
                    v5 = A[ii][j + 5];
                    v6 = A[ii][j + 6];
                    v7 = A[ii][j + 7];
                    B[j + 0][ii] = v0;
                    B[j + 1][ii] = v1;
                    B[j + 2][ii] = v2;
                    B[j + 3][ii] = v3;
                    B[j + 4][ii] = v4;
                    B[j + 5][ii] = v5;
                    B[j + 6][ii] = v6;
                    B[j + 7][ii] = v7;
                }
            }
        }
    } else if (M == 64 && N == 64) {
        for (i = 0; i < 64; i += 8) {
            for (j = 0; j < 64; j += 8) {
                /* 阶段 1：A[i..i+3][j..j+7] 的 4 行，每行 1 个 A 块 */
                for (ii = i; ii < i + 4; ii++) {
                    v0 = A[ii][j + 0];
                    v1 = A[ii][j + 1];
                    v2 = A[ii][j + 2];
                    v3 = A[ii][j + 3];
                    v4 = A[ii][j + 4];
                    v5 = A[ii][j + 5];
                    v6 = A[ii][j + 6];
                    v7 = A[ii][j + 7];
                    /* 前 4 个直接放到最终位置 */
                    B[j + 0][ii] = v0;
                    B[j + 1][ii] = v1;
                    B[j + 2][ii] = v2;
                    B[j + 3][ii] = v3;
                    /* 后 4 个暂存到 B 的右上方 4x4 块（和左半边同属一个 B 块） */
                    B[j + 0][ii + 4] = v4;
                    B[j + 1][ii + 4] = v5;
                    B[j + 2][ii + 4] = v6;
                    B[j + 3][ii + 4] = v7;
                }
                /* 阶段 2：取回暂存值，同时按“列”取 A 的左下 4x4 块 */
                for (jj = j; jj < j + 4; jj++) {
                    v4 = B[jj][i + 4];
                    v5 = B[jj][i + 5];
                    v6 = B[jj][i + 6];
                    v7 = B[jj][i + 7];
                    v0 = A[i + 4][jj];
                    v1 = A[i + 5][jj];
                    v2 = A[i + 6][jj];
                    v3 = A[i + 7][jj];
                    B[jj][i + 4] = v0;
                    B[jj][i + 5] = v1;
                    B[jj][i + 6] = v2;
                    B[jj][i + 7] = v3;
                    B[jj + 4][i + 0] = v4;
                    B[jj + 4][i + 1] = v5;
                    B[jj + 4][i + 2] = v6;
                    B[jj + 4][i + 3] = v7;
                }
                /* 阶段 3：右下 4x4 块，A 的块和 B 的块都已在缓存里 */
                for (ii = i + 4; ii < i + 8; ii++) {
                    v0 = A[ii][j + 4];
                    v1 = A[ii][j + 5];
                    v2 = A[ii][j + 6];
                    v3 = A[ii][j + 7];
                    B[j + 4][ii] = v0;
                    B[j + 5][ii] = v1;
                    B[j + 6][ii] = v2;
                    B[j + 7][ii] = v3;
                }
            }
        }
    } else {
        /* 61x67 等：16x16 分块，内层把 A 的 8 个元素先读进局部变量 */
        for (i = 0; i < N; i += 16) {
            for (j = 0; j < M; j += 16) {
                for (ii = i; ii < i + 16 && ii < N; ii++) {
                    for (jj = j; jj < j + 16 && jj < M; jj += 8) {
                        v0 = A[ii][jj + 0];
                        v1 = (jj + 1 < M) ? A[ii][jj + 1] : 0;
                        v2 = (jj + 2 < M) ? A[ii][jj + 2] : 0;
                        v3 = (jj + 3 < M) ? A[ii][jj + 3] : 0;
                        v4 = (jj + 4 < M) ? A[ii][jj + 4] : 0;
                        v5 = (jj + 5 < M) ? A[ii][jj + 5] : 0;
                        v6 = (jj + 6 < M) ? A[ii][jj + 6] : 0;
                        v7 = (jj + 7 < M) ? A[ii][jj + 7] : 0;
                        B[jj + 0][ii] = v0;
                        if (jj + 1 < M) B[jj + 1][ii] = v1;
                        if (jj + 2 < M) B[jj + 2][ii] = v2;
                        if (jj + 3 < M) B[jj + 3][ii] = v3;
                        if (jj + 4 < M) B[jj + 4][ii] = v4;
                        if (jj + 5 < M) B[jj + 5][ii] = v5;
                        if (jj + 6 < M) B[jj + 6][ii] = v6;
                        if (jj + 7 < M) B[jj + 7][ii] = v7;
                    }
                }
            }
        }
    }
}

/*
 * You can define additional transpose functions below. We've defined
 * a simple one below to help you get started.
 */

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
 * registerFunctions - This function registers your transpose
 *     functions with the driver.  At runtime, the driver will
 *     evaluate each of the registered functions and summarize their
 *     performance. This is a handy way to experiment with different
 *     transpose strategies.
 */
void registerFunctions()
{
    /* Register your solution function */
    registerTransFunction(transpose_submit, transpose_submit_desc);

    /* Register any additional transpose functions */
    registerTransFunction(trans, trans_desc);

}

/*
 * is_transpose - This helper function checks if B is the transpose of
 *     A. You can check the correctness of your transpose by calling
 *     it before returning from the transpose function.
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
