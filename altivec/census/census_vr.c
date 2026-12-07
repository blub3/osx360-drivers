/*
 * G14 (LOG.md, "G14, VRSAVE in supervisor mode"): mtspr/mfspr 256 with
 * MSR[VEC] off, then on; for each, with interrupts off for all 7 steps:
 * read the start value, write pattern 1, read, write pattern 2, read, write
 * the start value back, read. Each word is armed alone (cs_vr_arm), so a
 * trap names its step. Plain C for the kext (CS_G14 build) and the twin;
 * cs_vr_begin, cs_vr_end, cs_vr_arm and cs_vr_disarm are theirs.
 */
#include "census.h"

#define VR_SENTINEL 0x13579BDFu

static const unsigned int vr_pat[2] = { 0xA5C3F00Fu, 0x5A3C0FF0u };

static void vr_step(struct cs_vr *r, unsigned int vec, unsigned int step, int write,
                    unsigned int value, unsigned int expect)
{
    const unsigned int *stub = write ? (const unsigned int *) cs_vr_w : (const unsigned int *) cs_vr_r;
    unsigned int tn = 0, s1 = 0;
    int t;

    r->vec = vec;
    r->step = step;
    r->word = stub[0];
    r->pattern = expect;
    cs_vr_arm(stub);
    if (write) {
        cs_vr_w(value);
        r->value = value;
    } else
        r->value = cs_vr_r(VR_SENTINEL);
    t = cs_vr_disarm(&tn, &s1);
    r->outcome = (t == 1) ? CS_TRAP : (t == 2) ? CS_EMUL : CS_RAN;
    r->trapno = tn;
    r->srr1 = s1;
}

int cs_vr_run(struct cs_vr *r)
{
    unsigned int vec, k, start;
    struct cs_vr *v;

    for (k = 0; k < sizeof (struct cs_vr) * CS_VR_N / 4; k++)
        ((unsigned int *) r)[k] = 0;
    for (vec = 0; vec < 2; vec++) {
        v = &r[vec * CS_VR_STEPS];
        if (cs_vr_begin(vec) != 0) {          /* MSR[VEC] could not be set as asked */
            for (k = 0; k < CS_VR_STEPS; k++) {
                v[k].vec = vec;
                v[k].step = k;
                v[k].outcome = CS_VECOFF;
            }
            cs_vr_end();
            continue;
        }
        vr_step(&v[0], vec, 0, 0, 0, 0);
        start = v[0].value;
        vr_step(&v[1], vec, 1, 1, vr_pat[0], 0);
        vr_step(&v[2], vec, 2, 0, 0, vr_pat[0]);
        vr_step(&v[3], vec, 3, 1, vr_pat[1], 0);
        vr_step(&v[4], vec, 4, 0, 0, vr_pat[1]);
        vr_step(&v[5], vec, 5, 1, start, 0);
        vr_step(&v[6], vec, 6, 0, 0, start);
        cs_vr_end();
    }
    return 0;
}

/* "works", "traps", "not kept" or "vecoff" for one VEC state. */
const char *cs_vr_verdict(const struct cs_vr *r, unsigned int vec)
{
    const struct cs_vr *v = &r[vec * CS_VR_STEPS];
    unsigned int k;
    int kept = 1;

    for (k = 0; k < CS_VR_STEPS; k++) {
        if (v[k].outcome == CS_VECOFF)
            return "vecoff";
        if (v[k].outcome == CS_TRAP || v[k].outcome == CS_EMUL)
            return "traps";
    }
    for (k = 2; k < CS_VR_STEPS; k += 2)
        if (v[k].value != v[k].pattern)
            kept = 0;
    return kept ? "works" : "not kept";
}
