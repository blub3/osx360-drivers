/* saver-wake (2026-12-14): ends a running screen saver the way a person does, by a pointer move, never by a kill.
 * For xbox-gui.sh's XBOX_GUI_WAKE (its stop refuses while ScreenSaverEngine runs). Run on the Xbox as the console user
 * over SSH, as desk-drive is (desk-drive.c posts its events the same way).
 *
 *   saver-wake      the pointer 50 pixels aside and back where it was, in 20 steps 10 ms apart (v2); prints where
 *
 * The pointer ends where it was. Nothing is clicked. Exit: 0 both moves posted; 1 the position could not be read or a
 * post failed; 2 usage. Whether the saver ends is for the caller to check (xbox-gui.sh waits up to 10 s).
 *
 * Build (G5): gcc -std=gnu99 -Wall -Werror -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4
 *             -o saver-wake saver-wake.c -framework ApplicationServices
 */
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv) {
  (void)argv;
  if (argc != 1) { fprintf(stderr, "usage: saver-wake\n"); return 2; }
  CGEventRef now = CGEventCreate(NULL);          /* 10.4: an event carrying the pointer's present place */
  if (now == NULL) { fprintf(stderr, "saver-wake: no pointer position\n"); return 1; }
  const CGPoint at = CGEventGetLocation(now);
  CFRelease(now);
  /* v2 (queue 133: a 1-pixel move at x 0 did not end Tiger's saver): 50 pixels aside in steps of 5 every 10 ms, and back */
  const int dir = at.x >= 60 ? -1 : 1;
  int step;
  for (step = 1; step <= 20; step++) {
    CGPoint p = at;
    p.x = at.x + dir * 5 * (step <= 10 ? step : 20 - step);
    if (CGPostMouseEvent(p, true, 1, false) != kCGErrorSuccess) { fprintf(stderr, "saver-wake: post failed\n"); return 1; }
    usleep(10000);
  }
  printf("saver-wake: moved at %.0f,%.0f\n", at.x, at.y);
  return 0;
}
