#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "libfixmath/fix16.h"
extern fix16_t fix16_sqrt_orig(fix16_t);
extern fix16_t fix16_sqrt_cairn(fix16_t);
/* Hand-written C implementation of the same 24-trial algorithm as the Cairn
   source, as a same-algorithm C control. */
static fix16_t c_control_sqrt(fix16_t v) {
    int64_t mag = v < 0 ? -(int64_t)v : (int64_t)v;
    int64_t n = mag * 65536;
    int64_t q = 0;
#define CS_STEP(bit) do { int64_t c = q + (bit); if (c*c <= n) q = c; } while (0)
    CS_STEP(8388608); CS_STEP(4194304); CS_STEP(2097152); CS_STEP(1048576);
    CS_STEP(524288); CS_STEP(262144); CS_STEP(131072); CS_STEP(65536);
    CS_STEP(32768); CS_STEP(16384); CS_STEP(8192); CS_STEP(4096);
    CS_STEP(2048); CS_STEP(1024); CS_STEP(512); CS_STEP(256);
    int64_t partial = q;
    CS_STEP(128); CS_STEP(64); CS_STEP(32); CS_STEP(16);
    CS_STEP(8); CS_STEP(4); CS_STEP(2); CS_STEP(1);
#undef CS_STEP
    int64_t branch = n > partial*partial + 4294901760LL;
    int64_t rem = n - q*q;
    int64_t ans = q;
#ifdef FIXMATH_NO_ROUNDING
    if (branch && rem < 16384) ans = q - 1;
#else
    if (rem > q + (branch ? 16384 : 0)) ans = q + 1;
#endif
    return (fix16_t)(v < 0 ? -ans : ans);
}
static uint64_t rng = 88172645463325252ULL;
static uint64_t xorshift(void) { rng ^= rng << 7; rng ^= rng >> 9; return rng; }
static uint64_t ns(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec; }
static int cmp_u64(const void *a, const void *b) { uint64_t x = *(const uint64_t*)a, y = *(const uint64_t*)b; return x < y ? -1 : x > y; }
int main(void) {
    enum { N = 1 << 22, REPS = 9 };
    int32_t *values = malloc((size_t)N * sizeof(*values));
    for (int i = 0; i < N; i++) values[i] = (int32_t)xorshift();
    /* Bit-exactness against the original over these inputs. */
    for (int i = 0; i < N; i++) {
        if (fix16_sqrt_orig(values[i]) != fix16_sqrt_cairn(values[i]) || fix16_sqrt_orig(values[i]) != c_control_sqrt(values[i])) { printf("mismatch at %d: %d\n", i, values[i]); return 1; }
    }
    typedef fix16_t (*fn_t)(fix16_t);
    fn_t fns[3] = { fix16_sqrt_orig, fix16_sqrt_cairn, c_control_sqrt };
    const char *names[3] = { "orig", "cairn", "c_control" };
    uint64_t t[3][REPS];
    long long sink = 0;
    for (int w = 0; w < 2; w++) for (int j = 0; j < 3; j++) { long long s = 0; for (int i = 0; i < N; i++) s += fns[j](values[i]); sink += s; }
    for (int r = 0; r < REPS; r++) {
        int order[3] = { r % 3, (r + 1) % 3, (r + 2) % 3 };
        for (int k = 0; k < 3; k++) {
            int j = order[k];
            uint64_t a = ns();
            long long s = 0;
            for (int i = 0; i < N; i++) s += fns[j](values[i]);
            uint64_t b = ns();
            t[j][r] = b - a; sink += s;
        }
    }
    printf("sink=%lld\n", sink / 1000);
    for (int j = 0; j < 3; j++) {
        qsort(t[j], REPS, sizeof(uint64_t), cmp_u64);
        printf("%s: median %.3f ms, min %.3f, max %.3f ns/call %.2f\n", names[j], (double)t[j][REPS/2]/1e6, (double)t[j][0]/1e6, (double)t[j][REPS-1]/1e6, (double)t[j][REPS/2]/N);
    }
    printf("all %d random inputs bit-identical\n", N);
    return 0;
}
