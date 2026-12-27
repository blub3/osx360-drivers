/*
 * test-app-policy: G-07's first form (xenos_app_policy.h) against a model of the two renderers. Each frame is a clear and
 * calls; a call is "unsupported" or not and uses depth or not; the recorder's refusal sticks for the rest of the frame (as
 * G-03's does). The model keeps, per buffer, the list of calls drawn into it: Apple's colour and depth, the GPU's colour and
 * depth (EDRAM). A move copies the GPU's colour (and depth, if the policy says so) into Apple's; a submit copies the colour.
 * A frame is right if Apple's colour after the frame lists every call once, in order, and, where Apple's renderer drew
 * (stock and moved frames), so does its depth for the calls that use depth. Patterns: random rates, a toggle every frame, all takeable, rare refusals; 10,000 frames each, many seeds.
 *   gcc -std=c99 -Wall -Wextra -I XenosGLD/src -o test-app-policy XenosGLD/test/test-app-policy.c XenosGLD/src/xenos_app_policy.c
 */
#include "xenos_app_policy.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXCALLS 64
static unsigned long checks, failures;
static void check(int ok, const char *what, unsigned seed, unsigned frame) {
  checks++;
  if (!ok && failures++ < 10) printf("FAIL %s (seed %u, frame %u)\n", what, seed, frame);
}

typedef struct { int n; int id[MAXCALLS]; } List;
static void add(List *l, int id) { l->id[l->n++] = id; }

static uint32_t rng;
static uint32_t next(void) { rng = rng * 1103515245u + 12345u; return rng >> 8; }

typedef struct { unsigned frames, gpu, moves, depthMoves, wrong; } Result;

/* pattern: 0 random (unsupported per call with rate/1000), 1 toggle (every other frame has one), 2 all takeable */
static Result run(unsigned seed, int pattern, unsigned rate, unsigned frames, uint32_t enter, uint32_t cap, uint32_t forgive) {
  XenosAppPolicy p; Result r = {0, 0, 0, 0, 0};
  uint32_t lastMoveFrame = 0, backoffAtMove = 0; int haveMove = 0;
  rng = seed * 2654435761u + 1;
  xenos_app_init(&p, enter, cap, forgive);
  for (unsigned f = 0; f < frames; f++) {
    List stockColour = {0, {0}}, stockDepth = {0, {0}}, gpuColour = {0, {0}}, gpuDepth = {0, {0}}, wantColour = {0, {0}}, wantDepth = {0, {0}};
    int calls = 1 + (int)(next() % 20), sticky = 0, sawStock = 0, moves = 0, anyUnsupported = 0, gpuDepthUsed = 0;
    XenosAppMode mode = xenos_app_begin(&p);
    if (mode == XA_GPU && haveMove) check(f - lastMoveFrame > backoffAtMove, "GPU again only after the back-off", seed, f);
    for (int c = 0; c < calls; c++) {
      int unsupported = pattern == 2 ? 0 : pattern == 1 ? ((f & 1) && c == calls / 2) : (int)(next() % 1000) < (int)rate;
      int depth = (int)(next() % 2);
      anyUnsupported |= unsupported; sticky |= unsupported;
      add(&wantColour, c); if (depth) add(&wantDepth, c);
      XenosAppAction a = xenos_app_call(&p, sticky, depth);
      if (a == XA_MOVE) {
        moves++;
        check(mode == XA_GPU && unsupported && !sawStock, "a move only at a GPU frame's first refusal", seed, f);
        check(p.moveDepth == gpuDepthUsed, "the move takes the depth exactly when the GPU part used it", seed, f);
        stockColour = gpuColour; if (p.moveDepth) stockDepth = gpuDepth;
        add(&stockColour, c); if (depth) add(&stockDepth, c);
        sawStock = 1;
      } else if (a == XA_DRAW_GPU) {
        check(mode == XA_GPU && !sticky && !sawStock, "the GPU draws only before any of Apple's calls, unrefused", seed, f);
        add(&gpuColour, c); if (depth) { add(&gpuDepth, c); gpuDepthUsed = 1; }
      } else {
        check(mode == XA_STOCK || sawStock, "Apple draws in a GPU frame only after the move", seed, f);
        add(&stockColour, c); if (depth) add(&stockDepth, c);
        sawStock = 1;
      }
    }
    XenosAppEnd e = xenos_app_end(&p);
    if (e == XA_END_SUBMIT) { stockColour = gpuColour; r.gpu++; check(!anyUnsupported, "no submitted frame holds an unsupported call", seed, f); }
    check(e == XA_END_SUBMIT || mode == XA_STOCK || moves == 1, "a GPU frame ends submitted or moved once", seed, f);
    check(moves <= 1, "at most one move per frame", seed, f);
    if (moves) { haveMove = 1; lastMoveFrame = f; backoffAtMove = p.holdoff; }
    /* depth matters where Apple's renderer draws on with it (stock and moved frames); after a submitted frame Apple's depth
     * is stale by design: the next frame begins with a clear (G-03 takes no frame without one) */
    int right = !memcmp(&stockColour, &wantColour, sizeof stockColour) &&
                (e == XA_END_SUBMIT || !memcmp(&stockDepth, &wantDepth, sizeof stockDepth));
    if (!right) r.wrong++;
    check(right, "Apple's colour and depth hold every call once, in order", seed, f);
    r.moves += (unsigned)moves;
  }
  r.frames = frames; r.depthMoves = p.depthMoves;
  check(p.gpuFrames == r.gpu && p.moves == r.moves && p.gpuFrames + p.stockFrames == frames, "the counts", seed, 0);
  return r;
}

int main(void) {
  const unsigned N = 10000;
  Result t;
  /* the toggle (G-07's validation): never on the GPU, never a move, never wrong */
  for (unsigned s = 1; s <= 20; s++) {
    t = run(s, 1, 0, N, 2, 256, 64);
    check(t.gpu == 0 && t.moves == 0 && t.wrong == 0, "toggle: all Apple's, no move", s, 0);
  }
  printf("toggle, 10,000 frames x 20 seeds: GPU frames %u, moves %u, wrong %u\n", t.gpu, t.moves, t.wrong);
  /* all takeable: the GPU from frame `enter` on */
  for (uint32_t enter = 1; enter <= 4; enter++) {
    t = run(enter, 2, 0, N, enter, 256, 64);
    check(t.gpu == N - enter && t.moves == 0 && t.wrong == 0, "all takeable: GPU after enter frames", enter, 0);
  }
  printf("all takeable, enter 1..4: GPU frames %u of %u (enter 4), wrong %u\n", t.gpu, N, t.wrong);
  /* random and rare refusals */
  unsigned rates[] = {1, 5, 20, 100, 500}, wrong = 0;
  for (unsigned i = 0; i < sizeof rates / sizeof rates[0]; i++) {
    unsigned gpu = 0, moves = 0, depthMoves = 0;
    for (unsigned s = 1; s <= 100; s++) {
      t = run(s, 0, rates[i], N, 2, 256, 64);
      gpu += t.gpu; moves += t.moves; depthMoves += t.depthMoves; wrong += t.wrong;
    }
    printf("unsupported per call %u/1000, 100 seeds x 10,000 frames: GPU frames %.1f %%, moves %.2f per 1,000 frames (%.0f %% with depth)\n",
           rates[i], 100.0 * gpu / (100.0 * N), 1000.0 * moves / (100.0 * N), moves ? 100.0 * depthMoves / moves : 0.0);
  }
  printf("wrong frames: %u\n", wrong);
  printf("%s, %lu checks\n", failures ? "FAIL" : "PASS", checks);
  return failures ? 1 : 0;
}
