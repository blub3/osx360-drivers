/*
 * test-gld-cpu.c
 * xenos_gld_read_cpu (GPU plan step 4.3, r3d): a fragment program that is on (byte 0x430c, bit 0x01, measured with gl-prog)
 * is refused before any other reason; the other bits of that byte are not taken for it.
 */
#include "xenos_gld_cpu.h"
#include <stdio.h>
#include <string.h>

static uint8_t state[0x8000];
static unsigned checks, failures;
static void expect(int ok, const char *what, unsigned value) {
  checks++;
  if (!ok) { failures++; printf("FAIL %s (0x%02x)\n", what, value); }
}

int main(void) {
  const uint8_t *const none[XCD_UNITS] = {NULL, NULL, NULL};
  XenosCpuState s;
  unsigned v;
  for (v = 0; v < 256; v++) {
    memset(state, 0, sizeof state);
    state[XGC_FRAGMENT_PROGRAM] = (uint8_t)v;
    expect((xenos_gld_read_cpu(state, none, &s) == XCD_PROGRAM) == ((v & 1) != 0), "fragment program bit", v);
    memset(state, 0xff, sizeof state);     /* everything else set as well: the program still comes first */
    state[XGC_FRAGMENT_PROGRAM] = (uint8_t)v;
    expect((xenos_gld_read_cpu(state, none, &s) == XCD_PROGRAM) == ((v & 1) != 0), "fragment program bit among others", v);
  }
  expect(strcmp(xenos_cpu_name(XCD_PROGRAM), "a fragment program") == 0, "the reason's name", 0);
  /* the kinds of the log (step 4.3, G3) */
  memset(&s, 0, sizeof s);
  expect(xenos_cpu_kind(&s) == XCK_FILL, "kind: no unit", 0);
  s.unit[1].enabled = 1; s.unit[1].texture.minFilter = s.unit[1].texture.magFilter = XCD_NEAREST;
  expect(xenos_cpu_kind(&s) == XCK_ONE_NEAREST, "kind: unit 1 alone, nearest", 0);
  s.unit[1].texture.magFilter = XCD_LINEAR;
  expect(xenos_cpu_kind(&s) == XCK_ONE_LINEAR, "kind: linear magnification", 0);
  s.unit[1].texture.magFilter = XCD_NEAREST; s.unit[1].texture.minFilter = XCD_LINEAR;
  expect(xenos_cpu_kind(&s) == XCK_ONE_LINEAR, "kind: linear minification", 0);
  s.unit[0].enabled = 1;
  expect(xenos_cpu_kind(&s) == XCK_TWO, "kind: two units", 0);
  s.unit[2].enabled = 1;
  expect(xenos_cpu_kind(&s) == XCK_THREE, "kind: three units", 0);
  for (v = 0; v <= XCK_KINDS; v++) expect((xenos_cpu_kind_name((XenosCpuKind)v)[0] == '?') == (v == XCK_KINDS), "kind names", v);
  printf("test-gld-cpu: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
