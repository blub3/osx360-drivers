/*
 * fastcopy.h: memory copy and fill for the Xenon under Tiger (altivec/copybench, AV-8 / CP-7).
 * User space; Tiger itself is not changed. Two files with it: fastcopy.c and fastcopy-ppc.s (assemble with
 * -force_cpusubtype_ALL). Measured and checked by copybench on the G5 and the Xbox (RESULTS.md).
 * For the Xenon only: on a processor with a vector unit (the G5) the system's memcpy and memset are faster.
 *
 * fastcopy:     memcpy's meaning (no overlap). It touches only the source (dcbt) and never clears or touches
 *               a destination line, so the destination may be cached or write-combined (picture memory).
 *               Whether it is faster than memcpy into write-combined memory is for the caller to measure.
 * fastfill:     memset's meaning. For a destination in ordinary, cached memory: it clears lines with the
 *               system's bzero (dcbz128), which must never be used on memory that is not cached.
 * fastfill_nc:  memset's meaning with stores only (no dcbz), for any destination. Its byte loops must stay
 *               loops: a compiler that turns them into a memset call (GCC 4.6 and later can) would bring
 *               bzero's dcbz back; build with -fno-builtin or check.
 */
#ifndef FASTCOPY_H
#define FASTCOPY_H
#include <stddef.h>

void fastcopy(void *dst, const void *src, size_t n);
void fastfill(void *dst, int c, size_t n);
void fastfill_nc(void *dst, int c, size_t n);

#endif
