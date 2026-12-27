/*
 * xenos_driver_tests.h
 * libxenos: tests of XenosGPU itself that need more than one batch or more than one client
 * (GPU plan step 1.4b part 2). Unlike xenos_tests.h they talk to the driver, so they run on the
 * Xbox only (xenos-test run reuse|clients, and XenosTestBench's Driver group).
 */

#ifndef xenos_driver_tests_h
#define xenos_driver_tests_h

#include "xenos_client.h"
#include "xenos_tests.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  const char *name;
  const char *group;
  const char *title;
  const char *source;
  /* Runs the whole test with the caller's client; fills report (picture, reference, mask, fence,
     submissions, summary). Returns 1 on pass. */
  int (*run)(XenosClient *client, uint32_t seed, XenosTestReport *report);
} XenosDriverTest;

extern const XenosDriverTest xenos_driver_tests[];
extern const uint32_t xenos_driver_test_count;

#ifdef __cplusplus
}
#endif

#endif
