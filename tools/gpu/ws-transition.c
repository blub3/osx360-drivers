/*
 * ws-transition.c
 * Makes WindowServer initialise GL: opens one small window, asks for one window transition of it (the
 * private CGSNewTransition, type 2, as ChatGPT's XenosTransitionProbe did) and ends. The transition is never
 * started. GPU driver plan step 4.1c: run it on the Xbox only as agreed there.
 *   ws-transition --dry    everything but the request
 *   ws-transition --go     one request; prints its result (0 with a handle, or CGS's error; 1004 expected)
 * It ends by itself after 10 s at the latest.
 *
 * Build (G5): gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot
 *   /Developer/SDKs/MacOSX10.4u.sdk -framework Carbon -o ws-transition tools/gpu/ws-transition.c
 * Exit: 0 request made (or dry run complete), 1 something before it failed, 2 usage.
 */

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef struct {
  int reserved, type, options, window;
  const float *backColor;
} Transition;

extern int _CGSDefaultConnection(void);
extern int CGSGetWindowList(int connection, int target, int count, int *list, int *outCount);
extern int CGSNewTransition(int connection, const Transition *transition, int *handle);
extern int CGSReleaseTransition(int connection, int handle);

int main(int argc, char **argv) {
  Rect bounds = {180, 240, 252, 352};
  WindowRef window = NULL;
  Transition transition = {0, 2, 4, 0, NULL};
  int connection, count = 0, ids[8], handle = 0, status;
  OSStatus error;
  if (argc != 2 || (strcmp(argv[1], "--dry") && strcmp(argv[1], "--go")))
    return 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(10);
  connection = _CGSDefaultConnection();
  if (connection <= 0) {
    printf("ERROR no connection to WindowServer\n");
    return 1;
  }
  error = CreateNewWindow(kPlainWindowClass, kWindowNoShadowAttribute, &bounds, &window);
  if (error || window == NULL) {
    printf("ERROR CreateNewWindow %d\n", (int)error);
    return 1;
  }
  ShowWindow(window);
  RunCurrentEventLoop(0.2);
  status = CGSGetWindowList(connection, connection, 8, ids, &count);
  if (status || count != 1) {
    printf("ERROR window list %d, %d windows\n", status, count);
    DisposeWindow(window);
    return 1;
  }
  printf("connection %d, window %d, %d windows\n", connection, ids[0], count);
  transition.window = ids[0];
  if (!strcmp(argv[1], "--go")) {
    status = CGSNewTransition(connection, &transition, &handle);
    printf("CGSNewTransition %d, handle %d\n", status, handle);
    if (status == 0 && handle != 0)
      printf("CGSReleaseTransition %d\n", CGSReleaseTransition(connection, handle));
  } else {
    printf("dry run: no request\n");
  }
  DisposeWindow(window);
  return 0;
}
