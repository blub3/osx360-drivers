/*
 * xenos_backend_tiger.c
 * libxenos: the XenosGPU backend. See xenos_backend_tiger.h.
 */

#include "xenos_backend_tiger.h"

XenosResult xenos_result_from_kernel(kern_return_t kr) {
  switch (kr) {
    case KERN_SUCCESS: return XENOS_OK;
    case kIOReturnNoMemory: return XENOS_ERROR_MEMORY;
    case kIOReturnNotResponding: return XENOS_ERROR_LOST;
    case kIOReturnTimeout: return XENOS_ERROR_TIMEOUT;
    case kIOReturnBusy: return XENOS_ERROR_BUSY;
    default: return XENOS_ERROR_DRIVER;
  }
}

static XenosResult backendAlloc(void *user, uint32_t bytes, XenosBuffer *buffer) {
  return xenos_result_from_kernel(xenos_alloc((XenosClient *)user, bytes, buffer));
}

static XenosResult backendFree(void *user, XenosBuffer *buffer) {
  return xenos_result_from_kernel(xenos_free((XenosClient *)user, buffer));
}

static XenosResult backendSubmit(void *user, const XenosBuffer *buffer, uint32_t offset, uint32_t words,
                                 uint32_t *fence, XenosRefusal *refusal) {
  XenosClient *client = (XenosClient *)user;
  uint32_t reason = 0, word = 0, detail = 0;
  kern_return_t kr = xenos_submit(client, buffer, offset, words, fence, &reason, &word);
  if (kr == kIOReturnBadArgument) {
    /* The driver returns the same code for a bad handle, offset or count as for a refusal: ask. */
    if (xenos_last_refusal(client, &reason, &word, &detail) == KERN_SUCCESS && reason != 0) {
      refusal->reason = reason;
      refusal->word = word;
      refusal->detail = detail;
      return XENOS_ERROR_REFUSED;
    }
  }
  return xenos_result_from_kernel(kr);
}

static XenosResult backendWait(void *user, uint32_t fence, uint32_t milliseconds) {
  uint32_t completed = 0, elapsed = 0;
  return xenos_result_from_kernel(xenos_wait((XenosClient *)user, fence, milliseconds, &completed, &elapsed));
}

static uint32_t backendCompleted(void *user) {
  return ((XenosClient *)user)->fence[0];
}

void xenos_backend_tiger(XenosBackend *backend, XenosClient *client) {
  backend->user = client;
  backend->alloc = backendAlloc;
  backend->free = backendFree;
  backend->submit = backendSubmit;
  backend->wait = backendWait;
  backend->completed = backendCompleted;
}
