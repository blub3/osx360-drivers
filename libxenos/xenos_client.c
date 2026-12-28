/*
 * xenos_client.c
 * libxenos: XenosGPU's GPU client from a Tiger program. See xenos_client.h.
 */

#include "xenos_client.h"
#include "XenosGPUProtocol.h"
#include "XenosCommandCheck.h"
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <string.h>

uint32_t xenos_submit_words_for(int found, long long value) {
  if (!found || value < kXenosCheckMaxWords) {
    return kXenosCheckMaxWords;
  }
  return value > kXenosCheckLimitWords ? kXenosCheckLimitWords : (uint32_t)value;
}

uint32_t xenos_submit_words_fullscreen_for(int found, long long value, uint32_t plain) {
  uint32_t words;
  if (!found) {
    return plain;
  }
  words = xenos_submit_words_for(found, value);
  return words < plain ? plain : words;
}

uint32_t xenos_submit_words(const XenosClient *client) {
  const uint32_t plain = xenos_submit_words_for(client->submitWords != 0, client->submitWords);
  if (client->fullScreenAttached && client->submitWordsFullScreen > plain) {
    return xenos_submit_words_for(1, client->submitWordsFullScreen);
  }
  return plain;
}

/* 0.0.6d11: the attach of the full screen (its argument's bit 0) sets it; a detach, a status of 0 (the desktop: nobody
   attached) and a present answering kIOReturnNotPermitted (the full screen has ended, the watchdog) clear it. */
uint32_t xenos_fullscreen_attached_after(uint32_t attached, uint32_t operation, uint32_t argument, kern_return_t kr,
                                         uint32_t value) {
  if (operation == kXenosGPUScreenAttach) {
    return (argument & XENOS_FULLSCREEN_ATTACH) != 0 && kr == KERN_SUCCESS ? 1 : attached;
  }
  if (operation == kXenosGPUScreenDetach) {
    return 0;
  }
  if (operation == kXenosGPUScreenStatus && kr == KERN_SUCCESS && value == 0) {
    return 0;
  }
  if (operation == kXenosGPUScreenPresent && kr == kIOReturnNotPermitted) {
    return 0;
  }
  return attached;
}

/* A number property of XenosGPU, as xenos_submit_words_for takes it. */
static int readNumber(io_service_t service, CFStringRef key, long long *value) {
  CFTypeRef property = IORegistryEntryCreateCFProperty(service, key, kCFAllocatorDefault, 0);
  int found = 0;
  *value = 0;
  if (property != NULL) {
    found = CFGetTypeID(property) == CFNumberGetTypeID() &&
            CFNumberGetValue((CFNumberRef)property, kCFNumberLongLongType, value);
    CFRelease(property);
  }
  return found;
}

/* XenosGPUSubmitWords and (0.0.6d11) XenosGPUSubmitWordsFullScreen, by the rules above. */
static void readSubmitWords(io_service_t service, XenosClient *client) {
  long long value = 0;
  int found = readNumber(service, CFSTR("XenosGPUSubmitWords"), &value);
  client->submitWords = xenos_submit_words_for(found, value);
  found = readNumber(service, CFSTR("XenosGPUSubmitWordsFullScreen"), &value);
  client->submitWordsFullScreen = xenos_submit_words_fullscreen_for(found, value, client->submitWords);
}

kern_return_t xenos_open(XenosClient *client) {
  memset(client, 0, sizeof(*client));
  io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenosGPU"));
  if (service == 0) {
    return kIOReturnNotFound;
  }
  kern_return_t kr = IOServiceOpen(service, mach_task_self(), kXenosGPUClientType, &client->connection);
  if (kr == KERN_SUCCESS) {
    readSubmitWords(service, client);
  }
  IOObjectRelease(service);
  if (kr != KERN_SUCCESS) {
    return kr;
  }
  vm_address_t address = 0;
  vm_size_t size = 0;
  kr = IOConnectMapMemory(client->connection, kXenosGPUFenceMemory, mach_task_self(), &address, &size,
                          kIOMapAnywhere);
  if (kr != KERN_SUCCESS) {
    IOServiceClose(client->connection);
    client->connection = 0;
    return kr;
  }
  client->fence = (volatile uint32_t *)address;
  return KERN_SUCCESS;
}

void xenos_close(XenosClient *client) {
  if (client->fence != NULL) {
    IOConnectUnmapMemory(client->connection, kXenosGPUFenceMemory, mach_task_self(), (vm_address_t)client->fence);
    client->fence = NULL;
  }
  if (client->connection != 0) {
    IOServiceClose(client->connection);
    client->connection = 0;
  }
}

double (*xenos_alloc_clock)(void) = NULL;
double xenos_alloc_split[2];

static kern_return_t allocate(XenosClient *client, uint32_t bytes, uint32_t flags, IOOptionBits cache, XenosBuffer *buffer) {
  double t0 = xenos_alloc_clock ? xenos_alloc_clock() : 0, t1;
  memset(buffer, 0, sizeof(*buffer));
  kern_return_t kr = IOConnectMethodScalarIScalarO(client->connection, kXenosGPUAllocate, 2, 3, bytes, flags,
                                                   &buffer->handle, &buffer->gpu, &buffer->size);
  t1 = xenos_alloc_clock ? xenos_alloc_clock() : 0;
  xenos_alloc_split[0] += t1 - t0;
  if (kr != KERN_SUCCESS) {
    return kr;
  }
  vm_address_t address = 0;
  vm_size_t size = 0;
  kr = IOConnectMapMemory(client->connection, buffer->handle, mach_task_self(), &address, &size, kIOMapAnywhere | cache);
  if (xenos_alloc_clock) xenos_alloc_split[1] += xenos_alloc_clock() - t1;
  if (kr != KERN_SUCCESS) {
    IOConnectMethodScalarIScalarO(client->connection, kXenosGPUFree, 1, 0, buffer->handle);
    return kr;
  }
  buffer->cpu = (volatile uint32_t *)address;
  return KERN_SUCCESS;
}

kern_return_t xenos_alloc(XenosClient *client, uint32_t bytes, XenosBuffer *buffer) {
  return allocate(client, bytes, 0, kIOMapDefaultCache, buffer);
}

kern_return_t xenos_alloc_readback(XenosClient *client, uint32_t bytes, int cached, XenosBuffer *buffer) {
  return allocate(client, bytes, cached ? kXenosGPUAllocateCachedReadback : 0,
                  cached ? kIOMapCopybackCache : kIOMapInhibitCache, buffer);
}

kern_return_t xenos_scanout_test(XenosClient *client, uint32_t operation, uint32_t fence) {
  return IOConnectMethodScalarIScalarO(client->connection, kXenosGPUScanoutTest, 2, 0, operation, fence);
}

kern_return_t xenos_screen(XenosClient *client, uint32_t operation, uint32_t argument, uint32_t *value) {
  uint32_t out = 0;
  kern_return_t kr = IOConnectMethodScalarIScalarO(client->connection, kXenosGPUScreen, 2, 1, operation, argument, &out);
  if (value != NULL) *value = out;
  client->fullScreenAttached = xenos_fullscreen_attached_after(client->fullScreenAttached, operation, argument, kr, out);
  return kr;
}

/* 0.0.6d6: the full-screen path (xenos_client.h). */
kern_return_t xenos_fullscreen_attach(XenosClient *client, uint32_t flags, uint32_t *back) {
  return xenos_screen(client, kXenosGPUScreenAttach, XENOS_FULLSCREEN_ATTACH | (flags & XENOS_FULLSCREEN_COMPARE), back);
}

kern_return_t xenos_fullscreen_present(XenosClient *client, uint32_t fence, uint32_t *next) {
  return xenos_screen(client, kXenosGPUScreenPresent, fence, next);
}

kern_return_t xenos_fullscreen_detach(XenosClient *client) {
  return xenos_screen(client, kXenosGPUScreenDetach, 0, NULL);
}

kern_return_t xenos_fullscreen_status(XenosClient *client, uint32_t *status) {
  return xenos_screen(client, kXenosGPUScreenStatus, 0, status);
}

/* b07: the pointer hold (XenosGPUProtocol.h); area as x << 16 | y (signed 16 bits each) and w << 16 | h. */
kern_return_t xenos_pointer(XenosClient *client, uint32_t operation, uint32_t xy, uint32_t wh, uint32_t *value) {
  uint32_t out = 0;
  kern_return_t kr = IOConnectMethodScalarIScalarO(client->connection, kXenosGPUPointer, 3, 1, operation, xy, wh, &out);
  if (value != NULL) *value = out;
  return kr;
}

kern_return_t xenos_unmap(XenosClient *client, XenosBuffer *buffer) {
  if (buffer->cpu == NULL) {
    return KERN_SUCCESS;
  }
  kern_return_t kr = IOConnectUnmapMemory(client->connection, buffer->handle, mach_task_self(),
                                          (vm_address_t)buffer->cpu);
  buffer->cpu = NULL;
  return kr;
}

kern_return_t xenos_free(XenosClient *client, XenosBuffer *buffer) {
  xenos_unmap(client, buffer);
  return IOConnectMethodScalarIScalarO(client->connection, kXenosGPUFree, 1, 0, buffer->handle);
}

kern_return_t xenos_submit(XenosClient *client, const XenosBuffer *buffer, uint32_t offset, uint32_t words,
                           uint32_t *sequence, uint32_t *reason, uint32_t *word) {
  *sequence = *reason = *word = 0;
  if (words > xenos_submit_words(client)) {
    return kIOReturnBadArgument;     /* A1: refused before the kernel, as the kernel would refuse it (reason 0) */
  }
  kern_return_t kr = IOConnectMethodScalarIScalarO(client->connection, kXenosGPUSubmit, 3, 3, buffer->handle, offset,
                                                  words, sequence, reason, word);
  /* 0.0.6d11: refused above everyone's number while this client counted as attached. The check refuses with the same
     answer, so ask the status: 0 (nobody attached) means the full screen ended without a call of this client's, and
     xenos_screen clears the mark; from then on the plain number. */
  if (kr == kIOReturnBadArgument && client->fullScreenAttached &&
      words > xenos_submit_words_for(client->submitWords != 0, client->submitWords)) {
    uint32_t status = 9;
    xenos_screen(client, kXenosGPUScreenStatus, 0, &status);
  }
  return kr;
}

kern_return_t xenos_last_refusal(XenosClient *client, uint32_t *reason, uint32_t *word, uint32_t *detail) {
  return IOConnectMethodScalarIScalarO(client->connection, kXenosGPULastRefusal, 0, 3, reason, word, detail);
}

static int xenos_wait_once(void *user, uint32_t sequence, uint32_t timeoutMS, uint32_t *completed, uint32_t *elapsedUS) {
  return IOConnectMethodScalarIScalarO(((XenosClient *)user)->connection, kXenosGPUWait, 2, 2, sequence, timeoutMS,
                                       completed, elapsedUS);
}

/* This process's clock in microseconds (mach_absolute_time, monotonic). Converted in two parts, so that no product
   overflows whatever numer and denom the kernel gives (ticks / denom * numer is nanoseconds whole, the rest below one). */
static uint64_t xenos_now_us(void) {
  static mach_timebase_info_data_t base;
  uint64_t ticks;
  if (base.denom == 0 && mach_timebase_info(&base) != KERN_SUCCESS) return 0;
  if (base.denom == 0) return 0;
  ticks = mach_absolute_time();
  return (ticks / base.denom * base.numer + ticks % base.denom * base.numer / base.denom) / 1000;
}

/* Decision 67: waits again after a signal (kIOReturnAborted from XenosGPU 0.0.6d7 on) for the rest of timeoutMS
   (xenos_types.h, xenos_wait_again). */
kern_return_t xenos_wait(XenosClient *client, uint32_t sequence, uint32_t timeoutMS, uint32_t *completed,
                         uint32_t *elapsedUS) {
  return (kern_return_t)xenos_wait_again(client, xenos_wait_once, xenos_now_us, sequence, timeoutMS, completed,
                                         elapsedUS);
}

kern_return_t xenos_status(XenosClient *client, uint32_t *lost, uint32_t *frames, uint32_t *completed) {
  return IOConnectMethodScalarIScalarO(client->connection, kXenosGPUStatus, 0, 3, lost, frames, completed);
}

kern_return_t xenos_heap(XenosClient *client, uint32_t *heap, uint32_t *free, uint32_t *allocations,
                         uint32_t *largest) {
  return IOConnectMethodScalarIScalarO(client->connection, kXenosGPUHeapStatistics, 0, 4, heap, free,
                                       allocations, largest);
}
