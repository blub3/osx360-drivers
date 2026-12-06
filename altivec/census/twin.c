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

int main(void)
{
    int res = cs_run(&r, 1);

    printf("    \"CensusState\" = \"%s\"\n", res == 0 ? "done" : "done, phase B not possible");
    dump("CensusA", r.a, sizeof r.a);
    dump("CensusB", r.b, sizeof r.b);
    fprintf(stderr, "twin: phase A ran %u trapped %u vecoff %u; phase B %s, %u records\n",
            r.ran, r.trapped, r.vecoff, r.b_run ? "run" : "not run", r.b_done);
    return res == 0 ? 0 : 1;
}
