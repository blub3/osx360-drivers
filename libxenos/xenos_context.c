/*
 * xenos_context.c
 * libxenos: GPU contexts. See xenos_context.h.
 */

#include "xenos_context.h"
#include "XenosCommandCheck.h"

const char *xenos_result_name(XenosResult result) {
  static const char *const names[] = { "ok", "no memory", "too many commands", "refused", "timeout", "GPU lost",
                                       "busy", "wrong state", "driver error" };
  return (unsigned)result < sizeof names / sizeof names[0] ? names[result] : "?";
}

static XenosResult fail(XenosContext *context, XenosResult result) {
  context->lastError = result;
  if (result == XENOS_ERROR_LOST) context->lost = 1;
  return result;
}

XenosResult xenos_context_init(XenosContext *context, const XenosBackend *backend) {
  unsigned char *bytes = (unsigned char *)context;
  for (uint32_t i = 0; i < sizeof *context; i++) bytes[i] = 0;
  context->backend = *backend;
  return fail(context, backend->alloc(backend->user, XENOS_CONTEXT_SLOTS * XENOS_CONTEXT_SLOT_BYTES,
                                      &context->commands));
}

void xenos_context_precheck(XenosContext *context, uint32_t displayWidth, uint32_t displayHeight) {
  context->checkWidth = displayWidth;
  context->checkHeight = displayHeight;
}

/* The fence counter wraps: compare by distance. */
static int reached(uint32_t completed, uint32_t fence) {
  return (int32_t)(completed - fence) >= 0;
}

int xenos_fence_done(const XenosContext *context, uint32_t fence) {
  return reached(context->backend.completed(context->backend.user), fence);
}

XenosResult xenos_context_wait(XenosContext *context, uint32_t fence, uint32_t milliseconds) {
  if (xenos_fence_done(context, fence)) return XENOS_OK;
  if (context->lost) return fail(context, XENOS_ERROR_LOST);
  return fail(context, context->backend.wait(context->backend.user, fence, milliseconds));
}

XenosResult xenos_context_finish(XenosContext *context) {
  return context->submitted ? xenos_context_wait(context, context->lastFence, XENOS_CONTEXT_WAIT_MS) : XENOS_OK;
}

uint32_t xenos_context_collect(XenosContext *context) {
  uint32_t remaining = 0;
  for (uint32_t i = 0; i < XENOS_CONTEXT_PENDING; i++) {
    if (!context->pending[i].used) continue;
    /* Released before any batch was submitted: nothing to wait for. */
    if (context->pending[i].fenced && !xenos_fence_done(context, context->pending[i].fence)) {
      remaining++;
      continue;
    }
    if (context->backend.free(context->backend.user, &context->pending[i].buffer) != XENOS_OK) {
      remaining++;                         /* still held by the driver: try again later */
      continue;
    }
    context->pending[i].used = 0;
  }
  return remaining;
}

XenosResult xenos_buffer_create(XenosContext *context, uint32_t bytes, XenosBuffer *buffer) {
  uint32_t entry = 0;
  while (entry < XENOS_CONTEXT_BUFFERS && context->buffers[entry].handle != 0) entry++;
  if (entry == XENOS_CONTEXT_BUFFERS) return fail(context, XENOS_ERROR_MEMORY);
  XenosResult result = context->backend.alloc(context->backend.user, bytes, buffer);
  if (result == XENOS_ERROR_MEMORY && xenos_context_collect(context) == 0) {
    /* Nothing was pending any more: what collect freed may be enough for another try. */
    result = context->backend.alloc(context->backend.user, bytes, buffer);
  }
  if (result == XENOS_OK) context->buffers[entry] = *buffer;
  return fail(context, result);
}

XenosResult xenos_buffer_release(XenosContext *context, XenosBuffer *buffer) {
  uint32_t live = 0;
  while (live < XENOS_CONTEXT_BUFFERS && (buffer->handle == 0 || context->buffers[live].handle != buffer->handle)) live++;
  if (live == XENOS_CONTEXT_BUFFERS) return fail(context, XENOS_ERROR_STATE);
  if (context->recording) return fail(context, XENOS_ERROR_STATE);   /* the batch may use it */
  uint32_t entry = 0;
  while (entry < XENOS_CONTEXT_PENDING && context->pending[entry].used) entry++;
  if (entry == XENOS_CONTEXT_PENDING) {
    /* Table full: wait for the GPU, then make room. */
    XenosResult result = xenos_context_finish(context);
    if (result != XENOS_OK) return result;
    xenos_context_collect(context);
    entry = 0;
    while (entry < XENOS_CONTEXT_PENDING && context->pending[entry].used) entry++;
    if (entry == XENOS_CONTEXT_PENDING) return fail(context, XENOS_ERROR_MEMORY);
  }
  context->pending[entry].buffer = context->buffers[live];
  context->pending[entry].fence = context->lastFence;
  context->pending[entry].fenced = context->submitted;
  context->pending[entry].used = 1;
  context->buffers[live].handle = 0;
  buffer->handle = 0;
  buffer->cpu = 0;
  xenos_context_collect(context);
  return XENOS_OK;
}

XenosCmd *xenos_begin(XenosContext *context) {
  if (context->recording) {
    fail(context, XENOS_ERROR_STATE);
    return 0;
  }
  if (context->lost) {
    fail(context, XENOS_ERROR_LOST);
    return 0;
  }
  uint32_t slot = context->slot;
  if (context->slotUsed[slot]) {
    XenosResult result = xenos_context_wait(context, context->slotFence[slot], XENOS_CONTEXT_WAIT_MS);
    if (result != XENOS_OK) return 0;
    context->slotUsed[slot] = 0;
  }
  xenos_context_collect(context);
  xenos_cmd_init(&context->cmd, (uint32_t *)(context->commands.cpu + slot * XENOS_CONTEXT_SLOT_BYTES / 4),
                 XENOS_CONTEXT_SLOT_WORDS);
  context->recording = 1;
  context->lastError = XENOS_OK;
  return &context->cmd;
}

void xenos_abandon(XenosContext *context) {
  context->recording = 0;
}

static XenosResult precheck(XenosContext *context) {
  static uint32_t words[XENOS_CONTEXT_SLOT_WORDS];
  static XenosCheckRegion regions[XENOS_CONTEXT_BUFFERS + 1];
  static uint8_t used[XENOS_CONTEXT_BUFFERS + 1];
  XenosCheckContext check;
  XenosCheckResult result;
  uint32_t count = 0;
  regions[count].base = context->commands.gpu;
  regions[count++].size = context->commands.size;
  for (uint32_t i = 0; i < XENOS_CONTEXT_BUFFERS; i++) {
    if (context->buffers[i].handle == 0) continue;
    regions[count].base = context->buffers[i].gpu;
    regions[count++].size = context->buffers[i].size;
  }
  for (uint32_t i = 0; i < context->cmd.count; i++) words[i] = context->cmd.words[i];
  check.displayWidth = context->checkWidth;
  check.displayHeight = context->checkHeight;
  check.regions = regions;
  check.regionCount = count;
  check.used = used;
  if (xenosCheckCommands(words, context->cmd.count, &check, &result) == kXenosCheckOK) return XENOS_OK;
  context->refusal.reason = result.reason;
  context->refusal.word = result.word;
  context->refusal.detail = result.detail;
  return XENOS_ERROR_REFUSED;
}

XenosResult xenos_submit_batch(XenosContext *context, uint32_t *fence) {
  if (!context->recording) return fail(context, XENOS_ERROR_STATE);
  context->recording = 0;
  if (context->cmd.overflow) return fail(context, XENOS_ERROR_OVERFLOW);
  if (context->cmd.count == 0) return fail(context, XENOS_ERROR_STATE);
  context->refusal.reason = context->refusal.word = context->refusal.detail = 0;
  if (context->checkWidth != 0) {
    XenosResult checked = precheck(context);
    if (checked != XENOS_OK) return fail(context, checked);
  }
  uint32_t sequence = 0;
  XenosResult result = context->backend.submit(context->backend.user, &context->commands,
                                               context->slot * XENOS_CONTEXT_SLOT_BYTES, context->cmd.count, &sequence,
                                               &context->refusal);
  if (result != XENOS_OK) return fail(context, result);
  context->slotFence[context->slot] = sequence;
  context->slotUsed[context->slot] = 1;
  context->slot = (context->slot + 1) % XENOS_CONTEXT_SLOTS;
  context->lastFence = sequence;
  context->submitted = 1;
  if (fence != 0) *fence = sequence;
  return fail(context, XENOS_OK);
}

XenosResult xenos_context_destroy(XenosContext *context) {
  XenosResult first = XENOS_OK;
  context->recording = 0;
  if (context->submitted) first = xenos_context_finish(context);
  xenos_context_collect(context);
  for (uint32_t i = 0; i < XENOS_CONTEXT_PENDING; i++) {
    if (!context->pending[i].used) continue;
    XenosResult result = context->backend.free(context->backend.user, &context->pending[i].buffer);
    if (result == XENOS_OK) context->pending[i].used = 0;
    if (first == XENOS_OK) first = result;
  }
  for (uint32_t i = 0; i < XENOS_CONTEXT_BUFFERS; i++) {
    if (context->buffers[i].handle == 0) continue;
    XenosResult result = context->backend.free(context->backend.user, &context->buffers[i]);
    if (result == XENOS_OK) context->buffers[i].handle = 0;
    if (first == XENOS_OK) first = result;
  }
  if (context->commands.handle != 0) {
    XenosResult result = context->backend.free(context->backend.user, &context->commands);
    if (result == XENOS_OK) context->commands.handle = 0;
    if (first == XENOS_OK) first = result;
  }
  return first;
}
