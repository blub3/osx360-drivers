/*
 * xenos_shader.h
 * libxenos: shader binaries (GPU plan step 2.1).
 */

#ifndef xenos_shader_h
#define xenos_shader_h

#include "xenos_cmd.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { XENOS_SHADER_VERTEX = 0, XENOS_SHADER_PIXEL = 1 };

typedef struct {
  uint32_t kind, count;              /* XENOS_SHADER_*, microcode words */
  const uint32_t *words;
} XenosShader;

/* XenosGPU's display shaders (position and one UV pair; texture fetch slot 0). */
extern const XenosShader xenos_shader_display_vs, xenos_shader_texture_ps, xenos_shader_texture_explicit_ps;
extern const XenosShader xenos_shader_faded_ps;            /* the explicit one times pixel shader constant 0 */
/* SQ_PROGRAM_CNTL for the display pair. */
enum { XENOS_PROGRAM_DISPLAY = 0x10030002 };

/* 1 if the microcode passes XenosGPU's shader check (no memory export, loops, calls or jumps). */
int xenos_shader_valid(const XenosShader *shader);
/* IM_LOAD_IMMEDIATE; returns 0 without writing if the shader is not valid. */
int xenos_shader_load(XenosCmd *cmd, const XenosShader *shader);
void xenos_shader_program(XenosCmd *cmd, uint32_t programControl);      /* SQ_PROGRAM_CNTL */

#ifdef __cplusplus
}
#endif

#endif
