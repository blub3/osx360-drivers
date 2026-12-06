//
//  XenonEthernet_PanicSink.cpp
//  Xbox 360 Ethernet controller driver: a panic's text over the network (NW-4)
//
//  With the key XenonEthernetPanicSink the driver registers a panic sink with XenonPE
//  (include/XenonPanicSink.h; XenonPE calls it only with its own key XenonPanicSinks). At a
//  panic XenonPE calls the sink once, on the panicking processor with interrupts off. The
//  sink sends the text as UDP broadcasts from port 6666 to port 6666, at most 1400 bytes of
//  text per frame, each frame starting with a line "XPNC <part>/<parts> <time base>". The
//  frames go through the driver's own transmit ring, the way sendTxPacket() hands over a
//  packet, from buffers start() prepared. The sink takes no lock, allocates nothing, logs
//  nothing, calls nothing outside this driver, and bounds every wait by the time base:
//  50 ms for a free slot, 100 ms for a frame to go out, 500 ms in all
//  (coordination/notes/network.md, 2026-12-06 11:52).
//
//  With kXenonPanicSinkFlagTest (XenonPanicSinkTest: a thread, interrupts on, no panic)
//  the same code runs through executeCommand(), with the work loop's gate closed, so the
//  driver's own sending and
//  its interrupt handler never see the ring half changed; afterwards the counts are
//  published and one line is logged.
//

#include <IOKit/IOPlatformExpert.h>

#include "XenonEthernet.hpp"

#define kPanicTextPerFrame      1400                        // bytes of text per frame
#define kPanicFrameBufferSize   2048                        // one frame buffer, >= 14 + 20 + 8 + 27 + 1400
#define kPanicHeaderLength      (14 + 20 + 8)               // Ethernet, IPv4, UDP
#define kPanicUdpPort           6666
#define kPanicSlotWaitMs        50
#define kPanicFrameWaitMs       100
#define kPanicTotalMs           500
#define kPanicTxNext(index)     (((index) + 1) & (kXenonEthernetTxDescCount - 1))

//
// The time base: lower and upper 32 bits. Only differences of the lower half are used
// for the limits (it wraps after 85 s at 50 MHz; unsigned subtraction handles that).
//
static inline UInt32 panicTimeBase(void) {
  UInt32 tb;
  __asm__ volatile("mftb %0" : "=r" (tb));
  return tb;
}

static inline UInt32 panicTimeBaseUpper(void) {
  UInt32 tb;
  __asm__ volatile("mftbu %0" : "=r" (tb));
  return tb;
}

//
// Writes value as digits lowercase hexadecimal digits. Returns digits.
//
static UInt32 panicPutHex(UInt8 *p, UInt32 value, UInt32 digits) {
  for (UInt32 i = 0; i < digits; i++) {
    UInt32 nibble = (value >> ((digits - 1 - i) * 4)) & 0xF;
    p[i] = (UInt8) ((nibble < 10) ? ('0' + nibble) : ('a' + nibble - 10));
  }
  return digits;
}

//
// Entry point registered with XenonPE. A static member, so its address is a plain
// function pointer (XenonPanicSinkFunction).
//
void XenonEthernet::panicSinkEntry(void *refcon, const char *text, UInt32 length, UInt32 ticksPerMs, UInt32 flags) {
  XenonEthernet *me = (XenonEthernet *) refcon;

  if (me == NULL) {
    return;
  }
  if (flags & kXenonPanicSinkFlagTest) {
    me->panicSinkTest(text, length, ticksPerMs);
  } else {
    me->panicSend(text, length, ticksPerMs);
  }
}

//
// Makes the frame buffers and registers the sink. Called at the end of start(), only with
// the key XenonEthernetPanicSink.
//
bool XenonEthernet::panicSinkStart(void) {
  IOByteCount length;
  IOReturn    status;

  _panicBufferDesc = IOBufferMemoryDescriptor::withOptions(kIOMemoryPhysicallyContiguous,
    kXenonEthPanicFramesMax * kPanicFrameBufferSize, PAGE_SIZE);
  if (_panicBufferDesc == NULL) {
    XESYSLOG("Panic sink: no frame buffers; not registered");
    return false;
  }
  _panicBuffer     = (UInt8 *) _panicBufferDesc->getBytesNoCopy();
  _panicBufferPhys = _panicBufferDesc->getPhysicalSegment(0, &length);

  // Through IOService: IOPlatformExpert overrides only the OSSymbol form, which hides the
  // const char * form; IOService's makes the symbol and calls XenonPE's.
  status = ((IOService *) getPlatform())->callPlatformFunction(kXenonFuncPanicSinkRegister, false,
    (void *) &XenonEthernet::panicSinkEntry, (void *) this, (void *) NULL, (void *) NULL);
  _panicSinkRegistered = (status == kIOReturnSuccess);
  XESYSLOG("Panic sink %s (0x%X): UDP broadcast to port %u, at most %u frames of %u bytes of text, buffers at 0x%X",
    _panicSinkRegistered ? "registered" : "not registered", status, kPanicUdpPort,
    kXenonEthPanicFramesMax, kPanicTextPerFrame, _panicBufferPhys);
  return _panicSinkRegistered;
}

//
// Unregisters the sink, before anything it uses goes away. Called from stop().
//
void XenonEthernet::panicSinkStop(void) {
  if (_panicSinkRegistered) {
    ((IOService *) getPlatform())->callPlatformFunction(kXenonFuncPanicSinkUnregister, false,
      (void *) &XenonEthernet::panicSinkEntry, (void *) this, (void *) NULL, (void *) NULL);
    _panicSinkRegistered = false;
  }
}

//
// The test's sending, run by executeCommand() with the work loop's gate closed.
//
IOReturn XenonEthernet::panicSinkTestAction(void *target, void *text, void *length, void *ticksPerMs, void *sent) {
  XenonEthernet *me = (XenonEthernet *) target;

  *((UInt32 *) sent) = me->panicSend((const char *) text, *((UInt32 *) length), *((UInt32 *) ticksPerMs));
  return kIOReturnSuccess;
}

//
// XenonPanicSinkTest: the same sending with the work loop's gate closed, then the counts
// are published and logged (allowed here: a thread with interrupts on, not a panic).
//
void XenonEthernet::panicSinkTest(const char *text, UInt32 length, UInt32 ticksPerMs) {
  UInt32 sent = 0;

  executeCommand(this, &XenonEthernet::panicSinkTestAction, this, (void *) text, &length, &ticksPerMs, &sent);

  publishEvent(kXenonEthEventPanicCall);
  publishEvent(kXenonEthEventPanicNotSent);
  publishEvent(kXenonEthEventPanicFrameSent);
  publishEvent(kXenonEthEventPanicFrameLost);
  XESYSLOG("Panic sink test: %u bytes of text, %u frames sent (calls %u, frames sent %u, lost %u, not sent %u)",
    length, sent, _events[kXenonEthEventPanicCall], _events[kXenonEthEventPanicFrameSent],
    _events[kXenonEthEventPanicFrameLost], _events[kXenonEthEventPanicNotSent]);
}

//
// Builds one frame in frame: Ethernet broadcast from the console's MAC, IPv4 from 0.0.0.0
// (the driver does not know its address) to 255.255.255.255, TTL 64, header checksum
// computed; UDP 6666 to 6666 without a checksum (allowed over IPv4); the payload is the
// line "XPNC <part>/<parts> <time base, 16 hex digits>\n" and the part of the text.
// No checksum offload is asked of the controller. Returns the frame's length.
//
UInt32 XenonEthernet::panicBuildFrame(UInt8 *frame, UInt32 part, UInt32 parts, UInt32 tbUpper, UInt32 tbLower,
                                      const char *text, UInt32 textLength) {
  UInt8   *ip       = frame + 14;
  UInt8   *udp      = ip + 20;
  UInt8   *payload  = udp + 8;
  UInt32  n         = 0;
  UInt32  udpLength;
  UInt32  ipLength;
  UInt32  sum       = 0;

  payload[n++] = 'X';
  payload[n++] = 'P';
  payload[n++] = 'N';
  payload[n++] = 'C';
  payload[n++] = ' ';
  payload[n++] = (UInt8) ('0' + part);
  payload[n++] = '/';
  payload[n++] = (UInt8) ('0' + parts);
  payload[n++] = ' ';
  n += panicPutHex(payload + n, tbUpper, 8);
  n += panicPutHex(payload + n, tbLower, 8);
  payload[n++] = '\n';
  for (UInt32 i = 0; i < textLength; i++) {
    payload[n++] = (UInt8) text[i];
  }
  udpLength = 8 + n;
  ipLength  = 20 + udpLength;

  // Ethernet: broadcast, from the console's MAC, IPv4.
  for (UInt32 i = 0; i < 6; i++) {
    frame[i]     = 0xFF;
    frame[6 + i] = _macAddress.bytes[i];
  }
  frame[12] = 0x08;
  frame[13] = 0x00;

  // IPv4, 20 bytes, no options.
  ip[0]  = 0x45;
  ip[1]  = 0;
  ip[2]  = (UInt8) (ipLength >> 8);
  ip[3]  = (UInt8) ipLength;
  ip[4]  = 0;
  ip[5]  = (UInt8) part;
  ip[6]  = 0;
  ip[7]  = 0;
  ip[8]  = 64;
  ip[9]  = 17;
  ip[10] = 0;
  ip[11] = 0;
  for (UInt32 i = 12; i < 16; i++) {
    ip[i]     = 0x00;
    ip[i + 4] = 0xFF;
  }
  for (UInt32 i = 0; i < 20; i += 2) {
    sum += ((UInt32) ip[i] << 8) | ip[i + 1];
  }
  while (sum >> 16) {
    sum = (sum & 0xFFFF) + (sum >> 16);
  }
  sum = ~sum & 0xFFFF;
  ip[10] = (UInt8) (sum >> 8);
  ip[11] = (UInt8) sum;

  // UDP.
  udp[0] = (UInt8) (kPanicUdpPort >> 8);
  udp[1] = (UInt8) kPanicUdpPort;
  udp[2] = (UInt8) (kPanicUdpPort >> 8);
  udp[3] = (UInt8) kPanicUdpPort;
  udp[4] = (UInt8) (udpLength >> 8);
  udp[5] = (UInt8) udpLength;
  udp[6] = 0;
  udp[7] = 0;

  return 14 + ipLength;
}

//
// Hands one frame to the controller in the next slot of the driver's transmit ring, as
// sendTxPacket() does for a packet of one segment, and waits until the controller has
// sent it (it clears the owner bit). The slot is booked as a finished packet without an
// mbuf, so handleTxInterrupt() steps over it when the driver runs on (test). Returns true
// if the frame went out within the limits.
//
bool XenonEthernet::panicSendFrame(UInt32 bufferIndex, UInt32 frameLength, UInt32 ticksPerMs, UInt32 start) {
  UInt32                            slot  = _txWriteIndex & (kXenonEthernetTxDescCount - 1);
  volatile XenonEthernetDescriptor  *desc = &_txDesc[slot];
  UInt32                            owner = OSSwapHostToLittleInt32(kXenonEthernetTxFlagsOwner);
  UInt32                            length;
  UInt32                            t0;

  // The slot is free once the controller has cleared its owner bit.
  t0 = panicTimeBase();
  while (desc->flags & owner) {
    UInt32 now = panicTimeBase();
    if (((now - t0) > kPanicSlotWaitMs * ticksPerMs) || ((now - start) > kPanicTotalMs * ticksPerMs)) {
      return false;
    }
  }

  length = frameLength;
  if (slot == (kXenonEthernetTxDescCount - 1)) {
    length |= kXenonEthernetDescLengthEnd;
  }
  desc->flags         = 0;
  desc->address       = OSSwapHostToLittleInt32(_panicBufferPhys + (bufferIndex * kPanicFrameBufferSize));
  desc->length        = OSSwapHostToLittleInt32(length);
  desc->packetLength  = OSSwapHostToLittleInt32(frameLength);
  _txDescStates[slot].packet        = NULL;
  _txDescStates[slot].segmentCount  = 1;
  _txWriteIndex = kPanicTxNext(slot);

  // The frame and the descriptor's words in memory before the owner bit, everything
  // before the doorbell.
  XenonEthernetSync();
  desc->flags = OSSwapHostToLittleInt32(kXenonEthernetTxFlagsPad | kXenonEthernetTxFlagsCrc | kXenonEthernetTxFlagsDeferred
    | kXenonEthernetTxFlagsOwner | kXenonEthernetTxFlagsInterrupt);
  XenonEthernetSync();
  writeReg32(kXenonEthernetRegTxControl, readReg32(kXenonEthernetRegTxControl) | kXenonEthernetRegTxControlPoll);

  // Sent once the owner bit is clear again.
  t0 = panicTimeBase();
  while (desc->flags & owner) {
    UInt32 now = panicTimeBase();
    if (((now - t0) > kPanicFrameWaitMs * ticksPerMs) || ((now - start) > kPanicTotalMs * ticksPerMs)) {
      return false;
    }
  }
  return true;
}

//
// Sends the text in up to kXenonEthPanicFramesMax frames. Counts in _events[] only:
// publishing them would allocate. Returns the number of frames sent.
//
UInt32 XenonEthernet::panicSend(const char *text, UInt32 length, UInt32 ticksPerMs) {
  UInt32 start    = panicTimeBase();
  UInt32 tbUpper  = panicTimeBaseUpper();
  UInt32 parts;
  UInt32 sent     = 0;

  _events[kXenonEthEventPanicCall]++;
  if (ticksPerMs == 0) {
    ticksPerMs = kXenonPanicSinkTicksPerMs;
  }
  if (!_isEnabled || (_panicBuffer == NULL) || (_txDesc == NULL) || (text == NULL) || (length == 0)) {
    _events[kXenonEthEventPanicNotSent]++;
    return 0;
  }
  if (length > (kXenonEthPanicFramesMax * kPanicTextPerFrame)) {
    length = kXenonEthPanicFramesMax * kPanicTextPerFrame;
  }
  parts = (length + kPanicTextPerFrame - 1) / kPanicTextPerFrame;

  for (UInt32 part = 1; part <= parts; part++) {
    UInt32  offset      = (part - 1) * kPanicTextPerFrame;
    UInt32  partLength  = ((length - offset) > kPanicTextPerFrame) ? kPanicTextPerFrame : (length - offset);
    UInt8   *frame      = _panicBuffer + ((part - 1) * kPanicFrameBufferSize);
    UInt32  frameLength;

    frameLength = panicBuildFrame(frame, part, parts, tbUpper, start, text + offset, partLength);
    if (!panicSendFrame(part - 1, frameLength, ticksPerMs, start)) {
      _events[kXenonEthEventPanicFrameLost]++;
      break;
    }
    sent++;
    _events[kXenonEthEventPanicFrameSent]++;
  }
  return sent;
}
