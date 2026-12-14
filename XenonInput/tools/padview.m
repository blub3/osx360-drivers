/*
 * padview: shows a pad of the console's receiver 045e:02aa in a window on Mac OS X 10.4 (the input thread, 2026-12-14,
 * from the owner's wish of 21:50). The 15 buttons light while pressed, the two sticks are moving dots (with the box
 * of every place they reached), the two triggers are bars (with their highest value), the ring shows the slots that
 * have a pad, and the bottom lines show the values, the buttons seen at least once and the status packets.
 *
 * The reader is padusb.c: padread's open, configure-if-unconfigured and put-back (study 7.1, run in I2). The put-back
 * runs on Quit (Cmd-Q), on closing the window, at the end of --seconds, and on SIGTERM, SIGINT, SIGHUP and SIGPIPE.
 * Never a reset; nothing to the system controller; nothing installed.
 *
 * Usage:
 *   padview [--seconds N] [--log FILE] [--replay FILE [--speed X]] [--shot T:OUT.png]   a window (live, or a replay);
 *                                    [--end-shot OUT.png]
 *                                    --shot: at T s the window's view, drawn by AppKit, into a PNG (the window test);
 *                                    --end-shot: the same at the quit, before the put-back
 *   padview --replay FILE --snap T:OUT.png [--snap T:OUT.png ...] [--log F]  no window: PNG pictures at replay times
 *   padview --crop IN.png X,Y,W,H OUT.png    a rectangle (Cocoa screen coordinates, origin bottom left) of a picture
 * Started by `open` on padview.app (no arguments), it reads its arguments from padview.args in the folder that holds
 * padview.app, one per line. --replay reads padread's output lines (join, leave, report, status, other, info) and
 * feeds them back as packets at their times; --snap is the test that needs no screen.
 * The log gets padread's lines (join, leave, LED, the reports that changed, status) and, at the end, padread's two
 * summary lines per slot and "padview: done, exit N".
 *
 * Build (G5, Mac OS X 10.5, Xcode 3.1, in ~/osx360-build/input/):
 *   gcc -std=c99 -Wall -Wextra -Wno-unused-function -arch ppc -mmacosx-version-min=10.4 \
 *     -isysroot /Developer/SDKs/MacOSX10.4u.sdk -framework Cocoa -framework IOKit -framework ApplicationServices \
 *     -o padview padview.m padusb.c
 */
#import <Cocoa/Cocoa.h>
#include <ApplicationServices/ApplicationServices.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include "padproto.h"
#include "padusb.h"

#define STICK_STEP 2048 /* as padread: a report line only when a stick moved more than this */
#define W 640
#define H 440
#define MAX_SECONDS 1800

struct slotview {
  int present, ever;
  double join_t, leave_t;
  struct pad_state st, logged;
  int have_logged;
  struct pad_seen seen;
  uint8_t status4[4], other4[4];
  int have_status, have_other;
};

static struct slotview sv[4];
static FILE *lg;
static struct timeval t0;
static double replay_clock = -1; /* the event's time while a replay feeds without a window */
static int live, open_rc = -1, putback_rc = 0, shown, dirty = 1, finished;
static double seconds = 300, speed = 1;
static const char *replay_path, *log_path;
static volatile sig_atomic_t quit_sig;
static int quit_logged;
static double shot_t = -1;
static const char *shot_path, *end_shot_path;

struct ev { double t; int slot; unsigned n; uint8_t p[29]; };
static struct ev *evs;
static int nev, next_ev;
struct snap { double t; const char *path; };
static struct snap snaps[16];
static int nsnaps;

static double now(void) {
  struct timeval t;
  if (replay_clock >= 0) return replay_clock;
  gettimeofday(&t, NULL);
  return (double)(t.tv_sec - t0.tv_sec) + (double)(t.tv_usec - t0.tv_usec) / 1e6;
}

/* The time of a packet: the replay's own time in a replay (also in the window), else the time since the start. */
static double pkt_now(void) { return !live && replay_clock < 0 ? now() * speed : now(); }

/* ---- the packets ---- */

static void on_packet(void *ctx, int slot, const uint8_t *p, unsigned n) {
  struct slotview *v;
  double t = pkt_now();
  unsigned i;
  (void)ctx;
  if (slot < 0 || slot > 3) return;
  v = &sv[slot];
  switch (pad_classify(p, n)) {
    case PAD_JOIN:
      v->seen.joins++;
      v->present = v->ever = 1;
      v->join_t = t;
      memset(&v->st, 0, sizeof v->st);
      v->have_logged = 0;
      shown = slot;
      fprintf(lg, "%8.3f slot %d join (08 %02x)\n", t, slot, p[1]);
      if (live) padusb_led(slot);
      break;
    case PAD_LEAVE:
      v->seen.leaves++;
      v->present = 0;
      v->leave_t = t;
      memset(&v->st, 0, sizeof v->st);
      for (i = 0; i < 4; i++) /* show a pad that is still there */
        if (sv[i].present) { shown = (int)i; break; }
      fprintf(lg, "%8.3f slot %d leave (08 %02x)\n", t, slot, p[1]);
      break;
    case PAD_REPORT: {
      char names[128];
      v->seen.reports++;
      pad_decode(p + 4, &v->st);
      pad_seen_add(&v->seen, &v->st);
      if (!v->present) { v->present = v->ever = 1; v->join_t = t; }
      shown = slot;
      if (!v->have_logged || pad_changed(&v->logged, &v->st, STICK_STEP)) {
        pad_button_names(v->st.buttons, names, sizeof names);
        fprintf(lg, "%8.3f slot %d report: buttons %s; lt %u rt %u; left %d %d; right %d %d\n", t, slot, names, v->st.lt,
                v->st.rt, v->st.lx, v->st.ly, v->st.rx, v->st.ry);
        v->logged = v->st;
        v->have_logged = 1;
      }
      break;
    }
    case PAD_INFO:
      v->seen.infos++;
      fprintf(lg, "%8.3f slot %d info packet, %u bytes (not printed: it differs per pad)\n", t, slot, n);
      break;
    case PAD_STATUS:
      for (i = 0; i < 4; i++) v->status4[i] = i < n ? p[i] : 0;
      v->have_status = 1;
      if (v->seen.statuses++ < 20)
        fprintf(lg, "%8.3f slot %d status packet, %u bytes: %02x %02x %02x %02x\n", t, slot, n, v->status4[0],
                v->status4[1], v->status4[2], v->status4[3]);
      break;
    case PAD_OTHER:
      for (i = 0; i < 4; i++) v->other4[i] = i < n ? p[i] : 0;
      v->have_other = 1;
      if (v->seen.others++ < 20)
        fprintf(lg, "%8.3f slot %d other packet, %u bytes: %02x %02x %02x %02x\n", t, slot, n, v->other4[0],
                v->other4[1], v->other4[2], v->other4[3]);
      break;
    default:
      v->seen.shorts++;
      break;
  }
  dirty = 1;
}

/* ---- the replay: padread's lines back into packets ---- */

static void put16(uint8_t *p, int v) {
  p[0] = (uint8_t)(v & 0xff);
  p[1] = (uint8_t)((v >> 8) & 0xff);
}

static int load_replay(const char *path) {
  FILE *f = fopen(path, "r");
  char line[512];
  int cap = 0;
  if (!f) { fprintf(lg, "padview: cannot read %s\n", path); return -1; }
  while (fgets(line, sizeof line, f)) {
    struct ev e;
    char rest[440];
    unsigned a, b0, b1, b2, b3, n, lt, rt, k;
    int lx, ly, rx, ry;
    memset(&e, 0, sizeof e);
    if (sscanf(line, " %lf slot %d %439[^\n]", &e.t, &e.slot, rest) != 3 || e.slot < 0 || e.slot > 3) continue;
    if (sscanf(rest, "join (08 %x)", &a) == 1 || sscanf(rest, "leave (08 %x)", &a) == 1) {
      e.p[0] = 0x08; e.p[1] = (uint8_t)a; e.n = 2;
    } else if (strncmp(rest, "report: buttons ", 16) == 0) {
      char *semi = strchr(rest, ';'), *tok;
      uint16_t bits = 0;
      if (!semi || sscanf(semi, "; lt %u rt %u; left %d %d; right %d %d", &lt, &rt, &lx, &ly, &rx, &ry) != 6) continue;
      *semi = '\0';
      for (tok = strtok(rest + 16, " "); tok; tok = strtok(NULL, " "))
        for (k = 0; k < 15; k++)
          if (strcmp(tok, pad_buttons[k].name) == 0) bits |= pad_buttons[k].bit;
      e.p[1] = 0x01; e.p[3] = 0xf0; e.p[5] = 0x13;
      e.p[6] = (uint8_t)(bits >> 8); e.p[7] = (uint8_t)bits;
      e.p[8] = (uint8_t)lt; e.p[9] = (uint8_t)rt;
      put16(e.p + 10, lx); put16(e.p + 12, ly); put16(e.p + 14, rx); put16(e.p + 16, ry);
      e.n = 29;
    } else if (sscanf(rest, "status packet, %u bytes: %x %x %x %x", &n, &b0, &b1, &b2, &b3) == 5 ||
               sscanf(rest, "other packet, %u bytes: %x %x %x %x", &n, &b0, &b1, &b2, &b3) == 5) {
      e.p[0] = (uint8_t)b0; e.p[1] = (uint8_t)b1; e.p[2] = (uint8_t)b2; e.p[3] = (uint8_t)b3;
      e.n = n > 29 ? 29 : n;
    } else if (strncmp(rest, "info packet", 11) == 0) {
      e.p[1] = 0x0f; e.n = 29;
    } else {
      continue;
    }
    if (nev == cap) {
      cap = cap ? cap * 2 : 256;
      evs = realloc(evs, (size_t)cap * sizeof *evs);
      if (!evs) { fclose(f); return -1; }
    }
    evs[nev++] = e;
  }
  fclose(f);
  fprintf(lg, "padview: replay of %d packets from %s\n", nev, path);
  return nev > 0 ? 0 : -1;
}

static void feed_until(double t, int keep_clock) {
  while (next_ev < nev && evs[next_ev].t <= t) {
    if (keep_clock) replay_clock = evs[next_ev].t;
    on_packet(NULL, evs[next_ev].slot, evs[next_ev].p, evs[next_ev].n);
    next_ev++;
  }
}

/* ---- the drawing (Quartz, y upwards; the same for the window and the PNG) ---- */

static void path_rrect(CGContextRef c, double x0, double y0, double x1, double y1, double r) {
  CGContextBeginPath(c);
  CGContextMoveToPoint(c, x0 + r, y0);
  CGContextAddArcToPoint(c, x1, y0, x1, y1, r);
  CGContextAddArcToPoint(c, x1, y1, x0, y1, r);
  CGContextAddArcToPoint(c, x0, y1, x0, y0, r);
  CGContextAddArcToPoint(c, x0, y0, x1, y0, r);
  CGContextClosePath(c);
}

static void path_circle(CGContextRef c, double x, double y, double r) {
  CGContextBeginPath(c);
  CGContextAddArc(c, x, y, r, 0, 2 * M_PI, 0);
  CGContextClosePath(c);
}

static double text_width(CGContextRef c, double size, const char *s) {
  CGPoint p;
  /* The text matrix is not part of the graphics state: AppKit on Tiger leaves its own in the window's context (the
   * labels came out about five times too large on the Xbox, 2026-12-14 22:21), so set it each time. */
  CGContextSetTextMatrix(c, CGAffineTransformIdentity);
  CGContextSelectFont(c, "Helvetica", size, kCGEncodingMacRoman);
  CGContextSetTextDrawingMode(c, kCGTextInvisible);
  CGContextShowTextAtPoint(c, 0, 0, s, strlen(s));
  p = CGContextGetTextPosition(c);
  return p.x;
}

/* align: -1 left, 0 centre, 1 right. Returns the x after the text. */
static double text(CGContextRef c, double x, double y, double size, int align, double r, double g, double b,
                   const char *s) {
  double w = text_width(c, size, s);
  if (align == 0) x -= w / 2;
  if (align > 0) x -= w;
  CGContextSetTextDrawingMode(c, kCGTextFill);
  CGContextSetRGBFillColor(c, r, g, b, 1);
  CGContextShowTextAtPoint(c, x, y, s, strlen(s));
  return x + w;
}

struct col { double r, g, b; };
static const struct col C_DIM = {0.42, 0.42, 0.46}, C_LIT = {0.96, 0.96, 0.96}, C_A = {0.25, 0.82, 0.32},
                        C_B = {0.92, 0.27, 0.22}, C_X = {0.28, 0.52, 1.0}, C_Y = {1.0, 0.84, 0.2},
                        C_ON = {0.42, 0.92, 0.42};

/* A button: filled in its colour while pressed, a dark face with an outline in a dimmed colour otherwise. */
static void button(CGContextRef c, int round, double x, double y, double w, double h, int on, struct col k,
                   const char *label, double size) {
  if (round) path_circle(c, x, y, w / 2);
  else path_rrect(c, x - w / 2, y - h / 2, x + w / 2, y + h / 2, h / 3);
  if (on) CGContextSetRGBFillColor(c, k.r, k.g, k.b, 1);
  else CGContextSetRGBFillColor(c, 0.2, 0.2, 0.23, 1);
  CGContextSetRGBStrokeColor(c, k.r * 0.7, k.g * 0.7, k.b * 0.7, 1);
  CGContextSetLineWidth(c, on ? 2.5 : 1.5);
  CGContextDrawPath(c, kCGPathFillStroke);
  if (on) text(c, x, y - size / 3, size, 0, 0.08, 0.08, 0.08, label);
  else text(c, x, y - size / 3, size, 0, k.r * 0.8, k.g * 0.8, k.b * 0.8, label);
}

static void stick(CGContextRef c, double x, double y, double r, const struct slotview *v, int right) {
  const struct pad_state *s = &v->st;
  int on = (s->buttons & (right ? 0x8000 : 0x4000)) != 0;
  double sx = (right ? s->rx : s->lx) / 32768.0, sy = (right ? s->ry : s->ly) / 32768.0;
  int i0 = right ? 2 : 0;
  path_circle(c, x, y, r);
  if (on) CGContextSetRGBFillColor(c, 0.36, 0.36, 0.52, 1);
  else CGContextSetRGBFillColor(c, 0.16, 0.16, 0.19, 1);
  CGContextSetRGBStrokeColor(c, on ? 0.96 : 0.45, on ? 0.96 : 0.45, on ? 0.96 : 0.5, 1);
  CGContextSetLineWidth(c, on ? 3 : 1.5);
  CGContextDrawPath(c, kCGPathFillStroke);
  CGContextSetRGBStrokeColor(c, 0.3, 0.3, 0.34, 1);
  CGContextSetLineWidth(c, 1);
  CGContextBeginPath(c);
  CGContextMoveToPoint(c, x - r, y); CGContextAddLineToPoint(c, x + r, y);
  CGContextMoveToPoint(c, x, y - r); CGContextAddLineToPoint(c, x, y + r);
  CGContextStrokePath(c);
  if (v->seen.reports) { /* the box of every place the stick reached */
    double x0 = v->seen.min[i0] / 32768.0, x1 = v->seen.max[i0] / 32768.0;
    double y0 = v->seen.min[i0 + 1] / 32768.0, y1 = v->seen.max[i0 + 1] / 32768.0;
    CGContextSetRGBStrokeColor(c, 0.35, 0.6, 0.9, 1);
    CGContextStrokeRect(c, CGRectMake(x + x0 * r, y + y0 * r, (x1 - x0) * r, (y1 - y0) * r));
  }
  path_circle(c, x + sx * r, y + sy * r, 9);
  CGContextSetRGBFillColor(c, C_Y.r, C_Y.g, C_Y.b, v->present ? 1 : 0.35);
  CGContextFillPath(c);
  text(c, x, y - r - 14, 10, 0, C_DIM.r, C_DIM.g, C_DIM.b, right ? "right stick" : "left stick");
}

static void trigger(CGContextRef c, double x, double y0, double y1, unsigned v, unsigned max, const char *name) {
  char s[32];
  double h = y1 - y0;
  CGContextSetRGBFillColor(c, 0.16, 0.16, 0.19, 1);
  CGContextFillRect(c, CGRectMake(x - 12, y0, 24, h));
  CGContextSetRGBFillColor(c, 1.0, 0.55, 0.15, 1);
  CGContextFillRect(c, CGRectMake(x - 12, y0, 24, h * v / 255.0));
  CGContextSetRGBStrokeColor(c, 0.45, 0.45, 0.5, 1);
  CGContextSetLineWidth(c, 1.5);
  CGContextStrokeRect(c, CGRectMake(x - 12, y0, 24, h));
  if (max) { /* the highest value seen */
    CGContextSetRGBStrokeColor(c, 0.35, 0.6, 0.9, 1);
    CGContextBeginPath(c);
    CGContextMoveToPoint(c, x - 16, y0 + h * max / 255.0);
    CGContextAddLineToPoint(c, x + 16, y0 + h * max / 255.0);
    CGContextStrokePath(c);
  }
  snprintf(s, sizeof s, "%s %u", name, v);
  text(c, x, y0 - 14, 10, 0, C_LIT.r, C_LIT.g, C_LIT.b, s);
}

static void draw_scene(CGContextRef c, double w, double h) {
  const struct slotview *v = &sv[shown];
  const struct pad_state *s = &v->st;
  char line[256];
  double x;
  int i, nseen = 0;
  static const struct { int q; double a0, a1; } ring[4] = {{0, 90, 180}, {1, 0, 90}, {2, 180, 270}, {3, 270, 360}};

  CGContextSetRGBFillColor(c, 0.11, 0.11, 0.13, 1);
  CGContextFillRect(c, CGRectMake(0, 0, w, h));

  /* the header */
  if (!live) snprintf(line, sizeof line, "padview: replay at %.1fx, t %.1f s", speed, pkt_now());
  else if (open_rc == 0) snprintf(line, sizeof line, "padview: receiver 045e:02aa, %d slots reading, %.0f s of %.0f s",
                                  padusb_slots(), now(), seconds);
  else if (open_rc < 0) snprintf(line, sizeof line, "padview: opening the receiver");
  else snprintf(line, sizeof line, "padview: the receiver was not opened (%d: %s)", open_rc,
                open_rc == 1 ? "no receiver" : open_rc == 5 ? "open by another program" : open_rc == 4 ? "two receivers" :
                "an IOKit call failed");
  text(c, 16, h - 22, 13, -1, C_LIT.r, C_LIT.g, C_LIT.b, line);
  if (v->present) snprintf(line, sizeof line, "slot %d (light %d): a pad, joined at %.1f s", shown, shown + 1, v->join_t);
  else if (v->ever) snprintf(line, sizeof line, "slot %d (light %d): the pad left at %.1f s", shown, shown + 1, v->leave_t);
  else snprintf(line, sizeof line, "no pad yet: switch a pad on");
  text(c, w - 16, h - 22, 13, 1, v->present ? C_ON.r : C_DIM.r, v->present ? C_ON.g : C_DIM.g, v->present ? C_ON.b : C_DIM.b,
       line);

  /* the body */
  path_rrect(c, 40, 92, 600, 300, 70);
  CGContextSetRGBFillColor(c, 0.14, 0.14, 0.16, 1);
  CGContextSetRGBStrokeColor(c, 0.3, 0.3, 0.34, 1);
  CGContextSetLineWidth(c, 2);
  CGContextDrawPath(c, kCGPathFillStroke);

  /* the triggers, the bumpers */
  trigger(c, 52, 318, 400, s->lt, v->seen.lt_max, "LT");
  trigger(c, 588, 318, 400, s->rt, v->seen.rt_max, "RT");
  button(c, 0, 150, 324, 120, 24, (s->buttons & 0x0001) != 0, C_LIT, "LB", 11);
  button(c, 0, 490, 324, 120, 24, (s->buttons & 0x0002) != 0, C_LIT, "RB", 11);

  /* the ring of light (one quadrant per slot with a pad) around the Xbox button */
  for (i = 0; i < 4; i++) {
    CGContextBeginPath(c);
    CGContextAddArc(c, 320, 352, 27, (ring[i].a0 + 6) * M_PI / 180, (ring[i].a1 - 6) * M_PI / 180, 0);
    if (sv[ring[i].q].present) CGContextSetRGBStrokeColor(c, C_ON.r, C_ON.g, C_ON.b, 1);
    else CGContextSetRGBStrokeColor(c, 0.26, 0.26, 0.3, 1);
    CGContextSetLineWidth(c, 7);
    CGContextStrokePath(c);
  }
  button(c, 1, 320, 352, 34, 34, (s->buttons & 0x0004) != 0, C_ON, "xbox", 9);

  /* back, start; the sticks; the face buttons; the cross */
  button(c, 0, 280, 236, 40, 18, (s->buttons & 0x2000) != 0, C_LIT, "back", 9);
  button(c, 0, 360, 236, 40, 18, (s->buttons & 0x1000) != 0, C_LIT, "start", 9);
  stick(c, 150, 232, 46, v, 0);
  stick(c, 405, 158, 46, v, 1);
  button(c, 1, 490, 268, 32, 32, (s->buttons & 0x0080) != 0, C_Y, "Y", 13);
  button(c, 1, 490, 196, 32, 32, (s->buttons & 0x0010) != 0, C_A, "A", 13);
  button(c, 1, 454, 232, 32, 32, (s->buttons & 0x0040) != 0, C_X, "X", 13);
  button(c, 1, 526, 232, 32, 32, (s->buttons & 0x0020) != 0, C_B, "B", 13);
  button(c, 0, 238, 172, 28, 28, (s->buttons & 0x0100) != 0, C_LIT, "up", 8);
  button(c, 0, 238, 116, 28, 28, (s->buttons & 0x0200) != 0, C_LIT, "down", 8);
  button(c, 0, 210, 144, 28, 28, (s->buttons & 0x0400) != 0, C_LIT, "left", 8);
  button(c, 0, 266, 144, 28, 28, (s->buttons & 0x0800) != 0, C_LIT, "right", 8);

  /* the values */
  snprintf(line, sizeof line, "left x %d y %d    right x %d y %d    LT %u (max %u)    RT %u (max %u)", s->lx, s->ly,
           s->rx, s->ry, s->lt, v->seen.lt_max, s->rt, v->seen.rt_max);
  text(c, 16, 66, 11, -1, C_LIT.r, C_LIT.g, C_LIT.b, line);
  x = text(c, 16, 44, 11, -1, C_DIM.r, C_DIM.g, C_DIM.b, "seen:");
  for (i = 0; i < 15; i++) {
    int on = (v->seen.buttons & pad_buttons[i].bit) != 0;
    nseen += on;
    x = text(c, x + 7, 44, 11, -1, on ? C_ON.r : C_DIM.r, on ? C_ON.g : C_DIM.g, on ? C_ON.b : C_DIM.b, pad_buttons[i].name);
  }
  snprintf(line, sizeof line, "%d of 15", nseen);
  text(c, w - 16, 44, 11, 1, nseen == 15 ? C_ON.r : C_LIT.r, nseen == 15 ? C_ON.g : C_LIT.g, nseen == 15 ? C_ON.b : C_LIT.b,
       line);
  snprintf(line, sizeof line, "reports %u   info %u   status %u", v->seen.reports, v->seen.infos, v->seen.statuses);
  x = text(c, 16, 22, 11, -1, C_DIM.r, C_DIM.g, C_DIM.b, line);
  if (v->have_status) {
    snprintf(line, sizeof line, " (last %02x %02x %02x %02x)", v->status4[0], v->status4[1], v->status4[2], v->status4[3]);
    x = text(c, x, 22, 11, -1, C_DIM.r, C_DIM.g, C_DIM.b, line);
  }
  snprintf(line, sizeof line, "   other %u", v->seen.others);
  x = text(c, x, 22, 11, -1, C_DIM.r, C_DIM.g, C_DIM.b, line);
  if (v->have_other) {
    snprintf(line, sizeof line, " (last %02x %02x %02x %02x)", v->other4[0], v->other4[1], v->other4[2], v->other4[3]);
    x = text(c, x, 22, 11, -1, C_DIM.r, C_DIM.g, C_DIM.b, line);
  }
  text(c, w - 16, 22, 11, 1, C_DIM.r, C_DIM.g, C_DIM.b, "battery: not in the packets read so far");
}

/* ---- the end: put-back, summary ---- */

static int finish(void) {
  int i, rc;
  char names[128];
  if (finished) return 0;
  finished = 1;
  if (live && open_rc == 0) putback_rc = padusb_close();
  for (i = 0; i < 4; i++) {
    const struct pad_seen *z = &sv[i].seen;
    int nb = 0, k;
    if (!sv[i].ever && !z->statuses && !z->others && !z->infos) continue;
    for (k = 0; k < 15; k++) nb += (z->buttons & pad_buttons[k].bit) != 0;
    pad_button_names(z->buttons, names, sizeof names);
    fprintf(lg, "summary slot %d: joins %u leaves %u reports %u info %u status %u other %u short %u\n", i, z->joins,
            z->leaves, z->reports, z->infos, z->statuses, z->others, z->shorts);
    fprintf(lg, "summary slot %d: buttons %d of 15 (%s); lt max %u rt max %u; left x %d..%d y %d..%d; right x %d..%d "
            "y %d..%d\n", i, nb, names, z->lt_max, z->rt_max, z->min[0], z->max[0], z->min[1], z->max[1], z->min[2],
            z->max[2], z->min[3], z->max[3]);
  }
  rc = live ? (open_rc != 0 ? open_rc : putback_rc) : 0;
  fprintf(lg, "padview: done, exit %d\n", rc);
  fflush(lg);
  return rc;
}

static void on_signal(int sig) { quit_sig = sig; }

/* ---- the snapshots (no window) ---- */

static int write_png(const char *path) {
  CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
  void *data = calloc((size_t)W * H, 4);
  CGContextRef c = CGBitmapContextCreate(data, W, H, 8, W * 4, cs, kCGImageAlphaPremultipliedLast);
  CGImageRef img;
  CFURLRef url;
  CGImageDestinationRef d;
  int ok = 0;
  if (c) {
    draw_scene(c, W, H);
    img = CGBitmapContextCreateImage(c);
    url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, (CFIndex)strlen(path), false);
    d = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, NULL);
    if (d && img) {
      CGImageDestinationAddImage(d, img, NULL);
      ok = CGImageDestinationFinalize(d);
    }
    if (d) CFRelease(d);
    CFRelease(url);
    if (img) CGImageRelease(img);
    CGContextRelease(c);
  }
  CGColorSpaceRelease(cs);
  free(data);
  return ok ? 0 : -1;
}

static int snap_cmp(const void *a, const void *b) {
  double d = ((const struct snap *)a)->t - ((const struct snap *)b)->t;
  return d < 0 ? -1 : d > 0;
}

static int snapshots(void) {
  int i, bad = 0;
  qsort(snaps, (size_t)nsnaps, sizeof snaps[0], snap_cmp);
  for (i = 0; i < nsnaps; i++) {
    feed_until(snaps[i].t, 1);
    replay_clock = snaps[i].t;
    if (write_png(snaps[i].path) != 0) bad = 1;
    fprintf(lg, "snap %.3f %s %s\n", snaps[i].t, snaps[i].path, bad ? "FAILED" : "written");
  }
  finish();
  return bad;
}

/* ---- --crop: a rectangle of a PNG into another PNG (a screen picture cut to padview's window, on the Xbox, so the
 * rest of the screen never leaves it). The rectangle is the window's frame as the log gives it: Cocoa's screen
 * coordinates, the origin bottom left. ---- */

static int crop_png(const char *in, const char *rect, const char *outp) {
  double fx, fy, fw, fh;
  CFURLRef u, uo;
  CGImageSourceRef src;
  CGImageRef img = NULL, part = NULL;
  CGImageDestinationRef d = NULL;
  int ok = 0;
  if (sscanf(rect, "%lf,%lf,%lf,%lf", &fx, &fy, &fw, &fh) != 4 || fw <= 0 || fh <= 0) return 64;
  u = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)in, (CFIndex)strlen(in), false);
  src = CGImageSourceCreateWithURL(u, NULL);
  CFRelease(u);
  if (src) img = CGImageSourceCreateImageAtIndex(src, 0, NULL);
  if (img) part = CGImageCreateWithImageInRect(img, CGRectMake(fx, (double)CGImageGetHeight(img) - (fy + fh), fw, fh));
  if (part) {
    uo = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)outp, (CFIndex)strlen(outp), false);
    d = CGImageDestinationCreateWithURL(uo, CFSTR("public.png"), 1, NULL);
    CFRelease(uo);
    if (d) {
      CGImageDestinationAddImage(d, part, NULL);
      ok = CGImageDestinationFinalize(d);
      CFRelease(d);
    }
    printf("crop %ldx%ld from %ldx%ld: %s\n", (long)CGImageGetWidth(part), (long)CGImageGetHeight(part),
           (long)CGImageGetWidth(img), (long)CGImageGetHeight(img), ok ? "written" : "FAILED");
    CGImageRelease(part);
  } else {
    printf("crop: FAILED (%s)\n", img ? "the rectangle" : "the picture not read");
  }
  if (img) CGImageRelease(img);
  if (src) CFRelease(src);
  return ok ? 0 : 1;
}

/* ---- the window ---- */

@interface PVView : NSView
@end
@implementation PVView
- (BOOL)isOpaque { return YES; }
- (void)drawRect:(NSRect)r {
  NSRect b = [self bounds];
  (void)r;
  draw_scene((CGContextRef)[[NSGraphicsContext currentContext] graphicsPort], b.size.width, b.size.height);
}
@end

@interface PVApp : NSObject {
  NSWindow *win;
  PVView *view;
}
- (void)tick:(NSTimer *)t;
- (void)shot:(const char *)path;
@end
@implementation PVApp
- (void)applicationDidFinishLaunching:(NSNotification *)n {
  NSTimer *t;
  (void)n;
  win = [[NSWindow alloc] initWithContentRect:NSMakeRect(120, 120, W, H)
                                    styleMask:NSTitledWindowMask | NSClosableWindowMask | NSMiniaturizableWindowMask
                                      backing:NSBackingStoreBuffered
                                        defer:NO];
  [win setTitle:live ? @"padview" : @"padview (replay)"];
  view = [[PVView alloc] initWithFrame:NSMakeRect(0, 0, W, H)];
  [win setContentView:view];
  [win center];
  [win makeKeyAndOrderFront:nil];
  [NSApp activateIgnoringOtherApps:YES];
  [view display];
  gettimeofday(&t0, NULL);
  if (live) {
    open_rc = padusb_open(lg, on_packet, NULL);
    fprintf(lg, "padview: padusb_open %d\n", open_rc);
    fflush(lg);
  }
  t = [NSTimer scheduledTimerWithTimeInterval:1.0 / 30 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
  [[NSRunLoop currentRunLoop] addTimer:t forMode:NSEventTrackingRunLoopMode];
  [[NSRunLoop currentRunLoop] addTimer:t forMode:NSModalPanelRunLoopMode];
  dirty = 1;
}
/* The window's own pixels (what the screen shows) into a PNG, and the window's state on the log: the window test.
 * Not cacheDisplayInRect: that draws afresh into a new bitmap, and on Tiger it showed the text right while the
 * window showed it five times too large (2026-12-14 22:21). */
- (void)shot:(const char *)path {
  NSBitmapImageRep *rep;
  NSData *png;
  [view display];
  [view lockFocus];
  rep = [[NSBitmapImageRep alloc] initWithFocusedViewRect:[view bounds]];
  [view unlockFocus];
  png = [rep representationUsingType:NSPNGFileType properties:nil];
  fprintf(lg, "%8.3f window: visible %d, number %ld, miniaturized %d, key %d, app active %d, frame %.0f %.0f %.0f %.0f; "
          "shot %s %s\n", now(), [win isVisible], (long)[win windowNumber], [win isMiniaturized], [win isKeyWindow],
          [NSApp isActive], [win frame].origin.x, [win frame].origin.y, [win frame].size.width, [win frame].size.height,
          path, [png writeToFile:[NSString stringWithUTF8String:path] atomically:NO] ? "written" : "FAILED");
  [rep release];
}
- (void)tick:(NSTimer *)t {
  static double last_draw;
  double e = now();
  (void)t;
  if (finished) return;
  if (quit_sig || e >= seconds) {
    fprintf(lg, "%8.3f padview: %s\n", e, quit_sig ? "a signal: quit" : "the time is up: quit");
    quit_logged = 1;
    [NSApp terminate:nil];
    return;
  }
  if (!live) feed_until(e * speed, 0);
  if (shot_path && shot_t >= 0 && e >= shot_t) {
    shot_t = -1;
    [self shot:shot_path];
  }
  if (dirty || e - last_draw >= 1.0) { /* once a second for the clock in the header */
    dirty = 0;
    last_draw = e;
    [view setNeedsDisplay:YES];
  }
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a {
  (void)a;
  return YES;
}
- (void)applicationWillTerminate:(NSNotification *)n {
  (void)n;
  if (!quit_logged) fprintf(lg, "%8.3f padview: quit (the menu, the window or a quit request)\n", now());
  if (end_shot_path && view) [self shot:end_shot_path];
  exit(finish());
}
@end

/* ---- the arguments ---- */

static int read_args_file(char **out, int max) {
  NSString *dir = [[[NSBundle mainBundle] bundlePath] stringByDeletingLastPathComponent];
  NSString *p = [dir stringByAppendingPathComponent:@"padview.args"];
  FILE *f = fopen([p fileSystemRepresentation], "r");
  char line[512];
  int n = 0;
  if (!f) return 0;
  while (n < max && fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = '\0';
    if (line[0] == '\0' || line[0] == '#') continue;
    out[n++] = strdup(line);
  }
  fclose(f);
  return n;
}

static int usage(void) {
  fprintf(stderr, "usage: padview [--seconds N] [--log FILE] [--replay FILE [--speed X]] [--shot T:OUT.png] [--end-shot OUT.png]\n"
                  "       padview --replay FILE --snap T:OUT.png [--snap T:OUT.png ...] [--log FILE]\n");
  return 64;
}

int main(int argc, char **argv) {
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  char *args[40];
  int n = 0, i;
  struct sigaction sa;

  if (argc == 5 && strcmp(argv[1], "--crop") == 0) return crop_png(argv[2], argv[3], argv[4]);
  for (i = 1; i < argc && n < 40; i++)
    if (strncmp(argv[i], "-psn_", 5) != 0) args[n++] = argv[i];
  if (n == 0) n = read_args_file(args, 40);
  for (i = 0; i < n; i++) {
    const char *a = args[i], *v = i + 1 < n ? args[i + 1] : NULL;
    if (strcmp(a, "--seconds") == 0 && v) { seconds = atof(v); i++; }
    else if (strcmp(a, "--log") == 0 && v) { log_path = v; i++; }
    else if (strcmp(a, "--replay") == 0 && v) { replay_path = v; i++; }
    else if (strcmp(a, "--speed") == 0 && v) { speed = atof(v); i++; }
    else if (strcmp(a, "--snap") == 0 && v && nsnaps < 16 && strchr(v, ':')) {
      snaps[nsnaps].t = atof(v);
      snaps[nsnaps].path = strchr(v, ':') + 1;
      nsnaps++;
      i++;
    } else if (strcmp(a, "--end-shot") == 0 && v) {
      end_shot_path = v;
      i++;
    } else if (strcmp(a, "--shot") == 0 && v && strchr(v, ':')) {
      shot_t = atof(v);
      shot_path = strchr(v, ':') + 1;
      i++;
    } else return usage();
  }
  if (seconds <= 0 || seconds > MAX_SECONDS || speed <= 0 || (nsnaps && !replay_path)) return usage();
  for (i = 0; i < 4; i++) pad_seen_init(&sv[i].seen);
  lg = stdout;
  if (log_path && !(lg = fopen(log_path, "w"))) { fprintf(stderr, "padview: cannot write %s\n", log_path); return 66; }
  setvbuf(lg, NULL, _IOLBF, 0);
  live = replay_path == NULL;
  fprintf(lg, "padview: %s, %.0f s at most; %s\n", live ? "the receiver 045e:02aa" : "a replay", seconds,
          live ? "never a reset, nothing to the system controller" : "no device touched");
  if (!live && load_replay(replay_path) != 0) return 66;
  if (nsnaps) return snapshots();

  memset(&sa, 0, sizeof sa);
  sa.sa_handler = on_signal;
  sigaction(SIGTERM, &sa, NULL);
  sigaction(SIGINT, &sa, NULL);
  sigaction(SIGHUP, &sa, NULL);
  sigaction(SIGPIPE, &sa, NULL);

  [NSApplication sharedApplication];
  {
    NSMenu *bar = [[NSMenu alloc] initWithTitle:@""], *menu = [[NSMenu alloc] initWithTitle:@"padview"];
    NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:@"padview" action:NULL keyEquivalent:@""];
    [menu addItemWithTitle:@"Quit padview" action:@selector(terminate:) keyEquivalent:@"q"];
    [item setSubmenu:menu];
    [bar addItem:item];
    [NSApp setMainMenu:bar];
    if ([NSApp respondsToSelector:@selector(setAppleMenu:)]) [NSApp performSelector:@selector(setAppleMenu:) withObject:menu];
  }
  [NSApp setDelegate:[[PVApp alloc] init]];
  [NSApp run];
  [pool release];
  return finish();
}
