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
  printf("padmap-test: %s (%d failed)\n", fails ? "FAIL" : "PASS", fails);
  return fails != 0;
}
