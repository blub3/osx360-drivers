/*
 * xenos_client.h
 * libxenos: XenosGPU's GPU client (type 1) from a Tiger program (GPU plan steps 1.3, 1.4).
 * Any user may open it. Interface in XenosGPU/src/XenosGPUProtocol.h.
 */

#ifndef xenos_client_h
#define xenos_client_h

#include <stdint.h>
#include <IOKit/IOKitLib.h>
#include "xenos_types.h"

typedef struct {
  io_connect_t connection;
  volatile uint32_t *fence;          /* fence page, read-only: word 0 = last completed sequence */
} XenosClient;


kern_return_t xenos_open(XenosClient *client);
void xenos_close(XenosClient *client);
kern_return_t xenos_alloc(XenosClient *client, uint32_t bytes, XenosBuffer *buffer);
/* Decision 21 (measurement only): with a clock set, every allocation adds the seconds of its kernel call (the heap, zeroing)
   to xenos_alloc_split[0] and of its mapping into this task to xenos_alloc_split[1]. NULL (the default): nothing timed. */
extern double (*xenos_alloc_clock)(void);
extern double xenos_alloc_split[2];
/* G4b only. The cached mapping is read-only; the baseline explicitly requests uncached memory. */
kern_return_t xenos_alloc_readback(XenosClient *client, uint32_t bytes, int cached, XenosBuffer *buffer);
kern_return_t xenos_scanout_test(XenosClient *client, uint32_t operation, uint32_t fence);
/* B-01: the screen surface (kXenosGPUScreen*: attach, present, detach, status). value may be NULL. */
kern_return_t xenos_screen(XenosClient *client, uint32_t operation, uint32_t argument, uint32_t *value);
kern_return_t xenos_pointer(XenosClient *client, uint32_t operation, uint32_t xy, uint32_t wh, uint32_t *value);
kern_return_t xenos_unmap(XenosClient *client, XenosBuffer *buffer);
kern_return_t xenos_free(XenosClient *client, XenosBuffer *buffer);      /* unmaps first */
/* Submits words already written at byte offset in buffer. reason and word explain a refusal. */
kern_return_t xenos_submit(XenosClient *client, const XenosBuffer *buffer, uint32_t offset, uint32_t words,
                           uint32_t *sequence, uint32_t *reason, uint32_t *word);
/* After a refused submit: why (kXenosCheck*), where, and the offending value. */
kern_return_t xenos_last_refusal(XenosClient *client, uint32_t *reason, uint32_t *word, uint32_t *detail);
kern_return_t xenos_wait(XenosClient *client, uint32_t sequence, uint32_t timeoutMS, uint32_t *completed,
                         uint32_t *elapsedUS);
/* Step 1.5: lost is 1 after a GPU hang (submits and waits then return kIOReturnNotResponding). */
kern_return_t xenos_status(XenosClient *client, uint32_t *lost, uint32_t *frames, uint32_t *completed);
kern_return_t xenos_heap(XenosClient *client, uint32_t *heap, uint32_t *free, uint32_t *allocations,
                         uint32_t *largest);

#endif
