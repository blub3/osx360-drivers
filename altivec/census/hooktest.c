/*
 * CC4b (LOG.md, "The census for step A"): census_hook.c's cs_hook on the
 * host, with a fake save area and fake earlier hooks: every case of the
 * chain. Prints one line per case and "hooktest bad=N".
 */
#include <stdio.h>
#include <string.h>
#include "census.h"

#define T_PROGRAM 0x1C
#define MSR_PR    0x00004000u

static unsigned char sa[0x200];
static unsigned int words[8] = { 0x106429A9, 0x106429A9, 0x106429A9, 0x106429A9,
                                 0x106429A9, 0x106429A9, 0x106429A9, 0x106429A9 };
static int prev_calls, bad, words_ok = 1;
static volatile unsigned int hookword;      /* stands for perfTrapHook */

static void set_sa(unsigned int srr0, unsigned int srr1, unsigned int exc)
{
    memset(sa, 0, sizeof sa);
    *(unsigned int *) (sa + 0x184) = srr0;
    *(unsigned int *) (sa + 0x18C) = srr1;
    *(unsigned int *) (sa + 0x1B8) = exc;
}

static unsigned int srr0(void) { return *(unsigned int *) (sa + 0x184); }

/* An earlier hook that emulates (steps SRR0 itself), and one that refuses. */
static int prev_ok(int t, void *ssp, unsigned int d, unsigned long long dar)
{
    (void) t; (void) d; (void) dar;
    prev_calls++;
    *(unsigned int *) ((unsigned char *) ssp + 0x184) += 4;
    return 0;
}

static int prev_no(int t, void *ssp, unsigned int d, unsigned long long dar)
{
    (void) t; (void) ssp; (void) d; (void) dar;
    prev_calls++;
    return 5;
}

static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "pass" : "FAIL", name);
    if (!ok)
        bad++;
}

/* A case's start: perfTrapHook holds the earlier word, as the kext finds it. */
static void prev_is(unsigned int prev)
{
    cs_hook_prev = prev;
    hookword = prev;
    cs_hook_ptr = &hookword;
    prev_calls = 0;
}

/* Arm and disarm as the kext does; check the hook word each time. */
static void arm(const unsigned int *word, unsigned int n)
{
    cs_hook_set(word, n);
    if (hookword != (unsigned int) &cs_hook)
        words_ok = 0;
}

static int disarm(unsigned int *tn, unsigned int *s1)
{
    int t = cs_hook_clear(tn, s1);
    if (hookword != cs_hook_prev)
        words_ok = 0;
    return t;
}

int main(void)
{
    unsigned int w = (unsigned int) &words[0], tn, s1, e, c;
    int rc, t;

    /* 1: not armed, no earlier hook: failure, nothing touched. */
    prev_is(0);
    set_sa(w, 0x02081030, T_PROGRAM);
    rc = cs_hook(T_PROGRAM, sa, 0, 0);
    check("not armed, no earlier hook: failure, SRR0 unchanged", rc == 5 && srr0() == w);

    /* 2: not armed, earlier hook: forwarded, its answer returned. */
    prev_is((unsigned int) prev_ok);
    set_sa(w, 0x02081030, T_PROGRAM);
    rc = cs_hook(T_PROGRAM, sa, 0, 0);
    check("not armed, earlier hook emulates: forwarded, success", rc == 0 && prev_calls == 1 && srr0() == w + 4);

    /* 3: armed for another word: forwarded, its refusal returned. */
    prev_is((unsigned int) prev_no);
    arm(&words[1], 1);
    set_sa(w, 0x02081030, T_PROGRAM);
    rc = cs_hook(T_PROGRAM, sa, 0, 0);
    t = disarm(&tn, &s1);
    check("armed for another word: forwarded, the refusal returned, nothing recorded",
          rc == 5 && prev_calls == 1 && srr0() == w && t == 0);

    /* 4: its probe, the earlier hook emulates: emulated, SRR0 stepped once (by the hook). */
    prev_is((unsigned int) prev_ok);
    arm(&words[0], 1);
    set_sa(w, 0x02081030, T_PROGRAM);
    rc = cs_hook(T_PROGRAM, sa, 0, 0);
    cs_hook_counts(&e, &c);
    t = disarm(&tn, &s1);
    check("its probe, earlier hook emulates: emulated (2), SRR0 + 4 once, trapno and SRR1 kept",
          rc == 0 && prev_calls == 1 && srr0() == w + 4 && t == 2 && e == 1 && c == 0 &&
          tn == T_PROGRAM && s1 == 0x02081030);

    /* 5: its probe, the earlier hook refuses: caught by the census, SRR0 + 4. */
    prev_is((unsigned int) prev_no);
    arm(&words[0], 1);
    set_sa(w, 0x02081030, T_PROGRAM);
    rc = cs_hook(T_PROGRAM, sa, 0, 0);
    t = disarm(&tn, &s1);
    check("its probe, earlier hook refuses: caught (1), SRR0 + 4, success to trap()",
          rc == 0 && prev_calls == 1 && srr0() == w + 4 && t == 1);

    /* 6: its probe, no earlier hook: caught as on 2026-12-07 09:21. */
    prev_is(0);
    arm(&words[0], 1);
    set_sa(w, 0x02081030, T_PROGRAM);
    rc = cs_hook(T_PROGRAM, sa, 0, 0);
    t = disarm(&tn, &s1);
    check("its probe, no earlier hook: caught (1), SRR0 + 4", rc == 0 && srr0() == w + 4 && t == 1);

    /* 7: the armed word, but in user mode: not the census's, forwarded. */
    prev_is((unsigned int) prev_no);
    arm(&words[0], 1);
    set_sa(w, 0x02081030 | MSR_PR, T_PROGRAM);
    rc = cs_hook(T_PROGRAM, sa, 0, 0);
    t = disarm(&tn, &s1);
    check("the armed word in user mode: forwarded, the refusal returned", rc == 5 && prev_calls == 1 && t == 0);

    /* 8: another kind of trap at the armed word (save_exception differs): forwarded. */
    prev_is(0);
    arm(&words[0], 1);
    set_sa(w, 0x02081030, 0x0C);
    rc = cs_hook(T_PROGRAM, sa, 0, 0);
    t = disarm(&tn, &s1);
    check("a trap whose save_exception is not trapno: failure, SRR0 unchanged", rc == 5 && srr0() == w && t == 0);

    /* 9: a cost window of 8 words, emulated: 8 emulated, 0 caught; then refused: 8 caught. */
    prev_is((unsigned int) prev_ok);
    arm(&words[0], 8);
    set_sa(w, 0x02081030, T_PROGRAM);
    while (srr0() < w + 32)
        cs_hook(T_PROGRAM, sa, 0, 0);
    cs_hook_counts(&e, &c);
    t = disarm(&tn, &s1);
    check("a window of 8, the hook emulates: 8 emulated, 0 caught", e == 8 && c == 0 && t == 2 && prev_calls == 8);
    prev_is((unsigned int) prev_no);
    arm(&words[0], 8);
    set_sa(w, 0x02081030, T_PROGRAM);
    while (srr0() < w + 32)
        cs_hook(T_PROGRAM, sa, 0, 0);
    cs_hook_counts(&e, &c);
    t = disarm(&tn, &s1);
    check("a window of 8, the hook refuses: 0 emulated, 8 caught", e == 0 && c == 8 && t == 1 && prev_calls == 8);

    /* 10: after clear, nothing is armed: the next trap at the word is forwarded. */
    prev_is(0);
    set_sa(w, 0x02081030, T_PROGRAM);
    rc = cs_hook(T_PROGRAM, sa, 0, 0);
    check("after disarm nothing is armed: failure, SRR0 unchanged", rc == 5 && srr0() == w);

    check("arm put the census's hook in perfTrapHook, disarm put the earlier word back (0, emulating, refusing), every time",
          words_ok);
    printf("hooktest bad=%d\n", bad);
    return bad ? 1 : 0;
}
