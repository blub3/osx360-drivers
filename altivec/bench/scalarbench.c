/*
 * scalarbench.c: one scalar test program for the G5 and the Xbox. Built once on the G5 for ppc with
 * the 10.4u SDK and -mcpu=G3, so it holds no AltiVec and no 64-bit instruction, and runs unchanged on
 * Leopard (the G5) and Tiger (the Xbox, which reports no vector unit). No library call inside a timed
 * part (no memcpy, memset, bzero, sqrt, sin).
 *
 *   scalarbench [-t N] [-r REPS] [-q]
 *     -t N   the second mode runs N threads at once, each with the same work as the single thread
 *     -r     repetitions per test and mode (default 3; the best counts)
 *     -q     an eighth of the work (a check of the program, not a measurement)
 *
 * Nine tests, each a fixed amount of work with a checksum (the same on every machine and every run):
 *   int-alu    xorshift and LCG, a dependent integer chain
 *   int-crc    table CRC-32 over 64 KiB, repeated (loads and integer, in cache)
 *   int-sort   heapsort of 64 Ki words, refilled each time (branches, 256 KiB)
 *   fp-mm      double matrix product 96x96 (216 KiB per thread)
 *   fp-xform   single precision 4x4 transform of 4096 vertices, repeated (a game's vertex work)
 *   fp-mandel  double Mandelbrot iterations (a dependent floating-point chain)
 *   mem-read   sum over 16 MiB per thread (beyond every cache)
 *   mem-write  stores over 16 MiB per thread
 *   mem-chase  dependent loads around one random cycle over 8 MiB per thread (memory latency)
 * Output lines: I (machine), R (one run: test, threads, rep, ms, checksum), S (test, best ms with 1 and
 * with N threads, N x t1 / tN), C (checksum agreement), Z (total seconds).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include <sys/time.h>
#include <sys/types.h>
#ifdef __APPLE__
#include <sys/sysctl.h>
#endif

static int Q = 1;      /* work divisor: 8 with -q */

#define BUF_WORDS   (4u << 20)          /* 16 MiB */
#define CHASE_WORDS (2u << 20)          /* 8 MiB */
#define SORT_N      (64u << 10)
#define CRC_BYTES   (64u << 10)
#define MM_N        96
#define XF_N        4096

typedef struct {
    uint32_t *buf, *chase, *sortv, crct[256];
    unsigned char *crcb;
    double *A, *B, *C;
    float *v0, *v1, *vinit;
} ctx_t;

static uint32_t lcg(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s; }

static uint32_t mixd(double d)
{
    union { double d; uint32_t w[2]; } u;
    u.d = d;
    return u.w[0] * 2654435761u ^ u.w[1];
}

static uint32_t t_int_alu(ctx_t *c)
{
    uint32_t x = 0x12345678u, y = 0x9abcdef0u, s = 0, i, n = 80000000u / Q;
    (void)c;
    for (i = 0; i < n; i++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        y = y * 1664525u + 1013904223u;
        s += (x ^ y) >> (y & 7);
    }
    return s ^ x ^ y;
}

static uint32_t t_int_crc(ctx_t *c)
{
    uint32_t crc = 0xffffffffu, r, i, reps = 2000 / Q;
    for (r = 0; r < reps; r++)
        for (i = 0; i < CRC_BYTES; i++)
            crc = c->crct[(crc ^ c->crcb[i]) & 0xff] ^ (crc >> 8);
    return crc;
}

static void sift(uint32_t *a, uint32_t start, uint32_t end)
{
    uint32_t root = start;
    while (2 * root + 1 <= end) {
        uint32_t ch = 2 * root + 1, sw = root;
        if (a[sw] < a[ch]) sw = ch;
        if (ch + 1 <= end && a[sw] < a[ch + 1]) sw = ch + 1;
        if (sw == root) return;
        { uint32_t t = a[root]; a[root] = a[sw]; a[sw] = t; }
        root = sw;
    }
}

static uint32_t t_int_sort(ctx_t *c)
{
    uint32_t r, i, s = 0, seed = 1, reps = 32 / Q, *a = c->sortv;
    for (r = 0; r < reps; r++) {
        for (i = 0; i < SORT_N; i++) a[i] = lcg(&seed);
        for (i = SORT_N / 2; i-- > 0;) sift(a, i, SORT_N - 1);
        for (i = SORT_N - 1; i > 0; i--) {
            uint32_t t = a[0]; a[0] = a[i]; a[i] = t;
            sift(a, 0, i - 1);
        }
        for (i = 1; i < SORT_N; i++) if (a[i - 1] > a[i]) return 0xdeadu;
        for (i = 0; i < SORT_N; i += 97) s += a[i] * (i + 1);
    }
    return s;
}

static uint32_t t_fp_mm(ctx_t *c)
{
    int r, i, j, k, reps = 320 / Q;
    double *A = c->A, *B = c->B, *C = c->C, tr = 0;
    for (r = 0; r < reps; r++) {
        for (i = 0; i < MM_N * MM_N; i++) C[i] = 0;
        for (i = 0; i < MM_N; i++)
            for (k = 0; k < MM_N; k++) {
                double a = A[i * MM_N + k];
                double *bk = B + k * MM_N, *ci = C + i * MM_N;
                for (j = 0; j < MM_N; j++) ci[j] += a * bk[j];
            }
        for (i = 0; i < MM_N; i++) tr += C[i * MM_N + i];
    }
    return mixd(tr);
}

static uint32_t t_fp_xform(ctx_t *c)
{
    /* rotations by (0.8, 0.6) in the xy and the zw planes: the vertices stay bounded */
    static const float M[16] = { 0.8f, -0.6f, 0, 0,  0.6f, 0.8f, 0, 0,  0, 0, 0.8f, -0.6f,  0, 0, 0.6f, 0.8f };
    int r, v, reps = 4000 / Q;
    float *in = c->v0, *out = c->v1, *t;
    double s = 0;
    for (v = 0; v < XF_N * 4; v++) in[v] = c->vinit[v];      /* every run starts from the same vertices */
    for (r = 0; r < reps; r++) {
        for (v = 0; v < XF_N; v++) {
            const float *p = in + 4 * v;
            float *o = out + 4 * v;
            o[0] = M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + M[3] * p[3];
            o[1] = M[4] * p[0] + M[5] * p[1] + M[6] * p[2] + M[7] * p[3];
            o[2] = M[8] * p[0] + M[9] * p[1] + M[10] * p[2] + M[11] * p[3];
            o[3] = M[12] * p[0] + M[13] * p[1] + M[14] * p[2] + M[15] * p[3];
        }
        s += out[4 * (r % XF_N)];
        t = in; in = out; out = t;
    }
    return mixd(s);
}

static uint32_t t_fp_mandel(ctx_t *c)
{
    int px, py, it, W = 320, H = 160, maxit = 12000 / Q;
    uint32_t total = 0;
    (void)c;
    for (py = 0; py < H; py++)
        for (px = 0; px < W; px++) {
            double cr = -2.0 + 2.6 * px / W, ci = -1.2 + 2.4 * py / (160.0), zr = 0, zi = 0;
            for (it = 0; it < maxit; it++) {
                double zr2 = zr * zr, zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) break;
                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
            }
            total += it;
        }
    return total;
}

static uint32_t t_mem_read(ctx_t *c)
{
    uint32_t r, i, s0 = 0, s1 = 0, s2 = 0, s3 = 0, reps = 48 / Q;
    const uint32_t *b = c->buf;
    for (r = 0; r < reps; r++)
        for (i = 0; i < BUF_WORDS; i += 4) {
            s0 += b[i]; s1 += b[i + 1]; s2 += b[i + 2]; s3 += b[i + 3];
        }
    return s0 ^ (s1 << 1) ^ (s2 << 2) ^ (s3 << 3);
}

static uint32_t t_mem_write(ctx_t *c)
{
    uint32_t r, i, reps = 48 / Q, s = 0;
    uint32_t *b = c->buf;
    for (r = 0; r < reps; r++) {
        uint32_t v = r * 0x01010101u;
        for (i = 0; i < BUF_WORDS; i += 4) {
            b[i] = v; b[i + 1] = v + 1; b[i + 2] = v + 2; b[i + 3] = v + 3;
        }
        s += b[(r * 7919u) % BUF_WORDS];
    }
    return s;
}

static uint32_t t_mem_chase(ctx_t *c)
{
    uint32_t i, p = 0, n = 3000000u / Q;
    const uint32_t *ch = c->chase;
    for (i = 0; i < n; i++) p = ch[p];
    return p;
}

typedef uint32_t (*test_fn)(ctx_t *);
static const struct { const char *name; test_fn fn; } TESTS[] = {
    { "int-alu", t_int_alu }, { "int-crc", t_int_crc }, { "int-sort", t_int_sort },
    { "fp-mm", t_fp_mm }, { "fp-xform", t_fp_xform }, { "fp-mandel", t_fp_mandel },
    { "mem-read", t_mem_read }, { "mem-write", t_mem_write }, { "mem-chase", t_mem_chase },
};
#define NTESTS (int)(sizeof(TESTS) / sizeof(TESTS[0]))

static double now(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec / 1e6;
}

static void *xmalloc(size_t n)
{
    void *p = malloc(n);
    if (!p) { fprintf(stderr, "scalarbench: no memory for %lu bytes\n", (unsigned long)n); exit(2); }
    return p;
}

static void setup(ctx_t *c, uint32_t seed)
{
    uint32_t i, j, k, s = seed;
    c->buf = xmalloc(BUF_WORDS * 4);
    for (i = 0; i < BUF_WORDS; i++) c->buf[i] = lcg(&s);
    c->chase = xmalloc(CHASE_WORDS * 4);
    for (i = 0; i < CHASE_WORDS; i++) c->chase[i] = i;
    for (i = CHASE_WORDS - 1; i > 0; i--) {            /* Sattolo: one cycle through every word */
        uint32_t t;
        j = lcg(&s) % i;
        t = c->chase[i]; c->chase[i] = c->chase[j]; c->chase[j] = t;
    }
    c->sortv = xmalloc(SORT_N * 4);
    for (i = 0; i < SORT_N; i++) c->sortv[i] = 0;
    for (i = 0; i < 256; i++) {
        uint32_t r = i;
        for (k = 0; k < 8; k++) r = (r & 1) ? (r >> 1) ^ 0xedb88320u : r >> 1;
        c->crct[i] = r;
    }
    c->crcb = xmalloc(CRC_BYTES);
    s = 7;
    for (i = 0; i < CRC_BYTES; i++) c->crcb[i] = (unsigned char)(lcg(&s) >> 24);
    c->A = xmalloc(MM_N * MM_N * sizeof(double));
    c->B = xmalloc(MM_N * MM_N * sizeof(double));
    c->C = xmalloc(MM_N * MM_N * sizeof(double));
    s = 11;
    for (i = 0; i < MM_N * MM_N; i++) {
        c->A[i] = (double)(lcg(&s) >> 16) / 65536.0 / MM_N;
        c->B[i] = (double)(lcg(&s) >> 16) / 65536.0;
        c->C[i] = 0;
    }
    c->v0 = xmalloc(XF_N * 4 * sizeof(float));
    c->v1 = xmalloc(XF_N * 4 * sizeof(float));
    c->vinit = xmalloc(XF_N * 4 * sizeof(float));
    s = 13;
    for (i = 0; i < XF_N * 4; i++) {
        c->vinit[i] = (float)(lcg(&s) >> 20) / 4096.0f - 0.5f;
        c->v0[i] = c->v1[i] = 0;
    }
}

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int ready, go;

typedef struct { ctx_t *c; test_fn fn; uint32_t sum; } job_t;

static void *worker(void *arg)
{
    job_t *j = arg;
    pthread_mutex_lock(&mu);
    ready++;
    pthread_cond_broadcast(&cv);
    while (!go) pthread_cond_wait(&cv, &mu);
    pthread_mutex_unlock(&mu);
    j->sum = j->fn(j->c);
    return NULL;
}

/* Runs fn on n threads at once; returns milliseconds from the start signal to the last join. */
static double run(int n, test_fn fn, ctx_t *ctx, uint32_t *sums)
{
    pthread_t th[16];
    job_t jobs[16];
    double t0, t1;
    int i;
    ready = 0; go = 0;
    for (i = 0; i < n; i++) {
        jobs[i].c = &ctx[i]; jobs[i].fn = fn; jobs[i].sum = 0;
        if (pthread_create(&th[i], NULL, worker, &jobs[i]) != 0) { fprintf(stderr, "pthread_create\n"); exit(2); }
    }
    pthread_mutex_lock(&mu);
    while (ready < n) pthread_cond_wait(&cv, &mu);
    t0 = now();
    go = 1;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mu);
    for (i = 0; i < n; i++) pthread_join(th[i], NULL);
    t1 = now();
    for (i = 0; i < n; i++) sums[i] = jobs[i].sum;
    return (t1 - t0) * 1000.0;
}

static void info(const char *name)
{
#ifndef __APPLE__
    printf("I\t%s\t-\n", name);
#else
    char buf[256];
    size_t len = sizeof(buf);
    if (sysctlbyname(name, buf, &len, NULL, 0) != 0) { printf("I\t%s\t-\n", name); return; }
    if (len == 4) printf("I\t%s\t%u\n", name, *(uint32_t *)buf);
    else if (len == 8) printf("I\t%s\t%llu\n", name, *(unsigned long long *)buf);
    else { buf[len < sizeof(buf) ? len : sizeof(buf) - 1] = 0; printf("I\t%s\t%s\n", name, buf); }
#endif
}

int main(int argc, char **argv)
{
    int n = 2, reps = 3, i, t, r, bad = 0;
    ctx_t *ctx;
    double T0 = now();
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-t") && i + 1 < argc) n = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-r") && i + 1 < argc) reps = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-q")) Q = 8;
        else { fprintf(stderr, "usage: scalarbench [-t N] [-r REPS] [-q]\n"); return 2; }
    }
    if (n < 1 || n > 16 || reps < 1) return 2;
    info("hw.model"); info("hw.machine"); info("hw.ncpu"); info("hw.availcpu"); info("hw.cpufrequency");
    info("hw.busfrequency"); info("hw.tbfrequency"); info("hw.l1dcachesize"); info("hw.l2cachesize");
    info("hw.memsize"); info("hw.physmem"); info("hw.vectorunit"); info("hw.optional.altivec");
    info("kern.osrelease"); info("kern.osversion");
    printf("I\tthreads\t%d\nI\treps\t%d\nI\tquick\t%d\n", n, reps, Q != 1);
    ctx = xmalloc(n * sizeof(ctx_t));
    for (i = 0; i < n; i++) setup(&ctx[i], 1);      /* the same data in every thread */
    printf("I\tsetup_s\t%.2f\n", now() - T0);
    fflush(stdout);
    for (t = 0; t < NTESTS; t++) {
        double best1 = 1e30, bestn = 1e30;
        uint32_t ref = 0, sums[16];
        int first = 1, mode;
        for (mode = 0; mode < 2; mode++) {
            int th = mode ? n : 1;
            for (r = 0; r < reps; r++) {
                double ms = run(th, TESTS[t].fn, ctx, sums);
                for (i = 0; i < th; i++) {
                    if (first) { ref = sums[i]; first = 0; }
                    if (sums[i] != ref) bad++;
                }
                printf("R\t%s\t%d\t%d\t%.1f\t%08x\n", TESTS[t].name, th, r, ms, sums[0]);
                fflush(stdout);
                if (mode == 0 && ms < best1) best1 = ms;
                if (mode == 1 && ms < bestn) bestn = ms;
            }
        }
        printf("S\t%s\t%.1f\t%.1f\t%.2f\t%08x\n", TESTS[t].name, best1, bestn, n * best1 / bestn, ref);
        fflush(stdout);
    }
    printf("C\t%s\t%d\n", bad ? "checksums differ" : "checksums agree", bad);
    printf("Z\t%.1f\n", now() - T0);
    return bad ? 1 : 0;
}
