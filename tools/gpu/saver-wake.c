/* saver-wake (2026-12-14): ends a running screen saver the way a person does, by a pointer move, never by a kill.
 * For xbox-gui.sh's XBOX_GUI_WAKE (its stop refuses while ScreenSaverEngine runs). Run on the Xbox as the console user
 * over SSH, as desk-drive is (desk-drive.c posts its events the same way).
 *
 *   saver-wake      the pointer one pixel aside and back where it was, 50 ms apart; prints where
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
  CGPoint aside = at;
  aside.x = at.x >= 1 ? at.x - 1 : at.x + 1;     /* stays on the screen at either edge */
  if (CGPostMouseEvent(aside, true, 1, false) != kCGErrorSuccess) { fprintf(stderr, "saver-wake: post failed\n"); return 1; }
  usleep(50000);
  if (CGPostMouseEvent(at, true, 1, false) != kCGErrorSuccess) { fprintf(stderr, "saver-wake: post back failed\n"); return 1; }
  printf("saver-wake: moved at %.0f,%.0f\n", at.x, at.y);
  return 0;
}
