/* xenos_gld_app_gpu.c: the app variant's hooks in the GLD bundle (xenos_gld_app_gpu.h). Built with XENOS_GLD_APP only. */
#include "xenos_gld_app_gpu.h"
#include "xenos_gld_app.h"
#include "xenos_client.h"
#include "xenos_cmd.h"
#include "XenosCommandCheck.h"
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef XENOS_GLD_APP_CONF_FILE
#define XENOS_GLD_APP_CONF_FILE "/Library/OSX360/XenosGLDApp.conf"
#endif

enum { kCommandBytes = kXenosCheckMaxWords * 4, kVertexBytes = 1 << 20, kConfMax = 64 << 10, kWaitMS = 1000 };

typedef struct { uint32_t context, width, height, rowBytes, address; } Drawable;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;     /* the client, its buffers and the drawables */
static Drawable drawables[XGA_CONTEXTS];
static XenosAppConf conf;
static XenosClient client;
static int clientState;              /* 0 not opened, 1 open, -1 failed */
static XenosBuffer work, picture;    /* work: commands, then vertices */
static XenosBuffer textures;         /* A1b: the frame's texture levels (grown, kept) */
static void (*say)(char, const char *, const uint32_t *, unsigned);

static void note(const char *what, uint32_t a, uint32_t b) {
  const uint32_t words[2] = {a, b};
  if (say) say('D', what, words, 2);
}

static const uint8_t *memoryOf(uint32_t address, uint32_t bytes) {
  (void)bytes;
  return address ? (const uint8_t *)(uintptr_t)address : NULL;       /* GLEngine's memory is this process's */
}
static const uint8_t *rasterMemory(void *context, uint32_t address) { (void)context; return memoryOf(address, 0); }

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
  if ((d = findDrawable(context, 0)) != NULL && d->address)
    for (y = 0; y < d->height; y++) {
      const uint32_t *row = (const uint32_t *)(uintptr_t)(d->address + y * d->rowBytes);
      for (x = 0; x < d->width; x++) sum = sum * 31 + row[x];
    }
  pthread_mutex_unlock(&lock);
  return sum;
}

static int drawableOf(uint32_t context, uint32_t *width, uint32_t *height) {
  Drawable *d;
  int ok = 0;
  pthread_mutex_lock(&lock);
  if ((d = findDrawable(context, 0)) != NULL && d->address) { *width = d->width; *height = d->height; ok = 1; }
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
    /* an off-screen drawable as the stock renderer takes it (docs/gpu-tiger-gl-stack.md): at most 2048 square, row bytes at
       least width times 4 */
    if (type == 0x35 && w != NULL && w[0] && w[1] && w[0] <= 2048 && w[1] <= 2048 && w[2] >= w[0] * 4 && w[3]) {
      d->width = w[0]; d->height = w[1]; d->rowBytes = w[2]; d->address = w[3];
    }
  }
  pthread_mutex_unlock(&lock);
  note("app drawable", context, d && d->address ? d->width << 16 | d->height : 0);
}

void xenos_gld_app_gpu_forget(uint32_t context) {
  Drawable *d;
  pthread_mutex_lock(&lock);
  if ((d = findDrawable(context, 0)) != NULL) memset(d, 0, sizeof *d);
  pthread_mutex_unlock(&lock);
}

static int ready(uint32_t pictureBytes) {
  if (clientState == 0) {
    clientState = -1;
    if (xenos_open(&client) == KERN_SUCCESS) {
      if (xenos_alloc(&client, kCommandBytes + kVertexBytes, &work) == KERN_SUCCESS) clientState = 1;
      else xenos_close(&client);
    }
    note("app client", clientState == 1, 0);
  }
  if (clientState != 1) return 0;
  if (picture.size < pictureBytes) {
    if (picture.size) xenos_free(&client, &picture);
    memset(&picture, 0, sizeof picture);
    if (xenos_alloc(&client, (pictureBytes + 4095) & ~4095u, &picture) != KERN_SUCCESS) { memset(&picture, 0, sizeof picture); return 0; }
  }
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

/* Build, submit and wait part by part, then copy the picture into the drawable. 0: done. */
static int draw(uint32_t context, XenosRaster *r) {
  XenosBands plan;
  XenosRasterMemory m;
  Drawable d;
  uint32_t band = 0, sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
  int result = -1;
  pthread_mutex_lock(&lock);
  {
    Drawable *found = findDrawable(context, 0);
    if (found == NULL || !found->address || found->width != r->width || found->height != r->height) goto done;
    d = *found;
  }
  if (!xenos_bands_plan(&plan, r->width, r->height, r->usesDepth || r->clearedDepth)) goto done;
  if (xenos_raster_vertex_bytes(r) > kVertexBytes || (xenos_raster_texture_bytes(r) != 0 && !conf.textures) || !ready(plan.destBytes) ||
      !textureRoom(xenos_raster_texture_bytes(r))) {
    if (xenos_raster_texture_bytes(r) != 0) note("app texture memory", xenos_raster_texture_bytes(r), textures.size);
    goto done;
  }
  memset(&m, 0, sizeof m);
  m.vertexGpu = work.gpu + kCommandBytes;
  m.vertexCpu = work.cpu + kCommandBytes / 4;
  m.vertexBytes = kVertexBytes;
  m.pictureGpu = picture.gpu;
  m.memory = rasterMemory;
  if (xenos_raster_texture_bytes(r) != 0) {           /* A1b */
    m.textureGpu = textures.gpu;
    m.textureCpu = textures.cpu;
    m.textureBytes = textures.size;
  }
  while (band < plan.bands) {
    const uint32_t from = band;
    XenosCmd cmd;
    uint32_t words;
    xenos_cmd_init(&cmd, (uint32_t *)work.cpu, kXenosCheckMaxWords);
    words = xenos_raster_build_part(r, &m, &cmd, &band);
    if (words == 0 || band <= from) { note("app build failed", from, plan.bands); goto done; }
    if (xenos_submit(&client, &work, 0, words, &sequence, &reason, &word) != KERN_SUCCESS) { note("app submit refused", reason, word); goto done; }
    if (xenos_wait(&client, sequence, kWaitMS, &completed, &elapsed) != KERN_SUCCESS || completed < sequence) {
      note("app wait failed", sequence, completed);
      goto done;
    }
  }
  xenos_app_copy_picture(&plan, picture.cpu, (uint8_t *)(uintptr_t)d.address, d.rowBytes, conf.rowsTop);
  result = 0;
done:
  pthread_mutex_unlock(&lock);
  return result;
}

static int submitHook(uint32_t context, XenosRaster *frame) { return draw(context, frame); }
/* A move with depth: U2 (Apple's depth buffer) is not read. With depth off the glue redoes depth with Apple's clear and never
   asks for it here; with "depth shadow" (r20) Apple's depth is already its own, so the colour is all a move needs. */
static int moveHook(uint32_t context, XenosRaster *frame, int depth) { return depth && !conf.depthShadow ? -1 : draw(context, frame); }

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

int xenos_gld_app_gpu_setup(const char *program, void (*line)(char, const char *, const uint32_t *, unsigned)) {
  XenosAppConfReason why = XAC_OK;
  char *text;
  XgaHooks hooks;
  say = line;
  text = readConf(&why);
  if (text != NULL) { why = xenos_app_conf_parse(text, program, &conf); free(text); }
  note(why == XAC_OK ? "app on" : "app off", (uint32_t)why, conf.badLine);
  if (why != XAC_OK) return 0;
  memset(&hooks, 0, sizeof hooks);
  hooks.memory = memoryOf;
  hooks.drawable = drawableOf;
  hooks.submit = submitHook;
  hooks.move = moveHook;
  hooks.line = line;
  hooks.enter = conf.enter; hooks.backoffCap = conf.backoff; hooks.forgive = conf.forgive;
  hooks.allowDepth = conf.depthShadow;
  hooks.depthShadow = conf.depthShadow;
  hooks.pictureSum = pictureSumOf;
  hooks.textures = conf.textures;
  xenos_raster_nearest_offset = conf.nearest / 65536.0;
  xenos_gld_app_setup(&hooks);
  return 1;
}
