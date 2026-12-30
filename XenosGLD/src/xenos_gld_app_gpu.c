/* xenos_gld_app_gpu.c: the app variant's hooks in the GLD bundle (xenos_gld_app_gpu.h). Built with XENOS_GLD_APP only. */
#include "xenos_gld_app_gpu.h"
#include "xenos_gld_app.h"
#include "xenos_texture.h"
#include "xenos_texture_place.h"
#include "xenos_raster_queue.h"   /* r51a: xenos_raster_queue_same */
#include "xenos_app_engine.h"
#include "xenos_client.h"
#include "xenos_cmd.h"
#include "xenos_2d.h"
#include "XenosGPUProtocol.h"   /* r46v: the screen operations */
#include "XenosCommandCheck.h"
#include "xenos_app_fs.h"   /* r52 (decision 94): b1, b2, c1 */
#include "xenos_app_flight.h"   /* r56b: two frames in flight */
#include <libkern/OSAtomic.h>   /* r49b */
#include <fcntl.h>
#include <stdio.h>
#include <sys/time.h>
#include <dlfcn.h>
#include <mach/mach.h>
#include "xenos_gld_state.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef XENOS_GLD_APP_CONF_FILE
#define XENOS_GLD_APP_CONF_FILE "/Library/OSX360/XenosGLDApp.conf"
#endif

/* r45 C: the recorder counts its bands against one submission's words */
typedef char xenosPartWordsCheck[XR_PART_WORDS == kXenosCheckMaxWords ? 1 : -1];
enum { kCountLimit = 1u << 20 };   /* r46n: C's limit under `count on`: no band of a frame comes near it */
static uint32_t partWords = XR_PART_WORDS;   /* r46p (A2, conf `submit kernel`): one submission's words, from the kernel */
enum { kCommandBytes = kXenosCheckLimitWords * 4,   /* r46p: room for the most words a kernel takes (A2) */
       kVertexBytes = XR_GPU_VERTEX_BYTES, kConfMax = 64 << 10, kWaitMS = 1000 };

/* window (r23, 2026-12-14): a window drawable (0x50), whose colour buffer is Apple's own memory, found at every frame from
   GLEngine's context (refreshWindow); windowState: 0 not looked at yet, 1 found, -1 refused (each change logged once) */
typedef struct { uint32_t context, width, height, rowBytes, address; int window, windowState, engineFrom; } Drawable;

/* r34: GLEngine's address of each renderer context, from gldCreateContext (xenos_app_engine.h) */
typedef struct { uint32_t context, engine; } Created;
static Created created[XGA_CONTEXTS];

/* Where a window's colour buffer is (queue 109, gl-winbuf on the Xbox, 2026-12-14; five window shapes, double and single):
   GLEngine's context is the program's current CGL context (CGLGetCurrentContext, looked up with dlsym: no new import; r24,
   after queue 110 refused every window: the generic renderer's context is not laid out as the one gl-winbuf found, which
   held the state at +0xd8 and GLEngine's context at +0x82b4: most likely GLRendererFloat's, also made for the window's
   pixel format); the renderer's context (the first argument of every gld function) has the GL state at
   XENOS_GLD_STATE_AT; GLEngine's context has the same GL state at +0x160c, the drawable's type (0x50) at +0x1624, width +0x161c,
   height +0x1620, row length in pixels +0x1648 and the buffer +0x1674 (32 bits a pixel); width and height again at +0x1668
   and +0x166c. Measured on Tiger 10.4.11's OpenGL.framework 1.4.7 only (GLEngine.bundle's executable md5
   c194524d2c3fab0d374e0eaa670c9b53, GLDriver.bundle's 5e18bc98ebb9032852e4c02496c37438): another build may lay its
   context out otherwise. Read only through vm_read_overwrite, and used only when the two state pointers agree, the type is
   0x50, the two copies of width and height agree and the sizes are sane; otherwise no GPU frame for the window (a frame
   not yet begun is Apple's; at a frame's end the frame's size must equal the window's too, see draw). */
enum { kEngineState = 0x160c, kEngineWidth = 0x161c, kEngineHeight = 0x1620,
       kEngineType = 0x1624, kEngineRowPixels = 0x1648, kEngineBuffer = 0x1674, kEngineWidth2 = 0x1668, kEngineHeight2 = 0x166c,
       kWindowType = 0x50, kEmbedded = 0x1600 };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;     /* the client, its buffers and the drawables */
static Drawable drawables[XGA_CONTEXTS];
static XenosAppConf conf;
static XenosClient client;
static int clientState;              /* 0 not opened, 1 open, -1 failed */
static XenosBuffer workGpu, picture;    /* work: commands, then vertices (r56: workGpu, the first set) */
/* r46 (conf `background last`): the last GPU picture (picture and pictureOld change places after each GPU frame), and what it
   was copied into; valid only while nothing but that copy has written the drawable since (no Apple frame, no move, no Apple
   drawing outside a frame); drew: a GPU frame was copied since the last frame end */
static XenosBuffer pictureOld;

/* r46v (the lead, 12-15 18:39: Quake 3's picture on the whole screen): with `fullscreen on` each GPU frame's picture is copied
   by the GPU, stretched (bilinear) to 1440 x 1080 in the middle of the 1920 x 1080 screen (the frame's 4:3; black at the
   sides), into the back buffer of XenosGPU's full-screen attach (gpusys, rows 173 and 175: two scanout buffers, Present(fence)
   flips at the first blank after the fence and gives the next back buffer; detach, the client's close or 3 s without a
   present bring the desktop back by themselves), instead of the CPU's copy into the drawable. The attach is made at the first
   GPU frame; a refusal or a failed present ends the try for the process (the CPU copy as before). */
#ifndef kXenosFullScreenAttach
#define kXenosFullScreenAttach 1u
#endif
enum { kFsWidth = 1920, kFsHeight = 1080, kFsCommands = 64 << 10, kFsBytes = (64 << 10) + XENOS_2D_SCRATCH };
static XenosBuffer fsBuffer;
static int fsState;                  /* 0 not tried, 1 attached, -1 given up */
static uint32_t fsBack, fsFrames, fsSeen, fsAgain;
/* r46w (gpusys via the lead, 12-15 18:5x): 0.0.6d5 ends the attach after 3 s without a present (a level load, a menu on the CPU
   path) or a detach; Present then answers 0xe00002e2 and a frame into the old buffers 0xe00002c2, and the same client may
   attach again once the way back is done (the attach answers busy, 0xe00002d5, until then) */
enum { kFsEnded = 0xe00002e2u, kFsOldBuffer = 0xe00002c2u, kFsBusy = 0xe00002d5u, kFsAgainMost = 1000 };
enum { kFsAppleEnd = 0xa };                          /* r53g: ended()'s word when an Apple frame saw the end */
/* r49b (gpusys, notes 12-26 23:13): a Present that timed out, and a fence wait a signal ended (XenosGPU 0.0.6d7's
   interruptible wait with the full screen attached; the fence stays valid) */
enum { kFsTimeout = 0xe00002d6u, kWaitAborted = 0xe00002ebu, kGpuLost = 0xe00002edu };
static struct { uint32_t context, address, width, height, rowBytes; int valid, drew; } last;
static uint32_t lastUsed, lastDiffers;
static XenosBuffer textures;         /* A1b: the frame's texture levels (grown, kept) */
static XenosTexturePlace place;      /* r46 (conf `cache N`): the copies kept in textures between frames */
static void (*say)(char, const char *, const uint32_t *, unsigned);
static uint32_t splitPieces, splitGaps;   /* r50f: pieces ended without a resolve, fence gaps after them (all frames) */

static void note(const char *what, uint32_t a, uint32_t b) {
  const uint32_t words[2] = {a, b};
  if (say) say('D', what, words, 2);
}

static const uint8_t *memoryOf(uint32_t address, uint32_t bytes) {
  (void)bytes;
  return address ? (const uint8_t *)(uintptr_t)address : NULL;       /* GLEngine's memory is this process's */
}
static const uint8_t *rasterMemory(void *context, uint32_t address) { (void)context; return memoryOf(address, 0); }

/* refused reasons in the "app window refused" line: 1 no state, 2 no current context, 3 the two states differ, 4 not a
   window, 5 the sizes */
static uint32_t currentEngine(void) {
  static void *(*current)(void);
  static int looked;
  if (!looked) { looked = 1; current = (void *(*)(void))dlsym(RTLD_DEFAULT, "CGLGetCurrentContext"); }
  return current ? (uint32_t)(uintptr_t)current() : 0;
}

static int safeWord(uint32_t address, uint32_t *value) {
  vm_size_t got = 0;
  if (address < 0x1000 || (address & 3)) return 0;
  return vm_read_overwrite(mach_task_self(), address, 4, (vm_address_t)(uintptr_t)value, &got) == KERN_SUCCESS && got == 4;
}

static uint32_t createdEngine(uint32_t context) {
  unsigned i;
  for (i = 0; i < XGA_CONTEXTS; i++) if (created[i].context == context) return created[i].engine;
  return 0;
}

/* r35 (queue 136, Chess: the current context 0x1834c00, the renderer context 0x1836200): the generic renderer's context lies
   inside GLEngine's at +0x1600, so GLEngine's is the renderer's address minus 0x1600 (the generic renderer only:
   XENOS_GLD_STATE_AT 0x0c). The state check is then the same word read twice; the type 0x50 and the two copies of width
   and height must still agree (refreshWindow). gldCreateContext's address (r34) was not it: logged only. */
static uint32_t embeddedEngine(uint32_t context) {
#if XENOS_GLD_STATE_AT == 0x0c
  return context > kEmbedded ? context - kEmbedded : 0;
#else
  return createdEngine(context);
#endif
}

/* r34: gldCreateContext stored a new renderer context at `where` (its first argument): remember the pair */
void xenos_gld_app_gpu_created(uint32_t where) {
  uint32_t context = 0;
  unsigned i;
  if (!safeWord(where, &context) || !context) return;
  pthread_mutex_lock(&lock);
  for (i = 0; i < XGA_CONTEXTS && created[i].context && created[i].context != context; i++) {}
  if (i < XGA_CONTEXTS) { created[i].context = context; created[i].engine = where; }
  pthread_mutex_unlock(&lock);
  note("app created", context, where);
}

/* A window drawable's buffer, looked up again (it can move or change size between frames); the lock is held. */
static void refreshWindow(Drawable *d) {
  uint32_t engine = 0, state = 0, engineState = 0, type = 0, w = 0, h = 0, w2 = 0, h2 = 0, rowPixels = 0, address = 0;
  const uint32_t before = d->address, sizeBefore = d->width << 16 | d->height;
  uint32_t why = 0;
  int ok;
  if (!d->window) return;
  XenosEngineFrom from = XE_NONE;
  if (!safeWord(d->context + XENOS_GLD_STATE_AT, &state) || !state) why = 1;
  else engine = xenos_app_pick_engine(currentEngine(), embeddedEngine(d->context), state, kEngineState, safeWord, &from, &why);
  if (!why && (!safeWord(engine + kEngineType, &type) || type != kWindowType)) why = 4;
  (void)engineState;
  if (!why && (int)from != d->engineFrom) { note("app engine", engine, d->context << 4 | from); d->engineFrom = from; }
  ok = !why && safeWord(engine + kEngineWidth, &w) && safeWord(engine + kEngineHeight, &h) &&
       safeWord(engine + kEngineRowPixels, &rowPixels) && safeWord(engine + kEngineBuffer, &address) &&
       safeWord(engine + kEngineWidth2, &w2) && safeWord(engine + kEngineHeight2, &h2) && w2 == w && h2 == h &&
       w && h && w <= 2048 && h <= 2048 && rowPixels >= w && rowPixels <= 4096 && address >= 0x1000 && !(address & 3);
  if (!ok) {
    d->address = 0;
    if (d->windowState != -1) note("app window refused", d->context, why ? why : 5);
    d->windowState = -1;
    return;
  }
  d->width = w; d->height = h; d->rowBytes = rowPixels * 4; d->address = address;
  if (d->windowState != 1 || address != before || (w << 16 | h) != sizeBefore) note("app window", w << 16 | h, address);
  d->windowState = 1;
}

static Drawable *findDrawable(uint32_t context, int make) {
  unsigned i;
  for (i = 0; i < XGA_CONTEXTS; i++) if (drawables[i].context == context) return &drawables[i];
  for (i = 0; make && i < XGA_CONTEXTS; i++) if (drawables[i].context == 0) { drawables[i].context = context; return &drawables[i]; }
  return NULL;
}

/* r20b: a sum over Apple's colour buffer (the attached off-screen drawable), to see whether a shadow call drew colour */
static uint32_t pictureSumOf(uint32_t context) {
  Drawable *d;
  uint32_t sum = 0, y, x;
  pthread_mutex_lock(&lock);
  if ((d = findDrawable(context, 0)) != NULL) refreshWindow(d);
  if (d != NULL && d->address)
    for (y = 0; y < d->height; y++) {
      const uint32_t *row = (const uint32_t *)(uintptr_t)(d->address + y * d->rowBytes);
      for (x = 0; x < d->width; x++) sum = sum * 31 + row[x];
    }
  pthread_mutex_unlock(&lock);
  return sum;
}

/* r46 (conf `capture N`): at frame N's end the drawable's rows as they are in memory, to
   /var/tmp/xenos-capture.<pid>.<frame>.raw: "XCAP", width, height, row bytes (big-endian words), then height rows of width
   ARGB words (the drawable's first row first); a line "app capture" says it (context, frame, width, height, bytes written) */
static void presentIdle(void);                       /* r46z */
static void captureHook(uint32_t context, uint32_t frame) {
  Drawable *d;
  uint32_t i, k, written = 0, head[4], w = 0, h = 0;
  if (conf.backgroundLast) {                         /* r46: a frame end without a GPU picture copied: Apple's frame */
    pthread_mutex_lock(&lock);
    if (!last.drew) last.valid = 0;
    last.drew = 0;
    pthread_mutex_unlock(&lock);
  }
  for (k = 0; k < conf.captures; k++)
    if (conf.capture[k] == frame) break;
  if (k == conf.captures) return;
  pthread_mutex_lock(&lock);
  presentIdle();                                     /* r46z: the picture drawn and shown */
  if (fsState == 1 && last.valid && last.context == context) {
    /* r46w: on the whole screen the drawable is not written: the GPU picture just shown (tiled, rows top) instead */
    const XenosBuffer *shown = conf.backgroundLast ? &pictureOld : &picture;
    const uint32_t pitch = (last.width + 31) & ~31u;
    uint32_t *row = malloc(last.width * 4), x;
    char path[96];
    int fd;
    w = last.width; h = last.height;
    snprintf(path, sizeof path, "/var/tmp/xenos-capture.%d.%u.raw", (int)getpid(), (unsigned)frame);
    fd = row != NULL && shown->cpu != NULL ? open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644) : -1;
    if (fd >= 0) {
      head[0] = 0x58434150u; head[1] = w; head[2] = h; head[3] = w * 4;
      if (write(fd, head, sizeof head) == (ssize_t)sizeof head) written += sizeof head;
      for (i = 0; i < h; i++) {
        for (x = 0; x < w; x++) row[x] = shown->cpu[((i / 32) * (pitch / 32) + x / 32) * 1024 + xenos_tile_word(x % 32, i % 32)];
        if (write(fd, row, w * 4) == (ssize_t)(w * 4)) written += w * 4;
      }
      close(fd);
    }
    free(row);
    d = NULL;
  } else if ((d = findDrawable(context, 0)) != NULL) refreshWindow(d);
  if (d != NULL && d->address) {
    char path[96];
    int fd;
    snprintf(path, sizeof path, "/var/tmp/xenos-capture.%d.%u.raw", (int)getpid(), (unsigned)frame);
    fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    w = d->width; h = d->height;
    if (fd >= 0) {
      head[0] = 0x58434150u; head[1] = w; head[2] = h; head[3] = d->rowBytes;
      if (write(fd, head, sizeof head) == (ssize_t)sizeof head) written += sizeof head;
      for (i = 0; i < h; i++)
        if (write(fd, (const void *)(uintptr_t)(d->address + i * d->rowBytes), w * 4) == (ssize_t)(w * 4)) written += w * 4;
      close(fd);
    }
  }
  pthread_mutex_unlock(&lock);
  if (say) {
    const uint32_t words[5] = {context, frame, w, h, written};
    say('D', "app capture", words, 5);
  }
}

static int drawableOf(uint32_t context, uint32_t *width, uint32_t *height) {
  Drawable *d;
  int ok = 0;
  pthread_mutex_lock(&lock);
  if ((d = findDrawable(context, 0)) != NULL) refreshWindow(d);
  if (d != NULL && d->address) { *width = d->width; *height = d->height; ok = 1; }
  pthread_mutex_unlock(&lock);
  return ok;
}

/* r36: the drawable's buffer as drawableOf found it (refreshed there at the same frame begin) */
static int pictureOf(uint32_t context, uint32_t *address, uint32_t *rowBytes) {
  Drawable *d;
  int ok = 0;
  pthread_mutex_lock(&lock);
  if ((d = findDrawable(context, 0)) != NULL && d->address) { *address = d->address; *rowBytes = d->rowBytes; ok = 1; }
  pthread_mutex_unlock(&lock);
  return ok;
}

void xenos_gld_app_gpu_attach(uint32_t context, uint32_t type, uint32_t words) {
  const uint32_t *w = (const uint32_t *)(uintptr_t)words;
  Drawable *d;
  pthread_mutex_lock(&lock);
  d = findDrawable(context, 1);
  if (d != NULL) {
    d->address = 0;                                    /* any other kind: no GPU frame */
    d->window = type == kWindowType; d->windowState = 0;   /* r23: a window's buffer is looked up at each frame */
    /* an off-screen drawable as the stock renderer takes it (docs/gpu-tiger-gl-stack.md): at most 2048 square, row bytes at
       least width times 4 */
    if (type == 0x35 && w != NULL && w[0] && w[1] && w[0] <= 2048 && w[1] <= 2048 && w[2] >= w[0] * 4 && w[3]) {
      d->width = w[0]; d->height = w[1]; d->rowBytes = w[2]; d->address = w[3];
    }
  }
  pthread_mutex_unlock(&lock);
  note("app drawable", context, d && d->address ? d->width << 16 | d->height : d && d->window ? kWindowType : 0);
}

void xenos_gld_app_gpu_forget(uint32_t context) {
  Drawable *d;
  pthread_mutex_lock(&lock);
  if ((d = findDrawable(context, 0)) != NULL) memset(d, 0, sizeof *d);
  { unsigned i; for (i = 0; i < XGA_CONTEXTS; i++) if (created[i].context == context) memset(&created[i], 0, sizeof created[i]); }
  pthread_mutex_unlock(&lock);
}

/* r46k (conf `copiers N`, with `copy block`): the copy threads, started once (xenos_app_copiers_start) */
static uint32_t copyTried;

static void copiersStart(void) {
  if (copyTried || !conf.copyBlock || conf.copiers < 2) return;
  copyTried = 1;
  note("app copiers", conf.copiers, xenos_app_copiers_start(conf.copiers));
}

/* r53b: the client opened once (the kernel's submission words read then); 1 if open. Since r53b also called from a frame
   dropped for its size under `fsdrop`: the drop comes before ready(), so a game whose frames were all dropped never opened
   the client (row 250 (A): no "app client" line) and kept the built-in 4,096 words. */
static int clientOpen(void) {
  if (clientState == 0) {
    clientState = -1;
    if (xenos_open(&client) == KERN_SUCCESS) {
      if (xenos_alloc(&client, kCommandBytes + kVertexBytes, &workGpu) == KERN_SUCCESS) clientState = 1;
      else xenos_close(&client);
    }
    note("app client", clientState == 1, 0);
    if (clientState == 1 && conf.submitKernel) {      /* r46p (A2): the kernel's XenosGPUSubmitWords, 4,096 without it */
      partWords = xenos_app_fs_words_cap(xenos_submit_words(&client), conf.fsDropCap, fsState == 1);   /* r53 */
      if (!conf.count && !conf.splitWords) xenos_raster_strip_limit = partWords;   /* r50f: under `split` C does not refuse */
      note("app submit words", partWords, xenos_raster_strip_limit);
    }
  }
  return clientState == 1;
}

static int ready(uint32_t pictureBytes) {
  if (!clientOpen()) return 0;
  if (picture.size < pictureBytes) {
    if (picture.size) xenos_free(&client, &picture);
    memset(&picture, 0, sizeof picture);
    if (xenos_alloc(&client, (pictureBytes + 4095) & ~4095u, &picture) != KERN_SUCCESS) { memset(&picture, 0, sizeof picture); return 0; }
  }
  if (conf.backgroundLast && pictureOld.size < pictureBytes) {   /* r46: the second picture, the last one lost */
    last.valid = 0;
    if (pictureOld.size) xenos_free(&client, &pictureOld);
    memset(&pictureOld, 0, sizeof pictureOld);
    if (xenos_alloc(&client, (pictureBytes + 4095) & ~4095u, &pictureOld) != KERN_SUCCESS) { memset(&pictureOld, 0, sizeof pictureOld); return 0; }
  }
  copiersStart();                                    /* r46k */
  return 1;
}

/* A1b: texture memory of at least bytes (4 KiB aligned, as xenos_raster wants), grown and kept like the picture. */
static int textureRoom(uint32_t bytes) {
  if (bytes == 0 || textures.size >= bytes) return 1;
  if (textures.size) xenos_free(&client, &textures);
  memset(&textures, 0, sizeof textures);
  if (xenos_alloc(&client, (bytes + 4095) & ~4095u, &textures) != KERN_SUCCESS) { memset(&textures, 0, sizeof textures); return 0; }
  return 1;
}

/* r40: the clock of "times on" (wraps every 71 minutes; differences only) */
static uint32_t nowMicroseconds(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return (uint32_t)tv.tv_sec * 1000000u + (uint32_t)tv.tv_usec;
}

/* r49b: xenos_wait, again when a signal ended it (0.0.6d7; never answered before), at most 3 more times; counted, the first 8
   noted (from the raster thread and the presenter: the count is atomic) */
static int32_t waitsAborted;
static kern_return_t waitFence(uint32_t sequence, uint32_t *completed, uint32_t *elapsed) {
  kern_return_t kr;
  int again = 0;
  while ((uint32_t)(kr = xenos_wait(&client, sequence, kWaitMS, completed, elapsed)) == kWaitAborted && again < 3) {
    again++;
    if (OSAtomicIncrement32(&waitsAborted) <= 8) note("app wait aborted, again", sequence, (uint32_t)again);
  }
  return kr;
}

/* Build, submit and wait part by part, then copy the picture into the drawable. 0: done. */
/* r52: xenos_app_fs.h's operations are XenosGPU's */
typedef char xenosAppFsOperations[XAF_ATTACH == kXenosGPUScreenAttach && XAF_PRESENT == kXenosGPUScreenPresent &&
                                  XAF_DETACH == kXenosGPUScreenDetach && XAF_STATUS == kXenosGPUScreenStatus ? 1 : -1];
static int screenCall(void *ctx, uint32_t operation, uint32_t argument, uint32_t *value) {
  return (int)xenos_screen((XenosClient *)ctx, operation, argument, value);
}

/* r52 (c1, gpusys's review of 12-28): the submission's words asked again after the attach and after the full screen ends
   (xenos_client.h's rule); before r52 they were read once, before any attach, so the attached client's larger number
   (XenosGPUSubmitWordsFullScreenOnly) never reached the frame's parts. A frame being built keeps the number it began with. */
static void wordsAgain(void) {
  uint32_t now;
  if (!conf.submitKernel || clientState != 1) return;
  now = xenos_app_fs_words_cap(xenos_submit_words(&client), conf.fsDropCap, fsState == 1);   /* r53 */
  if (!xenos_app_fs_words_changed(partWords, now)) return;
  partWords = now;
  if (!conf.count && !conf.splitWords) xenos_raster_strip_limit = partWords;
  note("app submit words again", partWords, xenos_raster_strip_limit);
}

/* r52 (b1): the full screen given up while the status may say attached: detach (2 detached, 1 not attached, 0 refused) */
static void fsRelease(void) {
  note("app fullscreen given up, detach", (uint32_t)xenos_app_fs_release(screenCall, &client), fsFrames);
  wordsAgain();
}

/* r46w: the attach was ended (the watchdog or a detach): attach again from the next GPU frame on, at most kFsAgainMost times */
static int ended(uint32_t why) {
  uint32_t status = 0;
  note("app fullscreen ended", why, fsFrames);
  xenos_screen(&client, kXenosGPUScreenStatus, 0, &status);   /* r52 (c1): a status of 0 ends libxenos's attached number */
  fsState = ++fsAgain > kFsAgainMost ? -1 : 0;
  fsSeen = (uint32_t)conf.fullScreen;                /* no second wait for the N-th frame */
  wordsAgain();                                      /* r53: after the state, so a cap applies again while not attached */
  return 0;
}

/* r49b: a copy submit or Present answered Busy or a timeout: the attach is kept, this frame is not shown, the next one tries
   (before: the full screen given up for the run). Noted the first 8 times, then every 256th. */
static uint32_t fsSkipped;
static int skipped(const char *what, uint32_t kr, uint32_t count) {
  if (++fsSkipped <= 8 || fsSkipped % 256 == 0) note(what, kr, count);
  return 0;
}

/* r49c (gpusys's suggestion, notes 12-26 22:42; decision 67): any other answer while attached: the screen's status decides.
   0 (not attached: the watchdog or a detach ended it) attaches again from the next GPU frame (as r46w's answers do); attached
   or on the way back, or the GPU lost (0xe00002ed): the full screen is given up for the run, as before. */
static int failedAnswer(const char *what, uint32_t kr, uint32_t a, uint32_t b) {
  uint32_t status = 1;
  if (kr != kGpuLost && xenos_screen(&client, kXenosGPUScreenStatus, 0, &status) == KERN_SUCCESS && status == 0) {
    note(what, a, b);
    return ended(kr);
  }
  fsState = -1;
  note(what, a, b);
  fsRelease();                                       /* r52 (b1) */
  return 0;
}

/* r46v, as a function since r53: the full screen's buffer and the attach (1 if attached; on a refusal the full screen is
   given up for the run, as before). Called on the N-th GPU frame, and under `fsdrop` on a frame dropped for its size. */
static int fsAttach(void) {
  kern_return_t kr;
  if (fsBuffer.size == 0 && xenos_alloc(&client, kFsBytes, &fsBuffer) != KERN_SUCCESS) {
    memset(&fsBuffer, 0, sizeof fsBuffer);
    fsState = -1;
    note("app fullscreen no memory", kFsBytes, 0);
    return 0;
  }
  kr = xenos_screen(&client, kXenosGPUScreenAttach, kXenosFullScreenAttach, &fsBack);
  if ((uint32_t)kr == kFsBusy && fsAgain > 0) return 0;   /* r46w: the way back of the last end is not done: the next frame */
  if (kr != KERN_SUCCESS) { fsState = -1; note("app fullscreen attach refused", (uint32_t)kr, fsBack); return 0; }
  if (!xenos_app_fs_back_ok(fsBack)) {             /* r52 (b1): 0 or not 4 KiB aligned is no back buffer (K10: a fence number) */
    fsState = -1;
    note("app fullscreen attach no buffer", fsBack, fsAgain);
    fsRelease();
    return 0;
  }
  fsState = 1;
  note("app fullscreen attached", fsBack, fsAgain);
  wordsAgain();                                      /* r52 (c1) */
  return 1;
}

/* r46v: picture (the frame just drawn, tiled ARGB, width x height, rows top) onto the full screen; 1 if presented */
static int fullScreenFrame(uint32_t pictureGpu, uint32_t width, uint32_t height) {
  Xenos2DSurface src, dst;
  Xenos2DScratch scratch;
  Xenos2DOp op[3];
  XenosCmd cmd;
  uint32_t o, c, chunks, slot = 0, sequence = 0, reason = 0, word = 0, next = 0, inner, left;
  kern_return_t kr;
  if (fsState < 0) return 0;
  if (fsState == 0 && ++fsSeen < (uint32_t)conf.fullScreen) return 0;   /* attach at the N-th GPU frame (after the level load) */
  if (fsState == 0 && !fsAttach()) return 0;
  if (!xenos_2d_surface_init(&src, pictureGpu, width, height) || !xenos_2d_surface_init(&dst, fsBack, kFsWidth, kFsHeight)) return 0;
  dst.format = XENOS_2D_SCANOUT;
  inner = width * kFsHeight / height;                /* the frame's shape at the screen's height */
  if (inner > kFsWidth) inner = kFsWidth;
  left = (kFsWidth - inner) / 2;
  memset(op, 0, sizeof op);
  op[0].kind = op[1].kind = XENOS_2D_FILL;
  op[0].dst = op[1].dst = op[2].dst = dst;
  op[0].color = op[1].color = 0xFF000000u;
  op[0].rect.right = left; op[0].rect.bottom = kFsHeight;
  op[1].rect.left = left + inner; op[1].rect.right = kFsWidth; op[1].rect.bottom = kFsHeight;
  op[2].kind = XENOS_2D_COPY;
  op[2].src = src;
  op[2].rect.left = left; op[2].rect.right = left + inner; op[2].rect.bottom = kFsHeight;
  op[2].scaled = op[2].linear = 1;
  op[2].ds = (float)width / inner;
  op[2].dt = (float)height / kFsHeight;
  xenos_cmd_init(&cmd, (uint32_t *)fsBuffer.cpu, xenos_submit_words(&client) < kFsCommands / 4 ? xenos_submit_words(&client) : kFsCommands / 4);
  for (o = 0; o < 3; o++) {
    if (op[o].rect.left >= op[o].rect.right) continue;   /* no side bars at 16:9 */
    chunks = xenos_2d_chunks(&op[o]);
    if (chunks == 0 || slot + chunks > XENOS_2D_MAX_CHUNKS) { note("app fullscreen chunks", o, chunks); return 0; }
    scratch.gpu = fsBuffer.gpu + kFsCommands + slot * XENOS_2D_SCRATCH_CHUNK;
    scratch.cpu = fsBuffer.cpu + (kFsCommands + slot * XENOS_2D_SCRATCH_CHUNK) / 4;
    for (c = 0; c < chunks; c++)
      if (!xenos_2d_record(&cmd, &op[o], c, &scratch)) { note("app fullscreen record", o, c); return 0; }
    slot += chunks;
  }
  if (cmd.overflow) { note("app fullscreen overflow", cmd.count, 0); return 0; }
  kr = xenos_submit(&client, &fsBuffer, 0, cmd.count, &sequence, &reason, &word);
  if (kr != KERN_SUCCESS) {
    if ((uint32_t)kr == kFsOldBuffer) return ended((uint32_t)kr);   /* r46w */
    if ((uint32_t)kr == kFsBusy || (uint32_t)kr == kFsTimeout) return skipped("app fullscreen submit busy", (uint32_t)kr, fsSkipped + 1);   /* r49b */
    return failedAnswer("app fullscreen submit refused", (uint32_t)kr, reason, word);   /* r49c */
  }
  kr = xenos_screen(&client, kXenosGPUScreenPresent, sequence, &next);
  if (kr != KERN_SUCCESS) {
    if ((uint32_t)kr == kFsEnded) return ended((uint32_t)kr);       /* r46w */
    if ((uint32_t)kr == kFsBusy || (uint32_t)kr == kFsTimeout) return skipped("app fullscreen present busy", (uint32_t)kr, fsSkipped + 1);   /* r49b */
    return failedAnswer("app fullscreen present failed", (uint32_t)kr, (uint32_t)kr, fsFrames);   /* r49c */
  }
  fsBack = next;
  fsFrames++;
  if (fsFrames == 1) {                               /* 2: shown (gpusys: any client may ask) */
    uint32_t status = 0;
    const kern_return_t s = xenos_screen(&client, kXenosGPUScreenStatus, 0, &status);
    note("app fullscreen first frame, status", (uint32_t)s, status);
  }
  if (fsFrames % 300 == 0) note("app fullscreen frames", fsFrames, 0);
  return 1;
}

/* r46z (decision 61 (iii), conf `present thread`): the presenter. On the whole screen with `background last`, the drawing thread
   submits the frame's last part without waiting and hands it over: this thread waits for its fence, copies the picture onto the
   screen and presents (gpusys's rules, docs/gpusys-fullscreen-next.md: one presenting thread writes `back`; Present gets the
   copy's own fence; the next GPU frame draws into the other picture). The drawing thread waits until the presenter is idle before
   it builds the next frame (the command and vertex memory are reused), before a capture and before the picture's memory changes.
   The presenter never takes `lock`. */
static pthread_mutex_t presentLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t presentChange = PTHREAD_COND_INITIALIZER;
static int presentState;                             /* 0 not started, 1 running, -1 refused */
static XenosAppFlight flight0 = {0, 0, 0, {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}}, -1};   /* r56b: under presentLock (lastSet: the drawing thread's) */
static uint32_t presentHanded, presentLate;

static void *presenter(void *unused) {
  (void)unused;
  for (;;) {
    uint32_t sequence, pictureGpu, width, height, completed = 0, elapsed = 0;
    pthread_mutex_lock(&presentLock);
    while (!flight0.busy) pthread_cond_wait(&presentChange, &presentLock);
    {
      const XafSlot at = xaf_oldest(&flight0);       /* r56b: the oldest frame handed */
      sequence = at.sequence; pictureGpu = at.picture; width = at.width; height = at.height;
    }
    pthread_mutex_unlock(&presentLock);
    if (waitFence(sequence, &completed, &elapsed) != KERN_SUCCESS || completed < sequence)
      note("app present wait failed", sequence, completed);
    else if (!fullScreenFrame(pictureGpu, width, height))
      presentLate++;                                 /* not shown (an end, a refusal): its note says why */
    pthread_mutex_lock(&presentLock);
    xaf_done(&flight0);                              /* r56b: one frame done */
    pthread_cond_broadcast(&presentChange);
    pthread_mutex_unlock(&presentLock);
  }
  return NULL;
}

static void presentIdle(void) {
  if (presentState != 1) return;
  pthread_mutex_lock(&presentLock);
  while (flight0.busy) pthread_cond_wait(&presentChange, &presentLock);
  pthread_mutex_unlock(&presentLock);
}

/* r56 (conf `inflight 2`, row 305: the players waited 16 % of their time in presentIdle, the GPU's frame, its copy and the
   flip, while the build of the next frame waited): a frame on the whole screen waits only until at most one frame handed is
   not done, so the frame two back is copied (its picture is this frame's) and its fence passed (its command and vertex set is
   this frame's: two sets, in turn). The GPU runs the ring in order (one FIFO for every client, the kernel's command gate), so
   this frame's draws follow the copy before them. What the CPU writes that the frame before may still read waits as before
   (presentIdle): a picture or texture area that grows, a frame whose textures are written from the area's bottom again or at
   its top (copies dropped, not placed, never kept, no cache). */
static void presentRoom(int limit) {
  if (presentState != 1) return;
  pthread_mutex_lock(&presentLock);
  while (flight0.busy > limit) pthread_cond_wait(&presentChange, &presentLock);
  pthread_mutex_unlock(&presentLock);
}
static XenosBuffer workTwo;                          /* r56: the second command and vertex set */
static int workTwoState;                             /* 0 not tried, 1 there, -1 refused */
static uint32_t flightFrames, flightDrains[4];       /* frames drawn in flight; drained: growth, textures, more bands, the end */
static int flightReady(void) {
  if (workTwoState == 0) {
    workTwoState = xenos_alloc(&client, kCommandBytes + kVertexBytes, &workTwo) == KERN_SUCCESS ? 1 : -1;
    if (workTwoState < 0) memset(&workTwo, 0, sizeof workTwo);
    note("app inflight memory", workTwoState == 1, kCommandBytes + kVertexBytes);
  }
  return workTwoState == 1;
}
static void flightDrain(int flight, int why) {
  if (!flight) return;
  presentIdle();
  flightDrains[why]++;
}
static int flightAgain(int flight) { flightDrain(flight, 2); return 1; }   /* r56: the frame again with more bands */

/* r50: the frame's first plan (xenos_raster_start_bands) with the last built frame's bands as the hint, halved every 32nd frame
   to find the way down; a note every 600 frames: the frames, those started with more than one band, the plans given up */
static uint32_t lastBands, bandsStarted, bandsFiner, bandsAgain;
static void startBands(XenosRaster *r) {
  uint32_t hint = lastBands;
  if ((bandsStarted & 31) == 31 && hint > 1) hint /= 2;
  if (xenos_raster_start_bands(r, partWords, hint) > 1) bandsFiner++;
  if (++bandsStarted % 600 == 0) note("app start bands", bandsStarted, bandsFiner | bandsAgain << 16);
}

static int presentStart(void) {
  if (presentState == 0) {
    pthread_t t;
    presentState = pthread_create(&t, NULL, presenter, NULL) == 0 ? 1 : -1;
    if (presentState == 1) pthread_detach(t);
    note("app present thread", presentState == 1, 0);
  }
  return presentState == 1;
}

/* r47a (conf `hide window`): while the frames are shown on the whole screen, the program's visible windows are ordered out, so
   Apple's swap (glsSwapBuffers) does not wait on the WindowServer for a window nobody sees (row 184: 16 to 19 ms a frame); the
   application stays active and keeps the keyboard (row 184's hide of the whole application took it). Ordered back in when the
   frames are no longer shown. Called on the drawing thread (the program's main thread for Quake 3, r_smp 0); AppKit through
   the Objective-C runtime found by dlsym (no new import). */
typedef void *(*MsgSend)(void *, void *);
typedef void *(*MsgSendObject)(void *, void *, void *);
typedef void *(*MsgSendIndex)(void *, void *, unsigned long);
typedef signed char (*MsgSendBool)(void *, void *);
enum { kHiddenMost = 4 };
static void *hidden[kHiddenMost];
static uint32_t hiddenCount, hideTried, hideSwitches;
static void *(*getClass)(const char *);
static void *(*getSel)(const char *);
static void *msgSend;

/* r58b (conf `hide cover`; row 326): a play needs the program's window out of sight as the scripted runs do (Apple's swap waits
   16 to 19 ms a frame for one in sight), but a click must not reach the desktop under it. So a black window of the program's own
   stands in its place over the main screen while the frames are shown: it draws nothing, so nothing waits for it, and clicks,
   pointer moves and keys stay the program's events. Titled, because a borderless window cannot become the key window (no
   pointer moves without one); the frames hide its title bar as they hide everything. One window, kept; its store is given back
   while it is out (oneShot). */
typedef struct { float x, y, width, height; } CoverRect;      /* CGRect and NSRect of 32-bit Mac OS X */
static void *cover;
static int coverTried;

static void coverShow(int show) {
  void *(*const plain)(void *, void *) = (MsgSend)msgSend;
  if (conf.hideWindow != 2) return;
  if (!coverTried && show) {
    uint32_t (*mainDisplay)(void) = (uint32_t (*)(void))dlsym(RTLD_DEFAULT, "CGMainDisplayID");
    CoverRect (*bounds)(uint32_t) = (CoverRect (*)(uint32_t))dlsym(RTLD_DEFAULT, "CGDisplayBounds");
    void *window = getClass("NSWindow"), *color = getClass("NSColor");
    coverTried = 1;
    if (mainDisplay && bounds && window && color) {
      CoverRect r = bounds(mainDisplay());
      r.x = r.y = 0;
      cover = plain(window, getSel("alloc"));
      if (cover) cover = ((void *(*)(void *, void *, CoverRect, unsigned, unsigned long, signed char))msgSend)(
          cover, getSel("initWithContentRect:styleMask:backing:defer:"), r, 1 /* titled */, 2 /* buffered */, 0);
      if (cover) {
        ((void (*)(void *, void *, signed char))msgSend)(cover, getSel("setReleasedWhenClosed:"), 0);
        ((void (*)(void *, void *, signed char))msgSend)(cover, getSel("setOneShot:"), 1);
        ((void (*)(void *, void *, signed char))msgSend)(cover, getSel("setAcceptsMouseMovedEvents:"), 1);
        ((MsgSendObject)msgSend)(cover, getSel("setBackgroundColor:"), plain(color, getSel("blackColor")));
      }
      note("app hide cover made", cover != NULL, (uint32_t)r.width << 16 | (uint32_t)r.height);
    }
  }
  if (cover) ((MsgSendObject)msgSend)(cover, getSel(show ? "makeKeyAndOrderFront:" : "orderOut:"), NULL);
}

static void windowsOut(int out) {
  if (!conf.hideWindow || (out != 0) == (hiddenCount != 0 || (hideTried & 2))) return;
  if (!(hideTried & 1)) {
    hideTried |= 1;
    getClass = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "objc_getClass");
    getSel = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "sel_getUid");
    msgSend = dlsym(RTLD_DEFAULT, "objc_msgSend");
    note("app hide window runtime", getClass != NULL && getSel != NULL, msgSend != NULL);
  }
  if (getClass == NULL || getSel == NULL || msgSend == NULL) return;
  if (out) {
    void *app = getClass("NSApplication") ? ((MsgSend)msgSend)(getClass("NSApplication"), getSel("sharedApplication")) : NULL;
    void *windows = app ? ((MsgSend)msgSend)(app, getSel("windows")) : NULL;
    if (conf.hideWindow == 2) coverShow(1);          /* before the count below: the cover may be made now; it is skipped there */
    if (conf.hideWindow == 2 && cover == NULL) { hideTried |= 2; return; }   /* no cover: the window stays, as `hide none` */
    unsigned long i, n = windows ? (unsigned long)((MsgSend)msgSend)(windows, getSel("count")) : 0;
    for (i = 0; i < n && hiddenCount < kHiddenMost; i++) {
      void *w = ((MsgSendIndex)msgSend)(windows, getSel("objectAtIndex:"), i);
      if (w && w != cover && ((MsgSendBool)msgSend)(w, getSel("isVisible"))) {
        ((MsgSendObject)msgSend)(w, getSel("orderOut:"), NULL);
        hidden[hiddenCount++] = w;
      }
    }
    hideTried |= 2;                                  /* tried while shown: once per showing, even with no window found */
  } else {
    uint32_t i;
    for (i = 0; i < hiddenCount; i++) ((MsgSendObject)msgSend)(hidden[i], getSel("orderFront:"), NULL);
    if (hiddenCount) ((MsgSend)msgSend)(hidden[0], getSel("makeKeyWindow"));
    if (cover) coverShow(0);                         /* after the program's own window is back in front */
    hiddenCount = 0;
    hideTried &= ~2u;
  }
  hideSwitches++;
  note(out ? "app hide window out" : "app hide window in", hiddenCount, hideSwitches);
}

static int draw(uint32_t context, XenosRaster *r) {
  uint32_t tBuild = 0, tWait = 0, parts = 0, t0 = 0, t1, tAgain = 0, again = 0;
  int placing = 0, written = 0;        /* r46: xtp_place called; the textures not placed converted */
  XenosBands plan;
  XenosRasterMemory m;
  Drawable d;
  uint32_t band = 0, sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
  uint32_t batchAt = 0, pieceSequence = 0;          /* r50f: a split band's next batch; the fence of the piece before (0: none) */
  int result = -1, handOver = 0;
  int flight, set = 0, limit = 0;                    /* r56: this frame drawn while the frame before is in flight; its set */
  XenosBuffer *work;
  pthread_mutex_lock(&lock);
  flight = xaf_begin(&flight0, conf.inflight == 2 && clientState == 1 && presentState == 1 && conf.presentThread && conf.fullScreen &&
                     conf.rowsTop && conf.backgroundLast && fsState == 1 && flightReady(), &set, &limit);
  if (flight) flightFrames++;
  presentRoom(limit);                                /* r46z: the last frame's copy and Present done; r56b: in flight, the frame two back */
  work = set ? &workTwo : &workGpu;
  if (conf.rasterThread < 2) windowsOut(fsState == 1);   /* r47a; r48c: under `raster pipeline` from frameEndHook */
  {
    Drawable *found = findDrawable(context, 0);
    if (found != NULL) refreshWindow(found);
    if (found == NULL || !found->address || found->width != r->width || found->height != r->height) goto done;
    d = *found;
  }
  const uint32_t splitNow = xenos_app_fs_split_words(conf.splitWords, fsState);   /* r52 (b2): split only while attached */
  if (conf.count || conf.splitWords) {               /* r52 (b2): under `split` too, which drops such frames while not attached */
    /* r46n: the frame's bands as C counted them to its end (with their own words and the margin): the fullest, its band, the
       bands, the batches; a frame whose fullest band is over one submission is not drawn (1 in the last word) */
    static uint32_t countFrames;
    uint32_t k, most = 0, at = 0;
    for (k = 0; k < r->strips; k++) {
      const uint32_t w = xenos_raster_strip_count(r, k);
      if (w > most) { most = w; at = k; }
    }
    if (conf.count) {
      const uint32_t w[7] = {context, countFrames++, most, at, r->strips, r->batches, most > partWords};
      if (say) say('D', "app count", w, 7);
    }
    if (xenos_app_fs_frame(most, partWords, splitNow) == XAF_FRAME_SPLIT) {
      /* r50f: such a frame is drawn with its band split over submissions: counted and noted as the frames over were */
      static uint32_t overSplit;
      if (overSplit++ % 60 == 0) note("app frame over a submission split", overSplit, most | at << 24);
    } else if (xenos_app_fs_frame(most, partWords, splitNow) == XAF_FRAME_DROP) {
      /* r50 (row 201: 1,246 frames of Q3DM0's start dropped so in 113 s, strip 7 at about 8,060 words): counted, noted at the
         first and every 60th: the frames so dropped, the fullest strip's words, its strip */
      static uint32_t over;
      if (over++ % 60 == 0) note("app frame over a submission", over, most | at << 24);
      /* r53 (`fsdrop`): this frame counts toward `fullscreen N`; when the attach is due it comes now, without a picture, and
         the next frame is built with the attached client's words (c1). r53b: the client opened here if no frame opened it.
         r53c: with `present thread` (the scripts' and the plays' conf) the presenter counts and attaches in fullScreenFrame;
         it is waited for to be idle first (presentIdle), and as only this thread hands it frames, it stays idle meanwhile. */
      if (conf.fsDrop && conf.fullScreen && conf.rowsTop && fsState == 0 && clientOpen()) {
        presentIdle();
        if (xenos_app_fs_attach_on_drop(1, fsState, ++fsSeen, (uint32_t)conf.fullScreen) && fsAttach())
          note("app fullscreen attached on a dropped frame", partWords, fsSeen);
      }
      last.valid = 0;                                  /* the drawable keeps the last picture, but no frame of it is known */
      result = 0;
      goto done;
    }
  }
  startBands(r);                                     /* r50: the plan C's strip counts say fits (row 201's mirror) */
  if (!xenos_raster_plan(r, &plan)) goto done;             /* r45: the frame's plan, shared with the build */
  {
    const uint32_t need = xenos_raster_texture_bytes(r) != 0 && conf.cacheMiB && xenos_raster_texture_bytes(r) < conf.cacheMiB << 20 ?
                          conf.cacheMiB << 20 : xenos_raster_texture_bytes(r);
    if (picture.size < plan.destBytes || (conf.backgroundLast && pictureOld.size < plan.destBytes) || (need && textures.size < need))
      flightDrain(flight, 0);                        /* r56: memory the frame before may read is freed */
  }
  if (xenos_raster_vertex_bytes(r) > kVertexBytes || (xenos_raster_texture_bytes(r) != 0 && !conf.textures) || !ready(plan.destBytes) ||
      !textureRoom(xenos_raster_texture_bytes(r) != 0 && conf.cacheMiB && xenos_raster_texture_bytes(r) < conf.cacheMiB << 20 ?
                   conf.cacheMiB << 20 : xenos_raster_texture_bytes(r))) {
    if (xenos_raster_texture_bytes(r) != 0) note("app texture memory", xenos_raster_texture_bytes(r), textures.size);
    goto done;
  }
  memset(&m, 0, sizeof m);
  memset(xenos_raster_spent, 0, sizeof xenos_raster_spent);     /* r46 */
  xenos_raster_texels = 0;
  m.vertexGpu = work->gpu + kCommandBytes;
  m.vertexCpu = work->cpu + kCommandBytes / 4;
  m.vertexBytes = kVertexBytes;
  m.pictureGpu = picture.gpu;
  m.memory = rasterMemory;
  if (xenos_raster_texture_bytes(r) != 0) {           /* A1b */
    const uint32_t resets = place.resets, unplaced = place.unplaced;
    m.textureGpu = textures.gpu;
    m.textureCpu = textures.cpu;
    m.textureBytes = textures.size;
    if (conf.cacheMiB) { xtp_place(&place, r, textures.gpu, textures.size); placing = 1; }   /* r46 */
    if (!conf.cacheMiB || place.resets != resets || place.unplaced != unplaced) flightDrain(flight, 1);   /* r56: from the bottom */
  }
  if (conf.backgroundLast) {                         /* r46: the background from the last picture, if the drawable still holds it */
    if (fsState == 1 && r->background && last.valid && last.context == context && last.width == r->width && last.height == r->height) {
      m.backgroundGpu = pictureOld.gpu;              /* r46v: on the whole screen the last GPU picture is the background */
      lastUsed++;
    } else if (r->background && last.valid && conf.rowsTop && last.context == context && last.address == d.address &&
        last.width == r->width && last.height == r->height && last.rowBytes == d.rowBytes) {
      if (xenos_app_picture_matches(&plan, pictureOld.cpu, (const uint8_t *)(uintptr_t)d.address, d.rowBytes, conf.rowsTop, 64)) {
        m.backgroundGpu = pictureOld.gpu;
        lastUsed++;
      } else if (say && ++lastDiffers <= 16) {
        const uint32_t w[3] = {context, lastUsed, lastDiffers};
        say('D', "app background differs", w, 3);
      }
    }
    last.valid = 0;                                  /* until this frame's picture is in the drawable */
  }
  if (flight && placing) {                           /* r56: a texture never kept is written at the area's top every frame */
    uint32_t i;
    for (i = 0; i < r->textures; i++)
      if (!xtp_keepable(&r->texture[i]) && !(r->texture[i].id == XR_BACKGROUND_ID && m.backgroundGpu)) { flightDrain(flight, 1); break; }
  }
  while (band < plan.bands) {
    const uint32_t from = band, fromBatch = batchAt;
    XenosCmd cmd;
    uint32_t words;
    xenos_cmd_init(&cmd, (uint32_t *)work->cpu, partWords);   /* r46p */
    if (conf.times) t0 = nowMicroseconds();
    words = splitNow ? xenos_raster_build_split(r, &m, &cmd, &band, &batchAt) : xenos_raster_build_part(r, &m, &cmd, &band);
    written |= (int)xenos_raster_build_uploaded;
    if (conf.times) { t1 = nowMicroseconds(); tBuild += t1 - t0; t0 = t1; }
    const int moved = band > from || (band == from && batchAt > fromBatch);   /* r50f */
    if ((words == 0 || !moved) && xenos_raster_build_why == XR_BUILD_BAND_OVERFLOW && xenos_raster_more_bands(r) &&
        xenos_raster_plan(r, &plan) && flightAgain(flight) && ready(plan.destBytes)) {      /* the picture's memory for the new plan too */
      /* r45: a band longer than one submission: the whole frame again with more, smaller bands (the parts already done wrote
         the picture in the old plan's layout; every band of the new plan writes it again) */
      const uint32_t w[4] = {context, from, plan.bands, xenos_raster_build_batch};
      if (say) say('D', "app more bands", w, 4);
      if (conf.times) tAgain = tBuild;              /* r46: the build time so far is spent on plans given up */
      bandsAgain++;                                  /* r50 */
      again++;
      if (conf.uploadsOnce && (xenos_raster_build_uploaded || m.uploaded)) m.uploaded = 1;   /* r46 */
      m.pictureGpu = picture.gpu;                          /* ready may have given the picture new memory */
      band = 0;
      batchAt = 0;
      pieceSequence = 0;
      continue;
    }
    if (words == 0 || !moved) {
      /* r44: the band, the bands, why (XR_BUILD_*), the first batch that did not fit, the batches, the textures */
      const uint32_t w[6] = {from, plan.bands, xenos_raster_build_why, xenos_raster_build_batch, r->batches, r->textures};
      if (say) say('D', "app build failed", w, 6);
      goto done;
    }
    if (xenos_submit(&client, work, 0, words, &sequence, &reason, &word) != KERN_SUCCESS) { note("app submit refused", reason, word); goto done; }
    if (pieceSequence) {
      /* r50f: the part after a piece of a split band: another client's submission between the two (a gap in the fence
         sequence, which counts every client's submissions) may have drawn over the band's EDRAM; counted and noted, the frame
         kept [what to do then: for later] */
      if (sequence != pieceSequence + 1) note("app split fence gap", ++splitGaps, sequence - pieceSequence);
    }
    pieceSequence = 0;
    if (batchAt) {
      pieceSequence = sequence;
      if (splitPieces++ % 600 == 0) note("app split piece", splitPieces, words | band << 24);
    }
    if (band >= plan.bands && conf.presentThread && conf.fullScreen && conf.rowsTop && conf.backgroundLast && fsState == 1 && presentStart()) {
      handOver = 1;                                  /* r46z: the last part's wait is the presenter's */
      parts++;
      break;
    }
    if (waitFence(sequence, &completed, &elapsed) != KERN_SUCCESS || completed < sequence) {
      note("app wait failed", sequence, completed);
      goto done;
    }
    if (conf.times) tWait += nowMicroseconds() - t0;
    parts++;
  }
  {
    /* r45 (decision 47 c): the frame's bands, parts, the fullest band at the finest plan (words, with its own and the margin),
       the bands batches reach beyond their first, the batches, and C's refusal (the words its band wanted, the band; 0 0: none);
       every frame of the first 256, then every 32nd */
    static uint32_t framesTold;
    if (say && (framesTold < 256 || framesTold % 32 == 0)) {
      const uint32_t w[11] = {context, framesTold, plan.bands, parts, xenos_raster_fullest_strip(r), r->stripMembers - r->batches, r->batches,
                              r->tooLongWanted, r->tooLongStrip, splitPieces, splitGaps};   /* r50f: the last two */
      say('D', "app bands", w, conf.splitWords ? 11 : 9);
    }
    framesTold++;
    lastBands = plan.bands;                          /* r50: the next frame's hint */
  }
  if (conf.times) t0 = nowMicroseconds();
  if (!handOver) {                                   /* r56: shown or copied here: nothing of this client's may be in flight */
    flightDrain(flight, 3);
    xaf_not_handed(&flight0);
  }
  if (handOver) {                                    /* r46z: the presenter waits, copies and presents */
    pthread_mutex_lock(&presentLock);
    while (flight0.busy > 1) pthread_cond_wait(&presentChange, &presentLock);   /* r56: a slot free (always so after presentRoom) */
    xaf_hand(&flight0, sequence, picture.gpu, r->width, r->height, set);
    presentHanded++;
    pthread_cond_broadcast(&presentChange);
    pthread_mutex_unlock(&presentLock);
    if (presentHanded % 300 == 0) note("app present handed", presentHanded, presentLate);
    if (flight && flightFrames % 600 == 0) {         /* r56: the frames in flight, drained for growth, textures, more bands, the end */
      const uint32_t w[5] = {flightFrames, flightDrains[0], flightDrains[1], flightDrains[2], flightDrains[3]};
      if (say) say('D', "app inflight", w, 5);
    }
  } else if (conf.fullScreen && conf.rowsTop && fullScreenFrame(picture.gpu, r->width, r->height)) {
    /* r46v: on the whole screen; the drawable is not written (the window behind keeps an older picture) */
  } else if (conf.copyBlock) xenos_app_copy_picture_shared(&plan, picture.cpu, (uint8_t *)(uintptr_t)d.address, d.rowBytes, conf.rowsTop);   /* r46k */
  else xenos_app_copy_picture(&plan, picture.cpu, (uint8_t *)(uintptr_t)d.address, d.rowBytes, conf.rowsTop);
  if (conf.backgroundLast) {                         /* r46: this picture is the last one; the next frame resolves into the other */
    const XenosBuffer was = picture;
    picture = pictureOld;
    pictureOld = was;
    last.context = context; last.address = d.address; last.width = r->width; last.height = r->height; last.rowBytes = d.rowBytes;
    last.valid = last.drew = 1;
  }
  if (conf.times) {
    const uint32_t words[6] = {context, tBuild, tWait, nowMicroseconds() - t0, parts, xenos_raster_texture_bytes(r)};

    /* r46 (G-2): the build's parts: the textures, the texels converted, the vertices, the commands, the time in plans given up
       (the build time before the last "app more bands"), the builds again, the parts */
    const uint32_t split[8] = {context, xenos_raster_spent[0], xenos_raster_texels, xenos_raster_spent[1], xenos_raster_spent[2], tAgain,
                                again, parts};
    if (say) say('D', "app gpu times", words, 6);
    if (say) say('D', "app build times", split, 8);
    if (say && conf.backgroundLast) {
      /* r46: the background read from the last picture in this frame (1) or not (0), and since the start: frames so, frames
         whose drawable no longer matched the last picture */
      const uint32_t b[4] = {context, m.backgroundGpu != 0, lastUsed, lastDiffers};
      say('D', "app background last", b, 4);
    }
    if (say && placing) {
      /* r46: the texture copies: this frame's found and made, the MiB found (not converted), and since the start: the
         times every copy was dropped for room, the frames not placed */
      const uint32_t c[6] = {context, place.frameHits, place.frameMisses, place.frameBytesKept >> 20, place.resets, place.unplaced};
      say('D', "app texture cache", c, 6);
    }
  }
  result = 0;
done:
  if (result != 0 || !handOver) xaf_not_handed(&flight0);   /* r56: the next frame waits for every frame handed (presentIdle) */
  if (placing) xtp_done(&place, written);
  pthread_mutex_unlock(&lock);
  return result;
}

static int submitHook(uint32_t context, XenosRaster *frame) { return draw(context, frame); }
/* r48c: under `raster pipeline` draw runs on the queue's thread: AppKit's windows are ordered on the drawing thread instead */
static void frameEndHook(uint32_t context) { (void)context; windowsOut(fsState == 1); }
/* r53g (decision 109 (c)): an Apple frame while attached asks the screen's status; an end (0) is taken as a failed present's
   answer is (ended: the next GPU frame attaches again), and the game's windows come back at once */
static uint32_t fsAppleEnds;
static void appleEndHook(uint32_t context) {
  (void)context;
  if (fsState != 1) return;
  pthread_mutex_lock(&lock);
  presentIdle();                                     /* the last GPU frame's copy and Present done */
  if (xenos_app_fs_apple_frame(screenCall, &client, fsState)) {
    fsAppleEnds++;
    note("app fullscreen end seen on an apple frame", fsAppleEnds, fsFrames);
    ended(kFsAppleEnd);
    windowsOut(0);
  }
  pthread_mutex_unlock(&lock);
}
/* A move with depth: U2 (Apple's depth buffer) is not read. With depth off the glue redoes depth with Apple's clear and never
   asks for it here; with "depth shadow" (r20) Apple's depth is already its own, so the colour is all a move needs. */
static int moveHook(uint32_t context, XenosRaster *frame, int depth) {
  const int result = depth && !conf.depthShadow && !conf.depthGpu ? -1 : draw(context, frame);
  pthread_mutex_lock(&lock);
  last.valid = last.drew = 0;                        /* r46: Apple draws on over the moved picture */
  pthread_mutex_unlock(&lock);
  return result;
}

/* r46: an Apple drawing outside a frame changes the drawable */
static void appleDrewHook(uint32_t context) {
  (void)context;
  pthread_mutex_lock(&lock);
  last.valid = 0;
  pthread_mutex_unlock(&lock);
}

static char *readConf(XenosAppConfReason *why) {
  struct stat st;
  char *text;
  int fd;
  ssize_t got;
  if (lstat(XENOS_GLD_APP_CONF_FILE, &st) != 0) { *why = XAC_NO_FILE; return NULL; }
  if (!S_ISREG(st.st_mode) || st.st_uid != 0 || (st.st_mode & 022) || st.st_size > kConfMax) { *why = XAC_UNSAFE; return NULL; }
  if ((fd = open(XENOS_GLD_APP_CONF_FILE, O_RDONLY)) < 0) { *why = XAC_NO_FILE; return NULL; }
  text = calloc(1, (size_t)st.st_size + 1);
  got = text ? read(fd, text, (size_t)st.st_size) : -1;
  close(fd);
  if (got != st.st_size) { free(text); *why = XAC_NO_FILE; return NULL; }
  return text;
}

uint32_t xenos_gld_app_gpu_accelerated(void) { return conf.acceleratedBit | conf.fsFormatBit; }   /* r50e, r50i */
uint32_t xenos_gld_app_gpu_fsformat(void) { return conf.fsFormatBit; }   /* r50i */

int xenos_gld_app_gpu_setup(const char *program, void (*line)(char, const char *, const uint32_t *, unsigned)) {
  XenosAppConfReason why = XAC_OK;
  char *text;
  XgaHooks hooks;
  say = line;
  text = readConf(&why);
  if (text != NULL) { why = xenos_app_conf_parse(text, program, &conf); free(text); }
  note(why == XAC_OK ? "app on" : "app off", (uint32_t)why, conf.badLine);
  if (why != XAC_OK) return 0;
  partWords = xenos_app_fs_words_cap(partWords, conf.fsDropCap, 0);   /* r53b: `fsdrop N` before the client opens too */
  memset(&hooks, 0, sizeof hooks);
  hooks.memory = memoryOf;
  hooks.drawable = drawableOf;
  hooks.picture = pictureOf;
  hooks.microseconds = nowMicroseconds;               /* r40 */
  hooks.times = conf.times;
  hooks.background = conf.background;
  hooks.beginDraw = conf.beginDraw;                   /* r49 */
  hooks.rowsTop = conf.rowsTop;
  hooks.submit = submitHook;
  hooks.move = moveHook;
  hooks.line = line;
  hooks.enter = conf.enter; hooks.backoffCap = conf.backoff; hooks.forgive = conf.forgive;
  hooks.allowDepth = conf.depthShadow || conf.depthGpu;
  hooks.depthShadow = conf.depthShadow;
  hooks.depthGpu = conf.depthGpu;                     /* r46 */
  hooks.pictureSum = pictureSumOf;
  hooks.capture = conf.captures || conf.backgroundLast ? captureHook : NULL;   /* r46 */
  hooks.appleDrew = conf.backgroundLast ? appleDrewHook : NULL;
  hooks.frameEnd = conf.rasterThread >= 2 && conf.hideWindow ? frameEndHook : NULL;   /* r48c */
  hooks.appleEnd = conf.fullScreen ? appleEndHook : NULL;   /* r53g */
  hooks.textures = conf.textures;
  xenos_raster_nearest_offset = conf.nearest / 65536.0;
  xenos_raster_z_scale = 1.0 / conf.zscale;
  xenos_raster_depth_part = conf.depthPart;          /* r49 */
  xenos_raster_shared_streams = conf.sharedStreams;  /* r50d */
  xenos_raster_homogeneous = conf.homogeneous;
  xenos_raster_depth_free = conf.depthFree;          /* r53e */
  xenos_raster_mip_gpu = conf.mipmaps;
  xenos_raster_lod_gpu = conf.lodGpu;      /* r46y */
  xenos_gld_app_raster_thread = conf.rasterThread;   /* r48 */
  xenos_raster_queue_same = conf.queueSame;          /* r51a */
  xenos_texture_border_gpu = conf.border != 0;
  xenos_raster_rgb_shared = conf.rgbShared;      /* r45 */
  xenos_raster_keep_constants = conf.keepConstants;
  xenos_raster_convert_blocks = conf.convertTile;
  xenos_raster_strip_margin = conf.margin;   /* r46 */
  xenos_raster_strip_limit = conf.count || conf.splitWords ? kCountLimit : XR_PART_WORDS;   /* r46n; r50f */
  xenos_raster_split_words = conf.splitWords;        /* r50f */
  xenos_raster_clock = conf.times ? nowMicroseconds : NULL;
  xenos_texture_border_black = conf.border == 2 ? 0xFF000000u : 0;
  xenos_gld_app_census_frame = conf.census;
  xenos_gld_app_record_frame = conf.record;      /* r46s */
  xenos_gld_app_setup(&hooks);
  return 1;
}
