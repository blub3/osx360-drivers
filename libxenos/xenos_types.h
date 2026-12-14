/*
 * xenos_types.h
 * libxenos: types shared by the host-testable parts and the Tiger client (GPU plan step 2.1).
 */

#ifndef xenos_types_h
#define xenos_types_h

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* GPU memory of one allocation, mapped uncached: word accesses only, no memcpy or memset (dcbz). */
typedef struct {
  uint32_t handle, gpu, size;
  volatile uint32_t *cpu;
} XenosBuffer;

typedef enum {
  XENOS_OK = 0,
  XENOS_ERROR_MEMORY,                /* no GPU memory, or a table is full */
  XENOS_ERROR_OVERFLOW,              /* more command words than a slot holds */
  XENOS_ERROR_REFUSED,               /* the address check refused the batch (see XenosRefusal) */
  XENOS_ERROR_TIMEOUT,               /* a fence did not complete in time */
  XENOS_ERROR_LOST,                  /* the GPU hung earlier in this boot */
  XENOS_ERROR_BUSY,                  /* the driver could not take the batch now */
  XENOS_ERROR_STATE,                 /* wrong order of calls */
  XENOS_ERROR_DRIVER                 /* anything else from the driver */
} XenosResult;

const char *xenos_result_name(XenosResult result);

/* Why the address check refused a batch: kXenosCheck*, packet index, offending value. */
typedef struct {
  uint32_t reason, word, detail;
} XenosRefusal;

#ifdef __cplusplus
}
#endif

#endif
