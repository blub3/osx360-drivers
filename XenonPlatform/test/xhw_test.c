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
 * Exit 0 when all pass.
 */
#include <stdio.h>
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
        xhw_live_pc(2, 1, 0, 2);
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
            xhw_live_pc(0, 0x0009b2c4, 0, 0x00093a10);
        }
        CHECK(live_n == 0, "15 decrementers: no PC drawn (%u)", live_n);
        xhw_live_pc(0, 0x0009b2c4, 0, 0x00093a10);
        CHECK(live_n == 19 && live_col[0] == 4 && live_ch[0] == 'k' && live_col[18] == 22 && live_ch[18] == '0' &&
              live_fg[2] == XHW_LIVE_TEXT, "the 16th: all 19 characters at columns 4 to 22 (%u)", live_n);
        live_n = 0;
        for (lo = 0; lo < 16; lo++) {
            xhw_live_pc(0, 0x0009b2d8, 0, 0x00093a10);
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

    printf(fails ? "XHW TEST FAIL, %d failures\n" : "XHW TEST PASS, 0 failures\n", fails);
    return fails ? 1 : 0;
}
