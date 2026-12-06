//
//  XenonEthernet_PHY.cpp
//  Xbox 360 Ethernet controller driver
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#include "XenonEthernet.hpp"

#define MBPS(x)   (1000000 * (x))

//
// Writes a PHY register.
//
bool XenonEthernet::phyWriteWithAddr(UInt32 addr, UInt32 offset, UInt16 data) {
  UInt32 timeout = kXenonEthernetPhyTimeoutUS;

  writeReg32(kXenonEthernetRegPhy, (addr << kXenonEthernetRegPhyAddrShift)
    | (offset << kXenonEthernetRegPhyRegShift)
    | kXenonEthernetRegPhyRequest | kXenonEthernetRegPhyOpWrite
    | ((UInt32)data) << kXenonEthernetRegPhyDataShift);
  do {
    timeout--;
    IODelay(1);
  } while ((readReg32(kXenonEthernetRegPhy) & kXenonEthernetRegPhyRequest) && (timeout != 0));

  if (timeout == 0) {
    XESYSLOG("PHY write timeout");
  }

  return timeout != 0;
}

//
// Reads a PHY register.
//
bool XenonEthernet::phyReadWithAddr(UInt32 addr, UInt32 offset, UInt16 *data) {
  UInt32 timeout = kXenonEthernetPhyTimeoutUS;

  writeReg32(kXenonEthernetRegPhy, (addr << kXenonEthernetRegPhyAddrShift)
    | (offset << kXenonEthernetRegPhyRegShift)
    | kXenonEthernetRegPhyRequest | kXenonEthernetRegPhyOpRead);
  do {
    timeout--;
    IODelay(1);
  } while ((readReg32(kXenonEthernetRegPhy) & kXenonEthernetRegPhyRequest) && (timeout != 0));

  if (timeout == 0) {
    XESYSLOG("PHY read timeout");
    return false;
  }

  *data = (UInt16) (readReg32(kXenonEthernetRegPhy) >> kXenonEthernetRegPhyDataShift);
  return true;
}

//
// Probe and locate the PHY to use.
//
bool XenonEthernet::phyProbe(void) {
  UInt16 phyStatus;
  UInt16 phyId1;
  UInt16 phyId2;

  for (UInt32 addr = 0; addr <= kXenonEthernetPhyMaxAddr; addr++) {
    XEDBGLOG("Probing PHY addr %u", addr);
    if (!phyReadWithAddr(addr, kXenonEthernetPhyRegStatus, &phyStatus)) {
      continue;
    }
    if (!phyReadWithAddr(addr, kXenonEthernetPhyRegStatus, &phyStatus)) {
      continue;
    }

    if ((phyStatus != 0x0000) && (phyStatus != 0xFFFF)) {
      _phyAddr = addr;

      if (!phyRead(kXenonEthernetPhyRegId1, &phyId1) || !phyRead(kXenonEthernetPhyRegId2, &phyId2)) {
        return false;
      }

      XEDBGLOG("PHY %04X:%04X at addr %u", phyId1, phyId2, _phyAddr);
      return true;
    }
  }

  return false;
}

//
// Reset the PHY.
//
bool XenonEthernet::phyReset(void) {
  UInt16 phyControl;
  UInt32 timeout = kXenonEthernetPhyTimeoutUS;

  if (!phyRead(kXenonEthernetPhyRegControl, &phyControl)) {
    return false;
  }
  phyControl |= kXenonEthernetPhyRegControlReset;
  if (!phyWrite(kXenonEthernetPhyRegControl, phyControl)) {
    return false;
  }

  // Wait for bit to clear.
  do {
    timeout--;
    IODelay(1);
    if (!phyRead(kXenonEthernetPhyRegControl, &phyControl)) {
      return false;
    }
  } while ((phyControl & kXenonEthernetPhyRegControlReset) && (timeout != 0));

  return timeout != 0;
}

//
// Adds a medium to the list of supported mediums.
//
bool XenonEthernet::phyAddMedium(IOMediumType type, UInt32 speed, UInt32 index) {
  IONetworkMedium *medium;
  bool            result = false;

  XEDBGLOG("Adding medium type %u speed %u index %u", type, speed, index);
  medium = IONetworkMedium::medium(type, speed, 0, index);
  if (medium != NULL) {
    result = IONetworkMedium::addMedium(_mediumDict, medium);
    if (result) {
      _mediumTypes[index] = medium;
    }
    medium->release();
  }

  return result;
}

//
// Gets all supported mediums.
//
bool XenonEthernet::phyGetSupportedMediums(void) {
  UInt16 phyStatus;

  if (_mediumDict != NULL) {
    return true;
  }

  // Get the status bits.
  if (!phyRead(kXenonEthernetPhyRegStatus, &phyStatus)) {
    return false;
  }

  _mediumDict = OSDictionary::withCapacity(kXenonMediumTypeCount);
  if (_mediumDict == NULL) {
    return false;
  }

  // Populate the mediums.
  if (phyStatus & kXenonEthernetPhyRegStatusSupp10Half) {
    phyAddMedium(kIOMediumEthernet10BaseT | kIOMediumOptionHalfDuplex, MBPS(10), kXenonMediumType10Half);
  }
  if (phyStatus & kXenonEthernetPhyRegStatusSupp10Full) {
    phyAddMedium(kIOMediumEthernet10BaseT | kIOMediumOptionFullDuplex, MBPS(10), kXenonMediumType10Full);
  }
  if (phyStatus & kXenonEthernetPhyRegStatusSupp100Half) {
    phyAddMedium(kIOMediumEthernet100BaseTX | kIOMediumOptionHalfDuplex, MBPS(100), kXenonMediumType100Half);
  }
  if (phyStatus & kXenonEthernetPhyRegStatusSupp100Full) {
    phyAddMedium(kIOMediumEthernet100BaseTX | kIOMediumOptionFullDuplex, MBPS(100), kXenonMediumType100Full);
  }

  phyAddMedium(kIOMediumEthernetAuto, 0, kXenonMediumTypeAuto);
  return publishMediumDictionary(_mediumDict);
}

//
// Names of the medium types for the log, in the order of the medium type enum.
//
static const char *kXenonMediumNames[kXenonMediumTypeCount] = {
  "10 Mbit/s half duplex",
  "10 Mbit/s full duplex",
  "100 Mbit/s half duplex",
  "100 Mbit/s full duplex",
  "speed and duplex not known (no mode in common)"
};

//
// Gets the medium in use from what both ends advertise (ANAR, register 4, and the link
// partner's abilities, ANLP, register 5): the best mode both offer. Without a finished
// autonegotiation or a mode in common (a partner that does not negotiate, which the PHY
// then matches by parallel detection), the medium is not known: the auto medium.
// Returns kXenonMediumTypeCount if the PHY could not be read.
//
UInt32 XenonEthernet::phyGetActiveMediumIndex(UInt16 phyStatus, UInt16 *anar, UInt16 *anlp) {
  UInt16 common;

  if (!phyRead(kXenonEthernetPhyRegAnar, anar) || !phyRead(kXenonEthernetPhyRegAnlp, anlp)) {
    return kXenonMediumTypeCount;
  }
  common = *anar & *anlp;

  if (!(phyStatus & kXenonEthernetPhyRegStatusAutoNegComplete)) {
    return kXenonMediumTypeAuto;
  } else if (common & kXenonEthernetPhyRegAnar100Full) {
    return kXenonMediumType100Full;
  } else if (common & kXenonEthernetPhyRegAnar100Half) {
    return kXenonMediumType100Half;
  } else if (common & kXenonEthernetPhyRegAnar10Full) {
    return kXenonMediumType10Full;
  } else if (common & kXenonEthernetPhyRegAnar10Half) {
    return kXenonMediumType10Half;
  }
  return kXenonMediumTypeAuto;
}

//
// Reports the link down to the networking family, counts and logs it.
//
void XenonEthernet::phyReportLinkDown(void) {
  _linkReported = true;
  _linkUp       = false;
  setLinkStatus(kIONetworkLinkValid, NULL);
  countEvent(kXenonEthEventLinkDown);
  XESYSLOG("Link down (%u)", _events[kXenonEthEventLinkDown]);
}

//
// Reports the link up with its medium to the networking family, counts and logs it.
//
void XenonEthernet::phyReportLinkUp(UInt32 mediumIndex, UInt16 phyStatus, UInt16 anar, UInt16 anlp) {
  _linkReported    = true;
  _linkUp          = true;
  _linkMediumIndex = mediumIndex;
  setLinkStatus(kIONetworkLinkValid | kIONetworkLinkActive, _mediumTypes[mediumIndex]);
  countEvent(kXenonEthEventLinkUp);
  XESYSLOG("Link up (%u): %s; PHY status 0x%04X, ANAR 0x%04X, ANLP 0x%04X",
    _events[kXenonEthEventLinkUp], kXenonMediumNames[mediumIndex], phyStatus, anar, anlp);

  // With the link watch, the transmitter is told to look at its ring again and the
  // output queue is served: packets may wait from while the link was down (whether the
  // controller stops sending on a lost link is not known).
  if (_linkWatchEnabled && _isEnabled) {
    if (_txReadIndex != _txWriteIndex) {
      XenonEthernetSync();
      writeReg32(kXenonEthernetRegTxControl, readReg32(kXenonEthernetRegTxControl) | kXenonEthernetRegTxControlPoll);
      countEvent(kXenonEthEventTxKick);
    }
    _txQueue->service(IOBasicOutputQueue::kServiceAsync);
  }
}

//
// Reads the link state and reports a change to the networking family. The status
// register's link bit latches low (IEEE 802.3, clause 22): the first read shows whether
// the link dropped since the last read, the second shows the link as it is now. A drop
// that is over by the second read (the cable out and back between two looks) is
// reported as down and then up, so the system sees it (configd checks the address
// again when a link comes up). Returns true if anything was reported.
//
bool XenonEthernet::phyUpdateLinkStatus(void) {
  UInt16 latched;
  UInt16 phyStatus;
  UInt16 anar = 0;
  UInt16 anlp = 0;
  UInt32 mediumIndex;
  bool   dropped;

  if (!phyRead(kXenonEthernetPhyRegStatus, &latched) || !phyRead(kXenonEthernetPhyRegStatus, &phyStatus)) {
    return false;
  }

  if (!(phyStatus & kXenonEthernetPhyRegStatusLink)) {
    if (_linkReported && !_linkUp) {
      return false;
    }
    phyReportLinkDown();
    return true;
  }

  mediumIndex = phyGetActiveMediumIndex(phyStatus, &anar, &anlp);
  if (mediumIndex == kXenonMediumTypeCount) {
    return false;
  }
  dropped = !(latched & kXenonEthernetPhyRegStatusLink);
  if (_linkReported && _linkUp) {
    if (!dropped && (mediumIndex == _linkMediumIndex)) {
      return false;
    }
    if (dropped) {
      phyReportLinkDown();
    }
  }
  phyReportLinkUp(mediumIndex, phyStatus, anar, anlp);
  return true;
}
