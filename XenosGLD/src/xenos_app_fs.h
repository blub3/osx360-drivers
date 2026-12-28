/*
 * xenos_app_fs.h
 * App GLD r52 (decision 94, from gpusys's review of 2026-12-28 09:14): the App GLD's full-screen rules as small functions
 * a host test can drive (test-app-fs.c) with a fake screen call instead of XenosGPU. Portable C99; header only.
 *
 * b1: the attach's answer is taken as a back buffer only if it can be one: not 0 and 4 KiB aligned. On an archive without
 *     XenosGPUFullScreenTest a root client's attach goes the screen surface's way and answers the seed fence number (K10);
 *     a fence number is 4 KiB aligned only by chance (1 in 4,096), and then the kernel's check refuses the copy's resolve
 *     target, which gives the full screen up by the rule below. Whenever the full screen is given up while the status says
 *     attached (1) or shown (2), the client detaches: before r52 the process held the screen surface until it ended.
 */

#ifndef xenos_app_fs_h
#define xenos_app_fs_h

#include <stdint.h>

/* the screen operations as XenosGPUProtocol.h numbers them (checked against it where both are included) */
enum { XAF_ATTACH = 0, XAF_PRESENT = 1, XAF_DETACH = 2, XAF_STATUS = 3 };

/* one screen call: the operation, its argument, its value (may be NULL); 0 on success, as KERN_SUCCESS */
typedef int (*XenosAppScreenCall)(void *ctx, uint32_t operation, uint32_t argument, uint32_t *value);

/* b1: whether an attach's answer can be the first back buffer */
static inline int xenos_app_fs_back_ok(uint32_t back) {
  return back != 0 && (back & 4095u) == 0;
}

/* b1: the full screen is given up: detach if the status says attached or shown. 2 detached, 1 not attached (nothing to do),
   0 the status could not be read or the detach was refused. */
static inline int xenos_app_fs_release(XenosAppScreenCall call, void *ctx) {
  uint32_t status = 0;
  if (call(ctx, XAF_STATUS, 0, &status) != 0) return 0;
  if (status == 0) return 1;
  return call(ctx, XAF_DETACH, 0, 0) == 0 ? 2 : 0;
}

#endif
