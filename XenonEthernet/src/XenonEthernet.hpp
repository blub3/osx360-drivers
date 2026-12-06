//
//  XenonEthernet.hpp
//  Xbox 360 Ethernet controller driver
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#ifndef XenonEthernet_hpp
#define XenonEthernet_hpp

#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/IOInterruptEventSource.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/network/IOEthernetController.h>
#include <IOKit/network/IOEthernetInterface.h>
#include <IOKit/network/IOGatedOutputQueue.h>
#include <IOKit/network/IOMbufMemoryCursor.h>
#include <IOKit/pci/IOPCIDevice.h>

#include "XenonCommon.hpp"
#include "XenonPanicSink.h"
#include "XenonEthernet_Regs.hpp"

//
// Memory barriers for the descriptor rings (docs/smp-driver-audit.md, finding 6).
// The descriptors are in cacheable memory that the controller reads and writes by DMA.
// eieio orders stores to cacheable memory among themselves: descriptor words before
// the owner bit. sync orders all earlier storage accesses before all later ones: the
// descriptors in memory before an MMIO register write. The "memory" clobber also keeps
// the compiler from moving memory accesses across them.
//
static inline void XenonEthernetEieio(void) {
  __asm__ volatile("eieio" : : : "memory");
}
static inline void XenonEthernetSync(void) {
  __asm__ volatile("sync" : : : "memory");
}

//
// Medium types.
//
enum {
  kXenonMediumType10Half = 0,
  kXenonMediumType10Full,
  kXenonMediumType100Half,
  kXenonMediumType100Full,
  kXenonMediumTypeAuto,
  kXenonMediumTypeCount
};

//
// Events counted for tests. Each count is published as a registry property
// named "XenonEth<name>" and logged when it reaches a power of two.
//
enum {
  kXenonEthEventRxHalt = 0,     // Interrupt status bit RxHalt (BIT1) seen
  kXenonEthEventTxHalt,         // Interrupt status bit TxHalt (BIT0) seen; published at powers of two only
  kXenonEthEventRxNoBuffer,     // No mbuf for a received frame: frame dropped, buffer kept in the ring
  kXenonEthEventRxSetFailed,    // A receive buffer could not be described: old buffer kept in the ring
  kXenonEthEventRxRestart,      // Receiver restarted after RxHalt (key XenonEthernetRxRestart)
  kXenonEthEventTestStall,      // Test knob: receive work held back to fill the ring
  kXenonEthEventTestNoBuffer,   // Test knob: a frame sent down the no-mbuf path
  kXenonEthEventTestSetFailed,  // Test knob: a replaced buffer sent down the failed-set path
  kXenonEthEventLinkIrq,        // Interrupt status bit Link (BIT16) seen
  kXenonEthEventLinkDown,       // Link reported down to the networking family
  kXenonEthEventLinkUp,         // Link reported up to the networking family
  kXenonEthEventLinkWatchFound, // A link change found by the link watch, not by the interrupt (key XenonEthernetLinkWatch)
  kXenonEthEventTxKick,         // Transmitter told to look at its ring again after the link came up (same key)
  kXenonEthEventEnable,         // enable() succeeded
  kXenonEthEventStop,           // disable() stopped the controller and freed the rings (key XenonEthernetStopOnDisable)
  kXenonEthEventPanicCall,      // Panic sink called (key XenonEthernetPanicSink); published only after a test call
  kXenonEthEventPanicNotSent,   // Panic sink called while the controller was not enabled: nothing sent
  kXenonEthEventPanicFrameSent, // Panic text frame sent
  kXenonEthEventPanicFrameLost, // Panic text frame not sent in time (no free slot, or not sent within 100 ms)
  kXenonEthEventCount
};

//
// Test knobs (key XenonEthernetTestKnobs). Powers of two, so no division is needed.
//
#define kXenonEthTestFrameEvery     1024  // every 1024th received frame: no-mbuf path
#define kXenonEthTestStallEvery     4096  // every 4096th receive handling: hold it back...
#define kXenonEthTestStallMS        100   // ...for 100 ms

//
// Link watch (key XenonEthernetLinkWatch): the PHY's status is read this often, in case
// the controller's Link interrupt does not come on a cable event.
//
#define kXenonEthLinkWatchMS        1000

//
// Panic sink (key XenonEthernetPanicSink): frames for a panic's text, 1400 bytes of text each.
//
#define kXenonEthPanicFramesMax     4

//
// Descriptor transmit state.
//
typedef struct {
  mbuf_t  packet;
  UInt32  segmentCount;
} XenonEthernetTxDescState;

//
// Represents the Xbox 360 Ethernet controller driver.
//
class XenonEthernet : public IOEthernetController {
  OSDeclareDefaultStructors(XenonEthernet);
  XenonDeclareLogFunctions("eth");
  typedef IOEthernetController super;

public:
  // IOService overrides.
  bool start(IOService *provider);
  void stop(IOService *provider);
  void free(void);

  // IONetworkController overrides.
  IOReturn enable(IONetworkInterface *interface);
  IOReturn disable(IONetworkInterface *interface);
  bool configureInterface(IONetworkInterface *netif);
  UInt32 outputPacket(mbuf_t m, void *param);
  bool createWorkLoop(void);
  IOWorkLoop* getWorkLoop(void) const;
  IOOutputQueue* createOutputQueue(void);
  const OSString* newVendorString(void) const;
  const OSString* newModelString(void) const;

  // IOEthernetController overrides.
  IOReturn getHardwareAddress(IOEthernetAddress *addrP);

private:
  IOPCIDevice         *_pciParent;
  IOMemoryMap         *_mmioMap;
  volatile void       *_mmioMem;
  UInt32              _phyAddr;
  bool                _isEnabled;

  OSDictionary            *_mediumDict;
  IONetworkMedium         *_mediumTypes[kXenonMediumTypeCount];
  IOEthernetAddress       _macAddress;

  IOWorkLoop              *_workLoop;
  IOEthernetInterface     *_ethInterface;
  IOInterruptEventSource  *_intEventSource;

  // The interface's packet and error counts (IONetworkStats), which IONetworkInterface
  // hands to the BSD interface as changes since its last look; NULL if not found.
  IONetworkStats          *_netStats;

  // Transmit descriptors.
  XenonEthernetDescriptor     *_txDesc;
  IOBufferMemoryDescriptor    *_txDescBufferDesc;
  IOPhysicalAddress           _txDescPhysAddr;
  XenonEthernetTxDescState    _txDescStates[kXenonEthernetTxDescCount];
  UInt32                      _txReadIndex;
  UInt32                      _txWriteIndex;
  IOOutputQueue               *_txQueue;
  IOMbufLittleMemoryCursor    *_txCursor;

  // Receive descriptors.
  XenonEthernetDescriptor     *_rxDesc;
  IOBufferMemoryDescriptor    *_rxDescBufferDesc;
  IOPhysicalAddress           _rxDescPhysAddr;
  mbuf_t                      _rxPackets[kXenonEthernetRxDescCount];
  UInt32                      _rxIndex;
  IOMbufLittleMemoryCursor   *_rxCursor;

  // Event counts for tests.
  UInt32                      _events[kXenonEthEventCount];

  // Link state as last reported to the networking family.
  bool                        _linkReported;        // anything reported yet
  bool                        _linkUp;
  UInt32                      _linkMediumIndex;     // kXenonMediumType*, valid while up

  // Keys from the personality (Info.plist in the mkext), all off by default.
  bool                        _rxRestartEnabled;    // XenonEthernetRxRestart
  bool                        _testKnobsEnabled;    // XenonEthernetTestKnobs
  bool                        _linkWatchEnabled;    // XenonEthernetLinkWatch
  bool                        _stopOnDisable;       // XenonEthernetStopOnDisable
  bool                        _panicSinkEnabled;    // XenonEthernetPanicSink

  // Panic sink (key XenonEthernetPanicSink): frame buffers, physically contiguous.
  bool                        _panicSinkRegistered;
  IOBufferMemoryDescriptor    *_panicBufferDesc;
  UInt8                       *_panicBuffer;
  IOPhysicalAddress           _panicBufferPhys;

  // Link watch timer (key XenonEthernetLinkWatch), NULL without the key.
  IOTimerEventSource          *_linkTimer;

  // Test knob state.
  UInt32                      _testRxFrames;
  UInt32                      _testRxHandlings;
  bool                        _testSetFailPending;

  // Register read/writes.
  inline void writeReg8(UInt32 offset, UInt8 data) {
    *((volatile UInt8*)_mmioMem + offset) = data;
  }
  inline UInt8 readReg8(UInt32 offset) {
    return *((volatile UInt8*)_mmioMem + offset);
  }
  inline void writeReg16(UInt32 offset, UInt16 data) {
    OSWriteLittleInt16(_mmioMem, offset, data);
  }
  inline UInt16 readReg16(UInt32 offset) {
    return OSReadLittleInt16(_mmioMem, offset);
  }
  inline void writeReg32(UInt32 offset, UInt32 data) {
    OSWriteLittleInt32(_mmioMem, offset, data);
  }
  inline UInt32 readReg32(UInt32 offset) {
    return OSReadLittleInt32(_mmioMem, offset);
  }

  // Event counts.
  void publishEvent(UInt32 event);
  void countEvent(UInt32 event);
  void noteEvent(UInt32 event);

  // Hardware functions.
  void handleInterrupt(IOInterruptEventSource *intEventSource, int count);
  void handleLinkTimer(IOTimerEventSource *sender);
  void restartReceiver(void);
  void readMacAddress(IOEthernetAddress *macAddress);
  void writeMacAddress(IOEthernetAddress *macAddress);
  void softReset(void);
  void stopHardware(void);
  bool initHardware(void);

  // PHY functions.
  bool phyWriteWithAddr(UInt32 addr, UInt32 offset, UInt16 data);
  bool phyReadWithAddr(UInt32 addr, UInt32 offset, UInt16 *data);
  inline bool phyWrite(UInt32 offset, UInt16 data) {
    return phyWriteWithAddr(_phyAddr, offset, data);
  }
  inline bool phyRead(UInt32 offset, UInt16 *data) {
    return phyReadWithAddr(_phyAddr, offset, data);
  }
  bool phyProbe(void);
  bool phyReset(void);
  bool phyAddMedium(IOMediumType type, UInt32 speed, UInt32 index);
  bool phyGetSupportedMediums(void);
  UInt32 phyGetActiveMediumIndex(UInt16 phyStatus, UInt16 *anar, UInt16 *anlp);
  void phyReportLinkDown(void);
  void phyReportLinkUp(UInt32 mediumIndex, UInt16 phyStatus, UInt16 anar, UInt16 anlp);
  bool phyUpdateLinkStatus(void);

  // Transmit/receive functions.
  bool allocateTxRxBuffers(void);
  bool setRxDescriptorPacket(XenonEthernetDescriptor *desc, mbuf_t packet);
  bool initTransmitReceiveBuffers(void);
  void freeRingPackets(UInt32 *rxFreed, UInt32 *txFreed);

  // Panic sink.
  static void panicSinkEntry(void *refcon, const char *text, UInt32 length, UInt32 ticksPerMs, UInt32 flags);
  bool panicSinkStart(void);
  void panicSinkStop(void);
  static IOReturn panicSinkTestAction(void *target, void *text, void *length, void *ticksPerMs, void *sent);
  void panicSinkTest(const char *text, UInt32 length, UInt32 ticksPerMs);
  UInt32 panicBuildFrame(UInt8 *frame, UInt32 part, UInt32 parts, UInt32 tbUpper, UInt32 tbLower,
                         const char *text, UInt32 textLength);
  bool panicSendFrame(UInt32 bufferIndex, UInt32 frameLength, UInt32 ticksPerMs, UInt32 start);
  UInt32 panicSend(const char *text, UInt32 length, UInt32 ticksPerMs);
  UInt32 sendTxPacket(mbuf_t packet);
  void handleTxInterrupt(void);
  void handleRxInterrupt(void);
};

#endif
