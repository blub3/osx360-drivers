/*
 * desk-drive.c
 * Desktop use by program (2026-12-04, for runs while the owner is away; A-02 and C-07 use it too): reads a script from
 * standard input and posts the mouse and key events it names, as a person at the console would make them. Run on the Xbox
 * as the console user (over SSH); AppleScript lines go to osascript as the same user.
 *
 * Script lines (blank lines and lines starting with # are skipped):
 *   move X Y MS          the pointer from where it is to X, Y in steps of 10 ms over MS milliseconds (button up)
 *   drag X1 Y1 X2 Y2 MS  button down at X1, Y1, moved to X2, Y2 over MS, button up
 *   click X Y            one click
 *   scroll N             N lines of the scroll wheel (positive: up)
 *   key NAME [cmd]       one key (a to z, space, return, escape, tab, left, right, up, down, f9 to f12), with the command
 *                        key if "cmd"
 *   type TEXT            the rest of the line as key presses (a to z, space; other characters skipped)
 *   sleep MS
 *   osa SCRIPT           osascript -e SCRIPT (the rest of the line); its failure is counted, not fatal
 *   sh COMMAND           sh -c COMMAND (the rest of the line, as is); its failure is counted with the AppleScripts' (used
 *                        to ask the GLD for a direct check at a chosen moment)
 *   until SECONDS        go back to the line after "loop" while fewer than SECONDS have passed since the start
 *   loop                 marks where "until" goes back to
 *   probe NAME           is the pointer in Tiger's framebuffer where it stands? The 40 x 40 pixels around it are read
 *                        (CGDisplayBaseAddress, read only), the pointer moved 200 pixels away, the same pixels read again
 *                        after 150 ms, the pointer moved back: if nothing changed there, the pointer was missing (a drawing
 *                        that did not hide the software pointer wrote over it). Prints one line; counted in the summary.
 * Exit: 0 done; 1 a line not understood (nothing posted after it); 2 the pointer cannot be moved by program.
 * Prints one line per section ("# " lines are echoed with the time) and a summary.
 */
#include <ApplicationServices/ApplicationServices.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static CGPoint at;
static unsigned long probes, probesMissing;
static int buttonDown;
static unsigned long events, osaFailed, osaRun;
static struct timeval start;

static double seconds(void) {
  struct timeval now;
  gettimeofday(&now, NULL);
  return (double)(now.tv_sec - start.tv_sec) + (now.tv_usec - start.tv_usec) / 1e6;
}

static void post(CGPoint p, int down) {
  CGPostMouseEvent(p, true, 1, down ? true : false);
  at = p;
  buttonDown = down;
  events++;
}

static void glide(float x, float y, long ms, int down) {
  const long steps = ms / 10 > 0 ? ms / 10 : 1;
  const CGPoint from = at;
  long i;
  for (i = 1; i <= steps; i++) {
    CGPoint p;
    p.x = from.x + (x - from.x) * i / steps;
    p.y = from.y + (y - from.y) * i / steps;
    post(p, down);
    usleep(10000);
  }
}

static const struct { const char *name; CGKeyCode code; CGCharCode ch; } keys[] = {
  {"a", 0, 'a'}, {"s", 1, 's'}, {"d", 2, 'd'}, {"f", 3, 'f'}, {"h", 4, 'h'}, {"g", 5, 'g'}, {"z", 6, 'z'}, {"x", 7, 'x'},
  {"c", 8, 'c'}, {"v", 9, 'v'}, {"b", 11, 'b'}, {"q", 12, 'q'}, {"w", 13, 'w'}, {"e", 14, 'e'}, {"r", 15, 'r'},
  {"y", 16, 'y'}, {"t", 17, 't'}, {"o", 31, 'o'}, {"u", 32, 'u'}, {"i", 34, 'i'}, {"p", 35, 'p'}, {"l", 37, 'l'},
  {"j", 38, 'j'}, {"k", 40, 'k'}, {"n", 45, 'n'}, {"m", 46, 'm'}, {"space", 49, ' '}, {"return", 36, '\r'},
  {"tab", 48, '\t'}, {"escape", 53, 27}, {"left", 123, 0}, {"right", 124, 0}, {"down", 125, 0}, {"up", 126, 0},
  {"f9", 101, 0}, {"f10", 109, 0}, {"f11", 103, 0}, {"f12", 111, 0}
};

static int key(const char *name, int command) {
  unsigned i;
  for (i = 0; i < sizeof keys / sizeof keys[0]; i++)
    if (strcmp(keys[i].name, name) == 0) {
      if (command) CGPostKeyboardEvent(0, 55, true);
      CGPostKeyboardEvent(keys[i].ch, keys[i].code, true);
      CGPostKeyboardEvent(keys[i].ch, keys[i].code, false);
      if (command) CGPostKeyboardEvent(0, 55, false);
      events += command ? 4 : 2;
      usleep(30000);
      return 1;
    }
  return 0;
}

static void osa(const char *script) {
  char command[2048], *o = command;
  const char *s;
  /* single-quoted for sh: every ' becomes '\'' */
  o += snprintf(command, sizeof command, "osascript -e '");
  for (s = script; *s && o < command + sizeof command - 8; s++) {
    if (*s == '\'') { memcpy(o, "'\\''", 4); o += 4; } else *o++ = *s;
  }
  strcpy(o, "' >/dev/null");
  osaRun++;
  if (system(command) != 0) osaFailed++;
}

static void shell(const char *command) {
  osaRun++;
  if (system(command) != 0) osaFailed++;
}

static void probe(const char *name) {
  static uint32_t before[40 * 40];
  const CGDirectDisplayID display = CGMainDisplayID();
  volatile const uint32_t *fb = (volatile const uint32_t *)CGDisplayBaseAddress(display);
  const long rowWords = (long)CGDisplayBytesPerRow(display) / 4, w = (long)CGDisplayPixelsWide(display), h = (long)CGDisplayPixelsHigh(display);
  const CGPoint home = at;
  long x0 = (long)home.x - 20, y0 = (long)home.y - 20, x, y, changed = 0;
  CGPoint away;
  if (fb == NULL) { printf("probe %s: no framebuffer\n", name); return; }
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x0 > w - 40) x0 = w - 40;
  if (y0 > h - 40) y0 = h - 40;
  for (y = 0; y < 40; y++) for (x = 0; x < 40; x++) before[y * 40 + x] = fb[(y0 + y) * rowWords + x0 + x];
  away.x = home.x > 960 ? home.x - 200 : home.x + 200;
  away.y = home.y;
  post(away, 0);
  usleep(150000);
  for (y = 0; y < 40; y++) for (x = 0; x < 40; x++) changed += (before[y * 40 + x] ^ fb[(y0 + y) * rowWords + x0 + x]) & 0xffffffu ? 1 : 0;
  post(home, 0);
  usleep(50000);
  probes++;
  if (changed == 0) probesMissing++;
  printf("%6.1f s probe %s at %d, %d: pointer %s in the framebuffer (%ld pixels changed when it left)\n", seconds(), name,
         (int)home.x, (int)home.y, changed ? "present" : "MISSING", changed);
  fflush(stdout);
}

int main(void) {
  static char lines[4096][256];
  unsigned n = 0, i, loopLine = 0;
  gettimeofday(&start, NULL);
  while (n < 4096 && fgets(lines[n], sizeof lines[n], stdin)) {
    lines[n][strcspn(lines[n], "\n")] = 0;
    n++;
  }
  {
    /* the pointer must follow a posted move (as pointer-sweep checks for warps) */
    CGPoint p = {700, 500}, q;
    CGEventRef now;
    post(p, 0);
    usleep(100000);
    now = CGEventCreate(NULL);
    q = now ? CGEventGetLocation(now) : CGPointMake(-1, -1);
    if (now) CFRelease(now);
    if ((int)q.x != 700 || (int)q.y != 500) {
      fprintf(stderr, "desk-drive: the pointer did not follow a posted move (at %d, %d)\n", (int)q.x, (int)q.y);
      return 2;
    }
  }
  for (i = 0; i < n; i++) {
    char *l = lines[i], word[16];
    double a, b, c, d, e;
    int used = 0;
    while (*l == ' ') l++;
    if (*l == 0) continue;
    if (*l == '#') { printf("%6.1f s %s\n", seconds(), l); fflush(stdout); continue; }
    if (sscanf(l, "%15s %n", word, &used) != 1) continue;
    if (!strcmp(word, "move") && sscanf(l + used, "%lf %lf %lf", &a, &b, &c) == 3) glide(a, b, (long)c, 0);
    else if (!strcmp(word, "drag") && sscanf(l + used, "%lf %lf %lf %lf %lf", &a, &b, &c, &d, &e) == 5) {
      glide(a, b, 200, 0);
      post(at, 1);
      usleep(100000);
      glide(c, d, (long)e, 1);
      usleep(100000);
      post(at, 0);
    } else if (!strcmp(word, "click") && sscanf(l + used, "%lf %lf", &a, &b) == 2) {
      glide(a, b, 200, 0);
      post(at, 1);
      usleep(60000);
      post(at, 0);
    } else if (!strcmp(word, "scroll") && sscanf(l + used, "%lf", &a) == 1) {
      int k, lines_ = (int)a;
      for (k = 0; k < abs(lines_); k++) { CGPostScrollWheelEvent(1, lines_ > 0 ? 1 : -1); events++; usleep(40000); }
    } else if (!strcmp(word, "key")) {
      char name[16] = "", mod[8] = "";
      if (sscanf(l + used, "%15s %7s", name, mod) < 1 || !key(name, !strcmp(mod, "cmd"))) {
        fprintf(stderr, "desk-drive: line %u not understood: %s\n", i + 1, lines[i]);
        return 1;
      }
    } else if (!strcmp(word, "type")) {
      const char *t;
      for (t = l + used; *t; t++) {
        char name[2] = {*t >= 'A' && *t <= 'Z' ? *t - 'A' + 'a' : *t, 0};
        if (*t == ' ') key("space", 0); else key(name, 0);
      }
    } else if (!strcmp(word, "sleep") && sscanf(l + used, "%lf", &a) == 1) usleep((useconds_t)(a * 1000));
    else if (!strcmp(word, "osa")) osa(l + used);
    else if (!strcmp(word, "sh")) shell(l + used);
    else if (!strcmp(word, "loop")) loopLine = i;
    else if (!strcmp(word, "probe")) probe(l + used);
    else if (!strcmp(word, "until") && sscanf(l + used, "%lf", &a) == 1) { if (seconds() < a) i = loopLine; }
    else {
      fprintf(stderr, "desk-drive: line %u not understood: %s\n", i + 1, lines[i]);
      if (buttonDown) post(at, 0);
      return 1;
    }
  }
  if (buttonDown) post(at, 0);
  printf("desk-drive: %.1f s, %lu events, %lu AppleScripts (%lu failed), %lu probes (%lu with the pointer missing)\n", seconds(),
         events, osaRun, osaFailed, probes, probesMissing);
  return 0;
}
