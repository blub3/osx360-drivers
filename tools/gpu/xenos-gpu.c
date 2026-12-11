/*
 * xenos-gpu: user-space debug tool for XenosGPU (GPU plan steps 1.2 to 1.6, docs/gpu-driver-plan.md).
 * Most commands use XenosGPU's root-only debug client; "mem" uses the GPU client (type 1).
 *
 *   xenos-gpu read <offset>              one GPU register (byte offset, hex)
 *   xenos-gpu regs <offset> <count>      a range of registers, 4 bytes apart
 *   xenos-gpu write <offset> <value>     an interrupt register (CP/RBBM_INT_CNTL/ACK only)
 *   xenos-gpu fence [count]              submit fences, wait for each (polling), report latency
 *   xenos-gpu stats                      frames, busy ticks, fences, interrupts
 *   xenos-gpu vblank                     look for the VBlank bit and frame counter in the display block
 *   xenos-gpu irq on|off                 register or remove the GPU interrupt (step 1.2b; see the plan)
 *   xenos-gpu hang confirm               step 1.5 test: hang the command processor, then wait for the fence
 *                                        behind it. The GPU is lost until the next boot (CPU refresh).
 *   xenos-gpu status                     running or lost after a hang, frames, completed fence (any user)
 *   xenos-gpu flip on SECONDS | off | stats | rate | tiled-test
 *                                        step 1.6: page flips at VBlank; rate counts them over 10 s
 *                                        G4c: show the GPU's tiled test frame for three seconds (opt-in)
 *   xenos-gpu --tiled-test-selftest      check the pattern without connecting to a driver
 *   xenos-gpu display                    the display registers D1GRPH 0x6100-0x614C and D1MODE 0x6520-0x65EC
 *   xenos-gpu display-test <control> <surface> <pitch> <seconds> [swap]
 *                                        step 1.6: point the display at a framebuffer (hex control and surface);
 *                                        the kernel restores it after the seconds (at most 10)
 *   xenos-gpu cursor-test confirm         roadmap E-01 (c): with the XenosGPUCursorTest key, point the display's cursor
 *                                        block (D1CUR, 0x6400-0x6424) at a 64 x 64 picture in the heap, enable it,
 *                                        move it for 8 s, then restore every register as read; checks RBBM_INT_STATUS
 *                                        after each step. Only with the owner watching the screen.
 *   xenos-gpu cursor-test confirm hold    the same writes, then the picture held still at (928, 508) for 8 s, and the six
 *                                        registers read back (one at a time, RBBM_INT_STATUS after each) right after
 *                                        enabling and after 4 s: whether the block keeps what was written
 *   xenos-gpu display-series scanout|linear
 *                                        step 1.6: numbered variants, 6 s each, announced with say and read back
 *
 * GPU memory (step 1.3, client type 1, any user; "mem test" also needs root for the GPU write):
 *   xenos-gpu mem stats                  heap size, free, allocations, largest free block
 *   xenos-gpu mem test                   allocate, map, CPU and GPU write/read, ownership, errors, free
 *   xenos-gpu mem leak                   allocate and map, then exit without freeing (the driver frees)
 *   xenos-gpu mem exhaust                allocate until the heap and the handle table are full, free all
 *
 * Build on the G5 (Mac OS X 10.5 with the 10.4 SDK):
 *   gcc -std=c99 -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk -I XenosGPU/src \
 *       -framework IOKit -framework CoreFoundation -o xenos-gpu tools/gpu/xenos-gpu.c
 */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
#include "XenosGPUDebugProtocol.h"
#include "XenosGPUProtocol.h"
#include "XenosTiledTestPattern.h"

static io_connect_t gConnection;

static double now(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

static int open_client(unsigned type, io_connect_t *connection, int quiet) {
  io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenosGPU"));
  if (service == 0) {
    fprintf(stderr, "XenosGPU is not loaded\n");
    return 0;
  }
  kern_return_t kr = IOServiceOpen(service, mach_task_self(), type, connection);
  IOObjectRelease(service);
  if (kr != KERN_SUCCESS) {
    if (!quiet) fprintf(stderr, "IOServiceOpen type %u failed: 0x%08x%s\n", type, kr, type == 0 ? " (run as root)" : "");
    return 0;
  }
  return 1;
}

static int open_gpu(void) {
  return open_client(kXenosGPUDebugClientType, &gConnection, 0);
}

static int read_reg(unsigned offset, unsigned *value) {
  kern_return_t kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugReadRegister, 1, 1, offset, value);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "read 0x%04x failed: 0x%08x\n", offset, kr);
    return 0;
  }
  return 1;
}

static int cmd_fence(int count) {
  vm_address_t address = 0;
  vm_size_t size = 0;
  kern_return_t kr = IOConnectMapMemory(gConnection, kXenosGPUFenceMemoryType, mach_task_self(), &address,
                                        &size, kIOMapAnywhere);
  volatile unsigned *page = (kr == KERN_SUCCESS) ? (volatile unsigned *)address : NULL;
  if (page == NULL) {
    fprintf(stderr, "fence page map failed: 0x%08x\n", kr);
  }
  unsigned failures = 0, minimum = 0xFFFFFFFF, maximum = 0;
  double total = 0;
  for (int i = 0; i < count; i++) {
    unsigned sequence = 0, elapsed = 0, completed = 0;
    kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugSubmitFence, 0, 1, &sequence);
    if (kr != KERN_SUCCESS) {
      fprintf(stderr, "submit failed: 0x%08x\n", kr);
      return 1;
    }
    kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugWaitFence, 2, 2, sequence, 1000, &elapsed,
                                       &completed);
    unsigned mapped = page != NULL ? page[kXenosGPUFenceWordSequence] : 0;
    if (kr != KERN_SUCCESS || (int)(completed - sequence) < 0 || (page != NULL && (int)(mapped - sequence) < 0)) {
      failures++;
      printf("fence %u: FAIL (result 0x%08x, completed %u, mapped page %u)\n", sequence, kr, completed, mapped);
      continue;
    }
    total += elapsed;
    if (elapsed < minimum) minimum = elapsed;
    if (elapsed > maximum) maximum = elapsed;
    if (count <= 10) {
      printf("fence %u: completed after %u us (mapped page %u)\n", sequence, elapsed, mapped);
    }
  }
  printf("fences: %d submitted, %u failed, wait min %u us, average %.0f us, max %u us\n", count, failures,
         failures == (unsigned)count ? 0 : minimum, count > (int)failures ? total / (count - failures) : 0.0,
         maximum);
  return failures != 0;
}

/* Candidate display registers (R500/AVIVO layout, which the Xenos display block follows for D1GRPH). */
static const unsigned kDisplayCandidates[] = {
  0x6080, 0x6084, 0x6088, 0x608C, 0x6090, 0x6094, 0x6098, 0x609C, 0x60A0, 0x60A4, 0x60A8, 0x60AC,
  0x6528, 0x652C, 0x6530, 0x6534, 0x6538, 0x653C, 0x6540, 0x6544, 0x6548
};
#define kCandidates (sizeof(kDisplayCandidates) / sizeof(kDisplayCandidates[0]))

static int cmd_vblank(void) {
  unsigned first[kCandidates], last[kCandidates], previous[kCandidates], toggles[kCandidates][32];
  memset(toggles, 0, sizeof(toggles));
  for (unsigned i = 0; i < kCandidates; i++) {
    if (!read_reg(kDisplayCandidates[i], &first[i])) return 1;
    previous[i] = first[i];
  }
  double start = now();
  unsigned samples = 0;
  while (now() - start < 1.0) {
    for (unsigned i = 0; i < kCandidates; i++) {
      unsigned value;
      if (!read_reg(kDisplayCandidates[i], &value)) return 1;
      unsigned changed = value ^ previous[i];
      for (unsigned b = 0; b < 32; b++) {
        if (changed & (1U << b)) toggles[i][b]++;
      }
      previous[i] = value;
    }
    samples++;
  }
  double seconds = now() - start;
  for (unsigned i = 0; i < kCandidates; i++) last[i] = previous[i];
  printf("vblank: %u sample rounds in %.3f s (%.0f per second per register)\n", samples, seconds,
         samples / seconds);
  for (unsigned i = 0; i < kCandidates; i++) {
    printf("0x%04x first=0x%08x last=0x%08x delta=%d", kDisplayCandidates[i], first[i], last[i],
           (int)(last[i] - first[i]));
    for (unsigned b = 0; b < 32; b++) {
      if (toggles[i][b] != 0) {
        printf(" bit%u:%u", b, toggles[i][b]);
      }
    }
    printf("\n");
  }
  printf("A VBlank status bit toggles about 120 times per second at 60 Hz (on and off); a frame counter's\n"
         "delta is about 60.\n");
  return 0;
}

/* ---- GPU memory (step 1.3) ---- */

typedef struct { unsigned heap, free, allocations, largest; } heap_stats;

static int get_stats(io_connect_t c, heap_stats *s) {
  kern_return_t kr = IOConnectMethodScalarIScalarO(c, kXenosGPUHeapStatistics, 0, 4, &s->heap, &s->free,
                                                   &s->allocations, &s->largest);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "heap statistics failed: 0x%08x\n", kr);
    return 0;
  }
  return 1;
}

static void print_stats(const char *label, const heap_stats *s) {
  printf("%s: heap %u KiB, free %u KiB, %u allocations, largest free %u KiB\n", label, s->heap / 1024,
         s->free / 1024, s->allocations, s->largest / 1024);
}

static kern_return_t mem_alloc(io_connect_t c, unsigned bytes, unsigned *handle, unsigned *gpu, unsigned *size) {
  *handle = *gpu = *size = 0;
  return IOConnectMethodScalarIScalarO(c, kXenosGPUAllocate, 2, 3, bytes, 0, handle, gpu, size);
}

static kern_return_t mem_free(io_connect_t c, unsigned handle) {
  return IOConnectMethodScalarIScalarO(c, kXenosGPUFree, 1, 0, handle);
}

static volatile unsigned *mem_map(io_connect_t c, unsigned handle, unsigned *mapped, kern_return_t *result) {
  vm_address_t address = 0;
  vm_size_t size = 0;
  kern_return_t kr = IOConnectMapMemory(c, handle, mach_task_self(), &address, &size, kIOMapAnywhere);
  if (result) *result = kr;
  if (mapped) *mapped = (unsigned)size;
  return kr == KERN_SUCCESS ? (volatile unsigned *)address : NULL;
}

static kern_return_t mem_unmap(io_connect_t c, unsigned handle, volatile unsigned *words) {
  return IOConnectUnmapMemory(c, handle, mach_task_self(), (vm_address_t)words);
}

static unsigned gFailures;
#define CHECK(cond, ...) do { if (cond) { printf("  ok:   "); } else { printf("  FAIL: "); gFailures++; } \
                              printf(__VA_ARGS__); printf("\n"); } while (0)

static int gpu_write_and_fence(unsigned address, unsigned value) {
  unsigned sequence = 0, elapsed = 0, completed = 0;
  if (IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugGPUWrite, 2, 0, address, value) != KERN_SUCCESS)
    return 0;
  if (IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugSubmitFence, 0, 1, &sequence) != KERN_SUCCESS)
    return 0;
  return IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugWaitFence, 2, 2, sequence, 1000, &elapsed,
                                       &completed) == KERN_SUCCESS && (int)(completed - sequence) >= 0;
}

#define kTestBlocks 6
static const unsigned kTestSizes[kTestBlocks] = { 1, 4096, 4097, 65536, 1 << 20, 16 << 20 };

static int cmd_mem_test(void) {
  io_connect_t c, other;
  if (!open_client(kXenosGPUClientType, &c, 0) || !open_client(kXenosGPUClientType, &other, 0)) return 1;
  int haveDebug = open_client(kXenosGPUDebugClientType, &gConnection, 1);
  heap_stats start, s;
  if (!get_stats(c, &start)) return 1;
  print_stats("start", &start);
  unsigned heapLow = 0xFFFFFFFF, heapHigh = 0;
  unsigned handle[kTestBlocks], gpu[kTestBlocks], size[kTestBlocks];
  volatile unsigned *words[kTestBlocks];

  printf("allocate and map:\n");
  for (int i = 0; i < kTestBlocks; i++) {
    unsigned want = (kTestSizes[i] + 4095) & ~4095U, mapped = 0;
    kern_return_t kr = mem_alloc(c, kTestSizes[i], &handle[i], &gpu[i], &size[i]);
    CHECK(kr == KERN_SUCCESS && handle[i] != 0 && size[i] == want && (gpu[i] & 4095) == 0,
          "allocate %u bytes: 0x%08x, handle %u, GPU 0x%08x, %u bytes", kTestSizes[i], kr, handle[i], gpu[i], size[i]);
    words[i] = mem_map(c, handle[i], &mapped, &kr);
    CHECK(words[i] != NULL && mapped == size[i], "map handle %u: 0x%08x, %u bytes at %p", handle[i], kr, mapped,
          (void *)words[i]);
    if (gpu[i] < heapLow) heapLow = gpu[i];
    if (gpu[i] + size[i] > heapHigh) heapHigh = gpu[i] + size[i];
  }
  int overlap = 0;
  for (int i = 0; i < kTestBlocks; i++)
    for (int j = i + 1; j < kTestBlocks; j++)
      if (gpu[i] < gpu[j] + size[j] && gpu[j] < gpu[i] + size[i]) overlap = 1;
  CHECK(!overlap, "no two allocations overlap (0x%08x-0x%08x)", heapLow, heapHigh);
  if (!get_stats(c, &s)) return 1;
  unsigned held = 0;
  for (int i = 0; i < kTestBlocks; i++) held += size[i];
  CHECK(s.allocations == start.allocations + kTestBlocks && s.free == start.free - held,
        "statistics: %u allocations, free %u KiB (expected %u KiB)", s.allocations, s.free / 1024,
        (start.free - held) / 1024);

  printf("zeroed, CPU write and read back:\n");
  double t0 = now();
  for (int i = 0; i < kTestBlocks; i++) {
    if (words[i] == NULL) continue;
    unsigned n = size[i] / 4, nonzero = 0, bad = 0;
    for (unsigned w = 0; w < n; w++) if (words[i][w] != 0) nonzero++;
    for (unsigned w = 0; w < n; w++) words[i][w] = gpu[i] + 4 * w;
    for (unsigned w = 0; w < n; w++) if (words[i][w] != gpu[i] + 4 * w) bad++;
    CHECK(nonzero == 0 && bad == 0, "handle %u: %u words, %u not zero, %u wrong after write", handle[i], n,
          nonzero, bad);
  }
  printf("  (%.2f s for %u KiB uncached, three passes)\n", now() - t0, held / 1024);

  printf("GPU write (CP_MEM_WRITE), fence, CPU read:\n");
  if (!haveDebug) {
    printf("  FAIL: debug client not available (run as root)\n");
    gFailures++;
  } else {
    for (int i = 0; i < kTestBlocks; i++) {
      if (words[i] == NULL) continue;
      unsigned last = size[i] / 4 - 1, v0 = 0xC0DE0000 | handle[i], v1 = 0xFACE0000 | handle[i];
      int ok = gpu_write_and_fence(gpu[i], v0) && gpu_write_and_fence(gpu[i] + 4 * last, v1);
      CHECK(ok && words[i][0] == v0 && words[i][last] == v1 && words[i][1] == gpu[i] + 4,
            "handle %u: first 0x%08x (want 0x%08x), last 0x%08x (want 0x%08x), neighbour 0x%08x", handle[i],
            words[i][0], v0, words[i][last], v1, words[i][1]);
    }
    /* The last word of XenosGPU's own 64 KiB (boot-mark page, unused there): harmless even if the check
       failed. No test above the heap: that is Tiger RAM (0x10000000). */
    unsigned below = 0x08210000 - 4;
    kern_return_t kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugGPUWrite, 2, 0, below, 0);
    CHECK(kr != KERN_SUCCESS, "GPU write below the managed heap (0x%08x) refused: 0x%08x", below, kr);
    kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugGPUWrite, 2, 0, gpu[0] + 2, 0);
    CHECK(kr != KERN_SUCCESS, "unaligned GPU write refused: 0x%08x", kr);
  }

  printf("ownership and errors:\n");
  unsigned h, g, sz, mapped;
  kern_return_t kr;
  CHECK(mem_free(other, handle[0]) != KERN_SUCCESS, "another client cannot free handle %u", handle[0]);
  CHECK(mem_map(other, handle[0], &mapped, &kr) == NULL, "another client cannot map handle %u: 0x%08x", handle[0], kr);
  CHECK(mem_map(c, 0x7FFFFFF0, &mapped, &kr) == NULL, "unknown handle cannot be mapped: 0x%08x", kr);
  CHECK(mem_free(c, 0x7FFFFFF0) != KERN_SUCCESS, "unknown handle cannot be freed");
  CHECK(mem_alloc(c, 0, &h, &g, &sz) != KERN_SUCCESS, "zero-byte allocation refused");
  kr = mem_alloc(c, start.heap + 4096, &h, &g, &sz);
  CHECK(kr != KERN_SUCCESS, "allocation larger than the heap refused: 0x%08x", kr);
  kr = IOConnectMethodScalarIScalarO(c, kXenosGPUAllocate, 2, 3, 4096, 1, &h, &g, &sz);
  CHECK(kr != KERN_SUCCESS, "unknown flags refused: 0x%08x", kr);
  kr = mem_free(c, handle[0]);
  CHECK(kr != KERN_SUCCESS, "free while still mapped refused: 0x%08x", kr);

  printf("unmap and free:\n");
  for (int i = 0; i < kTestBlocks; i++) {
    kern_return_t u = words[i] ? mem_unmap(c, handle[i], words[i]) : KERN_FAILURE;
    kr = mem_free(c, handle[i]);
    CHECK(u == KERN_SUCCESS && kr == KERN_SUCCESS, "handle %u: unmap 0x%08x, free 0x%08x", handle[i], u, kr);
  }
  CHECK(mem_free(c, handle[0]) != KERN_SUCCESS, "double free refused");
  kr = mem_alloc(c, 8192, &h, &g, &sz);
  volatile unsigned *again = kr == KERN_SUCCESS ? mem_map(c, h, &mapped, NULL) : NULL;
  CHECK(again != NULL && again[0] == 0 && again[1] == 0 && again[2047] == 0,
        "reused pages are zeroed again (GPU 0x%08x)", g);
  if (again) mem_unmap(c, h, again);
  if (kr == KERN_SUCCESS) mem_free(c, h);

  if (!get_stats(c, &s)) return 1;
  print_stats("end", &s);
  CHECK(s.free == start.free && s.allocations == start.allocations && s.largest == start.largest,
        "heap counters back at their start values");
  printf("mem test: %s (%u failures)\n", gFailures ? "FAIL" : "PASS", gFailures);
  IOServiceClose(other);
  IOServiceClose(c);
  if (haveDebug) IOServiceClose(gConnection);
  return gFailures != 0;
}

static int cmd_mem_leak(void) {
  io_connect_t c;
  if (!open_client(kXenosGPUClientType, &c, 0)) return 1;
  heap_stats s;
  unsigned h, g, sz, mapped;
  for (int i = 0; i < 3; i++) {
    kern_return_t kr = mem_alloc(c, (i + 1) << 20, &h, &g, &sz);
    volatile unsigned *w = kr == KERN_SUCCESS ? mem_map(c, h, &mapped, NULL) : NULL;
    if (w) w[0] = 0x1EA4;
    printf("leak: handle %u, GPU 0x%08x, %u KiB, %s\n", h, g, sz / 1024, w ? "mapped" : "NOT mapped");
  }
  if (get_stats(c, &s)) print_stats("holding", &s);
  printf("exiting without free, unmap or close; then run \"mem stats\" (expect the start values within a second)\n");
  return 0;
}

static int cmd_mem_exhaust(void) {
  io_connect_t c;
  if (!open_client(kXenosGPUClientType, &c, 0)) return 1;
  heap_stats start, s;
  if (!get_stats(c, &start)) return 1;
  print_stats("start", &start);
  static unsigned handles[kXenosGPUMaxAllocations + 16];
  unsigned count = 0, g, sz;
  kern_return_t kr = KERN_SUCCESS;
  double t0 = now();
  while (count < kXenosGPUMaxAllocations + 16 && (kr = mem_alloc(c, 1 << 20, &handles[count], &g, &sz)) == KERN_SUCCESS)
    count++;
  get_stats(c, &s);
  printf("1 MiB blocks: %u allocated in %.2f s, then 0x%08x; free %u KiB, largest %u KiB\n", count, now() - t0, kr,
         s.free / 1024, s.largest / 1024);
  CHECK(kr != KERN_SUCCESS && s.largest < (1 << 20) && count == start.largest >> 20,
        "heap full after %u blocks (expected %u)", count, start.largest >> 20);
  for (unsigned i = 0; i < count; i++) mem_free(c, handles[i]);
  count = 0;
  while (count < kXenosGPUMaxAllocations + 16 && (kr = mem_alloc(c, 4096, &handles[count], &g, &sz)) == KERN_SUCCESS)
    count++;
  CHECK(kr != KERN_SUCCESS && count == kXenosGPUMaxAllocations - start.allocations,
        "handle table full after %u pages: 0x%08x (expected %u)", count, kr, kXenosGPUMaxAllocations - start.allocations);
  for (unsigned i = 0; i < count; i++) mem_free(c, handles[i]);
  get_stats(c, &s);
  print_stats("end", &s);
  CHECK(s.free == start.free && s.allocations == start.allocations, "heap counters back at their start values");
  printf("mem exhaust: %s (%u failures)\n", gFailures ? "FAIL" : "PASS", gFailures);
  IOServiceClose(c);
  return gFailures != 0;
}

static int cmd_mem(int argc, char **argv) {
  if (argc > 2 && !strcmp(argv[2], "test")) return cmd_mem_test();
  if (argc > 2 && !strcmp(argv[2], "leak")) return cmd_mem_leak();
  if (argc > 2 && !strcmp(argv[2], "exhaust")) return cmd_mem_exhaust();
  io_connect_t c;
  heap_stats s;
  if (!open_client(kXenosGPUClientType, &c, 0) || !get_stats(c, &s)) return 1;
  print_stats("heap", &s);
  IOServiceClose(c);
  return 0;
}

static int cmd_display(void) {
  static const unsigned ranges[][2] = { { 0x6100, 0x614C }, { 0x6520, 0x65EC } };
  for (unsigned r = 0; r < 2; r++) {
    for (unsigned offset = ranges[r][0]; offset <= ranges[r][1]; offset += 16) {
      printf("0x%04x:", offset);
      for (unsigned i = 0; i < 4 && offset + 4 * i <= ranges[r][1]; i++) {
        unsigned value = 0;
        if (!read_reg(offset + 4 * i, &value)) return 1;
        printf(" %08x", value);
      }
      printf("\n");
    }
  }
  return 0;
}

static kern_return_t display_test(unsigned control, unsigned swap, unsigned surface, unsigned pitch, unsigned seconds,
                                  unsigned flags, unsigned *oldControl, unsigned *oldSurface) {
  *oldControl = *oldSurface = 0;
  return IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugDisplayTest, 4, 2, kXenosGPUDisplayMagic, control,
                                       surface, pitch | (seconds << 11) | (flags << 15) | (swap << 16), oldControl,
                                       oldSurface);
}

/* Step 1.6 series 2: numbered variants, 6 s each, announced; read back 3 s in, and again after the restore.
   "scanout": the normal tiled desktop, where an effective bit shows as a disturbance; "linear": Tiger's
   framebuffer with the byte swap. */
static int cmd_display_series(int scanout) {
  static const struct { unsigned scanout, number, bits, swap; } variants[] = {
    { 1, 1, 1u << 20, 0 }, { 1, 2, 1u << 21, 0 }, { 1, 3, 1u << 22, 0 }, { 1, 4, 1u << 16, 0 }, { 1, 5, 0, 2 },
    { 0, 6, 0, 2 }, { 0, 7, 1u << 20, 2 }, { 0, 8, 1u << 21, 2 }, { 0, 9, 1u << 22, 2 },
  };
  unsigned control, surface, swap;
  int failures = 0;
  if (!read_reg(0x6104, &control) || !read_reg(0x6110, &surface) || !read_reg(0x610C, &swap)) return 1;
  printf("before: control 0x%08x swap 0x%08x surface 0x%08x\n", control, swap, surface);
  for (unsigned v = 0; v < sizeof variants / sizeof variants[0]; v++) {
    if (variants[v].scanout != (unsigned)scanout) continue;
    char command[64];
    unsigned wanted = control | variants[v].bits, target = scanout ? surface : 0x1F000000;
    unsigned oldControl, oldSurface, c = 0, w = 0, a = 0, u = 0;
    snprintf(command, sizeof command, "say \"Variant %u\"", variants[v].number);
    system(command);
    kern_return_t kr = display_test(wanted, variants[v].swap, target, 1920, 6, 0, &oldControl, &oldSurface);
    printf("%u: control 0x%08x swap 0x%x surface 0x%08x: 0x%08x\n", variants[v].number, wanted, variants[v].swap,
           target, kr);
    sleep(3);
    read_reg(0x6104, &c); read_reg(0x610C, &w); read_reg(0x6110, &a); read_reg(0x6144, &u);
    printf("%u:   during: control 0x%08x swap 0x%08x surface 0x%08x update 0x%08x%s\n", variants[v].number, c, w, a, u,
           c == wanted && w == variants[v].swap && a == target ? "" : "  (NOT all as written)");
    sleep(5);
    read_reg(0x6104, &c); read_reg(0x610C, &w); read_reg(0x6110, &a);
    int restored = c == control && w == swap && a == surface;
    printf("%u:   after:  control 0x%08x swap 0x%08x surface 0x%08x, %s\n", variants[v].number, c, w, a,
           restored ? "restored" : "NOT RESTORED");
    failures += kr != KERN_SUCCESS || !restored;
    sleep(2);
  }
  system("say \"Series done\"");
  printf("display-series: %s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
  return failures != 0;
}

static int flip_stats(unsigned s[6]) {
  return IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugFlipStatistics, 0, 6, &s[0], &s[1], &s[2], &s[3],
                                       &s[4], &s[5]) == KERN_SUCCESS;
}

static int tiled_test_selftest(void) {
  static const uint32_t colors[] = {0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xffffffffu, 0xffffff00u};
  static const unsigned expected[] = {240, 256, 256, 256, 16};
  unsigned counts[5] = {0}, x, y, i;
  for (y = 0; y < kXenosTiledPatternHeight; y++) {
    for (x = 0; x < kXenosTiledPatternWidth; x++) {
      uint32_t pixel = xenos_tiled_test_pixel(x, y);
      for (i = 0; i < 5 && pixel != colors[i]; i++) {}
      if (i == 5) {
        fprintf(stderr, "tiled-test pattern selftest FAIL (unexpected color at %u,%u)\n", x, y);
        return 1;
      }
      counts[i]++;
    }
  }
  if (memcmp(counts, expected, sizeof counts) || xenos_tiled_test_pixel(0, 0) != colors[0] ||
      xenos_tiled_test_pixel(63, 0) != colors[1] || xenos_tiled_test_pixel(0, 15) != colors[2] ||
      xenos_tiled_test_pixel(63, 15) != colors[3] || xenos_tiled_test_pixel(4, 2) != colors[4]) {
    fprintf(stderr, "tiled-test pattern selftest FAIL\n");
    return 1;
  }
  printf("tiled-test pattern selftest PASS (64x16, quadrants and yellow marker)\n");
  return 0;
}

static int cmd_tiled_test(void) {
  enum { DisplayBase = 0x2840, SurfaceBase = 0x6110 };
  unsigned before, scaler, surface, stats[6] = {0}, poll;
  int shown = 0;
  if (!read_reg(SurfaceBase, &before) || !read_reg(DisplayBase, &scaler) || before != scaler) {
    fprintf(stderr, "tiled-test: cannot verify the initial scanout address\n");
    return 1;
  }
  printf("Look for red/green above blue/white, with a yellow marker inside red.\n");
  fflush(stdout);
  double started = now();
  kern_return_t result = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugFlip, 3, 0, kXenosGPUFlipMagic,
                                                       kXenosGPUFlipTiledTest, kXenosGPUTiledTestSeconds);
  if (result != KERN_SUCCESS) {
    fprintf(stderr, "tiled-test request failed: 0x%08x\n", result);
    return 1;
  }
  for (poll = 0; poll < 80; poll++) {
    usleep(50000);
    if (!flip_stats(stats) || !stats[0]) break;
    if (!shown && stats[1] == 1) {
      if (!read_reg(SurfaceBase, &surface) || !read_reg(DisplayBase, &scaler)) break;
      if (surface == kXenosGPUTiledTestScanout && scaler == surface) {
        printf("tiled-test: both registers selected 0x%08x at scanline %u\n", surface, stats[5]);
        shown = 1;
      }
    }
  }
  if (stats[0]) {
    IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugFlip, 3, 0, kXenosGPUFlipMagic, kXenosGPUFlipOff, 0);
    fprintf(stderr, "tiled-test: ended early or timed out while active\n");
    return 1;
  }
  const double elapsed = now() - started;
  if (!read_reg(SurfaceBase, &surface) || !read_reg(DisplayBase, &scaler) || surface != before || scaler != before ||
      !shown || stats[1] != 1 || stats[2] != 0 || stats[4] != 0 || elapsed < 2.5 || elapsed > 4.5) {
    fprintf(stderr, "tiled-test FAIL (observed %d, flips %u, late %u, failed %u)\n", shown, stats[1], stats[2], stats[4]);
    return 1;
  }
  printf("tiled-test PASS (one VBlank flip, %.2f s, both desktop addresses restored to 0x%08x)\n", elapsed, before);
  return 0;
}

static int cmd_flip(int argc, char **argv) {
  if (argc == 3 && !strcmp(argv[2], "tiled-test")) return cmd_tiled_test();
  unsigned a[6], b[6];
  if (!flip_stats(a)) return 1;
  if (argc > 2 && !strcmp(argv[2], "rate")) {
    double t0 = now();
    sleep(10);
    if (!flip_stats(b)) return 1;
    printf("flip rate: %.1f flips/s, %u late, %u failed, on at the start %u, at the end %u\n",
           (b[1] - a[1]) / (now() - t0), b[2] - a[2], b[4] - a[4], a[0], b[0]);
    return 0;
  }
  if (argc > 2 && (!strcmp(argv[2], "on") || !strcmp(argv[2], "off"))) {
    unsigned on = !strcmp(argv[2], "on"), seconds = argc > 3 ? strtoul(argv[3], NULL, 0) : 0;
    kern_return_t kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugFlip, 3, 0, kXenosGPUFlipMagic, on,
                                                     on ? seconds : 1);
    printf("flip %s: 0x%08x\n", argv[2], kr);
    if (kr != KERN_SUCCESS) return 1;
    usleep(200000);
    if (!flip_stats(a)) return 1;
  }
  printf("flip: %s, %u flips, %u late, %u retries, %u failed, last scanline %u\n", a[0] ? "on" : "off", a[1], a[2], a[3],
         a[4], a[5]);
  return 0;
}

static int cmd_status(void) {
  io_connect_t c;
  unsigned lost = 0, frames = 0, completed = 0;
  if (!open_client(kXenosGPUClientType, &c, 0)) return 1;
  kern_return_t kr = IOConnectMethodScalarIScalarO(c, kXenosGPUStatus, 0, 3, &lost, &frames, &completed);
  printf("status: GPU %s, %u frames, fence %u completed (0x%08x)\n",
         lost ? "LOST after a hang (CPU refresh until the next boot)" : "running", frames, completed, kr);
  IOServiceClose(c);
  return kr != KERN_SUCCESS;
}

/* Step 1.5: hang the command processor, then wait for the fence behind it (5 s at most). */
static int cmd_hang(void) {
  unsigned sequence = 0, elapsed = 0, completed = 0;
  double t0 = now();
  kern_return_t kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugInjectHang, 1, 1, kXenosGPUHangMagic,
                                                   &sequence);
  printf("hang injected before fence %u: 0x%08x\n", sequence, kr);
  if (kr != KERN_SUCCESS) return 1;
  kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugWaitFence, 2, 2, sequence, 5000, &elapsed, &completed);
  printf("wait for fence %u: 0x%08x after %.0f ms (completed %u)%s\n", sequence, kr, (now() - t0) * 1000, completed,
         kr == kIOReturnNotResponding ? ", GPU lost as expected" : "");
  return kr != kIOReturnNotResponding;
}

/* E-01 (c). The picture: four 32 x 32 quadrants whose words are opaque in either byte order, so the colour the owner
   sees tells the order: top left 0xFFFF00FF (magenta; cyan if the block reads the bytes swapped), top right white,
   bottom left 0xFF0000FF (blue either way), bottom right 0xFF00FFFF (cyan; magenta if swapped). */
static int write_reg(unsigned offset, unsigned value) {
  unsigned status = 0;
  kern_return_t kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugWriteRegister, 2, 0, offset, value);
  if (kr != KERN_SUCCESS) {
    printf("cursor: write 0x%04x = 0x%08x refused: 0x%08x\n", offset, value, kr);
    return 0;
  }
  if (!read_reg(0x0ED4, &status) || (status & 1)) {
    printf("cursor: write 0x%04x = 0x%08x: RBBM_INT_STATUS 0x%08x (read error)\n", offset, value, status);
    return 0;
  }
  return 1;
}

static int cursor_read_back(const unsigned regs[6], const char *when) {
  unsigned i, value, status;
  for (i = 0; i < 6; i++) {
    if (!read_reg(regs[i], &value) || !read_reg(0x0ED4, &status) || (status & 1)) {
      printf("cursor: read back 0x%04x %s: read error (RBBM_INT_STATUS 0x%08x)\n", regs[i], when, status);
      return 0;
    }
    printf("cursor: %s 0x%04x = 0x%08x\n", when, regs[i], value);
  }
  return 1;
}

static int cmd_cursor_test(int hold) {
  static const unsigned regs[6] = { 0x6400, 0x6408, 0x6410, 0x6414, 0x6418, 0x6424 };
  unsigned before[6], after[6], status = 0, handle = 0, gpu = 0, size = 0, mapped = 0, ok = 1, i;
  io_connect_t c;
  kern_return_t kr;
  volatile unsigned *picture;
  if (!read_reg(0x0ED4, &status)) return 1;
  if (status & 1) {
    printf("cursor: RBBM_INT_STATUS 0x%08x before the test: acknowledge the old read error first\n", status);
    return 1;
  }
  for (i = 0; i < 6; i++) {
    if (!read_reg(regs[i], &before[i])) return 1;
    printf("cursor: before 0x%04x = 0x%08x\n", regs[i], before[i]);
  }
  if (!open_client(kXenosGPUClientType, &c, 0)) return 1;
  kr = mem_alloc(c, 4 * 64 * 64, &handle, &gpu, &size);
  picture = kr == KERN_SUCCESS ? mem_map(c, handle, &mapped, &kr) : NULL;
  if (picture == NULL) {
    printf("cursor: allocation or mapping 0x%08x\n", kr);
    IOServiceClose(c);
    return 1;
  }
  for (i = 0; i < 64 * 64; i++) {
    unsigned x = i % 64, y = i / 64;
    picture[i] = y < 32 ? (x < 32 ? 0xFFFF00FF : 0xFFFFFFFF) : (x < 32 ? 0xFF0000FF : 0xFF00FFFF);
  }
  printf("cursor: picture at 0x%08x (%u bytes); enabling at (928, 508)\n", gpu, size);
  ok = write_reg(0x6424, 0x00010000) && write_reg(0x6408, gpu) && write_reg(0x6410, (63u << 16) | 63) &&
       write_reg(0x6418, 0) && write_reg(0x6414, (928u << 16) | 508) && write_reg(0x6400, 0x201) &&
       write_reg(0x6424, 0);
  if (ok && hold) {
    ok = cursor_read_back(regs, "enabled");
    if (ok) { sleep(4); ok = cursor_read_back(regs, "after 4 s"); }
    if (ok) sleep(4);
    printf("cursor: held 8 s, %s\n", ok ? "no read error" : "stopped");
  } else if (ok) {
    double t0 = now();
    unsigned step = 0;
    while (ok && now() - t0 < 8.0) {
      unsigned x = 928 + (step % 80) * 8 - 320, y = 508 + ((step / 80) % 2) * 128 - 64;
      ok = write_reg(0x6424, 0x00010000) && write_reg(0x6414, (x << 16) | y) && write_reg(0x6424, 0);
      step++;
      usleep(50000);
    }
    printf("cursor: %u moves, %s\n", step, ok ? "no read error" : "stopped");
  }
  /* Restore in any case: locked, the control first (off), then the rest, then the update register as it was. */
  write_reg(0x6424, 0x00010000);
  for (i = 0; i < 5; i++) write_reg(regs[i], before[i]);
  write_reg(0x6424, before[5]);
  for (i = 0; i < 6; i++) {
    read_reg(regs[i], &after[i]);
    if (after[i] != before[i]) {
      printf("cursor: 0x%04x is 0x%08x after the test, was 0x%08x\n", regs[i], after[i], before[i]);
      ok = 0;
    }
  }
  mem_free(c, handle);
  IOServiceClose(c);
  read_reg(0x0ED4, &status);
  printf("cursor: restored, RBBM_INT_STATUS 0x%08x: %s\n", status, ok && !(status & 1) ? "PASS (the owner reports what was seen)" : "FAIL");
  return !(ok && !(status & 1));
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "usage: %s read|regs|write|fence|stats|vblank|irq|mem|status|hang ...\n", argv[0]);
    return 2;
  }
  if (argc == 2 && !strcmp(argv[1], "--tiled-test-selftest")) return tiled_test_selftest();
  if (!strcmp(argv[1], "mem")) return cmd_mem(argc, argv);
  if (!strcmp(argv[1], "status")) return cmd_status();
  if (!strcmp(argv[1], "hang") && (argc < 3 || strcmp(argv[2], "confirm"))) {
    fprintf(stderr, "xenos-gpu hang loses the GPU until the next boot; run it as \"xenos-gpu hang confirm\"\n");
    return 2;
  }
  if (!open_gpu()) return 1;
  int result = 0;
  if (!strcmp(argv[1], "read") && argc > 2) {
    unsigned value;
    unsigned offset = strtoul(argv[2], NULL, 16);
    result = !read_reg(offset, &value);
    if (!result) printf("0x%04x = 0x%08x\n", offset, value);
  } else if (!strcmp(argv[1], "regs") && argc > 3) {
    unsigned offset = strtoul(argv[2], NULL, 16), count = strtoul(argv[3], NULL, 0);
    for (unsigned i = 0; i < count && !result; i++) {
      unsigned value;
      result = !read_reg(offset + 4 * i, &value);
      if (!result) printf("0x%04x = 0x%08x\n", offset + 4 * i, value);
    }
  } else if (!strcmp(argv[1], "write") && argc > 3) {
    unsigned offset = strtoul(argv[2], NULL, 16), value = strtoul(argv[3], NULL, 16);
    kern_return_t kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugWriteRegister, 2, 0, offset, value);
    printf("write 0x%04x = 0x%08x: 0x%08x\n", offset, value, kr);
    result = kr != KERN_SUCCESS;
  } else if (!strcmp(argv[1], "fence")) {
    result = cmd_fence(argc > 2 ? atoi(argv[2]) : 10);
  } else if (!strcmp(argv[1], "stats")) {
    unsigned frames, busy, submitted, completed, interrupts, last;
    kern_return_t kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugStatistics, 0, 6, &frames, &busy,
                                                     &submitted, &completed, &interrupts, &last);
    printf("frames=%u busy_ticks=%u fences_submitted=%u fence_word=%u interrupts=%u last_cp_int_status=0x%08x (0x%08x)\n",
           frames, busy, submitted, completed, interrupts, last, kr);
    result = kr != KERN_SUCCESS;
  } else if (!strcmp(argv[1], "vblank")) {
    result = cmd_vblank();
  } else if (!strcmp(argv[1], "hang")) {
    result = cmd_hang();
  } else if (!strcmp(argv[1], "flip")) {
    result = cmd_flip(argc, argv);
  } else if (!strcmp(argv[1], "display")) {
    result = cmd_display();
  } else if (!strcmp(argv[1], "display-series")) {
    result = argc < 3 ? 2 : cmd_display_series(!strcmp(argv[2], "scanout"));
  } else if (!strcmp(argv[1], "display-test") && argc > 5) {
    unsigned oldControl, oldSurface;
    kern_return_t kr = display_test(strtoul(argv[2], NULL, 16), argc > 6 ? strtoul(argv[6], NULL, 16) : 0,
                                    strtoul(argv[3], NULL, 16), strtoul(argv[4], NULL, 0), strtoul(argv[5], NULL, 0),
                                    0, &oldControl, &oldSurface);
    printf("display test: 0x%08x (was control 0x%08x surface 0x%08x)\n", kr, oldControl, oldSurface);
    result = kr != KERN_SUCCESS;
  } else if (!strcmp(argv[1], "cursor-test") && argc > 2 && !strcmp(argv[2], "confirm")) {
    result = cmd_cursor_test(argc > 3 && !strcmp(argv[3], "hold"));
  } else if (!strcmp(argv[1], "irq") && argc > 2) {
    unsigned enable = !strcmp(argv[2], "on");
    kern_return_t kr = IOConnectMethodScalarIScalarO(gConnection, kXenosGPUDebugInterrupt, 1, 0, enable);
    printf("irq %s: 0x%08x\n", enable ? "on" : "off", kr);
    result = kr != KERN_SUCCESS;
  } else {
    fprintf(stderr, "unknown command\n");
    result = 2;
  }
  IOServiceClose(gConnection);
  return result;
}
