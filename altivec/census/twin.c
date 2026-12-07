/*
 * The census's twin for the G5: the same core and harness as the kext, in a
 * user process. Its output is the reference for phase B (the G5 has real
 * AltiVec) and has the form of the kext's ioreg properties, so one decoder
 * (tools/census-decode.py) reads both.
 *
 * For the host tests of the chaining build (LOG.md, "The census for step A"),
 * three environment variables, all off by default:
 *   CENSUS_TWIN_EMULATE=lo-hi  the words lo .. hi report "emulated" (as if
 *                              XenonPE's hook had emulated them; on the G5 they
 *                              ran, so their results are the G5's)
 *   CENSUS_TWIN_REFUSE=i       word i reports "trapped and caught" (as if the
 *                              hook had refused it)
 *   CENSUS_TWIN_COST=n         a cost load: the cost group with n words each
 *   CENSUS_TWIN_VR=1           with count 0: G14's steps (census_vr.c), VRSAVE
 *                              in user mode on the G5; CensusVRSave
 *   CENSUS_TWIN_VRREFUSE=i     G14's record i (0..13) reports "trapped and
 *                              caught" (the word ran on the G5 all the same)
 * On stderr, "twin-exec i name n" for each word of those ranges: how often it
 * was executed in this run.
 */
#include <stdio.h>
#include <stdlib.h>
#include <mach/mach_time.h>
#include "census.h"

static int armed = -1, emul_lo = -1, emul_hi = -1, refuse = -1;
static unsigned int n_emul, n_caught, exec_count[CS_NWORDS];

void cs_arm(const unsigned int *word, unsigned int nwords)
{
    long d = word - cs_stubs;

    armed = (nwords == 1 && d >= 0 && d < 2 * CS_NWORDS && (d & 1) == 0) ? (int) (d / 2) : -1;
    if (armed >= 0)
        exec_count[armed]++;
    n_emul = n_caught = 0;
}

int cs_disarm(unsigned int *trapno, unsigned int *srr1)
{
    int i = armed;

    armed = -1;
    *trapno = 0;
    *srr1 = 0;      /* a real trap on the G5 would end the program with SIGILL: a finding */
    if (i >= 0 && i == refuse) {
        *trapno = 0x1C;
        n_caught = 1;
        return 1;
    }
    if (i >= 0 && i >= emul_lo && i <= emul_hi) {
        *trapno = 0x1C;
        n_emul = 1;
        return 2;
    }
    return 0;
}

void cs_counts(unsigned int *emulated, unsigned int *caught)
{
    *emulated = n_emul;
    *caught = n_caught;
}

unsigned long long cs_ns(unsigned long long ticks)
{
    static mach_timebase_info_data_t tb;
    if (tb.denom == 0)
        mach_timebase_info(&tb);
    return ticks * tb.numer / tb.denom;
}

/* G14 in user mode: VEC cannot be set here (cs_vr_begin reports success, the
   record says what the G5 does in user mode); arm counts the records. */
static int vr_next, vr_armed = -1, vr_refuse = -1;

int cs_vr_begin(unsigned int vec)
{
    (void) vec;
    return 0;
}

void cs_vr_end(void)
{
}

void cs_vr_arm(const unsigned int *word)
{
    (void) word;
    vr_armed = vr_next++;
}

int cs_vr_disarm(unsigned int *trapno, unsigned int *srr1)
{
    int i = vr_armed;

    vr_armed = -1;
    *trapno = 0;
    *srr1 = 0;
    if (i >= 0 && i == vr_refuse) {
        *trapno = 0x1C;
        return 1;
    }
    return 0;
}

static struct cs_result r;
static struct cs_cost k;
static struct cs_vr vr[CS_VR_N];

static void dump(const char *key, const void *p, unsigned int n)
{
    const unsigned char *b = p;
    unsigned int i;
    printf("    \"%s\" = <", key);
    for (i = 0; i < n; i++)
        printf("%02x", b[i]);
    printf(">\n");
}

/* census_twin [first count phaseB]: the same range as one load of the kext; no arguments: all, A and B. */
static int num(const char *s)
{
    int v = 0;
    if (s == 0 || *s == 0)
        return -1;
    for (; *s; s++) {
        if (*s < '0' || *s > '9' || v > 100000)
            return -1;
        v = v * 10 + (*s - '0');
    }
    return v;
}

int main(int argc, char **argv)
{
    int first = 0, count = CS_NWORDS, phase_b = 1, res, cost = 0, i;
    const char *e = getenv("CENSUS_TWIN_EMULATE");

    if (argc == 4) {
        first = num(argv[1]);
        count = num(argv[2]);
        phase_b = num(argv[3]);
    }
    if ((argc != 1 && argc != 4) || first < 0 || count < 0 || phase_b < 0 || phase_b > 1 ||
        first > CS_NWORDS || count > CS_NWORDS - first) {
        fprintf(stderr, "usage: census_twin [first count phaseB(0|1)]\n");
        return 2;
    }
    if (e && sscanf(e, "%d-%d", &emul_lo, &emul_hi) != 2)
        emul_lo = emul_hi = -1;
    if (getenv("CENSUS_TWIN_REFUSE"))
        refuse = num(getenv("CENSUS_TWIN_REFUSE"));
    if (getenv("CENSUS_TWIN_COST"))
        cost = num(getenv("CENSUS_TWIN_COST"));
    if (getenv("CENSUS_TWIN_VRREFUSE"))
        vr_refuse = num(getenv("CENSUS_TWIN_VRREFUSE"));
    if (count == 0 && getenv("CENSUS_TWIN_VR") && num(getenv("CENSUS_TWIN_VR")) == 1) {
        cs_vr_run(vr);
        printf("    \"CensusState\" = \"vrsave done\"\n");
        printf("    \"CensusFirst\" = %d\n    \"CensusCount\" = 0\n    \"CensusPhase\" = \"%s\"\n",
               first, phase_b ? "B" : "A");
        dump("CensusVRSave", vr, sizeof vr);
        fprintf(stderr, "twin: vrsave done; VEC off %s, VEC on %s\n", cs_vr_verdict(vr, 0), cs_vr_verdict(vr, 1));
        return 0;
    }
    if (count == 0 && cost > 0) {
        res = cs_cost_run(&k, (unsigned int) cost);
        printf("    \"CensusState\" = \"%s\"\n", res == 0 ? "cost done" : "cost stopped: a window over 1 ms");
        printf("    \"CensusFirst\" = %d\n    \"CensusCount\" = 0\n    \"CensusPhase\" = \"%s\"\n",
               first, phase_b ? "B" : "A");
        dump("CensusCost", &k, sizeof k);
        fprintf(stderr, "twin: cost %s; windows %u and %u\n", res == 0 ? "done" : "stopped", k.windows[0], k.windows[1]);
        return res == 0 ? 0 : 1;
    }
    if (count == 0) {
        printf("    \"CensusState\" = \"ready, nothing run (count 0)\"\n");
        printf("    \"CensusFirst\" = %d\n    \"CensusCount\" = 0\n    \"CensusPhase\" = \"%s\"\n",
               first, phase_b ? "B" : "A");
        return 0;
    }
    res = cs_run(&r, first, count, phase_b);
    printf("    \"CensusState\" = \"%s\"\n", res == 0 ? "done" : res == -1 ? "done, phase B not possible" : "not run: range");
    printf("    \"CensusFirst\" = %d\n    \"CensusCount\" = %d\n    \"CensusPhase\" = \"%s\"\n",
           first, count, phase_b ? "B" : "A");
    dump("CensusA", r.a, sizeof r.a);
    dump("CensusB", r.b, sizeof r.b);
    fprintf(stderr, "twin: phase A ran %u trapped %u vecoff %u emulated %u; phase B %s, %u records\n",
            r.ran, r.trapped, r.vecoff, r.emulated, r.b_run ? "run" : "not run", r.b_done);
    for (i = 0; i < CS_NWORDS; i++)
        if (exec_count[i] && ((i >= emul_lo && i <= emul_hi) || i == refuse))
            fprintf(stderr, "twin-exec %d %s %u\n", i, cs_words[i].name, exec_count[i]);
    return res == 0 ? 0 : 1;
}
