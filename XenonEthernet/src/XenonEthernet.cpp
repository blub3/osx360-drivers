//
//  XenonEthernet.cpp
//  Xbox 360 Ethernet controller driver
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#include "XenonEthernet.hpp"

OSDefineMetaClassAndStructors(XenonEthernet, super);

//
// Registry property names of the event counts, in the order of the event enum.
//
static const char *kXenonEthEventNames[kXenonEthEventCount] = {
  "XenonEthRxHalt",
  "XenonEthTxHalt",
  "XenonEthRxNoBuffer",
  "XenonEthRxSetFailed",
  "XenonEthRxRestart",
  "XenonEthTestStall",
  "XenonEthTestNoBuffer",
  "XenonEthTestSetFailed",
  "XenonEthRxFull",
  "XenonEthRxLate",
  "XenonEthRxWatchKick"
};

//
// Publishes the current count of an event as a registry property.
//
void XenonEthernet::publishEvent(UInt32 event) {
  setProperty(kXenonEthEventNames[event], (unsigned long long) _events[event], 32);
}

//
// Counts an event. The count is published on every event, except TxHalt, which may
// come with every transmit and is published at powers of two only. Every event is
// logged when its count reaches a power of two, so a storm of events stays readable.
//
void XenonEthernet::noteEvent(UInt32 event) {
  UInt32  count       = ++_events[event];
  bool    powerOfTwo  = (count & (count - 1)) == 0;

  if (powerOfTwo || (event != kXenonEthEventTxHalt)) {
    publishEvent(event);
  }
  if (powerOfTwo) {
    XESYSLOG("%s %u", kXenonEthEventNames[event] + 8, count);
  }
}

//
// Performs driver startup.
// Overrides IOService::start().
//
bool XenonEthernet::start(IOService *provider) {
  XenonCheckDebugArgs();

  _pciParent = OSDynamicCast(IOPCIDevice, provider);
  if (_pciParent == NULL) {
    XESYSLOG("Provider is not IOPCIDevice");
    return false;
  }
  _pciParent->retain();

  // Keys of the test profile's mkext; all off by default.
  _rxRestartEnabled = (getProperty("XenonEthernetRxRestart") == kOSBooleanTrue);
  if (_rxRestartEnabled) {
    XESYSLOG("Receiver restart is on: after RxHalt, after a full ring, and a %u ms watchdog", kXenonEthRxWatchMS);
  }
  _testKnobsEnabled = (getProperty("XenonEthernetTestKnobs") == kOSBooleanTrue);
  if (_testKnobsEnabled) {
    XESYSLOG("Test knobs are on: every %u frames one no-mbuf drop and one failed set; every %u receive handlings a %u ms hold",
      kXenonEthTestFrameEvery, kXenonEthTestStallEvery, kXenonEthTestStallMS);
  }

  if (!super::start(provider)) {
    XESYSLOG("super::start() returned false");
    return false;
  }

  // Ensure PCI device is ready.
  _pciParent->setBusMasterEnable(true);
  _pciParent->setMemoryEnable(true);
  _pciParent->setIOEnable(false);

  // Map in MMIO registers.
  _mmioMap = _pciParent->mapDeviceMemoryWithRegister(kIOPCIConfigBaseAddress0);
  if (_mmioMap == NULL) {
    XESYSLOG("Failed to map Ethernet registers");
    return false;
  }

  _mmioMem = (volatile UInt8*) _mmioMap->getVirtualAddress();
  XEDBGLOG("Mapped Ethernet registers at 0x%X length 0x%X to %p", _mmioMap->getPhysicalAddress(),
    _mmioMap->getLength(), _mmioMem);

  _txQueue = getOutputQueue();
  if (_txQueue == NULL) {
    XESYSLOG("Failed to get output queue");
    return false;
  }
  _txQueue->retain();

  if (!allocateTxRxBuffers()) {
    XESYSLOG("Failed to allocate TX/RX buffers");
    return false;
  }

  _intEventSource = IOInterruptEventSource::interruptEventSource(this,
    OSMemberFunctionCast(IOInterruptEventSource::Action, this, &XenonEthernet::handleInterrupt), getProvider(), 0);
  if ((_intEventSource == NULL) || (getWorkLoop()->addEventSource(_intEventSource) != kIOReturnSuccess)) {
    XESYSLOG("Failed to create interrupt");
    return false;
  }
  _intEventSource->enable();

  // Receive watchdog, with the key XenonEthernetRxRestart only; armed in enable(). Without
  // it the driver works as before, so a failure here is logged and not fatal.
  if (_rxRestartEnabled) {
    _rxWatchTimer = IOTimerEventSource::timerEventSource(this,
      OSMemberFunctionCast(IOTimerEventSource::Action, this, &XenonEthernet::handleRxWatch));
    if ((_rxWatchTimer != NULL) && (getWorkLoop()->addEventSource(_rxWatchTimer) != kIOReturnSuccess)) {
      _rxWatchTimer->release();
      _rxWatchTimer = NULL;
    }
    if (_rxWatchTimer == NULL) {
      XESYSLOG("Failed to create the receive watchdog; going on without it");
    }
  }

  // Probe the PHY and get the supported mediums.
  if (!phyProbe() || !phyGetSupportedMediums()) {
    XESYSLOG("Failed to get PHY");
    return false;
  }

  // Get the MAC, this assumes it was left by Xell.
  readMacAddress(&_macAddress);
  XEDBGLOG("Current MAC address: %02X:%02X:%02X:%02X:%02X:%02X",
    _macAddress.bytes[0], _macAddress.bytes[1], _macAddress.bytes[2],
    _macAddress.bytes[3], _macAddress.bytes[4], _macAddress.bytes[5]);

  // Publish the event counts, all zero at start.
  for (UInt32 i = 0; i < kXenonEthEventCount; i++) {
    publishEvent(i);
  }

  // Configure the Ethernet interface.
  if (!attachInterface((IONetworkInterface **) &_ethInterface, false)) {
    XESYSLOG("Failed to attach interface");
    return false;
  }
  _ethInterface->registerService();

  XEDBGLOG("Started Xenon Ethernet controller");
  return true;
}

//
// Releases resources used by the driver.
// Overrides IOService::free().
//
void XenonEthernet::free(void) {
  if (_rxWatchTimer != NULL) {
    _rxWatchTimer->cancelTimeout();
    if (getWorkLoop() != NULL) {
      getWorkLoop()->removeEventSource(_rxWatchTimer);
    }
    _rxWatchTimer->release();
    _rxWatchTimer = NULL;
  }
  super::free();
}

//
// Called from IONetworkInterface to enable the network adapter for use.
// Overrides IONetworkController::enable(IONetworkInterface).
//
IOReturn XenonEthernet::enable(IONetworkInterface *interface) {
  XEDBGLOG("Enabling controller");

  if (_isEnabled) {
    return kIOReturnIOError;
  }

  if (!_pciParent->open(this)) {
    return kIOReturnIOError;
  }

  if (!initHardware()) {
    return kIOReturnIOError;
  }

  // Report the current link status.
  phyUpdateLinkStatus();

  _isEnabled = true;

  if (_rxWatchTimer != NULL) {
    _rxFramesAtTick = _rxFrames;
    _rxWatchTimer->setTimeoutMS(kXenonEthRxWatchMS);
  }

  XEDBGLOG("Enabled controller");
  return kIOReturnSuccess;
}

//
// Called from IONetworkInterface to disable the network adapter.
// Overrides IONetworkController::disable(IONetworkInterface).
//
IOReturn XenonEthernet::disable(IONetworkInterface *interface) {
  XEDBGLOG("Disabling controller");

  _isEnabled = false;
  if (_rxWatchTimer != NULL) {
    _rxWatchTimer->cancelTimeout();
  }

  return kIOReturnSuccess;
}

//
// Fetches the interface's statistics buffer. Tiger's IONetworkInterface takes the packet
// and error counts of the BSD interface (netstat -i) only from this buffer: at each
// flushInputQueue() it hands ifnet_input() the change of inputPackets, inputErrors and
// collisions, at each output the change of outputPackets and outputErrors. The bytes it
// counts itself. Without the buffer the driver still runs, uncounted.
// Overrides IONetworkController::configureInterface().
//
bool XenonEthernet::configureInterface(IONetworkInterface *netif) {
  IONetworkData *data;

  if (!super::configureInterface(netif)) {
    return false;
  }

  data = netif->getParameter(kIONetworkStatsKey);
  _netStats = (data != NULL) ? (IONetworkStats *) data->getBuffer() : NULL;
  if (_netStats == NULL) {
    XESYSLOG("No interface statistics buffer: packets are not counted");
  }
  return true;
}

//
// Creates a new IOWorkLoop instance. Called during IONetworkController::start().
// Overrides IONetworkController::createWorkLoop().
//
bool XenonEthernet::createWorkLoop(void) {
  _workLoop = IOWorkLoop::workLoop();
  return _workLoop != NULL;
}

//
// Gets this driver's IOWorkLoop instance.
// Overrides IONetworkController::getWorkLoop().
//
IOWorkLoop* XenonEthernet::getWorkLoop(void) const {
  return _workLoop;
}

//
// Creates a new IOGatedOutputQueue instance.
// Overrides IONetworkController::createOutputQueue().
//
IOOutputQueue* XenonEthernet::createOutputQueue(void) {
  return IOGatedOutputQueue::withTarget(this, getWorkLoop());
}

//
// Gets the vendor display string.
// Overrides IONetworkController::newVendorString().
//
const OSString* XenonEthernet::newVendorString(void) const {
  return OSString::withCString(kXenonEthernetVendorStr);
}

//
// Gets the model display string.
// Overrides IONetworkController::newModelString().
//
const OSString* XenonEthernet::newModelString(void) const {
  return OSString::withCString(kXenonEthernetModelStr);
}

//
// Transmits a packet.
// Overrides IONetworkController::outputPacket().
//
UInt32 XenonEthernet::outputPacket(mbuf_t m, void *param) {
  if (!_isEnabled) {
    freePacket(m);
    return kIOReturnOutputDropped;
  }

  return sendTxPacket(m);
}

//
// Gets the current MAC address of the network adapter.
// Overrides IOEthernetController::getHardwareAddress().
//
IOReturn XenonEthernet::getHardwareAddress(IOEthernetAddress *addrP) {
  bcopy(&_macAddress, addrP, sizeof (*addrP));
  return kIOReturnSuccess;
}
