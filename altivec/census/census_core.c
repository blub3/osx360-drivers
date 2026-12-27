/*
 * AV-3 census, the part shared by the kext and the G5 twin. DESIGN.md.
 * Plain C: no includes but census.h, no library calls, no floating point.
 */
#include "census.h"

const struct cs_word cs_words[CS_NWORDS] = {
#include "words.inc"
};

/* The page a word decoded as a load or store may touch: S = its middle. */
static unsigned char cs_scratch[4096] __attribute__((aligned(16)));
static struct cs_ctx cs_c __attribute__((aligned(16)));
#define CS_S ((unsigned int) (cs_scratch + 2048))

static unsigned int xs_state;

static unsigned int xs(void)
{
    unsigned int x = xs_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    xs_state = x;
    return x;
}

static int streq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

/* The harness loads r0, r2, r4, r5, r6. Returns -1 for any other register. */
static int slot(unsigned int r)
{
    switch (r) {
    case 0: return 0;
    case 2: return 1;
    case 4: return 2;
    case 5: return 3;
    case 6: return 4;
    default: return -1;
    }
}

/*
 * Points (rA|0) + rB of the word at S, whatever the Xenon decodes it as
 * (bits 11-15 and 16-20). Returns -1 if a field names a register the
 * harness does not set (words.awk never makes such a word).
 */
static int set_regs(struct cs_ctx *c, unsigned int w)
{
    unsigned int ra = (w >> 16) & 31, rb = (w >> 11) & 31;
    int i, sa = slot(ra), sb = slot(rb);

    for (i = 0; i < 5; i++)
        c->gpr[i] = 0;
    if (sa < 0 || sb < 0)
        return -1;
    if (ra == 0)
        c->gpr[sb] = CS_S;
    else if (ra == rb)
        c->gpr[sa] = CS_S >> 1;
    else {
        c->gpr[sa] = CS_S;
        c->gpr[sb] = 0;
    }
    return 0;
}

static void fill_scratch(unsigned int set)
{
    unsigned int k;
    for (k = 0; k < sizeof cs_scratch; k++)
        cs_scratch[k] = (unsigned char) ((k * 13 + set * 5 + 1) & 0xFF);
}

/* Set 0: zeros. Set 1: bytes 0x00..0x3F over v3..v6. Sets 2, 3: xorshift. */
static void set_inputs(struct cs_ctx *c, unsigned int set)
{
    unsigned int i, j;
    xs_state = (set == 2) ? 0x2545F491u : 0x9E3779B9u;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++) {
            unsigned int b = (i * 4 + j) * 4;
            if (set == 0)
                c->vin[i][j] = 0;
            else if (set == 1)
                c->vin[i][j] = (b << 24) | ((b + 1) << 16) | ((b + 2) << 8) | (b + 3);
            else
                c->vin[i][j] = xs();
        }
    c->vscr_in[0] = c->vscr_in[1] = c->vscr_in[2] = 0;
    c->vscr_in[3] = 0x00010000u;   /* NJ = 1: no denormal assist (DESIGN.md, section 4, item 1) */
}

static void zero_ctx(struct cs_ctx *c)
{
    unsigned int *p = (unsigned int *) c, i;
    for (i = 0; i < sizeof *c / 4; i++)
        p[i] = 0;
}

static int index_of(const char *name)
{
    int i;
    for (i = 0; i < CS_NWORDS; i++)
        if (streq(cs_words[i].name, name))
            return i;
    return -1;
}

/* Phase A for word i: does it trap? */
static void run_a(struct cs_result *r, int i)
{
    struct cs_ctx *c = &cs_c;
    struct cs_rec_a *a = &r->a[i];
    const unsigned int *stub = &cs_stubs[2 * i];
    unsigned int trapno, srr1;
    int t;

    zero_ctx(c);
    if (stub[0] != cs_words[i].word || stub[1] != 0x4E800020u || set_regs(c, stub[0]) < 0)
        return;   /* stays CS_NOTRUN */
    fill_scratch(0);
    c->phase = 0;
    cs_arm(stub);
    cs_probe(c, stub);
    t = cs_disarm(&trapno, &srr1);
    a->msr_before = c->msr_before;
    a->msr_after = c->msr_after;
    if (c->skipped) {
        a->outcome = CS_VECOFF;
        r->vecoff++;
    } else if (t) {
        a->outcome = CS_TRAP;
        a->trapno = trapno;
        a->srr1 = srr1;
        r->trapped++;
    } else {
        a->outcome = CS_RAN;
        r->ran++;
    }
}

int cs_run(struct cs_result *r, int first, int count, int do_b)
{
    struct cs_ctx *c = &cs_c;
    unsigned int trapno, srr1, set, k;
    int i, t, need[4], ok, end = first + count;

    r->ran = r->trapped = r->vecoff = r->b_run = r->b_done = 0;

    /* Every record first says "not run" and carries its word. */
    for (i = 0; i < CS_NWORDS; i++) {
        struct cs_rec_a *a = &r->a[i];
        a->word = cs_words[i].word;
        a->outcome = CS_NOTRUN;
        a->trapno = a->srr1 = a->msr_before = a->msr_after = 0;
        for (set = 0; set < CS_NSETS; set++) {
            struct cs_rec_b *b = &r->b[i * CS_NSETS + set];
            b->word = cs_words[i].word;
            b->set = set;
            b->outcome = CS_NOTRUN;
            b->cr = b->vscr = b->trapno = b->srr1 = 0;
            for (k = 0; k < 4; k++)
                b->vd[k] = 0;
            for (k = 0; k < 8; k++)
                b->mem[k] = 0;
            for (k = 0; k < 3; k++)
                b->pad[k] = 0;
            b->pad2[0] = b->pad2[1] = 0;
        }
    }
    if (first < 0 || count < 0 || first > CS_NWORDS || count > CS_NWORDS - first)
        return -2;

    /* Phase A over the range. */
    for (i = first; i < end; i++)
        run_a(r, i);

    /* Phase B needs lvx, stvx, mtvscr and mfvscr in the harness. */
    need[0] = index_of("lvx");
    need[1] = index_of("stvx");
    need[2] = index_of("mtvscr");
    need[3] = index_of("mfvscr");
    ok = do_b;
    for (k = 0; k < 4; k++) {
        if (need[k] < 0) {
            ok = 0;
            continue;
        }
        if (do_b && (need[k] < first || need[k] >= end))
            run_a(r, need[k]);
        if (r->a[need[k]].outcome != CS_RAN)
            ok = 0;
    }
    r->b_run = ok;

    for (i = first; i < end; i++)
        for (set = 0; set < CS_NSETS; set++) {
            struct cs_rec_b *b = &r->b[i * CS_NSETS + set];
            const unsigned int *stub = &cs_stubs[2 * i];
            const unsigned char *m;

            zero_ctx(c);
            if (!ok || r->a[i].outcome != CS_RAN || set_regs(c, stub[0]) < 0)
                continue;   /* stays CS_NOTRUN */
            fill_scratch(set);
            set_inputs(c, set);
            c->phase = 1;
            cs_arm(stub);
            cs_probe(c, stub);
            t = cs_disarm(&trapno, &srr1);
            if (t) {
                b->outcome = CS_TRAP;
                b->trapno = trapno;
                b->srr1 = srr1;
                continue;
            }
            b->outcome = c->skipped ? CS_VECOFF : CS_RAN;
            b->cr = c->cr_out;
            for (k = 0; k < 4; k++)
                b->vd[k] = c->vout[k];
            b->vscr = c->vscr_out[3];
            m = (const unsigned char *) (CS_S - 16);
            for (k = 0; k < 8; k++)
                b->mem[k] = ((unsigned int) m[4 * k] << 24) | ((unsigned int) m[4 * k + 1] << 16) |
                            ((unsigned int) m[4 * k + 2] << 8) | (unsigned int) m[4 * k + 3];
            r->b_done++;
        }

    return (do_b && !ok) ? -1 : 0;
}
