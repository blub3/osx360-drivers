/*
 * xenos_staged_tests.h
 * libxenos: ports of ChatGPT's batched tests (GPU plan step 2.2). They passed on hardware over 1,000 seeds
 * each (2026-11-30) and are part of xenos_tests; this list lets xenos-test staged run them over a range
 * of seeds. New tests that have not run on hardware go here first and stay out of xenos_tests.
 */

#ifndef xenos_staged_tests_h
#define xenos_staged_tests_h

#include "xenos_tests.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t xenos_build_Blend(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Blend(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Scissor(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Scissor(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Stencil(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Stencil(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_ScissorStencil(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_ScissorStencil(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Depth(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Depth(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_RenderTexture(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_RenderTexture(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Bilinear(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Bilinear(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Mipmap(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Mipmap(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Trilinear(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Trilinear(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Aniso(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Aniso(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);

extern const XenosTest xenos_staged_tests[];
extern const uint32_t xenos_staged_test_count;

#ifdef __cplusplus
}
#endif

#endif
