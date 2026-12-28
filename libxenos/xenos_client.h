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
  uint32_t submitWords;              /* A1: the most words one submit may have; read it with xenos_submit_words */
  uint32_t submitWordsFullScreen;    /* 0.0.6d11: the most while this client is attached full screen (0: as submitWords) */
  uint32_t fullScreenAttached;       /* 0.0.6d11: 1 from this client's full-screen attach until it ends (xenos_screen) */
} XenosClient;


/* Also reads the kernel's XenosGPUSubmitWords (A1, decision 50): its value, at most kXenosCheckLimitWords; absent or below
   kXenosCheckMaxWords (a kernel without A1): kXenosCheckMaxWords, 4,096, which every XenosGPU takes. */
kern_return_t xenos_open(XenosClient *client);
/* The most words one xenos_submit may have on this kernel: 4,096 to 15,360. A client not opened by xenos_open: 4,096.
   0.0.6d11: a kernel with XenosGPUSubmitWordsFullScreenOnly publishes two numbers, XenosGPUSubmitWords for every client
   (7,680) and XenosGPUSubmitWordsFullScreen for the attached full-screen client (15,360). xenos_open reads both; while this
   client is attached full screen (from its attach by xenos_screen or xenos_fullscreen_attach until a detach, a status of 0,
   a present answering kIOReturnNotPermitted, or a submit above the first number refused while the status says 0) the
   answer is the second. Read it again after the attach and after the full screen ends: a client that keeps the attached number after the
   end has its larger submits refused (kIOReturnBadArgument, reason 0). Without the second property both are the first. */
uint32_t xenos_submit_words(const XenosClient *client);
/* The rule above, for a property found (1) or not (0) with its value; for tests. */
uint32_t xenos_submit_words_for(int found, long long value);
/* 0.0.6d11: the attached full-screen client's number by the same rule, never below plain (xenos_submit_words_for's
   answer for XenosGPUSubmitWords); not found: plain. For tests. */
uint32_t xenos_submit_words_fullscreen_for(int found, long long value, uint32_t plain);
/* 0.0.6d11: whether the client counts as attached full screen after a xenos_screen call (operation, argument, its answer
   and its value), from attached before it. For tests. */
uint32_t xenos_fullscreen_attached_after(uint32_t attached, uint32_t operation, uint32_t argument, kern_return_t kr,
                                         uint32_t value);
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
/* XenosGPU 0.0.6d6: the full-screen path (XenosGPU/src/XenosFullScreen.h), named calls over xenos_screen. Only with the
   test keys XenosGPUScreenTest and XenosGPUFullScreenTest, from root, or from a console user's process with the key
   XenosGPUFullScreenUser too. attach: flags 0 or XENOS_FULLSCREEN_COMPARE (the attach bit is added); out: the first back
   buffer's GPU address, a 1920 x 1080 tiled 32-bit ARGB surface (XENOS_2D_SCANOUT, 8 MiB). present: the fence of the frame
   drawn into the back buffer; returns once that frame is shown, with the next back buffer. kIOReturnNotPermitted once the
   full screen has ended (the watchdog: no present for 3 s), kIOReturnBusy while the way back runs: attach again after it.
   detach: the way back to the desktop. status: 0 the desktop, 1 attached, 2 the program's frame shown. */
#define XENOS_FULLSCREEN_ATTACH  1u
#define XENOS_FULLSCREEN_COMPARE 2u
kern_return_t xenos_fullscreen_attach(XenosClient *client, uint32_t flags, uint32_t *back);
kern_return_t xenos_fullscreen_present(XenosClient *client, uint32_t fence, uint32_t *next);
kern_return_t xenos_fullscreen_detach(XenosClient *client);
kern_return_t xenos_fullscreen_status(XenosClient *client, uint32_t *status);
kern_return_t xenos_pointer(XenosClient *client, uint32_t operation, uint32_t xy, uint32_t wh, uint32_t *value);
kern_return_t xenos_unmap(XenosClient *client, XenosBuffer *buffer);
kern_return_t xenos_free(XenosClient *client, XenosBuffer *buffer);      /* unmaps first */
/* Submits words already written at byte offset in buffer. reason and word explain a refusal. More words than
   xenos_submit_words: kIOReturnBadArgument with reason 0 and word 0, as the kernel answers it, but without a kernel call
   (so LastRefusal is not changed either). */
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
