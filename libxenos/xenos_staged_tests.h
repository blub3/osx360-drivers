/*
 * xenos_staged_tests.h
 * libxenos: ports of ChatGPT's batched tests (GPU plan step 2.2), checked on the host only. They have
 * NOT run on hardware through this code, so they are not part of xenos_tests and "run all" leaves them
 * out; xenos-test staged runs one on request.
 */

#ifndef xenos_staged_tests_h
#define xenos_staged_tests_h

#include "xenos_tests.h"

#ifdef __cplusplus
extern "C" {
#endif

extern const XenosTest xenos_staged_tests[];
extern const uint32_t xenos_staged_test_count;

#ifdef __cplusplus
}
#endif

#endif
