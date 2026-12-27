/*
 * xenos_2d_tests.h
 * libxenos: random 2D operations with a CPU result, for the host test and the test on the Xbox (GPU plan step 2.5).
 */

#ifndef xenos_2d_tests_h
#define xenos_2d_tests_h

#include "xenos_2d.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Which operations: 0 any, 1 opaque fills, 2 opaque copies between the surfaces, 3 blended fills, 4 blended copies,
   5 opaque copies within one surface, 11 faded copies (REPLACE and PREMULTIPLIED) between the surfaces. */
enum { XENOS_2D_ANY = 0, XENOS_2D_FILLS, XENOS_2D_COPIES, XENOS_2D_BLENDED_FILLS, XENOS_2D_BLENDED_COPIES, XENOS_2D_SCROLLS, XENOS_2D_WHOLE, XENOS_2D_FADED = 11 };

/* Operations on (almost) the whole first surface, in this order: fills in the three modes, then copies within the surface by 1, 7,
   33 and 500 rows, upwards and downwards. 11 of them; more chunks with a larger surface. */
enum { XENOS_2D_WHOLE_COUNT = 11 };
void xenos_2d_whole_op(const Xenos2DSurface *surface, uint32_t n, Xenos2DOp *op);

/* A random operation on the two surfaces; *state is the random state. */
void xenos_2d_random_op(const Xenos2DSurface surface[2], uint32_t *state, uint32_t which, Xenos2DOp *op, int *dst, int *src);
/* The CPU result of op into dst (words of the tiled surface); src may be dst. Returns 0 if memory is short. */
int xenos_2d_cpu(const Xenos2DOp *op, uint32_t *dst, const uint32_t *src);

#ifdef __cplusplus
}
#endif

#endif
