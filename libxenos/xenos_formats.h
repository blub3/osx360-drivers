/*
 * xenos_formats.h
 * libxenos: probing how the GPU reads pixel formats (GPU plan step 2.5 part 2). Linear textures in CPU memory.
 */

#ifndef xenos_formats_h
#define xenos_formats_h

#include <stdint.h>
#include "xenos_cmd.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { XENOS_PROBE_SIDE = 256, XENOS_PROBE_PIXELS = XENOS_PROBE_SIDE * XENOS_PROBE_SIDE };
enum { XENOS_PROBE_8888 = 0, XENOS_PROBE_565, XENOS_PROBE_1555, XENOS_PROBE_KINDS };

typedef struct {
  uint32_t gpu;                      /* one allocation, 4 KiB aligned */
  volatile uint32_t *cpu;
} XenosProbeMemory;
enum { XENOS_PROBE_BYTES = 0xA0000, XENOS_PROBE_COMMANDS = 0x8000, XENOS_PROBE_COMMAND_WORDS = 2048 };

/* The texture's data for a kind: 16-bit, every value once (order 0: ascending, else shuffled by the number); 8888: random
   words from the number. Two 16-bit texels per big-endian word. */
void xenos_probe_write(const XenosProbeMemory *m, uint32_t kind, uint32_t order);
/* Texel value number i of the data (16 or 32 bits). */
uint32_t xenos_probe_value(uint32_t kind, uint32_t order, uint32_t i);
/* One batch: byte order 0 to 3, swizzle: component (0 X, 1 Y, 2 Z, 3 W, 4 zero, 5 one) for R, G, B, A. Words, 0 on overflow. */
uint32_t xenos_probe_build(const XenosProbeMemory *m, uint32_t kind, uint32_t endian, const uint32_t swizzle[4], XenosCmd *cmd);
/* Word of pixel i in the resolved picture, counted from the memory's start. */
uint32_t xenos_probe_result_word(uint32_t i);
/* The ARGB a CPU conversion gives for a texel value: version 0 rounded, 1 bits repeated (16-bit kinds); 8888 is itself. */
uint32_t xenos_probe_convert(uint32_t kind, uint32_t value, int version);

#ifdef __cplusplus
}
#endif

#endif
