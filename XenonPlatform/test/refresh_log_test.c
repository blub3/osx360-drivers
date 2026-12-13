// refresh_log_test.c: host test of xenon_refresh_log.h (the key XenonFBRefreshTimingOnChange).
//   cc -I../src/PE -o /tmp/refresh_log_test refresh_log_test.c && /tmp/refresh_log_test
//   /tmp/refresh_log_test replay < lines   (each line: "PER_SCREEN_US BURSTS LONGEST_US"; prints the lines kept)
#include <stdio.h>
#include <string.h>
#include "xenon_refresh_log.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static int feed(XenonRefreshLogState *s, unsigned p, unsigned b, unsigned l, unsigned w, unsigned h) {
  if (xenonRefreshLogShouldPrint(s, p, b, l, w, h)) { xenonRefreshLogNotePrinted(s, p, b, l, w, h); return 1; }
  s->alike++;
  return 0;
}

int main(int argc, char **argv) {
  XenonRefreshLogState s;
  memset(&s, 0, sizeof s);

  if (argc > 1 && strcmp(argv[1], "replay") == 0) {
    unsigned p, b, l, n = 0, kept = 0;
    while (scanf("%u %u %u", &p, &b, &l) == 3) {
      unsigned before = s.alike;
      n++;
      if (feed(&s, p, b, l, 1920, 1080)) { kept++; printf("kept %u: %u us, %u bursts, longest %u us; %u alike before\n", n, p, b, l, before); }
    }
    printf("replay: %u lines, %u kept\n", n, kept);
    return 0;
  }

  CHECK(feed(&s, 537713, 68, 8029, 1920, 1080) == 1);                 // the first line always
  CHECK(feed(&s, 537712, 68, 8050, 1920, 1080) == 0 && s.alike == 1); // alike
  CHECK(feed(&s, 538207, 68, 8053, 1920, 1080) == 0 && s.alike == 2);
  CHECK(feed(&s, 537713 + 537713 / 16, 68, 8029, 1920, 1080) == 0);   // exactly 1/16 is still alike
  CHECK(feed(&s, 537713 + 537713 / 16 + 2, 68, 8029, 1920, 1080) == 1 && s.alike == 0);  // more than 1/16
  CHECK(feed(&s, 537713 + 537713 / 16 + 2, 69, 8029, 1920, 1080) == 1);  // bursts changed
  CHECK(feed(&s, 571320, 69, 16058, 1920, 1080) == 0);                // longest exactly twice: alike
  CHECK(feed(&s, 571320, 69, 16059, 1920, 1080) == 1);                // more than twice
  CHECK(feed(&s, 571320, 69, 16059, 1280, 720) == 1);                 // size changed
  CHECK(feed(&s, 300000, 69, 16059, 1280, 720) == 1);                 // much faster
  CHECK(feed(&s, 0, 69, 0, 1280, 720) == 1);                          // to zero
  CHECK(feed(&s, 0, 69, 0, 1280, 720) == 0);                          // zero stays zero
  CHECK(feed(&s, 1, 69, 1, 1280, 720) == 1);                          // from zero, any value
  CHECK(feed(&s, 4294967295u, 69, 4294967295u, 1280, 720) == 1);      // no overflow at the top
  CHECK(feed(&s, 4294967295u, 69, 4294967295u, 1280, 720) == 0);
  printf("%s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
  return fails != 0;
}
