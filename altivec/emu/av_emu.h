/*
 * av_emu: an emulator for the AltiVec instructions that the Xbox 360's
 * processor may lack (task AV-4). Exact to the bit, including VSCR[SAT].
 *
 * Written to run later in the kernel, on the illegal instruction trap: plain
 * C, no includes, no vector types, no floating point, no 64-bit division, no
 * library calls. The emulator decodes the instruction word itself.
 *
 * The set (VMX128-SOURCES.md, every instruction a source names as missing or
 * not implemented):
 *   the 22 of the GCC post: vmuloub vmulouh vmulosb vmulosh vmuleub vmuleuh
 *     vmulesb vmulesh vsum4ubs vsum4shs vsum2sws vsum4sbs vsumsws vmhaddshs
 *     vmhraddshs vmladduhm vmsumubm vmsummbm vmsumuhm vmsumuhs vmsumshm vmsumshs
 *   the ones in doubt: mfvscr mtvscr vaddcuw vsubcuw vpkpx vupkhpx vupklpx
 *   the data stream instructions dst(t) dstst(t) dss(all): no change of state
 *
 * Source of every encoding and every result: chapter 6 of the "AltiVec
 * Technology Programming Environments Manual" (the pages are in
 * instructions.tsv). One thing is measured on the G5 and not read: mtvscr
 * keeps only the bits NJ and SAT (LOG.md, AV-1).
 */
#ifndef AV_EMU_H
#define AV_EMU_H

/*
 * The vector state. vr[n][0] is the most significant word of register n
 * (its bytes 0 to 3, element 0 in the manual's numbering), vr[n][3] the least
 * significant. On a big-endian PowerPC this is the image that stvx stores.
 * vscr is the 32-bit VSCR, the word that mfvscr puts into bits 96 to 127.
 */
struct av_vstate {
    unsigned int vr[32][4];
    unsigned int vscr;
};

#define AV_VSCR_NJ   0x00010000u
#define AV_VSCR_SAT  0x00000001u

#define AV_EMU_DONE      0   /* emulated: the state is changed, the caller steps past the word */
#define AV_EMU_NOT_MINE  (-1) /* not in the set: state unchanged (reserved fields are ignored, as on the G5) */

/* Emulates one instruction word. */
int av_emu(unsigned int insn, struct av_vstate *s);

/* The mnemonic of a word av_emu would emulate, or 0. For logs and tests. */
const char *av_emu_name(unsigned int insn);

#endif
