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
 * mul_submit - This is the solution multiply function that you will be
 *     graded on for Part C of the assignment. Do not change the
 *     description string "Multiply submission", as the driver searches
 *     for that string to identify the multiply function to be graded.
 *     C starts out holding garbage, so every element of C must be written.
 *
 * 缓存：s=5（32 组）、E=1（直接映射）、b=5（32 字节块 = 8 个 int）。
 *
 * 朴素写法里最内层沿列读 B：每读一个 B 元素就要跨过一整行，一个 32 字节
 * 的块只用到一个元素。这里改成 8x8 分块 + 寄存器缓冲：
 *   - 先把 B[k][j..j+7] 的 8 个元素读进 8 个局部变量，再做整行的乘加，
 *     这样 B 的一个块被完整地用满 8 次；
 *   - 外层对 k 也按 8 分块，使 A、B、C 各自的一个块在一段时间内反复命中；
 *   - C 先清零再原地累加（C 的初值是垃圾，必须每个元素都写）。
 */
char mul_submit_desc[] = "Multiply submission";
void mul_submit(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, ii, jj, kk;
    int b0, b1, b2, b3, b4, b5, b6, b7;
    int a;

    for (i = 0; i < N; i += 8) {
        for (j = 0; j < N; j += 8) {
            /* 清零 C 的这一块 */
            for (ii = i; ii < i + 8 && ii < N; ii++)
                for (jj = j; jj < j + 8 && jj < N; jj++)
                    C[ii][jj] = 0;

            /* 对 k 按 8 分块做累加 */
            for (kk = 0; kk < M; kk += 8) {
                for (k = kk; k < kk + 8 && k < M; k++) {
                    /* 把 B 的一整块（8 个 int = 32 字节）读进寄存器 */
                    b0 = B[k][j + 0];
                    b1 = (j + 1 < N) ? B[k][j + 1] : 0;
                    b2 = (j + 2 < N) ? B[k][j + 2] : 0;
                    b3 = (j + 3 < N) ? B[k][j + 3] : 0;
                    b4 = (j + 4 < N) ? B[k][j + 4] : 0;
                    b5 = (j + 5 < N) ? B[k][j + 5] : 0;
                    b6 = (j + 6 < N) ? B[k][j + 6] : 0;
                    b7 = (j + 7 < N) ? B[k][j + 7] : 0;

                    for (ii = i; ii < i + 8 && ii < N; ii++) {
                        a = A[ii][k];
                        C[ii][j + 0] += a * b0;
                        if (j + 1 < N) C[ii][j + 1] += a * b1;
                        if (j + 2 < N) C[ii][j + 2] += a * b2;
                        if (j + 3 < N) C[ii][j + 3] += a * b3;
                        if (j + 4 < N) C[ii][j + 4] += a * b4;
                        if (j + 5 < N) C[ii][j + 5] += a * b5;
                        if (j + 6 < N) C[ii][j + 6] += a * b6;
                        if (j + 7 < N) C[ii][j + 7] += a * b7;
                    }
                }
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
 *     with the driver. At runtime, the driver will evaluate each of
 *     the registered functions and summarize their performance. This
 *     is a handy way to experiment with different multiply strategies.
 */
void registerFunctions()
{
    /* Register your solution function */
    registerMulFunction(mul_submit, mul_submit_desc);

    /* Register any additional multiply functions */
    registerMulFunction(mul, mul_desc);
}

/*
 * is_mul - This helper function checks if C is the product of
 *     A and B. You can check the correctness of your multiply
 *     by calling it before returning from the multiply function.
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
