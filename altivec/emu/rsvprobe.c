/*
 * What the G5 does with the emulator's words when a reserved field is set
 * (LOG.md, "AV-4 open point: reserved fields on the G5"). av_emu refuses
 * such words (AV_EMU_NOT_MINE), so the kernel would send SIGILL. This probe
 * runs each word on the G5 in a child process: a trap ends the child with a
 * signal, a word that runs gives all 32 vector registers and VSCR, which are
 * compared with the same form's word without the reserved bit.
 *
 * Words: the set's forms that have reserved fields (mfvscr, mtvscr,
 * vupkhpx, vupklpx, dst, dstt, dstst, dststt, dss, dssall), each reserved
 * bit alone and all of them at once. Bits are numbered as in the manual
 * (0 = most significant).
 *
 *   rsvprobe          the census of the variants, then the self-checks
 *   rsvprobe -record  the G5's registers: one line "in" with the inputs, then
 *                     one line "rec" per base word and variant that runs
 *                     (32 registers and VSCR after the word), for rsvcheck.c
 */
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include "av_emu.h"

struct eh_ctx {
    unsigned int vr_in[32][4];      /* 0x000 */
    unsigned int vscr_in[4];        /* 0x200 */
    unsigned int vr_out[32][4];     /* 0x210 */
    unsigned int vscr_out[4];       /* 0x410 */
    unsigned int r6, r7;            /* 0x420 */
} __attribute__((aligned(16)));

extern void eh_run(struct eh_ctx *ctx, void (*stub)(void));

struct out {
    unsigned int vr[32][4];
    unsigned int vscr;
};

/* A form, its word with fixed register fields, and its reserved bits (0 = MSB). */
static const struct form {
    const char *name;
    unsigned int word;
    int bits[16];
    int nbits;
} forms[] = {
    /* VX forms: 4 | vD 6-10 | vA 11-15 | vB 16-20 | XO 21-31 */
    { "mfvscr",  0x10000604 | 3u << 21,             { 11,12,13,14,15,16,17,18,19,20 }, 10 },
    { "mtvscr",  0x10000644 | 4u << 11,             { 6,7,8,9,10,11,12,13,14,15 }, 10 },
    { "vupkhpx", 0x1000034E | 3u << 21 | 4u << 11,  { 11,12,13,14,15 }, 5 },
    { "vupklpx", 0x100003CE | 3u << 21 | 4u << 11,  { 11,12,13,14,15 }, 5 },
    /* X forms: 31 | T or A 6 | 7-8 | STRM 9-10 | rA 11-15 | rB 16-20 | XO 21-30 | 31 */
    { "dst",     0x7C0002AC | 1u << 21 | 6u << 16 | 7u << 11,             { 7,8,31 }, 3 },
    { "dstt",    0x7C0002AC | 1u << 25 | 1u << 21 | 6u << 16 | 7u << 11, { 7,8,31 }, 3 },
    { "dstst",   0x7C0002EC | 1u << 21 | 6u << 16 | 7u << 11,             { 7,8,31 }, 3 },
    { "dststt",  0x7C0002EC | 1u << 25 | 1u << 21 | 6u << 16 | 7u << 11, { 7,8,31 }, 3 },
    { "dss",     0x7C00066C | 1u << 21,             { 7,8,11,12,13,14,15,16,17,18,19,20,31 }, 13 },
    { "dssall",  0x7C00066C | 1u << 25,             { 7,8,11,12,13,14,15,16,17,18,19,20,31 }, 13 },
};
#define NFORMS ((int)(sizeof forms / sizeof forms[0]))

static unsigned int *stub;
static struct eh_ctx *ctx;      /* shared with the child: MAP_SHARED */
static unsigned int dstbuf[64] __attribute__((aligned(16)));

static void flush_stub(void *p)
{
    __asm__ volatile("dcbst 0,%0\n\tsync\n\ticbi 0,%0\n\tsync\n\tisync" : : "r"(p) : "memory");
}

static unsigned int rng = 0x5EED0042u;
static unsigned int xs(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void set_inputs(void)
{
    int i, j;
    rng = 0x5EED0042u;
    for (i = 0; i < 32; i++)
        for (j = 0; j < 4; j++)
            ctx->vr_in[i][j] = xs();
    memset(ctx->vscr_in, 0, sizeof ctx->vscr_in);
    ctx->vscr_in[3] = 0x00010001u;  /* NJ and SAT, so that mfvscr has something to read */
    memset(ctx->vr_out, 0, sizeof ctx->vr_out);
    memset(ctx->vscr_out, 0, sizeof ctx->vscr_out);
    ctx->r6 = (unsigned int) dstbuf;                    /* dst: the stream's start */
    ctx->r7 = 1u << 24 | 1u << 16 | 16;                 /* dst: 1 block of 1 vector, stride 16 */
}

/* Runs one word in a child. Returns 0 if it ran (o filled), else the signal number, or -1. */
static int run_word(unsigned int w, struct out *o)
{
    pid_t pid;
    int st;

    set_inputs();
    stub[0] = w;
    stub[1] = 0x4E800020;   /* blr */
    flush_stub(stub);
    fflush(stdout);
    pid = fork();
    if (pid < 0) { perror("fork"); return -1; }
    if (pid == 0) {
        signal(SIGILL, SIG_DFL);
        eh_run(ctx, (void (*)(void)) stub);
        _exit(0);
    }
    if (waitpid(pid, &st, 0) != pid) { perror("waitpid"); return -1; }
    if (WIFSIGNALED(st))
        return WTERMSIG(st);
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0)
        return -1;
    memcpy(o->vr, ctx->vr_out, sizeof o->vr);
    o->vscr = ctx->vscr_out[3];
    return 0;
}

/* Which registers differ, as a list; "" if none. */
static void diff(const struct out *a, const struct out *b, char *buf, size_t n)
{
    int i;
    size_t k = 0;
    buf[0] = 0;
    for (i = 0; i < 32; i++)
        if (memcmp(a->vr[i], b->vr[i], 16) != 0 && k + 8 < n)
            k += snprintf(buf + k, n - k, "%sv%d", k ? "," : "", i);
    if (a->vscr != b->vscr && k + 8 < n)
        k += snprintf(buf + k, n - k, "%svscr", k ? "," : "");
}

static int record;

static void print_regs(const unsigned int vr[32][4], unsigned int vscr)
{
    int i, j;
    for (i = 0; i < 32; i++)
        for (j = 0; j < 4; j++)
            printf(" %08X", vr[i][j]);
    printf(" %08X\n", vscr);
}

static void record_word(const char *name, const char *what, unsigned int w)
{
    struct out o;
    int rc = run_word(w, &o);
    if (rc != 0) {
        printf("norec %s %s 0x%08X rc=%d\n", name, what, w, rc);
        return;
    }
    printf("rec 0x%08X %s %s", w, name, what);
    print_regs((const unsigned int (*)[4]) o.vr, o.vscr);
}

static const char *sig_name(int s)
{
    return s == SIGILL ? "SIGILL" : s == SIGBUS ? "SIGBUS" : s == SIGSEGV ? "SIGSEGV" : "signal";
}

struct tally { int n, trap, same, differs, other, emu_takes; };

/* One variant word against its form's base result; prints one line. */
static void probe(const char *name, const char *what, unsigned int w, const struct out *base,
                  struct tally *t)
{
    struct out o;
    char d[200];
    int rc = run_word(w, &o);
    int emu = av_emu_name(w) != 0;

    t->n++;
    if (emu) t->emu_takes++;
    if (rc == 0) {
        diff(base, &o, d, sizeof d);
        if (d[0]) { t->differs++; printf("var %-8s %-9s 0x%08X g5=runs differs:%s emu=%s\n", name, what, w, d, emu ? "takes" : "refuses"); }
        else { t->same++; printf("var %-8s %-9s 0x%08X g5=runs same emu=%s\n", name, what, w, emu ? "takes" : "refuses"); }
    } else if (rc == SIGILL) {
        t->trap++;
        printf("var %-8s %-9s 0x%08X g5=trap SIGILL emu=%s\n", name, what, w, emu ? "takes" : "refuses");
    } else {
        t->other++;
        printf("var %-8s %-9s 0x%08X g5=other %s(%d) emu=%s\n", name, what, w, rc > 0 ? sig_name(rc) : "?", rc, emu ? "takes" : "refuses");
    }
}

int main(int argc, char **argv)
{
    struct out base[NFORMS], again;
    struct tally t = { 0, 0, 0, 0, 0, 0 }, s = { 0, 0, 0, 0, 0, 0 };
    char d[200], what[16];
    int f, i, bad = 0;
    unsigned int all;

    stub = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE, -1, 0);
    ctx = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_ANON | MAP_SHARED, -1, 0);
    if (stub == MAP_FAILED || ctx == MAP_FAILED) { perror("mmap"); return 2; }
    record = argc == 2 && strcmp(argv[1], "-record") == 0;
    if (argc != 1 && !record) { fprintf(stderr, "usage: rsvprobe [-record]\n"); return 2; }
    if (record) {
        printf("rsvrecord format 1\n");
        set_inputs();
        printf("in");
        print_regs((const unsigned int (*)[4]) ctx->vr_in, ctx->vscr_in[3]);
        for (f = 0; f < NFORMS; f++) {
            record_word(forms[f].name, "base", forms[f].word);
            all = 0;
            for (i = 0; i < forms[f].nbits; i++) {
                unsigned int m = 1u << (31 - forms[f].bits[i]);
                all |= m;
                snprintf(what, sizeof what, "bit%d", forms[f].bits[i]);
                record_word(forms[f].name, what, forms[f].word | m);
            }
            record_word(forms[f].name, "all", forms[f].word | all);
        }
        printf("end\n");
        return 0;
    }
    printf("rsvprobe format 1\n");

    /* R1: every base word runs, twice the same, and the emulator takes it as its form. */
    for (f = 0; f < NFORMS; f++) {
        const char *en = av_emu_name(forms[f].word);
        int r1 = run_word(forms[f].word, &base[f]);
        int r2 = run_word(forms[f].word, &again);
        diff(&base[f], &again, d, sizeof d);
        printf("base %-8s 0x%08X g5=%s%s emu=%s\n", forms[f].name, forms[f].word,
               r1 == 0 ? "runs" : "TRAP", r2 == 0 && !d[0] ? "" : " NOT-REPEATABLE", en ? en : "refuses");
        if (r1 != 0 || r2 != 0 || d[0] || !en)
            bad++;
    }

    /* The census: each reserved bit alone, then all of a form's reserved bits. */
    for (f = 0; f < NFORMS; f++) {
        all = 0;
        for (i = 0; i < forms[f].nbits; i++) {
            unsigned int m = 1u << (31 - forms[f].bits[i]);
            all |= m;
            snprintf(what, sizeof what, "bit%d", forms[f].bits[i]);
            probe(forms[f].name, what, forms[f].word | m, &base[f], &t);
        }
        probe(forms[f].name, "all", forms[f].word | all, &base[f], &t);
    }
    printf("summary variants=%d g5_trap=%d g5_runs_same=%d g5_runs_differs=%d g5_other=%d emu_takes=%d\n",
           t.n, t.trap, t.same, t.differs, t.other, t.emu_takes);

    /* Self-checks (S1, S2): the probe sees a trap and a difference. */
    probe("selfchk", "illegal", 0x00000000u, &base[0], &s);           /* opcode 0: illegal */
    probe("selfchk", "vD=5", (forms[0].word & ~(31u << 21)) | 5u << 21, &base[0], &s); /* mfvscr into v5 */
    if (s.trap != 1 || s.differs != 1) {
        printf("selfcheck FAIL trap=%d differs=%d\n", s.trap, s.differs);
        bad++;
    } else
        printf("selfcheck pass trap=1 differs=1\n");
    printf("bad=%d\n", bad);
    return bad ? 1 : 0;
}
