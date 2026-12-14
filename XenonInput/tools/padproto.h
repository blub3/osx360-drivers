/*
 * padproto.h: the wireless pad protocol of the console's receiver (045e:02aa), as plain C without IOKit, so that it is
 * tested on any host (padproto-test.c). Our own code under the repository's licence; the byte values are facts from
 * the public sources named in docs/input-controller-study.md section 3 (decision D3: GPL drivers as references only).
 *
 * A packet from a pad slot's interrupt-in pipe is one of:
 *   presence  08 80 (a pad joined the slot) or 08 00 (it left); byte 0 has bit 0x08, byte 1 bit 0x80 = present
 *   report    byte 1 = 0x01: the pad's report from byte 4 on (buttons, triggers, sticks)
 *   info      byte 1 = 0x0F: the pad's information when it joins; it carries bytes that differ per pad, so it is
 *             never printed raw (no serial numbers in a record)
 *   status    byte 1 = 0x00: battery and power states
 *   other     anything else
 */
#ifndef PADPROTO_H
#define PADPROTO_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum pad_kind { PAD_SHORT, PAD_JOIN, PAD_LEAVE, PAD_REPORT, PAD_INFO, PAD_STATUS, PAD_OTHER };

static const char *pad_kind_name(int k) {
  switch (k) {
    case PAD_SHORT: return "short";
    case PAD_JOIN: return "join";
    case PAD_LEAVE: return "leave";
    case PAD_REPORT: return "report";
    case PAD_INFO: return "info";
    case PAD_STATUS: return "status";
    default: return "other";
  }
}

/* The 15 named buttons, as the 16-bit value (byte 2 << 8) | byte 3 of the report (study section 3). */
static const struct { uint16_t bit; const char *name; } pad_buttons[15] = {
    {0x0100, "up"}, {0x0200, "down"}, {0x0400, "left"}, {0x0800, "right"}, {0x1000, "start"},
    {0x2000, "back"}, {0x4000, "lstick"}, {0x8000, "rstick"}, {0x0001, "lb"}, {0x0002, "rb"},
    {0x0004, "xbox"}, {0x0010, "a"}, {0x0020, "b"}, {0x0040, "x"}, {0x0080, "y"}};
#define PAD_ALL_BUTTONS 0xFFF7u /* the 15 bits above */

struct pad_state {
  uint16_t buttons;
  uint8_t lt, rt;
  int16_t lx, ly, rx, ry;
};

/* What a slot saw over a run: for the criteria. */
struct pad_seen {
  unsigned joins, leaves, reports, infos, statuses, others, shorts;
  uint16_t buttons;          /* every button bit seen set */
  uint8_t lt_max, rt_max;
  int16_t min[4], max[4];    /* lx, ly, rx, ry */
};

static int16_t pad_le16(const uint8_t *p) { return (int16_t)(uint16_t)(p[0] | (p[1] << 8)); }

static int pad_classify(const uint8_t *p, unsigned n) {
  if (n < 2) return PAD_SHORT;
  if (p[0] & 0x08) return (p[1] & 0x80) ? PAD_JOIN : PAD_LEAVE;
  if (p[1] == 0x01) return n >= 4 + 14 ? PAD_REPORT : PAD_SHORT;
  if (p[1] == 0x0F) return PAD_INFO;
  if (p[1] == 0x00) return PAD_STATUS;
  return PAD_OTHER;
}

/* r: the report, from the packet's byte 4 on (at least 14 bytes). */
static void pad_decode(const uint8_t *r, struct pad_state *s) {
  s->buttons = (uint16_t)((r[2] << 8) | r[3]);
  s->lt = r[4];
  s->rt = r[5];
  s->lx = pad_le16(r + 6);
  s->ly = pad_le16(r + 8);
  s->rx = pad_le16(r + 10);
  s->ry = pad_le16(r + 12);
}

static void pad_seen_init(struct pad_seen *z) {
  int i;
  memset(z, 0, sizeof *z);
  for (i = 0; i < 4; i++) { z->min[i] = 32767; z->max[i] = -32768; }
}

static void pad_seen_add(struct pad_seen *z, const struct pad_state *s) {
  const int16_t a[4] = {s->lx, s->ly, s->rx, s->ry};
  int i;
  z->buttons |= s->buttons;
  if (s->lt > z->lt_max) z->lt_max = s->lt;
  if (s->rt > z->rt_max) z->rt_max = s->rt;
  for (i = 0; i < 4; i++) {
    if (a[i] < z->min[i]) z->min[i] = a[i];
    if (a[i] > z->max[i]) z->max[i] = a[i];
  }
}

/* Whether a new state is worth a line: a button or a trigger changed, or a stick moved by more than `step`. */
static int pad_changed(const struct pad_state *o, const struct pad_state *s, int step) {
  if (o->buttons != s->buttons || o->lt != s->lt || o->rt != s->rt) return 1;
  return abs((int)o->lx - s->lx) > step || abs((int)o->ly - s->ly) > step || abs((int)o->rx - s->rx) > step ||
         abs((int)o->ry - s->ry) > step;
}

/* Writes the names of the buttons set in `b` into `out` (space-separated, "-" for none). */
static void pad_button_names(uint16_t b, char *out, unsigned size) {
  unsigned i, used = 0;
  out[0] = '\0';
  for (i = 0; i < 15; i++) {
    if (b & pad_buttons[i].bit) {
      unsigned l = (unsigned)strlen(pad_buttons[i].name);
      if (used + l + 2 > size) break;
      if (used) out[used++] = ' ';
      memcpy(out + used, pad_buttons[i].name, l);
      used += l;
      out[used] = '\0';
    }
  }
  if (!used && size > 1) { out[0] = '-'; out[1] = '\0'; }
}

/* The 12-byte LED command for slot 0 to 3: "that quadrant flashes, then stays on" (LED value 2 + slot). */
static unsigned pad_led_command(unsigned slot, uint8_t out[12]) {
  memset(out, 0, 12);
  out[2] = 0x08;
  out[3] = (uint8_t)(0x40 + 2 + (slot & 3));
  return 12;
}

#endif
