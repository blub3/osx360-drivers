/*
 * gl-winbuf.c
 * 2026-12-14, round (b) of the unattended OpenGL session: where does Apple's renderer keep a window's colour buffer? The App
 * GLD draws a frame on the GPU only for an off-screen drawable (type 0x35, whose memory the program gives); Chess and every
 * GLUT program attach a window (type 0x50) to the generic renderer 0x20200, which draws into memory of its own. Before the
 * App GLD can put a GPU frame there, that memory and the way from the GL context to it must be known.
 *
 * A GLUT window of SIDE x SIDE (as Chess asks: double-buffered with a depth buffer, unless told otherwise). After 1.5 s:
 *   1. the window cleared to colour A, glFinish (no swap): every readable region of this process is searched for rows of
 *      SIDE pixels of A (32 bits: x8 R G B; 16 bits: 1555 and 565), and the rows grouped into buffers (address, row bytes,
 *      rows);
 *   2. from the context (CGLGetCurrentContext) every word that points into readable memory is followed, breadth first, up
 *      to DEPTH levels; each word that points into a buffer of step 1 is printed with its chain of offsets;
 *   3. swap (or glFlush), then colour B, glFinish: which buffers of step 1 now hold B (the one drawn into), which still A;
 *   4. the chains of step 2 read again: do they still lead into the same buffer.
 * Only writable regions with resident pages are searched. Memory is read only through vm_read_overwrite, so an address that went away gives an error, not a crash. Nothing is
 * written outside this process; no window server call besides GLUT's own.
 *
 *   gl-winbuf SIDE|WxH [double|single [depth|nodepth [DEPTH]]]   (64 to 640, DEPTH 1 to 4, default 320 double depth 3)
 * Exit 0: a buffer drawn into and a chain to it; 1: a buffer but no chain; 3: no buffer.
 */
#include <GLUT/glut.h>
#include <OpenGL/gl.h>
#include <OpenGL/OpenGL.h>
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/time.h>

enum { MAX_REGIONS = 8192, MAX_ROWS = 65536, MAX_BUFFERS = 64, MAX_NODES = 200000, HASH = 1 << 21, MAX_CHAINS = 64,
       ROOT_BYTES = 0x20000, NODE_BYTES = 0x400, CHUNK = 1 << 16 };
static const uint32_t colourA = 0x123456, colourB = 0x6a5c3e;

typedef struct { uint32_t start, end; } Region;
typedef struct { uint32_t address; int bits; uint32_t pixels; } Row;     /* pixels: the run's length */
typedef struct { uint32_t address, rowBytes, rows, bits, holdsB, holdsA; } Buffer;
typedef struct { uint32_t address; int parent; uint32_t offset; int depth; } Node;
typedef struct { int node; uint32_t offset, target; int buffer; } Chain;

static int side = 320, tall = 320, single, depthBuffer = 1, maxDepth = 3;
static Region regions[MAX_REGIONS];
static int regionCount;
static Row rows[MAX_ROWS];
static int rowCount;
static Buffer buffers[MAX_BUFFERS];
static int bufferCount;
static Node *nodes;
static int nodeCount;
static uint32_t *seen;
static Chain chains[MAX_CHAINS];
static int chainCount;
static uint8_t chunk[ROOT_BYTES];     /* the scan reads CHUNK at a time, the context ROOT_BYTES (run winbuf-3 read 0x20000 into
                                        a chunk of 0x10000 and followed nothing) */

static void listRegions(void) {
  vm_address_t address = 0;
  regionCount = 0;
  for (;;) {
    vm_size_t size = 0;
    vm_region_extended_info_data_t info;
    mach_msg_type_number_t count = VM_REGION_EXTENDED_INFO_COUNT;
    mach_port_t object = MACH_PORT_NULL;
    if (vm_region(mach_task_self(), &address, &size, VM_REGION_EXTENDED_INFO, (vm_region_info_t)&info, &count, &object) != KERN_SUCCESS)
      break;
    /* writable and with resident pages only: a colour buffer and the records that point to it are written; the frameworks'
       text and untouched reservations are not (reading those took more than 40 s on the Xbox, run winbuf-1) */
    if ((info.protection & (VM_PROT_READ | VM_PROT_WRITE)) == (VM_PROT_READ | VM_PROT_WRITE) && info.pages_resident &&
        regionCount < MAX_REGIONS && size && size <= (256u << 20)) {
      regions[regionCount].start = (uint32_t)address;
      regions[regionCount].end = (uint32_t)(address + size);
      regionCount++;
    }
    if (address + size < address) break;
    address += size;
  }
}

static int readable(uint32_t address, uint32_t bytes) {
  int lo = 0, hi = regionCount - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    if (address < regions[mid].start) hi = mid - 1;
    else if (address >= regions[mid].end) lo = mid + 1;
    else return address + bytes <= regions[mid].end ? (int)bytes : (int)(regions[mid].end - address);
  }
  return 0;
}

static int readInto(uint32_t address, void *to, uint32_t bytes) {
  vm_size_t got = 0;
  return vm_read_overwrite(mach_task_self(), address, bytes, (vm_address_t)(uintptr_t)to, &got) == KERN_SUCCESS && got == bytes;
}

static int match32(uint32_t v, uint32_t c) { return (v & 0xffffff) == c; }
static uint16_t to1555(uint32_t c) { return (uint16_t)((c >> 19 & 31) << 10 | (c >> 11 & 31) << 5 | (c >> 3 & 31)); }
static uint16_t to565(uint32_t c) { return (uint16_t)((c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31)); }

/* A run of matching pixels. A buffer whose rows are exactly SIDE pixels long (no padding) is one long run (run winbuf-2:
   1 row for a 320 x 320 window): such a run is cut into rows of SIDE pixels. */
static void addRun(uint32_t start, int bits, uint32_t pixels) {
  const uint32_t bytes = bits == 32 ? 4 : 2, n = pixels >= 2u * (uint32_t)side ? pixels / (uint32_t)side : 1;
  uint32_t k;
  for (k = 0; k < n && rowCount < MAX_ROWS; k++) {
    rows[rowCount].address = start + k * (uint32_t)side * bytes;
    rows[rowCount].bits = bits;
    rows[rowCount++].pixels = n > 1 ? (uint32_t)side : pixels;
  }
}

/* rows of at least 90 % of SIDE matching pixels, in every readable region except our own tables */
static void findRows(uint32_t c) {
  const uint16_t h1 = to1555(c), h5 = to565(c);
  const int need = side * 9 / 10;
  int r;
  rowCount = 0;
  for (r = 0; r < regionCount; r++) {
    uint32_t a;
    int run32 = 0, run1555 = 0, run565 = 0;
    uint32_t start32 = 0, start1555 = 0, start565 = 0;
    if ((uintptr_t)regions[r].start <= (uintptr_t)rows && (uintptr_t)rows < regions[r].end) continue;
    if ((uintptr_t)regions[r].start <= (uintptr_t)chunk && (uintptr_t)chunk < regions[r].end) continue;
    for (a = regions[r].start; a < regions[r].end; a += CHUNK) {
      const uint32_t n = regions[r].end - a < CHUNK ? regions[r].end - a : CHUNK;
      uint32_t i;
      if (!readInto(a, chunk, n)) { run32 = run1555 = run565 = 0; continue; }
      for (i = 0; i + 4 <= n; i += 4) {
        const uint32_t v = (uint32_t)chunk[i] << 24 | (uint32_t)chunk[i + 1] << 16 | (uint32_t)chunk[i + 2] << 8 | chunk[i + 3];
        const uint16_t hi = (uint16_t)(v >> 16), lo = (uint16_t)v;
        if (match32(v, c)) { if (!run32++) start32 = a + i; }
        else { if (run32 >= need) addRun(start32, 32, (uint32_t)run32); run32 = 0; }
        if ((hi & 0x7fff) == h1 && (lo & 0x7fff) == h1) { if (!run1555) start1555 = a + i; run1555 += 2; }
        else { if (run1555 >= need) addRun(start1555, 15, (uint32_t)run1555); run1555 = 0; }
        if (hi == h5 && lo == h5) { if (!run565) start565 = a + i; run565 += 2; }
        else { if (run565 >= need) addRun(start565, 16, (uint32_t)run565); run565 = 0; }
      }
    }
    if (run32 >= need) addRun(start32, 32, (uint32_t)run32);
    if (run1555 >= need) addRun(start1555, 15, (uint32_t)run1555);
    if (run565 >= need) addRun(start565, 16, (uint32_t)run565);
  }
}

/* consecutive rows of one kind with one distance between them make a buffer */
static void groupRows(void) {
  int i = 0;
  bufferCount = 0;
  while (i < rowCount && bufferCount < MAX_BUFFERS) {
    int j = i + 1;
    uint32_t stride = 0;
    if (j < rowCount && rows[j].bits == rows[i].bits) stride = rows[j].address - rows[i].address;
    while (j < rowCount && rows[j].bits == rows[i].bits && stride && rows[j].address - rows[j - 1].address == stride) j++;
    if (j - i >= tall / 2) {
      Buffer *b = &buffers[bufferCount++];
      b->address = rows[i].address; b->rowBytes = stride; b->rows = (uint32_t)(j - i); b->bits = (uint32_t)rows[i].bits;
      b->holdsA = 1; b->holdsB = 0;
    }
    i = j > i + 1 ? j : i + 1;
  }
}

static int bufferOf(uint32_t w) {
  int k;
  for (k = 0; k < bufferCount; k++) {
    const uint32_t end = buffers[k].address + buffers[k].rowBytes * buffers[k].rows;
    if (w + 256 >= buffers[k].address && w < end) return k;
  }
  return -1;
}

static int visit(uint32_t address) {
  uint32_t h = (address >> 2) * 2654435761U & (HASH - 1);
  while (seen[h]) { if (seen[h] == address) return 0; h = (h + 1) & (HASH - 1); }
  seen[h] = address;
  return 1;
}

static void searchPointers(uint32_t root) {
  int head = 0;
  nodeCount = chainCount = 0;
  memset(seen, 0, HASH * sizeof *seen);
  nodes[nodeCount].address = root; nodes[nodeCount].parent = -1; nodes[nodeCount].offset = 0; nodes[nodeCount++].depth = 0;
  visit(root);
  while (head < nodeCount) {             /* all nodes, also after MAX_CHAINS chains (the row table alone gives 64) */
    const Node n = nodes[head];
    /* the context whole; below it less the deeper it is: 0x2000, 0x800, 0x400, 0x200 */
    const int bytes = readable(n.address, n.depth == 0 ? ROOT_BYTES : n.depth == 1 ? 0x2000 : n.depth == 2 ? 0x800 : NODE_BYTES >> (n.depth - 3));
    int i;
    if (bytes >= 4 && readInto(n.address, chunk, (uint32_t)bytes & ~3u))
      for (i = 0; i + 4 <= (bytes & ~3); i += 4) {
        const uint32_t w = (uint32_t)chunk[i] << 24 | (uint32_t)chunk[i + 1] << 16 | (uint32_t)chunk[i + 2] << 8 | chunk[i + 3];
        const int k = bufferOf(w);
        if (k >= 0) {
          if (chainCount >= MAX_CHAINS) continue;
          chains[chainCount].node = head; chains[chainCount].offset = (uint32_t)i; chains[chainCount].target = w;
          chains[chainCount++].buffer = k;
          continue;
        }
        if (n.depth < maxDepth && (w & 3) == 0 && w >= 0x1000 && readable(w, 4) && nodeCount < MAX_NODES && visit(w)) {
          nodes[nodeCount].address = w; nodes[nodeCount].parent = head; nodes[nodeCount].offset = (uint32_t)i;
          nodes[nodeCount++].depth = n.depth + 1;
        }
      }
    head++;
  }
}

static void printChain(const Chain *c) {
  int path[8], n = 0, k = c->node, i;
  while (k >= 0 && n < 8) { path[n++] = k; k = nodes[k].parent; }
  printf("winbuf: chain: context");
  for (i = n - 2; i >= 0; i--) printf(" +0x%x ->", nodes[path[i]].offset);
  printf(" +0x%x = 0x%08x (buffer %d %+ld)\n", c->offset, c->target, c->buffer, (long)c->target - (long)buffers[c->buffer].address);
}

/* follow a chain again from the context: where does it lead now */
static uint32_t follow(const Chain *c, uint32_t root) {
  int path[8], n = 0, k = c->node, i;
  uint32_t a = root, w = 0;
  while (k >= 0 && n < 8) { path[n++] = k; k = nodes[k].parent; }
  for (i = n - 2; i >= 0; i--) { if (!readInto(a + nodes[path[i]].offset, &w, 4)) return 0; a = w; }
  return readInto(a + c->offset, &w, 4) ? w : 0;
}

static double started;
static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return t.tv_sec + t.tv_usec / 1e6 - started;
}

/* The renderer's own context, which GLEngine passes to every gld function and dispatch slot (the App GLD sees only that):
   for GLDriver the GL state is at its +0x0c (docs/gpu-tiger-gl-stack.md). Candidates: nodes whose +0x0c points into the
   first 0x20000 bytes of the GL context. */
static void rendererChains(uint32_t root, uint32_t state) {
  (void)root;
  enum { MAX_CANDIDATES = 8 };
  uint32_t candidates[MAX_CANDIDATES];
  int found = 0, k, i, nodesBefore = nodeCount;
  for (k = 0; k < nodesBefore && found < MAX_CANDIDATES; k++) {
    uint32_t w = 0;
    uint32_t w2 = 0;
    if (nodes[k].depth == 0) continue;
    /* the renderer's context holds the GL state's pointer: GLDriver at +0x0c, GLRendererFloat at +0xd8 */
    if (!(readInto(nodes[k].address + 0x0c, &w, 4) && w == state) && !(readInto(nodes[k].address + 0xd8, &w2, 4) && w2 == state)) continue;
    for (i = 0; i < found && candidates[i] != nodes[k].address; i++) { }
    if (i < found) continue;
    candidates[found++] = nodes[k].address;
    printf("winbuf: renderer context candidate 0x%08x (the state at its %s), reached from the context as", nodes[k].address,
           w == state ? "+0x0c: GLDriver" : "+0xd8: GLRendererFloat");
    { int path[8], n = 0, j = k, m; while (j >= 0 && n < 8) { path[n++] = j; j = nodes[j].parent; }
      for (m = n - 2; m >= 0; m--) printf(" +0x%x", nodes[path[m]].offset); }
    printf("\n");
  }
  for (i = 0; i < found; i++) {
    const int saved = maxDepth;
    maxDepth = 2;
    searchPointers(candidates[i]);
    maxDepth = saved;
    printf("winbuf: from candidate 0x%08x: %d nodes, %d chains\n", candidates[i], nodeCount, chainCount);
    for (k = 0; k < chainCount && k < 24; k++) { printf("winbuf:   from the renderer context:"); printChain(&chains[k]); }
    for (k = 0; k < chainCount; k++) {
      /* the record that holds the buffer's address one level down: its words around that place, with the ones equal to the
         window's side, the buffer's row bytes or its row bytes / 4 marked (the drawable's size and pitch, if they are there) */
      const Node *n = &nodes[chains[k].node];
      const Buffer *b = &buffers[chains[k].buffer];
      uint32_t words[64], j;
      if (n->depth != 1 || chains[k].target != b->address) continue;
      if (!readInto(n->address + (chains[k].offset & ~0xffu) - 0x80, words, sizeof words)) continue;
      printf("winbuf: record 0x%08x (+0x%x of the renderer context), words +0x%x to +0x%x:\n", n->address, n->offset,
             (chains[k].offset & ~0xffu) - 0x80, (chains[k].offset & ~0xffu) + 0x80 - 4);
      for (j = 0; j < 64; j++) {
        const uint32_t at = (chains[k].offset & ~0xffu) - 0x80 + j * 4, v = words[j];
        if (v == (uint32_t)side || v == b->rowBytes || v == b->rowBytes / 4 || v == b->address || v == b->rows ||
            v == ((uint32_t)side << 16 | (uint32_t)side))
          printf("winbuf:   +0x%x = 0x%08x (%u)%s\n", at, v, v, v == b->address ? " the buffer" : v == b->rowBytes ? " row bytes" :
                 v == b->rowBytes / 4 ? " row pixels" : "");
      }
      break;
    }
  }
}

static void clearTo(uint32_t c) {
  glClearColor((c >> 16 & 255) / 255.0f, (c >> 8 & 255) / 255.0f, (c & 255) / 255.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | (depthBuffer ? GL_DEPTH_BUFFER_BIT : 0));
  glFinish();
}

static int holds(const Buffer *b, uint32_t c) {
  uint32_t i, hits = 0, v32;
  uint16_t v16;
  for (i = 0; i < b->rows; i += b->rows / 8 + 1) {
    const uint32_t a = b->address + i * b->rowBytes + (uint32_t)(side / 2) * (b->bits == 32 ? 4 : 2);
    if (b->bits == 32) hits += readInto(a, &v32, 4) && match32(v32, c);
    else if (readInto(a, &v16, 2)) hits += b->bits == 15 ? (v16 & 0x7fff) == to1555(c) : v16 == to565(c);
  }
  return hits >= 7;
}

static void probe(int value) {
  const uint32_t root = (uint32_t)(uintptr_t)CGLGetCurrentContext();
  int k, drawn = -1, chained = 0;
  uint32_t state = 0;
  (void)value;
  clearTo(colourA);
  listRegions();
  findRows(colourA);
  groupRows();
  printf("winbuf: context 0x%08x, %d writable regions, %d rows of colour A, %d buffers (%.1f s)\n", root, regionCount, rowCount,
         bufferCount, now());
  fflush(stdout);
  for (k = 0; k < bufferCount; k++)
    printf("winbuf: buffer %d at 0x%08x, %u bits, row bytes %u, %u rows\n", k, buffers[k].address, buffers[k].bits,
           buffers[k].rowBytes, buffers[k].rows);
  if (bufferCount == 0) { printf("winbuf: no buffer holds colour A\n"); exit(3); }
  searchPointers(root);
  printf("winbuf: %d nodes followed to depth %d, %d chains (%.1f s)\n", nodeCount, maxDepth, chainCount, now());
  for (k = 0; k < chainCount; k++) printChain(&chains[k]);
  if (single) glFlush(); else glutSwapBuffers();
  clearTo(colourB);
  for (k = 0; k < bufferCount; k++) {
    buffers[k].holdsA = (uint32_t)holds(&buffers[k], colourA);
    buffers[k].holdsB = (uint32_t)holds(&buffers[k], colourB);
    printf("winbuf: after the %s and colour B: buffer %d holds %s\n", single ? "flush" : "swap", k,
           buffers[k].holdsB ? "B (drawn into)" : buffers[k].holdsA ? "A still" : "neither");
    if (buffers[k].holdsB && drawn < 0) drawn = k;
  }
  {
    /* Is GLEngine's context the GL state the App GLD reads (XGS_S_CLEAR_COLOR 0x2da0: colour B now)? And its words where the
       buffer's address is (+0x1674 in runs winbuf-4 to -6), to name width, height and row pixels */
    float f[4];
    uint32_t w[32], j;
    if (readInto(root + 0x2da0, f, sizeof f))
      printf("winbuf: context +0x2da0 (the clear colour if it is the GL state): %.4f %.4f %.4f %.4f; colour B is %.4f %.4f %.4f 1\n",
             f[0], f[1], f[2], f[3], (colourB >> 16 & 255) / 255.0, (colourB >> 8 & 255) / 255.0, (colourB & 255) / 255.0);
    {
      /* where the clear colour (B) is: the GL state's base is that place minus 0x2da0 */
      const float want[4] = {(colourB >> 16 & 255) / 255.0f, (colourB >> 8 & 255) / 255.0f, (colourB & 255) / 255.0f, 1.0f};
      uint32_t at, a;
      int r;
      printf("winbuf: the context's readable bytes: 0x%x\n", readable(root, ROOT_BYTES));
      for (r = 0; r < regionCount; r++)          /* every writable region: the state may be an allocation of its own */
        for (a = regions[r].start; a < regions[r].end; a += CHUNK) {
          const uint32_t n = regions[r].end - a < CHUNK ? regions[r].end - a : CHUNK;
          if ((uintptr_t)a <= (uintptr_t)want && (uintptr_t)want < a + n) continue;
          if (!readInto(a, chunk, n)) continue;
          for (at = 0; at + 16 <= n; at += 4)
            if (!memcmp(chunk + at, want, sizeof want))
            { printf("winbuf: colour B's clear colour at 0x%08x (context %+ld): the GL state at 0x%08x if 0x2da0 holds\n", a + at,
                     (long)(a + at) - (long)root, a + at - 0x2da0);
              if (!state) state = a + at - 0x2da0; }
        }
    }
    if (readInto(root + 0x1600, w, sizeof w))
      for (j = 0; j < 32; j++)
        if (w[j]) printf("winbuf: context +0x%x = 0x%08x (%u)\n", 0x1600 + j * 4, w[j], w[j]);
  }
  if (state) {
    rendererChains(root, state);
    searchPointers(root);           /* the context's chains again, for step 4 */
  }
  for (k = 0; k < chainCount; k++) {
    const uint32_t now = follow(&chains[k], root);
    printf("winbuf: chain %d now 0x%08x (%s)\n", k, now, now == chains[k].target ? "the same" : "changed");
    if (chains[k].buffer == drawn && now == chains[k].target) chained = 1;
  }
  printf("winbuf: result: %s; renderer \"%s\"; GL error 0x%x\n",
         drawn < 0 ? "no buffer was drawn into" : chained ? "a drawn buffer with a steady chain" : "a drawn buffer, no steady chain",
         (const char *)glGetString(GL_RENDERER), (unsigned)glGetError());
  fflush(stdout);
  exit(drawn < 0 ? 3 : chained ? 0 : 1);
}

static void display(void) { }

int main(int argc, char **argv) {
  if (argc >= 2 && sscanf(argv[1], "%dx%d", &side, &tall) != 2) tall = side = atoi(argv[1]);   /* SIDE or WIDTHxHEIGHT */
  single = argc >= 3 && !strcmp(argv[2], "single");
  depthBuffer = !(argc >= 4 && !strcmp(argv[3], "nodepth"));
  if (argc >= 5) maxDepth = atoi(argv[4]);
  if (side < 64 || side > 640 || tall < 64 || tall > 640 || maxDepth < 1 || maxDepth > 4 || argc > 5 ||
      (argc >= 3 && strcmp(argv[2], "single") && strcmp(argv[2], "double")) ||
      (argc >= 4 && strcmp(argv[3], "depth") && strcmp(argv[3], "nodepth"))) {
    fprintf(stderr, "usage: gl-winbuf SIDE|WxH [double|single [depth|nodepth [DEPTH]]]   (SIDE 64 to 640, DEPTH 1 to 4)\n");
    return 2;
  }
  started = 0;
  started = now();
  nodes = malloc(MAX_NODES * sizeof *nodes);
  seen = malloc(HASH * sizeof *seen);
  if (!nodes || !seen) return 2;
  glutInit(&argc, argv);
  glutInitDisplayMode(GLUT_RGBA | (single ? GLUT_SINGLE : GLUT_DOUBLE) | (depthBuffer ? GLUT_DEPTH : 0));
  glutInitWindowSize(side, tall);
  glutInitWindowPosition(1400, 560);
  glutCreateWindow("gl-winbuf");
  printf("winbuf: renderer \"%s\", %d x %d, %s, %s\n", (const char *)glGetString(GL_RENDERER), side, tall,
         single ? "single" : "double", depthBuffer ? "depth" : "no depth");
  fflush(stdout);
  glutDisplayFunc(display);
  glutTimerFunc(1500, probe, 0);
  glutMainLoop();
  return 0;
}
