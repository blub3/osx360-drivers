/* test-app-engine.c (r34, 2026-12-14): xenos_app_pick_engine (xenos_app_engine.h) against fake memory. */
#include "xenos_app_engine.h"
#include <stdio.h>

enum { kAt = 0x160c, kWords = 8 };
static uint32_t addr[kWords], val[kWords];
static unsigned used;
static int failures, checks;

static void put(uint32_t address, uint32_t value) { addr[used] = address; val[used] = value; used++; }
static int readWord(uint32_t address, uint32_t *value) {
  unsigned i;
  for (i = 0; i < used; i++) if (addr[i] == address) { *value = val[i]; return 1; }
  return 0;
}
static void expect(const char *name, uint32_t current, uint32_t created, uint32_t state, uint32_t engine, XenosEngineFrom from,
                   uint32_t why) {
  XenosEngineFrom f = (XenosEngineFrom)9;
  uint32_t w = 99;
  const uint32_t got = xenos_app_pick_engine(current, created, state, kAt, readWord, &f, &w);
  checks++;
  if (got != engine || f != from || w != why) {
    failures++;
    printf("FAIL %s: engine %x from %d why %u (expected %x %d %u)\n", name, got, f, w, engine, from, why);
  }
}

int main(void) {
  const uint32_t state = 0x00500000, game = 0x004ed5cc, other = 0x00600000;
  put(game + kAt, state);                 /* the game's CGL context holds its state */
  put(other + kAt, 0x00700000);           /* another context (e.g. one AppKit made current) holds another state */
  expect("nothing", 0, 0, state, 0, XE_NONE, 2);
  expect("current only, agrees (as r23 to r33)", game, 0, state, game, XE_CURRENT, 0);
  expect("current wins when both agree", game, game, state, game, XE_CURRENT, 0);
  expect("Quake 3: no current context", 0, game, state, game, XE_CREATED, 0);
  expect("Quake 3: another context current (queue 129's reason 3)", other, game, state, game, XE_CREATED, 0);
  expect("neither agrees", other, other, state, 0, XE_NONE, 3);
  expect("current unreadable, created agrees", 0x1000, game, state, game, XE_CREATED, 0);
  expect("created unreadable", 0, 0x2000, state, 0, XE_NONE, 3);
  expect("current agrees, created unreadable", game, 0x2000, state, game, XE_CURRENT, 0);
  printf("test-app-engine: %d checks, %d failures\n", checks, failures);
  return failures != 0;
}
