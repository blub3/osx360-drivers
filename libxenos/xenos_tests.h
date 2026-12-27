/*
 * xenos_tests.h
 * libxenos: the GPU tests as user programs (GPU plan step 1.4; the catalog for XenosTestBench is in
 * docs/gpu-driver-plan.md). Portable C99: each test writes its data into GPU memory through a CPU
 * pointer, builds its commands, and after the fence checks the resolved pixels against ChatGPT's
 * reference rules from the matching gpu/lab test. The host build runs the same commands through
 * XenosGPU's address check.
 */

#ifndef xenos_tests_h
#define xenos_tests_h

#include <stdint.h>
#include "xenos_cmd.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
  XENOS_TEST_MEMORY = 128 * 1024,    /* one allocation per test run */
  XENOS_TEST_READBACK = 0x1000,      /* byte offset of the resolved 32 x 32 picture (tiled) */
  XENOS_TEST_COMMANDS = 0x10000,     /* byte offset of the command words inside it */
  XENOS_TEST_COMMAND_WORDS = 4096,
  XENOS_TEST_SIDE = 32,
  XENOS_TEST_PIXELS = XENOS_TEST_SIDE * XENOS_TEST_SIDE
};

typedef struct {
  uint32_t gpu;                      /* GPU address of the allocation */
  volatile uint32_t *cpu;            /* CPU mapping (uncached on the Xbox) */
} XenosTestMemory;

/* Per-pixel verdict in XenosTestReport.mask (XenosTestBench's difference picture). */
enum {
  XENOS_PIXEL_OK = 0,
  XENOS_PIXEL_WRONG = 1,
  XENOS_PIXEL_EITHER = 2             /* differs, but within what the test allows (edges, blending, filtering) */
};

typedef struct {
  uint32_t pixels, mismatches, firstX, firstY, observed, expected, hash;
  uint32_t image[XENOS_TEST_PIXELS]; /* resolved pixels, row-major ARGB */
  uint32_t reference[XENOS_TEST_PIXELS];  /* what the pass rule expects (on edges: the likelier colour) */
  uint8_t mask[XENOS_TEST_PIXELS];   /* XENOS_PIXEL_* */
  uint32_t fence, submissions;       /* driver tests (xenos_driver_tests.h): last fence, batches submitted */
  char summary[320];                 /* driver tests: each check and its outcome */
} XenosTestReport;

typedef struct {
  const char *name;                  /* command-line name */
  const char *group;                 /* XenosTestBench group */
  const char *title;
  const char *source;                /* ChatGPT's test it follows */
  /* Writes the test's data and commands. Returns the number of command words (0 on overflow). */
  uint32_t (*build)(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
  /* After the fence: 1 if every pixel matches. */
  int (*verify)(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
} XenosTest;

extern const XenosTest xenos_tests[];
extern const uint32_t xenos_test_count;

/* Negative cases for the address check: each builds a batch the driver must refuse. */
typedef struct {
  const char *name;
  uint32_t reason;                   /* expected kXenosCheck* */
  uint32_t (*build)(const XenosTestMemory *memory, XenosCmd *cmd);
} XenosRejectCase;

extern const XenosRejectCase xenos_reject_cases[];
extern const uint32_t xenos_reject_count;

/* Writes sentinels into the resolve pages (before submitting). */
void xenos_test_prepare(const XenosTestMemory *memory);

#ifdef __cplusplus
}
#endif

#endif
