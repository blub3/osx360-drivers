/*
 * test-gld-slots: G-01's dispatch-slot stubs (xenos_gld_slots.c with gld_slot_stubs.s from gld_slot_stubs.sh), on the G5.
 * A made-up dispatch table of "stock" functions with many kinds of signature (eight and more integer arguments, arguments
 * on the stack, floating-point arguments and results, 64-bit results); every call through a stub must give what the
 * function gives when called directly, and be counted under its slot. The test's clock hook does floating-point work, so
 * a stub that did not keep f1 to f13 would be seen.
 *   make-gld.sh builds and runs it.
 */
#include "xenos_gld_slots.h"
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 25) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}

/* the stock renderer's functions */
static uint32_t s8(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) {
  return a * 1 + b * 3 + c * 5 + d * 7 + e * 11 + f * 13 + g * 17 + h * 19;
}
static uint32_t s11(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h, uint32_t i,
                    uint32_t j, uint32_t k) {
  return s8(a, b, c, d, e, f, g, h) ^ (i * 23 + j * 29 + k * 31);
}
static double sf(double a, uint32_t n, double b, float c, double d, double e, double f, double g, double h, double i, double j,
                 double k, double l, double m, double o, uint32_t p) {
  return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h + 9 * i + 10 * j + 11 * k + 12 * l + 13 * m + 14 * o + n * 0.5 + p * 0.25;
}
static long long s64(uint32_t a, long long b) { return b * 3 + a; }
static float sfl(float a, float b) { return a * b - 1.0f; }
static uint32_t s0(void) { return 0xc0ffee; }
static uint32_t alt8(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) {
  return ~s8(a, b, c, d, e, f, g, h);
}
static uint32_t notStock(uint32_t a) { return a + 1; }

static const void *stockFunctions[] = {(void *)s8, (void *)s11, (void *)sf, (void *)s64, (void *)sfl, (void *)s0, (void *)alt8};
static int isStock(uint32_t address) {
  unsigned i;
  for (i = 0; i < sizeof stockFunctions / sizeof *stockFunctions; i++)
    if ((uint32_t)(uintptr_t)stockFunctions[i] == address) return 1;
  return 0;
}

static char lines[64][800];
static unsigned lineCount;
static void line(char kind, const char *name, const uint32_t *words, unsigned count) {
  unsigned i;
  size_t n;
  if (lineCount >= 64) return;
  n = (size_t)snprintf(lines[lineCount], sizeof lines[0], "%c %s", kind, name);
  for (i = 0; i < count && n + 12 < sizeof lines[0]; i++) n += (size_t)snprintf(lines[lineCount] + n, sizeof lines[0] - n, " %x", (unsigned)words[i]);
  lineCount++;
}
static volatile double sink;
static uint32_t fakeTime;
static uint32_t clockHook(void) {
  /* floating-point work in every slot entry: f0 to f13 are overwritten here if the compiler wants them */
  double x = fakeTime * 0.001, y = 1.25, z = 3.5, w = -7.0, q = 0.1, r = 2.0, t = 9.75;
  unsigned i;
  for (i = 0; i < 4; i++) { x = x * y + z; y = y * w - q; z = z * r + t; w = w + x; q = q * t; r = r - y; t = t * 0.5; }
  sink = x + y + z + w + q + r + t;
  return fakeTime;
}

static const char *lineLike(const char *start) {
  unsigned i;
  for (i = 0; i < lineCount; i++)
    if (strncmp(lines[i], start, strlen(start)) == 0) return lines[i];
  return NULL;
}

typedef uint32_t (*F8)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
typedef uint32_t (*F11)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
typedef double (*FF)(double, uint32_t, double, float, double, double, double, double, double, double, double, double, double,
                     double, double, uint32_t);
typedef long long (*F64)(uint32_t, long long);
typedef float (*FFL)(float, float);
typedef uint32_t (*F0)(void);
#define AT(t, i) ((t)(uintptr_t)table[i])

int main(void) {
  static uint32_t table[XGS_SLOTS], other[XGS_SLOTS];
  const XgsHooks hooks = {isStock, line, clockHook};
  unsigned i, round;
  uint32_t contexts[XGS_CONTEXTS + 1];

  /* the stub table: distinct addresses */
  for (i = 1; i < XGS_CONTEXTS * XGS_SLOTS; i++)
    if (xenos_gld_slot_stub_table[i] == xenos_gld_slot_stub_table[i - 1] || !xenos_gld_slot_stub_table[i]) break;
  expect(i == XGS_CONTEXTS * XGS_SLOTS, "stub addresses distinct and set", (long)i, 0);

  xenos_gld_slots_setup(&hooks);
  table[0] = (uint32_t)(uintptr_t)s8;
  table[1] = (uint32_t)(uintptr_t)s11;
  table[2] = (uint32_t)(uintptr_t)sf;
  table[3] = (uint32_t)(uintptr_t)s64;
  table[4] = (uint32_t)(uintptr_t)sfl;
  table[5] = (uint32_t)(uintptr_t)s0;
  table[6] = 0x1234;                                  /* a data word */
  table[7] = (uint32_t)(uintptr_t)notStock;           /* GLEngine's own function: left alone */
  table[63] = (uint32_t)(uintptr_t)s8;                /* the last slot */
  xenos_gld_slots_take(0x5000, table);
  expect(lineLike("D table 5000 ") != NULL, "D table line", 0, 0);
  expect(lineLike("D taken 5000 3f 80000000") != NULL, "D taken: slots 0-5 and 63", 0, 0);
  for (i = 0; i < 6; i++) expect(isStock(table[i]) == 0 && table[i] == xenos_gld_slot_stub_table[i], "slot taken", (long)i, (long)table[i]);
  expect(table[6] == 0x1234 && table[7] == (uint32_t)(uintptr_t)notStock && table[8] == 0, "other words left", 0, 0);

  for (round = 0; round < 200; round++) {
    const uint32_t a = round * 2654435761u, b = round + 7;
    const double d = round * 0.37 - 5;
    fakeTime = round * 300000;                        /* a report every few rounds */
    expect(AT(F8, 0)(a, b, 3, 4, 5, 6, 7, round) == s8(a, b, 3, 4, 5, 6, 7, round), "8 integers", (long)round, 0);
    expect(AT(F11, 1)(a, b, 3, 4, 5, 6, 7, 8, 9, round, a ^ b) == s11(a, b, 3, 4, 5, 6, 7, 8, 9, round, a ^ b), "11 integers (stack)", (long)round, 0);
    expect(AT(FF, 2)(d, a, d * 2, (float)d, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, d * d, b) ==
           sf(d, a, d * 2, (float)d, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, d * d, b), "floating point, mixed, on the stack", (long)round, 0);
    expect(AT(F64, 3)(a, (long long)a << 20 | b) == s64(a, (long long)a << 20 | b), "64-bit result", (long)round, 0);
    expect(AT(FFL, 4)((float)d, 1.5f) == sfl((float)d, 1.5f), "float result", (long)round, 0);
    expect(AT(F0, 5)() == 0xc0ffee, "no arguments", (long)round, 0);
    expect(AT(F8, 63)(1, 2, 3, 4, 5, 6, 7, 8) == s8(1, 2, 3, 4, 5, 6, 7, 8), "last slot", (long)round, 0);
  }
  for (i = 0; i < 6; i++) expect(xenos_gld_slots_count(i) == 200, "counted", (long)i, (long)xenos_gld_slots_count(i));
  expect(xenos_gld_slots_count(63) == 200 && xenos_gld_slots_count(6) == 0, "counted 63, not 6", 0, 0);
  expect(lineLike("S slot 0 ") != NULL, "periodic S lines", 0, 0);

  /* gldUpdateDispatch: the stock renderer puts another function into slot 0; the others still hold our stubs */
  lineCount = 0;
  table[0] = (uint32_t)(uintptr_t)alt8;
  xenos_gld_slots_take(0x5000, table);
  expect(lineLike("D taken 5000 1 0") != NULL && lineLike("D table") == NULL, "update: only slot 0 taken, no second table line", 0, 0);
  expect(AT(F8, 0)(1, 2, 3, 4, 5, 6, 7, 8) == alt8(1, 2, 3, 4, 5, 6, 7, 8), "update: the new function", 0, 0);
  expect(AT(F11, 1)(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11) == s11(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11), "update: the others kept", 0, 0);
  xenos_gld_slots_take(0x5000, table);
  expect(lineLike("D taken 5000 1 0") != NULL && lineCount == 1, "taking again changes nothing", (long)lineCount, 0);
  /* r46q: the first take read the whole table by kernel reads; the two updates of it read it directly */
  expect(xenos_gld_slots_direct_reads() == 2, "r46q: updates of a known table read directly", (long)xenos_gld_slots_direct_reads(), 2);

  /* a second context gets its own stubs, with its own functions in the same slot */
  memset(other, 0, sizeof other);
  other[0] = (uint32_t)(uintptr_t)s8;
  xenos_gld_slots_take(0x6000, other);
  expect(other[0] == xenos_gld_slot_stub_table[XGS_SLOTS] && ((F8)(uintptr_t)other[0])(1, 2, 3, 4, 5, 6, 7, 8) == s8(1, 2, 3, 4, 5, 6, 7, 8) &&
         AT(F8, 0)(1, 2, 3, 4, 5, 6, 7, 8) == alt8(1, 2, 3, 4, 5, 6, 7, 8), "two contexts, two functions in one slot", 0, 0);

  /* contexts beyond XGS_CONTEXTS: not taken, said once */
  lineCount = 0;
  for (i = 0; i < XGS_CONTEXTS + 1; i++) {
    static uint32_t t[XGS_CONTEXTS + 1][XGS_SLOTS];
    contexts[i] = 0x7000 + i;
    t[i][0] = (uint32_t)(uintptr_t)s0;
    xenos_gld_slots_take(contexts[i], t[i]);
    /* 0x5000 and 0x6000 hold two of the XGS_CONTEXTS */
    if (i == XGS_CONTEXTS - 3) expect(isStock(t[i][0]) == 0, "the last free context taken", (long)i, 0);
    if (i >= XGS_CONTEXTS - 2) expect(t[i][0] == (uint32_t)(uintptr_t)s0, "a context too many: not taken", (long)i, 0);
  }
  expect(lineLike("D full") != NULL, "D full", 0, 0);

  /* a forgotten context: its stubs answer 0 and are counted as lost; its slot is free again */
  xenos_gld_slots_forget(0x5000);
  expect(AT(F8, 0)(1, 2, 3, 4, 5, 6, 7, 8) == 0 && xenos_gld_slots_count(XGS_SLOTS) == 1, "forgotten: 0, lost counted", 0, 0);
  {
    static uint32_t t[XGS_SLOTS];
    t[0] = (uint32_t)(uintptr_t)s8;
    xenos_gld_slots_take(0x9000, t);
    expect(t[0] == xenos_gld_slot_stub_table[0] && ((F8)(uintptr_t)t[0])(1, 1, 1, 1, 1, 1, 1, 1) == s8(1, 1, 1, 1, 1, 1, 1, 1),
           "the free context used again", 0, 0);
  }
  lineCount = 0;
  xenos_gld_slots_report();
  expect(lineLike("S slot ffffffff 1") != NULL, "lost calls reported", 0, 0);

  /* r46q: a table that ends 8 words before unreadable memory is read word by word every time (a direct read would fault
     here), its 8 words taken; the same context's table moved to readable memory is then read whole and remembered */
  {
    const long page = sysconf(_SC_PAGESIZE);
    uint8_t *m = mmap(NULL, (size_t)page * 2, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
    uint32_t *shortTable, before;
    static uint32_t moved[XGS_SLOTS];
    expect(m != MAP_FAILED && mprotect(m + page, (size_t)page, PROT_NONE) == 0, "r46q: a guard page", 0, 0);
    shortTable = (uint32_t *)(m + page) - 8;
    memset(shortTable, 0, 8 * 4);
    shortTable[0] = (uint32_t)(uintptr_t)s8;
    shortTable[7] = (uint32_t)(uintptr_t)s0;
    xenos_gld_slots_forget(0x9000);
    before = xenos_gld_slots_direct_reads();
    xenos_gld_slots_take(0xa000, shortTable);
    shortTable[0] = (uint32_t)(uintptr_t)alt8;
    xenos_gld_slots_take(0xa000, shortTable);
    expect(xenos_gld_slots_direct_reads() == before, "r46q: a short table never read directly", (long)xenos_gld_slots_direct_reads(), (long)before);
    expect(isStock(shortTable[0]) == 0 && ((F8)(uintptr_t)shortTable[0])(1, 2, 3, 4, 5, 6, 7, 8) == alt8(1, 2, 3, 4, 5, 6, 7, 8) &&
           isStock(shortTable[7]) == 0, "r46q: a short table's words taken", 0, 0);
    moved[0] = (uint32_t)(uintptr_t)s8;
    xenos_gld_slots_take(0xa000, moved);
    xenos_gld_slots_take(0xa000, moved);
    expect(xenos_gld_slots_direct_reads() == before + 1 && isStock(moved[0]) == 0, "r46q: a moved table read whole, then directly",
           (long)xenos_gld_slots_direct_reads(), (long)before + 1);
    xenos_gld_slots_take(0xa000, shortTable);
    expect(xenos_gld_slots_direct_reads() == before + 1, "r46q: back to the short table: word by word again",
           (long)xenos_gld_slots_direct_reads(), (long)before + 1);
  }
  printf("test-gld-slots: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
