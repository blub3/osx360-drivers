/*
 * xenos_gld.h
 * XenosGLD: what is known of Tiger's GLD interface (10.4.11, docs/gpu-tiger-gl-stack.md). The sizes and
 * offsets are checked at compile time; they hold for 32-bit PowerPC only.
 */

#ifndef xenos_gld_h
#define xenos_gld_h

#include <stddef.h>
#include <stdint.h>

enum {
  kGLDVersionMajor = 2,              /* GLEngine rejects a GLD with any other version */
  kGLDVersionMinor = 4,
  kGLDVersionRevision = 11,
  kGLDSoftwareRenderer = 0x0200,     /* GLEngine keeps ID & 0xff00 and rejects a second GLD with the same */
  kGLDBadDisplay = 0x2719,           /* GLEngine skips a GLD whose gldGetRendererInfo returns this */
  kGLDBadPixelFormat = 0x2712,
  kGLDAttributeWords = 48            /* the stock chooser reads no more */
};

/* gldGetRendererInfo fills it. */
typedef struct {
  uint32_t next;                     /* set by GLEngine */
  uint32_t renderer;
  uint32_t flags;                    /* 0x1000 is the only bit decoded */
  uint32_t bufferModes;
  uint32_t colorModes;
  uint32_t accumModes;
  uint32_t depthModes;
  uint32_t stencilModes;
  uint16_t unknown20[5];
  uint8_t unknown2a, unknown2b;
  uint32_t unknown2c;
  uint32_t videoMemory;              /* bytes (CGL passes it through; CoreGraphics' check is >= 16, plain) */
  uint32_t textureMemory;            /* bytes, as CGL passes it through */
} XenosGLDRendererInfo;

/* A list of them comes from gldChoosePixelFormat. */
typedef struct {
  uint32_t next;                     /* the next record, or 0 */
  uint32_t renderer;
  uint32_t flags;
  uint32_t bufferModes;
  uint32_t colorMode;
  uint32_t accumMode;
  uint32_t depthMode;
  uint32_t stencilMode;
  uint16_t unknown20;
  uint16_t auxBuffers;               /* attribute 7 is stored here */
  uint8_t unknown24[12];
  uint32_t displayMask;
} XenosGLDPixelFormat;

#define XENOS_GLD_CHECK(name, condition) typedef char xenos_gld_check_##name[(condition) ? 1 : -1]
XENOS_GLD_CHECK(info_size, sizeof(XenosGLDRendererInfo) == 56);
XENOS_GLD_CHECK(info_short, offsetof(XenosGLDRendererInfo, unknown20) == 0x20);
XENOS_GLD_CHECK(info_byte, offsetof(XenosGLDRendererInfo, unknown2a) == 0x2a);
XENOS_GLD_CHECK(info_video, offsetof(XenosGLDRendererInfo, videoMemory) == 0x30);
XENOS_GLD_CHECK(format_size, sizeof(XenosGLDPixelFormat) == 52);
XENOS_GLD_CHECK(format_color, offsetof(XenosGLDPixelFormat, colorMode) == 0x10);
XENOS_GLD_CHECK(format_aux, offsetof(XenosGLDPixelFormat, auxBuffers) == 0x22);
XENOS_GLD_CHECK(format_mask, offsetof(XenosGLDPixelFormat, displayMask) == 0x30);

enum {
#define GLD_EXPORT(name) kGLD_##name,
#include "gld_exports.def"
#undef GLD_EXPORT
  kGLDExports
};
XENOS_GLD_CHECK(exports, kGLDExports == 63);

typedef uint32_t (*XenosGLDFunction)(uint32_t, uint32_t, uint32_t, uint32_t,
                                     uint32_t, uint32_t, uint32_t, uint32_t);

/* Called by gld_stubs.s with the saved r3 to r10 and the caller's return address; returns the function to
   run: the stock one, a wrapper that also logs the result, or one that refuses. */
XenosGLDFunction xenos_gld_enter(uint32_t index, const uint32_t *args, uint32_t caller);

#endif
