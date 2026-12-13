//
// xenon_refresh_log.h: when the refresh timing line is printed under the key XenonFBRefreshTimingOnChange.
//
// Without the key every 16th screen prints a line, and on this machine that fills the kernel's message buffer
// within about four minutes, so the boot's own lines are lost (platform log, 2026-12-13, Leopard on lap1).
// With the key the first line is printed, and then a line only when something changed: the screen size, the
// bursts per screen, the copy time per screen by more than 1/16 of the last printed value, or the longest
// burst to more than twice the last printed one. Each printed line says how many alike were left out.
// Plain C with 32-bit arithmetic, no division and no kernel calls, so test/refresh_log_test.c runs this code.
//
#ifndef XENON_REFRESH_LOG_H
#define XENON_REFRESH_LOG_H

typedef struct {
  unsigned int printed;                                  // 0 until the first line
  unsigned int perScreenUS, bursts, longestUS, width, height;  // of the last printed line
  unsigned int alike;                                    // lines left out since then
} XenonRefreshLogState;

static inline int xenonRefreshLogShouldPrint(const XenonRefreshLogState *s, unsigned int perScreenUS,
                                             unsigned int bursts, unsigned int longestUS,
                                             unsigned int width, unsigned int height) {
  unsigned int diff;

  if (!s->printed) {
    return 1;
  }
  if ((width != s->width) || (height != s->height) || (bursts != s->bursts)) {
    return 1;
  }
  diff = (perScreenUS > s->perScreenUS) ? (perScreenUS - s->perScreenUS) : (s->perScreenUS - perScreenUS);
  if (diff > (s->perScreenUS >> 4)) {
    return 1;
  }
  if ((longestUS > s->longestUS) && ((longestUS - s->longestUS) > s->longestUS)) {
    return 1;
  }
  return 0;
}

static inline void xenonRefreshLogNotePrinted(XenonRefreshLogState *s, unsigned int perScreenUS,
                                              unsigned int bursts, unsigned int longestUS,
                                              unsigned int width, unsigned int height) {
  s->printed     = 1;
  s->perScreenUS = perScreenUS;
  s->bursts      = bursts;
  s->longestUS   = longestUS;
  s->width       = width;
  s->height      = height;
  s->alike       = 0;
}

#endif
