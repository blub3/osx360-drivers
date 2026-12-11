/*
 * xenos_quad_tests.h
 * libxenos: the App submission tests (GPU plan step 2.2). See xenos_quad_tests.c.
 */

#ifndef xenos_quad_tests_h
#define xenos_quad_tests_h

#include "xenos_tests.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t xenos_build_AppQuad(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_AppQuad(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_AppUpload(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_AppUpload(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_AppGeometry(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_AppGeometry(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_AppRotate(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_AppRotate(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_AppBatch(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_AppBatch(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);

#ifdef __cplusplus
}
#endif

#endif
