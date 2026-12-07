/*
 * xenos_texture_cache.h
 * B-06 (roadmap), first form (2026-12-04, work-ahead): GPU copies of the layers' texels kept between updates. A copy is found
 * by a key (what xenos_compose_copy_row's result depends on); it is never trusted by its key alone: the texels of every use
 * are hashed in bands of XTC_BAND_ROWS rows and only the bands whose hash changed are written to the GPU copy. So a stale copy
 * needs two different bands with the same 64-bit hash; the key only decides how often a copy is found. Pure C99; the memory
 * comes through hooks (the GLD: XenosGPU heap allocations, the tests: plain memory).
 *
 * Later (to optimize): skip the CPU's copy and hash of a texture GLEngine did not change (needs the texture-modify facts).
 */
#ifndef xenos_texture_cache_h
#define xenos_texture_cache_h
#include <stdint.h>

enum { XTC_BAND_ROWS = 16, XTC_MAX_ENTRIES = 256, XTC_KEY_WORDS = 16 };

typedef struct { uint32_t gpu; volatile uint32_t *cpu; uint32_t bytes; void *handle; } XtcStorage;
typedef struct {
  int (*alloc)(void *context, uint32_t bytes, XtcStorage *out);     /* 1: done */
  void (*release)(void *context, XtcStorage *storage);
  void *context;
  double (*clock)(void);   /* optional ("stagetime"): seconds, to time the hash, writes, alloc and release; NULL: no timing */
} XtcHooks;
typedef struct { uint32_t word[XTC_KEY_WORDS]; } XtcKey;

typedef struct {
  XtcKey key;
  XtcStorage storage;
  uint32_t width, height, pitch;      /* pitch in words, a multiple of 64 (the 2D engine's linear source) */
  uint32_t *hash;                     /* two words per band */
  uint32_t lastUse;                   /* update number */
  int used;                           /* 1: a slot */
} XtcEntry;

typedef struct {
  uint32_t hits, misses, refused, evictions, bandsWritten, bandsKept;
  double bytesWritten, bytesKept;
  double hashSeconds, writeSeconds, allocSeconds, releaseSeconds;   /* only with hooks.clock */
} XtcCounts;

typedef struct {
  XtcHooks hooks;
  uint32_t budget, held;              /* bytes */
  uint32_t update;                    /* the current update's number (entries used in it are not evicted) */
  XtcEntry entry[XTC_MAX_ENTRIES];
  XtcCounts counts;
} XenosTextureCache;

void xtc_init(XenosTextureCache *c, const XtcHooks *hooks, uint32_t budgetBytes);
/* A new update begins: entries used before may be evicted again. */
void xtc_next_update(XenosTextureCache *c);
/* An up-to-date GPU copy of texels (width x height ARGB words, rows of width): its GPU address and pitch (words). Bands whose
   hash changed since the copy's last use are written (all of them for a new copy). 0: no copy (no slot, no memory within
   the budget, or the hook refused); the caller stages the texels as before. */
int xtc_use(XenosTextureCache *c, const XtcKey *key, const uint32_t *texels, uint32_t width, uint32_t height, uint32_t *gpu,
            uint32_t *pitch);
/* Every copy released (the GLD's GPU client closes, or the surface is given up for good). */
void xtc_drop_all(XenosTextureCache *c);
/* The hash of one band, two words (exported for the tests). */
void xtc_hash_band(const uint32_t *texels, uint32_t width, uint32_t rows, uint32_t out[2]);
/* Decision 16, route 2 (2026-12-07, limits word "doubles", off by default): rows into GPU memory through the floating-point
   registers (lfd/stfd move 8 bytes unchanged; E-02: 237 MB/s against 118 for 32-bit stores), only where both pointers are
   8-byte aligned; the rest word by word. Never 64-bit general registers. tools/gpu/copy-check.c checks the copy byte for byte
   (NaNs, denormals, both zeros, all ones) on the G5 and once on the Xbox before a run uses it. */
extern int xtc_copy_doubles;
void xtc_copy_row(volatile uint32_t *to, const uint32_t *from, uint32_t words);
#endif
