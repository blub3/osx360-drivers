/*
 * gen: reads instructions.tsv and writes the generated parts of avtest.
 *
 *   gen instructions.tsv outdir
 *
 * Writes into outdir:
 *   forms.inc       one C initializer per test stub (struct form in avtest.c)
 *   stubs.s         one stub per form: the instruction word and a blr
 *   enccheck.s      the same instructions as assembler mnemonics
 *   enccheck.words  the word expected for each line of enccheck.s
 *   enccheck.mnem   the mnemonic expected for each line of enccheck.s
 *
 * A stub is one form of one instruction with one value of its immediate.
 * The word of a stub is computed here from the opcode numbers of the list;
 * the Makefile then checks every word against the G5's assembler and
 * disassembler (enccheck).
 *
 * Registers of the instruction under test (the harness loads and stores
 * them, harness.s):
 *   vD = v3   vA = v4   vB = v5   vC = v6   vS = v4   rA = r6   rB = r7
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VD 3
#define VA 4
#define VB 5
#define VC 6
#define VS 4
#define RA 6
#define RB 7

static FILE *f_forms, *f_stubs, *f_asm, *f_words, *f_mnem;
static int nstubs;

static void die(const char *msg, const char *arg)
{
    fprintf(stderr, "gen: %s %s\n", msg, arg ? arg : "");
    exit(1);
}

static FILE *xopen(const char *dir, const char *name)
{
    char path[1024];
    FILE *f;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    f = fopen(path, "w");
    if (!f)
        die("cannot write", path);
    return f;
}

/*
 * name: the mnemonic of this form (with "." or "t", or "dssall")
 * base: the mnemonic of the list's line
 * sub:  loads and stores: 0 = rA is r6, 1 = the rA field is 0
 */
static void stub(const char *name, const char *base, unsigned int word, const char *kind,
                 const char *test, int has_imm, int imm, int rc, int sub, const char *asmline)
{
    /* The platform driver rewrites words of this shape in program text
       (XenonPE_Patcher.cpp, the dcbz patcher). No stub may look like one. */
    if ((word & 0xFF0007FFu) == 0x7C0007ECu)
        die("a stub word matches the dcbz patch mask:", name);
    fprintf(f_forms, "{ \"%s\", \"%s\", 0x%08Xu, %s, %s, %d, %d, %d, %d },\n",
            name, base, word, kind, test, has_imm, imm, rc, sub);
    fprintf(f_stubs, "\t.long\t0x%08X\t; %d %s\n\tblr\n", word, nstubs, asmline);
    fprintf(f_asm, "\t%s\n", asmline);
    fprintf(f_words, "%08x\n", word);
    fprintf(f_mnem, "%s\n", name);
    nstubs++;
}

static const char *test_enum(const char *t)
{
    static const char *names[][2] = {
        { "int", "T_INT" }, { "fp", "T_FP" }, { "fpest", "T_FPEST" },
        { "fx2fp", "T_FX2FP" }, { "fp2fx", "T_FP2FX" }, { "bitshift", "T_BITSHIFT" },
        { "load", "T_LOAD" }, { "loadelem", "T_LOADELEM" }, { "lvs", "T_LVS" },
        { "store", "T_STORE" }, { "stream", "T_STREAM" }, { "streamstop", "T_STREAMSTOP" },
        { "vscr", "T_VSCR" },
    };
    unsigned int i;
    for (i = 0; i < sizeof names / sizeof names[0]; i++)
        if (strcmp(t, names[i][0]) == 0)
            return names[i][1];
    die("unknown test kind", t);
    return NULL;
}

static void one_line(char *line)
{
    char *col[12];
    int n = 0, primary, xo, lo = 0, hi = 0, has_imm, i, v, nvar;
    char *p = line;
    const char *mnem, *form, *ops, *variant, *test;
    char name[32], a[128];
    unsigned int w;

    while (n < 12) {
        col[n++] = p;
        p = strchr(p, '\t');
        if (!p)
            break;
        *p++ = 0;
    }
    if (n != 12)
        die("not 12 columns:", line);
    mnem = col[0]; form = col[1]; primary = atoi(col[2]); xo = atoi(col[3]);
    ops = col[4]; variant = col[5]; test = test_enum(col[7]);
    has_imm = strcmp(col[6], "-") != 0;
    if (has_imm && sscanf(col[6], "%d..%d", &lo, &hi) != 2)
        die("bad imm range:", col[6]);
    nvar = strcmp(variant, "-") == 0 ? 1 : 2;

    if (primary == 4 && strcmp(form, "VX") == 0 && xo < 2048) {
        w = (4u << 26) | xo;
        if (strcmp(ops, "vD,vA,vB") == 0) {
            snprintf(a, sizeof a, "%s v%d,v%d,v%d", mnem, VD, VA, VB);
            stub(mnem, mnem, w | VD << 21 | VA << 16 | VB << 11, "K_AB", test, 0, 0, 0, 0, a);
        } else if (strcmp(ops, "vD,vB,UIMM") == 0 && has_imm) {
            for (i = lo; i <= hi; i++) {
                snprintf(a, sizeof a, "%s v%d,v%d,%d", mnem, VD, VB, i);
                stub(mnem, mnem, w | VD << 21 | (unsigned)i << 16 | VB << 11, "K_B", test, 1, i, 0, 0, a);
            }
        } else if (strcmp(ops, "vD,SIMM") == 0 && has_imm) {
            for (i = lo; i <= hi; i++) {
                snprintf(a, sizeof a, "%s v%d,%d", mnem, VD, i);
                stub(mnem, mnem, w | VD << 21 | ((unsigned)i & 31) << 16, "K_NONE", test, 1, i, 0, 0, a);
            }
        } else if (strcmp(ops, "vD,vB") == 0) {
            snprintf(a, sizeof a, "%s v%d,v%d", mnem, VD, VB);
            stub(mnem, mnem, w | VD << 21 | VB << 11, "K_B", test, 0, 0, 0, 0, a);
        } else if (strcmp(ops, "vD") == 0) {
            snprintf(a, sizeof a, "%s v%d", mnem, VD);
            stub(mnem, mnem, w | VD << 21, "K_MFVSCR", test, 0, 0, 0, 0, a);
        } else if (strcmp(ops, "vB") == 0) {
            snprintf(a, sizeof a, "%s v%d", mnem, VB);
            stub(mnem, mnem, w | VB << 11, "K_MTVSCR", test, 0, 0, 0, 0, a);
        } else
            die("unknown VX operands:", ops);
    } else if (primary == 4 && strcmp(form, "VXR") == 0 && xo < 1024 && strcmp(variant, "rc") == 0
               && strcmp(ops, "vD,vA,vB") == 0) {
        for (v = 0; v < 2; v++) {
            snprintf(name, sizeof name, "%s%s", mnem, v ? "." : "");
            snprintf(a, sizeof a, "%s v%d,v%d,v%d", name, VD, VA, VB);
            w = (4u << 26) | VD << 21 | VA << 16 | VB << 11 | (unsigned)v << 10 | xo;
            stub(name, mnem, w, "K_AB", test, 0, 0, v, 0, a);
        }
    } else if (primary == 4 && strcmp(form, "VA") == 0 && xo < 64) {
        w = (4u << 26) | VD << 21 | VA << 16 | VB << 11 | xo;
        if (strcmp(ops, "vD,vA,vB,vC") == 0) {
            snprintf(a, sizeof a, "%s v%d,v%d,v%d,v%d", mnem, VD, VA, VB, VC);
            stub(mnem, mnem, w | VC << 6, "K_ABC", test, 0, 0, 0, 0, a);
        } else if (strcmp(ops, "vD,vA,vC,vB") == 0) {
            snprintf(a, sizeof a, "%s v%d,v%d,v%d,v%d", mnem, VD, VA, VC, VB);
            stub(mnem, mnem, w | VC << 6, "K_ABC", test, 0, 0, 0, 0, a);
        } else if (strcmp(ops, "vD,vA,vB,SHB") == 0 && has_imm) {
            for (i = lo; i <= hi; i++) {
                snprintf(a, sizeof a, "%s v%d,v%d,v%d,%d", mnem, VD, VA, VB, i);
                stub(mnem, mnem, w | (unsigned)i << 6, "K_AB", test, 1, i, 0, 0, a);
            }
        } else
            die("unknown VA operands:", ops);
    } else if (primary == 31 && strcmp(form, "X") == 0 && xo < 1024) {
        w = (31u << 26) | (unsigned)xo << 1;
        if (strcmp(ops, "vD,rA,rB") == 0 || strcmp(ops, "vS,rA,rB") == 0) {
            int store = ops[1] == 'S';
            int reg = store ? VS : VD;
            snprintf(a, sizeof a, "%s v%d,r%d,r%d", mnem, reg, RA, RB);
            stub(mnem, mnem, w | (unsigned)reg << 21 | RA << 16 | RB << 11,
                 store ? "K_STORE" : "K_LOAD", test, 0, 0, 0, 0, a);
            snprintf(a, sizeof a, "%s v%d,0,r%d", mnem, reg, RB);
            stub(mnem, mnem, w | (unsigned)reg << 21 | RB << 11,
                 store ? "K_STORE" : "K_LOAD", test, 0, 0, 0, 1, a);
        } else if (strcmp(ops, "rA,rB,STRM") == 0 && has_imm && strcmp(variant, "t") == 0) {
            for (v = 0; v < nvar; v++)
                for (i = lo; i <= hi; i++) {
                    snprintf(name, sizeof name, "%s%s", mnem, v ? "t" : "");
                    snprintf(a, sizeof a, "%s r%d,r%d,%d", name, RA, RB, i);
                    stub(name, mnem, w | (unsigned)v << 25 | (unsigned)i << 21 | RA << 16 | RB << 11,
                         "K_STREAM", test, 1, i, 0, 0, a);
                }
        } else if (strcmp(ops, "STRM") == 0 && has_imm && strcmp(variant, "a") == 0) {
            for (i = lo; i <= hi; i++) {
                snprintf(a, sizeof a, "%s %d", mnem, i);
                stub(mnem, mnem, w | (unsigned)i << 21, "K_STOP", test, 1, i, 0, 0, a);
            }
            /* The manual: "dssall equivalent to dss 0, 1" (A = 1, STRM = 0). */
            stub("dssall", mnem, w | 1u << 25, "K_STOP", test, 0, 0, 0, 0, "dssall");
        } else
            die("unknown X operands:", ops);
    } else
        die("unknown form:", form);
}

int main(int argc, char **argv)
{
    FILE *in;
    char line[2048];

    if (argc != 3)
        die("usage: gen instructions.tsv outdir", NULL);
    in = fopen(argv[1], "r");
    if (!in)
        die("cannot read", argv[1]);
    f_forms = xopen(argv[2], "forms.inc");
    f_stubs = xopen(argv[2], "stubs.s");
    f_asm = xopen(argv[2], "enccheck.s");
    f_words = xopen(argv[2], "enccheck.words");
    f_mnem = xopen(argv[2], "enccheck.mnem");
    fprintf(f_stubs, "; Written by gen from instructions.tsv. Two words per stub.\n"
                     "\t.text\n\t.align 2\n\t.globl _av_stubs\n_av_stubs:\n");
    fprintf(f_asm, "; Written by gen from instructions.tsv.\n\t.text\n");
    while (fgets(line, sizeof line, in)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = 0;
        if (n == 0 || line[0] == '#')
            continue;
        one_line(line);
    }
    fprintf(stderr, "gen: %d stubs\n", nstubs);
    return 0;
}
