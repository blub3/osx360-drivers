/*
 * test-app-flight.c (r56b, 2026-12-29): xenos_app_flight driven in changed orders. A random scheduler runs three actors one
 * step at a time: the drawing thread (frames one after another, as under the GPU path's lock), the presenter, and a GPU that
 * runs its ring in order (draws and copies). Frames are handed over or shown by the drawing thread, refused before their
 * submit, or drained first (a growth, textures written from the bottom or the top), at random. Checked at every write:
 *   I1 a frame writes a command and vertex set only when that set's last frame has passed its fence;
 *   I2 a frame submits its draws into a picture only when the copy of that picture's last frame was submitted before;
 *   I3 the presenter takes the frames in the order they were handed, each once; busy stays 0 to 2;
 *   I4 after a drain every draw submitted has run (nothing of the client in flight);
 * and at the end every frame handed was done. A broken rule (a third frame in flight; the set not alternating) must be caught.
 * Usage: test-app-flight [frames per seed] (default 50000, 40 seeds).
 */
#include "xenos_app_flight.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAXF = 1 << 21 };
static unsigned seed;
static unsigned rnd(void) { seed = seed * 1103515245u + 12345u; return (seed >> 8) & 0xFFFFFF; }
static int chance(unsigned per1000) { return rnd() % 1000 < per1000; }

typedef struct { int kind; uint32_t frame; } Item;   /* 1 draw, 2 copy */
static Item ring[64]; static int ringHead, ringCount;
static unsigned char *drawRan, *copySent, *handedFlag, *submitted;
static long failures, inFlightWrites, drains, handed, shownHere, refused;
static int broken;   /* 1: a third frame in flight; 2: the set not alternating */

static void fail(const char *what, uint32_t k) {
  if (failures++ < 8) printf("%s %s (frame %u, seed %u)\n", broken ? "caught (a broken rule, expected):" : "FAIL", what, k, seed);
}
static void ringPut(int kind, uint32_t k) {
  if (ringCount == 64) { fail("ring full (model)", k); return; }
  ring[(ringHead + ringCount++) % 64] = (Item){kind, k};
}
static void gpuStep(void) {
  if (!ringCount) return;
  Item it = ring[ringHead]; ringHead = (ringHead + 1) % 64; ringCount--;
  if (it.kind == 1) drawRan[it.frame] = 1;
}

static long runSeed(unsigned s, uint32_t frames) {
  XenosAppFlight f;
  int st = 0, set = 0, limit = 0, flight = 0, cur = 0, wanted = 0, drainNow = 0;
  int pst = 0; XafSlot ps = {0, 0, 0, 0, 0}; uint32_t pDelay = 0, expect = 0;
  uint32_t k = 0, lastUser[2] = {0, 0}, lastDrawer[2] = {0, 0};
  int userValid[2] = {0, 0}, drawerValid[2] = {0, 0};
  uint32_t handOrder[MAXF / 8 + 16]; uint32_t hPut = 0;
  long before = failures;
  seed = s; xaf_init(&f); ringHead = ringCount = 0;
  memset(drawRan, 0, frames + 1); memset(copySent, 0, frames + 1); memset(handedFlag, 0, frames + 1); memset(submitted, 0, frames + 1);
  while (k < frames || pst || f.busy || ringCount) {
    const unsigned who = rnd() % 3;
    if (who == 0 && k < frames) {                           /* the drawing thread */
      if (st == 0) {
        wanted = chance(900);
        flight = xaf_begin(&f, wanted, &set, &limit);
        if (broken == 1 && flight) limit = 2;
        if (broken == 2 && flight) set = f.lastSet;
        drainNow = chance(80);
        st = 1;
      } else if (st == 1) {
        if (f.busy > limit) continue;                       /* presentRoom / presentIdle */
        st = drainNow ? 2 : 3;
      } else if (st == 2) {
        if (f.busy) continue;                               /* the drain: presentIdle */
        uint32_t j;
        for (j = 0; j < k; j++) if (submitted[j] && !drawRan[j]) { fail("I4 drained with a draw not run", k); break; }
        drains++;
        st = 3;
      } else if (st == 3) {
        if (chance(30)) { refused++; xaf_not_handed(&f); st = 0; k++; continue; }   /* refused before its submit */
        if (userValid[set] && !drawRan[lastUser[set]]) fail("I1 set written before its last frame's fence", k);
        if (drawerValid[cur] && !copySent[lastDrawer[cur]]) fail("I2 picture drawn before its last frame's copy", k);
        if (f.busy) inFlightWrites++;
        ringPut(1, k); submitted[k] = 1;
        lastUser[set] = k; userValid[set] = 1; lastDrawer[cur] = k; drawerValid[cur] = 1;
        st = 4;
      } else if (st == 4) {
        if (wanted && chance(930)) {                         /* handed over */
          if (f.busy > 1) continue;
          xaf_hand(&f, k, (uint32_t)cur, 640, 480, set);
          handedFlag[k] = 1; handOrder[hPut++ % (sizeof handOrder / sizeof handOrder[0])] = k; handed++;
          st = 6;
        } else st = 5;
      } else if (st == 5) {                                  /* shown here: its own fence, then idle, then its own copy */
        if (!drawRan[k] || f.busy) continue;
        ringPut(2, k); copySent[k] = 1; shownHere++;
        xaf_not_handed(&f);
        st = 6;
      } else if (st == 6) {
        cur ^= 1;                                            /* background last: the next frame resolves into the other */
        st = 0; k++;
      }
    } else if (who == 1) {                                   /* the presenter */
      if (pst == 0) {
        if (!f.busy) continue;
        if (f.busy < 0 || f.busy > 2) fail("I3 busy out of 0 to 2", k);
        ps = xaf_oldest(&f);
        if (ps.sequence != handOrder[expect++ % (sizeof handOrder / sizeof handOrder[0])] || !handedFlag[ps.sequence])
          fail("I3 presenter's order", ps.sequence);
        pst = 1;
      } else if (pst == 1) {
        if (!drawRan[ps.sequence]) continue;                 /* its fence */
        ringPut(2, ps.sequence); copySent[ps.sequence] = 1;   /* the copy onto the screen */
        pDelay = rnd() % 6; pst = 2;
      } else if (pst == 2) {
        if (pDelay) { pDelay--; continue; }                  /* Present blocks until the flip */
        handedFlag[ps.sequence] = 2;
        xaf_done(&f); pst = 0;
      }
    } else if (chance(600)) gpuStep();
  }
  {
    uint32_t j;
    for (j = 0; j < frames; j++) if (handedFlag[j] == 1) { fail("a frame handed was never done", j); break; }
  }
  return failures - before;
}

int main(int argc, char **argv) {
  uint32_t frames = argc > 1 ? (uint32_t)atoi(argv[1]) : 50000;
  unsigned s;
  long caught1 = 0, caught2 = 0;
  if (frames > MAXF / 8) frames = MAXF / 8;
  drawRan = calloc(frames + 1, 1); copySent = calloc(frames + 1, 1); handedFlag = calloc(frames + 1, 1); submitted = calloc(frames + 1, 1);
  if (!drawRan || !copySent || !handedFlag || !submitted) return 2;
  for (s = 1; s <= 40; s++) runSeed(s * 7919u, frames);
  printf("test-app-flight: %u frames x 40 seeds: handed %ld, shown here %ld, refused %ld, drains %ld, writes while a frame was in flight %ld\n",
         frames, handed, shownHere, refused, drains, inFlightWrites);
  {
    const long kept = failures;
    failures = 0;
    broken = 1; for (s = 1; s <= 4; s++) caught1 += runSeed(s * 104729u, 20000);
    broken = 2; for (s = 1; s <= 4; s++) caught2 += runSeed(s * 104729u, 20000);
    broken = 0; failures = kept;
    printf("test-app-flight: broken rules caught: a third frame in flight %ld, the set not alternating %ld\n", caught1, caught2);
  }
  if (failures || inFlightWrites == 0 || caught1 == 0 || caught2 == 0) { printf("test-app-flight: FAIL (%ld failures)\n", failures); return 1; }
  printf("test-app-flight: PASS\n");
  return 0;
}
