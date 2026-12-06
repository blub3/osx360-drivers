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

  // With the key XenonEthernetStopOnDisable a disabled controller has no rings: an
  // interrupt already on its way when disable() stopped it finds nothing to do.
  if (_stopOnDisable && !_isEnabled) {
    return;
  }

  if (intStatus & kXenonEthernetIntLink) {
    countEvent(kXenonEthEventLinkIrq);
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
// Link watch (key XenonEthernetLinkWatch): reads the PHY's status every second while the
// controller is enabled. A change it reports is one the Link interrupt did not report.
// Runs on the work loop, like the interrupt handler.
//
void XenonEthernet::handleLinkTimer(IOTimerEventSource *sender) {
  if (!_isEnabled) {
    return;
  }
  if (phyUpdateLinkStatus()) {
    countEvent(kXenonEthEventLinkWatchFound);
  }
  _linkTimer->setTimeoutMS(kXenonEthLinkWatchMS);
}

//
// Restarts the receiver after a receive halt. Only with the key XenonEthernetRxRestart.
//
// What the halt means is not in the project's sources. Taken here: the receiver met a
// descriptor it does not own, which happens when all of the ring holds frames the
// driver has not taken yet. So every finished descriptor is given back first, and then
// the value that starts the receiver in initHardware() is written again. libxenon's
// driver writes the same value after every frame it sends, while it receives
// (libxenon/drivers/lwip/xenon/netif/enet.c). Register 0x1C (RxNext) is read before and
// after and logged with the driver's own position, to learn what the restart does.
//
void XenonEthernet::restartReceiver(void) {
  UInt32 rxNextBefore;
  UInt32 rxNextAfter;
  UInt32 count;

  handleRxInterrupt();

  rxNextBefore = readReg32(kXenonEthernetRegRxNext);
  XenonEthernetSync();
  writeReg32(kXenonEthernetRegRxControl, kXenonEthernetRegRxControlStart);
  rxNextAfter = readReg32(kXenonEthernetRegRxNext);

  noteEvent(kXenonEthEventRxRestart);
  count = _events[kXenonEthEventRxRestart];
  if ((count & (count - 1)) == 0) {
    XESYSLOG("RX restart %u: RxNext 0x%X before, 0x%X after; driver at 0x%X (index %u)",
      count, rxNextBefore, rxNextAfter, _rxDescPhysAddr + (_rxIndex * sizeof (XenonEthernetDescriptor)), _rxIndex);
  }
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
// Stops the controller for disable() (key XenonEthernetStopOnDisable): the reset of
// softReset() masks and acknowledges its interrupts and stops sending and receiving.
// Then a wait of 250 us, twice what a full frame takes at 100 Mbit/s (123 us), so that
// a transfer the controller had begun is over before its buffer is freed. Whether the
// reset ends a transfer at once is not known.
//
void XenonEthernet::stopHardware(void) {
  softReset();
  readReg32(kXenonEthernetRegRxControl);
  IODelay(250);
}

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
  writeReg16(kXenonEthernetRegRxMacControl, 0x0E38);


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
