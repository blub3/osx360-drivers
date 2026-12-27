/* padmap.h: the mapping from a pad's controls to keys and the mouse (P3 of docs/input-padview-plan.md).
 *
 * Plain C with no Apple header, so the parser and the event logic are tested on any host; padview posts the events.
 *
 * The mapping file (padmap.txt in ~/osx360-input), one statement per line, '#' starts a comment:
 *   [profile NAME]                 starts a profile; the first profile is the one used at start
 *   deadzone N                     stick values within +-N count as rest (default 8000, of 32767)
 *   threshold N                    a trigger counts as pressed from N (default 64, of 255)
 *   CONTROL key NAME               a key (names: padmap.c's key table, e.g. w, space, uparrow, comma)
 *   CONTROL mouse button1|button2|button3
 *   CONTROL none
 *   AXIS mouse dx|dy SCALE         a stick axis moves the mouse: SCALE pixels per tick at the edge (negative turns it)
 * CONTROL: a b x y lb rb back start xbox lstick rstick up down left right, lt rt, and the stick halves lx- lx+ ly- ly+
 * rx- rx+ ry- ry+ (beyond the dead zone). AXIS: lx ly rx ry. A stick's y is positive up, as the pad sends it.
 */
#ifndef PADMAP_H
#define PADMAP_H

#include <stdint.h>

struct pad_state;

#define PM_NDIG 25     /* 15 buttons (padproto.h's order), lt, rt, then lx- lx+ ly- ly+ rx- rx+ ry- ry+ */
#define PM_LT 15
#define PM_RT 16
#define PM_HALF0 17
#define PM_MAXPROF 8

enum { PM_NONE = 0, PM_KEY = 1, PM_BUTTON = 2 };
enum { PM_EV_KEY = 1, PM_EV_BUTTON = 2, PM_EV_MOVE = 3 };

struct pm_bind { int kind, code, ch; }; /* PM_KEY: code a Mac virtual key, ch its character or 0; PM_BUTTON: 1 to 3 */

struct pm_profile {
  char name[32];
  struct pm_bind dig[PM_NDIG];
  int axis_mouse[4];       /* lx ly rx ry: 0 none, 1 dx, 2 dy */
  double axis_scale[4];
  int deadzone, threshold;
};

struct pm_map { struct pm_profile prof[PM_MAXPROF]; int n; };

/* What has been sent: so every key down gets its key up (two controls on one key are counted). */
struct pm_run {
  unsigned char on[PM_NDIG];
  unsigned char keycount[128], keych[128], btncount[4];
  double fx, fy;
};

/* type PM_EV_KEY: code the virtual key, a 1 down / 0 up, b the character; PM_EV_BUTTON: code 1 to 3, a down/up;
 * PM_EV_MOVE: a dx, b dy (pixels; y down, as Quartz counts). */
typedef void (*pm_emit_fn)(void *ctx, int type, int code, int a, int b);

extern const char pm_quake3_text[];   /* the built-in profile, written to padmap.txt when there is none */

/* 0 ok; -1 with "line N: why" in err. A file without a profile is an error. */
int pm_parse(const char *text, struct pm_map *m, char *err, unsigned errsize);
/* The control's index (0 .. PM_NDIG-1), an axis as 100 + 0..3, or -1. */
int pm_control(const char *name);
const char *pm_control_name(int ctl);
/* The binding as a short label ("w", "mouse 1", "" for none); an axis: "mouse x 14". */
const char *pm_label(const struct pm_profile *p, int ctl, char *buf, unsigned size);
const char *pm_axis_label(const struct pm_profile *p, int axis, char *buf, unsigned size);
/* Once per tick: key and button changes since the last call, then the mouse move of this tick. */
void pm_step(struct pm_run *r, const struct pm_profile *p, const struct pad_state *s, pm_emit_fn fn, void *ctx);
/* Every key and button still down goes up (Send off, a leave, a profile change, quit). */
void pm_release(struct pm_run *r, pm_emit_fn fn, void *ctx);

/* P4, the edits in the window. The map as text again, in the format pm_parse reads (comments are not kept; a stick
 * half that is none is left out): 0 ok, -1 when it does not fit in size. */
int pm_format(const struct pm_map *m, char *out, unsigned size);
/* One control of a profile (a digital control: 0 .. PM_NDIG-1): 0 ok, -1 for an unknown control or key. */
int pm_set_key(struct pm_profile *p, int ctl, const char *keyname);
int pm_set_key_vk(struct pm_profile *p, int ctl, int vk);   /* by the virtual key a key press gives */
int pm_set_button(struct pm_profile *p, int ctl, int button);  /* 1 to 3 */
int pm_set_none(struct pm_profile *p, int ctl);
const char *pm_key_name(int vk);   /* the key table's name, or NULL when the key is not in it */
int pm_key_vk(const char *name);   /* the key table's virtual key for a name, or -1 */

#endif
