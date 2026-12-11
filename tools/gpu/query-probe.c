/*
 * query-probe.c
 * Asks XenosAccel's query client through Tiger's own calls, good and bad, and compares every answer with the one written
 * here beforehand (GPU plan step 4.3, g2d). Needs XenosAccel with its surface, shape and query keys. Draws nothing.
 *   query-probe --go
 * The --child mode is for itself. Exit: 0 everything as expected, 1 not, 2 usage or no accelerator.
 */
#include <ApplicationServices/ApplicationServices.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/graphics/IOAccelSurfaceConnect.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../../include/XenosSurfaceQuery.h"

extern kern_return_t IOAccelFindAccelerator(io_service_t framebuffer, io_service_t *accelerator, UInt32 *index);
extern IOReturn IOAccelCreateSurface(io_service_t accelerator, UInt32 id, UInt32 modes, io_connect_t *surface);
extern IOReturn IOAccelDestroySurface(io_connect_t surface);
extern IOReturn IOAccelSetSurfaceFramebufferShape(io_connect_t surface, void *region, UInt32 options, UInt32 index);

static unsigned checks, failures;
static void expect(const char *name, uint32_t got, uint32_t want) {
  checks++;
  if (got != want) failures++;
  printf("%s %s: 0x%x%s", got == want ? "ok  " : "FAIL", name, (unsigned)got, got == want ? "\n" : "");
  if (got != want) printf(", expected 0x%x\n", (unsigned)want);
}

enum { NOT_PERMITTED = 0xe00002e2, NOT_READY = 0xe00002d8, BAD_ARGUMENT = 0xe00002c2, NO_SPACE = 0xe00002db, EXCLUSIVE = 0xe00002c5, UNSUPPORTED = 0xe00002c7 };
static uint32_t word(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static kern_return_t openQuery(io_service_t accelerator, io_connect_t *port) {
  *port = MACH_PORT_NULL;
  return IOServiceOpen(accelerator, mach_task_self(), kXenosSurfaceQueryClient, port);
}

static kern_return_t ask(io_connect_t port, uint32_t id, uint8_t *out, uint32_t *size) {
  IOByteCount bytes = *size;
  kern_return_t kr = IOConnectMethodScalarIStructureO(port, kXenosSurfaceQueryMethod, 1, &bytes, (int)id, out);
  *size = (uint32_t)bytes;
  return kr;
}

int main(int argc, char **argv) {
  io_service_t accelerator = 0;
  io_connect_t surface = 0, query = 0, second = 0;
  UInt32 index = 0;
  static uint8_t out[4096];
  uint32_t size, good[7] = {1, 0x0003000a, 0x00140028, 0x00030004, 0x0014000a, 0, 0}, i;
  static uint32_t empty[5] = {1, 0, 0x00010001, 0, 0};
  /* a region is a count and 12 bytes of bounds and 8 bytes per rectangle: count, x y w h, rectangles */
  static uint32_t region[7] = {2, 0x0003000a, 0x00140028, 0x00030004, 0x0014000a, 0x00050006, 0x00070008};
  if (argc < 2) return 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(60);
  if (IOAccelFindAccelerator(CGDisplayIOServicePort(CGMainDisplayID()), &accelerator, &index) || !accelerator) { printf("ERROR no accelerator\n"); return 2; }
  if (!strcmp(argv[1], "--child")) {            /* another task: it may not ask for the surface of its parent */
    /* argument: the answer that is expected: exclusive while the parent holds the one query client, else not permitted */
    const uint32_t want = argc > 2 && !strcmp(argv[2], "exclusive") ? EXCLUSIVE : NOT_PERMITTED;
    kern_return_t kr = openQuery(accelerator, &query);
    printf("child: open 0x%x\n", kr);
    return (uint32_t)kr == want ? 0 : 1;
  }
  (void)good;
  expect("open without a surface", (uint32_t)openQuery(accelerator, &query), NOT_PERMITTED);
  expect("surface", (uint32_t)IOAccelCreateSurface(accelerator, 1, 0x24, &surface), 0);
  expect("open", (uint32_t)openQuery(accelerator, &query), 0);
  expect("a second one", (uint32_t)openQuery(accelerator, &second), EXCLUSIVE);
  size = sizeof out;
  expect("no shape yet", (uint32_t)ask(query, 1, out, &size), NOT_READY);
  expect("shape", (uint32_t)IOAccelSetSurfaceFramebufferShape(surface, region, 5, index), 0);
  size = sizeof out;
  expect("the answer", (uint32_t)ask(query, 1, out, &size), 0);
  expect("its size", size, 28 + 16);
  expect("options", word(out + 4), 5);
  expect("rectangles", word(out + 8), 2);
  expect("x", word(out + 12), 3);
  expect("y", word(out + 16), 10);
  expect("width", word(out + 20), 20);
  expect("height", word(out + 24), 40);
  expect("first rectangle", word(out + 28) ^ 0x00030004, 0);
  expect("first rectangle, second half", word(out + 32) ^ 0x0014000a, 0);
  expect("second rectangle", word(out + 36) ^ 0x00050006, 0);
  expect("second rectangle, second half", word(out + 40) ^ 0x00070008, 0);
  i = word(out);
  expect("the first number", i, 1);
  expect("the same shape again", (uint32_t)IOAccelSetSurfaceFramebufferShape(surface, region, 13, index), 0);
  size = sizeof out;
  expect("the answer", (uint32_t)ask(query, 1, out, &size), 0);
  expect("the next number", word(out), i + 1);
  expect("options", word(out + 4), 13);
  size = 43;
  expect("too small", (uint32_t)ask(query, 1, out, &size), NO_SPACE);
  size = sizeof out;
  expect("another ID", (uint32_t)ask(query, 2, out, &size), BAD_ARGUMENT);
  {
    IOByteCount bytes = sizeof out;
    expect("another method", (uint32_t)IOConnectMethodScalarIStructureO(query, 1, 1, &bytes, 1, out), UNSUPPORTED);
  }
  expect("the empty shape", (uint32_t)IOAccelSetSurfaceFramebufferShape(surface, empty, 1, index), 0);
  size = sizeof out;
  expect("the empty shape says", (uint32_t)ask(query, 1, out, &size), NOT_READY);
  expect("shape again", (uint32_t)IOAccelSetSurfaceFramebufferShape(surface, region, 5, index), 0);
  size = sizeof out;
  expect("and the answer", (uint32_t)ask(query, 1, out, &size), 0);
  {
    char command[300];
    int status;
    snprintf(command, sizeof command, "%s --child exclusive", argv[0]);
    status = system(command);
    expect("another task, while this one asks", (uint32_t)(WIFEXITED(status) ? WEXITSTATUS(status) : 99), 0);
    expect("query closed", (uint32_t)IOServiceClose(query), 0);
    snprintf(command, sizeof command, "%s --child", argv[0]);
    status = system(command);
    expect("another task, while nobody asks", (uint32_t)(WIFEXITED(status) ? WEXITSTATUS(status) : 99), 0);
    expect("open again", (uint32_t)openQuery(accelerator, &query), 0);
    size = sizeof out;
    expect("and the answer again", (uint32_t)ask(query, 1, out, &size), 0);
  }
  expect("surface closed", (uint32_t)IOAccelDestroySurface(surface), 0);
  size = sizeof out;
  expect("afterwards", (uint32_t)ask(query, 1, out, &size), NOT_READY);
  expect("query closed", (uint32_t)IOServiceClose(query), 0);
  expect("surface again", (uint32_t)IOAccelCreateSurface(accelerator, 1, 0x24, &surface), 0);
  expect("query again", (uint32_t)openQuery(accelerator, &query), 0);
  expect("closed", (uint32_t)IOServiceClose(query), 0);
  expect("closed", (uint32_t)IOAccelDestroySurface(surface), 0);
  printf("%s, %u checks, %u failures\n", failures ? "NOT AS EXPECTED" : "AS EXPECTED", checks, failures);
  return failures != 0;
}
