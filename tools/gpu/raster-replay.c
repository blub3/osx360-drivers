/*
 * raster-replay (r46s, 2026-12-15): one frame of the App GLD's raster calls, recorded on the Xbox (conf `record N`, the file
 * /var/tmp/xenos-record.<pid>.<N>.bin; its layout in XenosGLD/src/xenos_gld_app.c), played again through this tree's
 * xenos_raster.c on this computer or the G5:
 *   - every clear's and drawing's answer against the recorded one, and the end's counts;
 *   - the frame built (xenos_raster_build_part, more bands as the GLD does) into memory of fixed GPU addresses: its parts, its
 *     words, and hashes of the command words, the vertex memory and the texture memory, to compare two versions of the code;
 *   - the time of the calls and of the build, the best of R plays.
 * Versions 1 to 3 hold no texture pictures and no drawable's picture: they read as zeros. Version 4 (r53f) holds both ('T' and
 * 'P' blocks): the texture pictures are then read from it (the hashes change with them), the drawable's picture is skipped (the command words do not depend on
 * texels; the texture hash does, and compares versions only). Settings (mipmaps gpu, programs shared, ...) come from the
 * recording; the submission size from the second argument (default 7680, the gs1 boot's).
 *
 * Build: cc -std=gnu99 -O2 -I XenosGLD/src -I libxenos -I XenosGPU/src -I tools/gpu -o raster-replay tools/gpu/raster-replay.c XenosGLD/src/xenos_raster_queue.c \
 *          XenosGLD/src/xenos_raster.c XenosGLD/src/xenos_texture.c XenosGLD/src/xenos_texture_place.c \
 *          XenosGLD/src/xenos_fragment.c XenosGLD/src/xenos_gld_state.c libxenos/xenos_bands.c libxenos/xenos_band_tests.c \
 *          libxenos/xenos_cmd.c libxenos/xenos_state.c libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c \
 *          libxenos/xenos_edram.c XenosGPU/src/XenosCommandCheck.c -lm
 * Run:   raster-replay RECORDING [PART_WORDS [PLAYS]]
 */
#include "xenos_raster.h"
#include "xenos_texture.h"
#include "xenos_raster_queue.h"
#include "XenosCommandCheck.h"   /* r50d: RASTER_REPLAY_CHECK=1 */   /* r48: RASTER_REPLAY_THREAD=1, the drawings on the queue's player thread */
#include <stddef.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

enum { kVertexBytes = XGS_V_TEX1 + 16, kContainerBytes = 0x200, kMaxContainers = 4096 };

typedef struct {
  uint32_t type, slot, arg, answer, hasUnit;
  XenosGLDState s;
  XenosGLDRaster rs;
  XenosRasterUnit unit;
  const uint8_t **list;
} Call;

static const uint8_t *data;
static size_t size, at;
static int bad;

static uint32_t get32(void) {
  uint32_t v;
  if (at + 4 > size) { bad = 1; return 0; }
  v = (uint32_t)data[at] << 24 | (uint32_t)data[at + 1] << 16 | (uint32_t)data[at + 2] << 8 | data[at + 3];
  at += 4;
  return v;
}
static float getF(void) { uint32_t w = get32(); float f; memcpy(&f, &w, 4); return f; }
static double getD(void) {
  uint64_t q = (uint64_t)get32() << 32;
  double d;
  q |= get32();
  memcpy(&d, &q, 8);
  return d;
}
static const uint8_t *getBytes(size_t n) {
  const uint8_t *p = data + at;
  if (at + n > size) { bad = 1; return NULL; }
  at += n;
  return p;
}

static uint32_t stateWords, rasterWords;
static void getState(XenosGLDState *s, XenosGLDRaster *rs) {
  uint32_t w[256], k;
  for (k = 0; k < stateWords; k++) w[k] = get32();
  memcpy(s, w, sizeof *s);
  for (k = 0; k < rasterWords; k++) w[k] = get32();
  memset(rs, 0, sizeof *rs);
  memcpy(rs, w, rasterWords * 4);
  rs->clearDepth = getD();
}

/* the containers as last recorded (the build reads a texture's container again), the pictures as zeros */
static uint32_t containerId[kMaxContainers], containers;
static const uint8_t *containerAt[kMaxContainers];
static uint8_t *zeros;
static void keepContainer(uint32_t id, const uint8_t *bytes) {
  uint32_t i;
  for (i = 0; i < containers; i++)
    if (containerId[i] == id) { containerAt[i] = bytes; return; }
  if (containers < kMaxContainers) { containerId[containers] = id; containerAt[containers++] = bytes; }
}
/* r50n: RASTER_REPLAY_STABLE=1: a drawing's container whose texture and bytes equal an earlier drawing's gets that drawing's
   pointer, as GLEngine hands over one container per texture object (the recording copies it for each drawing); a cache keyed by the
   container's pointer then sees the game's hits. Bytes and so every answer and hash stay the same. */
static int stableOn = -1;
static uint32_t stableId[kMaxContainers], stables;
static const uint8_t *stableAt[kMaxContainers];
static const uint8_t *stable(uint32_t id, const uint8_t *bytes) {
  uint32_t i;
  if (stableOn < 0) { const char *e = getenv("RASTER_REPLAY_STABLE"); stableOn = e != NULL && *e == '1'; }
  if (!stableOn) return bytes;
  for (i = 0; i < stables; i++)
    if (stableId[i] == id && !memcmp(stableAt[i], bytes, kContainerBytes)) return stableAt[i];
  if (stables < kMaxContainers) { stableId[stables] = id; stableAt[stables++] = bytes; }
  return bytes;
}
/* r53f: version 4's texture pictures by address, the last recorded of each */
enum { kMaxTexels = 4096 };
static uint32_t texelId[kMaxTexels], texels;
static const uint8_t *texelAt[kMaxTexels];
static const uint8_t *memoryAt(void *context, uint32_t address) {
  uint32_t i;
  (void)context;
  for (i = 0; i < containers; i++)
    if (containerId[i] == address) return containerAt[i];
  for (i = texels; i-- > 0;)
    if (texelId[i] == address) return texelAt[i];
  return zeros;
}

static double seconds(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

/* FNV-1a over 32-bit words, each taken high byte first: the same on either byte order */
static uint32_t fnv(uint32_t h, const volatile void *p, size_t n) {
  const volatile uint32_t *w = p;
  size_t i;
  int k;
  for (i = 0; i < n / 4; i++)
    for (k = 24; k >= 0; k -= 8) h = (h ^ ((w[i] >> k) & 0xff)) * 16777619u;
  return h;
}

static XenosRaster raster;
/* r48c: the end and the build, a function of their own (RASTER_REPLAY_THREAD=2 runs them on the queue's player) */
static uint32_t endAnswer, endBatches, endVertices, endTextures, endTextureBytes, partWords;
static int callsOnly;
static double bestBuild = 1e30, endAt;
static uint32_t *commands, *vertexMemory, *textureMemory;
static uint32_t hashWords = 2166136261u, words, parts, again;
static int startCounted;                               /* r50 */

/* RASTER_REPLAY_SLOTS=1 (row 230, 2026-12-27): the last play's drawings timed one by one and summed by slot (GLEngine's
   dispatch slot: 10 polygon, 11 triangles, 12 fan, 13 strip, 14 quads, 15 quad strip). The per-call clock adds its own cost, so
   the split's shares count, not its sum; without threads only. */
static int slotTimes;
#ifdef XR_STAGE_TIMES
extern double xenos_raster_stage_ticks[6];
#endif
static double slotSeconds[64];
static uint32_t slotCalls[64], slotRefused[64];
static void endBuild(void *arg, uint32_t play, uint32_t unused2) {
  XenosRaster *const R = arg != NULL ? (XenosRaster *)arg : &raster;   /* r48f: mode 3, the play's own frame */
  XenosBands plan;
  XenosRasterMemory m;
  uint32_t band = 0, batchAt = 0;
  double t1, t2;
  (void)unused2;
  xenos_raster_end(R);
  t1 = seconds();
  if (play == 0) {
    printf("end: answer %u batches %u vertices %u textures %u texture bytes %u; recorded %u %u %u %u %u%s\n", (unsigned)R->reason,
           R->batches, R->vertices, R->textures, R->textureBytes, endAnswer, endBatches, endVertices, endTextures,
           endTextureBytes, (uint32_t)R->reason == endAnswer && R->batches == endBatches && R->vertices == endVertices &&
           R->textures == endTextures && R->textureBytes == endTextureBytes ? " (the same)" : " (DIFFER)");
  }
  endAt = t1;
  if (R->reason != XR_OK && play == 0)                /* r53d: which drawing refused it, and for XR_NO_CLEAR which check */
    printf("refused at drawing %u, reason %u, the no-clear check %u (1 stencil, 2 depth, 3 a part's depth, 4 background, 5 end)\n",
           R->refusedAt, (unsigned)R->reason, R->noClearAt);
  if (R->reason != XR_OK) { if (play == 0) printf("the frame was refused: no build\n"); return; }
  if (play > 0 && callsOnly) return;               /* RASTER_REPLAY_CALLS_ONLY=1: the build once, then the calls alone */
  if (startCounted) xenos_raster_start_bands(R, partWords, (uint32_t)startCounted); else R->bands = 0;   /* r50: RASTER_REPLAY_START=N, the hint */
  if (!xenos_raster_plan(R, &plan)) { if (play == 0) printf("no plan: no build\n"); return; }
  memset(&m, 0, sizeof m);
  m.vertexGpu = 0x10000000; m.vertexCpu = vertexMemory; m.vertexBytes = 32u << 20;
  m.pictureGpu = 0x18000000;
  m.memory = memoryAt;
  /* 2026-12-28: RASTER_REPLAY_CACHED=1, the textures as the GLD's texture cache (`cache N`, xtp_place) holds them after the
     first frame: placed, so the later plays time the build without their conversions; the vertices are written every play,
     as in the game (hashes from play 0, which converts) */
  if (play > 0 && getenv("RASTER_REPLAY_CACHED")) { uint32_t k; for (k = 0; k < R->textures; k++) R->texture[k].placed = 1; }
  if (R->textureBytes) { m.textureGpu = 0x20000000; m.textureCpu = textureMemory; m.textureBytes = R->textureBytes + (4u << 20); }
  if (play == 0) words = parts = again = 0;
  while (band < plan.bands) {
    const uint32_t from = band, fromBatch = batchAt;
    XenosCmd cmd;
    uint32_t n;
    int moved;
    xenos_cmd_init(&cmd, commands, partWords);
    n = xenos_raster_split_words ? xenos_raster_build_split(R, &m, &cmd, &band, &batchAt) : xenos_raster_build_part(R, &m, &cmd, &band);
    moved = band > from || (band == from && batchAt > fromBatch);   /* r50f: a piece of a split band moves on too */
    if ((n == 0 || !moved) && xenos_raster_build_why == XR_BUILD_BAND_OVERFLOW && xenos_raster_more_bands(R) &&
        xenos_raster_plan(R, &plan)) {
      if (play == 0) { again++; hashWords = 2166136261u; words = parts = 0; }   /* r50: the hashes of the plan built only */
      band = 0;
      batchAt = 0;
      continue;
    }
    if (n == 0 || !moved) {
      if (play == 0) printf("build failed at band %u of %u: why %u batch %u\n", from, plan.bands, xenos_raster_build_why, xenos_raster_build_batch);
      break;
    }
    if (play == 0) { hashWords = fnv(hashWords, commands, n * 4); words += n; parts++; }
    if (play == 0 && getenv("RASTER_REPLAY_CHECK")) {  /* r50d: each part through the kernel's command check, as XenosGPU runs it */
      static const XenosCheckRegion regions[3] = {{0x10000000, 32u << 20}, {0x18000000, 16u << 20}, {0x20000000, 64u << 20}};
      uint8_t used[3];
      const XenosCheckContext context = {1920, 1080, regions, 3, used};
      XenosCheckResult result;
      const uint32_t reason = xenosCheckCommands(commands, n, &context, &result);
      printf("check part %u (%u words): %s, reason %u word %u detail %08x, %u draws\n", parts, n, reason == kXenosCheckOK ? "OK" : "REFUSED",
             reason, result.word, result.detail, result.draws);
    }
    if (play == 0 && getenv("RASTER_REPLAY_DUMP")) {   /* r50d: the plan's command words, part after part (the last plan's only) */
      FILE *f = fopen(getenv("RASTER_REPLAY_DUMP"), parts == 1 ? "wb" : "ab");
      if (f) { fwrite(commands, 4, n, f); fclose(f); }
    }
  }
  t2 = seconds();
  if (t2 - t1 < bestBuild) bestBuild = t2 - t1;
  if (play == 0)
    printf("build: %u bands, %u parts, %u words, %u plans given up, fullest strip %u; hashes: commands %08x vertices %08x textures %08x\n",
           plan.bands, parts, words, again, xenos_raster_fullest_strip(R), hashWords, fnv(2166136261u, vertexMemory, xenos_raster_vertex_bytes(R)),
           fnv(2166136261u, textureMemory, R->textureBytes));
}

/* r48c: the frame's begin on the player (mode 2) */
static uint32_t beginWidth, beginHeight, beginPictured, beginAddress, beginRowBytes, beginRowsTop;
static void beginFrame(void *arg, uint32_t a, uint32_t b) {
  XenosRaster *const R = arg != NULL ? (XenosRaster *)arg : &raster;
  (void)a; (void)b;
  xenos_raster_begin(R, beginWidth, beginHeight);
  if (beginPictured) xenos_raster_picture(R, beginAddress, beginRowBytes, (int)beginRowsTop);
}

/* r48f (RASTER_REPLAY_THREAD=3): two players on alternate plays; the builds share the command and memory buffers, so each
   waits for its turn (the plays in order), as the GLD's submits */
static XenosRaster rasters[2];
static pthread_mutex_t turnLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t turnCond = PTHREAD_COND_INITIALIZER;
static uint32_t turn;
static void endBuildTurn(void *arg, uint32_t play, uint32_t b) {
  pthread_mutex_lock(&turnLock);
  while (turn != play) pthread_cond_wait(&turnCond, &turnLock);
  pthread_mutex_unlock(&turnLock);
  endBuild(arg, play, b);
  pthread_mutex_lock(&turnLock);
  turn++;
  pthread_cond_broadcast(&turnCond);
  pthread_mutex_unlock(&turnLock);
}

int main(int argc, char **argv) {
  FILE *f;
  uint32_t frame, width, height, pictured, bgAddress, bgRowBytes, bgRowsTop, calls = 0, room = 0, k;
  const int plays = argc > 3 ? atoi(argv[3]) : 20;
  { const char *e = getenv("RASTER_REPLAY_SLOTS"); slotTimes = e != NULL && *e == '1'; }
  Call *call = NULL;
  uint8_t *file;
  double bestCalls = 1e30, bestLoop = 1e30, playsStart;   /* r51a: bestLoop */
  /* r48: RASTER_REPLAY_THREAD=1: the drawings through xenos_raster_queue (copied, played by its thread; clears and the end
     after a drain), the answers compared after the drain; the time of the calls is then this thread's (copies and waits) */
  /* r48c: RASTER_REPLAY_THREAD=2: the whole frame on the player (begin, calls, end and build), this thread one frame ahead at
     most, as the GLD's `raster pipeline`; the answers compared after the last play */
  const int threaded = getenv("RASTER_REPLAY_THREAD") != NULL ? atoi(getenv("RASTER_REPLAY_THREAD")) : 0;
  /* r51a: RASTER_REPLAY_SAME=1, conf `queue same`: a drawing with the last full drawing's state queued without it */
  xenos_raster_queue_same = getenv("RASTER_REPLAY_SAME") != NULL && atoi(getenv("RASTER_REPLAY_SAME")) != 0;
  XenosRasterReason *answers = NULL;
  int queuedAny = 0;                                 /* r48b: a drawing of this play was queued */
  XenosRasterQueueCounts qc;
  uint32_t differ = 0, reasonFirst = 0;
  int play;
  uint32_t version;
  partWords = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 7680;
  xenos_raster_shared_streams = getenv("RASTER_REPLAY_STREAMS") != NULL && atoi(getenv("RASTER_REPLAY_STREAMS")) != 0;   /* r50d */
  if (getenv("RASTER_REPLAY_SPLIT")) xenos_raster_split_words = (uint32_t)atoi(getenv("RASTER_REPLAY_SPLIT"));   /* r50f: conf `split N` */
  startCounted = getenv("RASTER_REPLAY_START") != NULL ? atoi(getenv("RASTER_REPLAY_START")) : 0;
  callsOnly = getenv("RASTER_REPLAY_CALLS_ONLY") != NULL && atoi(getenv("RASTER_REPLAY_CALLS_ONLY")) != 0;   /* G5 against Xbox */
  /* r49: RASTER_REPLAY_DEPTH_PART=1, the GLD's `depth part` (a frame's first depth clear of a part taken) */
  xenos_raster_depth_part = getenv("RASTER_REPLAY_DEPTH_PART") != NULL && atoi(getenv("RASTER_REPLAY_DEPTH_PART")) != 0;
  if (argc < 2 || (f = fopen(argv[1], "rb")) == NULL) { fprintf(stderr, "usage: raster-replay RECORDING [PART_WORDS [PLAYS]]\n"); return 2; }
  fseek(f, 0, SEEK_END);
  size = (size_t)ftell(f);
  fseek(f, 0, SEEK_SET);
  file = malloc(size ? size : 1);
  if (fread(file, 1, size, f) != size) { fprintf(stderr, "replay: short read\n"); return 2; }
  fclose(f);
  data = file;
  if (get32() != 0x58524331 || ((version = get32()) < 1 || version > 4)) { fprintf(stderr, "replay: not a recording (XRC1, 1 to 4)\n"); return 2; }
  frame = get32();
  stateWords = get32();
  rasterWords = get32();
  /* the raster's words before clearDepth: 37 on the PowerPC, where this computer may pad clearDepth to 8 bytes */
  if (stateWords != sizeof(XenosGLDState) / 4 || rasterWords * 4 > offsetof(XenosGLDRaster, clearDepth) ||
      offsetof(XenosGLDRaster, clearDepth) - rasterWords * 4 >= 8) {
    fprintf(stderr, "replay: the recording's state has %u and %u words, this tree's %u and %u\n", stateWords, rasterWords,
            (unsigned)(sizeof(XenosGLDState) / 4), (unsigned)(offsetof(XenosGLDRaster, clearDepth) / 4));
    return 2;
  }
  xenos_raster_nearest_offset = getD();
  xenos_raster_z_scale = getD();
  xenos_raster_homogeneous = (int)get32();
  xenos_raster_mip_gpu = (int)get32();
  xenos_raster_rgb_shared = (int)get32();
  xenos_raster_keep_constants = (int)get32();
  xenos_raster_convert_blocks = (int)get32();
  xenos_raster_strip_margin = get32();
  xenos_raster_strip_limit = get32();
  if (version >= 2) {                                /* r46x: the border settings (conf `border`) */
    xenos_texture_border_gpu = (int)get32();
    xenos_texture_border_black = get32();
  } else {                                           /* version 1 did not record them: RASTER_REPLAY_BORDER as conf `border` (0, 1, 2) */
    const char *b = getenv("RASTER_REPLAY_BORDER");
    const int border = b != NULL ? atoi(b) : 0;
    xenos_texture_border_gpu = border != 0;
    xenos_texture_border_black = border == 2 ? 0xFF000000u : 0;
  }
  if (version >= 3) xenos_raster_lod_gpu = (int)get32();   /* r46y: conf `lod` */
  {                                                  /* r53e: RASTER_REPLAY_DEPTHFREE=1 as conf `depthfree on` (not recorded) */
    const char *d = getenv("RASTER_REPLAY_DEPTHFREE");
    xenos_raster_depth_free = d != NULL && atoi(d) != 0;
  }
  {                                                  /* decision 61: RASTER_REPLAY_LOD (0, 1) overrides it */
    const char *l = getenv("RASTER_REPLAY_LOD");
    if (l != NULL) xenos_raster_lod_gpu = atoi(l) != 0;
  }
  xenos_raster_clock = NULL;
  if (get32() != 'B') { fprintf(stderr, "replay: no begin\n"); return 2; }
  width = get32(); height = get32(); pictured = get32(); bgAddress = get32(); bgRowBytes = get32(); bgRowsTop = get32();
  for (;;) {
    const uint32_t type = get32();
    Call *c;
    if (bad) { fprintf(stderr, "replay: the recording ends inside a call (%u read)\n", calls); return 2; }
    if (type == 'E') {
      endAnswer = get32(); endBatches = get32(); endVertices = get32(); endTextures = get32(); endTextureBytes = get32();
      break;
    }
    if (type == 'P' || type == 'T') {                 /* r53f: version 4's pictures */
      const uint32_t at = type == 'T' ? get32() : 0, revision = type == 'T' ? get32() : 0, bytes = get32();
      const uint8_t *p = getBytes((bytes + 3) & ~3u);
      (void)revision;
      if (type == 'T' && texels < kMaxTexels) { texelId[texels] = at; texelAt[texels++] = p; }
      continue;
    }
    if (type != 'C' && type != 'D') { fprintf(stderr, "replay: unknown record 0x%x after %u calls\n", type, calls); return 2; }
    if (calls == room) { room = room ? room * 2 : 1024; call = realloc(call, room * sizeof *call); }
    c = &call[calls++];
    memset(c, 0, sizeof *c);
    c->type = type;
    c->slot = get32();
    c->arg = get32();                                  /* the clear's mask, or the drawing's vertex count */
    getState(&c->s, &c->rs);
    if (type == 'D') {
      c->hasUnit = get32();
      if (c->hasUnit) {
        c->unit.id = get32(); c->unit.unitBias = getF();
        for (k = 0; k < 4; k++) c->unit.envColor[k] = getF();
        c->unit.id1 = get32(); c->unit.unitBias1 = getF();
        for (k = 0; k < 4; k++) c->unit.envColor1[k] = getF();
        c->unit.container = stable(c->unit.id, getBytes(kContainerBytes));
        if (get32()) c->unit.container1 = stable(c->unit.id1, getBytes(kContainerBytes));
      }
      c->list = malloc((c->arg ? c->arg : 1) * sizeof *c->list);
      for (k = 0; k < c->arg; k++) c->list[k] = getBytes(kVertexBytes);
    }
    c->answer = get32();
  }
  {                                                  /* r53d: RASTER_REPLAY_LIST=N: the first N calls as recorded */
    const char *l = getenv("RASTER_REPLAY_LIST");
    const uint32_t n = l != NULL ? (uint32_t)atoi(l) : 0;
    for (k = 0; k < calls && k < n; k++) {
      float zLow = 0, zHigh = 0;                     /* a drawing's window z (GLEngine's, before zscale), lowest and highest */
      uint32_t j;
      for (j = 0; call[k].type == 'D' && j < call[k].arg; j++) {
        XenosRasterVertex v;
        xenos_raster_read_vertex(call[k].list[j], &v);
        if (j == 0 || v.z < zLow) zLow = v.z;
        if (j == 0 || v.z > zHigh) zHigh = v.z;
      }
      printf("z %g to %g, ", zLow, zHigh);
      if (call[k].type == 'D' && call[k].hasUnit && call[k].unit.container) {   /* unit 0's texture: size, wrap, filters */
        const uint8_t *t = call[k].unit.container;
        float xl = 1e9f, xh = -1e9f, yl = 1e9f, yh = -1e9f;
        for (j = 0; j < call[k].arg; j++) {
          XenosRasterVertex v;
          xenos_raster_read_vertex(call[k].list[j], &v);
          if (v.x < xl) xl = v.x; if (v.x > xh) xh = v.x; if (v.y < yl) yl = v.y; if (v.y > yh) yh = v.y;
        }
        printf("texture %ux%u wrap %x %x min %x mag %x, x %g to %g y %g to %g, ", xgs16(t + XGS_T_WIDTH), xgs16(t + XGS_T_HEIGHT),
               xgs16(t + XGS_T_WRAP_S), xgs16(t + XGS_T_WRAP_T), xgs16(t + XGS_T_MIN), xgs16(t + XGS_T_MAG), xl, xh, yl, yh);
      }
      printf("call %u: %c slot %u %s %u, depth test %u func %x mask %u, scissor %u (%u %u %u %u), recorded answer %u\n", k,
             (int)call[k].type, call[k].slot, call[k].type == 'C' ? "mask" : "vertices", call[k].arg, call[k].s.depthTest,
             call[k].rs.depthFunc, call[k].rs.depthMask, call[k].s.scissorOn,
             call[k].s.scissorX, call[k].s.scissorY, call[k].s.scissorW, call[k].s.scissorH, call[k].answer);
      if (getenv("RASTER_REPLAY_LIST_VERTICES"))          /* the drawing's vertices: window x y z, 1/w, unit 0's s t q */
        for (j = 0; call[k].type == 'D' && j < call[k].arg; j++) {
          XenosRasterVertex v;
          xenos_raster_read_vertex(call[k].list[j], &v);
          printf("  v %u: %.6f %.6f %.6f %.6f st %.8f %.8f %.8f\n", j, v.x, v.y, v.z, v.w, v.s, v.t, v.q);
        }
    }
  }
  printf("recording: frame %u, %ux%u, %u calls, picture %u; settings mip %d shared %d keep %d blocks %d margin %u limit %u border %d %08x; part %u words\n",
         frame, width, height, calls, pictured, xenos_raster_mip_gpu, xenos_raster_rgb_shared, xenos_raster_keep_constants,
         xenos_raster_convert_blocks, xenos_raster_strip_margin, xenos_raster_strip_limit, xenos_texture_border_gpu,
         xenos_texture_border_black, partWords);
  zeros = calloc(16u << 20, 1);
  answers = calloc(calls ? calls : 1, sizeof *answers);
  if (threaded == 3) {                                 /* r48f: the second queue and its player */
    xenos_raster_queue_select(1);
    if (xenos_raster_queue_start(16u << 20) != 0) { fprintf(stderr, "replay: no queue thread\n"); return 2; }
    xenos_raster_queue_select(0);
  }
  if (threaded && xenos_raster_queue_start(16u << 20) != 0) { fprintf(stderr, "replay: no queue thread\n"); return 2; }
  if (threaded) xenos_raster_queue_take(&qc);
  commands = malloc(partWords * 4 + 64);
  vertexMemory = malloc(32u << 20);
  textureMemory = calloc(1, (size_t)(endTextureBytes ? endTextureBytes : 4096) + (4u << 20));
  beginWidth = width; beginHeight = height; beginPictured = pictured; beginAddress = bgAddress; beginRowBytes = bgRowBytes;
  beginRowsTop = bgRowsTop;
  playsStart = seconds();
  for (play = 0; play < plays; play++) {
    double t0;
    XenosRaster *const R = threaded == 3 ? &rasters[play & 1] : &raster;   /* r48f */
    if (threaded == 3) xenos_raster_queue_select(play & 1);
    if (threaded < 2) containers = 0;               /* r48c: in mode 2 the player's build reads the table: kept (the same) */
    queuedAny = 0;
    t0 = seconds();
    if (threaded >= 2) {
      xenos_raster_queue_call(beginFrame, threaded == 3 ? R : NULL, 0, 0, 0);
      queuedAny = 1;
    } else beginFrame(NULL, 0, 0);
    for (k = 0; k < calls; k++) {
      const Call *c = &call[k];
      XenosRasterReason why;
      if (c->type == 'C') {
        /* r48b: as the GLD, a clear after a queued drawing is queued too; the frame's first clears in line */
        if (threaded && queuedAny && xenos_raster_queue_clear(R, c->arg, &c->s, &c->rs, &answers[k])) continue;
        if (threaded) xenos_raster_queue_drain();     /* r48: a clear touches the frame: the player first */
        why = xenos_raster_clear(R, c->arg, &c->s, &c->rs);
      } else {
        if (c->hasUnit) {
          keepContainer(c->unit.id, c->unit.container);
          if (c->unit.container1) keepContainer(c->unit.id1, c->unit.container1);
        }
        if (threaded) {                                /* r48: queued; its answer after the next drain */
          const XenosRasterUnit *u = c->hasUnit ? &c->unit : NULL;
          queuedAny = 1;
          if (xenos_raster_queue_draw(R, c->slot, c->list, c->arg, &c->s, &c->rs, u, &answers[k])) continue;
          xenos_raster_queue_drain();
          if (xenos_raster_queue_draw(R, c->slot, c->list, c->arg, &c->s, &c->rs, u, &answers[k])) continue;
        }
        if (slotTimes && !threaded) {                  /* RASTER_REPLAY_SLOTS=1: each drawing timed, by its slot (row 230) */
          const double d0 = seconds();
          why = xenos_raster_draw(R, c->slot, c->list, c->arg, &c->s, &c->rs, c->hasUnit ? &c->unit : NULL);
          if (play == plays - 1 && c->slot < 64) { slotSeconds[c->slot] += seconds() - d0; slotCalls[c->slot]++; slotRefused[c->slot] += why != XR_OK; }
        } else
        why = xenos_raster_draw(R, c->slot, c->list, c->arg, &c->s, &c->rs, c->hasUnit ? &c->unit : NULL);
      }
      answers[k] = why;
    }
    if (seconds() - t0 < bestLoop) bestLoop = seconds() - t0;   /* r51a: this thread's calls (in a queued mode: the queueing) */
    if (threaded >= 2) {                               /* r48c: the end and build queued; at most one frame ahead */
      if (threaded == 3) xenos_raster_queue_call(endBuildTurn, R, (uint32_t)play, 0, 1);   /* r48f: per queue */
      else xenos_raster_queue_call(endBuild, NULL, (uint32_t)play, 0, 1);
      xenos_raster_queue_ahead(1);
      continue;
    }
    if (threaded) xenos_raster_queue_drain();
    for (k = 0; k < calls && play == 0; k++) {
      const Call *c = &call[k];
      const XenosRasterReason why = answers[k];
      if ((uint32_t)why != c->answer && differ++ < 5) {
        if (!reasonFirst) reasonFirst = k + 1;
        printf("call %u (%c, slot %u): answer %u, recorded %u\n", k, (int)c->type, c->slot, (unsigned)why, c->answer);
      }
    }
    endBuild(NULL, (uint32_t)play, 0);
    if (endAt - t0 < bestCalls) bestCalls = endAt - t0;
  }
  if (threaded >= 2) {                                 /* r48c: the last frames, then the answers (the same in every play) */
    xenos_raster_queue_drain();
    for (k = 0; k < calls; k++) {
      const Call *c = &call[k];
      if ((uint32_t)answers[k] != c->answer && differ++ < 5) {
        if (!reasonFirst) reasonFirst = k + 1;
        printf("call %u (%c, slot %u): answer %u, recorded %u\n", k, (int)c->type, c->slot, (unsigned)answers[k], c->answer);
      }
    }
    printf("pipeline: %d plays in %.1f ms, %.2f ms a frame\n", plays, (seconds() - playsStart) * 1e3, (seconds() - playsStart) * 1e3 / plays);
  }
  printf("answers that differ: %u (first at call %u)\n", differ, reasonFirst);
  if (threaded) {
    xenos_raster_queue_take(&qc);
    printf("thread: %u drawings played, %u refused, %u callbacks, %u waits, %u wraps, most bytes %u; a play: "
           "player %.2f ms, this thread's wait %.2f ms\n", qc.calls, qc.refused, qc.callbacks, qc.drains, qc.full, qc.bytes,
           qc.busyUs / 1e3 / plays, qc.waitUs / 1e3 / plays);
    printf("queue (r51a, same %s): %u drawings queued without their state, %.0f bytes queued a play; this thread's calls: best "
           "%.2f ms a play\n", xenos_raster_queue_same ? "on" : "off", qc.same, (double)qc.written / plays, bestLoop * 1e3);
  }
  printf("time, best of %d plays: calls %.2f ms (%.2f us a call), build %.2f ms\n", plays, bestCalls * 1e3,
         calls ? bestCalls * 1e6 / calls : 0.0, bestBuild < 1e29 ? bestBuild * 1e3 : 0.0);
  if (slotTimes && !threaded) {
    uint32_t k2, all = 0; double sum = 0;
    for (k2 = 0; k2 < 64; k2++) { all += slotCalls[k2]; sum += slotSeconds[k2]; }
    for (k2 = 0; k2 < 64; k2++) if (slotCalls[k2])
      printf("slot %u: %u drawings (%u refused), %.2f ms timed one by one (%.1f %%), %.2f us a drawing\n", k2, slotCalls[k2], slotRefused[k2],
             slotSeconds[k2] * 1e3, sum > 0 ? 100.0 * slotSeconds[k2] / sum : 0.0, slotSeconds[k2] * 1e6 / slotCalls[k2]);
    printf("slots: %u drawings, %.2f ms timed one by one (the clock's own cost included)\n", all, sum * 1e3);
#ifdef XR_STAGE_TIMES
    { double t = 0, x[6]; int q; for (q = 0; q < 6; q++) t += xenos_raster_stage_ticks[q];
      for (q = 0; q < 6; q++) x[q] = 100 * xenos_raster_stage_ticks[q] / t;
      printf("stages (all plays, ticks): checks %.1f %%, textures %.1f %%, vertices read %.1f %%, per triangle: vertex writes "
             "%.1f %%, level choice %.1f %%, addBatch %.1f %%\n", x[0], x[1], x[2], x[3], x[4], x[5]); }
#endif
  }
  return differ != 0;
}
