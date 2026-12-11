/*
 * cursor-shmem.c
 * B-02's diagnosis (2026-12-04): b03's pointer watch switched itself off on every attach ("the shared cursor memory does
 * not match this screen"). This tool reads the same memory from user space, as IOFramebufferShared.h describes for
 * read-only clients: a kIOFBSharedConnectType connection to XenonFramebufferTest, then IOConnectMapMemory with
 * kIOFBCursorMemory. Nothing is written; no GPU register is touched.
 *
 *   cursor-shmem [SECONDS]
 * Prints the fields the kernel checks (version, structSize, screenBounds) and the pointer's state, then, if SECONDS is
 * given, the state again every second (to see which fields change when the mouse moves).
 *   cursor-shmem dump FILE
 * (2026-12-04, B-02's second form: where are the pointer images?) Also prints the frames' sizes and hot spots and writes
 * the memory from the end of the fixed header (offsetof(cursor)) to structSize into FILE, to be decoded on the computer.
 */
#include <IOKit/IOKitLib.h>
#include <IOKit/graphics/IOGraphicsTypes.h>
#include <IOKit/graphics/IOFramebufferShared.h>
#include <mach/mach.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void state(const volatile StdFBShmem_t *s) {
  printf("frame %d, show %d, obscured %d, location %d, %d, rect (%d, %d)-(%d, %d), hardware capable %d, active %d\n",
         (int)s->frame, (int)s->cursorShow, (int)s->cursorObscured, (int)s->cursorLoc.x, (int)s->cursorLoc.y,
         (int)s->cursorRect.minx, (int)s->cursorRect.miny, (int)s->cursorRect.maxx, (int)s->cursorRect.maxy,
         (int)s->hardwareCursorCapable, (int)s->hardwareCursorActive);
}

int main(int argc, char **argv) {
  io_service_t fb = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenonFramebufferTest"));
  io_connect_t connect = 0;
  vm_address_t address = 0;
  vm_size_t size = 0;
  kern_return_t kr;
  const volatile StdFBShmem_t *s;
  int i, seconds = argc > 1 && strcmp(argv[1], "dump") ? atoi(argv[1]) : 0;
  const char *dump = argc > 2 && !strcmp(argv[1], "dump") ? argv[2] : NULL;
  if (fb == 0) { fprintf(stderr, "cursor-shmem: no XenonFramebufferTest\n"); return 1; }
  kr = IOServiceOpen(fb, mach_task_self(), kIOFBSharedConnectType, &connect);
  if (kr != KERN_SUCCESS) { fprintf(stderr, "cursor-shmem: open (shared) 0x%x\n", kr); return 1; }
  kr = IOConnectMapMemory(connect, kIOFBCursorMemory, mach_task_self(), &address, &size, kIOMapAnywhere);
  if (kr != KERN_SUCCESS) { fprintf(stderr, "cursor-shmem: map 0x%x\n", kr); IOServiceClose(connect); return 1; }
  s = (const volatile StdFBShmem_t *)address;
  printf("mapped %lu bytes; header: sizeof(StdFBShmem_t) %lu, offsets: version %lu, structSize %lu, screenBounds %lu, "
         "cursorLoc %lu, hardwareCursorCapable %lu\n", (unsigned long)size, (unsigned long)sizeof(StdFBShmem_t),
         (unsigned long)offsetof(StdFBShmem_t, version), (unsigned long)offsetof(StdFBShmem_t, structSize),
         (unsigned long)offsetof(StdFBShmem_t, screenBounds), (unsigned long)offsetof(StdFBShmem_t, cursorLoc),
         (unsigned long)offsetof(StdFBShmem_t, hardwareCursorCapable));
  printf("version 0x%x (expected %d in the low byte), structSize %d, screenBounds (%d, %d)-(%d, %d)\n", (unsigned)s->version,
         kIOFBCurrentShmemVersion, (int)s->structSize, (int)s->screenBounds.minx, (int)s->screenBounds.miny,
         (int)s->screenBounds.maxx, (int)s->screenBounds.maxy);
  printf("first 16 words:");
  for (i = 0; i < 16; i++) printf(" %08x", (unsigned)((const volatile uint32_t *)address)[i]);
  printf("\n");
  state(s);
  if (dump) {
    const size_t from = offsetof(StdFBShmem_t, cursor);
    FILE *out;
    printf("cursor images from offset %lu to %d; frames (kIOFBNumCursorFrames %d):", (unsigned long)from, (int)s->structSize,
           (int)kIOFBNumCursorFrames);
    for (i = 0; i < kIOFBNumCursorFrames; i++)
      printf(" [%d] %d x %d hot spot %d, %d", i, (int)s->cursorSize[i].width, (int)s->cursorSize[i].height, (int)s->hotSpot[i].x,
             (int)s->hotSpot[i].y);
    printf("\n");
    if (s->structSize <= (int)from || (vm_size_t)s->structSize > size || (out = fopen(dump, "wb")) == NULL ||
        fwrite((const void *)(address + from), 1, (size_t)s->structSize - from, out) != (size_t)s->structSize - from || fclose(out)) {
      fprintf(stderr, "cursor-shmem: dump not written\n");
      return 1;
    }
    printf("dump: %lu bytes written to %s\n", (unsigned long)(s->structSize - from), dump);
  }
  for (i = 0; i < seconds; i++) { sleep(1); state(s); }
  IOConnectUnmapMemory(connect, kIOFBCursorMemory, mach_task_self(), address);
  IOServiceClose(connect);
  return 0;
}
