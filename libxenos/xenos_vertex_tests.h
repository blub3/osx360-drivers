/*
 * xenos_vertex_tests.h
 * libxenos: tests with position and colour in each vertex (GPU plan step 2.2). See xenos_vertex_tests.c.
 */

#ifndef xenos_vertex_tests_h
#define xenos_vertex_tests_h

#include "xenos_tests.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The vertex-colour shader pair (position and colour from each vertex, 32 bytes) with the colour and depth draw mode,
   and XenosGPU's display shaders for resolves. */
void xenos_vertex_color_shaders(XenosCmd *cmd);
void xenos_display_shaders(XenosCmd *cmd);

uint32_t xenos_build_VertexColor(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_VertexColor(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_DepthTriangles(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_DepthTriangles(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_AlphaTriangles(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_AlphaTriangles(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_TexturePass(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_TexturePass(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Overlap(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Overlap(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Moving(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Moving(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Indexed(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Indexed(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);

#ifdef __cplusplus
}
#endif

#endif
