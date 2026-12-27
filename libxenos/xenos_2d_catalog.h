/*
 * xenos_2d_catalog.h
 * libxenos: the 2D tests of the catalog (GPU plan step 2.5): Copy and Overlapping copy. Copy in tiles is a driver test.
 */

#ifndef xenos_2d_catalog_h
#define xenos_2d_catalog_h

#include "xenos_tests.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t xenos_build_Copy2D(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Copy2D(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Scroll2D(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Scroll2D(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);

/* C-07, the compositor group (2026-12-04): the operation classes the compositor draws with, each against xenos_2d_cpu with
   D-01's tolerances: fills (exact), blended fills and copies (straight and premultiplied, 1), faded copies (2; xenos_2d_allow_fade
   on for the test only), stretched copies (C2, nearest and bilinear: 8 against GL's rule, the texture unit's 6-bit weights), and
   copies from the linear source formats ARGB, BGRA, RGB 565, XRGB 1555 (exact). */
uint32_t xenos_build_Fill2D(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Fill2D(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_BlendFill2D(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_BlendFill2D(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_BlendCopy2D(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_BlendCopy2D(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Fade2D(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Fade2D(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Stretch2D(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Stretch2D(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Formats2D(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Formats2D(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);

/* The colour a picture starts with: which 0 the destination, 1 the source. 4 x 4 blocks of colour, pixel x, y of a side. */
uint32_t xenos_2d_pattern(uint32_t seed, uint32_t which, uint32_t x, uint32_t y);

#ifdef __cplusplus
}
#endif

#endif
