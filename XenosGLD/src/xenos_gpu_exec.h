/* xenos_gpu_exec.h: draws the layers of an update with the GPU (libxenos, XenosGPU's client), for xenos_gld_display.c. */
#ifndef xenos_gpu_exec_h
#define xenos_gpu_exec_h
#include "xenos_display.h"
/* Draws the layers over before into out (both width x height). XD_GPU_*; refused: nothing was lost, the software picture is
   right; lost: the GPU does not answer. Opens the client and its memory at the first call. */
int xenos_gpu_exec(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height,
                   uint32_t *out);
/* G4d only. Draw one opaque-based 1080p frame and ask the kernel to show it after its final fence. */
int xenos_gpu_exec_scanout(const XenosDisplayLayer *layers, uint32_t count, uint32_t *fence);
int xenos_gpu_exec_scanout_release(void);
/* Seed from the live desktop, then draw selected layers at their screen origins before show. */
int xenos_gpu_exec_live_seed(void);
int xenos_gpu_exec_live_second_armed(void);
int xenos_gpu_exec_live_draw(const XenosDisplayLayer *layer, uint32_t x, uint32_t *fence);
int xenos_gpu_exec_live_show(uint32_t fence);
/* E-03 and B-03 (roadmap): a kept composite surface (tiled 32-bit ARGB, width x height) that updates are drawn into at their
   place without a picture from before and without readback. standIn: also a second surface in the scanout's byte order that
   xenos_gpu_exec_screen_present_standin copies damaged rectangles into (E-03's stand-in for the kernel's present). */
int xenos_gpu_exec_screen_open(uint32_t width, uint32_t height, int standIn);
int xenos_gpu_exec_screen_compose(const XenosDisplayLayer *layers, uint32_t count, uint32_t originX, uint32_t originY,
                                  uint32_t *fence);
/* r: left, top, right, bottom (exclusive), grown to whole blocks of 8 x 8 and clipped to width x height */
void xenos_gpu_exec_present_rect(uint32_t r[4], uint32_t width, uint32_t height);
int xenos_gpu_exec_screen_present_standin(const uint32_t damage[4], uint32_t *fence);
int xenos_gpu_exec_screen_read(int standIn, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t *out);
void xenos_gpu_exec_end(void);
extern double xenos_gpu_exec_seconds[3];   /* copying in, the GPU, reading back: the sum of all calls */
extern int xenos_gpu_exec_cached;          /* h6: 1 if the last xenos_gpu_exec read back through the cached target */
#endif
