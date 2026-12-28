/*
 * xenon_hw.c: the hang watch's hook, check and record (xenon_hw.h). Plain C: the same file is
 * compiled into the host test (test/xhw_test.c) with XHW_HOST_TEST, where the PowerPC parts are
 * replaced.
 */
#include "xenon_hw.h"

struct xhw_cpu   xhw_cpus[XHW_MAX_CPUS];
struct xhw_state xhw;
struct xhw_mark  xhw_marks[XHW_MAX_CPUS];
volatile unsigned int xhw_marks_on;
unsigned int     xhw_keep_extra;      /* d19: rows kept above the live row; 0 without the observer */

#define R32(base, off) (*(volatile unsigned int *) ((volatile unsigned char *) (base) + (off)))

void xhw_note2(struct xhw_cpu *c, unsigned int tb, unsigned int srr0, unsigned int srr1,
               unsigned int lr, unsigned int thread, unsigned int pid, const char *name)
{
    struct xhw_sample *s = &c->s[c->ticks & (XHW_SAMPLES - 1)];
    unsigned int i;

    s->tb     = tb;
    s->srr0   = srr0;
    s->srr1   = srr1;
    s->lr     = lr;
    s->thread = thread;
    s->pid    = pid;
    for (i = 0; i < XHW_NAME_LEN; i++) {
        s->name[i] = (name != 0) ? name[i] : 0;
    }
    c->ticks  = c->ticks + 1;         /* after the sample: a reader of ticks finds it complete */
}

void xhw_note(struct xhw_cpu *c, unsigned int tb, unsigned int srr0, unsigned int srr1,
              unsigned int lr, unsigned int thread)
{
    xhw_note2(c, tb, srr0, srr1, lr, thread, 0xffffffffu, 0);
}

/* d14: a processor taken offline is no longer watched. Its count goes back to 0 ("never started");
 * its next start counts from 1 and is watched again. Called by that processor itself, with
 * interrupts off, so no decrementer of its own can write the count in between. */
void xhw_park(struct xhw_cpu *c)
{
    c->ticks = 0;
}

/* The period of a 64-bit timebase, without 64-bit arithmetic (0 < shift < 32). */
unsigned int xhw_period(unsigned int tbu, unsigned int tbl, unsigned int shift)
{
    return (tbu << (32 - shift)) | (tbl >> shift);
}

/* One check a period. Returns 1 when a record is due; *mask: processors without decrementers. */
int xhw_check(struct xhw_state *st, const struct xhw_cpu *cpus, unsigned int ncpu,
              unsigned int *mask, int *beat_stalled)
{
    unsigned int i, m = 0, beats = st->beats;
    int b = 0;

    st->checks++;
    for (i = 0; i < ncpu && i < XHW_MAX_CPUS; i++) {
        unsigned int t = cpus[i].ticks;
        if (t == 0) {                 /* never started, or parked (xhw_park): not watched */
            st->same[i] = 0;
            st->seen_ticks[i] = 0;    /* d14: a restart after a park counts from 1 again */
            continue;
        }
        if (t == st->seen_ticks[i]) {
            st->same[i]++;
        } else {
            st->same[i] = 0;
            st->seen_ticks[i] = t;
        }
        if (st->same[i] >= st->cpu_limit) {
            m |= 1u << i;
        }
    }
    if (beats == 0) {                 /* not armed, or disarmed */
        st->seen_beats = 0;
        st->beat_same = 0;
    } else if (beats == st->seen_beats) {
        st->beat_same++;
        b = (st->beat_same >= st->beat_limit);
    } else {
        st->seen_beats = beats;
        st->beat_same = 0;
    }
    *mask = m;
    *beat_stalled = b;
    st->last_mask = m;
    st->last_beat_stalled = (unsigned int) b;
    if ((m == 0 && !b) || st->fires >= st->max_fires) {
        return 0;
    }
    if (st->fires != 0 && st->checks - st->fire_check < st->refire) {
        return 0;
    }
    st->fires++;
    st->fire_check = st->checks;
    return 1;
}

/* Text helpers: no snprintf, nothing that could take a lock. */
static unsigned int put(char *b, unsigned int n, unsigned int max, const char *s)
{
    while (*s != 0 && n + 1 < max) {
        b[n++] = *s++;
    }
    b[n] = 0;
    return n;
}

static unsigned int puthex(char *b, unsigned int n, unsigned int max, unsigned int v)
{
    static const char hex[] = "0123456789abcdef";
    int k;
    for (k = 28; k >= 0 && n + 1 < max; k -= 4) {
        b[n++] = hex[(v >> k) & 15];
    }
    b[n] = 0;
    return n;
}

/* d16: hex without leading zeros, at least one digit. */
static unsigned int putxmin(char *b, unsigned int n, unsigned int max, unsigned int v)
{
    static const char hex[] = "0123456789abcdef";
    int k = 28;
    while (k > 0 && ((v >> k) & 15) == 0) {
        k -= 4;
    }
    for (; k >= 0 && n + 1 < max; k -= 4) {
        b[n++] = hex[(v >> k) & 15];
    }
    b[n] = 0;
    return n;
}

static unsigned int putdec(char *b, unsigned int n, unsigned int max, unsigned int v)
{
    /* By repeated subtraction of powers of ten: no division. */
    static const unsigned int p[10] = { 1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
                                        10000u, 1000u, 100u, 10u, 1u };
    unsigned int i, d;
    int started = 0;

    for (i = 0; i < 10; i++) {
        for (d = 0; v >= p[i]; d++) {
            v -= p[i];
        }
        if (d != 0 || started || i == 9) {
            started = 1;
            if (n + 1 < max) {
                b[n++] = (char) ('0' + d);
            }
        }
    }
    b[n] = 0;
    return n;
}

/* d15: the first XHW_NAME_LEN characters of a name, printable ones only. */
static unsigned int putname(char *b, unsigned int n, unsigned int max, const char *s)
{
    unsigned int i;
    for (i = 0; i < XHW_NAME_LEN && s[i] != 0 && n + 1 < max; i++) {
        b[n++] = (s[i] > ' ' && s[i] < 127) ? s[i] : '_';
    }
    b[n] = 0;
    return n;
}

static unsigned int xhw_put_run(char *b, unsigned int n, unsigned int max, unsigned int run)
{
    if (run > 1) {
        n = put(b, n, max, " x");
        n = putdec(b, n, max, run);
    }
    return n;
}

/* d15: the kernel's words, read at the last check. */
static unsigned int xhw_put_kernel(char *b, unsigned int n, unsigned int max, const struct xhw_state *st)
{
    n = put(b, n, max, "Kernel at check: TLB lock 0x5180 = ");
    n = puthex(b, n, max, st->lock_word);
    n = put(b, n, max, ", held ");
    n = putdec(b, n, max, st->lock_held);
    n = put(b, n, max, " checks; panicstr ");
    n = puthex(b, n, max, st->panicstr);
    n = put(b, n, max, "; debugger_cpu ");
    n = puthex(b, n, max, st->debugger_cpu);
    n = put(b, n, max, "; debugger_sync ");
    n = puthex(b, n, max, st->debugger_sync);
    n = put(b, n, max, "; hook ");
    n = puthex(b, n, max, st->self_addr);
    n = put(b, n, max, ".\n");
    if (st->panic_text != 0 && st->panic_text[0] != 0) {
        unsigned int i;
        n = put(b, n, max, "Panic text: ");
        for (i = 0; i < 150 && st->panic_text[i] != 0 && st->panic_text[i] != '\n' && n + 1 < max; i++) {
            b[n++] = st->panic_text[i];
        }
        b[n] = 0;
        n = put(b, n, max, "\n");
    }
    return n;
}

/* d15: one line of marks for logical processor i. Age in ms at 49.875 MHz (32-bit division). */
static unsigned int xhw_put_marks(char *b, unsigned int n, unsigned int max, const struct xhw_state *st,
                                  const struct xhw_cpu *c, unsigned int i)
{
    unsigned int t = c->ticks, pir = st->pir_of[i];

    n = put(b, n, max, "     age ");
    if (t != 0) {
        n = putdec(b, n, max, (st->tb_now - c->s[(t - 1) & (XHW_SAMPLES - 1)].tb) / 49875u);
        n = put(b, n, max, "ms");
    } else {
        n = put(b, n, max, "-");
    }
    n = put(b, n, max, " ext/p ");
    n = putdec(b, n, max, st->ext_delta[i]);
    n = put(b, n, max, " msg ");
    n = puthex(b, n, max, st->sigp_word[i]);
    n = put(b, n, max, " sig0 ");
    n = putdec(b, n, max, st->sigp0[i]);
    n = put(b, n, max, " sig2 ");
    n = putdec(b, n, max, st->sigp2[i]);
    if (pir < XHW_MAX_CPUS) {
        const struct xhw_mark *m = &xhw_marks[pir];
        n = put(b, n, max, " | PIR ");
        n = putdec(b, n, max, pir);
        n = put(b, n, max, m->idle_in ? " idle IN" : " idle out");
        n = put(b, n, max, " spins ");
        n = putdec(b, n, max, m->idle_count);
        n = put(b, n, max, " tb ");
        n = puthex(b, n, max, m->idle_tb);
        n = put(b, n, max, " ext ");
        n = putdec(b, n, max, m->ext_count);
        n = put(b, n, max, " ipi ");
        n = putdec(b, n, max, m->ext_ipi);
        n = put(b, n, max, " last ");
        n = puthex(b, n, max, m->ext_last);
    }
    if (st->probe_mask & (1u << i)) {
        n = put(b, n, max, " | probe at check ");
        n = putdec(b, n, max, st->probe_check);
        n = put(b, n, max, ": msg ");
        n = puthex(b, n, max, st->probe_word[i]);
        n = put(b, n, max, " ret ");
        n = putdec(b, n, max, st->probe_ret[i]);
        n = put(b, n, max, " ipi ");
        n = putdec(b, n, max, st->probe_ipi[i]);
    }
    n = put(b, n, max, "\n");
    return n;
}

unsigned int xhw_format(char *b, unsigned int max, const struct xhw_state *st, const struct xhw_cpu *cpus,
                        unsigned int ncpu, unsigned int mask, int beat_stalled, const char *why)
{
    unsigned int n = 0, i, j;

    if (max == 0) {
        return 0;
    }
    b[0] = 0;
    n = put(b, n, max, why);
    n = put(b, n, max, ": record ");
    n = putdec(b, n, max, st->fires);
    n = put(b, n, max, " of ");
    n = putdec(b, n, max, st->max_fires);
    n = put(b, n, max, ", check ");
    n = putdec(b, n, max, st->checks);
    n = put(b, n, max, ".\nProcessors without a decrementer for ");
    n = putdec(b, n, max, st->cpu_limit);
    n = put(b, n, max, " periods:");
    for (i = 0; i < ncpu && i < XHW_MAX_CPUS; i++) {
        if (mask & (1u << i)) {
            n = put(b, n, max, " ");
            n = putdec(b, n, max, i);
        }
    }
    n = put(b, n, max, mask ? "" : " none");
    n = put(b, n, max, ". User heartbeat: ");
    if (st->beats == 0) {
        n = put(b, n, max, "not armed");
    } else {
        n = putdec(b, n, max, st->beats);
        n = put(b, n, max, " beats, unchanged for ");
        n = putdec(b, n, max, st->beat_same);
        n = put(b, n, max, beat_stalled ? " periods: STOPPED" : " periods");
    }
    n = put(b, n, max, ".\n");
    if (st->snap_ok) {
        n = xhw_put_kernel(b, n, max, st);
    }
    n = put(b, n, max, "Per processor, newest sample first: k or u (kernel or user), pc/lr, xN repeated; the threads (SPRG1) with pid:name.\n");
    for (i = 0; i < ncpu && i < XHW_MAX_CPUS; i++) {
        const struct xhw_cpu *c = &cpus[i];
        unsigned int t = c->ticks, k, run;
        n = put(b, n, max, "cpu");
        n = putdec(b, n, max, i);
        n = put(b, n, max, " ticks ");
        n = putdec(b, n, max, t);
        n = put(b, n, max, " still ");
        n = putdec(b, n, max, st->same[i]);
        n = put(b, n, max, (mask & (1u << i)) ? " STOPPED:" : ":");
        k = (t < XHW_SAMPLES) ? t : XHW_SAMPLES;
        for (j = 0, run = 0; j < k; j++) {          /* d15: a repeated pc/lr is written once, xN */
            const struct xhw_sample *s = &c->s[(t - 1 - j) & (XHW_SAMPLES - 1)];
            const struct xhw_sample *nx = &c->s[(t - 2 - j) & (XHW_SAMPLES - 1)];
            if (run == 0) {
                n = put(b, n, max, (s->srr1 & XHW_MSR_PR) ? " u" : " k");
                n = puthex(b, n, max, s->srr0);
                n = put(b, n, max, "/");
                n = puthex(b, n, max, s->lr);
            }
            run++;
            if (j + 1 == k || nx->srr0 != s->srr0 || nx->lr != s->lr ||
                ((nx->srr1 ^ s->srr1) & XHW_MSR_PR) != 0) {
                n = xhw_put_run(b, n, max, run);
                run = 0;
            }
        }
        n = put(b, n, max, "\n     th");
        for (j = 0, run = 0; j < k; j++) {          /* d15: with pid:name, a repeated thread once, xN */
            const struct xhw_sample *s = &c->s[(t - 1 - j) & (XHW_SAMPLES - 1)];
            const struct xhw_sample *nx = &c->s[(t - 2 - j) & (XHW_SAMPLES - 1)];
            if (run == 0) {
                n = put(b, n, max, " ");
                n = puthex(b, n, max, s->thread);
                if (s->pid != 0xffffffffu) {
                    n = put(b, n, max, " ");
                    n = putdec(b, n, max, s->pid);
                    n = put(b, n, max, ":");
                    n = putname(b, n, max, s->name);
                }
            }
            run++;
            if (j + 1 == k || nx->thread != s->thread || nx->pid != s->pid) {
                n = xhw_put_run(b, n, max, run);
                run = 0;
            }
        }
        n = put(b, n, max, "\n");
        if (st->snap_ok && t != 0) {               /* d15: not for a processor never watched */
            n = xhw_put_marks(b, n, max, st, c, i);
        }
    }
    return n;
}

/* d15: one status line for the screen's last row, after the first record. The screen row holds
 * 156 characters at 720p: the short parts first, the ticks last (cut first). */
/* d16: each processor's decrementers since the last check, by the check's processor. A count lower
 * than the last one (xhw_park set it to 0, then it ran again) counts from 0. */
void xhw_tick_deltas(struct xhw_state *st, const struct xhw_cpu *cpus, unsigned int ncpu)
{
    unsigned int i, t;

    for (i = 0; i < ncpu && i < XHW_MAX_CPUS; i++) {
        t = cpus[i].ticks;
        st->tick_delta[i] = !st->tick_ok ? 0 : (t >= st->tick_prev[i] ? t - st->tick_prev[i] : t);
        st->tick_prev[i] = t;
    }
    st->tick_ok = 1;
}

/*
 * d16: the status line, drawn at every check from the first on, in this order:
 *   alive c<check> r<records> | t <decrementers per period, each processor>
 *   | L<lock word at 0x5180, hex>/<checks in a row it was not 0> | P<panicstr set: 1> D<debugger_cpu, - if -1>
 *   | e <external interrupts per period>/<last vector, hex>, each processor | i <idle mark, each processor>
 * '-': a processor the hook never ran on. The idle mark: o outside XenonSMPIdle's spin, I and the low
 * 16 bits of the last time base it read inside it. The idle marks come last: on a 156-column row
 * only they are cut, and only when every count is long (a storm).
 */
unsigned int xhw_format_alive(char *b, unsigned int max, const struct xhw_state *st,
                              const struct xhw_cpu *cpus, unsigned int ncpu)
{
    unsigned int n = 0, i, pir, k, v;

    (void) cpus;
    if (max == 0) {
        return 0;
    }
    b[0] = 0;
    n = put(b, n, max, "alive c");
    n = putdec(b, n, max, st->checks);
    n = put(b, n, max, " r");
    n = putdec(b, n, max, st->fires);
    n = put(b, n, max, " | t");
    for (i = 0; i < ncpu && i < XHW_MAX_CPUS; i++) {
        if (st->pir_of[i] >= XHW_MAX_CPUS) {
            n = put(b, n, max, " -");
            continue;
        }
        n = put(b, n, max, " ");
        n = putdec(b, n, max, st->tick_delta[i]);
    }
    n = put(b, n, max, " | L");
    n = putxmin(b, n, max, st->lock_word);
    n = put(b, n, max, "/");
    n = putdec(b, n, max, st->lock_held);
    n = put(b, n, max, st->panicstr != 0 ? " | P1 D" : " | P0 D");
    if (st->debugger_cpu == 0xffffffffu) {
        n = put(b, n, max, "-");
    } else {
        n = putdec(b, n, max, st->debugger_cpu);
    }
    n = put(b, n, max, " | e");
    for (i = 0; i < ncpu && i < XHW_MAX_CPUS; i++) {
        pir = st->pir_of[i];
        if (pir >= XHW_MAX_CPUS) {
            n = put(b, n, max, " -");
            continue;
        }
        n = put(b, n, max, " ");
        n = putdec(b, n, max, st->ext_delta[i]);
        n = put(b, n, max, "/");
        n = putxmin(b, n, max, xhw_marks[pir].ext_last);
    }
    n = put(b, n, max, " | i");
    for (i = 0; i < ncpu && i < XHW_MAX_CPUS; i++) {
        pir = st->pir_of[i];
        if (pir >= XHW_MAX_CPUS) {
            n = put(b, n, max, " -");
        } else if (!xhw_marks[pir].idle_in) {
            n = put(b, n, max, " o");
        } else {
            n = put(b, n, max, " I");
            v = xhw_marks[pir].idle_tb;
            for (k = 0; k < 4 && n + 1 < max; k++) {
                b[n++] = "0123456789abcdef"[(v >> (12 - 4 * k)) & 0xf];
            }
            b[n] = 0;
        }
    }
    return n;
}

/* d17: the screen's last text row as drawPanicLastRowCells lays it out (16 rows of margin, font_h rows a
 * text row): rows [*lo, *hi). 0 for a screen too small. One 32-bit division by the font height. */
int xhw_row_span(unsigned int height, unsigned int font_h, unsigned int *lo, unsigned int *hi)
{
    unsigned int rows;

    if (font_h == 0 || height < 64 || height > 4096) {
        return 0;
    }
    rows = (height - 32) / font_h;
    if (rows == 0) {
        return 0;
    }
    *lo = 16 + (rows - 1) * font_h;
    *hi = *lo + font_h;
    return 1;
}

/* d17: the screen copy's rows [first, end) without the status row's [lo, hi): up to two ranges,
 * r[0..1] and r[2..3], in order; returns how many (0 when the band is the row). */
unsigned int xhw_copy_ranges(unsigned int first, unsigned int end, unsigned int lo, unsigned int hi,
                             unsigned int *r)
{
    unsigned int n = 0, a, b;

    a = first;
    b = (end < lo) ? end : lo;
    if (a < b) {
        r[2 * n] = a;
        r[2 * n + 1] = b;
        n++;
    }
    a = (first > hi) ? first : hi;
    b = end;
    if (a < b) {
        r[2 * n] = a;
        r[2 * n + 1] = b;
        n++;
    }
    return n;
}

/* d18: the status row and the live row above it, rows [*lo, *hi): what the copy leaves alone and the
 * first draw blanks. */
int xhw_keep_span(unsigned int height, unsigned int font_h, unsigned int *lo, unsigned int *hi)
{
    unsigned int above = font_h * (1 + xhw_keep_extra);   /* d19: the live row, and the observer's rows */

    if (!xhw_row_span(height, font_h, lo, hi) || *lo < 16 + above) {
        return 0;
    }
    *lo = *lo - above;
    return 1;
}

/* d19: a period is claimed only forward: now after seen, by the serial-number rule. */
int xhw_period_ahead(unsigned int now, unsigned int seen)
{
    return (int) (now - seen) > 0;
}

/* d19: the release loop (XenonSMP.cpp's kReleaseLoop, n words from base + 4, base being the 0x60 word)
 * with the observer's dispatch: after the waiting part (its first 7 words, unchanged), "cmpwi r5,2" and
 * "beq" to an isync and a branch to entry; then the release path, unchanged and 8 bytes later. The
 * relative branches inside the release path move with it; "ba 0x100" is absolute. Returns the words
 * written to out (n + 4), or 0 if the loop is not the one expected or entry is out of branch range. */
unsigned int xhw_obs_release_loop(const unsigned int *orig, unsigned int n, unsigned int base,
                                  unsigned int entry, unsigned int *out)
{
    unsigned int i, k = 0, at, disp;

    if (n != 25 || orig[5] != 0x2C050000u || orig[6] != 0x4182FFE4u || orig[24] != 0x48000102u) {
        return 0;
    }
    for (i = 0; i < 7; i++) {
        out[k++] = orig[i];
    }
    out[k++] = 0x2C050000u | XHW_OBS_MAILBOX_GO;              /* cmpwi r5,2 */
    out[k++] = 0x41820000u | (((n + 2 - 8) * 4) & 0xFFFCu);   /* beq (word 8) to the isync (word n + 2) */
    for (i = 7; i < n; i++) {
        out[k++] = orig[i];
    }
    out[k++] = 0x4C00012Cu;                                   /* isync */
    at = base + 4 + k * 4;                                    /* this branch's address */
    disp = entry - at;
    if ((int) disp >= 0x02000000 || (int) disp < -0x02000000) {
        return 0;
    }
    out[k++] = 0x48000000u | (disp & 0x03FFFFFCu);            /* b entry */
    return k;
}

/* d19: the entry stub at XHW_OBS_CODE: r1 = stack_top, r3 = block, then xhw_obs_main's copy follows. */
void xhw_obs_stub(unsigned int *w, unsigned int block, unsigned int stack_top)
{
    w[0] = 0x3C200000u | (((stack_top + 0x8000u) >> 16) & 0xFFFFu);   /* lis  r1,ha(stack_top) */
    w[1] = 0x38210000u | (stack_top & 0xFFFFu);                       /* addi r1,r1,lo(stack_top) */
    w[2] = 0x3C600000u | (((block + 0x8000u) >> 16) & 0xFFFFu);       /* lis  r3,ha(block) */
    w[3] = 0x38630000u | (block & 0xFFFFu);                           /* addi r3,r3,lo(block) */
}

/* d21: test (C). XenonHangWatchLockTest's value: bits 0-7 the PIRs (of 3, 4, 5, at least two), bits 8-15 the
 * flags (XHW_LT_F_*), bits 16-23 log2 of the takes per thread (16 to 29; 0 means 28). The caller treats 0 as
 * "stop". Returns 0 or why not. */
const char *xhw_lt_config(unsigned int value, unsigned int *mask, unsigned int *flags, unsigned int *log2n)
{
    unsigned int m = value & 0xFFu, f = (value >> 8) & 0xFFu, l = (value >> 16) & 0xFFu, k, c = 0;

    if ((value >> 24) != 0) {
        return "bits above 23 set";
    }
    if (l == 0) {
        l = 28;
    }
    for (k = 0; k < 8; k++) {
        c += (m >> k) & 1u;
    }
    if ((m & ~XHW_LT_PIRS) != 0) {
        return "PIRs other than 3, 4, 5";
    }
    if (c < 2) {
        return "fewer than two threads";
    }
    if ((f & ~(XHW_LT_F_NOKILL | XHW_LT_F_OWNLINE | XHW_LT_F_BROKEN)) != 0) {
        return "unknown flags";
    }
    if (l < 16 || l > 29) {
        return "log2 of the takes outside 16 to 29";
    }
    *mask = m;
    *flags = f;
    *log2n = l;
    return 0;
}

/* d21: how many of the test's threads are done. */
unsigned int xhw_lt_done(const struct xhw_lt *t)
{
    unsigned int p, d = 0;
    for (p = 0; p < XHW_MAX_CPUS; p++) {
        if (((t->mask >> p) & 1u) != 0 && t->slot[p].done == 1) {
            d++;
        }
    }
    return d;
}

/* d21: the test's text (XenonHangWatchLockTestState), from a copy of the block; mailbox[PIR] as read. The
 * loss is judged only when every thread is done: the sum of the takes minus the counter. */
unsigned int xhw_lt_format(char *b, unsigned int max, const struct xhw_lt *t, const unsigned int *mailbox)
{
    unsigned int n = 0, p, k = 0, d = xhw_lt_done(t), takes = 0, inside = 0, counter;
    char dig[2] = { 0, 0 };

    counter = ((t->flags & XHW_LT_F_OWNLINE) != 0) ? t->line[1][0] : t->line[0][1];
    for (p = 0; p < XHW_MAX_CPUS; p++) {
        if (((t->mask >> p) & 1u) != 0) {
            k++;
            takes += t->slot[p].takes;
            inside += t->slot[p].inside;
        }
    }
    n = put(b, n, max, "run ");
    n = putdec(b, n, max, t->run);
    n = put(b, n, max, " pirs");
    for (p = 0; p < XHW_MAX_CPUS; p++) {
        if (((t->mask >> p) & 1u) != 0) {
            dig[0] = (char) ('0' + p);
            n = put(b, n, max, " ");
            n = put(b, n, max, dig);
        }
    }
    n = put(b, n, max, " flags 0x");
    n = putxmin(b, n, max, t->flags);
    n = put(b, n, max, ((t->flags & XHW_LT_F_NOKILL) != 0) ? " (no kill, " : " (kill, ");
    n = put(b, n, max, ((t->flags & XHW_LT_F_OWNLINE) != 0) ? "counter in its own line" : "counter in the lock's line");
    n = put(b, n, max, ((t->flags & XHW_LT_F_BROKEN) != 0) ? ", lock BROKEN: the control)" : ")");
    n = put(b, n, max, " 2^");
    n = putdec(b, n, max, t->log2n);
    n = put(b, n, max, " each: ");
    n = put(b, n, max, (d == k) ? "done " : "running ");
    n = putdec(b, n, max, d);
    n = put(b, n, max, "/");
    n = putdec(b, n, max, k);
    n = put(b, n, max, " counter ");
    n = putdec(b, n, max, counter);
    n = put(b, n, max, " takes ");
    n = putdec(b, n, max, takes);
    n = put(b, n, max, " lost ");
    if (d != k) {
        n = put(b, n, max, "-");
    } else if (takes >= counter) {
        n = putdec(b, n, max, takes - counter);
    } else {
        n = put(b, n, max, "negative ");
        n = putdec(b, n, max, counter - takes);
    }
    n = put(b, n, max, " inside ");
    n = putdec(b, n, max, inside);
    n = put(b, n, max, " lock ");
    n = putdec(b, n, max, t->line[0][0]);
    for (p = 0; p < XHW_MAX_CPUS; p++) {
        const struct xhw_lt_slot *s = &t->slot[p];
        if (((t->mask >> p) & 1u) == 0) {
            continue;
        }
        dig[0] = (char) ('0' + p);
        n = put(b, n, max, " | ");
        n = put(b, n, max, dig);
        n = put(b, n, max, ": started ");
        n = putdec(b, n, max, s->started);
        n = put(b, n, max, " done ");
        n = putdec(b, n, max, s->done);
        n = put(b, n, max, " takes ");
        n = putdec(b, n, max, s->takes);
        n = put(b, n, max, " waits ");
        n = putdec(b, n, max, s->waits);
        n = put(b, n, max, " fails ");
        n = putdec(b, n, max, s->fails);
        n = put(b, n, max, " inside ");
        n = putdec(b, n, max, s->inside);
        n = put(b, n, max, " left ");
        n = putdec(b, n, max, s->left);
        n = put(b, n, max, " tb ");
        n = puthex(b, n, max, s->tb0u);
        n = put(b, n, max, ":");
        n = puthex(b, n, max, s->tb0l);
        n = put(b, n, max, " ");
        n = puthex(b, n, max, s->tb1u);
        n = put(b, n, max, ":");
        n = puthex(b, n, max, s->tb1l);
        n = put(b, n, max, " mb ");
        n = putdec(b, n, max, mailbox[p]);
    }
    return n;
}

/* d19: the observer's rows (xenon_hw_obs.c's header has the picture): the fixed text and the slots. */
static void xhw_lay_text(struct xhw_obs *o, unsigned int row, unsigned int col, const char *s)
{
    for (; *s != 0; s++, col++) {
        if (col < XHW_OBS_COLS) {
            o->tmpl[row][col] = (unsigned short) ((unsigned char) *s | (XHW_OBS_C_LABEL << 8));
        }
    }
}

static void xhw_lay_slot(struct xhw_obs *o, unsigned int row, unsigned int col, unsigned int digits,
                         unsigned int how, unsigned int src, unsigned int f)
{
    struct xhw_obs_slot *sl;

    if (o->nslots >= XHW_OBS_SLOTS || col + digits > XHW_OBS_COLS) {
        return;
    }
    sl = &o->slot[o->nslots++];
    sl->row = (unsigned char) row;
    sl->col = (unsigned char) col;
    sl->digits = (unsigned char) digits;
    sl->how = (unsigned char) how;
    sl->src = (unsigned short) src;
    sl->f = (unsigned short) f;
}

/* "<label> <value>/<pass of its last change> ": 16 columns. */
static void xhw_lay_field(struct xhw_obs *o, unsigned int row, unsigned int col, char label, unsigned int f)
{
    char l[2];

    l[0] = label;
    l[1] = 0;
    xhw_lay_text(o, row, col, l);
    xhw_lay_slot(o, row, col + 2, 8, XHW_OBS_HOW_FIELD, XHW_OBS_V_VAL + f, f);
    xhw_lay_text(o, row, col + 10, "/");
    xhw_lay_slot(o, row, col + 11, 4, XHW_OBS_HOW_TEXT, XHW_OBS_V_LAST + f, f);
}

void xhw_obs_layout(struct xhw_obs *o)
{
    unsigned int r, c, k, i, row, e;
    char p[3];

    for (r = 0; r < XHW_OBS_ROWS; r++) {
        for (c = 0; c < XHW_OBS_COLS; c++) {
            o->tmpl[r][c] = (unsigned short) (' ' | (XHW_OBS_C_LABEL << 8));
        }
    }
    o->nslots = 0;
    p[0] = 'o';
    p[1] = (char) ('0' + (o->pir & 7));
    p[2] = 0;
    xhw_lay_text(o, 0, 0, p);
    xhw_lay_text(o, 0, 3, "n");
    xhw_lay_slot(o, 0, 5, 8, XHW_OBS_HOW_NEW, XHW_OBS_V_PASSES, 0);
    xhw_lay_text(o, 0, 14, "t");
    xhw_lay_slot(o, 0, 16, 8, XHW_OBS_HOW_TEXT, XHW_OBS_V_TB, 0);
    xhw_lay_text(o, 0, 25, "r");
    xhw_lay_slot(o, 0, 27, 8, XHW_OBS_HOW_TEXT, XHW_OBS_V_RATE, 0);
    xhw_lay_slot(o, 0, 36, 8, XHW_OBS_HOW_TEXT, XHW_OBS_V_RATE0, 0);
    xhw_lay_text(o, 0, 45, "f");
    xhw_lay_slot(o, 0, 47, 2, XHW_OBS_HOW_ALARM, XHW_OBS_V_FROZEN, 0);
    for (k = 0; k < o->nwords && k < XHW_OBS_WORDS; k++) {
        xhw_lay_field(o, 0, 50 + 16 * k, (k == 0) ? 'L' : (char) ('0' + k), k);
    }
    /* d20: the lock word's holder (a PIR and how it matched), then the phase cell's label; the cell
     * itself (XHW_OBS_PHASE_COL) is drawn by the observer before each step. */
    xhw_lay_text(o, 0, 115, "h");
    xhw_lay_slot(o, 0, 117, 1, XHW_OBS_HOW_CHAR, XHW_OBS_V_HOLD, 0);
    xhw_lay_slot(o, 0, 118, 1, XHW_OBS_HOW_CHAR, XHW_OBS_V_HOLDK, 0);
    /* d22: the lock mark's place and stage ("h 0p 6 3": PIR 0 holds it from place 6, before ptesync). */
    xhw_lay_slot(o, 0, 120, 1, XHW_OBS_HOW_CHAR, XHW_OBS_V_HOLDP, 0);
    xhw_lay_slot(o, 0, 122, 1, XHW_OBS_HOW_CHAR, XHW_OBS_V_HOLDS, 0);
    xhw_lay_text(o, 0, XHW_OBS_PHASE_COL - 2, "p");
    /* d20: one row per logical processor: its PIR (once known), d, i, s, k, the five latest samples. */
    for (i = 0; i < o->ncpu && i < XHW_OBS_CPUS && 1 + i < XHW_OBS_ROWS; i++) {
        row = 1 + i;
        xhw_lay_slot(o, row, 0, 1, XHW_OBS_HOW_CHAR, XHW_OBS_V_PIRC + i, 0);
        xhw_lay_field(o, row, 2, 'd', XHW_OBS_WORDS + XHW_OBS_CPU_FIELDS * i);
        xhw_lay_field(o, row, 18, 'i', XHW_OBS_WORDS + XHW_OBS_CPU_FIELDS * i + 1);
        xhw_lay_field(o, row, 34, 's', XHW_OBS_WORDS + XHW_OBS_CPU_FIELDS * i + 2);
        xhw_lay_field(o, row, 50, 'k', XHW_OBS_WORDS + XHW_OBS_CPU_FIELDS * i + 3);
        for (k = 0; k < XHW_OBS_RING; k++) {
            e = XHW_OBS_V_RING + 3 * (XHW_OBS_RING * i + k);
            xhw_lay_slot(o, row, 66 + 10 * k, 1, XHW_OBS_HOW_KU, e, 0);
            xhw_lay_slot(o, row, 67 + 10 * k, 8, XHW_OBS_HOW_TEXT, e, 0);
        }
    }
}

/* d19: the scanout's word index of pixel (x, y): XenonPE_Panic.cpp's xenonTiledIndex. */
unsigned int xhw_obs_tiled(unsigned int x, unsigned int y, unsigned int width)
{
    return (((y >> 5) * 32 * width + ((x >> 5) << 10) + (x & 3) + ((y & 1) << 2) +
             (((x & 31) >> 2) << 3) + (((y & 31) >> 1) << 6)) ^ ((y & 8) << 2));
}

/* d18: the time base, for the cost of the live row's draws (the host test sets xhw_test_tb). */
#ifdef XHW_HOST_TEST
unsigned int xhw_test_tb;
#define XHW_TB(v) ((v) = xhw_test_tb)
#else
#define XHW_TB(v) __asm__ volatile ("mftb %0" : "=r" (v))
#endif

/* d18: the cell's letter for an external interrupt's vector (XenonICRegs.hpp). */
unsigned int xhw_live_class(unsigned int vector)
{
    switch (vector) {
    case 0x08: case 0x10: case 0x70: case 0x78:
        return 'P';                                   /* the IPIs */
    case 0x14:
        return 'M';                                   /* SMC */
    case 0x20: case 0x24:
        return 'S';                                   /* SATA */
    case 0x2c: case 0x30: case 0x34: case 0x38:
        return 'U';                                   /* USB */
    case 0x40: case 0x44:
        return 'A';                                   /* XMA, audio */
    case 0x4c:
        return 'N';                                   /* Ethernet */
    case 0x58:
        return 'G';                                   /* Xenos */
    case 0x74:
        return 'K';                                   /* the clock */
    default:
        return 'X';
    }
}

static unsigned int xhw_live_bg(unsigned int ch)
{
    switch (ch) {
    case '.': return XHW_LIVE_GREY;
    case 'W': return XHW_LIVE_GREEN;
    case 'I': return XHW_LIVE_BLUE;
    case 'P': return XHW_LIVE_RED;
    default:  return XHW_LIVE_ORANGE;
    }
}

static void xhw_live_cost(struct xhw_mark *m, unsigned int t0)
{
    unsigned int t1, d;

    XHW_TB(t1);
    d = t1 - t0;
    m->live_ticks = m->live_ticks + d;
    if (d > m->live_max) {
        m->live_max = d;
    }
}

/* d18: "k 0009b2c4 00093a10": k or u (SRR1's PR), SRR0, LR; XHW_LIVE_PC_LEN characters, no terminator. */
void xhw_live_pc_text(char *f, unsigned int srr0, unsigned int srr1, unsigned int lr)
{
    unsigned int k;

    f[0] = (srr1 & XHW_MSR_PR) ? 'u' : 'k';
    f[1] = ' ';
    for (k = 0; k < 8; k++) {
        f[2 + k] = "0123456789abcdef"[(srr0 >> (28 - 4 * k)) & 0xf];
        f[11 + k] = "0123456789abcdef"[(lr >> (28 - 4 * k)) & 0xf];
    }
    f[10] = ' ';
}

/* d18: this PIR's cell. Called with interrupts off by the processor with this PIR only: nothing else
 * writes the cell or the mark. Draws only on a change. */
void xhw_live_cell(unsigned int pir, unsigned int ch)
{
    struct xhw_mark *m;
    unsigned int t0;

    if (xhw.live_glyph == 0 || pir >= XHW_MAX_CPUS) {
        return;
    }
    m = &xhw_marks[pir];
    if (m->live_cell == ch) {
        return;
    }
    XHW_TB(t0);
    m->live_cell = ch;
    xhw.live_glyph(pir * XHW_LIVE_COLS + XHW_LIVE_CELL_COL, ch, XHW_LIVE_FG, xhw_live_bg(ch));
    xhw_live_cost(m, t0);
}

/* d20: the live row's top pixel row: one font row above the status row. d19 drew it at the keep span's
 * top, which its observer rows moved up, so observer row 0 covered it (T6b). */
unsigned int xhw_live_top(unsigned int status_top, unsigned int font_h)
{
    return status_top - font_h;
}

/* d20: the observer's rows, XHW_OBS_ROWS of them above the live row, the last one directly above it. */
void xhw_obs_rows(unsigned int status_top, unsigned int font_h, unsigned int *y)
{
    unsigned int r;

    for (r = 0; r < XHW_OBS_ROWS; r++) {
        y[r] = xhw_live_top(status_top, font_h) - font_h * (XHW_OBS_ROWS - r);
    }
}

/* d18: the PC field, from the processor's own decrementer hook: every XHW_LIVE_PC_EVERY-th call draws
 * the characters that differ from what is on the screen. */
void xhw_live_pc(unsigned int pir, unsigned int srr0, unsigned int srr1, unsigned int lr,
                 unsigned int tbu, unsigned int tbl)
{
    struct xhw_mark *m;
    char f[XHW_LIVE_PC_LEN];
    unsigned int t0, i;

    if (xhw.live_glyph == 0 || pir >= XHW_MAX_CPUS) {
        return;
    }
    m = &xhw_marks[pir];
    m->live_dec = m->live_dec + 1;
    if (m->live_dec < XHW_LIVE_PC_EVERY) {
        return;
    }
    m->live_dec = 0;
    XHW_TB(t0);
    xhw_live_pc_text(f, srr0, srr1, lr);
    for (i = 0; i < XHW_LIVE_PC_LEN; i++) {
        if (m->live_pc[i] != f[i]) {
            m->live_pc[i] = f[i];
            xhw.live_glyph(pir * XHW_LIVE_COLS + XHW_LIVE_PC_COL + i, (unsigned char) f[i],
                           XHW_LIVE_TEXT, XHW_LIVE_BACK);
        }
    }
    if (xhw.stamp_glyph != 0) {                         /* d28: the stamp, with the PC field */
        xhw_stamp_text(f, xhw_stamp_of(tbu, tbl));
        for (i = 0; i < XHW_STAMP_LEN; i++) {
            if (m->live_ts[i] != f[i]) {
                m->live_ts[i] = f[i];
                xhw.stamp_glyph(pir * XHW_LIVE_COLS + XHW_STAMP_COL + i, (unsigned char) f[i],
                                XHW_LIVE_FG, XHW_LIVE_BACK);
            }
        }
    }
    xhw_live_cost(m, t0);
}

/* d28: a stamp: the time base's bits 16 to 47 (1.314 ms a unit at 49.875 MHz), without 64-bit arithmetic. */
unsigned int xhw_stamp_of(unsigned int tbu, unsigned int tbl)
{
    return (tbu << XHW_STAMP_SHIFT) | (tbl >> XHW_STAMP_SHIFT);
}

/* d28: its XHW_STAMP_LEN hex digits, not terminated. */
void xhw_stamp_text(char *f, unsigned int stamp)
{
    unsigned int k;

    for (k = 0; k < XHW_STAMP_LEN; k++) {
        f[k] = "0123456789abcdef"[(stamp >> (4 * (XHW_STAMP_LEN - 1 - k))) & 0xf];
    }
}

/* d28: the stamp row's top pixel row: the keep span's top, xhw_keep_extra rows above the live row (it
 * counts the stamp row itself, and the observer's rows below it if the observer is on). */
unsigned int xhw_stamp_top(unsigned int status_top, unsigned int font_h)
{
    return xhw_live_top(status_top, font_h) - font_h * xhw_keep_extra;
}

/* d18: the copy cell: the PIR of the processor beginning a band, XHW_LIVE_NONE after the band. Only the
 * band copy's thread calls it; interrupts may be on, so its time is kept apart from the marks'. */
void xhw_live_copy(unsigned int pir)
{
    unsigned int ch, t0, t1, d;

    if (xhw.live_glyph == 0) {
        return;
    }
    ch = (pir < XHW_MAX_CPUS) ? '0' + pir : '.';
    if (xhw.copy_cell == ch) {
        return;
    }
    XHW_TB(t0);
    xhw.copy_cell = ch;
    xhw.live_glyph(XHW_LIVE_COPY_COL, ch, XHW_LIVE_FG, (ch == '.') ? XHW_LIVE_GREY : XHW_LIVE_MAGENTA);
    XHW_TB(t1);
    d = t1 - t0;
    xhw.copy_ticks = xhw.copy_ticks + d;
    if (d > xhw.copy_max) {
        xhw.copy_max = d;
    }
}

#ifndef XHW_HOST_TEST

static char xhw_text[4096];
static char xhw_alive_text[256];

extern unsigned int ml_phys_read(unsigned int paddr);   /* already imported by XenonSMP.cpp */

/* d15: the process of the interrupted thread (the current one, so its task and proc are live). */
static void xhw_proc(unsigned int thread, unsigned int *pid, char *name)
{
    unsigned int task, proc, i;

    *pid = 0xffffffffu;
    for (i = 0; i < XHW_NAME_LEN; i++) {
        name[i] = 0;
    }
    task = R32(thread, XHW_THREAD_TASK);
    if (task == 0 || (task & 3) != 0) {
        return;
    }
    proc = R32(task, XHW_TASK_PROC);
    if (proc == 0 || (proc & 3) != 0) {
        return;
    }
    *pid = R32(proc, XHW_PROC_PID);
    for (i = 0; i < XHW_NAME_LEN; i++) {
        name[i] = *((volatile char *) proc + XHW_PROC_COMM + i);
        if (name[i] == 0) {
            break;
        }
    }
}

/* d15: the kernel's words, once a check, by the processor holding the period. */
static void xhw_snapshot(struct xhw_state *st, unsigned int tbl)
{
    unsigned int i, pp, e, lock;

    st->tb_now = tbl;
    xhw_tick_deltas(st, xhw_cpus, XHW_MAX_CPUS);        /* d16 */
    for (i = 0; i < XHW_MAX_CPUS; i++) {
        pp = (st->perproc_table != 0) ? R32(st->perproc_table, i * 16 + 0xC) : 0;
        if (pp == 0 || (pp & 3) != 0) {
            continue;
        }
        e = R32(pp, XHW_PP_EXTERNALS);
        st->ext_delta[i] = st->snap_ok ? e - st->ext_prev[i] : 0;
        st->ext_prev[i]  = e;
        st->sigp_word[i] = R32(pp, XHW_PP_SIGP_WORD);
        st->sigp0[i]     = R32(pp, XHW_PP_SIGP0_COUNT);
        st->sigp2[i]     = R32(pp, XHW_PP_SIGP2_COUNT);
    }
    lock = ml_phys_read(XHW_TLBIE_LOCK);
    st->lock_word = lock;
    st->lock_held = (lock != 0) ? st->lock_held + 1 : 0;
    st->panicstr      = (st->panicstr_p != 0) ? *st->panicstr_p : 0;
    st->debugger_cpu  = (st->debugger_cpu_p != 0) ? *st->debugger_cpu_p : 0;
    st->debugger_sync = (st->debugger_sync_p != 0) ? *st->debugger_sync_p : 0;
    st->snap_ok = 1;
}

/* d15: once, after the first record with stopped processors: one AST message to each through
 * Tiger's cpu_signal; the message word before, the return value and the target's IPI count kept. */
static void xhw_probe_stopped(struct xhw_state *st, unsigned int mask)
{
    unsigned int i, pp;

    if (!st->probe_on || st->probe == 0 || st->probe_mask != 0 || mask == 0) {
        return;
    }
    st->probe_mask  = mask;
    st->probe_check = st->checks;
    for (i = 0; i < XHW_MAX_CPUS; i++) {
        if ((mask & (1u << i)) == 0) {
            continue;
        }
        pp = (st->perproc_table != 0) ? R32(st->perproc_table, i * 16 + 0xC) : 0;
        st->probe_word[i] = (pp != 0 && (pp & 3) == 0) ? R32(pp, XHW_PP_SIGP_WORD) : 0;
        st->probe_ipi[i]  = (st->pir_of[i] < XHW_MAX_CPUS) ? xhw_marks[st->pir_of[i]].ext_ipi : 0;
        __asm__ volatile ("sync" ::: "memory");
        st->probe_ret[i]  = st->probe(i);
    }
}

int xhw_claim(volatile unsigned int *period, unsigned int seen, unsigned int now)
{
    unsigned int prev;

    __asm__ volatile (
        "1: lwarx   %0,0,%1\n"
        "   cmpw    %0,%2\n"
        "   bne-    2f\n"
        "   stwcx.  %3,0,%1\n"
        "   bne-    1b\n"
        "   isync\n"
        "2:\n"
        : "=&r" (prev) : "r" (period), "r" (seen), "r" (now) : "cc", "memory");
    return prev == seen;
}

static inline unsigned int xhw_sprg1(void)
{
    unsigned int v;
    __asm__ volatile ("mfsprg %0,1" : "=r" (v));
    return v;
}

/* This processor's number, as the hook reads it (SPRG1 -> per_proc's cpu_number); -1 if unknown. */
static int xhw_self(void)
{
    unsigned int thread = xhw_sprg1(), cpu;

    if (thread == 0) {
        return -1;
    }
    cpu = *(volatile unsigned short *) R32(thread, XHW_ACT_PER_PROC);
    return (cpu < XHW_MAX_CPUS) ? (int) cpu : -1;
}

/* d14: XenonCPU::quiesceCPU, on the processor that goes offline, interrupts off. */
void xenon_hw_park_self(void)
{
    int cpu = xhw_self();

    if (cpu >= 0) {
        xhw_park(&xhw_cpus[cpu]);
        __asm__ volatile ("sync" ::: "memory");
    }
}

/* d14: XenonPE::haltRestart. Tiger's shutdown and restart do not stop the other processors
 * (halt_all_cpus calls PEHaltRestart directly), so the watch is switched off first: no record
 * of a machine that is going down on purpose. */
void xenon_hw_off(void)
{
    xhw.enabled = 0;
    __asm__ volatile ("sync" ::: "memory");
}

int xenon_hw_hook(int type, void *ssp, unsigned int dsisr, unsigned long long dar)
{
    unsigned int thread, cpu, tbu, tbl, tbu2, now, seen, mask, pid, pir, srr0, srr1, lr;
    int beat_stalled;
    char name[XHW_NAME_LEN];

    (void) dsisr;
    (void) dar;
    if (type != XHW_T_DECREMENTER || !xhw.enabled) {
        return XHW_NOT_HANDLED;
    }
    thread = xhw_sprg1();
    if (thread == 0) {
        return XHW_NOT_HANDLED;
    }
    cpu = *(volatile unsigned short *) R32(thread, XHW_ACT_PER_PROC);   /* per_proc's cpu_number */
    if (cpu >= XHW_MAX_CPUS) {
        return XHW_NOT_HANDLED;
    }
    do {
        __asm__ volatile ("mftbu %0" : "=r" (tbu));
        __asm__ volatile ("mftb %0"  : "=r" (tbl));
        __asm__ volatile ("mftbu %0" : "=r" (tbu2));
    } while (tbu != tbu2);
    __asm__ volatile ("mfspr %0, 1023" : "=r" (pir));   /* d15: the mapping is measured, not assumed */
    if (xhw.pir_of[cpu] != pir) {                       /* a store only once: the line stays shared */
        xhw.pir_of[cpu] = pir;
    }
    xhw_proc(thread, &pid, name);
    srr0 = R32(ssp, XHW_SAVE_SRR0_LO);
    srr1 = R32(ssp, XHW_SAVE_SRR1_LO);
    lr   = R32(ssp, XHW_SAVE_LR_LO);
    xhw_note2(&xhw_cpus[cpu], tbl, srr0, srr1, lr, thread, pid, name);
    xhw_live_pc(pir, srr0, srr1, lr, tbu, tbl);         /* d18: every XHW_LIVE_PC_EVERY-th; d28: + stamp */

    now  = xhw_period(tbu, tbl, xhw.shift);
    seen = xhw.period;
    if (!xhw_period_ahead(now, seen) || !xhw_claim(&xhw.period, seen, now)) {   /* d19: forward only */
        return XHW_NOT_HANDLED;
    }
    __asm__ volatile ("sync" ::: "memory");
    xhw_live_cell(pir, 'W');                            /* d18: in the check and its draw */
    xhw_snapshot(&xhw, tbl);
    if (xhw_check(&xhw, xhw_cpus, XHW_MAX_CPUS, &mask, &beat_stalled) && xhw.emit != 0) {
        unsigned int len = xhw_format(xhw_text, sizeof(xhw_text), &xhw, xhw_cpus, XHW_MAX_CPUS, mask,
                                      beat_stalled, "XenonPE hang watch (no panic)");
        xhw.emit(xhw_text, len);
        xhw_probe_stopped(&xhw, mask);
    }
    if (xhw.alive != 0) {                               /* d16: at every check, from the first on */
        unsigned int t0, t1, len;
        __asm__ volatile ("mftb %0" : "=r" (t0));
        len = xhw_format_alive(xhw_alive_text, sizeof(xhw_alive_text), &xhw, xhw_cpus, XHW_MAX_CPUS);
        xhw.alive(xhw_alive_text, len);
        __asm__ volatile ("mftb %0" : "=r" (t1));
        xhw.alive_ticks = t1 - t0;
        if (xhw.alive_ticks > xhw.alive_max) {
            xhw.alive_max = xhw.alive_ticks;
        }
    }
    xhw_live_cell(pir, '.');
    __asm__ volatile ("sync" ::: "memory");
    return XHW_NOT_HANDLED;
}

#endif

/* d22: the lock marks (xenon_hw.h; docs/platform-log.md, entry "d22"). Tiger 10.4.11's words from each 64-bit
 * place's take ("li rD,1") to its release ("stw rZ,0x5180(0)"), from otool/dd of mach_kernel def99c6e; the
 * kernel compares them word by word before it writes anything of the marks. */
const struct xhw_lm_place xhw_lm_places[XHW_LM_PLACES] = {
    { 3, 11, 6, 7, 5, 0, 0, {   /* _hw_rem_map +0x674 (0x9d974), 64-bit: r0 is next written at the return */
        0x38a00001, 0x40c200ac, 0x7ca0492d, 0x40c2ffe8, 0x7c00ba64, 0x7c0006ac, 0x7c00046c, 0x7c4004ac,
        0x38000000, 0x56a2e77e, 0x90005180 }, 4,
        { 0x38a05300, 0x7ca0292d, 0x80a90000, 0x7ca52b79, 0x41e2ff34, 0x4bfffff4 } },     /* wait at 0x9da24 */
    { 4, 18, 14, 16, 2, 2, 1, { /* _hw_rem_map +0x918 (0x9dc18), 64-bit, block removal: the tlbie loop, then
                                 * li r2,0 between tlbsync and ptesync (the stub sets it after its mark) */
        0x38400001, 0x40c200f0, 0x7c40392d, 0x40c2ffec, 0x7b627464, 0x78420544, 0x34a5ffff, 0x7c42c278,
        0x7b62012c, 0x78420400, 0x7c001264, 0x3b7b1000, 0x40e0ffe0, 0x7c0006ac, 0x7c00046c, 0x38400000,
        0x7c4004ac, 0x90405180 }, 4,       /* B at the tlbie loop's head: before every tlbie, as Linux */
        { 0x38405300, 0x7c40112d, 0x80470000, 0x7c421379, 0x41e2fef4, 0x4bfffff4 } },     /* wait at 0x9dd0c */
    { 6, 19, 13, 16, 0, 0, 1, { /* _handlePF +0x770 (0xa0350), 64-bit: li r0,0 before tlbie; two rldimi/rldicl
                                 * of r7 and r2 between tlbsync and ptesync (copied) */
        0x38000001, 0x40c200ac, 0x7c00492d, 0x796c026c, 0x78c8a4a2, 0x40c2ffe4, 0x394a0001, 0x798b0400,
        0x38000000, 0x7c005a64, 0x7d074378, 0x7c0006ac, 0x78e7712c, 0x7c00046c, 0x78e7e58c, 0x78c23682,
        0x7c4004ac, 0x7ce71278, 0x90005180 }, 6,    /* the take's bne is word 5 (two rld* between) */
        { 0x38e05300, 0x7ce0392d, 0x80090000, 0x7c000379, 0x41e2ff38, 0x4bfffff4 } },     /* wait at 0xa0400 */
    { 8, 11, 8, 9, 0, 0, 1, {   /* _hw_protect_gv +0x6cc (0xa2dac), 64-bit: li r0,0 before tlbie */
        0x38000001, 0x40c20034, 0x7c00412d, 0x40c2ffec, 0x78420400, 0x38000000, 0x7c001264, 0x7c0006ac,
        0x7c00046c, 0x7c4004ac, 0x90005180 }, 4,
        { 0x38a05300, 0x7ca0292d, 0x80080000, 0x7c000379, 0x41e2ffb0, 0x4bfffff4 } }      /* wait at 0xa2de4 */
};

/* d24: the group lock's wait loop at 0xa2e20 (the routine at 0xa2e00: lwarx/ori 1 on the PTE group's word). */
const unsigned int xhw_lm_group_wait[6] = {
    0x38c05300, 0x7cc0312d, 0x80c70000, 0x54c007ff, 0x41e2ffd0, 0x4bfffff4
};

/* d22: "b to" at from (relative, +-32 MiB); 0 if it does not reach. */
unsigned int xhw_lm_branch(unsigned int from, unsigned int to)
{
    unsigned int d = to - from;

    if ((d & 3u) != 0 || d + 0x02000000u >= 0x04000000u) {
        return 0;
    }
    return 0x48000000u | (d & 0x03FFFFFCu);
}

/* d22: place k's two stubs at stub_addr (the take's li at li_addr). The take's stub replaces "li rD,1":
 *   mfsprg rD,0; ori rD,rD,place<<4|1; b li+4                      (the bne and the stwcx. follow in place)
 * The sync stub replaces tlbsync, after the eieio:
 *   mfsprg rS,0; ori rS,rS,place<<4|2; stw rS,0x5180(0); tlbsync; <Tiger's words up to ptesync, without a
 *   "li rS,0">; ori rS,rS,1; stw rS,0x5180(0); [li rS,0]; ptesync; b <the word after Tiger's ptesync>
 * Two stores more per take (the take's own store carries stage 1). */
unsigned int xhw_lm_build(unsigned int k, unsigned int li_addr, unsigned int stub_addr, unsigned int *out,
                          unsigned int max)
{
    const struct xhw_lm_place *p;
    unsigned int n = 0, i, b, s, d, mark;

    if (k >= XHW_LM_PLACES || max < XHW_LM_STUB_WORDS) {
        return 0;
    }
    p = &xhw_lm_places[k];
    d = p->rd;
    s = p->rs;
    mark = p->place << 4;
    out[n++] = 0x7C1042A6u | (d << 21);                          /* mfsprg rD,0 (mfspr rD,272) */
    out[n++] = 0x60000000u | (d << 21) | (d << 16) | mark | 1u;  /* ori rD,rD,place<<4|1 */
    b = xhw_lm_branch(stub_addr + 4 * n, li_addr + 4);
    if (b == 0) {
        return 0;
    }
    out[n++] = b;
    out[n++] = 0x7C1042A6u | (s << 21);                          /* mfsprg rS,0 */
    out[n++] = 0x60000000u | (s << 21) | (s << 16) | mark | 2u;  /* ori rS,rS,place<<4|2 */
    out[n++] = 0x90000000u | (s << 21) | XHW_LM_LOCK;           /* stw rS,0x5180(0) */
    out[n++] = p->words[p->sync];                                /* tlbsync */
    for (i = p->sync + 1; i < p->ptesync; i++) {
        if (p->words[i] == (0x38000000u | (s << 21))) {          /* li rS,0: the stub sets it after its mark */
            continue;
        }
        if (n + 6 > max) {
            return 0;
        }
        out[n++] = p->words[i];
    }
    out[n++] = 0x60000000u | (s << 21) | (s << 16) | 1u;         /* ori rS,rS,1: stage 3 */
    out[n++] = 0x90000000u | (s << 21) | XHW_LM_LOCK;           /* stw rS,0x5180(0) */
    if (p->zero != 0) {
        out[n++] = 0x38000000u | (s << 21);                      /* li rS,0: the release stores it */
    }
    out[n++] = p->words[p->ptesync];                             /* ptesync */
    b = xhw_lm_branch(stub_addr + 4 * n, li_addr + 4 * (p->ptesync + 1));
    if (b == 0) {
        return 0;
    }
    out[n++] = b;
    return n;
}

/* d23: the four words a parts value sets at place k (addresses and words); stub: xhw_lm_build's full stub (both
 * stores in). Returns XHW_LM_VARS, or 0 if the place, the value or a branch is not possible. */
unsigned int xhw_lm_vars(unsigned int k, unsigned int li_addr, unsigned int stub_addr, const unsigned int *stub,
                         unsigned int n, unsigned int parts, unsigned int *addr, unsigned int *word)
{
    const struct xhw_lm_place *p;
    unsigned int stw, i, m = 0, bt, bs;

    if (k >= XHW_LM_PLACES || parts > XHW_LM_P_MAX || n < 8) {
        return 0;
    }
    p = &xhw_lm_places[k];
    stw = 0x90000000u | (p->rs << 21) | XHW_LM_LOCK;
    bt = xhw_lm_branch(li_addr, stub_addr);
    bs = xhw_lm_branch(li_addr + 4 * p->sync, stub_addr + 12);
    if (bt == 0 || bs == 0) {
        return 0;
    }
    for (i = 3; i < n && m < 2; i++) {
        if (stub[i] == stw) {
            addr[2 + m] = stub_addr + 4 * i;
            m++;
        }
    }
    if (m != 2) {
        return 0;
    }
    addr[0] = li_addr;
    word[0] = (parts & XHW_LM_P_TAKE) ? bt : (0x7C1042A6u | (p->rd << 21));   /* else the lock owner's mfsprg */
    addr[1] = li_addr + 4 * p->sync;
    word[1] = (parts & XHW_LM_P_SYNC) ? bs : p->words[p->sync];                /* else Tiger's tlbsync */
    word[2] = (parts & XHW_LM_P_ST2) ? stw : 0x60000000u;
    word[3] = (parts & XHW_LM_P_ST3) ? stw : 0x60000000u;
    return XHW_LM_VARS;
}

/* d24: the target of a bc (opcode 16, AA = LK = 0) at from; 0 if the word is not one. */
static unsigned int xhw_lm_bc_target(unsigned int from, unsigned int w)
{
    unsigned int d = w & 0xFFFCu;

    if ((w >> 26) != 16u || (w & 3u) != 0) {
        return 0;
    }
    if (d & 0x8000u) {
        d |= 0xFFFF0000u;
    }
    return from + d;
}

unsigned int xhw_lm_wait_addr(unsigned int k, unsigned int li_addr)
{
    if (k >= XHW_LM_PLACES) {
        return 0;
    }
    return xhw_lm_bc_target(li_addr + 4, xhw_lm_places[k].words[1]);
}

/* d24: or 1,1,1; li rK,0x5300; stwcx. rK,0,rK; lwz rL,0(rB); test.; bne -8; or 2,2,2; b retry. The wait loop
 * must be Tiger's shape: its fifth word a "beq" (BO 12 to 15, BI 2) to the retry, its sixth "b -12". */
unsigned int xhw_lm_build_a(unsigned int wait_addr, const unsigned int *wait, unsigned int stub_addr, unsigned int *out)
{
    unsigned int retry = xhw_lm_bc_target(wait_addr + 16, wait[4]), b;

    if (retry == 0 || ((wait[4] >> 21) & 0x1Cu) != 0x0Cu || ((wait[4] >> 16) & 0x1Fu) != 2u ||
        wait[5] != 0x4BFFFFF4u || (wait[0] & 0xFC1FFFFFu) != 0x38005300u) {
        return 0;
    }
    out[0] = XHW_LM_CCTPL;
    out[1] = wait[0];
    out[2] = wait[1];
    out[3] = wait[2];
    out[4] = wait[3];
    out[5] = 0x4082FFF8u;                                        /* bne cr0,-8: to the lwz while held */
    out[6] = XHW_LM_CCTPM;
    b = xhw_lm_branch(stub_addr + 28, retry);
    if (b == 0) {
        return 0;
    }
    out[7] = b;
    return XHW_LM_A_WORDS;
}

/* d24: isync; ptesync; <the word after the take's bne>; b <the next word>. */
unsigned int xhw_lm_build_b(unsigned int k, unsigned int li_addr, unsigned int stub_addr, unsigned int *out)
{
    const struct xhw_lm_place *p;
    unsigned int w, b;

    if (k >= XHW_LM_PLACES) {
        return 0;
    }
    p = &xhw_lm_places[k];
    w = p->words[p->btake];
    if (p->btake < 2 || p->btake >= p->sync || (p->words[p->btake - 1] >> 26) != 16u || (w >> 26) == 16u ||
        (w >> 26) == 18u) {                                      /* after a bc, and not a branch itself */
        return 0;
    }
    out[0] = 0x4C00012Cu;                                        /* isync */
    out[1] = 0x7C4004ACu;                                        /* ptesync */
    out[2] = w;
    b = xhw_lm_branch(stub_addr + 12, li_addr + 4 * (p->btake + 1));
    if (b == 0) {
        return 0;
    }
    out[3] = b;
    return XHW_LM_B_WORDS;
}

unsigned int xhw_lm_vars_ab(unsigned int k, unsigned int li_addr, unsigned int a_stub, unsigned int b_stub,
                            unsigned int parts, unsigned int *addr, unsigned int *word)
{
    const struct xhw_lm_place *p;
    unsigned int wa, ba, bb;

    if (k >= XHW_LM_PLACES || parts > XHW_LM_P_MAX) {
        return 0;
    }
    p = &xhw_lm_places[k];
    wa = xhw_lm_wait_addr(k, li_addr);
    if (wa == 0) {
        return 0;
    }
    ba = xhw_lm_branch(wa, a_stub);
    bb = xhw_lm_branch(li_addr + 4 * p->btake, b_stub);
    if (ba == 0 || bb == 0) {
        return 0;
    }
    addr[0] = wa;
    word[0] = (parts & XHW_LM_P_LOW) ? ba : p->wait[0];
    addr[1] = li_addr + 4 * p->btake;
    word[1] = (parts & XHW_LM_P_PTESYNC) ? bb : p->words[p->btake];
    return 2;
}

unsigned int xhw_lm_vars_group(unsigned int group_addr, unsigned int a_stub, unsigned int parts, unsigned int *word)
{
    unsigned int ba = xhw_lm_branch(group_addr, a_stub);

    if (ba == 0 || parts > XHW_LM_P_MAX) {
        return 0;
    }
    *word = (parts & XHW_LM_P_LOW) ? ba : xhw_lm_group_wait[0];
    return 1;
}
