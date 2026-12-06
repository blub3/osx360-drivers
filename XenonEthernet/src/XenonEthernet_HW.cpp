//
//  XenonEthernet_HW.cpp
//  Xbox 360 Ethernet controller driver
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#include "XenonEthernet.hpp"

//
// Interrupt handler.
//
void XenonEthernet::handleInterrupt(IOInterruptEventSource *intEventSource, int count) {
  UInt32 intStatus = readReg32(kXenonEthernetRegIntStatus);
  writeReg32(kXenonEthernetRegIntStatus, intStatus);

  // With the key XenonEthernetRxRestart, every status bit seen is published and logged
  // the first time, masked bits included, so a test learns what the hardware reports
  // around a stalled receiver.
  if (_rxRestartEnabled && ((intStatus & ~_intStatusSeen) != 0)) {
    _intStatusSeen |= intStatus;
    setProperty("XenonEthIntStatusSeen", (unsigned long long) _intStatusSeen, 32);
    XESYSLOG("Interrupt status bits seen so far: 0x%X", _intStatusSeen);
  }

  if (intStatus & kXenonEthernetIntLink) {
    phyUpdateLinkStatus();
  }

  // Both halt interrupts are unmasked in initHardware(). They are counted; nothing
  // else is done on them by default.
  if (intStatus & kXenonEthernetIntRxHalt) {
    noteEvent(kXenonEthEventRxHalt);
  }
  if (intStatus & kXenonEthernetIntTxHalt) {
    noteEvent(kXenonEthEventTxHalt);
  }

  if (intStatus & kXenonEthernetIntRxDone) {
    handleRxInterrupt();
  }
  if ((intStatus & kXenonEthernetIntRxHalt) && _rxRestartEnabled) {
    restartReceiver();
  }

  if (intStatus & kXenonEthernetIntTxDone) {
    handleTxInterrupt();
  }
}

//
// Restarts the receiver after a receive halt. Only with the key XenonEthernetRxRestart.
//
// What the halt means is not in the project's sources. Taken here: the receiver met a
// descriptor it does not own, which happens when all of the ring holds frames the
// driver has not taken yet. So every finished descriptor is given back first, and then
// the receiver is kicked.
//
void XenonEthernet::restartReceiver(void) {
  handleRxInterrupt();
  kickReceiver(kXenonEthEventRxRestart);
}

//
// Kicks the receiver: writes the value that starts it in initHardware() again. libxenon's
// driver writes the same value after every frame it sends, while it receives
// (libxenon/drivers/lwip/xenon/netif/enet.c), so the write is taken to be harmless to a
// running receiver. Only with the key XenonEthernetRxRestart. The event is counted, and
// at powers of two register 0x1C (RxNext) is logged from before and after the write with
// the driver's own position, to learn what the write does.
//
void XenonEthernet::kickReceiver(UInt32 event) {
  UInt32 rxNextBefore;
  UInt32 rxNextAfter;
  UInt32 count;

  rxNextBefore = readReg32(kXenonEthernetRegRxNext);
  XenonEthernetSync();
  writeReg32(kXenonEthernetRegRxControl, kXenonEthernetRegRxControlStart);
  rxNextAfter = readReg32(kXenonEthernetRegRxNext);

  noteEvent(event);
  count = _events[event];
  if ((count & (count - 1)) == 0) {
    XESYSLOG("RX kick (%s %u): RxNext 0x%X before, 0x%X after; driver at 0x%X (index %u)",
      (event == kXenonEthEventRxRestart) ? "RxHalt" : ((event == kXenonEthEventRxFull) ? "full ring" : "watchdog"),
      count, rxNextBefore, rxNextAfter, _rxDescPhysAddr + (_rxIndex * sizeof (XenonEthernetDescriptor)), _rxIndex);
  }
}

//
// Receive watchdog, every second while the controller is enabled. Only with the key
// XenonEthernetRxRestart. Runs on the work loop, so never at the same time as the
// interrupt handler.
//
// The nw1t test (2026-12-06) lost reception for good with no RxHalt: when the ring is
// full the receiver seems to stop without telling. If no frame was handled since the
// last tick, the watchdog handles any frames that wait (RxLate: an interrupt was late or
// lost) and kicks the receiver (RxWatchKick).
//
void XenonEthernet::handleRxWatch(IOTimerEventSource *sender) {
  if (!_isEnabled) {
    return;
  }

  if (_rxFrames == _rxFramesAtTick) {
    if (handleRxInterrupt() != 0) {
      noteEvent(kXenonEthEventRxLate);
    }
    kickReceiver(kXenonEthEventRxWatchKick);
  }
  _rxFramesAtTick = _rxFrames;

  _rxWatchTimer->setTimeoutMS(kXenonEthRxWatchMS);
}

//
// Reads the current MAC address from the hardware.
//
void XenonEthernet::readMacAddress(IOEthernetAddress *macAddress) {
  for (int i = 0; i < kIOEthernetAddressSize; i++) {
    macAddress->bytes[i] = readReg8(kXenonEthernetRegRxMacAddress + i);
  }
}

//
// Writes a MAC address to the hardware.
//
void XenonEthernet::writeMacAddress(IOEthernetAddress *macAddress) {
  for (int i = 0; i < kIOEthernetAddressSize; i++) {
    writeReg8(kXenonEthernetRegRxMacAddress + i, macAddress->bytes[i]);
  }
}

void XenonEthernet::softReset(void) {
  // Mask and ack all interrupts.
  writeReg32(kXenonEthernetRegIntMask, 0);
  writeReg32(kXenonEthernetRegIntStatus, 0xFFFFFFFF);

  // Perform reset.
  writeReg32(kXenonEthernetRegIntControl, kXenonEthernetIntReset);
  readReg32(kXenonEthernetRegIntControl);
  OSSynchronizeIO();
  writeReg32(kXenonEthernetRegIntControl, 0);

  // Ensure TX and RX are stopped.
  writeReg32(kXenonEthernetRegTxControl, 0x1A00);
  writeReg32(kXenonEthernetRegRxControl, 0x1A00);

  writeReg32(kXenonEthernetRegRxHashTable1, 0);
  writeReg32(kXenonEthernetRegRxHashTable2, 0);

  // Mask and ack all interrupts.
  writeReg32(kXenonEthernetRegIntMask, 0);
  writeReg32(kXenonEthernetRegIntStatus, 0xFFFFFFFF);

  // Clear the PHY.
  writeReg32(kXenonEthernetRegPhy, 0);
}

//
// Initialize the hardware.
//
bool XenonEthernet::initHardware(void) {
  // Soft reset.
  softReset();

  // Setup TX/RX.
  if (!initTransmitReceiveBuffers()) {
    return false;
  }

  writeMacAddress(&_macAddress);

  writeReg32(kXenonEthernetRegTxMacControl, 0x60);
  writeReg32(kXenonEthernetRegRxWakeOnLan, 0);
  writeReg32(kXenonEthernetRegRxWakeOnLanData, 0);



  writeReg16(kXenonEthernetRegRxMpsControl, 0x05F2);
  writeReg16(kXenonEthernetRegRxMacControl, kXenonEthernetRegRxMacControlStart);


  writeReg32(kXenonEthernetRegStationControl, 0x04001001);
  writeReg32(kXenonEthernetRegIntControl, 0x08550001);

  writeReg32(kXenonEthernetRegIntStatus, 0xFFFFFFFF);
  writeReg32(kXenonEthernetRegIntMask, kXenonEthernetIntLink | kXenonEthernetIntTxHalt | kXenonEthernetIntTxDone | kXenonEthernetIntRxHalt | kXenonEthernetIntRxDone);

  // Start transmit.
  writeReg32(kXenonEthernetRegTxControl, 0x1A00 | kXenonEthernetRegTxControlEnable);
  writeReg32(kXenonEthernetRegRxControl, kXenonEthernetRegRxControlStart);

  // Begin servicing packets.
  _txQueue->setCapacity(kXenonEthernetTxQueueLength);
  _txQueue->start();

  return true;
}
