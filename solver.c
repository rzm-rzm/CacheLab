/*
 * solver.c - Cache Lab Bonus: reverse-engineer a mystery cache.
 *
 * The cache has 2^s sets, E lines per set and 2^b-byte blocks; b is in
 * 3..7, s in 1..9 and E in {1,2,3,4,5,6,8,12,16}.  We may only observe
 * hit/miss on load/store/flush and then call report() once.
 *
 * The probe plan:
 *
 *  1. b: after a flush, load(0) brings in one block.  The first power of
 *     two that misses is exactly the block size, because a smaller offset
 *     still lands in the same block.
 *
 *  2. total capacity C = 2^s * E: loading the blocks 0..K-1 (stride 2^b)
 *     and then reading them again hits for every one of them iff K <= C.
 *     Binary search with that predicate finds C.
 *
 *  3. E == 1?  After a flush, load(0) and load(2^(b+9)); those two blocks
 *     are always in the same set (2^9 is a multiple of 2^s for s <= 9).
 *     Re-reading 0 hits iff the set holds two lines.
 *
 *  4. s (when E >= 2): load K = C/2^t + 1 blocks spaced 2^(b+t) apart and
 *     then re-read the first.  For t < s those blocks cover 2^(s-t) sets,
 *     so set 0 receives E+1 of them and the first is evicted; for t == s
 *     all K = E+1 blocks share one set; for t > s the spacing is a
 *     multiple of 2^(b+s) so only E/2^(t-s)+1 <= E blocks compete and
 *     nothing is evicted.  So s is the largest t that misses.
 *
 *  5. write_allocate: a store to a cold block followed by a load of it
 *     hits iff the store brought the block in.
 *
 *  6. policy: fill one set with E blocks, touch the first one (a hit, which
 *     LRU records but FIFO ignores), load one more block into the set, and
 *     re-read the first.  LRU evicted the second block, FIFO evicted the
 *     first, RANDOM does either.  Repeating the experiment tells them apart.
 */
#include "solver.h"

#define BASE 0x10000u          /* block aligned for every legal b */
#define MAX_PROBES 900000L

static long probes;

static int load_blk(int b, unsigned idx)
{
    probes++;
    return cache_load(BASE + (idx << b));
}

static int store_blk(int b, unsigned idx)
{
    probes++;
    return cache_store(BASE + (idx << b));
}

/* ---- 1. block offset bits ---------------------------------------------- */
static int find_b(void)
{
    int k;

    cache_flush();
    load_blk(0, 0);
    for (k = 1; k < 12; k++) {
        probes++;
        if (!cache_load(BASE + (1u << (k - 1))))
            return k - 1;          /* 2^(k-1) already lives in another block */
    }
    return 11;
}

/* ---- 2. total capacity 2^s * E ----------------------------------------- */
static int fits(int b, int K)
{
    int k;

    cache_flush();
    for (k = 0; k < K; k++)
        load_blk(b, (unsigned)k);
    for (k = 0; k < K; k++)
        if (!load_blk(b, (unsigned)k))
            return 0;
    return 1;
}

static int find_capacity(int b)
{
    int lo, hi, mid;

    hi = 1;
    while (hi < 8192 && fits(b, hi))
        hi <<= 1;
    if (fits(b, 8192))
        return 8192;
    lo = hi >> 1;
    while (lo + 1 < hi) {
        mid = (lo + hi) / 2;
        if (fits(b, mid))
            lo = mid;
        else
            hi = mid;
    }
    return lo;
}

/* ---- 3. direct mapped? -------------------------------------------------- */
static int is_direct(int b)
{
    cache_flush();
    load_blk(b, 0);
    probes++;
    cache_load(BASE + (1u << (b + 9)));
    return !load_blk(b, 0);
}

/* ---- 4. set index bits -------------------------------------------------- */
/*
 * Load K blocks spaced 2^(b+t) apart and then re-read every one of them.
 * Returns 1 only if all of them are still resident.  Reading *all* of them
 * back makes the answer independent of the replacement policy: whenever a
 * set received more than E blocks, at least one of them must have been
 * evicted (pigeonhole), and the re-read of that block shows it.
 */
static int same_set_all_hit(int b, int t, int K)
{
    unsigned step = 1u << (b + t);
    int k;

    cache_flush();
    for (k = 0; k < K; k++) {
        probes++;
        cache_load(BASE + (unsigned)k * step);
    }
    for (k = 0; k < K; k++) {
        probes++;
        if (!cache_load(BASE + (unsigned)k * step))
            return 0;
    }
    return 1;
}

static int find_s(int b, int capacity)
{
    int t, K, best = 0;

    for (t = 1; t <= 9; t++) {
        if (capacity % (1 << t) != 0)
            continue;
        K = capacity / (1 << t) + 1;
        if (K < 2 || K > 20000)
            continue;
        if (!same_set_all_hit(b, t, K))
            best = t;              /* a conflict means t <= s */
    }
    return best;
}

/* ---- 6. replacement policy ---------------------------------------------- */
/* Returns 2 for random, 1 for LRU, 0 for FIFO. */
static int find_policy(int b, int s, int E)
{
    unsigned step = 1u << (b + s);
    int trials = 60 * E, hit = 0, miss = 0, i, k;

    if (trials < 200)
        trials = 200;
    for (i = 0; i < trials; i++) {
        cache_flush();
        for (k = 0; k < E; k++) {
            probes++;
            cache_load(BASE + (unsigned)k * step);
        }
        probes++;
        cache_load(BASE);                       /* touch the oldest block */
        probes++;
        cache_load(BASE + (unsigned)E * step);  /* force one eviction */
        probes++;
        if (cache_load(BASE))
            hit++;
        else
            miss++;
        if (hit && miss)
            return POLICY_RANDOM;   /* both outcomes: random eviction */
        if (probes > MAX_PROBES)
            break;
    }
    return miss ? POLICY_FIFO : POLICY_LRU;
}

/* ---- driver ------------------------------------------------------------- */
void solve(void)
{
    int b, capacity, s, E, policy, wa;

    probes = 0;

    b = find_b();
    capacity = find_capacity(b);

    if (is_direct(b)) {
        /* E = 1, and the capacity is exactly 2^s. */
        s = 0;
        while ((1 << s) < capacity && s < 31)
            s++;
        E = 1;
        policy = POLICY_LRU;         /* not graded when E == 1 */
    } else {
        s = find_s(b, capacity);
        E = capacity >> s;
        if (E < 2)
            E = 2;
        policy = find_policy(b, s, E);
    }

    /* 5. write allocate: store to a cold block, then load it again. */
    cache_flush();
    store_blk(b, 7);
    wa = load_blk(b, 7) ? 1 : 0;

    report(b, s, E, policy, wa);
}
