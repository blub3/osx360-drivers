/*
 * xenon_hw_obs.c: the hang watch's observer (d19, platform, 2026-12-10; xenon_hw.h, docs/platform-log.md
 * "d19, the observer"). It runs on a hardware thread that Tiger never runs, in real mode (the MSR XeLL
 * left on its waiting threads), from a copy at XHW_OBS_CODE made when the observer is armed. So this
 * file holds no data, no string, no table and no call: every helper is inlined, every address and the
 * layout (the fixed text and the value slots, made by xhw_obs_layout at the arm) come from the block
 * (struct xhw_obs), and the build checks that its object file has no relocation
 * (docs/platform-log.md, the build). It reads words, and writes only its own block, its rows of the
 * scanout and, to stop, its mailbox word. It takes no lock, sends no interrupt and touches no other
 * thread's register. Its thread priority is the one the release loop left (no priority instruction
 * here). The host test compiles it with XHW_HOST_TEST and calls xhw_obs_pass.
 *
 * Its rows (720p, 156 columns), from the top (d20):
 *   0: "o<PIR> n <passes> t <time base> r <spins in the last pass> <spins in the first> f <stood>"
 *      then "L <0x5180>/<pass of its last change>" and "1".."3" for the named words, 16 columns each,
 *      "h <PIR><p|v>" the lock word's holder ('-' free, '?' no slot's per_proc), d22: then its lock mark's
 *      place and stage ('-' '-' without a mark; xenon_hw.h XHW_LM_MARKED), "p <phase>";
 *   1 to 3: logical processor 0 to 2: its PIR ('-' until known), "d" decrementers, "i" idle spins
 *      begun, "s" the SIGP word (per_proc +0x80), "k" the SIGP kind (+0x84), each "<value>/<pass of
 *      its last change>", then its five latest decrementer samples, newest first, "k" or "u" and SRR0.
 * A value that changed in the latest pass is green; the others white; "f" is red in a pass that ended
 * because the time base stood. The phase cell is drawn and flushed before each step: 'w' the stop
 * check and the wait, 'a' the words, 'b' the processors' words, 'c' the samples, 'd' the drawing.
 */
#include "xenon_hw.h"

#ifdef XHW_HOST_TEST
#define OBS_INLINE static
#else
#define OBS_INLINE static inline __attribute__((always_inline))
#endif

OBS_INLINE unsigned int obs_ld(unsigned long pa)
{
    return *(volatile unsigned int *) pa;
}

/* d20: a physical address read at run time (a per_proc's), as a pointer: itself in the kernel. */
#ifdef XHW_HOST_TEST
unsigned long xhw_obs_host_base;
#define OBS_RT(pa) (xhw_obs_host_base + (unsigned long) (pa))
#else
#define OBS_RT(pa) ((unsigned long) (pa))
#endif

OBS_INLINE void obs_flush(unsigned long pa)
{
#ifndef XHW_HOST_TEST
    __asm__ volatile ("dcbf 0,%0" : : "r" (pa) : "memory");
#else
    (void) pa;
#endif
}

OBS_INLINE void obs_sync(void)
{
#ifndef XHW_HOST_TEST
    __asm__ volatile ("sync" ::: "memory");
#endif
}

/* xhw_obs_tiled (xenon_hw.c), inlined: no call may leave the copy. */
OBS_INLINE unsigned int obs_tiled(unsigned int x, unsigned int y, unsigned int width)
{
    return (((y >> 5) * 32 * width + ((x >> 5) << 10) + (x & 3) + ((y & 1) << 2) +
             (((x & 31) >> 2) << 3) + (((y & 31) >> 1) << 6)) ^ ((y & 8) << 2));
}

/* One cell: 16 rows of 8 pixels. A 128-byte line of the scanout holds 16 pixels of a row pair, so each
 * row pair of the cell is one line, flushed once both rows are written. */
OBS_INLINE void obs_glyph(struct xhw_obs *o, unsigned int row, unsigned int col, unsigned int ch, unsigned int fg)
{
    volatile unsigned int *fb = (volatile unsigned int *) o->fb;
    const unsigned char *g = (const unsigned char *) o->font + (ch & (XHW_OBS_GLYPHS - 1)) * 16;
    unsigned int x0 = 16 + col * 8, y0 = o->y[row], gy, gx, bits;

    for (gy = 0; gy < 16; gy++) {
        bits = g[gy];
        for (gx = 0; gx < 8; gx++) {
            fb[obs_tiled(x0 + gx, y0 + gy, o->width)] = ((bits & (1u << gx)) != 0) ? fg : o->c_back;
        }
        if ((gy & 1) != 0) {
            obs_flush(o->fb + 4 * obs_tiled(x0, y0 + gy, o->width));
        }
    }
}

OBS_INLINE void obs_note(struct xhw_obs *o, unsigned int f, unsigned int v)
{
    if (o->passes == 1 || v != o->val[f]) {
        o->val[f] = v;
        o->last[f] = o->passes;
    }
}

/* d20: the phase cell, drawn and flushed before a step, so that a standing screen names the step. */
OBS_INLINE void obs_phase(struct xhw_obs *o, unsigned int ch)
{
    o->phase = ch;
    if (XHW_OBS_PHASE_COL < o->columns) {
        obs_glyph(o, 0, XHW_OBS_PHASE_COL, ch, o->c_fg[XHW_OBS_C_LABEL]);
    }
    obs_sync();
}

/* One step of a pass (d20: the pass of d19 cut at its phases; xhw_obs_main runs step 0, the wait, itself):
 *   1 ('a'): the counters and the words;
 *   2 ('b'): per slot, its PIR, its per_proc (PerProcTable), d, i, s, k; the lock word's holder;
 *   3 ('c'): per slot, its five latest samples;
 *   4 ('d'): the cells from the template and the slots (the layout Tiger made at the arm,
 *      xhw_obs_layout), then the cells that differ from what was drawn (all of them at a full redraw).
 * One drawing site, loops only: the code stays small without calls. */
OBS_INLINE void obs_step(struct xhw_obs *o, unsigned int step, unsigned int tb, unsigned int spins,
                         unsigned int frozen)
{
    unsigned int i, k, f, t, e, r, c, d, n, colour, full, ch, v, pir, pa, va, hold, holdk;
    unsigned long sa;
    struct xhw_obs_slot *sl;

    if (step == 1) {
        o->passes = o->passes + 1;
        o->tb = tb;
        o->rate = spins;
        if (o->passes == 1) {
            o->rate0 = spins;
        }
        if (frozen != 0) {
            o->frozen = o->frozen + 1;
        }
        for (k = 0; k < o->nwords && k < XHW_OBS_WORDS; k++) {
            obs_note(o, k, (o->word[k] != 0) ? obs_ld(o->word[k]) : 0);
        }
        o->v[XHW_OBS_V_PASSES] = o->passes;
        o->v[XHW_OBS_V_TB]     = tb;
        o->v[XHW_OBS_V_RATE]   = spins;
        o->v[XHW_OBS_V_RATE0]  = o->rate0;
        o->v[XHW_OBS_V_FROZEN] = o->frozen & 0xFF;
        o->v[XHW_OBS_V_FROZE]  = (frozen != 0) ? 1 : 0;
    } else if (step == 2) {
        hold = '-';
        holdk = ' ';
        if (o->nwords != 0 && o->val[0] != 0) {
            hold = '?';
        }
        for (i = 0; i < o->ncpu && i < XHW_OBS_CPUS; i++) {
            f = XHW_OBS_WORDS + XHW_OBS_CPU_FIELDS * i;
            pir = (o->pirw[i] != 0) ? obs_ld(o->pirw[i]) : XHW_MAX_CPUS;
            if (pir >= XHW_MAX_CPUS) {
                pir = XHW_MAX_CPUS;
            }
            o->pirs[i] = pir;
            o->v[XHW_OBS_V_PIRC + i] = (pir < XHW_MAX_CPUS) ? '0' + pir : '-';
            /* The per_proc: PerProcTable[i] holds its page's physical address (+4, the low word of
             * ppe_paddr, cpu_per_proc_register) and its virtual address (+0xC, ppe_vaddr). */
            pa = 0;
            va = 0;
            if (o->ppe[i] != 0) {
                pa = obs_ld(o->ppe[i] + 4);
                va = obs_ld(o->ppe[i] + 12);
                pa = (pa != 0 && va != 0) ? ((pa & 0xFFFFF000u) | (va & 0xFFFu)) : 0;
                if (pa >= o->phys_limit || (pa & 3) != 0) {
                    pa = 0;
                }
            }
            o->ppa[i] = pa;
            o->ppv[i] = va;
            obs_note(o, f,     (o->dec[i] != 0) ? obs_ld(o->dec[i]) : 0);
            obs_note(o, f + 1, (pir < XHW_MAX_CPUS && o->idlep[pir] != 0) ? obs_ld(o->idlep[pir]) : 0);
            obs_note(o, f + 2, (pa != 0) ? obs_ld(OBS_RT(pa + XHW_OBS_PP_SIGP)) : 0);
            obs_note(o, f + 3, (pa != 0) ? obs_ld(OBS_RT(pa + XHW_OBS_PP_KIND)) : 0);
            /* d22: the page of the lock word names the holder; its low 12 bits may carry a mark. */
            if (hold == '?' && pir < XHW_MAX_CPUS) {
                if (pa != 0 && (o->val[0] & 0xFFFFF000u) == (pa & 0xFFFFF000u)) {
                    hold = '0' + pir;
                    holdk = 'p';
                } else if (va != 0 && (o->val[0] & 0xFFFFF000u) == (va & 0xFFFFF000u)) {
                    hold = '0' + pir;
                    holdk = 'v';
                }
            }
        }
        o->v[XHW_OBS_V_HOLD]  = hold;
        o->v[XHW_OBS_V_HOLDK] = holdk;
        v = (o->nwords != 0) ? o->val[0] : 0;
        o->v[XHW_OBS_V_HOLDP] = XHW_LM_MARKED(v) ? '0' + ((v >> 4) & 0xFu) : '-';
        o->v[XHW_OBS_V_HOLDS] = XHW_LM_MARKED(v) ? '0' + (v & 0xFu) : '-';
        for (f = 0; f < XHW_OBS_FIELDS; f++) {
            o->v[XHW_OBS_V_VAL + f]  = o->val[f];
            o->v[XHW_OBS_V_LAST + f] = o->last[f] & 0xFFFF;
        }
    } else if (step == 3) {
        /* The ring: the latest sample and the four before it, newest first. */
        for (i = 0; i < o->ncpu && i < XHW_OBS_CPUS; i++) {
            t = o->val[XHW_OBS_WORDS + XHW_OBS_CPU_FIELDS * i];
            for (k = 0; k < XHW_OBS_RING; k++) {
                e = XHW_OBS_V_RING + 3 * (XHW_OBS_RING * i + k);
                sa = (t >= 1 + k) ? o->samp[i][(t - 1 - k) & (XHW_SAMPLES - 1)] : 0;
                o->v[e]     = (sa != 0) ? obs_ld(sa) : 0;
                o->v[e + 1] = (sa != 0) ? obs_ld(sa + 4) : 0;
                o->v[e + 2] = (sa != 0) ? 1 : 0;
            }
        }
    } else {
        full = (o->passes == 1 || (o->refresh != 0 && (o->passes & (o->refresh - 1)) == 0)) ? 1 : 0;
        if (full != 0) {
            o->full = o->full + 1;
        }
        for (r = 0; r < XHW_OBS_ROWS; r++) {
            for (c = 0; c < XHW_OBS_COLS; c++) {
                o->want[r][c] = o->tmpl[r][c];
            }
        }
        for (n = 0; n < o->nslots && n < XHW_OBS_SLOTS; n++) {
            sl = &o->slot[n];
            v = (sl->src < XHW_OBS_VALUES) ? o->v[sl->src] : 0;
            colour = XHW_OBS_C_TEXT;
            if (sl->how == XHW_OBS_HOW_NEW ||
                (sl->how == XHW_OBS_HOW_FIELD && sl->f < XHW_OBS_FIELDS && o->last[sl->f] == o->passes)) {
                colour = XHW_OBS_C_NEW;
            } else if (sl->how == XHW_OBS_HOW_ALARM && o->v[XHW_OBS_V_FROZE] != 0) {
                colour = XHW_OBS_C_ALARM;
            }
            if (sl->how == XHW_OBS_HOW_KU || sl->how == XHW_OBS_HOW_CHAR) {
                ch = v & 0x7F;
                if (sl->how == XHW_OBS_HOW_KU) {
                    ch = '-';
                    if (sl->src + 2 < XHW_OBS_VALUES && o->v[sl->src + 2] != 0) {
                        ch = ((o->v[sl->src + 1] & XHW_MSR_PR) != 0) ? 'u' : 'k';
                    }
                }
                if (sl->row < XHW_OBS_ROWS && sl->col < XHW_OBS_COLS) {
                    o->want[sl->row][sl->col] = (unsigned short) (ch | (XHW_OBS_C_LABEL << 8));
                }
                continue;
            }
            for (k = 0; k < sl->digits; k++) {
                d = (v >> (4 * (sl->digits - 1 - k))) & 0xF;
                ch = (d < 10) ? '0' + d : 'a' + d - 10;
                if (sl->row < XHW_OBS_ROWS && sl->col + k < XHW_OBS_COLS) {
                    o->want[sl->row][sl->col + k] = (unsigned short) (ch | (colour << 8));
                }
            }
        }

        /* The drawing; the phase cell is the observer's own (obs_phase). */
        for (r = 0; r < XHW_OBS_ROWS; r++) {
            for (c = 0; c < XHW_OBS_COLS && c < o->columns; c++) {
                if ((r == 0 && c == XHW_OBS_PHASE_COL) || (full == 0 && o->want[r][c] == o->shadow[r][c])) {
                    continue;
                }
                obs_glyph(o, r, c, o->want[r][c] & 0x7F, o->c_fg[(o->want[r][c] >> 8) & 3]);
                o->shadow[r][c] = o->want[r][c];
            }
        }
        obs_sync();
    }
}

#ifdef XHW_HOST_TEST

/* A pass without the wait: steps 1 to 4, each after its phase cell. */
void xhw_obs_pass(struct xhw_obs *o, unsigned int tb, unsigned int spins, unsigned int frozen)
{
    unsigned int step;

    for (step = 1; step <= 4; step++) {
        obs_phase(o, 'a' + step - 1);
        obs_step(o, step, tb, spins, frozen);
    }
}

#else

/* Entered from the stub with r1 on the observer's stack and r3 = the block. Step 0 is the stop check and
 * the wait, steps 1 to 4 the pass; each step after its phase cell (one drawing site each). */
void xhw_obs_main(struct xhw_obs *o)
{
    unsigned int t0, last, spins = 0, same, frozen = 0, now = 0, d, iv, lim, step;

    for (;;) {
        for (step = 0; step <= 4; step++) {
            obs_phase(o, (step == 0) ? 'w' : 'a' + step - 1);
            if (step != 0) {
                obs_step(o, step, now, spins, frozen);
                continue;
            }
            if (o->stop != 0) {
                /* Back to the waiting loop: the mailbox to 0 first, so the loop waits there. */
                *(volatile unsigned int *) o->mailbox = 0;
                __asm__ volatile ("sync\n\tmtctr %0\n\tbctr" : : "r" (o->loop) : "memory");
            }
            iv  = o->interval;
            lim = o->frozen_limit;
            /* Wait one interval of the time base, in registers only (no memory access, like the waiting
             * loop's one load), counting the reads; end early if the time base stood for lim reads. */
            __asm__ volatile (
                "   mftb    %[t0]\n"
                "   mr      %[last],%[t0]\n"
                "   li      %[spins],0\n"
                "   li      %[same],0\n"
                "   li      %[frz],0\n"
                "1: mftb    %[now]\n"
                "   addi    %[spins],%[spins],1\n"
                "   cmplw   %[now],%[last]\n"
                "   beq-    2f\n"
                "   mr      %[last],%[now]\n"
                "   li      %[same],0\n"
                "   subf    %[d],%[t0],%[now]\n"
                "   cmplw   %[d],%[iv]\n"
                "   blt+    1b\n"
                "   b       3f\n"
                "2: addi    %[same],%[same],1\n"
                "   cmplw   %[same],%[lim]\n"
                "   blt+    1b\n"
                "   li      %[frz],1\n"
                "3:\n"
                : [t0] "=&r" (t0), [last] "=&r" (last), [spins] "=&r" (spins), [same] "=&r" (same),
                  [frz] "=&r" (frozen), [now] "=&r" (now), [d] "=&r" (d)
                : [iv] "r" (iv), [lim] "r" (lim)
                : "cc");
        }
    }
}

/* Marks the end of xhw_obs_main's code for the copy (the build checks the order with nm). */
void xhw_obs_end(void)
{
}

#endif
