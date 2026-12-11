/*
 * The emulator against the G5's recorded registers for words with reserved
 * fields set (LOG.md, "The emulator takes them as the G5 does"). The file is
 * `rsvprobe -record`'s output: one line "in" (32 registers, 4 words each,
 * then VSCR), then one line "rec WORD NAME WHAT" with the G5's 32 registers
 * and VSCR after the word. For each record av_emu runs the word on the
 * inputs; its registers and VSCR must equal the G5's, word for word.
 *
 *   rsvcheck FILE            all records
 *   rsvcheck FILE -plant K   the same, with one bit of record K's expected
 *                            registers flipped (self-check: one difference)
 *
 * Plain C, no processor-specific code: it builds wherever av_emu.c builds.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "av_emu.h"

#define NREG 129    /* 32 x 4 words, then VSCR */

static int read_regs(char *p, unsigned int *r)
{
    int i;
    char *e;
    for (i = 0; i < NREG; i++) {
        r[i] = (unsigned int) strtoul(p, &e, 16);
        if (e == p)
            return -1;
        p = e;
    }
    while (*p == ' ' || *p == '\n' || *p == '\r')
        p++;
    return *p ? -1 : 0;
}

int main(int argc, char **argv)
{
    static char line[4096];
    unsigned int in[NREG], want[NREG], word;
    char name[32], what[32];
    struct av_vstate s;
    long plant = -1;
    int n = 0, taken = 0, equal = 0, bad = 0, have_in = 0, i, j, k, off;
    FILE *f;

    if (argc == 4 && strcmp(argv[2], "-plant") == 0)
        plant = atol(argv[3]);
    else if (argc != 2) {
        fprintf(stderr, "usage: rsvcheck FILE [-plant K]\n");
        return 2;
    }
    f = fopen(argv[1], "r");
    if (!f) { perror(argv[1]); return 2; }
    printf("rsvcheck format 1\n");
    if (plant >= 0)
        printf("# self-test: one bit of record %ld's expected registers flipped\n", plant);
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "in ", 3) == 0) {
            if (read_regs(line + 3, in) != 0) { printf("bad line: in\n"); bad++; }
            else have_in = 1;
            continue;
        }
        if (strncmp(line, "norec", 5) == 0) { printf("G5 did not run: %s", line); bad++; continue; }
        if (strncmp(line, "rec ", 4) != 0)
            continue;
        if (!have_in || sscanf(line, "rec %x %31s %31s %n", &word, name, what, &off) != 3 ||
            read_regs(line + off, want) != 0) {
            printf("bad line %d\n", n);
            bad++;
            continue;
        }
        if (n == plant)
            want[3 * 4 + 3] ^= 1;   /* v3, word 3, bit 31 */
        for (i = 0; i < 32; i++)
            for (j = 0; j < 4; j++)
                s.vr[i][j] = in[i * 4 + j];
        s.vscr = in[128];
        k = av_emu(word, &s);
        if (k != AV_EMU_DONE) {
            printf("%-8s %-6s 0x%08X refused by the emulator\n", name, what, word);
            bad++;
        } else {
            int d = 0;
            taken++;
            for (i = 0; i < 32; i++)
                for (j = 0; j < 4; j++)
                    if (s.vr[i][j] != want[i * 4 + j]) {
                        if (d < 4)
                            printf("%-8s %-6s 0x%08X v%d word %d: emulator %08X G5 %08X\n",
                                   name, what, word, i, j, s.vr[i][j], want[i * 4 + j]);
                        d++;
                    }
            if (s.vscr != want[128]) {
                printf("%-8s %-6s 0x%08X VSCR: emulator %08X G5 %08X\n", name, what, word, s.vscr, want[128]);
                d++;
            }
            if (d) bad++;
            else equal++;
        }
        n++;
    }
    fclose(f);
    printf("rsvcheck words=%d taken=%d equal=%d bad=%d\n", n, taken, equal, bad);
    return bad || n == 0 ? 1 : 0;
}
