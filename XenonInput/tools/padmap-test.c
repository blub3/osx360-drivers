/* padmap-test.c: the mapping's parser and events, on any host (cc -o padmap-test padmap-test.c padmap.c). */
#include <stdio.h>
#include <string.h>

#include "padproto.h"
#include "padmap.h"

static int fails;
static char got[2048];

static void emit(void *ctx, int type, int code, int a, int b) {
  char e[64];
  (void)ctx;
  if (type == PM_EV_KEY) snprintf(e, sizeof e, "key %d %s%s", code, a ? "down" : "up", b ? "" : " nochar");
  else if (type == PM_EV_BUTTON) snprintf(e, sizeof e, "button %d %s", code, a ? "down" : "up");
  else snprintf(e, sizeof e, "move %d %d", a, b);
  if (got[0]) strncat(got, "; ", sizeof got - strlen(got) - 1);
  strncat(got, e, sizeof got - strlen(got) - 1);
}

static void step(struct pm_run *r, const struct pm_profile *p, struct pad_state s, const char *want) {
  got[0] = '\0';
  pm_step(r, p, &s, emit, NULL);
  if (strcmp(got, want)) { printf("FAIL step: got \"%s\", want \"%s\"\n", got, want); fails++; }
}

static void bad(const char *text, const char *want) {
  struct pm_map m;
  char err[128];
  if (pm_parse(text, &m, err, sizeof err) == 0 || !strstr(err, want)) {
    printf("FAIL parse error: got \"%s\", want \"%s\"\n", err, want);
    fails++;
  }
}

static int same(const struct pm_map *a, const struct pm_map *b) {
  int i, c, x;
  if (a->n != b->n) return 0;
  for (i = 0; i < a->n; i++) {
    const struct pm_profile *p = &a->prof[i], *q = &b->prof[i];
    if (strcmp(p->name, q->name) || p->deadzone != q->deadzone || p->threshold != q->threshold) return 0;
    for (c = 0; c < PM_NDIG; c++)
      if (p->dig[c].kind != q->dig[c].kind || p->dig[c].code != q->dig[c].code || p->dig[c].ch != q->dig[c].ch) return 0;
    for (x = 0; x < 4; x++)
      if (p->axis_mouse[x] != q->axis_mouse[x] || p->axis_scale[x] != q->axis_scale[x]) return 0;
  }
  return 1;
}

/* P4: the map written back as text, read again: the same map, and the same text twice. */
static void roundtrip(const char *text, const char *what) {
  static struct pm_map a, b;
  static char t1[8192], t2[8192];
  char err[128];
  if (pm_parse(text, &a, err, sizeof err)) { printf("FAIL roundtrip %s: parse %s\n", what, err); fails++; return; }
  if (pm_format(&a, t1, sizeof t1)) { printf("FAIL roundtrip %s: format\n", what); fails++; return; }
  if (pm_parse(t1, &b, err, sizeof err)) { printf("FAIL roundtrip %s: parse again %s\n", what, err); fails++; return; }
  if (!same(&a, &b)) { printf("FAIL roundtrip %s: another map\n", what); fails++; return; }
  if (pm_format(&b, t2, sizeof t2) || strcmp(t1, t2)) { printf("FAIL roundtrip %s: another text\n", what); fails++; return; }
  printf("roundtrip %s: %u bytes, the same map\n", what, (unsigned)strlen(t1));
}

int main(void) {
  struct pm_map m;
  struct pm_run r;
  struct pad_state s;
  char err[128], l[32];
  int i;
  const struct pm_profile *p;
  if (pm_parse(pm_quake3_text, &m, err, sizeof err)) { printf("FAIL the built-in profile: %s\n", err); return 1; }
  p = &m.prof[0];
  printf("profile %s (%d), deadzone %d, threshold %d\n", p->name, m.n, p->deadzone, p->threshold);
  for (i = 0; i < PM_NDIG; i++) printf("%s=%s ", pm_control_name(i), pm_label(p, i, l, sizeof l));
  printf("\n");
  for (i = 0; i < 4; i++) printf("%s=%s ", pm_control_name(100 + i), pm_axis_label(p, i, l, sizeof l));
  printf("\n");
  memset(&r, 0, sizeof r);
  memset(&s, 0, sizeof s);
  step(&r, p, s, "");
  s.buttons = 0x0010; step(&r, p, s, "key 49 down");                       /* a: space */
  s.buttons = 0x0010 | 0x0080; step(&r, p, s, "key 48 down");              /* y: tab */
  s.buttons = 0x0010 | 0x0080 | 0x2000; step(&r, p, s, "");                /* back: tab again, counted */
  s.buttons = 0x0010 | 0x2000; step(&r, p, s, "");                         /* y up: back still holds tab */
  s.buttons = 0; step(&r, p, s, "key 48 up; key 49 up");                   /* ups in control order */
  s.lt = 64; step(&r, p, s, "button 3 down");                              /* lt: mouse 3, +zoom */
  s.lt = 0; step(&r, p, s, "button 3 up");
  s.rt = 63; step(&r, p, s, "");
  s.rt = 64; step(&r, p, s, "button 1 down");
  s.ly = 8000; step(&r, p, s, "");                                          /* on the dead zone: rest */
  s.ly = 8001; step(&r, p, s, "key 13 down");                             /* w */
  s.ly = -20000; step(&r, p, s, "key 13 up; key 1 down");                 /* w up, s down */
  s.rx = 32767; step(&r, p, s, "move 14 0");
  s.rx = -32768; step(&r, p, s, "move -14 0");
  s.rx = 0; s.ry = 32767; step(&r, p, s, "move 0 -10");
  s.ry = 8000 + (32767 - 8000) / 4; step(&r, p, s, "move 0 -2");           /* -2.4997: -2, the rest kept */
  step(&r, p, s, "move 0 -2");                                              /* -2.9995: -2 */
  step(&r, p, s, "move 0 -3");                                              /* -3.4992: -3, the kept rest counts */
  got[0] = '\0';
  pm_release(&r, emit, NULL);
  if (strcmp(got, "key 1 up; button 1 up")) { printf("FAIL release: \"%s\"\n", got); fails++; }
  s.ry = 0; s.ly = 0; s.rt = 0;
  step(&r, p, s, "");                                                       /* after a release: nothing twice */
  bad("a key w\n", "line 1: before the first");
  bad("[profile q]\nfoo key w\n", "line 2: unknown control");
  bad("[profile q]\na key nosuchkey\n", "line 2: unknown key");
  bad("[profile q]\nthreshold 300\n", "line 2: threshold wants");
  bad("[profile q]\nrx mouse dz 3\n", "line 2: an axis wants");
  bad("[profile q]\na mouse button4\n", "line 2: \"a\" wants");
  bad("# only a comment\n", "no [profile NAME]");
  bad("[profile]\n", "line 1: not [profile NAME]");
  if (pm_parse("[profile one]\n[profile two]\nb key w # comment\n", &m, err, sizeof err) || m.n != 2 ||
      strcmp(m.prof[1].name, "two") || m.prof[1].dig[pm_control("b")].code != 13) {
    printf("FAIL two profiles: %s\n", err);
    fails++;
  }
  if (pm_parse(pm_quake3_text, &m, err, sizeof err) || m.n != 2 || strcmp(m.prof[1].name, "quake3-keys") ||
      m.prof[1].dig[pm_control("rx-")].code != 123 || m.prof[1].dig[pm_control("ry+")].code != 121 ||
      m.prof[1].dig[pm_control("ry-")].code != 117 || m.prof[1].axis_mouse[2] != 0) {
    printf("FAIL the second built-in profile: %s\n", err);
    fails++;
  } else {
    struct pm_run r2;
    memset(&r2, 0, sizeof r2);
    memset(&s, 0, sizeof s);
    s.rx = 20000; step(&r2, &m.prof[1], s, "key 124 down nochar");          /* turn right, no mouse move */
    s.rx = 0; s.ry = 20000; step(&r2, &m.prof[1], s, "key 124 up nochar; key 121 down nochar");
  }
  /* P4: written back, and one control set */
  roundtrip(pm_quake3_text, "built-in");
  roundtrip("[profile p]\ndeadzone 0\nthreshold 255\nlx mouse dx -2.5\nry mouse dy 200\nlx- key a\nrt mouse button2\n", "edges");
  if (pm_parse(pm_quake3_text, &m, err, sizeof err) == 0) {
    struct pm_profile *e = &m.prof[0];
    char t[8192];
    int ca = pm_control("a"), cl = pm_control("lt");
    if (pm_set_key(e, ca, "f") || strcmp(pm_label(e, ca, l, sizeof l), "f")) { printf("FAIL set key by name\n"); fails++; }
    if (pm_set_key_vk(e, ca, 49) || strcmp(pm_label(e, ca, l, sizeof l), "space") || e->dig[ca].ch != ' ') {
      printf("FAIL set key by virtual key\n"); fails++;
    }
    if (pm_set_button(e, cl, 2) || strcmp(pm_label(e, cl, l, sizeof l), "mouse 2")) { printf("FAIL set button\n"); fails++; }
    if (pm_set_none(e, pm_control("y")) || pm_label(e, pm_control("y"), l, sizeof l)[0]) { printf("FAIL set none\n"); fails++; }
    if (pm_set_key(e, ca, "nosuchkey") != -1 || pm_set_key_vk(e, ca, 10) != -1 || pm_set_button(e, cl, 4) != -1 ||
        pm_set_none(e, PM_NDIG) != -1 || pm_set_key(e, 100, "w") != -1) {
      printf("FAIL the edits refused\n"); fails++;
    }
    if (strcmp(pm_label(e, ca, l, sizeof l), "space")) { printf("FAIL a refused edit changed the control\n"); fails++; }
    if (pm_format(&m, t, sizeof t) || !strstr(t, "\na key space\n") || !strstr(t, "\nlt mouse button2\n") ||
        !strstr(t, "\ny none\n")) {
      printf("FAIL the edits in the text\n"); fails++;
    }
    roundtrip(t, "edited");
    if (pm_format(&m, t, 64) != -1 || strlen(t) != 63) { printf("FAIL a buffer too small\n"); fails++; }
    if (pm_key_name(49) == NULL || strcmp(pm_key_name(49), "space") || pm_key_name(10) != NULL || pm_key_vk("escape") != 53 ||
        pm_key_vk("a") != 0 || pm_key_vk("nosuchkey") != -1) {
      printf("FAIL pm_key_name\n"); fails++;
    }
  }
  printf("padmap-test: %s (%d failed)\n", fails ? "FAIL" : "PASS", fails);
  return fails != 0;
}
