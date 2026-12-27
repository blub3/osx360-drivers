/*
 * avmig: a load that moves threads between processors between a vector load and one of the 22 forms that trap on
 * the Xenon, and checks every result (altivec/docs/ALTIVEC-TO-DEFAULT.md, part 5; R3's V2 and platform's review of
 * altivec/mp-cold-fix, point 1 (d)).
 *
 * Each iteration of each thread:
 *   1. mig_load: v20, v21, v22 = a fixed input set, v23 = a poison, VSCR = a fixed start value (avmig_ops.s);
 *   2. C code that gives the processor away: sched_yield, a spin, or a short sleep (the mode);
 *   3. optionally one native vector word (mode Y), so that the context is live before the form;
 *   4. the form: the first vector word after the wait, so on the Xenon it traps with the unit off when the thread
 *      was switched out or moved (the hook's "cold" path), or on the live unit (mode Y, or no switch happened);
 *   5. the result, VSCR and v20 to v22 are stored and compared with the expected values.
 * The expected values come from av_emu (emu/av_emu.c), which equals the G5's instructions on 50,331,648 cases
 * (LOG.md, AV-4). On the G5 the forms run natively, so a run there checks the program and gives the reference.
 *
 * The choice of form, input set and mode is a fixed sequence per thread (a seeded xorshift), not a matter of
 * timing, so every line but the S line is the same on every machine that computes correctly.
 *
 *   avmig [-t threads] [-n iterations] [-m modes] [-D seconds] [-P form,set] [-R] [-f]
 *     -t  threads (default 6: two per processor on the Xbox's three)
 *     -n  iterations per thread (default 20000)
 *     -m  modes, any of: n none, y sched_yield, s spin, z sleep 1 to 500 us, Y yield then a native word
 *         (default "nyszY")
 *     -D  deadline in seconds (default 300): past it the threads stop, and the run fails (exit 5)
 *     -P  plant: flip bit 0 of the expected result of one form (0 to 21) and set (0 to 255); the run must then
 *         report exactly as many mismatches as that pair was drawn, all on it
 *     -R  clobber v21 between the load and the form; the register check must then fail
 *     -f  run without a vector unit reported (hw.vectorunit 0); without it the program refuses (exit 4)
 *
 * Output: I lines (machine), T lines (per thread), F lines (per form), S (speed; not part of a comparison), E.
 * Exit: 0 pass; 1 a check failed; 2 bad arguments; 3 a signal (SIGILL, SIGBUS, SIGSEGV); 4 no vector unit;
 * 5 the deadline.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sched.h>
#include <pthread.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include "../emu/av_emu.h"

#define NFORM 22
#define NSET 256
#define MAXT 64

typedef void (*opfn)(unsigned *out);
extern void mig_load(const unsigned *in);
extern void mig_touch(void);
extern void mig_clobber(void);
extern opfn mig_ops[NFORM];
extern const char *mig_names[NFORM];

/* in[0..3] v20 (a), in[4..7] v21 (b), in[8..11] v22 (c), in[12..15] v23 (poison), in[16..19] the VSCR source */
struct set { unsigned in[20]; } __attribute__((aligned(16)));
static struct set sets[NSET];
static unsigned expect[NFORM][NSET][5];   /* the result's four words, then VSCR */

struct targ {
    unsigned out[20] __attribute__((aligned(16)));
    int id;
    unsigned seed;
    long iters, done, mism, regbad, vscrbad, planted_draws, planted_mism, other_mism;
    long draws[NFORM], fmism[NFORM];
    unsigned crc;
    pthread_t th;
} __attribute__((aligned(16)));

static struct targ T[MAXT];
static int nthreads = 6, clobber = 0, plant_f = -1, plant_s = -1;
static long iters = 20000;
static char modes[16] = "nyszY";
static int nmodes;
static double deadline_s = 300;
static volatile int stop_now = 0;
static volatile int cur_form[MAXT];

static unsigned xs(unsigned *s)
{
    unsigned x = *s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return *s = x;
}

static unsigned crc32_upd(unsigned crc, const unsigned char *p, size_t n)
{
    size_t i;
    int k;
    crc = ~crc;
    for (i = 0; i < n; i++) {
        crc ^= p[i];
        for (k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

static double now(void)
{
    struct timeval tv;
    gettimeofday(&tv, 0);
    return tv.tv_sec + tv.tv_usec * 1e-6;
}

static void on_signal(int sig)
{
    char buf[160];
    int i, n;
    n = snprintf(buf, sizeof buf, "X\tsignal\t%d\tforms", sig);
    write(1, buf, n);
    for (i = 0; i < nthreads; i++) {
        int f = cur_form[i];
        n = snprintf(buf, sizeof buf, "\t%s", f >= 0 && f < NFORM ? mig_names[f] : "-");
        write(1, buf, n);
    }
    write(1, "\n", 1);
    _exit(3);
}

static void make_sets(void)
{
    static const unsigned edge[] = { 0u, 0xFFFFFFFFu, 0x7FFFFFFFu, 0x80000000u, 0x7FFF7FFFu, 0x80008000u,
        0x7F7F7F7Fu, 0x80808080u, 0x00010001u, 0xFFFF0000u, 0x0000FFFFu, 0x01010101u, 0x7FFF8000u,
        0x80007FFFu, 0xFF00FF00u, 0x00FF00FFu };
    unsigned seed = 0x2026C0DEu;
    int s, k;
    for (s = 0; s < NSET; s++) {
        for (k = 0; k < 12; k++) {
            unsigned r = xs(&seed);
            sets[s].in[k] = (r & 3) == 0 ? edge[(r >> 2) & 15] : xs(&seed);
        }
        for (k = 12; k < 16; k++)
            sets[s].in[k] = 0xDEAD0000u ^ ((unsigned)s << 4) ^ (unsigned)k;
        sets[s].in[16] = sets[s].in[17] = sets[s].in[18] = 0;
        sets[s].in[19] = (s & 1 ? AV_VSCR_SAT : 0) | (s & 2 ? AV_VSCR_NJ : 0);
    }
}

static int make_expect(void)
{
    int f, s, k;
    for (f = 0; f < NFORM; f++) {
        unsigned word = *(const unsigned *)mig_ops[f];
        const char *nm = av_emu_name(word);
        if (!nm || strcmp(nm, mig_names[f]) != 0) {
            printf("E\t1\tthe emulator names word %08x \"%s\", the table \"%s\"\n", word, nm ? nm : "-",
                   mig_names[f]);
            return 1;
        }
        for (s = 0; s < NSET; s++) {
            struct av_vstate st;
            memset(&st, 0, sizeof st);
            for (k = 0; k < 4; k++) {
                st.vr[20][k] = sets[s].in[k];
                st.vr[21][k] = sets[s].in[4 + k];
                st.vr[22][k] = sets[s].in[8 + k];
                st.vr[23][k] = sets[s].in[12 + k];
            }
            st.vscr = sets[s].in[19] & (AV_VSCR_NJ | AV_VSCR_SAT);   /* mtvscr keeps NJ and SAT (AV-1) */
            if (av_emu(word, &st) != AV_EMU_DONE) {
                printf("E\t1\tthe emulator does not take %s (%08x)\n", mig_names[f], word);
                return 1;
            }
            for (k = 0; k < 4; k++)
                expect[f][s][k] = st.vr[23][k];
            expect[f][s][4] = st.vscr;
        }
    }
    if (plant_f >= 0)
        expect[plant_f][plant_s][3] ^= 1u;
    return 0;
}

static void spin(unsigned n)
{
    volatile unsigned i;
    for (i = 0; i < n; i++)
        ;
}

static void *run(void *p)
{
    struct targ *t = p;
    double end = now() + deadline_s;
    long i;
    int k;
    for (i = 0; i < t->iters; i++) {
        unsigned r = xs(&t->seed);
        int f = (int)(r % NFORM);
        int s = (int)((r >> 8) % NSET);
        char m = modes[(r >> 16) % (unsigned)nmodes];
        unsigned *o = t->out;
        int bad = 0;
        if ((i & 255) == 0 && (stop_now || now() > end)) {
            stop_now = 1;
            break;
        }
        cur_form[t->id] = f;
        mig_load(sets[s].in);
        if (clobber)
            mig_clobber();
        switch (m) {
        case 'y': case 'Y': sched_yield(); break;
        case 's': spin(2000 + ((r >> 20) & 4095) * 8); break;
        case 'z': usleep(1 + (r >> 23) % 500); break;
        default: break;
        }
        if (m == 'Y')
            mig_touch();
        mig_ops[f](o);
        cur_form[t->id] = -1;
        t->draws[f]++;
        for (k = 0; k < 4; k++)
            if (o[k] != expect[f][s][k])
                bad = 1;
        if (o[4] || o[5] || o[6] || o[7] != expect[f][s][4]) {
            bad = 1;
            t->vscrbad++;
        }
        if (memcmp(o + 8, sets[s].in, 48) != 0) {
            bad = 1;
            t->regbad++;
        }
        if (f == plant_f && s == plant_s)
            t->planted_draws++;
        if (bad) {
            t->mism++;
            t->fmism[f]++;
            if (f == plant_f && s == plant_s)
                t->planted_mism++;
            else
                t->other_mism++;
        }
        {
            unsigned char rec[2 + 32];
            rec[0] = (unsigned char)f;
            rec[1] = (unsigned char)s;
            memcpy(rec + 2, o, 32);
            t->crc = crc32_upd(t->crc, rec, sizeof rec);
        }
    }
    t->done = i;
    return 0;
}

int main(int argc, char **argv)
{
    int c, i, f, force = 0, vec = -1;
    size_t len = sizeof vec;
    long total_mism = 0, total_reg = 0, total_vscr = 0, total_done = 0, pd = 0, pm = 0, om = 0;
    double t0, t1;
    char model[64] = "-";
    size_t ml = sizeof model;

    while ((c = getopt(argc, argv, "t:n:m:D:P:Rf")) != -1) {
        switch (c) {
        case 't': nthreads = atoi(optarg); break;
        case 'n': iters = atol(optarg); break;
        case 'm': strncpy(modes, optarg, sizeof modes - 1); break;
        case 'D': deadline_s = atof(optarg); break;
        case 'P': if (sscanf(optarg, "%d,%d", &plant_f, &plant_s) != 2) plant_f = -2; break;
        case 'R': clobber = 1; break;
        case 'f': force = 1; break;
        default: return 2;
        }
    }
    nmodes = (int)strlen(modes);
    if (nthreads < 1 || nthreads > MAXT || iters < 1 || nmodes < 1 || strspn(modes, "nyszY") != (size_t)nmodes
        || plant_f < -1 || plant_f >= NFORM || (plant_f >= 0 && (plant_s < 0 || plant_s >= NSET))) {
        fprintf(stderr, "avmig: bad arguments (see the header of avmig.c)\n");
        return 2;
    }
    setvbuf(stdout, 0, _IOLBF, 0);
    sysctlbyname("hw.model", model, &ml, 0, 0);
    if (sysctlbyname("hw.vectorunit", &vec, &len, 0, 0) != 0)
        vec = -1;
    printf("I\thw.model\t%s\n", model);
    printf("I\thw.vectorunit\t%d\n", vec);
    printf("I\targs\tt=%d n=%ld m=%s plant=%d,%d clobber=%d\n", nthreads, iters, modes, plant_f, plant_s, clobber);
    if (vec != 1 && !force) {
        printf("E\t4\tno vector unit reported: not run (a test entry with AltiVec visible, or -f)\n");
        return 4;
    }
    signal(SIGILL, on_signal);
    signal(SIGBUS, on_signal);
    signal(SIGSEGV, on_signal);
    make_sets();
    {
        unsigned crc = crc32_upd(0, (const unsigned char *)sets, sizeof sets);
        printf("I\tsets_crc32\t%08x\n", crc);
    }
    if (make_expect())
        return 1;
    printf("I\texpect_crc32\t%08x\n", crc32_upd(0, (const unsigned char *)expect, sizeof expect));
    for (i = 0; i < nthreads; i++) {
        cur_form[i] = -1;
        T[i].id = i;
        T[i].seed = 0x9E3779B9u * (unsigned)(i + 1);
        T[i].iters = iters;
    }
    t0 = now();
    for (i = 0; i < nthreads; i++)
        if (pthread_create(&T[i].th, 0, run, &T[i]) != 0) {
            printf("E\t1\tpthread_create %d failed\n", i);
            return 1;
        }
    for (i = 0; i < nthreads; i++)
        pthread_join(T[i].th, 0);
    t1 = now();

    for (i = 0; i < nthreads; i++) {
        printf("T\t%d\t%ld\t%ld\t%ld\t%ld\t%08x\n", i, T[i].done, T[i].mism, T[i].regbad, T[i].vscrbad, T[i].crc);
        total_mism += T[i].mism; total_reg += T[i].regbad; total_vscr += T[i].vscrbad; total_done += T[i].done;
        pd += T[i].planted_draws; pm += T[i].planted_mism; om += T[i].other_mism;
    }
    for (f = 0; f < NFORM; f++) {
        long d = 0, m = 0;
        for (i = 0; i < nthreads; i++) { d += T[i].draws[f]; m += T[i].fmism[f]; }
        printf("F\t%s\t%ld\t%ld\n", mig_names[f], d, m);
    }
    printf("S\t%.2f s\t%.0f iterations/s\n", t1 - t0, total_done / (t1 - t0 > 0 ? t1 - t0 : 1));
    if (stop_now) {
        printf("E\t5\tthe deadline of %.0f s passed: %ld of %ld iterations\n", deadline_s, total_done,
               (long)nthreads * iters);
        return 5;
    }
    if (plant_f >= 0) {
        int ok = pm == pd && om == 0 && pd > 0;
        printf("P\t%s\t%d\tdrawn %ld\tmismatches there %ld\telsewhere %ld\n", mig_names[plant_f], plant_s, pd, pm,
               om);
        printf("E\t%d\tplant %s\n", ok ? 0 : 1, ok ? "found exactly" : "NOT found exactly");
        return ok ? 0 : 1;
    }
    printf("E\t%d\tmismatches %ld (registers %ld, vscr %ld) in %ld iterations\n", total_mism ? 1 : 0, total_mism,
           total_reg, total_vscr, total_done);
    return total_mism ? 1 : 0;
}
