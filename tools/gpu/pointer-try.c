/* pointer-try (gpu, 2026-12-30, row 327): does a click or a pointer move reach the program in front? Run on the Xbox as the
 * console user over SSH, as saver-wake is. No key is posted.
 *
 *   pointer-try sweep N     N pixels to the right (N negative: left) from the present place, in steps of 5 every 10 ms
 *   pointer-try click       the left button down and up at the present place, 60 ms apart
 *
 * Exit: 0 done, 1 no pointer position or a post failed, 2 usage.
 * Build (G5): gcc -std=gnu99 -Wall -Werror -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4
 *             -o pointer-try pointer-try.c -framework ApplicationServices -framework CoreFoundation
 */
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int place(CGPoint *at) {
  CGEventRef now = CGEventCreate(NULL);
  if (now == NULL) { fprintf(stderr, "pointer-try: no pointer position\n"); return 1; }
  *at = CGEventGetLocation(now);
  CFRelease(now);
  return 0;
}

int main(int argc, char **argv) {
  CGPoint at;
  if (argc < 2 || place(&at) != 0) return argc < 2 ? 2 : 1;
  if (!strcmp(argv[1], "sweep") && argc == 3) {
    const int n = atoi(argv[2]), steps = abs(n) / 5;
    int k;
    for (k = 1; k <= steps; k++) {
      CGPoint p = at;
      p.x += (n < 0 ? -5 : 5) * k;
      if (CGPostMouseEvent(p, true, 1, false) != kCGErrorSuccess) return 1;
      usleep(10000);
    }
    printf("sweep %d from %.0f,%.0f\n", n, at.x, at.y);
    return 0;
  }
  if (!strcmp(argv[1], "click") && argc == 2) {
    if (CGPostMouseEvent(at, true, 1, true) != kCGErrorSuccess) return 1;
    usleep(60000);
    if (CGPostMouseEvent(at, true, 1, false) != kCGErrorSuccess) return 1;
    printf("click at %.0f,%.0f\n", at.x, at.y);
    return 0;
  }
  fprintf(stderr, "usage: pointer-try sweep N | click\n");
  return 2;
}
