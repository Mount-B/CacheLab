/*
 * solver.c - Cache Lab Bonus: reverse-engineer an unknown cache.
 *
 * 思路（全部只用 cache_load / cache_store / cache_flush / report）：
 *
 * 1. 块大小 b：清空后读地址 0，再依次读 1,2,4,...；第一个落进下一个块的
 *    偏移量就是块大小，即 b。
 *
 * 2. 写分配 write_allocate：清空后对同一地址写两次。写缺失时若调入该块，
 *    第二次写就是命中（1）；否则仍然是缺失（0）。
 *
 * 3. 总行数 L = 2^s·E：连续加载 K 个块再按顺序读一遍。若 K <= L，则一次
 *    换出都不会发生（每组最多 E 个块），第二遍全部命中；若 K > L，由抽屉
 *    原理至少有一组超过 E 个块、必有换出，第二遍至少一次缺失。这个判据
 *    对 LRU / FIFO / RANDOM 都成立，所以二分 K 就能确定 L。
 *
 * 4. 相联度 E：把块以 2^9 为间隔（对任何 s <= 9 都落在同一组）连续加载
 *    K 个，再读第二遍。K <= E 时全部命中，K = E+1 时必然换出，于是二分
 *    得到 E。再由 s = log2(L / E) 得到 s。
 *
 * 5. 替换策略：把某组填满 E 个块，然后"碰"一下第 0 个块，再插入一个新块
 *    触发换出，最后读第 0 个块：
 *      - LRU：刚碰过，第 0 块是最近使用的，换出的是别人 -> 命中；
 *      - FIFO：第 0 块是最早调入的，正好被换出 -> 缺失；
 *      - RANDOM：第 0 块被换出的概率 1/E，重复多次估计存活概率即可区分。
 *
 * 全程约 10 万次探测，远低于 1e6 的上限。
 */
#include <stdio.h>
#include "solver.h"

#define MAX_LINES 8192          /* 2^9 * 16 */
#define POLICY_TRIALS 400

static int block_bits;          /* 块偏移位数 b */

/* 第 block 个块的首字节地址 */
static uint32_t addr_of(uint32_t block)
{
    return block << block_bits;
}

/*
 * misses_for - 清空后以 stride 为间隔连续加载 k 个块，再按顺序读一遍，
 *              返回第二遍的缺失次数。
 */
static int misses_for(uint32_t stride, int k)
{
    int i;
    int misses = 0;

    cache_flush();
    for (i = 0; i < k; i++)
        (void)cache_load(addr_of((uint32_t)i * stride));
    for (i = 0; i < k; i++)
        if (!cache_load(addr_of((uint32_t)i * stride)))
            misses++;
    return misses;
}

/*
 * largest_fitting - 求最大的 k <= hi 使 misses_for(stride, k) == 0。
 *                   要求调用者保证 misses_for(stride, hi) != 0。
 */
static int largest_fitting(uint32_t stride, int hi)
{
    int lo = 0;
    int bad = hi;
    int mid;

    while (bad - lo > 1) {
        mid = lo + (bad - lo) / 2;
        if (misses_for(stride, mid) == 0)
            lo = mid;
        else
            bad = mid;
    }
    return lo;
}

/* 用"碰一下再换出"的方法统计第 0 个块存活的次数 */
static int survival_count(int s, int E)
{
    uint32_t span = (uint32_t)1 << s;   /* 同组的块间隔 */
    int t, i, hits = 0;

    for (t = 0; t < POLICY_TRIALS; t++) {
        cache_flush();
        for (i = 0; i < E; i++)
            (void)cache_load(addr_of((uint32_t)i * span));
        (void)cache_load(addr_of(0));                   /* 命中，更新替换状态 */
        (void)cache_load(addr_of((uint32_t)E * span));  /* 空块，触发换出 */
        if (cache_load(addr_of(0)))
            hits++;
    }
    return hits;
}

/* 把 L 分解成 2^s * E，返回 s；E 通过指针带回 */
static int factor_lines(int L, int *E_out)
{
    static const int allowed[] = {1, 2, 3, 4, 5, 6, 8, 12, 16};
    int s, e, i;

    for (s = 1; s <= 9; s++) {
        if (L % (1 << s) != 0)
            continue;
        e = L >> s;
        for (i = 0; i < (int)(sizeof(allowed) / sizeof(allowed[0])); i++) {
            if (allowed[i] == e) {
                *E_out = e;
                return s;
            }
        }
    }
    *E_out = 1;
    return 1;
}

void solve(void)
{
    int b, wa, L, E, s, policy;
    int hits;

    /* ---- 1. 块大小 b ---- */
    block_bits = 0;
    b = 0;
    cache_flush();
    (void)cache_load(0);
    while (b < 10 && cache_load((uint32_t)1 << b))
        b++;
    if (b < 3) b = 3;
    if (b > 7) b = 7;
    block_bits = b;

    /* ---- 2. 写分配 ---- */
    cache_flush();
    (void)cache_store(0);
    wa = cache_store(0) ? 1 : 0;

    /* ---- 3. 总行数 L（判据对任何替换策略都成立） ---- */
    L = largest_fitting(1, MAX_LINES + 1);

    /* ---- 4. 相联度 E 与组索引位数 s ---- */
    E = largest_fitting((uint32_t)1 << 9, 17);  /* 间隔 2^9 块：对 s<=9 一定同组 */
    if (E < 1) E = 1;
    if (E > 16) E = 16;
    /* s 由 E 反推：L = 2^s * E，要求 L/E 是 2 的幂；否则退化成按 L 分解 */
    {
        int q = L / E;
        int shift = 0;
        while (q > 1) {
            q >>= 1;
            shift++;
        }
        if ((L / E) == (1 << shift) && (1 << shift) * E == L &&
            shift >= 1 && shift <= 9)
            s = shift;
        else
            s = factor_lines(L, &E);
    }

    /* ---- 5. 替换策略 ---- */
    hits = -1;
    if (E <= 1) {
        policy = POLICY_LRU;    /* E = 1 时策略不计分 */
    } else {
        hits = survival_count(s, E);
        if (hits >= POLICY_TRIALS - 20)
            policy = POLICY_LRU;
        else if (hits <= 8)
            policy = POLICY_FIFO;
        else
            policy = POLICY_RANDOM;
    }

    report(b, s, E, policy, wa);
    printf("probe: L=%d E=%d s=%d b=%d wa=%d policy=%d (survival hits=%d/%d)\n",
           L, E, s, b, wa, policy, hits, POLICY_TRIALS);
}
