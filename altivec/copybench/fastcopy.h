/*
 * fastcopy.h: memory copy and fill for the Xenon under Tiger (altivec/copybench, AV-8 / CP-7).
 * User space; Tiger itself is not changed. Two files with it: fastcopy.c and fastcopy-ppc.s (assemble with
 * -force_cpusubtype_ALL). Measured and checked by copybench on the G5 and the Xbox (RESULTS.md).
 *
 * fastcopy:     memcpy's meaning (no overlap). For a destination in ordinary, cached memory.
 * fastcopy_nc:  the same for a destination that may be write-combined or not cached (picture memory): it
 *               touches only the source and never clears or touches a destination line. Whether it is faster
 *               than memcpy into such memory is for the caller to measure.
 * fastfill:     memset's meaning. For a destination in ordinary, cached memory: it clears lines with the
 *               system's bzero (dcbz128), which must never be used on memory that is not cached.
 * fastfill_nc:  memset's meaning with stores only (no dcbz), for any destination.
 */
#ifndef FASTCOPY_H
#define FASTCOPY_H
#include <stddef.h>

void fastcopy(void *dst, const void *src, size_t n);
void fastcopy_nc(void *dst, const void *src, size_t n);
void fastfill(void *dst, int c, size_t n);
void fastfill_nc(void *dst, int c, size_t n);

#endif
