/*
 * xenos_2d_probe.h
 * libxenos: probes for the hang of the faded copy (GPU plan step 4.3 g1b, docs/gpu-driver-plan.md). Each draws one
 * 64 x 64 copy between two tiled surfaces with one thing more than an ordinary copy has. Portable C99.
 */
#ifndef xenos_2d_probe_h
#define xenos_2d_probe_h
#include "xenos_2d.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  const char *name;
  uint32_t psConst;                  /* SQ_PS_CONST before the copy, 0: not written; put back to 0x000E0120 at the end */
  uint32_t constants;                /* ALU constants written: first one, 0: none */
  uint32_t count;                    /* how many (1 or 16) */
  uint32_t lastWord;                 /* of the pixel shader: E2 copy, E1 r0 * r0, A1 r0 * c0 */
  int exact;                         /* the result is known: every pixel is compared */
} Xenos2DProbe;

enum { XENOS_2D_PROBES = 9, XENOS_2D_PROBE_FACTOR = 192 };   /* constants are XENOS_2D_PROBE_FACTOR / 255 */
extern const Xenos2DProbe xenos_2d_probes[XENOS_2D_PROBES];
/* Emits the probe's own part, in place of the texture pixel shader of an ordinary copy. */
void xenos_2d_probe_shader(XenosCmd *cmd, const Xenos2DProbe *probe);
void xenos_2d_probe_end(XenosCmd *cmd, const Xenos2DProbe *probe);
/* What the pixel should be, where exact. */
uint32_t xenos_2d_probe_pixel(const Xenos2DProbe *probe, uint32_t source);

/* The probe xenos_2d_record draws its next copies with, NULL (always outside xenos-test probe2d): none. */
extern const Xenos2DProbe *xenos_2d_probe;

#ifdef __cplusplus
}
#endif
#endif
