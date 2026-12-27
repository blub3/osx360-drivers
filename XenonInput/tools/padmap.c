/* padmap.c: the mapping file's parser, the built-in Quake 3 profile and the key and mouse events (padmap.h). */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "padproto.h"
#include "padmap.h"

/* Mac virtual key codes (ANSI layout) and the character each types; 0 for keys that type none. */
static const struct { const char *name; int vk, ch; } keys[] = {
    {"a", 0, 'a'}, {"s", 1, 's'}, {"d", 2, 'd'}, {"f", 3, 'f'}, {"h", 4, 'h'}, {"g", 5, 'g'}, {"z", 6, 'z'},
    {"x", 7, 'x'}, {"c", 8, 'c'}, {"v", 9, 'v'}, {"b", 11, 'b'}, {"q", 12, 'q'}, {"w", 13, 'w'}, {"e", 14, 'e'},
    {"r", 15, 'r'}, {"y", 16, 'y'}, {"t", 17, 't'}, {"1", 18, '1'}, {"2", 19, '2'}, {"3", 20, '3'}, {"4", 21, '4'},
    {"6", 22, '6'}, {"5", 23, '5'}, {"equal", 24, '='}, {"9", 25, '9'}, {"7", 26, '7'}, {"minus", 27, '-'},
    {"8", 28, '8'}, {"0", 29, '0'}, {"rightbracket", 30, ']'}, {"o", 31, 'o'}, {"u", 32, 'u'},
    {"leftbracket", 33, '['}, {"i", 34, 'i'}, {"p", 35, 'p'}, {"return", 36, 13}, {"l", 37, 'l'}, {"j", 38, 'j'},
    {"quote", 39, '\''}, {"k", 40, 'k'}, {"semicolon", 41, ';'}, {"backslash", 42, '\\'}, {"comma", 43, ','},
    {"slash", 44, '/'}, {"n", 45, 'n'}, {"m", 46, 'm'}, {"period", 47, '.'}, {"tab", 48, 9}, {"space", 49, ' '},
    {"grave", 50, '`'}, {"delete", 51, 8}, {"escape", 53, 27}, {"command", 55, 0}, {"shift", 56, 0},
    {"capslock", 57, 0}, {"option", 58, 0}, {"control", 59, 0}, {"f1", 122, 0}, {"f2", 120, 0}, {"f3", 99, 0},
    {"f4", 118, 0}, {"home", 115, 0}, {"pageup", 116, 0}, {"forwarddelete", 117, 0}, {"end", 119, 0},
    {"pagedown", 121, 0}, {"leftarrow", 123, 0}, {"rightarrow", 124, 0}, {"downarrow", 125, 0}, {"uparrow", 126, 0}};
#define NKEYS ((int)(sizeof keys / sizeof keys[0]))

static const char *halves[8] = {"lx-", "lx+", "ly-", "ly+", "rx-", "rx+", "ry-", "ry+"};
static const char *axes[4] = {"lx", "ly", "rx", "ry"};

/* The built-in profile, by the binds in the Xbox's q3config.cfg (Quake3.app 1.32c; its bind lines read on 2026-12-14
 * 23:07, the copy in ~/Library and the one in /Applications/Quake 3/baseq3 the same): w a s d +forward +moveleft +back
 * +moveright, space +moveup (jump), c +movedown (crouch), mouse1 and ctrl +attack, mouse2 +strafe (so no trigger on it),
 * mouse3 +zoom, enter +button2 (use an item), tab +scores, escape togglemenu, [ and ] weapprev/weapnext, shift
 * +speed, 1 to 9 the weapons; the arrows left and right +left/+right (turn), PGDN +lookup, DEL +lookdown, END
 * centerview. The second profile turns and looks with those keys, in case the game takes no posted mouse moves
 * [unknown until a row]: on Mac keyboards PGDN is page down and DEL the forward delete [assumed]. */
const char pm_quake3_text[] =
    "# padview's mapping file: see padmap.h for the statements. Edit it, then restart padview.\n"
    "[profile quake3]\n"
    "deadzone 8000\n"
    "threshold 64\n"
    "ly+ key w\n"
    "ly- key s\n"
    "lx- key a\n"
    "lx+ key d\n"
    "rx mouse dx 14\n"
    "ry mouse dy -10\n"
    "rt mouse button1\n"
    "lt mouse button3\n"
    "a key space\n"
    "b key c\n"
    "x key return\n"
    "y key tab\n"
    "lb key leftbracket\n"
    "rb key rightbracket\n"
    "lstick key shift\n"
    "rstick none\n"
    "start key escape\n"
    "back key tab\n"
    "up key 1\n"
    "right key 2\n"
    "down key 3\n"
    "left key 4\n"
    "xbox none\n"
    "\n"
    "[profile quake3-keys]\n"
    "deadzone 8000\n"
    "threshold 64\n"
    "ly+ key w\n"
    "ly- key s\n"
    "lx- key a\n"
    "lx+ key d\n"
    "rx- key leftarrow\n"
    "rx+ key rightarrow\n"
    "ry+ key pagedown\n"
    "ry- key forwarddelete\n"
    "rstick key end\n"
    "rt mouse button1\n"
    "lt mouse button3\n"
    "a key space\n"
    "b key c\n"
    "x key return\n"
    "y key tab\n"
    "lb key leftbracket\n"
    "rb key rightbracket\n"
    "lstick key shift\n"
    "start key escape\n"
    "back key tab\n"
    "up key 1\n"
    "right key 2\n"
    "down key 3\n"
    "left key 4\n"
    "xbox none\n";

int pm_control(const char *name) {
  int i;
  for (i = 0; i < 15; i++)
    if (strcmp(name, pad_buttons[i].name) == 0) return i;
  if (strcmp(name, "lt") == 0) return PM_LT;
  if (strcmp(name, "rt") == 0) return PM_RT;
  for (i = 0; i < 8; i++)
    if (strcmp(name, halves[i]) == 0) return PM_HALF0 + i;
  for (i = 0; i < 4; i++)
    if (strcmp(name, axes[i]) == 0) return 100 + i;
  return -1;
}

const char *pm_control_name(int ctl) {
  if (ctl >= 0 && ctl < 15) return pad_buttons[ctl].name;
  if (ctl == PM_LT) return "lt";
  if (ctl == PM_RT) return "rt";
  if (ctl >= PM_HALF0 && ctl < PM_NDIG) return halves[ctl - PM_HALF0];
  if (ctl >= 100 && ctl < 104) return axes[ctl - 100];
  return "?";
}

static void prof_init(struct pm_profile *p, const char *name) {
  memset(p, 0, sizeof *p);
  snprintf(p->name, sizeof p->name, "%s", name);
  p->deadzone = 8000;
  p->threshold = 64;
}

int pm_parse(const char *text, struct pm_map *m, char *err, unsigned errsize) {
  int line = 0;
  const char *s = text;
  struct pm_profile *p = NULL;
  memset(m, 0, sizeof *m);
  err[0] = '\0';
  while (*s) {
    char buf[160], w[4][40];
    const char *e = strchr(s, '\n');
    size_t len = e ? (size_t)(e - s) : strlen(s);
    int n, ctl, k;
    char *hash;
    line++;
    if (len >= sizeof buf) { snprintf(err, errsize, "line %d: longer than %u", line, (unsigned)sizeof buf - 1); return -1; }
    memcpy(buf, s, len);
    buf[len] = '\0';
    s += len + (e ? 1 : 0);
    if ((hash = strchr(buf, '#'))) *hash = '\0';
    n = sscanf(buf, "%39s %39s %39s %39s", w[0], w[1], w[2], w[3]);
    if (n <= 0) continue;
    if (w[0][0] == '[') {
      char name[40];
      if (sscanf(buf, " [profile %39[^] ]]", name) != 1) { snprintf(err, errsize, "line %d: not [profile NAME]", line); return -1; }
      if (m->n == PM_MAXPROF) { snprintf(err, errsize, "line %d: more than %d profiles", line, PM_MAXPROF); return -1; }
      p = &m->prof[m->n++];
      prof_init(p, name);
      continue;
    }
    if (!p) { snprintf(err, errsize, "line %d: before the first [profile NAME]", line); return -1; }
    if (strcmp(w[0], "deadzone") == 0 || strcmp(w[0], "threshold") == 0) {
      char *end;
      long v = n == 2 ? strtol(w[1], &end, 10) : -1;
      int max = w[0][0] == 'd' ? 32000 : 255;
      if (n != 2 || *end || v < 0 || v > max) { snprintf(err, errsize, "line %d: %s wants a number 0 to %d", line, w[0], max); return -1; }
      if (w[0][0] == 'd') p->deadzone = (int)v; else p->threshold = (int)v;
      continue;
    }
    ctl = pm_control(w[0]);
    if (ctl < 0) { snprintf(err, errsize, "line %d: unknown control \"%s\"", line, w[0]); return -1; }
    if (ctl >= 100) {
      char *end;
      double sc = n == 4 ? strtod(w[3], &end) : 0;
      if (n == 2 && strcmp(w[1], "none") == 0) { p->axis_mouse[ctl - 100] = 0; continue; }
      if (n != 4 || strcmp(w[1], "mouse") || (strcmp(w[2], "dx") && strcmp(w[2], "dy")) || *end || sc < -200 || sc > 200) {
        snprintf(err, errsize, "line %d: an axis wants \"mouse dx|dy SCALE\" (SCALE -200 to 200) or \"none\"", line);
        return -1;
      }
      p->axis_mouse[ctl - 100] = w[2][1] == 'x' ? 1 : 2;
      p->axis_scale[ctl - 100] = sc;
      continue;
    }
    if (n == 2 && strcmp(w[1], "none") == 0) { p->dig[ctl].kind = PM_NONE; continue; }
    if (n == 3 && strcmp(w[1], "key") == 0) {
      for (k = 0; k < NKEYS; k++)
        if (strcmp(w[2], keys[k].name) == 0) break;
      if (k == NKEYS) { snprintf(err, errsize, "line %d: unknown key \"%s\"", line, w[2]); return -1; }
      p->dig[ctl].kind = PM_KEY;
      p->dig[ctl].code = keys[k].vk;
      p->dig[ctl].ch = keys[k].ch;
      continue;
    }
    if (n == 3 && strcmp(w[1], "mouse") == 0 && strncmp(w[2], "button", 6) == 0 && w[2][6] >= '1' && w[2][6] <= '3' && !w[2][7]) {
      p->dig[ctl].kind = PM_BUTTON;
      p->dig[ctl].code = w[2][6] - '0';
      p->dig[ctl].ch = 0;
      continue;
    }
    snprintf(err, errsize, "line %d: \"%s\" wants \"key NAME\", \"mouse button1|2|3\" or \"none\"", line, w[0]);
    return -1;
  }
  if (m->n == 0) { snprintf(err, errsize, "no [profile NAME] in the file"); return -1; }
  return 0;
}

static const char *key_name(int vk) {
  int k;
  for (k = 0; k < NKEYS; k++)
    if (keys[k].vk == vk) return keys[k].name;
  return "?";
}

const char *pm_label(const struct pm_profile *p, int ctl, char *buf, unsigned size) {
  const struct pm_bind *b;
  buf[0] = '\0';
  if (ctl < 0 || ctl >= PM_NDIG) return buf;
  b = &p->dig[ctl];
  if (b->kind == PM_KEY) snprintf(buf, size, "%s", key_name(b->code));
  else if (b->kind == PM_BUTTON) snprintf(buf, size, "mouse %d", b->code);
  return buf;
}

const char *pm_axis_label(const struct pm_profile *p, int axis, char *buf, unsigned size) {
  buf[0] = '\0';
  if (axis >= 0 && axis < 4 && p->axis_mouse[axis])
    snprintf(buf, size, "mouse %s %g", p->axis_mouse[axis] == 1 ? "x" : "y", p->axis_scale[axis]);
  return buf;
}

static void bind_change(struct pm_run *r, const struct pm_bind *b, int down, pm_emit_fn fn, void *ctx) {
  unsigned char *c;
  if (b->kind == PM_KEY && b->code >= 0 && b->code < 128) c = &r->keycount[b->code];
  else if (b->kind == PM_BUTTON && b->code >= 1 && b->code <= 3) c = &r->btncount[b->code];
  else return;
  if (down) {
    if (b->kind == PM_KEY) r->keych[b->code] = (unsigned char)b->ch;
    if ((*c)++ == 0) fn(ctx, b->kind == PM_KEY ? PM_EV_KEY : PM_EV_BUTTON, b->code, 1, b->ch);
  } else if (*c) {
    if (--(*c) == 0) fn(ctx, b->kind == PM_KEY ? PM_EV_KEY : PM_EV_BUTTON, b->code, 0, b->ch);
  }
}

/* -1 .. 1 beyond the dead zone, 0 inside it. */
static double past(int v, int dz) {
  double a = v < 0 ? -(double)v : (double)v;
  if (a <= dz) return 0;
  a = (a - dz) / (32767.0 - dz);
  if (a > 1) a = 1;
  return v < 0 ? -a : a;
}

void pm_step(struct pm_run *r, const struct pm_profile *p, const struct pad_state *s, pm_emit_fn fn, void *ctx) {
  unsigned char now[PM_NDIG];
  int i, pass, dx, dy;
  int v[4];
  v[0] = s->lx; v[1] = s->ly; v[2] = s->rx; v[3] = s->ry;
  for (i = 0; i < 15; i++) now[i] = (s->buttons & pad_buttons[i].bit) != 0;
  now[PM_LT] = s->lt >= p->threshold && p->threshold > 0;
  now[PM_RT] = s->rt >= p->threshold && p->threshold > 0;
  for (i = 0; i < 4; i++) {
    now[PM_HALF0 + 2 * i] = v[i] < -p->deadzone;
    now[PM_HALF0 + 2 * i + 1] = v[i] > p->deadzone;
  }
  for (pass = 0; pass < 2; pass++) /* the ups first, then the downs */
    for (i = 0; i < PM_NDIG; i++)
      if (now[i] != r->on[i] && now[i] == pass) {
        bind_change(r, &p->dig[i], now[i], fn, ctx);
        r->on[i] = now[i];
      }
  for (i = 0; i < 4; i++) {
    double d = past(v[i], p->deadzone) * p->axis_scale[i];
    if (p->axis_mouse[i] == 1) r->fx += d;
    else if (p->axis_mouse[i] == 2) r->fy += d;
  }
  dx = (int)r->fx; /* toward 0; the rest stays for the next tick */
  dy = (int)r->fy;
  r->fx -= dx;
  r->fy -= dy;
  if (dx || dy) fn(ctx, PM_EV_MOVE, 0, dx, dy);
}

void pm_release(struct pm_run *r, pm_emit_fn fn, void *ctx) {
  int i;
  for (i = 0; i < 128; i++)
    if (r->keycount[i]) fn(ctx, PM_EV_KEY, i, 0, r->keych[i]);
  for (i = 1; i <= 3; i++)
    if (r->btncount[i]) fn(ctx, PM_EV_BUTTON, i, 0, 0);
  memset(r, 0, sizeof *r);
}

/* ---- P4: the edits, and the map written back as text ---- */

static int key_index_vk(int vk) {
  int k;
  for (k = 0; k < NKEYS; k++)
    if (keys[k].vk == vk) return k;
  return -1;
}

int pm_key_vk(const char *name) {
  int k;
  for (k = 0; k < NKEYS; k++)
    if (strcmp(name, keys[k].name) == 0) return keys[k].vk;
  return -1;
}

const char *pm_key_name(int vk) {
  int k = key_index_vk(vk);
  return k < 0 ? NULL : keys[k].name;
}

static int set_key_index(struct pm_profile *p, int ctl, int k) {
  if (ctl < 0 || ctl >= PM_NDIG || k < 0) return -1;
  p->dig[ctl].kind = PM_KEY;
  p->dig[ctl].code = keys[k].vk;
  p->dig[ctl].ch = keys[k].ch;
  return 0;
}

int pm_set_key(struct pm_profile *p, int ctl, const char *keyname) {
  int k;
  for (k = 0; k < NKEYS; k++)
    if (strcmp(keyname, keys[k].name) == 0) return set_key_index(p, ctl, k);
  return -1;
}

int pm_set_key_vk(struct pm_profile *p, int ctl, int vk) { return set_key_index(p, ctl, key_index_vk(vk)); }

int pm_set_button(struct pm_profile *p, int ctl, int button) {
  if (ctl < 0 || ctl >= PM_NDIG || button < 1 || button > 3) return -1;
  p->dig[ctl].kind = PM_BUTTON;
  p->dig[ctl].code = button;
  p->dig[ctl].ch = 0;
  return 0;
}

int pm_set_none(struct pm_profile *p, int ctl) {
  if (ctl < 0 || ctl >= PM_NDIG) return -1;
  memset(&p->dig[ctl], 0, sizeof p->dig[ctl]);
  return 0;
}

/* Appends to out; returns -1 once anything did not fit (out stays a terminated string). */
static int put(char *out, unsigned size, unsigned *used, const char *fmt, const char *a, const char *b, double d) {
  int n;
  if (*used >= size) return -1;
  n = snprintf(out + *used, size - *used, fmt, a, b, d);
  if (n < 0 || (unsigned)n >= size - *used) { out[size - 1] = '\0'; *used = size; return -1; }
  *used += (unsigned)n;
  return 0;
}

int pm_format(const struct pm_map *m, char *out, unsigned size) {
  unsigned used = 0;
  int i, c, a, bad = 0;
  char num[16];
  if (size == 0) return -1;
  out[0] = '\0';
  bad |= put(out, size, &used, "%s%s", "# padview's mapping file: see padmap.h for the statements. ",
             "Written by padview's editor; comments are not kept.\n", 0);
  for (i = 0; i < m->n; i++) {
    const struct pm_profile *p = &m->prof[i];
    bad |= put(out, size, &used, "%s[profile %s]\n", i ? "\n" : "", p->name, 0);
    snprintf(num, sizeof num, "%d", p->deadzone);
    bad |= put(out, size, &used, "deadzone %s%s\n", num, "", 0);
    snprintf(num, sizeof num, "%d", p->threshold);
    bad |= put(out, size, &used, "threshold %s%s\n", num, "", 0);
    for (a = 0; a < 4; a++)
      if (p->axis_mouse[a]) {
        snprintf(num, sizeof num, "%.6g", p->axis_scale[a]);
        bad |= put(out, size, &used, "%s mouse %s", axes[a], p->axis_mouse[a] == 1 ? "dx" : "dy", 0);
        bad |= put(out, size, &used, " %s%s\n", num, "", 0);
      }
    for (c = 0; c < PM_NDIG; c++) {
      const struct pm_bind *b = &p->dig[c];
      if (b->kind == PM_KEY) {
        const char *kn = pm_key_name(b->code);
        if (!kn) return -1;
        bad |= put(out, size, &used, "%s key %s\n", pm_control_name(c), kn, 0);
      } else if (b->kind == PM_BUTTON) {
        snprintf(num, sizeof num, "%d", b->code);
        bad |= put(out, size, &used, "%s mouse button%s\n", pm_control_name(c), num, 0);
      } else if (c < PM_HALF0) {
        bad |= put(out, size, &used, "%s none%s\n", pm_control_name(c), "", 0);
      }
    }
  }
  return bad ? -1 : 0;
}
