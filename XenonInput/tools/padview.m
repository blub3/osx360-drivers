/*
 * padview: shows a pad of the console's receiver 045e:02aa in a window on Mac OS X 10.4 (the input thread, 2026-12-14,
 * from the owner's wish of 21:50). The 15 buttons light while pressed, the two sticks are moving dots (with the box
 * of every place they reached), the two triggers are bars (with their highest value), the ring shows the slots that
 * have a pad, and the bottom lines show the values, the buttons seen at least once and the status packets.
 * Above the pad (P2 of docs/input-padview-plan.md): a box per slot (present or not, "no join seen" when a report came
 * first, the time since its last packet, its reports per second, its quadrant), with Identify (the slot's LED
 * command) and Rumble (0.5 s at a low strength, then off). A click on a box holds that slot in the picture.
 * Above the strip (P3): the mapping (padmap.c; padmap.txt beside padview.app, written from the built-in quake3 profile
 * when missing, or --map FILE) with its labels beside each control, and "Send": off at each start; on, the shown pad's
 * changes are posted as keys and mouse to the front app; a leave, another slot, Send off and quit release every key.
 * --dry-send logs the events and posts nothing; a replay never posts (--send-on turns Send on in a replay).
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
 *   padview --replay FILE --snap T:OUT.png [--snap T:OUT.png ...] [--click T:X,Y ...] [--key T:NAME ...] [--log F]
 *                                    no window: PNG pictures at replay times; --click: a click at replay time T (the
 *                                    picture's coordinates, origin bottom left), to test the slot strip; --key: a key
 *                                    press at T (padmap's key names), to test the editor (P4)
 * The editor (P4): a click on a control's label (the blue text, or its place when unset) waits for a key: the next key
 * pressed becomes the control's key in the profile shown, Delete sets none, a right click mouse 2, a middle click
 * mouse 3, an Option click mouse 1; a click on the label again or elsewhere in the picture cancels. Each edit is saved
 * to padmap.txt at once (written to padmap.txt.new, then renamed; comments are not kept).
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
 *     -o padview padview.m padusb.c padmap.c
 */
#import <Cocoa/Cocoa.h>
#include <ApplicationServices/ApplicationServices.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <sys/time.h>
#include "padproto.h"
#include "padusb.h"
#include "padmap.h"

#define STICK_STEP 2048 /* as padread: a report line only when a stick moved more than this */
#define W 640
#define H 548     /* the send row (28) and the slot strip (80) above the pad picture (440) */
#define STRIP_Y (PIC_H + 28)
#define PIC_H 440
#define MAX_SECONDS 1800

struct slotview {
  int present, ever;
  double join_t, leave_t;
  struct pad_state st, logged;
  int have_logged;
  struct pad_seen seen;
  uint8_t status4[4], other4[4];
  int have_status, have_other;
  double last_t;            /* the last packet of any kind, -1 none */
  double rtimes[64];        /* the last 64 report times, for the rate */
  int rhead, rcount, no_join;
  int rumbling;             /* a rumble "on" sent; off at rumble_off */
  double rumble_off, flash_until;
  int ident;                /* 1: the ring rotates (Identify), until ident_end; then the quadrant again */
  double guide_until;       /* the pad's Xbox button was pressed: its box lights until then */
  double ident_end, back_until;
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
struct click { double t, x, y; int vk; };   /* vk >= 0: a key press (--key), else a click */
static struct click clicks[16];
static int nclicks, pinned = -1; /* pinned: the slot clicked, shown whatever sends; -1 the last that sent */

/* ---- the mapping (P3): padmap.c turns the shown pad into keys and mouse; Send is off at each start ---- */
static struct pm_map pmap;
static struct pm_run prun;
static int pm_ok, pm_cur, send_on, dry_send, send_slot = -1, send_moves, send_keys, send_btns, mbtn[4];
static const char *map_path;
static char pm_msg[160], send_last[64];
static double send_t;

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
  v->last_t = t;
  switch (pad_classify(p, n)) {
    case PAD_JOIN:
      v->seen.joins++;
      v->present = v->ever = 1;
      v->join_t = t;
      memset(&v->st, 0, sizeof v->st);
      v->have_logged = 0;
      if (pinned < 0) shown = slot;
      fprintf(lg, "%8.3f slot %d join (08 %02x)\n", t, slot, p[1]);
      if (live) padusb_led(slot);
      break;
    case PAD_LEAVE:
      v->seen.leaves++;
      v->present = 0;
      v->leave_t = t;
      memset(&v->st, 0, sizeof v->st);
      for (i = 0; i < 4; i++) /* show a pad that is still there */
        if (sv[i].present && pinned < 0) { shown = (int)i; break; }
      fprintf(lg, "%8.3f slot %d leave (08 %02x)\n", t, slot, p[1]);
      break;
    case PAD_REPORT: {
      char names[128];
      uint16_t before = v->st.buttons;
      v->seen.reports++;
      pad_decode(p + 4, &v->st);
      if ((v->st.buttons & 0x0004) && !(before & 0x0004)) { /* the Xbox button: the pad's box lights (which pad is which) */
        v->guide_until = t + 1.5;
        fprintf(lg, "%8.3f slot %d Xbox button: its box lights\n", t, slot);
      }
      pad_seen_add(&v->seen, &v->st);
      if (!v->present) { v->present = v->ever = 1; v->join_t = t; v->no_join = v->seen.joins == 0; }
      v->rtimes[v->rhead] = t;
      v->rhead = (v->rhead + 1) % 64;
      if (v->rcount < 64) v->rcount++;
      if (pinned < 0) shown = slot;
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

/* ---- Send (P3) ---- */

static void post_mouse(int dx, int dy) {
  NSPoint m = [NSEvent mouseLocation];          /* Cocoa: origin bottom left of the main screen */
  NSRect f = [[NSScreen mainScreen] frame];
  CGPoint q;
  CGError e;
  q.x = m.x + dx;
  q.y = f.size.height - m.y + dy;               /* Quartz: origin top left */
  if (q.x < 0) q.x = 0;
  if (q.x > f.size.width - 1) q.x = f.size.width - 1;
  if (q.y < 0) q.y = 0;
  if (q.y > f.size.height - 1) q.y = f.size.height - 1;
  e = CGPostMouseEvent(q, 1, 3, mbtn[1], mbtn[2], mbtn[3]);
  if (e) fprintf(lg, "%8.3f send: CGPostMouseEvent error %d\n", pkt_now(), (int)e);
}

static void send_emit(void *ctx, int type, int code, int a, int b) {
  double t = pkt_now();
  (void)ctx;
  if (type == PM_EV_KEY) {
    if (a) send_keys++;
    snprintf(send_last, sizeof send_last, "key %d %s", code, a ? "down" : "up");
  } else if (type == PM_EV_BUTTON) {
    if (a) send_btns++;
    snprintf(send_last, sizeof send_last, "mouse button %d %s", code, a ? "down" : "up");
  }
  if (type != PM_EV_MOVE) fprintf(lg, "%8.3f send: %s\n", t, send_last);
  else if (++send_moves <= 40)
    fprintf(lg, "%8.3f send: move %d %d%s\n", t, a, b, send_moves == 40 ? " (later moves are counted, not logged)" : "");
  if (dry_send) return;
  if (type == PM_EV_KEY) {
    CGError e = CGPostKeyboardEvent((CGCharCode)b, (CGKeyCode)code, a != 0);
    if (e) fprintf(lg, "%8.3f send: CGPostKeyboardEvent error %d\n", t, (int)e);
  } else if (type == PM_EV_BUTTON) {
    if (code >= 1 && code <= 3) mbtn[code] = a != 0;
    post_mouse(0, 0);
  } else post_mouse(a, b);
}

static void send_release(const char *why) {
  if (send_slot >= 0) {
    fprintf(lg, "%8.3f send: release (%s)\n", pkt_now(), why);
    pm_release(&prun, send_emit, NULL);
  }
  send_slot = -1;
}

/* Once per tick: the shown pad's changes as keys and mouse. A leave, another slot or Send off release first. */
static void send_tick(void) {
  if (!send_on || !pm_ok) return;
  if (shown < 0 || shown > 3 || !sv[shown].present) {
    send_release("the pad left");
    return;
  }
  if (send_slot != shown) {
    send_release("another slot");
    send_slot = shown;
  }
  pm_step(&prun, &pmap.prof[pm_cur], &sv[shown].st, send_emit, NULL);
}

static void send_set(int on) {
  if (!on) send_release("Send off");
  send_on = on && pm_ok;
  fprintf(lg, "%8.3f send: %s, profile %s%s\n", pkt_now(), send_on ? "on" : "off", pm_ok ? pmap.prof[pm_cur].name : "none",
          dry_send ? " (dry: logged, nothing posted)" : "");
}

static void profile_next(void) {
  if (!pm_ok || pmap.n < 2) return;
  send_release("profile change");
  pm_cur = (pm_cur + 1) % pmap.n;
  fprintf(lg, "%8.3f send: profile %s\n", pkt_now(), pmap.prof[pm_cur].name);
}

static void rumble_check(double t);
/* In a --snap replay: the ticks Send would have had, at 30 a second, up to t. */
static void send_until(double t) {
  while (send_t + 1.0 / 30 <= t) {
    send_t += 1.0 / 30;
    feed_until(send_t, 1);
    replay_clock = send_t;
    rumble_check(send_t);
    send_tick();
  }
}

/* The mapping file: map_path (padmap.txt beside padview.app), written from the built-in profile when missing. */
static void map_load(void) {
  char err[128];
  char *text = NULL;
  const char *src = "the built-in profile";
  if (map_path) {
    FILE *f = fopen(map_path, "r");
    if (f) {
      size_t n;
      text = calloc(1, 65537);
      n = text ? fread(text, 1, 65536, f) : 0;
      if (text) text[n] = '\0';
      fclose(f);
      src = "padmap.txt";
    } else if ((f = fopen(map_path, "w"))) {
      fputs(pm_quake3_text, f);
      fclose(f);
      fprintf(lg, "padmap: padmap.txt was not there: the built-in profile written to it\n");
    } else fprintf(lg, "padmap: padmap.txt cannot be written: the built-in profile is used\n");
  }
  if (pm_parse(text ? text : pm_quake3_text, &pmap, err, sizeof err) == 0) {
    int i;
    pm_ok = 1;
    snprintf(pm_msg, sizeof pm_msg, "map: %s (%s, %d profile%s)", pmap.prof[0].name, src, pmap.n, pmap.n == 1 ? "" : "s");
    fprintf(lg, "padmap: %s; profiles", src);
    for (i = 0; i < pmap.n; i++) fprintf(lg, " %s", pmap.prof[i].name);
    fprintf(lg, "\n");
  } else {
    pm_ok = 0;
    snprintf(pm_msg, sizeof pm_msg, "map: %s: %s (Send stays off)", src, err);
    fprintf(lg, "padmap: %s: %s; Send stays off\n", src, err);
  }
  free(text);
}

/* A pad that is already linked shows at once: the presence inquiry on every slot (at the start and by "Rescan"). */
static void rescan(const char *why) {
  int i;
  fprintf(lg, "%8.3f presence inquiry on %d slots (%s)\n", pkt_now(), live && open_rc == 0 ? padusb_slots() : 0, why);
  if (!(live && open_rc == 0)) { fprintf(lg, "%8.3f rescan (no device: nothing sent)\n", pkt_now()); return; }
  for (i = 0; i < padusb_slots() && i < 4; i++) padusb_presence(i);
}

/* ---- the slot strip (P2): four boxes, each with Identify and Rumble ---- */

static void strip_rects(int i, CGRect *box, CGRect *ident, CGRect *rumble) {
  double x = 12 + i * 156, y = STRIP_Y + 6;
  *box = CGRectMake(x, y, 148, 70);
  *ident = CGRectMake(x + 6, y + 5, 64, 17);
  *rumble = CGRectMake(x + 78, y + 5, 64, 17);
}

static double rate(const struct slotview *v, double t) {
  int k, n = 0;
  for (k = 0; k < v->rcount; k++)
    if (v->rtimes[k] > t - 2 && v->rtimes[k] <= t) n++;
  return n / 2.0;
}

static void small_button(CGContextRef c, CGRect r, int on, int enabled, const char *label) {
  path_rrect(c, r.origin.x, r.origin.y, r.origin.x + r.size.width, r.origin.y + r.size.height, 6);
  if (on) CGContextSetRGBFillColor(c, C_ON.r, C_ON.g, C_ON.b, 1);
  else CGContextSetRGBFillColor(c, 0.22, 0.22, 0.26, 1);
  CGContextSetRGBStrokeColor(c, enabled ? 0.7 : 0.35, enabled ? 0.7 : 0.35, enabled ? 0.75 : 0.38, 1);
  CGContextSetLineWidth(c, 1);
  CGContextDrawPath(c, kCGPathFillStroke);
  text(c, r.origin.x + r.size.width / 2, r.origin.y + 5, 10, 0, on ? 0.08 : (enabled ? 0.9 : 0.45),
       on ? 0.08 : (enabled ? 0.9 : 0.45), on ? 0.08 : (enabled ? 0.9 : 0.48), label);
}

static void draw_strip(CGContextRef c, double w, double h) {
  int i;
  double t = pkt_now();
  CGContextSetRGBFillColor(c, 0.08, 0.08, 0.1, 1);
  CGContextFillRect(c, CGRectMake(0, PIC_H, w, h - PIC_H));
  for (i = 0; i < 4; i++) {
    const struct slotview *v = &sv[i];
    CGRect box, id, ru;
    char line[96];
    int enabled = live && open_rc == 0 && i < padusb_slots();
    static const double qa[4] = {90, 0, 180, 270}; /* the ring's quadrants: 1 top left, 2 top right, 3 and 4 below */
    double qa0 = qa[i];
    strip_rects(i, &box, &id, &ru);
    path_rrect(c, box.origin.x, box.origin.y, box.origin.x + box.size.width, box.origin.y + box.size.height, 8);
    if (t < v->guide_until) CGContextSetRGBFillColor(c, 0.16, 0.3, 0.55, 1);
    else if (t < v->flash_until) CGContextSetRGBFillColor(c, 0.2, 0.32, 0.2, 1);
    else CGContextSetRGBFillColor(c, 0.13, 0.13, 0.16, 1);
    if (i == shown) CGContextSetRGBStrokeColor(c, 0.35, 0.6, 0.9, 1);
    else CGContextSetRGBStrokeColor(c, 0.3, 0.3, 0.34, 1);
    CGContextSetLineWidth(c, i == shown ? 2.5 : 1);
    CGContextDrawPath(c, kCGPathFillStroke);
    /* the slot's quadrant of the ring, small, top right */
    CGContextBeginPath(c);
    CGContextAddArc(c, box.origin.x + box.size.width - 18, box.origin.y + box.size.height - 17, 8, (qa0 + 8) * M_PI / 180,
                    (qa0 + 82) * M_PI / 180, 0);
    if (v->present) CGContextSetRGBStrokeColor(c, C_ON.r, C_ON.g, C_ON.b, 1);
    else CGContextSetRGBStrokeColor(c, 0.35, 0.35, 0.4, 1);
    CGContextSetLineWidth(c, 4);
    CGContextStrokePath(c);
    snprintf(line, sizeof line, "slot %d (light %d)%s", i, i + 1, i == pinned ? ", held" : "");
    text(c, box.origin.x + 8, box.origin.y + 54, 11, -1, C_LIT.r, C_LIT.g, C_LIT.b, line);
    if (v->present) snprintf(line, sizeof line, "a pad%s", v->no_join ? " (no join seen)" : "");
    else snprintf(line, sizeof line, v->ever ? "the pad left" : "no pad");
    text(c, box.origin.x + 8, box.origin.y + 40, 10, -1, v->present ? C_ON.r : C_DIM.r, v->present ? C_ON.g : C_DIM.g,
         v->present ? C_ON.b : C_DIM.b, line);
    if (t < v->guide_until) snprintf(line, sizeof line, "Xbox button: this pad");
    else if (v->ident) snprintf(line, sizeof line, "ring: rotating, %.1f s more", v->ident_end - t);
    else if (t < v->back_until) snprintf(line, sizeof line, "ring: light %d again", i + 1);
    else if (v->last_t >= 0) snprintf(line, sizeof line, "last %.1f s ago, %.0f reports/s", t - v->last_t, rate(v, t));
    else snprintf(line, sizeof line, "nothing received");
    if (v->ident || t < v->back_until || t < v->guide_until) text(c, box.origin.x + 8, box.origin.y + 27, 10, -1, 1, 1, 1, line);
    else text(c, box.origin.x + 8, box.origin.y + 27, 9, -1, C_DIM.r, C_DIM.g, C_DIM.b, line);
    small_button(c, id, t < v->flash_until, enabled, "Identify");
    small_button(c, ru, v->rumbling, enabled, "Rumble");
  }
  /* the send row: the switch, the profile (a click: the next one), the last key or button sent */
  {
    char line[200];
    small_button(c, CGRectMake(12, PIC_H + 5, 84, 18), send_on, pm_ok, send_on ? "Send: on" : "Send: off");
    if (pm_ok)
      snprintf(line, sizeof line, "map: %s (%d of %d)%s", pmap.prof[pm_cur].name, pm_cur + 1, pmap.n, pmap.n > 1 ? ", click: next" : "");
    else snprintf(line, sizeof line, "%s", pm_msg);
    text(c, 108, PIC_H + 10, 10, -1, pm_ok ? C_LIT.r : 1, pm_ok ? C_LIT.g : 0.5, pm_ok ? C_LIT.b : 0.4, line);
    if (send_on) {
      snprintf(line, sizeof line, "%s%s", dry_send ? "dry, " : "", send_last[0] ? send_last : "nothing sent yet");
      text(c, w - 104, PIC_H + 10, 10, 1, C_DIM.r, C_DIM.g, C_DIM.b, line);
    }
    small_button(c, CGRectMake(w - 92, PIC_H + 5, 80, 18), 0, live && open_rc == 0, "Rescan");
  }
}

/* The mapping beside each control (small, blue); the halves of a stick and its clicks carry a word. */
/* Each control's label place (picture coordinates, y up; align -1 left, 0 centre, 1 right). */
static const struct { int ctl; double x, y; int align; const char *pre; } lab[] = {
      {0, 256, 168, -1, ""}, {1, 256, 112, -1, ""}, {2, 194, 140, 1, ""}, {3, 284, 140, -1, ""},
      {4, 360, 216, 0, ""}, {5, 280, 216, 0, ""}, {6, 98, 192, 1, "click: "}, {7, 353, 120, 1, "click: "},
      {8, 150, 302, 0, ""}, {9, 490, 302, 0, ""}, {10, 320, 306, 0, ""},
      {11, 510, 192, -1, ""}, {12, 546, 228, -1, ""}, {13, 434, 228, 1, ""}, {14, 510, 264, -1, ""},
      {PM_LT, 52, 294, 0, ""}, {PM_RT, 588, 294, 0, ""},
      {PM_HALF0 + 0, 98, 228, 1, "left: "}, {PM_HALF0 + 1, 202, 228, -1, "right: "},
      {PM_HALF0 + 2, 150, 162, 0, "down: "}, {PM_HALF0 + 3, 150, 284, 0, "up: "},
      {PM_HALF0 + 4, 353, 158, 1, "left: "}, {PM_HALF0 + 5, 457, 158, -1, "right: "},
      {PM_HALF0 + 6, 457, 120, -1, "down: "}, {PM_HALF0 + 7, 405, 208, 0, "up: "}};
#define NLAB ((int)(sizeof lab / sizeof lab[0]))
static int edit_ctl = -1;   /* P4: the control waiting for a key, or -1 */

/* The control whose label place holds (x, y), or -1. */
static int label_hit(double x, double y) {
  int i;
  for (i = 0; i < NLAB; i++) {
    double x0 = lab[i].align < 0 ? lab[i].x - 2 : lab[i].align > 0 ? lab[i].x - 70 : lab[i].x - 36;
    if (CGRectContainsPoint(CGRectMake(x0, lab[i].y - 3, 72, 13), CGPointMake(x, y))) return lab[i].ctl;
  }
  return -1;
}

static void draw_labels(CGContextRef c) {
  const struct pm_profile *p = &pmap.prof[pm_cur];
  char l[40], t[64];
  int i;
  for (i = 0; i < NLAB; i++)
    if (lab[i].ctl == edit_ctl) {
      snprintf(t, sizeof t, "%spress a key", lab[i].pre);
      text(c, lab[i].x, lab[i].y, 8, lab[i].align, 1.0, 0.85, 0.2, t);
    } else if (pm_label(p, lab[i].ctl, l, sizeof l)[0]) {
      snprintf(t, sizeof t, "%s%s", lab[i].pre, l);
      text(c, lab[i].x, lab[i].y, 8, lab[i].align, 0.45, 0.72, 1.0, t);
    }
  for (i = 0; i < 4; i++) /* an axis on the mouse */
    if (pm_axis_label(p, i, l, sizeof l)[0])
      text(c, i < 2 ? 98 : 457, i < 2 ? (i ? 200 : 210) : (i == 2 ? 140 : 130), 8, i < 2 ? 1 : -1, 0.45, 0.72, 1.0, l);
}

static void draw_pad(CGContextRef c, double w, double h);

/* P4: the map saved after an edit: written to padmap.txt.new, then renamed over padmap.txt. */
static void map_save(const char *what) {
  static char t[16384];
  char tmp[1100];
  FILE *f;
  int ok;
  if (!map_path) { fprintf(lg, "%8.3f edit: %s; not saved (no padmap.txt)\n", pkt_now(), what); return; }
  if (pm_format(&pmap, t, sizeof t)) { fprintf(lg, "%8.3f edit: %s; NOT saved (the text is too long)\n", pkt_now(), what); return; }
  snprintf(tmp, sizeof tmp, "%s.new", map_path);
  f = fopen(tmp, "w");
  ok = f && fputs(t, f) >= 0;
  if (f && fclose(f)) ok = 0;
  if (ok && rename(tmp, map_path)) ok = 0;
  if (ok) fprintf(lg, "%8.3f edit: %s; saved to padmap.txt (%u bytes)\n", pkt_now(), what, (unsigned)strlen(t));
  else fprintf(lg, "%8.3f edit: %s; NOT saved: %s\n", pkt_now(), what, strerror(errno));
}

static void edit_done(int r, const char *how) {
  const struct pm_profile *p = &pmap.prof[pm_cur];
  char l[40], what[160];
  if (r) { fprintf(lg, "%8.3f edit: %s: %s is not in padview's key table; still waiting\n", pkt_now(), pm_control_name(edit_ctl), how); return; }
  pm_label(p, edit_ctl, l, sizeof l);
  snprintf(what, sizeof what, "profile %s: %s = %s", p->name, pm_control_name(edit_ctl), l[0] ? l : "none");
  edit_ctl = -1;
  map_save(what);
  dirty = 1;
}

/* A key pressed while a control waits: its key (Delete: none). */
static void edit_key(int vk) {
  char how[32];
  if (edit_ctl < 0 || !pm_ok) return;
  if (send_on) send_release("edit");
  snprintf(how, sizeof how, "key %d", vk);
  edit_done(vk == 51 ? pm_set_none(&pmap.prof[pm_cur], edit_ctl) : pm_set_key_vk(&pmap.prof[pm_cur], edit_ctl, vk), how);
}

/* A mouse button pressed while a control waits (right 2, middle 3, Option click 1). */
static void edit_button(int b) {
  if (edit_ctl < 0 || !pm_ok) return;
  if (send_on) send_release("edit");
  edit_done(pm_set_button(&pmap.prof[pm_cur], edit_ctl, b), "a mouse button");
}

static void draw_scene(CGContextRef c, double w, double h) {
  draw_pad(c, w, PIC_H);
  draw_strip(c, w, h);
}

/* A click (view coordinates, y up): a box pins its slot (again: unpins); Identify and Rumble act on the slot. */
/* Identify: the ring rotates for 2 s (LED command 10), then the slot's quadrant blinks and stays on (2 + slot): unlike
 * "blink, then on" alone, which looks the same as before on a ring that already shows the quadrant. */
#define IDENT_S 2.0
static void slot_identify(int i) {
  double t = pkt_now();
  if (sv[i].ident) return;
  sv[i].ident = 1;
  sv[i].ident_end = sv[i].flash_until = t + IDENT_S;
  fprintf(lg, "%8.3f slot %d identify: the ring rotates %.0f s (LED command 10), then light %d (command %d)\n", t, i,
          IDENT_S, i + 1, 2 + i);
  if (live && open_rc == 0) padusb_led_cmd(i, 10);
  else fprintf(lg, "%8.3f slot %d identify (no device: nothing sent)\n", t, i);
}

static void slot_rumble(int i) {
  if (sv[i].rumbling) return;
  sv[i].rumbling = 1;
  sv[i].rumble_off = pkt_now() + 0.5;
  if (live && open_rc == 0) padusb_rumble(i, 0x40, 0x40);
  else fprintf(lg, "%8.3f slot %d rumble on (no device: nothing sent)\n", pkt_now(), i);
}

static void rumble_check(double t) {
  int i;
  for (i = 0; i < 4; i++)
    if (sv[i].ident && t >= sv[i].ident_end) {
      sv[i].ident = 0;
      sv[i].back_until = t + 2;
      if (live && open_rc == 0) padusb_led_cmd(i, 2 + i);
      else fprintf(lg, "%8.3f slot %d identify end (no device: nothing sent)\n", t, i);
      dirty = 1;
    }
  for (i = 0; i < 4; i++)
    if (sv[i].rumbling && t >= sv[i].rumble_off) {
      sv[i].rumbling = 0;
      if (live && open_rc == 0) padusb_rumble(i, 0, 0);
      else fprintf(lg, "%8.3f slot %d rumble off (no device: nothing sent)\n", t, i);
      dirty = 1;
    }
}

static void handle_click(double x, double y) {
  int i;
  CGPoint p = CGPointMake(x, y);
  if (CGRectContainsPoint(CGRectMake(12, PIC_H + 5, 84, 18), p)) {
    fprintf(lg, "%8.3f click: Send\n", pkt_now());
    send_set(!send_on);
    dirty = 1;
    return;
  }
  if (CGRectContainsPoint(CGRectMake(W - 92, PIC_H + 5, 80, 18), p)) {
    fprintf(lg, "%8.3f click: Rescan\n", pkt_now());
    rescan("Rescan");
    dirty = 1;
    return;
  }
  if (CGRectContainsPoint(CGRectMake(104, PIC_H + 3, 300, 22), p)) {
    fprintf(lg, "%8.3f click: the profile\n", pkt_now());
    profile_next();
    dirty = 1;
    return;
  }
  for (i = 0; i < 4; i++) {
    CGRect box, id, ru;
    strip_rects(i, &box, &id, &ru);
    if (CGRectContainsPoint(id, p)) { fprintf(lg, "%8.3f click: slot %d Identify\n", pkt_now(), i); slot_identify(i); break; }
    if (CGRectContainsPoint(ru, p)) { fprintf(lg, "%8.3f click: slot %d Rumble\n", pkt_now(), i); slot_rumble(i); break; }
    if (CGRectContainsPoint(box, p)) {
      pinned = pinned == i ? -1 : i;
      if (pinned >= 0) shown = i;
      fprintf(lg, "%8.3f click: slot %d %s\n", pkt_now(), i, pinned >= 0 ? "held in the picture" : "let go");
      break;
    }
  }
  if (i == 4 && y < PIC_H && pm_ok) { /* the picture: the editor (P4) */
    int ctl = label_hit(x, y);
    if (edit_ctl >= 0 && (ctl < 0 || ctl == edit_ctl)) {
      fprintf(lg, "%8.3f edit: %s cancelled (a click)\n", pkt_now(), pm_control_name(edit_ctl));
      edit_ctl = -1;
    } else if (ctl >= 0) {
      edit_ctl = ctl;
      fprintf(lg, "%8.3f edit: %s in profile %s waits for a key (Delete: none; a click on it again: cancel)\n", pkt_now(),
              pm_control_name(ctl), pmap.prof[pm_cur].name);
    }
  }
  dirty = 1;
}

static void draw_pad(CGContextRef c, double w, double h) {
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
  if (pm_ok) draw_labels(c);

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
  send_release("quit");
  fprintf(lg, "send summary: %s; key downs %d, button downs %d, moves %d\n",
          dry_send ? "dry (nothing posted)" : "posted", send_keys, send_btns, send_moves);
  if (live && open_rc == 0) {
    int r = 0;
    for (i = 0; i < 4; i++)
      if (sv[i].rumbling) { sv[i].rumbling = 0; padusb_rumble(i, 0, 0); r = 1; }
    for (i = 0; i < 4; i++) /* a ring still rotating: its quadrant again */
      if (sv[i].ident) { sv[i].ident = 0; padusb_led_cmd(i, 2 + i); r = 1; }
    if (r) CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.2, false); /* the "off" written before the put-back */
    putback_rc = padusb_close();
  }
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
    int k;
    for (k = 0; k < nclicks; k++)
      if (clicks[k].t >= 0 && clicks[k].t <= snaps[i].t) {
        send_until(clicks[k].t);
        feed_until(clicks[k].t, 1);
        replay_clock = clicks[k].t;
        rumble_check(clicks[k].t);
        if (clicks[k].vk >= 0) edit_key(clicks[k].vk);
        else handle_click(clicks[k].x, clicks[k].y);
        clicks[k].t = -1;
      }
    send_until(snaps[i].t);
    feed_until(snaps[i].t, 1);
    replay_clock = snaps[i].t;
    rumble_check(snaps[i].t);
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
- (BOOL)acceptsFirstMouse:(NSEvent *)e { (void)e; return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (void)mouseDown:(NSEvent *)e {
  NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil];
  if (edit_ctl >= 0 && ([e modifierFlags] & NSAlternateKeyMask)) edit_button(1);
  else handle_click(p.x, p.y);
  [self setNeedsDisplay:YES];
}
- (void)rightMouseDown:(NSEvent *)e {
  if (edit_ctl >= 0) { edit_button(2); [self setNeedsDisplay:YES]; } else [super rightMouseDown:e];
}
- (void)otherMouseDown:(NSEvent *)e {
  if (edit_ctl >= 0) { edit_button(3); [self setNeedsDisplay:YES]; } else [super otherMouseDown:e];
}
- (void)keyDown:(NSEvent *)e {
  if (edit_ctl >= 0) { edit_key([e keyCode]); [self setNeedsDisplay:YES]; } else [super keyDown:e];
}
- (void)flagsChanged:(NSEvent *)e { /* shift, control, option, command: a key too, when pressed */
  if (edit_ctl >= 0 && ([e modifierFlags] & (NSShiftKeyMask | NSControlKeyMask | NSAlternateKeyMask | NSCommandKeyMask))) {
    edit_key([e keyCode]);
    [self setNeedsDisplay:YES];
  } else [super flagsChanged:e];
}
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
  [win makeFirstResponder:view];
  [NSApp activateIgnoringOtherApps:YES];
  [view display];
  gettimeofday(&t0, NULL);
  if (live) {
    open_rc = padusb_open(lg, on_packet, NULL);
    fprintf(lg, "padview: padusb_open %d\n", open_rc);
    if (open_rc == 0) rescan("the start");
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
  rumble_check(pkt_now());
  send_tick();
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
                  "               [--map FILE] [--dry-send] [--send-on (a replay only)]\n"
                  "       padview --replay FILE --snap T:OUT.png [--snap T:OUT.png ...] [--click T:X,Y ...] [--key T:NAME ...]\n"
                  "               [--log FILE]\n");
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
    } else if (strcmp(a, "--click") == 0 && v && nclicks < 16 &&
               sscanf(v, "%lf:%lf,%lf", &clicks[nclicks].t, &clicks[nclicks].x, &clicks[nclicks].y) == 3) {
      clicks[nclicks++].vk = -1;
      i++;
    } else if (strcmp(a, "--key") == 0 && v && nclicks < 16 && strchr(v, ':') && pm_key_vk(strchr(v, ':') + 1) >= 0) {
      clicks[nclicks].t = atof(v);
      clicks[nclicks].x = clicks[nclicks].y = 0;
      clicks[nclicks++].vk = pm_key_vk(strchr(v, ':') + 1);
      i++;
    } else if (strcmp(a, "--map") == 0 && v) {
      map_path = v;
      i++;
    } else if (strcmp(a, "--dry-send") == 0) {
      dry_send = 1;
    } else if (strcmp(a, "--send-on") == 0) {
      send_on = 1;                              /* a replay only (checked below) */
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
  if (send_on && !replay_path) return usage(); /* live, Send starts off: the owner's click turns it on */
  if (replay_path) dry_send = 1;               /* a replay never posts */
  for (i = 0; i < 4; i++) { pad_seen_init(&sv[i].seen); sv[i].last_t = -1; }
  lg = stdout;
  if (log_path && !(lg = fopen(log_path, "w"))) { fprintf(stderr, "padview: cannot write %s\n", log_path); return 66; }
  setvbuf(lg, NULL, _IOLBF, 0);
  live = replay_path == NULL;
  fprintf(lg, "padview: %s, %.0f s at most; %s\n", live ? "the receiver 045e:02aa" : "a replay", seconds,
          live ? "never a reset, nothing to the system controller" : "no device touched");
  if (!map_path && [[[NSBundle mainBundle] bundlePath] hasSuffix:@".app"]) {
    NSString *d = [[[NSBundle mainBundle] bundlePath] stringByDeletingLastPathComponent];
    map_path = strdup([[d stringByAppendingPathComponent:@"padmap.txt"] fileSystemRepresentation]);
  }
  map_load();
  if (send_on) { /* before the clock starts: time 0 */
    send_on = pm_ok;
    fprintf(lg, "%8.3f send: %s, profile %s (a replay: logged, nothing posted)\n", 0.0, send_on ? "on" : "off",
            pm_ok ? pmap.prof[pm_cur].name : "none");
  }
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
