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

int main(void)
{
    static struct xhw_cpu c[XHW_MAX_CPUS];
    struct xhw_state st;
    unsigned int mask, i, n;
    int b, fire;
    char text[3072], small[40];

    /* 1. the ring */
    reset(&st, c);
    CHECK(sizeof(struct xhw_cpu) == 256, "xhw_cpu is %u bytes", (unsigned) sizeof(struct xhw_cpu));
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

    printf(fails ? "XHW TEST FAIL, %d failures\n" : "XHW TEST PASS, 0 failures\n", fails);
    return fails ? 1 : 0;
}
