/* test-app-fs.c (App GLD r52, decision 94): xenos_app_fs.h's rules against a fake screen. Host and G5. */
#include "xenos_app_fs.h"
#include <stdio.h>

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

/* the fake screen: a status, whether the status call and the detach answer, and the calls seen */
typedef struct { uint32_t status; int statusFails, detachFails, statusCalls, detachCalls, otherCalls; } Fake;
static int fake(void *ctx, uint32_t operation, uint32_t argument, uint32_t *value) {
  Fake *f = (Fake *)ctx;
  (void)argument;
  if (operation == XAF_STATUS) { f->statusCalls++; if (f->statusFails) return 5; if (value) *value = f->status; return 0; }
  if (operation == XAF_DETACH) { f->detachCalls++; if (f->detachFails) return 5; f->status = 0; return 0; }
  f->otherCalls++;
  return 0;
}

int main(void) {
  uint32_t i;
  /* b1: the back buffer */
  CHECK(!xenos_app_fs_back_ok(0));
  CHECK(!xenos_app_fs_back_ok(21718));               /* row 241's seed fence number of 12-28 */
  CHECK(!xenos_app_fs_back_ok(0x1000u + 4));
  CHECK(xenos_app_fs_back_ok(0x1000u));
  CHECK(xenos_app_fs_back_ok(0x0E000000u));
  for (i = 1; i < 4096; i++) CHECK(!xenos_app_fs_back_ok(0x0E000000u + i));
  /* b1: the give-up: attached (1) and shown (2) detach, not attached does nothing, failures answer 0 */
  { Fake f = {1, 0, 0, 0, 0, 0}; CHECK(xenos_app_fs_release(fake, &f) == 2); CHECK(f.detachCalls == 1 && f.status == 0); }
  { Fake f = {2, 0, 0, 0, 0, 0}; CHECK(xenos_app_fs_release(fake, &f) == 2); CHECK(f.detachCalls == 1); }
  { Fake f = {0, 0, 0, 0, 0, 0}; CHECK(xenos_app_fs_release(fake, &f) == 1); CHECK(f.detachCalls == 0 && f.statusCalls == 1); }
  { Fake f = {1, 1, 0, 0, 0, 0}; CHECK(xenos_app_fs_release(fake, &f) == 0); CHECK(f.detachCalls == 0); }
  { Fake f = {1, 0, 1, 0, 0, 0}; CHECK(xenos_app_fs_release(fake, &f) == 0); CHECK(f.detachCalls == 1); }
  { Fake f = {1, 0, 0, 0, 0, 0}; xenos_app_fs_release(fake, &f); CHECK(xenos_app_fs_release(fake, &f) == 1); CHECK(f.detachCalls == 1 && f.otherCalls == 0); }
  /* b2: split only while attached */
  CHECK(xenos_app_fs_split_words(1500, 1) == 1500);
  CHECK(xenos_app_fs_split_words(1500, 0) == 0);
  CHECK(xenos_app_fs_split_words(1500, -1) == 0);
  CHECK(xenos_app_fs_split_words(0, 1) == 0);
  /* b2: the frame: row 234's fullest strip 8,081 at 7,680 words */
  CHECK(xenos_app_fs_frame(7680, 7680, 0) == XAF_FRAME_PARTS);
  CHECK(xenos_app_fs_frame(7680, 7680, 1500) == XAF_FRAME_PARTS);
  CHECK(xenos_app_fs_frame(8081, 7680, 1500) == XAF_FRAME_SPLIT);
  CHECK(xenos_app_fs_frame(8081, 7680, xenos_app_fs_split_words(1500, -1)) == XAF_FRAME_DROP);
  CHECK(xenos_app_fs_frame(8081, 7680, xenos_app_fs_split_words(1500, 1)) == XAF_FRAME_SPLIT);
  CHECK(xenos_app_fs_frame(8081, 15360, 0) == XAF_FRAME_PARTS);   /* c1: the attached number takes it whole */
  /* c1: when to take a new number */
  CHECK(xenos_app_fs_words_changed(7680, 15360));
  CHECK(xenos_app_fs_words_changed(15360, 7680));
  CHECK(!xenos_app_fs_words_changed(7680, 7680));
  /* r53: fsdrop */
  CHECK(xenos_app_fs_attach_on_drop(1, 0, 30, 30));
  CHECK(xenos_app_fs_attach_on_drop(1, 0, 31, 30));
  CHECK(!xenos_app_fs_attach_on_drop(1, 0, 29, 30));
  CHECK(!xenos_app_fs_attach_on_drop(0, 0, 30, 30));
  CHECK(!xenos_app_fs_attach_on_drop(1, 1, 30, 30));
  CHECK(!xenos_app_fs_attach_on_drop(1, -1, 30, 30));
  CHECK(!xenos_app_fs_attach_on_drop(1, 0, 30, 0));
  CHECK(xenos_app_fs_words_cap(7680, 4000, 0) == 4000);
  CHECK(xenos_app_fs_words_cap(15360, 4000, 1) == 15360);
  CHECK(xenos_app_fs_words_cap(7680, 0, 0) == 7680);
  CHECK(xenos_app_fs_words_cap(3000, 4000, 0) == 3000);
  CHECK(!xenos_app_fs_words_changed(7680, 0));
  /* r53g (decision 109 (c)): an Apple frame while attached asks the status; only a 0 is an end; no call unless attached */
  { Fake f = {0, 0, 0, 0, 0, 0}; CHECK(xenos_app_fs_apple_frame(fake, &f, 1) == 1); CHECK(f.statusCalls == 1 && f.detachCalls == 0 && f.otherCalls == 0); }
  { Fake f = {1, 0, 0, 0, 0, 0}; CHECK(xenos_app_fs_apple_frame(fake, &f, 1) == 0); CHECK(f.statusCalls == 1); }
  { Fake f = {2, 0, 0, 0, 0, 0}; CHECK(xenos_app_fs_apple_frame(fake, &f, 1) == 0); }
  { Fake f = {3, 0, 0, 0, 0, 0}; CHECK(xenos_app_fs_apple_frame(fake, &f, 1) == 0); }   /* on the way back: not yet ended */
  { Fake f = {0, 1, 0, 0, 0, 0}; CHECK(xenos_app_fs_apple_frame(fake, &f, 1) == 0); CHECK(f.statusCalls == 1); }   /* unreadable */
  { Fake f = {0, 0, 0, 0, 0, 0}; CHECK(xenos_app_fs_apple_frame(fake, &f, 0) == 0); CHECK(f.statusCalls == 0); }
  { Fake f = {0, 0, 0, 0, 0, 0}; CHECK(xenos_app_fs_apple_frame(fake, &f, -1) == 0); CHECK(f.statusCalls == 0); }
  /* r53g: row 262's sequence, with the glue's state as xenos_gld_app_gpu.c keeps it: attached at GPU frame 30, GPU frames, then
     Apple's frames (the key prompt), the kernel's watchdog ends the attach under them, the next Apple frame sees it (state 0,
     as ended() sets it), and the next map's first GPU frame attaches again (fullscreen N not waited for a second time) */
  {
    Fake f = {0, 0, 0, 0, 0, 0};
    int state = 0, seenAt = -1, againAt = -1, frame;
    uint32_t seen = 0;
    for (frame = 1; frame <= 400; frame++) {
      const int gpu = frame < 300 || frame >= 350;     /* 300 to 349: Apple's frames */
      if (frame == 310) f.status = 0;                  /* the watchdog, 3 s after the last present */
      if (gpu) {
        if (state == 0 && (++seen >= 30 || seenAt > 0)) { state = 1; f.status = 1; if (seenAt > 0 && againAt < 0) againAt = frame; }
      } else if (xenos_app_fs_apple_frame(fake, &f, state)) { state = 0; if (seenAt < 0) seenAt = frame; }
    }
    CHECK(seenAt == 310);                              /* the first Apple frame after the end */
    CHECK(againAt == 350);                             /* the next map's first GPU frame */
    CHECK(state == 1);
    CHECK(f.statusCalls == 11);                        /* Apple frames 300 to 310 while attached, none after the end */
  }
  printf("test-app-fs: %s (%d checks, %d failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
