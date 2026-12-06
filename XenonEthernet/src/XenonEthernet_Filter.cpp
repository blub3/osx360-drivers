//
//  XenonEthernet_Filter.cpp
//  Xbox 360 Ethernet controller driver: the receive filter (NW-3)
//
//  Tiger's IOEthernetController claims multicast and promiscuous filters for every driver
//  (getPacketFilters: 0x113), but its setMulticastMode() and setMulticastList() return
//  kIOReturnUnsupported. Without these overrides every multicast join (SIOCADDMULTI, e.g.
//  mDNSResponder's 224.0.0.251) fails, and the hash table stays 0 as softReset() left it:
//  the controller passes no multicast frame, so Bonjour cannot hear queries.
//
//  With the key XenonEthernetMulticast the driver keeps the family's multicast list in the
//  controller's 64-bit hash table, computed as Linux's sis190 driver does (the registers
//  are SiS 190's): bit = ether_crc(address) & 0x3F, ether_crc being the Ethernet CRC-32
//  shifted most significant bit first, starting from all ones, not inverted. Without the
//  key the family's calls go to IOEthernetController as before.
//
//  With the key XenonEthernetPromiscuous, setPromiscuousMode() (BPF, e.g. tcpdump without
//  -p) sets the receive MAC control's AcceptAllPhys bit and all 64 hash bits, as sis190
//  does, so the controller passes every frame on the wire; off, the state before comes back.
//
//  The family calls these methods through its gated command (the work loop's gate is
//  closed), so they never run alongside the interrupt handler. After every enable the
//  family sets its filters again (IOEthernetInterface::enableController), so enable()
//  only resets the state here to what initHardware() wrote.
//

#include "XenonEthernet.hpp"

#define kXenonEthernetCrcPolynomial   0x04C11DB7

//
// The hash table bit of a multicast address: the low 6 bits of the Ethernet CRC-32,
// computed most significant bit first over the bits in the order they are sent
// (least significant bit of each byte first).
//
static UInt32 multicastHashBit(const UInt8 *address) {
  UInt32 crc = 0xFFFFFFFF;

  for (UInt32 i = 0; i < kIOEthernetAddressSize; i++) {
    UInt32 byte = address[i];
    for (UInt32 bit = 0; bit < 8; bit++, byte >>= 1) {
      UInt32 top = crc >> 31;
      crc <<= 1;
      if ((top ^ (byte & 1)) != 0) {
        crc ^= kXenonEthernetCrcPolynomial;
      }
    }
  }
  return crc & 0x3F;
}

//
// Forgets the filter state: initHardware() has written the start value of the receive MAC
// control and softReset() has cleared the hash table. Called from enable().
//
void XenonEthernet::resetRxFilter(void) {
  _promiscuousActive = false;
  _multicastActive  = false;
  _multicastCount   = 0;
  _multicastHash[0] = 0;
  _multicastHash[1] = 0;
}

//
// Writes the receive filter state to the controller, if it is enabled, and publishes it
// (XenonEthMulticastAddresses, XenonEthMulticastHash: bits 32 to 63 in the upper half,
// XenonEthPromiscuous).
//
void XenonEthernet::writeRxFilter(void) {
  UInt16 rxMacControl = kXenonEthernetRegRxMacControlStart;
  UInt32 hash0        = 0;
  UInt32 hash1        = 0;

  if (_promiscuousActive) {
    rxMacControl |= kXenonEthernetRegRxMacControlAcceptAllPhys;
    hash0 = 0xFFFFFFFF;
    hash1 = 0xFFFFFFFF;
  } else if (_multicastActive) {
    hash0 = _multicastHash[0];
    hash1 = _multicastHash[1];
  }

  if (_isEnabled) {
    writeReg16(kXenonEthernetRegRxMacControl, rxMacControl);
    writeReg32(kXenonEthernetRegRxHashTable1, hash0);
    writeReg32(kXenonEthernetRegRxHashTable2, hash1);
  }

  setProperty("XenonEthMulticastAddresses", (unsigned long long) (_multicastActive ? _multicastCount : 0), 32);
  setProperty("XenonEthMulticastHash", (((unsigned long long) hash1) << 32) | hash0, 64);
  setProperty("XenonEthPromiscuous", _promiscuousActive);
}

//
// Turns the multicast filter on or off. Overrides IOEthernetController::setMulticastMode().
//
IOReturn XenonEthernet::setMulticastMode(bool active) {
  if (!_multicastEnabled) {
    return super::setMulticastMode(active);
  }

  _multicastActive = active;
  if (!active) {
    _multicastCount   = 0;
    _multicastHash[0] = 0;
    _multicastHash[1] = 0;
  }
  writeRxFilter();
  XESYSLOG("Multicast filter %s", active ? "on" : "off");
  return kIOReturnSuccess;
}

//
// Takes the family's whole multicast list (it sends all of it on every change).
// Overrides IOEthernetController::setMulticastList().
//
IOReturn XenonEthernet::setMulticastList(IOEthernetAddress *addrs, UInt32 count) {
  UInt32 hash[2] = { 0, 0 };

  if (!_multicastEnabled) {
    return super::setMulticastList(addrs, count);
  }

  for (UInt32 i = 0; (addrs != NULL) && (i < count); i++) {
    UInt32 bit = multicastHashBit(addrs[i].bytes);
    hash[bit >> 5] |= (1U << (bit & 31));
  }
  _multicastCount   = (addrs != NULL) ? count : 0;
  _multicastHash[0] = hash[0];
  _multicastHash[1] = hash[1];
  writeRxFilter();
  XESYSLOG("Multicast list: %u addresses, hash table 0x%08X 0x%08X", _multicastCount, hash[0], hash[1]);
  return kIOReturnSuccess;
}

//
// Turns promiscuous mode on or off. Overrides IOEthernetController::setPromiscuousMode().
//
IOReturn XenonEthernet::setPromiscuousMode(bool active) {
  if (!_promiscuousEnabled) {
    return super::setPromiscuousMode(active);
  }

  _promiscuousActive = active;
  writeRxFilter();
  XESYSLOG("Promiscuous mode %s", active ? "on" : "off");
  return kIOReturnSuccess;
}
