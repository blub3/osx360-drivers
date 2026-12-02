/*
 * xenos_gld_cpu.h
 * XenosGLD: GLEngine's state and vertices (as measured in g1a and r3a, xenos_gld_state.h) made into the CPU path's state
 * (xenos_cpu_draw.h), for "GPU alone" (GPU plan step 4.3, r3c). Pure C99; reads through bytes, big endian.
 */
#ifndef xenos_gld_cpu_h
#define xenos_gld_cpu_h
#include "xenos_cpu_draw.h"
#include "xenos_gld_state.h"

/* Offsets of r3a (docs/gpu-tiger-gl-stack.md, "More of the state, measured"). */
enum {
  XGC_UNIT_COLOR = 0x31c4, XGC_UNIT_LOD = 0x3200, XGC_ALPHA_REF = 0x2d60, XGC_ALPHA_FUNC = 0x2d64,
  XGC_T_WRAP_S = 0x44, XGC_T_WRAP_T = 0x46, XGC_T_MIN = 0x4a, XGC_T_MAG = 0x4c, XGC_V_TEX1 = 0x90, XGC_V_TEX2 = 0xa0,
  /* r3d (gl-prog): GL_FRAGMENT_PROGRAM_ARB enabled, a bit of a byte */
  XGC_FRAGMENT_PROGRAM = 0x430c, XGC_FRAGMENT_PROGRAM_ON = 0x01
};

/* The state of a drawing: `state` is GLEngine's (0x8000 bytes readable), `containers[u]` its container of unit u's
   rectangle texture (NULL if none). Returns XCD_OK or why the CPU path cannot draw it (a fragment program before any other
   reason); *out is filled either way. */
XenosCpuReason xenos_gld_read_cpu(const uint8_t *state, const uint8_t *const containers[XCD_UNITS], XenosCpuState *out);
/* A vertex of 256 bytes. */
void xenos_gld_read_cpu_vertex(const uint8_t *vertex, XenosCpuVertex *out);
#endif
