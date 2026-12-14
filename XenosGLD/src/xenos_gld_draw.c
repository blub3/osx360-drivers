/*
 * xenos_gld_draw.c
 * XenosGLD, a build for measuring only (GPU plan step 4.3, g1a): sits on Apple's second software renderer
 * (GLRendererFloat), takes the drawing slots of the dispatch table over, writes what each call was given to
 * /var/tmp/xenos-draw.<pid>.bin and lets the stock function draw. Compiled with XENOS_GLD_DRAW, together with
 * xenos_gld_log.c. Reads memory only through vm_read_overwrite, so a wrong pointer is a short block, not a crash.
 *
 * File: "XDRW" 1, then records: "XREC" kind index, 8 arguments, number of blocks; a block: tag, address, length, data
 * (length is what could be read). kind 1: dispatch slot, 2: gld function. Big endian. At most 256 MB.
 */

#include "xenos_gld_draw.h"
#include <fcntl.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { kContexts = 16, kSlots = 33, kContextBytes = 0x1000, kStateBytes = 0x8000, kObjectBytes = 0x400,
       kVertexBytes = 256, kMaxFile = 256 << 20, kFloatState = 0xd8 };

/* Slots with at most eight arguments. The others (accum, the pixel functions, texture copies) stay as they are. */
static const uint8_t taken[kSlots] = {
  0, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0};

typedef struct { uint32_t plugin; XenosGLDFunction original[kSlots]; } Context;
/* XENOS_DRAW in the environment, to find what matters: 0 nothing, 1 gld calls recorded, 2 slots taken but nothing
   recorded in them, 3 (default) all. */
static int mode(void) {
  static int known = -1;
  if (known < 0) {
    const char *text = getenv("XENOS_DRAW");
    known = text ? atoi(text) : 3;
  }
  return known;
}

static Context contexts[kContexts];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int file = -1, filePid;
static uint32_t written;
static uint8_t buffer[kStateBytes];

static void put(const void *data, uint32_t bytes) {
  if (file >= 0 && written + bytes <= kMaxFile && write(file, data, bytes) == (ssize_t)bytes)
    written += bytes;
}

static void block(const char tag[5], uint32_t address, uint32_t bytes) {
  vm_size_t got = 0;
  uint32_t head[3], done = 0;
  while (address && done < bytes) {      /* page by page, up to the first one that is not there */
    const uint32_t part = 4096 - ((address + done) & 4095), want = part < bytes - done ? part : bytes - done;
    if (vm_read_overwrite(mach_task_self(), address + done, want, (vm_address_t)(buffer + done), &got) || got != want)
      break;
    done += want;
  }
  memcpy(head, tag, 4);
  head[1] = address;
  head[2] = done;
  put(head, sizeof head);
  put(buffer, done);
}

static uint32_t word(uint32_t address) {
  uint32_t value = 0;
  vm_size_t got = 0;
  return address && !vm_read_overwrite(mach_task_self(), address, 4, (vm_address_t)&value, &got) && got == 4 ? value : 0;
}

static void record(uint32_t kind, uint32_t index, const uint32_t *args, uint32_t blocks) {
  uint32_t head[3] = {0x58524543, 0, 0};
  if (file < 0 || filePid != getpid()) {
    char path[64];
    const uint32_t start[2] = {0x58445257, 1};
    filePid = getpid();
    snprintf(path, sizeof path, "/var/tmp/xenos-draw.%d.bin", filePid);
    file = open(path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0644);
    written = 0;
    put(start, sizeof start);
  }
  head[1] = kind;
  head[2] = index;
  put(head, sizeof head);
  put(args, 32);
  put(&blocks, 4);
}

static Context *find(uint32_t plugin, int make) {
  unsigned i;
  for (i = 0; i < kContexts; i++)
    if (contexts[i].plugin == plugin)
      return &contexts[i];
  for (i = 0; make && i < kContexts; i++)
    if (!contexts[i].plugin) {
      contexts[i].plugin = plugin;
      return &contexts[i];
    }
  return NULL;
}

static uint32_t drawn(uint32_t slot, const uint32_t *args) {
  Context *context;
  XenosGLDFunction original;
  uint32_t vertices = args[1], bytes = args[2] < 64 ? args[2] * kVertexBytes : 64 * kVertexBytes;
  uint32_t pointers = 0, state, texture[2], container[2], count, k;
  if (slot >= 16 && slot <= 18)
    pointers = args[1];
  if (slot < 6 || slot > 15)
    vertices = bytes = 0;
  pthread_mutex_lock(&lock);
  context = find(args[0], 0);
  original = context ? context->original[slot] : NULL;
  if (mode() < 3) {
    pthread_mutex_unlock(&lock);
    return original ? original(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]) : 0;
  }
  state = word(args[0] + kFloatState);
  for (k = 0; k < 2; k++) {              /* the renderer's object of a unit, GLEngine's container of it */
    texture[k] = word(args[0] + k * 4);
    container[k] = texture[k] ? word(texture[k]) : 0;
  }
  count = pointers ? (args[2] < 16 ? args[2] : 16) : 0;
  record(1, slot, args, 9 + (vertices ? 1 : 0) + count);
  block("ctx ", args[0], kContextBytes);
  block("stat", state, kStateBytes);
  for (k = 0; k < 2; k++) {
    block(k ? "ptx1" : "ptx0", texture[k], 0xb2c);
    block(k ? "con1" : "con0", container[k] ? container[k] - 0x34 : 0, 0x800);
  }
  for (k = 0; k < 3; k++)                /* GLEngine's containers of units 0 to 2, from its state (step 4.3, r3a) */
    block(k == 0 ? "cs0 " : k == 1 ? "cs1 " : "cs2 ", state ? word(state + 0x4dfc + k * 0x14) : 0, 0x800);
  for (k = 0; k < count; k++)
    block("vert", word(pointers + k * 4), kVertexBytes);
  if (vertices)
    block("vert", vertices, bytes);
  pthread_mutex_unlock(&lock);
  return original ? original(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]) : 0;
}

#define SHIM(n) static uint32_t shim##n(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) { \
  const uint32_t args[8] = {a, b, c, d, e, f, g, h}; return drawn(n, args); }
SHIM(1) SHIM(6) SHIM(7) SHIM(8) SHIM(9) SHIM(10) SHIM(11) SHIM(12) SHIM(13) SHIM(14) SHIM(15) SHIM(16) SHIM(17)
SHIM(18) SHIM(19) SHIM(20) SHIM(21) SHIM(22) SHIM(23) SHIM(24) SHIM(28)
static const XenosGLDFunction shims[kSlots] = {
  NULL, shim1, NULL, NULL, NULL, NULL, shim6, shim7, shim8, shim9, shim10, shim11, shim12, shim13, shim14, shim15,
  shim16, shim17, shim18, shim19, shim20, shim21, shim22, shim23, shim24, NULL, NULL, NULL, shim28, NULL, NULL, NULL, NULL};

/* After the stock gldInitDispatch or gldUpdateDispatch: our functions in the slots, the stock ones kept. */
void xenos_gld_draw_take(uint32_t plugin, uint32_t *table) {
  Context *context;
  unsigned i;
  if (mode() < 2)
    return;
  pthread_mutex_lock(&lock);
  context = find(plugin, 1);
  for (i = 0; context && table && i < kSlots; i++)
    if (taken[i] && table[i] && table[i] != (uint32_t)(uintptr_t)shims[i]) {
      context->original[i] = (XenosGLDFunction)(uintptr_t)table[i];
      table[i] = (uint32_t)(uintptr_t)shims[i];
    }
  pthread_mutex_unlock(&lock);
}

void xenos_gld_draw_forget(uint32_t plugin) {
  Context *context;
  pthread_mutex_lock(&lock);
  if ((context = find(plugin, 0)) != NULL)
    memset(context, 0, sizeof *context);
  pthread_mutex_unlock(&lock);
}

/* A gld call with its arguments and what they point to. */
void xenos_gld_draw_call(uint32_t index, const uint32_t *args) {
  unsigned i;
  if (mode() != 1 && mode() != 3)
    return;
  pthread_mutex_lock(&lock);
  record(2, index, args, 8);
  for (i = 0; i < 8; i++)
    block("arg ", args[i], kObjectBytes);
  pthread_mutex_unlock(&lock);
}
