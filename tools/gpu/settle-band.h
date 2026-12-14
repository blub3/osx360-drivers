/*
 * settle-band.h
 * The band windows that settle Tiger's framebuffer in the GLD's lazy direct mode (window-check settle, ws-scene
 * --tiny-settle; b07-6). The GLD must refuse a band as "too many pixels", so a band must be larger than the run's cap.
 *   band       1920 x 240 at (0, 700): 460,800 pixels; for caps under 460,800 (every run line up to queue 42)
 *   wide band  1480 x 1058 at (440, 22): 1,565,840 pixels; for caps under 1,565,840 (decision 22, the cap run). It lies
 *              right of every window the checks use (window-check's at x 240..352, ws-scene's tiny ones at x 300..356),
 *              so no refused shape overlaps them (g3-log.py's scene steps); the Dock and the menu bar stay above it.
 */
#ifndef SETTLE_BAND_H
#define SETTLE_BAND_H
enum { kBandLeft = 0, kBandTop = 700, kBandRight = 1920, kBandBottom = 940 };
enum { kWideBandLeft = 440, kWideBandTop = 22, kWideBandRight = 1920, kWideBandBottom = 1080 };
#define SETTLE_BAND_PIXELS ((kBandRight - kBandLeft) * (kBandBottom - kBandTop))
#define SETTLE_WIDE_BAND_PIXELS ((kWideBandRight - kWideBandLeft) * (kWideBandBottom - kWideBandTop))
#endif
