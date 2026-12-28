/*
 * xhw_test.c: host test of XenonPlatform's hang watch (src/PE/HangWatch/xenon_hw.c).
 *   cc -std=c99 -Wall -W -DXHW_HOST_TEST -I src/PE/HangWatch -o /tmp/xhw_test \
 *      test/xhw_test.c src/PE/HangWatch/xenon_hw.c && /tmp/xhw_test
 * What it checks:
 *   1. the ring: the newest sample is at (ticks - 1) % 8, and ticks counts every note;
 *   2. the period from a 64-bit timebase without 64-bit arithmetic;
 *   3. the check: a processor that never ticked is not watched; one whose ticks stand still for
 *      cpu_limit checks is reported (not one check earlier); records come refire checks apart and
 *      stop at max_fires;
 *   4. the user heartbeat: not armed at 0, reported after beat_limit unchanged checks, disarmed by 0;
 *   5. the record's text: the stopped processor, the samples newest first with k/u, the threads,
 *      no more samples than ticks; it never overruns a short buffer and is always terminated;
 *   6. d14: a parked processor (xhw_park) is not watched, and after a restart is watched again from 1.
 *   7. d15: repeated samples and threads are written once with xN; pid:name follows a thread; the
 *      kernel line and the marks line appear once a snapshot was taken, with the age in ms, the
 *      external count per period, the idle mark, the probe; the alive line; the struct sizes.
 *   8. d16: the decrementers per period (0 at the first snapshot, from 0 after a park); the alive
 *      line before any record, in the lead's order (check, decrementers, lock word, panicstr and
 *      debugger_cpu, externals and last vector, idle marks); six processors fit the 156-column row,
 *      and in an interrupt storm only the idle marks pass column 156.
 *  10. d18: the live row: the keep span (1024 to 1056 at 1080), the vector classes, the PC field's
 *      text, the layout within 720p's 156 columns; nothing drawn while off; a cell drawn only on a
 *      change, at PIR * 25 + 2; the PC field every 16th decrementer, only its changed characters; the
 *      copy cell; each draw's cost per PIR, the copy cell's apart;
 *   9. d17: the status row's rows for a screen height (720: 688 to 704, the band of 16 rows that starts
 *      at 688); the screen copy's ranges without them for every band size (32, 16, 8 rows, the whole
 *      screen): the row never copied, every other row copied exactly once.
 *  11. d19: a period claimed only forward (also across the counter's wrap); the keep span with the
 *      observer's three rows (624 to 704 at 720p, 976 to 1056 at 1080p; d18's without them); the
 *      release loop with the observer's dispatch (the waiting part and the release path unchanged,
 *      the branches decoded to their targets, within OpenBIOS's free words up to 0x100); the entry stub
 *      decoded; one cell's row pair is one 128-byte line of the scanout; the observer's passes drawn
 *      into a 1280x720 scanout and read back cell by cell through the font: its counter, the time base,
 *      its rate, the words with the pass of their last change, green only when changed in the latest
 *      pass, the decrementer ring (k/u), nothing drawn outside its rows and columns, an unchanged cell
 *      not redrawn until the full redraw.
 *  12. d20: the live row one font row above the status row and the observer's four rows above it, all
 *      inside the keep span and none on another (720p: 608, 624, 640, 656, live 672, status 688); the
 *      processor rows filled from each slot's PIR word and PerProcTable entry at every pass (a slot not
 *      yet known shows '-', and is picked up once its PIR and per_proc appear); s and k from the
 *      per_proc; the five latest samples; the lock word's holder named by the per_proc's physical
 *      ('p') or virtual ('v') address, '-' when free, '?' otherwise; the phase cell 'd' after a pass.
 *  13. d21: test (C)'s block: every offset its code reads, the size, the place between the observer's
 *      stack and the GPU heap; the value of XenonHangWatchLockTest (PIRs of 3 to 5, at least two; flags;
 *      log2 16 to 29, 0 meaning 28); the text while running (no loss judged) and when done (the sum of the
 *      takes minus the counter), with either counter word.
 *  14. d28: the stamp row: a stamp from the time base's two words (bits 16 to 47), its 8 digits; the row at
 *      the keep span's top (720p: 592 above the observer's four rows, 656 without the observer; d27's span
 *      without the key); Tiger's stamp drawn with the PC field only, its changed digits only, at PIR * 25 +
 *      4, its time in the live row's cost; nothing drawn while the row is off; the observer's stamp in its
 *      own group, read back from a scanout, only its changed digits, nothing else touched; the wait's pieces
 *      (17 of at most 10 ms in a pass, summing to the pass; one without the stamp); the block's new words
 *      after every d27 word, the mark still one 128-byte line.
 *   (Compile with test/xhw_test.c src/PE/HangWatch/xenon_hw.c src/PE/HangWatch/xenon_hw_obs.c.)
 * Exit 0 when all pass.
 */
#define _POSIX_C_SOURCE 200112L   /* d20: posix_memalign */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenon_hw.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void reset(struct xhw_state *st, struct xhw_cpu *c)
{
    memset(st, 0, sizeof(*st));
    memset(c, 0, sizeof(struct xhw_cpu) * XHW_MAX_CPUS);
    st->shift = 26;
    st->cpu_limit = 2;
    st->beat_limit = 8;
    st->refire = 8;
    st->max_fires = 4;
}

static int check(struct xhw_state *st, struct xhw_cpu *c, unsigned int *mask, int *b)
{
    return xhw_check(st, c, XHW_MAX_CPUS, mask, b);
}

/* d18: a fake live_glyph that records each character and advances the time base by 7 ticks */
extern unsigned int xhw_test_tb;
static unsigned int live_n, live_col[64], live_ch[64], live_fg[64], live_bg[64];
static void live_rec(unsigned int col, unsigned int ch, unsigned int fg, unsigned int bg)
{
    if (live_n < 64) {
        live_col[live_n] = col;
        live_ch[live_n] = ch;
        live_fg[live_n] = fg;
        live_bg[live_n] = bg;
    }
    live_n++;
    xhw_test_tb += 7;
}

/* d28: the same for the stamp row */
static unsigned int stamp_n, stamp_col[64], stamp_ch[64], stamp_fg[64];
static void stamp_rec(unsigned int col, unsigned int ch, unsigned int fg, unsigned int bg)
{
    (void) bg;
    if (stamp_n < 64) {
        stamp_col[stamp_n] = col;
        stamp_ch[stamp_n] = ch;
        stamp_fg[stamp_n] = fg;
    }
    stamp_n++;
    xhw_test_tb += 7;
}


/* d19: the observer's scanout, read back through a synthetic font (glyph rows unique per character). */
#define OBS_W 1280
#define OBS_H 720
static unsigned char obs_font[256 * 16];
static unsigned int *obs_fb;

static void obs_font_init(void)
{
    unsigned int c, gy;
    for (c = 0; c < 256; c++) {
        for (gy = 0; gy < 16; gy++) {
            obs_font[c * 16 + gy] = (c == ' ') ? 0 : (unsigned char) ((gy < 8) ? (c ^ (gy * 0x25)) | 1 : (c * 3 + gy) | 0x80);
        }
    }
}

/* The character in a cell (0 if no glyph matches) and its foreground (the back colour if blank). */
static unsigned int obs_cell_y(const struct xhw_obs *o, unsigned int y0, unsigned int col, unsigned int *fg)
{
    unsigned int x0 = 16 + col * 8, gy, gx, c, bits[16], v;
    *fg = o->c_back;
    for (gy = 0; gy < 16; gy++) {
        bits[gy] = 0;
        for (gx = 0; gx < 8; gx++) {
            v = obs_fb[xhw_obs_tiled(x0 + gx, y0 + gy, o->width)];
            if (v != o->c_back) {
                bits[gy] |= 1u << gx;
                *fg = v;
            }
        }
    }
    for (c = 0; c < 256; c++) {
        for (gy = 0; gy < 16 && obs_font[c * 16 + gy] == bits[gy]; gy++) {
        }
        if (gy == 16) {
            return c;
        }
    }
    return 0;
}

static unsigned int obs_cell(const struct xhw_obs *o, unsigned int row, unsigned int col, unsigned int *fg)
{
    return obs_cell_y(o, o->y[row], col, fg);
}

static void obs_text(const struct xhw_obs *o, unsigned int row, unsigned int col, unsigned int n, char *out)
{
    unsigned int i, fg, c;
    for (i = 0; i < n; i++) {
        c = obs_cell(o, row, col + i, &fg);
        out[i] = (c == 0) ? '?' : (char) c;
    }
    out[n] = 0;
}

static unsigned int obs_fg_at(const struct xhw_obs *o, unsigned int row, unsigned int col)
{
    unsigned int fg;
    (void) obs_cell(o, row, col, &fg);
    return fg;
}

int main(void)
{
    static struct xhw_cpu c[XHW_MAX_CPUS];
    struct xhw_state st;
    unsigned int mask, i, n;
    int b, fire;
    char text[4096], small[40];

    /* 1. the ring */
    reset(&st, c);
    CHECK(sizeof(struct xhw_cpu) == 384, "xhw_cpu is %u bytes", (unsigned) sizeof(struct xhw_cpu));
    CHECK(sizeof(struct xhw_sample) == 32, "xhw_sample is %u bytes", (unsigned) sizeof(struct xhw_sample));
    CHECK(sizeof(struct xhw_mark) == 128, "xhw_mark is %u bytes", (unsigned) sizeof(struct xhw_mark));
    for (i = 0; i < 10; i++) {
        xhw_note(&c[0], 100 + i, 0x1000 + 4 * i, (i & 1) ? XHW_MSR_PR : 0, 0x2000 + i, 0x3000 + i);
    }
    CHECK(c[0].ticks == 10, "ticks %u", c[0].ticks);
    CHECK(c[0].s[9 & 7].srr0 == 0x1000 + 36, "newest srr0 0x%x", c[0].s[1].srr0);
    CHECK(c[0].s[2].srr0 == 0x1000 + 8 && c[0].s[2].tb == 102, "s[2] is the third note");

    /* 2. the period */
    CHECK(xhw_period(0, 0x04000000, 26) == 1, "period of 2^26");
    CHECK(xhw_period(1, 0, 26) == 64, "period of 2^32: %u", xhw_period(1, 0, 26));
    CHECK(xhw_period(3, 0xFC000000, 26) == 3 * 64 + 63, "period %u", xhw_period(3, 0xFC000000, 26));

    /* 3. the check */
    reset(&st, c);
    c[0].ticks = 5; c[1].ticks = 7;                    /* processors 2 to 5 never ticked */
    fire = check(&st, c, &mask, &b);
    CHECK(!fire && mask == 0, "first check: fire %d mask 0x%x", fire, mask);
    c[0].ticks = 9;                                    /* processor 1 stands still */
    fire = check(&st, c, &mask, &b);
    CHECK(!fire && mask == 0, "one check still is not yet a stall: fire %d mask 0x%x", fire, mask);
    c[0].ticks = 12;
    fire = check(&st, c, &mask, &b);
    CHECK(fire && mask == 0x2 && st.fires == 1, "two checks still: fire %d mask 0x%x fires %u", fire, mask, st.fires);
    for (n = 0, i = 0; i < 7; i++) {                   /* refire 8: the next 7 checks give no record */
        c[0].ticks += 3;
        n += (unsigned) check(&st, c, &mask, &b);
    }
    CHECK(n == 0 && mask == 0x2, "records within refire: %u", n);
    c[0].ticks += 3;
    CHECK(check(&st, c, &mask, &b) && st.fires == 2, "record 2 after refire checks");
    for (i = 0; i < 40; i++) {
        c[0].ticks += 3;
        (void) check(&st, c, &mask, &b);
    }
    CHECK(st.fires == 4, "max_fires 4: %u", st.fires);
    c[1].ticks = 8;                                    /* it ticks again */
    (void) check(&st, c, &mask, &b);
    CHECK(mask == 0 && st.same[1] == 0, "ticking again clears it: mask 0x%x", mask);

    /* 4. the user heartbeat */
    reset(&st, c);
    c[0].ticks = 1;
    for (n = 0, i = 0; i < 20; i++) {
        c[0].ticks++;
        n += (unsigned) check(&st, c, &mask, &b);
    }
    CHECK(n == 0 && !b, "not armed: no record (%u)", n);
    st.beats = 5;
    (void) check(&st, c, &mask, &b);                   /* first sight of 5 */
    for (n = 0, i = 0; i < 7; i++) {
        c[0].ticks++;
        n += (unsigned) check(&st, c, &mask, &b);
    }
    CHECK(n == 0 && !b, "7 unchanged checks: not yet (%u, %d)", n, b);
    c[0].ticks++;
    CHECK(check(&st, c, &mask, &b) && b && mask == 0, "8 unchanged checks: the heartbeat stopped");
    st.beats = 0;
    c[0].ticks++;
    CHECK(!check(&st, c, &mask, &b) && !b && st.beat_same == 0, "disarmed by 0");
    st.beats = 6;
    c[0].ticks++;
    (void) check(&st, c, &mask, &b);
    st.beats = 7;
    c[0].ticks++;
    CHECK(!check(&st, c, &mask, &b) && !b, "a changing heartbeat is no stall");

    /* 5. the text */
    reset(&st, c);
    for (i = 0; i < 10; i++) {
        xhw_note(&c[0], i, 0x000a1000 + 4 * i, (i == 9) ? XHW_MSR_PR : 0, 0x000b2000 + i, 0x01234560 + i);
    }
    xhw_note(&c[1], 1, 0x0002f00c, 0, 0x0002f000, 0x00abcdef);
    xhw_note(&c[1], 2, 0x0002f010, 0, 0x0002f000, 0x00abcdef);
    st.fires = 1; st.max_fires = 4; st.checks = 77; st.beats = 812; st.beat_same = 9; st.same[1] = 2;
    n = xhw_format(text, sizeof(text), &st, c, XHW_MAX_CPUS, 0x2, 1, "XenonPE hang watch (no panic)");
    CHECK(n == strlen(text) && n < sizeof(text), "length %u", n);
    CHECK(strstr(text, "record 1 of 4, check 77") != NULL, "header: %.80s", text);
    CHECK(strstr(text, "periods: 1.") != NULL, "the stopped processor named");
    CHECK(strstr(text, "812 beats, unchanged for 9 periods: STOPPED") != NULL, "heartbeat line");
    CHECK(strstr(text, "cpu0 ticks 10 still 0: u000a1024/000b2009 k000a1020/000b2008") != NULL, "cpu0 newest first");
    CHECK(strstr(text, "cpu1 ticks 2 still 2 STOPPED: k0002f010/0002f000 k0002f00c/0002f000\n") != NULL,
          "cpu1: two samples only");
    CHECK(strstr(text, "th 01234569 01234568") != NULL, "threads newest first");
    CHECK(strstr(text, "cpu2 ticks 0 still 0:\n") != NULL, "a processor that never ticked has no samples");
    st.beats = 0;
    n = xhw_format(text, sizeof(text), &st, c, XHW_MAX_CPUS, 0, 0, "T");
    CHECK(strstr(text, "none. User heartbeat: not armed.") != NULL, "no stall, not armed");
    memset(small, 'Z', sizeof(small));
    n = xhw_format(small, 30, &st, c, XHW_MAX_CPUS, 0x2, 1, "XenonPE hang watch (no panic)");
    CHECK(n == 29 && small[29] == 0 && small[30] == 'Z', "short buffer: n %u", n);
    CHECK(xhw_format(small, 0, &st, c, XHW_MAX_CPUS, 0, 0, "T") == 0 && small[0] == 'X', "max 0 writes nothing");

    /* 6. d14: a parked processor is not watched; after a restart it is watched again, from 1 */
    reset(&st, c);
    c[0].ticks = 3; c[1].ticks = 7;
    (void) check(&st, c, &mask, &b);
    c[0].ticks += 3;                                   /* processor 1 still for one check */
    (void) check(&st, c, &mask, &b);
    CHECK(st.same[1] == 1, "one check still before the park: %u", st.same[1]);
    xhw_park(&c[1]);                                   /* quiesceCPU on processor 1 */
    CHECK(c[1].ticks == 0, "park sets the count to 0");
    for (n = 0, i = 0; i < 20; i++) {
        c[0].ticks += 3;
        n += (unsigned) check(&st, c, &mask, &b);
    }
    CHECK(n == 0 && mask == 0 && st.same[1] == 0, "parked: no record in 20 checks (%u, mask 0x%x)", n, mask);
    c[1].ticks = 7;                                    /* restarted; by chance at the count seen before the park */
    c[0].ticks += 3;
    CHECK(!check(&st, c, &mask, &b) && st.same[1] == 0, "first check after the restart is not 'still': %u", st.same[1]);
    c[0].ticks += 3;
    (void) check(&st, c, &mask, &b);
    c[0].ticks += 3;
    CHECK(check(&st, c, &mask, &b) && mask == 0x2, "watched again: two checks still give a record (mask 0x%x)", mask);

    /* 7. d15 */
    reset(&st, c);
    for (i = 0; i < 8; i++) {                          /* an idle processor: one pc/lr, one thread */
        xhw_note2(&c[1], 1000 + i, 0x1804c288, 0, 0x000340a8, 0x01954280, 0, "kernel_task");
    }
    for (i = 0; i < 8; i++) {                          /* a busy one: two threads, three pcs */
        xhw_note2(&c[5], 2000 + i, (i < 3) ? 0x00002000 : 0x00003000 + (i >= 6) * 4,
                  (i < 3) ? XHW_MSR_PR : 0, (i < 3) ? 0x00002004 : 0x00003004,
                  (i < 3) ? 0x012d2ac0 : 0x012cf6c0, (i < 3) ? 321 : 5639, (i < 3) ? "Screen\001S" : "WindowServer");
    }
    st.checks = 1050; st.fires = 4; st.max_fires = 4; st.cpu_limit = 2; st.same[1] = 18; st.same[5] = 18;
    n = xhw_format(text, sizeof(text), &st, c, XHW_MAX_CPUS, 0x22, 0, "XenonPE hang watch (no panic)");
    CHECK(strstr(text, "cpu1 ticks 8 still 18 STOPPED: k1804c288/000340a8 x8\n     th 01954280 0:kernel_t x8\n") != NULL,
          "idle processor collapsed: %.400s", text);
    CHECK(strstr(text, "cpu5 ticks 8 still 18 STOPPED: k00003004/00003004 x2 k00003000/00003004 x3 u00002000/00002004 x3\n") != NULL,
          "busy processor runs: %.600s", strstr(text, "cpu5") ? strstr(text, "cpu5") : text);
    CHECK(strstr(text, "th 012cf6c0 5639:WindowSe x5 012d2ac0 321:Screen_S x3\n") != NULL, "threads with pid:name, unprintable as _");
    CHECK(strstr(text, "Kernel at check") == NULL && strstr(text, "     age") == NULL, "no kernel or marks line before a snapshot");
    st.snap_ok = 1; st.lock_word = 1; st.lock_held = 19; st.panicstr = 0; st.debugger_cpu = 0xffffffffu;
    st.tb_now = 2007 + 49875 * 25; st.ext_delta[5] = 294000; st.sigp_word[5] = 0x8200; st.sigp2[5] = 3;
    st.sigp0[5] = 41;
    st.pir_of[0] = 0; st.pir_of[1] = 1; st.pir_of[5] = 5; st.pir_of[2] = 2; st.pir_of[3] = 3; st.pir_of[4] = 4;
    xhw_marks[1].idle_in = 1; xhw_marks[1].idle_count = 77; xhw_marks[1].idle_tb = 0xabcd;
    xhw_marks[5].ext_count = 9; xhw_marks[5].ext_ipi = 4; xhw_marks[5].ext_last = 0x78;
    st.probe_mask = 0x20; st.probe_check = 1034; st.probe_ipi[5] = 3; st.probe_word[5] = 0xc0000400u;
    st.probe_ret[5] = 0;
    st.panic_text = "panic(cpu 5): simple lock deadlock\nmore";
    n = xhw_format(text, sizeof(text), &st, c, XHW_MAX_CPUS, 0x22, 0, "XenonPE hang watch (no panic)");
    CHECK(strstr(text, "Kernel at check: TLB lock 0x5180 = 00000001, held 19 checks; panicstr 00000000; debugger_cpu ffffffff;") != NULL,
          "kernel line: %.300s", text);
    CHECK(strstr(text, "Panic text: panic(cpu 5): simple lock deadlock\n") != NULL, "panic text, first line only");
    CHECK(strstr(text, "     age 25ms ext/p 294000 msg 00008200 sig0 41 sig2 3 | PIR 5 idle out spins 0 tb 00000000 ext 9 ipi 4 last 00000078 | probe at check 1034: msg c0000400 ret 0 ipi 3\n") != NULL,
          "marks line of cpu5: %.300s", strstr(text, "     age 25") ? strstr(text, "     age 25") : "none");
    CHECK(strstr(text, "PIR 1 idle IN spins 77 tb 0000abcd") != NULL, "idle mark of cpu1");
    CHECK(strstr(text, "cpu2 ticks 0 still 0:\n     th\ncpu3 ticks 0") != NULL, "a processor never watched: no marks line");
    n = xhw_format_alive(text, sizeof(text), &st, c, XHW_MAX_CPUS);
    CHECK(strcmp(text, "alive c1050 r4 | t 0 0 0 0 0 0 | L1/19 | P0 D- | e 0/0 0/0 0/0 0/0 0/0 294000/78"
                       " | i o Iabcd o o o o") == 0, "alive line: %s", text);
    st.pir_of[2] = XHW_MAX_CPUS;
    (void) xhw_format_alive(text, sizeof(text), &st, c, XHW_MAX_CPUS);
    CHECK(strstr(text, " | t 0 0 - 0 0 0 | ") != NULL && strstr(text, " | e 0/0 0/0 - 0/0 ") != NULL &&
          strstr(text, " | i o Iabcd - o o o") != NULL, "alive line, a processor never seen: %s", text);
    CHECK(xhw_format_alive(small, 10, &st, c, XHW_MAX_CPUS) == 9 && small[9] == 0, "alive line in a short buffer");

    /* 8. d16 */
    reset(&st, c);
    memset(xhw_marks, 0, sizeof(struct xhw_mark) * XHW_MAX_CPUS);
    c[0].ticks = 100; c[1].ticks = 50;
    xhw_tick_deltas(&st, c, XHW_MAX_CPUS);
    CHECK(st.tick_ok == 1 && st.tick_delta[0] == 0 && st.tick_delta[1] == 0, "first snapshot: no decrementers per period yet (%u %u)",
          st.tick_delta[0], st.tick_delta[1]);
    c[0].ticks = 235;                                  /* processor 1 still */
    xhw_tick_deltas(&st, c, XHW_MAX_CPUS);
    CHECK(st.tick_delta[0] == 135 && st.tick_delta[1] == 0, "per period: %u %u", st.tick_delta[0], st.tick_delta[1]);
    xhw_park(&c[1]);
    c[1].ticks = 7;                                    /* parked (0), then 7 decrementers after the restart */
    c[0].ticks = 370;
    xhw_tick_deltas(&st, c, XHW_MAX_CPUS);
    CHECK(st.tick_delta[0] == 135 && st.tick_delta[1] == 7, "after a park counts from 0: %u %u", st.tick_delta[0], st.tick_delta[1]);
    st.checks = 3; st.fires = 0;                       /* before any record */
    st.pir_of[0] = 0; st.pir_of[1] = 1;
    for (i = 2; i < XHW_MAX_CPUS; i++) {
        st.pir_of[i] = XHW_MAX_CPUS;
    }
    st.debugger_cpu = 0xffffffffu;
    n = xhw_format_alive(text, sizeof(text), &st, c, XHW_MAX_CPUS);
    CHECK(strcmp(text, "alive c3 r0 | t 135 7 - - - - | L0/0 | P0 D- | e 0/0 0/0 - - - - | i o o - - - -") == 0,
          "alive line before any record: %s", text);
    st.panicstr = 0x00345678; st.debugger_cpu = 1; st.lock_word = 0x1; st.lock_held = 2;
    (void) xhw_format_alive(text, sizeof(text), &st, c, XHW_MAX_CPUS);
    CHECK(strstr(text, " | L1/2 | P1 D1 | ") != NULL, "lock, panicstr set and debugger_cpu: %s", text);
    for (i = 0; i < XHW_MAX_CPUS; i++) {               /* six processors, busy, all in the idle spin */
        st.pir_of[i] = i; st.tick_delta[i] = 135; st.ext_delta[i] = 1234;
        xhw_marks[i].ext_last = 0x7c; xhw_marks[i].idle_in = 1; xhw_marks[i].idle_tb = 0xabcd;
    }
    st.checks = 99999; st.fires = 4; st.debugger_cpu = 5; st.lock_held = 19;
    n = xhw_format_alive(text, sizeof(text), &st, c, XHW_MAX_CPUS);
    CHECK(n <= 156 && n == strlen(text), "six processors fit the row: %u columns: %s", n, text);
    for (i = 0; i < XHW_MAX_CPUS; i++) {
        st.ext_delta[i] = 294000;                      /* an interrupt storm on all six */
    }
    n = xhw_format_alive(text, sizeof(text), &st, c, XHW_MAX_CPUS);
    CHECK(strstr(text, " | i") != NULL && (unsigned) (strstr(text, " | i") - text) <= 156 &&
          strstr(text, " | e 294000/7c 294000/7c 294000/7c 294000/7c 294000/7c 294000/7c | i") != NULL,
          "a storm: all but the idle marks within 156 columns (%u): %s", n, text);

    /* 9. d17 */
    {
        unsigned int lo = 0, hi = 0, r[4], k, sizes[4] = { 32, 16, 8, 720 }, s, first, end, y, cnt, bad;
        static unsigned int seen[1080];
        CHECK(xhw_row_span(720, 16, &lo, &hi) && lo == 688 && hi == 704, "row at 720p: %u..%u", lo, hi);
        CHECK(xhw_row_span(1080, 16, &lo, &hi) && lo == 1040 && hi == 1056, "row at 1080p: %u..%u", lo, hi);
        CHECK(!xhw_row_span(63, 16, &lo, &hi) && !xhw_row_span(720, 0, &lo, &hi), "no row on a tiny screen or font 0");
        CHECK(xhw_copy_ranges(688, 704, 688, 704, r) == 0, "the row's own band: nothing copied");
        k = xhw_copy_ranges(0, 720, 688, 704, r);
        CHECK(k == 2 && r[0] == 0 && r[1] == 688 && r[2] == 704 && r[3] == 720, "the whole screen: 0..688 and 704..720 (%u)", k);
        k = xhw_copy_ranges(672, 704, 688, 704, r);
        CHECK(k == 1 && r[0] == 672 && r[1] == 688, "a 32-row band ending with the row: 672..688 (%u)", k);
        k = xhw_copy_ranges(704, 720, 688, 704, r);
        CHECK(k == 1 && r[0] == 704 && r[1] == 720, "the band after the row: 704..720 (%u)", k);
        for (s = 0, bad = 0; s < 4; s++) {                 /* each band size, the copy's own band loop */
            for (y = 0; y < 720; y++) {
                seen[y] = 0;
            }
            (void) xhw_row_span(720, 16, &lo, &hi);
            for (first = 0; first < 720; first = end) {
                end = (720 - first > sizes[s]) ? first + sizes[s] : 720;
                cnt = xhw_copy_ranges(first, end, lo, hi, r);
                for (k = 0; k < cnt; k++) {
                    for (y = r[2 * k]; y < r[2 * k + 1]; y++) {
                        seen[y]++;
                    }
                }
            }
            for (y = 0; y < 720; y++) {
                bad += (y >= lo && y < hi) ? (seen[y] != 0) : (seen[y] != 1);
            }
        }
        CHECK(bad == 0, "bands of 32, 16, 8 and 720 rows: the row never copied, every other row once (%u wrong)", bad);
    }

    /* 10. d18: the live row */
    {
        unsigned int lo = 0, hi = 0;
        char f[XHW_LIVE_PC_LEN + 1];
        CHECK(xhw_keep_span(1080, 16, &lo, &hi) && lo == 1024 && hi == 1056, "keep span at 1080p: %u..%u", lo, hi);
        CHECK(xhw_keep_span(720, 16, &lo, &hi) && lo == 672 && hi == 704, "keep span at 720p: %u..%u", lo, hi);
        CHECK(xhw_live_class(0x78) == 'P' && xhw_live_class(0x2c) == 'U' && xhw_live_class(0x4c) == 'N' &&
              xhw_live_class(0x58) == 'G' && xhw_live_class(0x20) == 'S' && xhw_live_class(0x14) == 'M' &&
              xhw_live_class(0x7c) == 'X', "the vector classes");
        xhw_live_pc_text(f, 0x0009b2c4, 0, 0x00093a10);
        f[XHW_LIVE_PC_LEN] = 0;
        CHECK(strcmp(f, "k 0009b2c4 00093a10") == 0, "the PC field: '%s'", f);
        xhw_live_pc_text(f, 0x9000abcd, XHW_MSR_PR, 0xffffffff);
        CHECK(strcmp(f, "u 9000abcd ffffffff") == 0, "a user PC: '%s'", f);
        CHECK(XHW_LIVE_COLS * (XHW_MAX_CPUS - 1) + XHW_LIVE_PC_COL + XHW_LIVE_PC_LEN <= XHW_LIVE_COPY_COL - 1 &&
              XHW_LIVE_COPY_COL < (1280 - 32) / 8, "the six fields and the copy cell fit 720p's 156 columns (copy cell at %u)",
              (unsigned) XHW_LIVE_COPY_COL);

        memset(&xhw, 0, sizeof(xhw));
        memset(xhw_marks, 0, sizeof(xhw_marks));
        live_n = 0;
        xhw_live_cell(2, 'P');
        xhw_live_pc(2, 1, 0, 2, 0, 0);
        xhw_live_copy(2);
        CHECK(live_n == 0, "nothing drawn while the live row is off (%u)", live_n);
        xhw.live_glyph = live_rec;
        xhw_test_tb = 1000;
        xhw_live_cell(2, 'P');
        CHECK(live_n == 1 && live_col[0] == 2 * 25 + 2 && live_ch[0] == 'P' && live_bg[0] == XHW_LIVE_RED,
              "PIR 2's cell: 'P' on red at column 52 (%u, col %u)", live_n, live_col[0]);
        CHECK(xhw_marks[2].live_ticks == 7 && xhw_marks[2].live_max == 7, "its cost: 7 ticks (%u/%u)",
              xhw_marks[2].live_ticks, xhw_marks[2].live_max);
        xhw_live_cell(2, 'P');
        CHECK(live_n == 1, "the same state again: nothing drawn (%u)", live_n);
        xhw_live_cell(2, '.');
        xhw_live_cell(9, 'W');
        CHECK(live_n == 2 && live_ch[1] == '.' && live_bg[1] == XHW_LIVE_GREY, "back to '.', grey; PIR 9 ignored (%u)", live_n);
        live_n = 0;
        for (lo = 0; lo < 15; lo++) {
            xhw_live_pc(0, 0x0009b2c4, 0, 0x00093a10, 0, 0);
        }
        CHECK(live_n == 0, "15 decrementers: no PC drawn (%u)", live_n);
        xhw_live_pc(0, 0x0009b2c4, 0, 0x00093a10, 0, 0);
        CHECK(live_n == 19 && live_col[0] == 4 && live_ch[0] == 'k' && live_col[18] == 22 && live_ch[18] == '0' &&
              live_fg[2] == XHW_LIVE_TEXT, "the 16th: all 19 characters at columns 4 to 22 (%u)", live_n);
        live_n = 0;
        for (lo = 0; lo < 16; lo++) {
            xhw_live_pc(0, 0x0009b2d8, 0, 0x00093a10, 0, 0);
        }
        CHECK(live_n == 2 && live_col[0] == 4 + 8 && live_ch[0] == 'd' && live_col[1] == 4 + 9 && live_ch[1] == '8',
              "the next 16th: only the 2 changed digits (%u)", live_n);
        CHECK(xhw_marks[0].live_ticks == 19 * 7 + 2 * 7 && xhw_marks[0].live_max == 19 * 7,
              "PIR 0's cost: %u in all, %u the longest", xhw_marks[0].live_ticks, xhw_marks[0].live_max);
        live_n = 0;
        xhw_live_copy(1);
        xhw_live_copy(1);
        xhw_live_copy(XHW_LIVE_NONE);
        CHECK(live_n == 2 && live_col[0] == 152 && live_ch[0] == '1' && live_bg[0] == XHW_LIVE_MAGENTA &&
              live_ch[1] == '.' && live_bg[1] == XHW_LIVE_GREY && xhw.copy_ticks == 14 && xhw_marks[1].live_ticks == 0,
              "the copy cell: '1' on magenta, then '.', its cost apart (%u, %u)", live_n, xhw.copy_ticks);
    }


    /* 11. d19: the observer */
    {
        static const unsigned int loop25[25] = {   /* XenonSMP.cpp's kReleaseLoop */
            0x7C7FFAA6, 0x5463103A, 0x3C8007E0, 0x60840F80, 0x7CA4182E, 0x2C050000, 0x4182FFE4, 0x38A00000,
            0x7CA4192E, 0x7C421378, 0x7C0004AC, 0x38600C00, 0x38800100, 0x7C8903A6, 0x7C001A24, 0x38631000,
            0x4200FFF8, 0x7C0006AC, 0x7C4004AC, 0x386003FF, 0x786307C6, 0x7C201A24, 0x7C0006AC, 0x7C4004AC,
            0x48000102 };
        unsigned int out[XHW_OBS_LOOP_WORDS + 4], bad[25], n, i, lo = 0, hi = 0, w[4], a, t, x, y, line, ok;
        static struct xhw_obs ob;
        static struct xhw_cpu oc[3];
        static struct xhw_mark om[XHW_MAX_CPUS];
        static unsigned int lockw, w1, pirof[3], ppt[12];
        unsigned int *pool = NULL, y0 = 0, y1 = 0, ry[XHW_OBS_ROWS];
        struct xhw_obs *o = &ob;
        char txt[160];
        int sgn;

        CHECK(xhw_period_ahead(5, 4) && !xhw_period_ahead(4, 4) && !xhw_period_ahead(3, 4), "a period only forward");
        CHECK(xhw_period_ahead(0, 0xffffffffu) && !xhw_period_ahead(0xffffffffu, 0), "forward across the wrap");

        xhw_keep_extra = XHW_OBS_ROWS;
        CHECK(xhw_keep_span(720, 16, &lo, &hi) && lo == 608 && hi == 704, "keep span with the observer at 720p: %u..%u", lo, hi);
        CHECK(xhw_keep_span(1080, 16, &lo, &hi) && lo == 960 && hi == 1056, "at 1080p: %u..%u", lo, hi);
        /* d20: the live row and the observer's rows (T6b: d19 drew the live row at the span's top). */
        CHECK(xhw_row_span(720, 16, &y0, &y1) && y0 == 688, "status row at 720p: %u", y0);
        xhw_obs_rows(y0, 16, ry);
        CHECK(xhw_live_top(y0, 16) == 672 && ry[0] == 608 && ry[1] == 624 && ry[2] == 640 && ry[3] == 656,
              "live row %u, observer rows %u %u %u %u", xhw_live_top(y0, 16), ry[0], ry[1], ry[2], ry[3]);
        xhw_keep_span(720, 16, &lo, &hi);
        for (ok = (ry[0] == lo && xhw_live_top(y0, 16) + 16 == y0 && y0 + 16 == hi), i = 0; i < XHW_OBS_ROWS; i++) {
            ok &= (ry[i] >= lo && ry[i] + 16 <= xhw_live_top(y0, 16) && (i == 0 || ry[i] == ry[i - 1] + 16));
        }
        CHECK(ok, "the observer's rows, the live row and the status row fill the keep span, none on another");
        xhw_row_span(1080, 16, &y0, &y1);
        xhw_obs_rows(y0, 16, ry);
        xhw_keep_span(1080, 16, &lo, &hi);
        CHECK(ry[0] == lo && ry[XHW_OBS_ROWS - 1] + 16 == xhw_live_top(y0, 16) && xhw_live_top(y0, 16) + 16 == y0,
              "the same at 1080p: rows from %u, live %u, status %u", ry[0], xhw_live_top(y0, 16), y0);
        xhw_keep_extra = 0;
        CHECK(xhw_keep_span(720, 16, &lo, &hi) && lo == 672 && hi == 704, "without it, d18's span: %u..%u", lo, hi);
        CHECK(sizeof(struct xhw_obs) - XHW_OBS_CPUS * XHW_SAMPLES * 4 - 6 * 4 - XHW_MAX_CPUS * 4 - 8 <= 0x2000,
              "the block fits 8 KiB with 32-bit pointers (host size %u)", (unsigned) sizeof(struct xhw_obs));

        n = xhw_obs_release_loop(loop25, 25, 0x07E00060, XHW_OBS_CODE, out);
        CHECK(n == XHW_OBS_LOOP_WORDS, "the loop with the dispatch: %u words", n);
        for (i = 0, ok = 1; i < 7; i++) ok &= (out[i] == loop25[i]);
        CHECK(ok, "the waiting part (0x64 to 0x7c) unchanged");
        for (i = 7, ok = 1; i < 25; i++) ok &= (out[i + 2] == loop25[i]);
        CHECK(ok, "the release path unchanged, 8 bytes later");
        CHECK(out[7] == 0x2C050002, "cmpwi r5,2: %08x", out[7]);
        sgn = (short) (out[8] & 0xFFFC);
        a = 0x07E00064 + 8 * 4 + sgn;
        CHECK((out[8] & 0xFFFF0003) == 0x41820000 && a == 0x07E00064 + 27 * 4 && out[27] == 0x4C00012C,
              "beq at 0x84 goes to the isync at 0x%08x", a);
        sgn = (int) ((out[28] & 0x03FFFFFC) << 6) >> 6;
        a = 0x07E00064 + 28 * 4 + sgn;
        CHECK((out[28] & 0xFC000003) == 0x48000000 && a == XHW_OBS_CODE, "b at 0x%08x goes to 0x%08x",
              0x07E00064 + 28 * 4, a);
        CHECK(0x07E00064 + n * 4 <= 0x07E00100, "the loop ends at 0x%08x, inside OpenBIOS's free words before 0x100",
              0x07E00064 + n * 4);
        CHECK((out[18] & 0xFFFF0003) == 0x42000000 && (short) (out[18] & 0xFFFC) == -8 && out[16] == 0x7C001A24,
              "the bdnz moved with its tlbiel (still -8)");
        memcpy(bad, loop25, sizeof(bad));
        bad[24] = 0x48000100;
        CHECK(xhw_obs_release_loop(bad, 25, 0x07E00060, XHW_OBS_CODE, out) == 0, "another loop: refused");
        CHECK(xhw_obs_release_loop(loop25, 25, 0x07E00060, 0x0A000000, out) == 0, "an entry out of branch range: refused");

        xhw_obs_stub(w, XHW_OBS_BLOCK, XHW_OBS_STACK_TOP);
        a = ((w[0] & 0xFFFF) << 16) + (unsigned int) (int) (short) (w[1] & 0xFFFF);
        t = ((w[2] & 0xFFFF) << 16) + (unsigned int) (int) (short) (w[3] & 0xFFFF);
        CHECK((w[0] & 0xFFFF0000) == 0x3C200000 && (w[1] & 0xFFFF0000) == 0x38210000 && a == XHW_OBS_STACK_TOP,
              "the stub: r1 = 0x%08x", a);
        CHECK((w[2] & 0xFFFF0000) == 0x3C600000 && (w[3] & 0xFFFF0000) == 0x38630000 && t == XHW_OBS_BLOCK,
              "the stub: r3 = 0x%08x", t);
        CHECK(XHW_OBS_STACK_TOP > XHW_OBS_CODE + 0x2000 && XHW_OBS_STACK_TOP + 64 <= XHW_OBS_CODE + 0x4000 &&
              XHW_OBS_CODE == XHW_OBS_BLOCK + 0x2000 && XHW_OBS_BLOCK >= 0x08106000,
              "block, code and stack in order, after the hang record (0x08104000 to 0x08106000)");

        for (ok = 1, y = 608; y < 672; y += 2) {
            for (x = 16; x < 16 + 156 * 8; x += 8) {
                line = xhw_obs_tiled(x, y, OBS_W) >> 5;
                for (i = 0; i < 16; i++) ok &= ((xhw_obs_tiled(x + (i & 7), y + (i >> 3), OBS_W) >> 5) == line);
            }
        }
        CHECK(ok, "each cell's row pair is one 128-byte line of the scanout (one dcbf each)");

        /* The passes. */
        obs_font_init();
        obs_fb = malloc(sizeof(unsigned int) * 0x200000);
        for (i = 0; i < 0x200000; i++) obs_fb[i] = 0x5EB7;
        if (posix_memalign((void **) &pool, 0x1000, 0x3000) != 0) pool = NULL;
        CHECK(pool != NULL, "the per_proc pool");
        memset(pool, 0, 0x3000);
        xhw_obs_host_base = (unsigned long) pool;
        memset(o, 0, sizeof(*o));
        o->magic = XHW_OBS_MAGIC; o->pir = 4; o->fb = (unsigned long) obs_fb; o->width = OBS_W; o->columns = 156;
        xhw_obs_rows(688, 16, o->y);
        o->c_fg[0] = 0xA0; o->c_fg[1] = 0xA1; o->c_fg[2] = 0xA2; o->c_fg[3] = 0xA3; o->c_back = 0xB0;
        o->refresh = 64; o->font = (unsigned long) obs_font; o->phys_limit = 0x20000000;
        for (y = 608; y < 672; y++) for (x = 0; x < OBS_W; x++) obs_fb[xhw_obs_tiled(x, y, OBS_W)] = 0xB0;
        for (i = 0; i < XHW_OBS_ROWS * XHW_OBS_COLS; i++) o->shadow[i / XHW_OBS_COLS][i % XHW_OBS_COLS] = ' ';
        lockw = 0; w1 = 0x12345678;
        o->nwords = 2; o->word[0] = (unsigned long) &lockw; o->word[1] = (unsigned long) &w1;
        memset(oc, 0, sizeof(oc));
        for (i = 1; i <= 6; i++) xhw_note(&oc[0], i, 0x000a4b00 + i, (i == 4) ? XHW_MSR_PR : 0, 0, 0);
        om[0].idle_count = 77; om[1].idle_count = 9; om[2].idle_count = 5;
        /* Slot 0: PIR 0, per_proc at physical 0x1000 (virtual 0x00366000). Slot 1: not started yet.
         * Slot 2: PIR 2, per_proc at physical 0x2400 (page 0x2000, virtual 0x01234400). */
        pirof[0] = 0; pirof[1] = XHW_MAX_CPUS; pirof[2] = 2;
        memset(ppt, 0, sizeof(ppt));
        ppt[0 * 4 + 1] = 0x1000; ppt[0 * 4 + 3] = 0x00366000;
        ppt[2 * 4 + 1] = 0x2000; ppt[2 * 4 + 3] = 0x01234400;
        pool[(0x1000 + 0x80) / 4] = 0x00000001; pool[(0x1000 + 0x84) / 4] = 3;
        pool[(0x2400 + 0x80) / 4] = 0x00ab0002; pool[(0x2400 + 0x84) / 4] = 4;
        o->ncpu = 3;
        for (i = 0; i < 3; i++) {
            o->pirw[i] = (unsigned long) &pirof[i];
            o->ppe[i]  = (unsigned long) &ppt[i * 4];
            o->dec[i]  = (unsigned long) &oc[i].ticks;
            for (t = 0; t < XHW_SAMPLES; t++) o->samp[i][t] = (unsigned long) &oc[i].s[t].srr0;
        }
        for (i = 0; i < XHW_MAX_CPUS; i++) o->idlep[i] = (unsigned long) &om[i].idle_count;
        xhw_obs_layout(o);
        CHECK(o->nslots == 5 + 2 * 2 + 2 + 2 + 3 * (1 + 4 * 2 + 5 * 2), "the layout's slots (d22: place, stage): %u", o->nslots);

        xhw_obs_pass(o, 0x1000, 500, 0);
        obs_text(o, 0, 0, 50, txt);
        CHECK(strcmp(txt, "o4 n 00000001 t 00001000 r 000001f4 000001f4 f 00 ") == 0, "row 0, pass 1: '%s'", txt);
        obs_text(o, 0, 50, 32, txt);
        CHECK(strcmp(txt, "L 00000000/0001 1 12345678/0001 ") == 0, "the words, pass 1: '%s'", txt);
        CHECK(obs_fg_at(o, 0, 52) == 0xA2 && obs_fg_at(o, 0, 50) == 0xA0 && obs_fg_at(o, 0, 61) == 0xA1,
              "pass 1: values green, labels yellow, the pass white");
        obs_text(o, 0, 115, 12, txt);
        CHECK(strcmp(txt, "h -  - - p d") == 0 && o->phase == 'd', "the lock free, the phase cell 'd' after a pass: '%s'", txt);
        obs_text(o, 1, 0, 66, txt);
        CHECK(strcmp(txt, "0 d 00000006/0001 i 0000004d/0001 s 00000001/0001 k 00000003/0001 ") == 0, "slot 0: '%s'", txt);
        obs_text(o, 1, 66, 50, txt);
        CHECK(strcmp(txt, "k000a4b06 k000a4b05 u000a4b04 k000a4b03 k000a4b02 ") == 0, "the five latest, newest first: '%s'", txt);
        obs_text(o, 2, 0, 76, txt);
        CHECK(strcmp(txt, "- d 00000000/0001 i 00000000/0001 s 00000000/0001 k 00000000/0001 -00000000 ") == 0,
              "slot 1 not started: '%s'", txt);
        obs_text(o, 3, 0, 66, txt);
        CHECK(strcmp(txt, "2 d 00000000/0001 i 00000005/0001 s 00ab0002/0001 k 00000004/0001 ") == 0,
              "slot 2, its per_proc inside a page: '%s'", txt);

        /* Pass 2: nothing changed but the observer's own fields; a mark in the L label is not redrawn
         * (the values are, once: green to white). The lock taken by slot 2 (its physical address). */
        obs_fb[xhw_obs_tiled(16 + 50 * 8 + 1, 608 + 3, OBS_W)] = 0xEE;
        lockw = 0x2400;
        xhw_obs_pass(o, 0x2000, 499, 0);
        obs_text(o, 0, 0, 50, txt);
        CHECK(strcmp(txt, "o4 n 00000002 t 00002000 r 000001f3 000001f4 f 00 ") == 0, "row 0, pass 2: '%s'", txt);
        CHECK(obs_fb[xhw_obs_tiled(16 + 50 * 8 + 1, 608 + 3, OBS_W)] == 0xEE, "an unchanged cell is not redrawn");
        CHECK(obs_fg_at(o, 1, 4) == 0xA1, "a word that stood in pass 2 is white");
        obs_text(o, 0, 50, 16, txt);
        CHECK(strcmp(txt, "L 00002400/0002 ") == 0, "the lock word in full: '%s'", txt);
        obs_text(o, 0, 115, 8, txt);
        CHECK(strcmp(txt, "h 2p - -") == 0, "held by PIR 2, by its per_proc's physical address, no mark: '%s'", txt);

        /* Pass 3: the word and a decrementer change; the time base stood (f in red). Slot 1 starts
         * (PIR 1, per_proc at 0x1800 in the page 0x1000); the lock held by slot 0's virtual address. */
        w1 = 0x12345679;
        xhw_note(&oc[0], 7, 0x000a4b07, 0, 0, 0);
        pirof[1] = 1; ppt[1 * 4 + 1] = 0x1000; ppt[1 * 4 + 3] = 0x00377800;
        pool[(0x1800 + 0x80) / 4] = 0x00000002; pool[(0x1800 + 0x84) / 4] = 0;
        xhw_note(&oc[1], 1, 0x00093a10, 0, 0, 0);
        lockw = 0x00366000;
        xhw_obs_pass(o, 0x2000, 1000000, 1);
        obs_text(o, 0, 66, 16, txt);
        CHECK(strcmp(txt, "1 12345679/0003 ") == 0, "the changed word with its pass: '%s'", txt);
        CHECK(obs_fg_at(o, 0, 68) == 0xA2 && obs_fg_at(o, 0, 52) == 0xA2, "changed: green");
        obs_text(o, 0, 45, 5, txt);
        CHECK(strcmp(txt, "f 01 ") == 0 && obs_fg_at(o, 0, 48) == 0xA3, "f counts the pass that ended on a standing time base: '%s'", txt);
        obs_text(o, 1, 0, 18, txt);
        CHECK(strcmp(txt, "0 d 00000007/0003 ") == 0, "the decrementers: '%s'", txt);
        obs_text(o, 1, 66, 50, txt);
        CHECK(strcmp(txt, "k000a4b07 k000a4b06 k000a4b05 u000a4b04 k000a4b03 ") == 0, "the ring moved: '%s'", txt);
        obs_text(o, 2, 0, 76, txt);
        CHECK(strcmp(txt, "1 d 00000001/0003 i 00000009/0003 s 00000002/0003 k 00000000/0001 k00093a10 ") == 0,
              "slot 1 picked up once it runs: '%s'", txt);
        obs_text(o, 0, 115, 8, txt);
        CHECK(strcmp(txt, "h 0v - -") == 0, "held by PIR 0, by its per_proc's virtual address: '%s'", txt);

        /* Pass 4: a lock word that is no slot's per_proc (cacheInit's count, or Tiger's 1). */
        lockw = 1;
        xhw_obs_pass(o, 0x3000, 500, 0);
        obs_text(o, 0, 115, 8, txt);
        CHECK(strcmp(txt, "h ?  - -") == 0, "held, holder not a slot's per_proc: '%s'", txt);

        /* The full redraw at pass 64 repairs the mark; the phase cell is the observer's own. */
        lockw = 0;
        for (i = 5; i <= 64; i++) xhw_obs_pass(o, 0x1000 * i, 500, 0);
        CHECK(o->passes == 64 && o->full == 2, "passes %u, full redraws %u (1 and 64)", o->passes, o->full);
        CHECK(obs_fb[xhw_obs_tiled(16 + 50 * 8 + 1, 608 + 3, OBS_W)] != 0xEE, "the full redraw repairs the cell");
        obs_text(o, 0, 50, 16, txt);
        CHECK(strcmp(txt, "L 00000000/0005 ") == 0 && o->last[0] == 5, "the lock word free since pass 5: '%s'", txt);
        obs_text(o, 0, XHW_OBS_PHASE_COL, 1, txt);
        CHECK(strcmp(txt, "d") == 0, "the phase cell survives the full redraw: '%s'", txt);

        /* d22: the lock marks: per_proc | place << 4 | stage; the page names the holder. */
        {
            static const struct { unsigned int w; const char *h; } mk[] = {
                { 0x00366063, "h 0v 6 3" },   /* slot 0's virtual page, place 6, before ptesync */
                { 0x00002042, "h 2p 4 2" },   /* PIR 2's physical page 0x2000, place 4, before tlbsync */
                { 0x00366031, "h 0v 3 1" },   /* place 3, from the take */
                { 0x00366000, "h 0v - -" },   /* the owner patch alone */
                { 0x00000080, "h ?  - -" },   /* cacheInit's count: no mark */
                { 0x00000400, "h ?  - -" },
                { 0x00000001, "h ?  - -" },   /* Tiger's own 1 */
                { 0x00366064, "h 0v - -" },   /* stage 4: no mark */
                { 0x00366103, "h 0v - -" },   /* bits 8-11 set: no mark */
                { 0x00000000, "h -  - -" } };
            for (i = 0; i < sizeof(mk) / sizeof(mk[0]); i++) {
                lockw = mk[i].w;
                xhw_obs_pass(o, 0x1000 * (65 + i), 500, 0);
                obs_text(o, 0, 115, 8, txt);
                CHECK(strcmp(txt, mk[i].h) == 0, "lock word 0x%08x: '%s', want '%s'", mk[i].w, txt, mk[i].h);
            }
            obs_text(o, 0, XHW_OBS_PHASE_COL - 2, 3, txt);
            CHECK(txt[0] == 'p' && txt[1] == ' ', "the phase's label two columns before its cell: '%s'", txt);
        }

        /* Nothing outside its four rows and its 156 columns. */
        for (ok = 1, y = 0; y < OBS_H; y++) {
            for (x = 0; x < OBS_W; x++) {
                i = obs_fb[xhw_obs_tiled(x, y, OBS_W)];
                if (y < 608 || y >= 672) ok &= (i == 0x5EB7);
                else if (x < 16 || x >= 16 + 156 * 8) ok &= (i == 0xB0);
            }
        }
        CHECK(ok, "nothing drawn outside rows 608 to 671 and columns 16 to 1263");
        o->columns = 40;
        o->shadow[0][45] = 0;
        xhw_obs_pass(o, 0x50000, 500, 0);
        CHECK(o->shadow[0][45] == 0, "nothing drawn past o->columns");
        free(pool);
        free(obs_fb);
    }

    /* 13. d21: test (C)'s block layout (the code reads these offsets), its value check and its text. */
    {
        static struct xhw_lt t;
        unsigned int m = 0, f = 0, l = 0, mb[XHW_MAX_CPUS] = { 0, 0, 0, 0, 0, 0 };
        char b[640];
        CHECK(__builtin_offsetof(struct xhw_lt, lock) == XHW_LT_O_LOCK, "lock at %u", (unsigned) __builtin_offsetof(struct xhw_lt, lock));
        CHECK(__builtin_offsetof(struct xhw_lt, counter) == XHW_LT_O_COUNTER, "counter offset");
        CHECK(__builtin_offsetof(struct xhw_lt, kill) == XHW_LT_O_KILL, "kill offset");
        CHECK(__builtin_offsetof(struct xhw_lt, blocks) == XHW_LT_O_BLOCKS, "blocks offset");
        CHECK(__builtin_offsetof(struct xhw_lt, loop) == XHW_LT_O_LOOP, "loop offset");
        CHECK(__builtin_offsetof(struct xhw_lt, mailbox) == XHW_LT_O_MAILBOX, "mailbox offset");
        CHECK(__builtin_offsetof(struct xhw_lt, stop) == XHW_LT_O_STOP, "stop offset");
        CHECK(__builtin_offsetof(struct xhw_lt, line) == XHW_LT_LOCK_LINE, "lock line at %u", (unsigned) __builtin_offsetof(struct xhw_lt, line));
        CHECK(__builtin_offsetof(struct xhw_lt, line[1]) == XHW_LT_COUNT_LINE, "counter line");
        CHECK(__builtin_offsetof(struct xhw_lt, line[2]) == XHW_LT_KILL_LINE, "kill line");
        CHECK(__builtin_offsetof(struct xhw_lt, slot) == XHW_LT_SLOTS, "slots at %u", (unsigned) __builtin_offsetof(struct xhw_lt, slot));
        CHECK(sizeof(struct xhw_lt_slot) == 0x80, "slot is %u bytes", (unsigned) sizeof(struct xhw_lt_slot));
        CHECK(__builtin_offsetof(struct xhw_lt_slot, pir) == XHW_LT_S_PIR && __builtin_offsetof(struct xhw_lt_slot, started) == XHW_LT_S_STARTED &&
              __builtin_offsetof(struct xhw_lt_slot, done) == XHW_LT_S_DONE && __builtin_offsetof(struct xhw_lt_slot, takes) == XHW_LT_S_TAKES &&
              __builtin_offsetof(struct xhw_lt_slot, waits) == XHW_LT_S_WAITS && __builtin_offsetof(struct xhw_lt_slot, fails) == XHW_LT_S_FAILS &&
              __builtin_offsetof(struct xhw_lt_slot, left) == XHW_LT_S_LEFT && __builtin_offsetof(struct xhw_lt_slot, tb0u) == XHW_LT_S_TB0U &&
              __builtin_offsetof(struct xhw_lt_slot, tb0l) == XHW_LT_S_TB0L && __builtin_offsetof(struct xhw_lt_slot, tb1u) == XHW_LT_S_TB1U &&
              __builtin_offsetof(struct xhw_lt_slot, tb1l) == XHW_LT_S_TB1L &&
              __builtin_offsetof(struct xhw_lt_slot, inside) == XHW_LT_S_INSIDE, "slot offsets");
        CHECK(XHW_LT_BROKEN_WORD == ((36u << 26) | (5u << 21) | (9u << 16)) &&
              XHW_LT_TAKE_WORD == ((31u << 26) | (5u << 21) | (9u << 11) | (150u << 1) | 1u) &&
              XHW_LT_KILL_WORD == ((31u << 26) | (5u << 21) | (5u << 11) | (150u << 1) | 1u), "the patched words' encodings");
        CHECK(sizeof(struct xhw_lt) == 0x500 && XHW_LT_BLOCK + sizeof(struct xhw_lt) <= 0x08200000u &&
              XHW_LT_BLOCK >= XHW_OBS_STACK_TOP, "the block 0x%x bytes, after the observer's stack, before the GPU heap", (unsigned) sizeof(struct xhw_lt));
        CHECK(xhw_lt_config(0x1C0030, &m, &f, &l) == 0 && m == 0x30 && f == 0 && l == 28, "4+5 base: %x %x %u", m, f, l);
        CHECK(xhw_lt_config(0x000018, &m, &f, &l) == 0 && m == 0x18 && l == 28, "3+4, log2 0 means 28");
        CHECK(xhw_lt_config(0x1D0338, &m, &f, &l) == 0 && m == 0x38 && f == 3 && l == 29, "3+4+5, both flags, 2^29");
        CHECK(xhw_lt_config(0x1C0010, &m, &f, &l) != 0, "one thread refused");
        CHECK(xhw_lt_config(0x1C0006, &m, &f, &l) != 0, "PIR 1, 2 refused");
        CHECK(xhw_lt_config(0x1C0830, &m, &f, &l) != 0, "unknown flag refused");
        CHECK(xhw_lt_config(0x180430, &m, &f, &l) == 0 && m == 0x30 && f == XHW_LT_F_BROKEN && l == 24, "the control 4+5, 2^24");
        CHECK(xhw_lt_config(0x1E0030, &m, &f, &l) != 0 && xhw_lt_config(0x0F0030, &m, &f, &l) != 0, "2^30 and 2^15 refused");
        CHECK(xhw_lt_config(0x011C0030, &m, &f, &l) != 0, "bits above 23 refused");
        t.mask = 0x30; t.flags = 0; t.log2n = 28; t.run = 1;
        t.slot[4].started = 1; t.slot[4].takes = 65536;
        mb[4] = 2; mb[5] = 2;
        xhw_lt_format(b, sizeof(b), &t, mb);
        CHECK(strstr(b, "run 1 pirs 4 5 flags 0x0 (kill, counter in the lock's line) 2^28 each: running 0/2") == b, "%s", b);
        CHECK(strstr(b, "lost -") != NULL && strstr(b, "| 4: started 1 done 0 takes 65536") != NULL && strstr(b, "mb 2 | 5: started 0") != NULL, "%s", b);
        t.slot[4].done = 1; t.slot[5].done = 1; t.slot[4].takes = 1u << 28; t.slot[5].takes = 1u << 28;
        t.line[0][1] = (1u << 29) - 3; t.slot[5].waits = 77; t.slot[5].tb1u = 0x12; t.slot[5].tb1l = 0xabcdef01;
        t.slot[4].inside = 2; t.slot[5].inside = 3;
        mb[4] = 0; mb[5] = 0;
        CHECK(xhw_lt_done(&t) == 2, "done 2");
        xhw_lt_format(b, sizeof(b), &t, mb);
        CHECK(strstr(b, "each: done 2/2 counter 536870909 takes 536870912 lost 3 inside 5 lock 0") != NULL, "%s", b);
        CHECK(strstr(b, "waits 77") != NULL && strstr(b, "fails 0 inside 3 left 0") != NULL && strstr(b, "tb 00000000:00000000 00000012:abcdef01 mb 0") != NULL, "%s", b);
        t.flags = XHW_LT_F_OWNLINE | XHW_LT_F_NOKILL; t.line[1][0] = 1u << 29;
        xhw_lt_format(b, sizeof(b), &t, mb);
        CHECK(strstr(b, "flags 0x3 (no kill, counter in its own line)") != NULL && strstr(b, "lost 0 ") != NULL, "%s", b);
        t.flags = XHW_LT_F_BROKEN;
        xhw_lt_format(b, sizeof(b), &t, mb);
        CHECK(strstr(b, "flags 0x4 (kill, counter in the lock's line, lock BROKEN: the control) 2^28") != NULL, "%s", b);
        printf("lock test text: %s\n", b);
    }

    /* d22: the lock marks' stubs for Tiger 10.4.11's four 64-bit places, stubs at 0x00360380 + 64 * k. Our own
     * words checked here against independent encodings; Tiger's words, the branches' targets and the free
     * registers by tools/host/hangwatch/lm-check.py from the LM lines against the G5's disassembly. */
    {
        static const unsigned int li[XHW_LM_PLACES] = { 0x9d974, 0x9dc18, 0xa0350, 0xa2dac };
        static const unsigned int want_n[XHW_LM_PLACES] = { 3 + 8, 3 + 9, 3 + 11, 3 + 9 };
        unsigned int w[XHW_LM_STUB_WORDS], n, k, j, st, pl, rd, rs;
        CHECK(xhw_lm_branch(0x1000, 0x1004) == 0x48000004u && xhw_lm_branch(0x1004, 0x1000) == 0x4BFFFFFCu &&
              xhw_lm_branch(0x0, 0x01FFFFFCu) == 0x49FFFFFCu && xhw_lm_branch(0x02000000u, 0x0) == 0x4A000000u &&
              xhw_lm_branch(0x0, 0x02000000u) == 0 && xhw_lm_branch(0x0, 0x2) == 0, "the branch's reach and encoding");
        CHECK(XHW_LM_MARKED(0x00366063u) && !XHW_LM_MARKED(0x80u) && !XHW_LM_MARKED(0x400u) && !XHW_LM_MARKED(1u) &&
              !XHW_LM_MARKED(0x00366000u), "what carries a mark");
        for (k = 0; k < XHW_LM_PLACES; k++) {
            st = 0x00360380u + 64 * k;
            pl = xhw_lm_places[k].place; rd = xhw_lm_places[k].rd; rs = xhw_lm_places[k].rs;
            n = xhw_lm_build(k, li[k], st, w, XHW_LM_STUB_WORDS);
            CHECK(n == want_n[k] && 4 * n <= 64, "place %u: %u words", pl, n);
            CHECK(w[0] == ((31u << 26) | (rd << 21) | (16u << 16) | (8u << 11) | (339u << 1)) &&
                  w[1] == ((24u << 26) | (rd << 21) | (rd << 16) | (pl << 4) | 1u) &&
                  w[2] == (0x48000000u | ((li[k] + 4 - (st + 8)) & 0x03FFFFFCu)), "place %u: the take's stub", pl);
            CHECK(w[3] == ((31u << 26) | (rs << 21) | (16u << 16) | (8u << 11) | (339u << 1)) &&
                  w[4] == ((24u << 26) | (rs << 21) | (rs << 16) | (pl << 4) | 2u) &&
                  w[5] == ((36u << 26) | (rs << 21) | 0x5180u) && w[6] == 0x7C00046Cu, "place %u: the mark before tlbsync", pl);
            CHECK(w[n - 2] == 0x7C4004ACu && w[n - 1] == (0x48000000u | ((li[k] + 4 * (xhw_lm_places[k].ptesync + 1) -
                  (st + 4 * (n - 1))) & 0x03FFFFFCu)), "place %u: ptesync, then back after Tiger's ptesync", pl);
            j = n - 3 - (xhw_lm_places[k].zero ? 1 : 0);
            CHECK(w[j - 1] == ((24u << 26) | (rs << 21) | (rs << 16) | 1u) && w[j] == ((36u << 26) | (rs << 21) | 0x5180u) &&
                  (!xhw_lm_places[k].zero || w[j + 1] == ((14u << 26) | (rs << 21))), "place %u: the mark before ptesync", pl);
            for (j = 0; j < n; j++) printf("LM %u 0x%08x 0x%08x 0x%08x\n", pl, li[k], st + 4 * j, w[j]);
            for (j = 0; j < xhw_lm_places[k].n; j++) printf("LMSPAN %u 0x%08x 0x%08x\n", pl, li[k] + 4 * j, xhw_lm_places[k].words[j]);
        }
        CHECK(xhw_lm_build(0, li[0], 0x08000000u, w, XHW_LM_STUB_WORDS) == 0, "a stub out of reach is refused");
        CHECK(xhw_lm_build(4, li[0], 0x00360380u, w, XHW_LM_STUB_WORDS) == 0 && xhw_lm_build(0, li[0], 0x00360380u, w, 8) == 0,
              "a place or a room that does not exist is refused");
    }

    /* d23: the parts values the series uses (0 control, 1 A, 3 B, 7 C, 11 D, 15 d22): per place the four words a
     * value sets, checked against independent encodings. LMV lines: the four (address, word); LMS lines: the stub
     * as it stands under the value, for tools/host/hangwatch/lm-check.py VALUE. */
    {
        static const unsigned int li[XHW_LM_PLACES] = { 0x9d974, 0x9dc18, 0xa0350, 0xa2dac };
        static const unsigned int values[6] = { 0, 1, 3, 7, 11, 15 };
        unsigned int w[XHW_LM_STUB_WORDS], a4[XHW_LM_VARS], w4[XHW_LM_VARS], n, k, j, st, pl, rd, rs, v, val, i3, stw;
        for (v = 0; v < 6; v++) {
            val = values[v];
            for (k = 0; k < XHW_LM_PLACES; k++) {
                st = 0x00360380u + 64 * k;
                pl = xhw_lm_places[k].place; rd = xhw_lm_places[k].rd; rs = xhw_lm_places[k].rs;
                n = xhw_lm_build(k, li[k], st, w, XHW_LM_STUB_WORDS);
                stw = (36u << 26) | (rs << 21) | 0x5180u;
                i3 = n - 3 - (xhw_lm_places[k].zero ? 1 : 0);
                CHECK(xhw_lm_vars(k, li[k], st, w, n, val, a4, w4) == XHW_LM_VARS, "value %u place %u: four words", val, pl);
                CHECK(a4[0] == li[k] && w4[0] == ((val & 1) ? (0x48000000u | ((st - li[k]) & 0x03FFFFFCu))
                                                            : ((31u << 26) | (rd << 21) | (16u << 16) | (8u << 11) | (339u << 1))),
                      "value %u place %u: the li (take stub or the lock owner's mfsprg)", val, pl);
                CHECK(a4[1] == li[k] + 4 * xhw_lm_places[k].sync &&
                      w4[1] == ((val & 2) ? (0x48000000u | ((st + 12 - a4[1]) & 0x03FFFFFCu)) : 0x7C00046Cu),
                      "value %u place %u: tlbsync (sync stub or Tiger's)", val, pl);
                CHECK(a4[2] == st + 20 && w4[2] == ((val & 4) ? stw : 0x60000000u) &&
                      a4[3] == st + 4 * i3 && w4[3] == ((val & 8) ? stw : 0x60000000u),
                      "value %u place %u: the two stores (stw or nop)", val, pl);
                for (j = 0; j < XHW_LM_VARS; j++) printf("LMV %u %u 0x%08x 0x%08x\n", val, pl, a4[j], w4[j]);
                for (j = 0; j < n; j++) {
                    unsigned int x = w[j];
                    if (st + 4 * j == a4[2]) x = w4[2];
                    if (st + 4 * j == a4[3]) x = w4[3];
                    printf("LMS %u %u 0x%08x 0x%08x 0x%08x\n", val, pl, li[k], st + 4 * j, x);
                }
            }
        }
        st = 0x00360380u;
        n = xhw_lm_build(0, li[0], st, w, XHW_LM_STUB_WORDS);
        CHECK(xhw_lm_vars(0, li[0], st, w, n, 64, a4, w4) == 0 && xhw_lm_vars(4, li[0], st, w, n, 15, a4, w4) == 0 &&
              xhw_lm_vars(0, li[0], 0x08000000u, w, n, 15, a4, w4) == 0, "a value, a place or a reach that is not possible");
        w[5] = 0x60000000u;
        CHECK(xhw_lm_vars(0, li[0], st, w, n, 15, a4, w4) == 0, "a stub without both stores is refused");
    }

    /* d24: A (16, the waiters at low priority) and B (32, ptesync after the take). Addresses, Tiger's words and the
     * targets below are read from otool of mach_kernel def99c6e (docs/platform-log.md, entry "d24"), not computed
     * by the code under test. LMW lines: the 25 (address, word) of a value in XenonHangWatchLockMarksState's order
     * (per place li, tlbsync, st2, st3, wait, B; then the group lock); LMA/LMB lines: the stubs, for a disassembly. */
    {
        static const unsigned int li[XHW_LM_PLACES] = { 0x9d974, 0x9dc18, 0xa0350, 0xa2dac };
        static const unsigned int wait_at[XHW_LM_PLACES + 1] = { 0x9da24, 0x9dd0c, 0xa0400, 0xa2de4, 0xa2e20 };
        static const unsigned int retry[XHW_LM_PLACES + 1] = { 0x9d968, 0x9dc10, 0xa0348, 0xa2da4, 0xa2e00 };
        static const unsigned int b_at[XHW_LM_PLACES] = { 0x9d984, 0x9dc28, 0xa0368, 0xa2dbc };
        static const unsigned int b_word[XHW_LM_PLACES] = { 0x7c00ba64, 0x7b627464, 0x394a0001, 0x78420400 };
        static const unsigned int wait0[XHW_LM_PLACES + 1] = { 0x38a05300, 0x38405300, 0x38e05300, 0x38a05300, 0x38c05300 };
        static const unsigned int values[8] = { 15, 31, 47, 63, 16, 32, 48, 0 };
        unsigned int w[XHW_LM_STUB_WORDS], a4[XHW_LM_VARS], w4[XHW_LM_VARS], ab[2], abw[2], sa[XHW_LM_A_WORDS],
                     sb[XHW_LM_B_WORDS], n, k, j, v, val, gw, as, bs;
        for (k = 0; k <= XHW_LM_PLACES; k++) {
            const unsigned int *wt = (k < XHW_LM_PLACES) ? xhw_lm_places[k].wait : xhw_lm_group_wait;
            as = 0x00360500u + 32 * k;
            CHECK(wt[0] == wait0[k] && (k == XHW_LM_PLACES ? 0xa2dacu + XHW_LM_GROUP_OFF : xhw_lm_wait_addr(k, li[k])) == wait_at[k],
                  "wait loop %u: its address and first word", k);
            CHECK(xhw_lm_build_a(wait_at[k], wt, as, sa) == XHW_LM_A_WORDS, "wait loop %u: A's stub", k);
            CHECK(sa[0] == ((31u << 26) | (1u << 21) | (1u << 16) | (1u << 11) | (444u << 1)) &&
                  sa[1] == wt[0] && sa[2] == wt[1] && sa[3] == wt[2] && sa[4] == wt[3] &&
                  sa[5] == ((16u << 26) | (4u << 21) | (2u << 16) | (0xFFF8u)) &&
                  sa[6] == ((31u << 26) | (2u << 21) | (2u << 16) | (2u << 11) | (444u << 1)) &&
                  sa[7] == (0x48000000u | ((retry[k] - (as + 28)) & 0x03FFFFFCu)),
                  "wait loop %u: or 1,1,1; Tiger's four; bne -8; or 2,2,2; b retry", k);
            for (j = 0; j < XHW_LM_A_WORDS; j++) printf("LMA %u 0x%08x 0x%08x\n", k, as + 4 * j, sa[j]);
            if (k < XHW_LM_PLACES) {
                bs = 0x003605C0u + 16 * k;
                CHECK(xhw_lm_build_b(k, li[k], bs, sb) == XHW_LM_B_WORDS && li[k] + 4 * xhw_lm_places[k].btake == b_at[k] &&
                      sb[0] == ((19u << 26) | (150u << 1)) && sb[1] == ((31u << 26) | (2u << 21) | (598u << 1)) &&
                      sb[2] == b_word[k] && sb[3] == (0x48000000u | ((b_at[k] + 4 - (bs + 12)) & 0x03FFFFFCu)),
                      "place %u: B's stub isync; ptesync; Tiger's word; b back", xhw_lm_places[k].place);
                for (j = 0; j < XHW_LM_B_WORDS; j++) printf("LMB %u 0x%08x 0x%08x\n", k, bs + 4 * j, sb[j]);
            }
        }
        for (v = 0; v < 8; v++) {
            val = values[v];
            for (k = 0; k < XHW_LM_PLACES; k++) {
                n = xhw_lm_build(k, li[k], 0x00360380u + 64 * k, w, XHW_LM_STUB_WORDS);
                CHECK(xhw_lm_vars(k, li[k], 0x00360380u + 64 * k, w, n, val, a4, w4) == XHW_LM_VARS &&
                      xhw_lm_vars_ab(k, li[k], 0x00360500u + 32 * k, 0x003605C0u + 16 * k, val, ab, abw) == 2,
                      "value %u place %u: six words", val, xhw_lm_places[k].place);
                CHECK(ab[0] == wait_at[k] && abw[0] == ((val & 16) ? (0x48000000u | ((0x00360500u + 32 * k - wait_at[k]) & 0x03FFFFFCu)) : wait0[k]) &&
                      ab[1] == b_at[k] && abw[1] == ((val & 32) ? (0x48000000u | ((0x003605C0u + 16 * k - b_at[k]) & 0x03FFFFFCu)) : b_word[k]),
                      "value %u place %u: A's and B's words", val, xhw_lm_places[k].place);
                for (j = 0; j < XHW_LM_VARS; j++) printf("LMW %u %u 0x%08x 0x%08x\n", val, xhw_lm_places[k].place, a4[j], w4[j]);
                for (j = 0; j < 2; j++) printf("LMW %u %u 0x%08x 0x%08x\n", val, xhw_lm_places[k].place, ab[j], abw[j]);
            }
            CHECK(xhw_lm_vars_group(0xa2e20u, 0x00360580u, val, &gw) == 1 &&
                  gw == ((val & 16) ? (0x48000000u | ((0x00360580u - 0xa2e20u) & 0x03FFFFFCu)) : 0x38c05300u),
                  "value %u: the group lock's word", val);
            printf("LMW %u 0 0x%08x 0x%08x\n", val, 0xa2e20u, gw);
        }
        CHECK(xhw_lm_vars_ab(0, li[0], 0x00360500u, 0x003605C0u, 64, ab, abw) == 0 &&
              xhw_lm_vars_group(0xa2e20u, 0x00360580u, 64, &gw) == 0 && xhw_lm_vars_ab(4, li[0], 0x00360500u, 0x003605C0u, 15, ab, abw) == 0 &&
              xhw_lm_vars_ab(0, li[0], 0x08000000u, 0x003605C0u, 15, ab, abw) == 0, "d24: a value, place or reach that is not possible");
        {
            unsigned int bad[6];
            for (j = 0; j < 6; j++) bad[j] = xhw_lm_group_wait[j];
            bad[4] = 0x4082ffd0u;                                /* a bne where Tiger has beq */
            CHECK(xhw_lm_build_a(0xa2e20u, bad, 0x00360580u, sa) == 0, "d24: a wait loop of another shape is refused");
            bad[4] = xhw_lm_group_wait[4]; bad[5] = 0x60000000u;
            CHECK(xhw_lm_build_a(0xa2e20u, bad, 0x00360580u, sa) == 0, "d24: a wait loop without its b -12 is refused");
        }
    }


    /* 14. d28: the stamp row */
    {
        char f[20];
        unsigned int lo = 0, hi = 0, y0 = 0, y1 = 0, ry[XHW_OBS_ROWS], i, x, y, ok, fg, n, el, sum, c;
        static struct xhw_obs sb;
        struct xhw_obs *o = &sb;
        unsigned int *snap;

        CHECK(xhw_stamp_of(0x00000012, 0x3456789a) == 0x00123456 && xhw_stamp_of(1, 0) == 0x00010000 &&
              xhw_stamp_of(0xffffffffu, 0xffff0000u) == 0xffffffffu, "a stamp: the time base's bits 16 to 47");
        xhw_stamp_text(f, 0x0001a2b3);
        f[XHW_STAMP_LEN] = 0;
        CHECK(strcmp(f, "0001a2b3") == 0, "its digits: '%s'", f);
        CHECK(XHW_LIVE_COLS * (XHW_MAX_CPUS - 1) + XHW_STAMP_COL + XHW_STAMP_LEN <= (1280 - 32) / 8,
              "six groups fit 720p's 156 columns");

        xhw_row_span(720, 16, &y0, &y1);
        xhw_keep_extra = XHW_OBS_ROWS + 1;
        xhw_obs_rows(y0, 16, ry);
        CHECK(xhw_keep_span(720, 16, &lo, &hi) && lo == 592 && hi == 704 && xhw_stamp_top(y0, 16) == 592 &&
              ry[0] == 608 && ry[3] == 656 && xhw_live_top(y0, 16) == 672,
              "with the observer: stamp row %u (span %u..%u), observer rows %u to %u, live %u", xhw_stamp_top(y0, 16), lo, hi,
              ry[0], ry[3], xhw_live_top(y0, 16));
        xhw_keep_extra = 1;
        CHECK(xhw_keep_span(720, 16, &lo, &hi) && lo == 656 && hi == 704 && xhw_stamp_top(y0, 16) == 656,
              "without the observer: stamp row %u, span %u..%u", xhw_stamp_top(y0, 16), lo, hi);
        xhw_keep_extra = XHW_OBS_ROWS + 1;
        xhw_row_span(1080, 16, &y0, &y1);
        CHECK(xhw_keep_span(1080, 16, &lo, &hi) && lo == xhw_stamp_top(y0, 16) && lo + 16 * 5 == xhw_live_top(y0, 16),
              "at 1080p the stamp row is the span's top too (%u)", lo);
        xhw_keep_extra = 0;

        /* Tiger's threads */
        memset(&xhw, 0, sizeof(xhw));
        memset(xhw_marks, 0, sizeof(xhw_marks));
        for (i = 0; i < XHW_MAX_CPUS; i++) memset(xhw_marks[i].live_ts, '-', XHW_STAMP_LEN);
        xhw.stamp_parts = XHW_STAMP_ALL;
        xhw.stamp_glyph = stamp_rec;
        live_n = 0; stamp_n = 0;
        for (i = 0; i < 16; i++) xhw_live_pc(1, 0x0009b2c4, 0, 0x00093a10, 0x12, 0x34560000);
        CHECK(live_n == 0 && stamp_n == 0, "nothing drawn while the live row is off (%u, %u)", live_n, stamp_n);
        xhw.live_glyph = live_rec;
        xhw_test_tb = 5000;
        for (i = 0; i < 15; i++) xhw_live_pc(1, 0x0009b2c4, 0, 0x00093a10, 0x12, 0x34560000);
        CHECK(stamp_n == 0, "15 decrementers: no stamp (%u)", stamp_n);
        xhw_live_pc(1, 0x0009b2c4, 0, 0x00093a10, 0x12, 0x34560000);
        for (ok = (stamp_n == 8), i = 0; i < 8 && i < stamp_n; i++) {
            ok &= (stamp_col[i] == 25 + 4 + i && stamp_ch[i] == (unsigned) "00123456"[i] && stamp_fg[i] == XHW_LIVE_FG);
        }
        CHECK(ok && live_n == 19, "the 16th: PIR 1's stamp 00123456 at columns 29 to 36, with its PC field (%u, %u)", stamp_n, live_n);
        CHECK(xhw_marks[1].live_ticks == (19 + 8) * 7 && xhw_marks[1].live_max == (19 + 8) * 7,
              "the stamp counted in the live row's cost: %u", xhw_marks[1].live_ticks);
        stamp_n = 0; live_n = 0;
        for (i = 0; i < 16; i++) xhw_live_pc(1, 0x0009b2c4, 0, 0x00093a10, 0x12, 0x34570000);
        CHECK(stamp_n == 1 && stamp_col[0] == 25 + 4 + 7 && stamp_ch[0] == '7' && live_n == 0,
              "the next 16th: only the changed digit (%u at %u), the same PC not redrawn (%u)", stamp_n, stamp_col[0], live_n);
        xhw.stamp_glyph = 0;
        stamp_n = 0; live_n = 0;
        for (i = 0; i < 16; i++) xhw_live_pc(1, 0x0009b2d8, 0, 0x00093a10, 0x13, 0);
        CHECK(stamp_n == 0 && live_n == 2, "the row off: no stamp, the PC field as d27 (%u, %u)", stamp_n, live_n);
        memset(&xhw, 0, sizeof(xhw));

        /* the observer: its stamp in a 1280x720 scanout, in its own group (PIR 4: columns 104 to 111) */
        obs_font_init();
        obs_fb = malloc(sizeof(unsigned int) * 0x200000);
        snap = malloc(sizeof(unsigned int) * 0x200000);
        CHECK(obs_fb != NULL && snap != NULL, "the scanout");
        if (obs_fb != NULL && snap != NULL) {
            for (i = 0; i < 0x200000; i++) obs_fb[i] = 0x5EB7;
            memset(o, 0, sizeof(*o));
            o->pir = 4; o->fb = (unsigned long) obs_fb; o->width = OBS_W; o->columns = 156;
            o->font = (unsigned long) obs_font;
            o->c_fg[0] = 0xA0; o->c_fg[1] = 0xA1; o->c_fg[2] = 0xA2; o->c_fg[3] = 0xA3; o->c_back = 0xB0;
            xhw_keep_extra = XHW_OBS_ROWS + 1;
            o->stamp_iv = 498750;
            o->stamp_y = xhw_stamp_top(688, 16);
            o->stamp_col = 4 * XHW_LIVE_COLS + XHW_STAMP_COL;
            xhw_keep_extra = 0;
            for (y = 592; y < 608; y++) for (x = 0; x < OBS_W; x++) obs_fb[xhw_obs_tiled(x, y, OBS_W)] = 0xB0;
            memcpy(snap, obs_fb, sizeof(unsigned int) * 0x200000);
            xhw_obs_stamp_host(o, 0x0001a2b3);
            for (i = 0; i < 8; i++) {
                c = obs_cell_y(o, 592, 104 + i, &fg);
                f[i] = (c == 0) ? '?' : (char) c;
            }
            f[8] = 0;
            CHECK(strcmp(f, "0001a2b3") == 0 && fg == 0xA1 && o->stamp == 0x0001a2b3 && o->stamps == 1,
                  "the observer's first stamp at row 592, columns 104 to 111: '%s', white", f);
            for (n = 0, i = 0; i < 0x200000; i++) n += (obs_fb[i] != snap[i]);
            for (ok = 1, y = 0; y < 720 && ok; y++) {
                for (x = 0; x < OBS_W; x++) {
                    i = xhw_obs_tiled(x, y, OBS_W);
                    if (obs_fb[i] != snap[i] && !(y >= 592 && y < 608 && x >= 16 + 104 * 8 && x < 16 + 112 * 8)) {
                        ok = 0;
                        break;
                    }
                }
            }
            CHECK(ok && n > 0, "nothing drawn outside its 8 cells (%u pixels changed)", n);
            for (y = 592; y < 608; y++) for (x = 16 + 104 * 8; x < 16 + 105 * 8; x++) obs_fb[xhw_obs_tiled(x, y, OBS_W)] = 0xB0;
            memcpy(snap, obs_fb, sizeof(unsigned int) * 0x200000);
            xhw_obs_stamp_host(o, 0x0001a2b4);
            for (n = 0, ok = 1, y = 592; y < 608; y++) {
                for (x = 16 + 104 * 8; x < 16 + 112 * 8; x++) {
                    i = xhw_obs_tiled(x, y, OBS_W);
                    if (obs_fb[i] != snap[i]) {
                        n++;
                        ok &= (x >= 16 + 111 * 8);
                    }
                }
            }
            c = obs_cell_y(o, 592, 111, &fg);
            CHECK(ok && n > 0 && c == '4' && o->stamps == 2 && obs_fb[xhw_obs_tiled(16 + 104 * 8, 595, OBS_W)] == 0xB0,
                  "the next stamp: only the last digit redrawn ('%c', %u pixels), the blanked first cell left", (int) c, n);
        }
        free(obs_fb);
        free(snap);
        obs_fb = NULL;

        /* the wait's pieces */
        CHECK(xhw_obs_sub_iv(1u << 23, 498750, 0) == 498750 && xhw_obs_sub_iv(1u << 23, 498750, 8000000) == 388608 &&
              xhw_obs_sub_iv(1u << 23, 498750, 1u << 23) == 0 && xhw_obs_sub_iv(1u << 23, 0, 0) == (1u << 23) &&
              xhw_obs_sub_iv(1u << 23, 0, 100) == (1u << 23) - 100, "a piece: what is left, at most stamp_iv");
        for (n = 0, el = 0, sum = 0; el < (1u << 23) && n < 100; n++) {
            i = xhw_obs_sub_iv(1u << 23, 498750, el);
            sum += i;
            el += i;
        }
        CHECK(n == 17 && sum == (1u << 23), "a pass of 0.168 s: 17 pieces, summing to the pass (%u, %u)", n, sum);
        for (n = 0, el = 0; el < (1u << 23) && n < 100; n++) el += xhw_obs_sub_iv(1u << 23, 0, el);
        CHECK(n == 1, "without the stamp: one piece, as d27 (%u)", n);

        /* the layout */
        CHECK(__builtin_offsetof(struct xhw_obs, stamp_iv) >= __builtin_offsetof(struct xhw_obs, fontcopy) + XHW_OBS_GLYPHS * 16 &&
              sizeof(struct xhw_obs) <= 0x2000, "the block's new words after fontcopy, the block %u bytes", (unsigned) sizeof(struct xhw_obs));
        CHECK(sizeof(struct xhw_mark) == 128 && __builtin_offsetof(struct xhw_mark, live_ts) == __builtin_offsetof(struct xhw_mark, live_pc) + 20,
              "the mark one 128-byte line (%u), live_ts after live_pc", (unsigned) sizeof(struct xhw_mark));
    }

    printf(fails ? "XHW TEST FAIL, %d failures\n" : "XHW TEST PASS, 0 failures\n", fails);
    return fails ? 1 : 0;
}
