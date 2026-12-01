/*
 * solver.c - Starter for Cache Lab Bonus.
 * solve() is called once per mystery cache. See solver.h and README.md.
 */
#include "solver.h"

#define GEOMETRY_MAX_K 17
#define POLICY_TRIALS 512

static unsigned char observed[9][GEOMETRY_MAX_K - 1];
static const int legal_ways[] = {1, 2, 3, 4, 5, 6, 8, 12, 16};

/* Return whether K blocks can all survive in sets selected by stride
 * 2^(b+g).  The answer is independent of the replacement policy. */
static int round_fits(int b, int g, int k)
{
    int n;
    int all_hit = 1;
    uint32_t stride = (uint32_t)1 << (b + g);

    cache_flush();
    for (n = 0; n < k; n++)
        cache_load((uint32_t)n * stride);
    for (n = 0; n < k; n++)
        all_hit &= cache_load((uint32_t)n * stride);
    return all_hit;
}

static void infer_geometry(int b, int *s_out, int *E_out)
{
    int g, k, i, s, E, d;
    int expected, score, best_score = -1;
    int best_s = 1, best_E = 1;

    for (g = 1; g <= 9; g++)
        for (k = 2; k <= GEOMETRY_MAX_K; k++)
            observed[g - 1][k - 2] = (unsigned char)round_fits(b, g, k);

    /* Compare the observations with every legal geometry.  If g < s,
     * the K addresses occupy min(K, 2^(s-g)) sets; otherwise they all
     * occupy one set.  They all survive iff sets * E >= K. */
    for (s = 1; s <= 9; s++) {
        for (i = 0; i < 9; i++) {
            E = legal_ways[i];
            score = 0;
            for (g = 1; g <= 9; g++) {
                for (k = 2; k <= GEOMETRY_MAX_K; k++) {
                    if (g < s) {
                        d = 1 << (s - g);
                        if (d > k)
                            d = k;
                    } else {
                        d = 1;
                    }
                    expected = (d * E >= k);
                    if (observed[g - 1][k - 2] == expected)
                        score++;
                }
            }
            if (score > best_score) {
                best_score = score;
                best_s = s;
                best_E = E;
            }
        }
    }
    *s_out = best_s;
    *E_out = best_E;
}

static int infer_policy(int b, int s, int E)
{
    int trial, n;
    int saw_hit = 0, saw_miss = 0;
    uint32_t stride = (uint32_t)1 << (b + s);

    /* Fill one set, touch block 0, then insert one more block.
     * LRU evicts block 1, so block 0 hits; FIFO evicts block 0, so it
     * misses.  RANDOM eventually produces both outcomes. */
    for (trial = 0; trial < POLICY_TRIALS; trial++) {
        cache_flush();
        for (n = 0; n < E; n++)
            cache_load((uint32_t)n * stride);
        cache_load(0);
        cache_load((uint32_t)E * stride);
        if (cache_load(0))
            saw_hit = 1;
        else
            saw_miss = 1;
        if (saw_hit && saw_miss)
            return POLICY_RANDOM;
    }
    return saw_hit ? POLICY_LRU : POLICY_FIFO;
}

void solve(void)
{
    int b = 0, s, E, policy, write_allocate;

    /* The first power-of-two offset outside block 0 reveals its size. */
    cache_flush();
    cache_load(0);
    while (b < 8 && cache_load((uint32_t)1 << b))
        b++;

    infer_geometry(b, &s, &E);

    cache_flush();
    cache_store(0);
    write_allocate = cache_load(0);

    if (E == 1)
        policy = POLICY_LRU; /* Ignored for a direct-mapped cache. */
    else
        policy = infer_policy(b, s, E);

    report(b, s, E, policy, write_allocate);
}
