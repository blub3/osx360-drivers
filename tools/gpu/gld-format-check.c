/*
 * gld-format-check.c
 * Asks Apple's software renderer (GLDriver) directly, in this process only, which pixel formats it makes for
 * CoreGraphics' compositor list and for the list that the hybrid GLD asks instead, and whether CoreGraphics would
 * accept one (GPU driver plan step 4.2b, before the run in WindowServer). Creates no context, draws nothing,
 * needs no GLD of ours.   gld-format-check [GLDRIVER]
 *
 * Build (G5): gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot
 *   /Developer/SDKs/MacOSX10.4u.sdk -framework OpenGL -o gld-format-check tools/gpu/gld-format-check.c
 *   XenosGLD/src/xenos_gld_hybrid.c
 * Exit: 0 the original list gives no format and the replaced one at least one that fits, 1 otherwise, 2 the
 * renderer cannot be loaded.
 */

#include "../../XenosGLD/src/xenos_gld_hybrid.h"
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

typedef void (*Initialize)(const void *, const void *, uint32_t, uint32_t, uint32_t);
typedef uint32_t (*Version)(uint32_t *, uint32_t *, uint32_t *, uint32_t *);
typedef uint32_t (*Choose)(XenosGLDPixelFormat **, const uint32_t *);
typedef uint32_t (*Destroy)(XenosGLDPixelFormat *);
typedef uint32_t (*Info)(XenosGLDRendererInfo *, uint32_t);

static const uint32_t compositor[12] = {80, 20, 8, 21, 8, 22, 8, 12, 0, 13, 0, 0};
static const uint32_t displayMask = 1;

/* Returns how many formats fit (-1: the chooser failed). */
static int show(const char *name, Choose choose, Destroy destroy, const uint32_t *list) {
  XenosGLDPixelFormat *out = NULL, *f;
  uint32_t result = choose(&out, list), nodes = 0;
  int fits;
  if (result) {
    printf("%s: result 0x%x\n", name, (unsigned)result);
    return -1;
  }
  for (f = out; f && nodes < kXenosHybridNodes; f = (XenosGLDPixelFormat *)(uintptr_t)f->next, nodes++)
    printf("%s: format renderer 0x%x flags 0x%x colour 0x%x depth 0x%x stencil 0x%x aux %u mask 0x%x%s\n", name,
           (unsigned)f->renderer, (unsigned)f->flags, (unsigned)f->colorMode, (unsigned)f->depthMode,
           (unsigned)f->stencilMode, (unsigned)f->auxBuffers, (unsigned)f->displayMask,
           xenos_hybrid_format_fits(f, displayMask) ? " fits" : "");
  fits = (int)xenos_hybrid_prepare(out, displayMask, &nodes);
  printf("%s: %u formats, %d fit after the mask is set\n", name, (unsigned)nodes, fits);
  if (out)
    destroy(out);
  return fits;
}

int main(int argc, char **argv) {
  const char *path = argc > 1 ? argv[1]
      : "/System/Library/Frameworks/OpenGL.framework/Resources/GLDriver.bundle/GLDriver";
  void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
  Initialize initialize;
  Version version;
  Choose choose;
  Destroy destroy;
  Info info;
  XenosGLDRendererInfo record;
  uint32_t v[4] = {0, 0, 0, 0};
  int original, replaced;
  setvbuf(stdout, NULL, _IOLBF, 0);
  if (library == NULL) {
    printf("ERROR dlopen: %s\n", dlerror());
    return 2;
  }
  initialize = (Initialize)dlsym(library, "gldInitializeLibrary");
  version = (Version)dlsym(library, "gldGetVersion");
  choose = (Choose)dlsym(library, "gldChoosePixelFormat");
  destroy = (Destroy)dlsym(library, "gldDestroyPixelFormat");
  info = (Info)dlsym(library, "gldGetRendererInfo");
  if (!initialize || !version || !choose || !destroy || !info) {
    printf("ERROR a function is missing\n");
    return 2;
  }
  initialize(NULL, NULL, displayMask, 0, 0);
  printf("version %u: %u.%u.%u renderer 0x%x\n", (unsigned)version(&v[0], &v[1], &v[2], &v[3]), (unsigned)v[0],
         (unsigned)v[1], (unsigned)v[2], (unsigned)v[3]);
  memset(&record, 0, sizeof record);
  printf("renderer info 0x%x: flags 0x%x colours 0x%x depths 0x%x stencils 0x%x video memory %u bytes\n",
         (unsigned)info(&record, displayMask), (unsigned)record.flags, (unsigned)record.colorModes,
         (unsigned)record.depthModes, (unsigned)record.stencilModes, (unsigned)record.videoMemory);
  original = show("original", choose, destroy, compositor);
  replaced = show("replaced", choose, destroy, xenos_hybrid_stock_list);
  printf("%s\n", original == 0 && replaced > 0 ? "PASS" : "FAIL");
  return !(original == 0 && replaced > 0);
}
