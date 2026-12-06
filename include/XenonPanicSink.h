//
//  XenonPanicSink.h
//  Xbox 360 panic sinks
//
//  A panic sink is a driver function that sends the panic text off the console at panic time,
//  for example over Ethernet (CP-6, NW-4). XenonPE (XenonPlatform) keeps the list and calls each
//  sink once, after the panic record and the panic screen. The list is used only when the XenonPE
//  personality has XenonPanicSinks = true; the default boot does not call any sink.
//
//  Register from start(), when everything the sink uses is ready; unregister from stop(), before
//  anything it uses is freed. Call through an IOService pointer: IOPlatformExpert overrides only the
//  OSSymbol form of callPlatformFunction, which hides the C string form.
//    IOService *platform = getPlatform();
//    platform->callPlatformFunction(kXenonFuncPanicSinkRegister, false, (void *) function, refcon, NULL, NULL);
//    platform->callPlatformFunction(kXenonFuncPanicSinkUnregister, false, (void *) function, refcon, NULL, NULL);
//  Registration returns kIOReturnSuccess, kIOReturnNotReady (XenonPanicSinks is off) or
//  kIOReturnNoResources (no free slot).
//
//  At panic time a sink runs on the panicking processor with interrupts off. It takes no locks,
//  allocates nothing, does not log, does not sleep, and bounds every wait by the time base: at most
//  100 ms per frame and 500 ms in all (coordination/notes/network.md, 2026-12-06).
//
//  kXenonFuncPanicSinkTest calls the sinks with a sample text and kXenonPanicSinkFlagTest, from a
//  thread with interrupts on, without a panic (param1: extra flags passed through to the sinks).
//

#ifndef XenonPanicSink_h
#define XenonPanicSink_h

#define kXenonFuncPanicSinkRegister     "XenonPanicSinkRegister"
#define kXenonFuncPanicSinkUnregister   "XenonPanicSinkUnregister"
#define kXenonFuncPanicSinkTest         "XenonPanicSinkTest"

// Flags passed to a sink.
#define kXenonPanicSinkFlagTest         0x00000001

#define kXenonPanicSinkMax              4
#define kXenonPanicSinkTicksPerMs       50000     // the time base runs at 50 MHz

typedef void (*XenonPanicSinkFunction)(void *refcon, const char *text, UInt32 length,
                                       UInt32 ticksPerMs, UInt32 flags);

#endif
