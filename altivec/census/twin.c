/*
 * The census's twin for the G5: the same core and harness as the kext, in a
 * user process. Its output is the reference for phase B (the G5 has real
 * AltiVec) and has the form of the kext's ioreg properties, so one decoder
 * (tools/census-decode.py) reads both.
 */
#include <stdio.h>
#include "census.h"

void cs_arm(const unsigned int *word)
{
    (void) word;
}

int cs_disarm(unsigned int *trapno, unsigned int *srr1)
{
    *trapno = 0;
    *srr1 = 0;
    return 0;   /* a trap on the G5 would end the program with SIGILL: a finding */
}

static struct cs_result r;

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
    if (*s == 0)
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
    int first = 0, count = CS_NWORDS, phase_b = 1, res;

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
    fprintf(stderr, "twin: phase A ran %u trapped %u vecoff %u; phase B %s, %u records\n",
            r.ran, r.trapped, r.vecoff, r.b_run ? "run" : "not run", r.b_done);
    return res == 0 ? 0 : 1;
}
