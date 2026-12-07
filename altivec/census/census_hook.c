/*
 * The census's trap hook (perfTrapHook; trap() calls it first, trap.c:138-139),
 * for the kext and for the host test (hooktest.c). Plain C, no includes but
 * census.h, no privileged instruction: AVCensus.cpp's cs_arm and cs_disarm do
 * the interrupts, the barriers and MSR[VEC]; cs_hook_set and cs_hook_clear
 * write the hook word, so that the host test sees what they write.
 *
 * Armed for the words lo .. hi - 4 (one probed word, or a window of the cost
 * group). A trap of an armed word in supervisor mode is the census's: the
 * earlier hook (XenonPlatform's, cs_hook_prev, if not 0) is asked first;
 * success means it emulated the word and stepped SRR0 itself ("emulated");
 * failure means the census catches it as before: SRR0 + 4 ("trap"). Every
 * other trap goes to the earlier hook, or fails if there is none, so the
 * census takes nothing away from it and a word it refuses never panics.
 * With cs_hook_prev 0 this is the census of 2026-12-07 09:21.
 */
#include "census.h"

#define kTrapSuccess  0         /* KERN_SUCCESS */
#define kTrapFailure  5         /* KERN_FAILURE */
#define kMSRPr        0x00004000u

/* struct savearea (osfmk/ppc/savearea.h, xnu-792.24.17): 64-bit fields, low word at +4. */
#define kSaveSRR0Low  0x184
#define kSaveSRR1Low  0x18C
#define kSaveExc      0x1B8

typedef int (*cs_hook_fn)(int trapno, void *ssp, unsigned int dsisr, unsigned long long dar);

volatile unsigned int *cs_hook_ptr;
volatile unsigned int  cs_hook_prev;

static volatile unsigned int lo, hi, nemul, ncaught, nfirst, first_trapno, first_srr1;

int cs_hook(int trapno, void *ssp, unsigned int dsisr, unsigned long long dar)
{
    volatile unsigned char *s = (volatile unsigned char *) ssp;
    unsigned int srr0 = *(volatile unsigned int *) (s + kSaveSRR0Low);
    unsigned int srr1 = *(volatile unsigned int *) (s + kSaveSRR1Low);
    unsigned int exc  = *(volatile unsigned int *) (s + kSaveExc);
    cs_hook_fn prev = (cs_hook_fn) cs_hook_prev;

    if ((hi == 0) || (srr0 < lo) || (srr0 >= hi) || (srr1 & kMSRPr) || (exc != (unsigned int) trapno))
        return prev ? prev(trapno, ssp, dsisr, dar) : kTrapFailure;
    if (!nfirst) {
        nfirst = 1;
        first_trapno = (unsigned int) trapno;
        first_srr1 = srr1;
    }
    if (prev && prev(trapno, ssp, dsisr, dar) == kTrapSuccess) {
        nemul++;
        return kTrapSuccess;
    }
    ncaught++;
    *(volatile unsigned int *) (s + kSaveSRR0Low) = srr0 + 4;
    return kTrapSuccess;
}

void cs_hook_set(const unsigned int *word, unsigned int nwords)
{
    nemul = ncaught = nfirst = first_trapno = first_srr1 = 0;
    lo = (unsigned int) word;
    hi = lo + 4 * nwords;
    *cs_hook_ptr = (unsigned int) &cs_hook;     /* last: the range is set before the hook is in */
}

int cs_hook_clear(unsigned int *trapno, unsigned int *srr1)
{
    *cs_hook_ptr = cs_hook_prev;                /* first: the earlier word back (0 without a chain) */
    hi = lo = 0;
    *trapno = first_trapno;
    *srr1 = first_srr1;
    return ncaught ? 1 : nemul ? 2 : 0;
}

void cs_hook_counts(unsigned int *emulated, unsigned int *caught)
{
    *emulated = nemul;
    *caught = ncaught;
}
