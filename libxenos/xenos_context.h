/*
 * xenos_context.h
 * libxenos: a client's GPU context (GPU plan step 2.1): command slots, fences, buffers with deferred
 * frees, refusals and the lost state. Portable C99; the GPU sits behind a backend table, so the host
 * tests use a fake one and Tiger uses xenos_backend_tiger.c.
 *
 * One thread per context. A batch is recorded between xenos_begin and xenos_submit; nothing waits
 * until a slot is needed again, or the caller asks.
 */

#ifndef xenos_context_h
#define xenos_context_h

#include "xenos_types.h"
#include "xenos_cmd.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  void *user;
  XenosResult (*alloc)(void *user, uint32_t bytes, XenosBuffer *buffer);
  XenosResult (*free)(void *user, XenosBuffer *buffer);
  XenosResult (*submit)(void *user, const XenosBuffer *buffer, uint32_t offset, uint32_t words, uint32_t *fence,
                        XenosRefusal *refusal);
  XenosResult (*wait)(void *user, uint32_t fence, uint32_t milliseconds);
  uint32_t (*completed)(void *user);       /* last completed fence */
} XenosBackend;

enum {
  XENOS_CONTEXT_SLOTS = 4, XENOS_CONTEXT_SLOT_BYTES = 16384, XENOS_CONTEXT_SLOT_WORDS = 4096,
  XENOS_CONTEXT_BUFFERS = 128, XENOS_CONTEXT_PENDING = 64, XENOS_CONTEXT_WAIT_MS = 2000
};

typedef struct {
  XenosBackend backend;
  XenosBuffer commands;
  uint32_t slotFence[XENOS_CONTEXT_SLOTS];
  int slotUsed[XENOS_CONTEXT_SLOTS];       /* slotFence is valid */
  uint32_t slot;                           /* slot being recorded */
  int recording, lost;
  XenosCmd cmd;
  XenosBuffer buffers[XENOS_CONTEXT_BUFFERS];   /* live buffers (handle 0: free entry) */
  struct { XenosBuffer buffer; uint32_t fence; int used, fenced; } pending[XENOS_CONTEXT_PENDING];
  uint32_t lastFence;
  int submitted;                           /* lastFence is valid */
  XenosRefusal refusal;
  XenosResult lastError;
  uint32_t checkWidth, checkHeight;        /* pre-check with the kernel's check; 0: off */
} XenosContext;

XenosResult xenos_context_init(XenosContext *context, const XenosBackend *backend);
/* Waits for the GPU and frees everything. Returns the first error; frees what it can in any case. */
XenosResult xenos_context_destroy(XenosContext *context);

/* Check every batch locally with XenosGPU's own address check before submitting (display size). */
void xenos_context_precheck(XenosContext *context, uint32_t displayWidth, uint32_t displayHeight);

XenosResult xenos_buffer_create(XenosContext *context, uint32_t bytes, XenosBuffer *buffer);
/* The memory goes back once the last submitted batch has completed. */
XenosResult xenos_buffer_release(XenosContext *context, XenosBuffer *buffer);
uint32_t xenos_context_collect(XenosContext *context);      /* frees what is done; returns how many remain */

/* Starts a batch and returns its command buffer, or NULL (xenos_context.lastError says why). */
XenosCmd *xenos_begin(XenosContext *context);
/* Ends the batch. fence may be NULL. An empty or overflowing batch is not submitted. */
XenosResult xenos_submit_batch(XenosContext *context, uint32_t *fence);
/* Drops the batch being recorded. */
void xenos_abandon(XenosContext *context);

XenosResult xenos_context_wait(XenosContext *context, uint32_t fence, uint32_t milliseconds);
XenosResult xenos_context_finish(XenosContext *context);     /* waits for everything submitted */
int xenos_fence_done(const XenosContext *context, uint32_t fence);

#ifdef __cplusplus
}
#endif

#endif
