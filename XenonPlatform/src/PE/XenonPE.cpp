//
//  XenonPE.cpp
//  Xbox 360 platform expert
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#include <ppc/proc_reg.h>
#include <IOKit/pwr_mgt/RootDomain.h>
#include <IOKit/platform/ApplePlatformExpert.h>
#include <IOKit/IODeviceTreeSupport.h>

#include "XenonPE.hpp"
#include "XenonCPU.hpp"
#include "XenonSMP.hpp"
#include "xenon_uuid.h"

OSDefineMetaClassAndStructors(XenonPE, super);

//
// The power tree by nub (key XenonPMTreeByNub in the XenonPE personality, off by default).
// The base IOPlatformExpert::PMRegisterDevice() adds every device to the root domain and ignores the nub
// (xnu-792.24.17 and xnu-1228.15.4). Leopard's IOUSBFamily (IOUSBControllerV3) lowers its controller to
// LowPower and relies on the root hub, joined with _bus->joinPMtree(), being the controller's power child,
// as the Mac platform experts arrange it. With the key, a device goes under its nub whenever the nub is
// in the power plane, else under the root domain as before. gIOPowerPlane is resolved at run time
// (no kext in the archives imports it).
//
static bool   sPMTreeByNub       = false;
static UInt32 sPowerPlaneSymbol  = 0;
static UInt32 sPMByNubCount      = 0;
static UInt32 sPMByRootCount     = 0;

static bool nameHasUSB(const char *name) {
  if (name == NULL) {
    return false;
  }
  for (; name[0] != '\0'; name++) {
    if ((name[0] == 'U') && (name[1] == 'S') && (name[2] == 'B')) {
      return true;
    }
  }
  return false;
}

#define kMolStdMachineType	1
#define kChipSetTypeMol		170

//
// Performs the platform expert startup.
// Overrides IOService::start().
//
bool XenonPE::start(IOService *provider) {
  IOService       *service;
  IOPMrootDomain  *pmRootDomain;

  XenonCheckDebugArgs();
  XEDBGLOG("Initializing Xenon platform expert");

  if (!mapGPU()) {
    return false;
  }
  startFramebuffer();

  if (!initPatcher()) {
    XESYSLOG("Failed to initialize patcher");
    refreshFramebuffer();
    return false;
  }

  setupSMP();
  setupPanicAndHeap();

  if (getProperty("XenonPMTreeByNub") == kOSBooleanTrue) {
    sPowerPlaneSymbol = resolveKernelSymbolExact("_gIOPowerPlane");
    sPMTreeByNub      = (sPowerPlaneSymbol != 0);
    XESYSLOG("Power tree by nub %s (gIOPowerPlane at 0x%08lx)", sPMTreeByNub ? "on" : "off: gIOPowerPlane not found",
             (unsigned long) sPowerPlaneSymbol);
  }

  setChipSetType(kChipSetTypeMol);
  setMachineType(kMolStdMachineType);
  setBootROMType(kBootROMTypeNewWorld);

  _pePMFeatures     = kStdDesktopPMFeatures;
  _pePrivPMFeatures = kStdDesktopPrivPMFeatures;
  _peNumBatteriesSupported = kStdDesktopNumBatteries;

  if (!super::start(provider)) {
    XESYSLOG("super::start() returned false");
    refreshFramebuffer();
    return false;
  }

  if (getProperty("XenonPlatformUUID") == kOSBooleanTrue) {
    publishPlatformUUID();
  }

  //
  // TODO: Need to implement IONVRAM resources, otherwise XNU waits for 30s for these in IOKitResetTime().
  //
  publishResource("IONVRAM");

  //
  // Prevent sleep/doze, Wii hardware is incapable of sleeping but unsure of doze. Seems to cause issues on Wii U and the GPU.
  //
  service = waitForService(serviceMatching("IOPMrootDomain"));
  pmRootDomain = OSDynamicCast(IOPMrootDomain, service);
  if (pmRootDomain != NULL) {
    pmRootDomain->receivePowerNotification(kIOPMPreventSleep);
  }

  XEDBGLOG("Initialized Xenon platform expert");
  return true;
}

//
// Overrides IOPlatformExpert::PMRegisterDevice().
// Without the key this is the base implementation exactly: root->addPowerChild(theDevice).
//
void XenonPE::PMRegisterDevice(IOService *theNub, IOService *theDevice) {
  const IORegistryPlane *powerPlane = NULL;

  if (sPMTreeByNub && (theNub != NULL) && (theNub != this) && (theDevice != NULL)) {
    powerPlane = *reinterpret_cast<const IORegistryPlane * const *>(sPowerPlaneSymbol);
  }
  if ((powerPlane != NULL) && theNub->inPlane(powerPlane)) {
    theNub->addPowerChild(theDevice);
    sPMByNubCount++;
    if (nameHasUSB(theDevice->getName()) || nameHasUSB(theNub->getName())) {
      XESYSLOG("Power child %s under %s (%lu under their nub, %lu under the root)", theDevice->getName(),
               theNub->getName(), (unsigned long) sPMByNubCount, (unsigned long) sPMByRootCount);
    }
    return;
  }

  root->addPowerChild(theDevice);
  sPMByRootCount++;
}

//
// Overrides IODTPlatformExpert::callPlatformFunction().
//
IOReturn XenonPE::callPlatformFunction(const OSSymbol *functionName, bool waitForFunction,
                                       void *param1, void *param2, void *param3, void *param4) {
  if (functionName->isEqualTo(kXenonFuncPlatformStartFB)) {
    startFramebuffer();
    return kIOReturnSuccess;
  } else if (functionName->isEqualTo(kXenonFuncPlatformStopFB)) {
    stopFramebuffer();
    return kIOReturnSuccess;
  } else if (functionName->isEqualTo("XenonPanicScreenTest")) {
    return testPanicScreen(true);
  } else if (functionName->isEqualTo("XenonPanicScreenTestEnd")) {
    return testPanicScreen(false);
  }

  return super::callPlatformFunction(functionName, waitForFunction, param1, param2, param3, param4);
}

//
// Overrides IODTPlatformExpert::deleteList()
//
const char *XenonPE::deleteList(void) {
  return("('packages', 'psuedo-usb', 'psuedo-hid', 'multiboot', 'rtas')");
}

//
// Overrides IODTPlatformExpert::excludeList()
//
const char *XenonPE::excludeList(void) {
  //
  // List of DT nodes to exclude from enumeration.
  //
  return("('chosen', 'memory', 'openprom', 'AAPL,ROM', 'rom', 'options', 'aliases')");
}

//
// Overrides IODTPlatformExpert::getMachineName()
//
bool XenonPE::getMachineName(char *name, int maxLength) {
  strncpy(name, "Power Macintosh", maxLength);
  return true;
}

//
// Overrides IODTPlatformExpert::getGMTTimeOfDay().
//
long XenonPE::getGMTTimeOfDay(void) {
  mach_timespec_t t;
  long            secs;

  t.tv_sec = 30;
  t.tv_nsec = 0;
  if (waitForService(resourceMatching("IORTC"), &t) != NULL) {
    if (PE_read_write_time_of_day(kPEReadTOD, &secs) == 0) {
      return secs;
    }
  } else {
    XESYSLOG("RTC did not show up");
  }

  return 0;
}

//
// Optional SMP, see docs/smp-design.md. The XenonPE personality keys XenonSMPThread1..5 select
// extra hardware threads. Without them, or if any check fails, only thread 0 runs, as before.
// Without them, XenonParkLowPriority only lowers the priority of the parked threads.
// Must run before super::start(), which creates the CPU nubs.
//
void XenonPE::setupSMP(void) {
  // cpu_sync_timebase prologue in Tiger 10.4.11; routeFunction relocates these four words.
  static const UInt32 syncPrologue[4] = { 0x7C0802A6, 0xBFC1FFF8, 0x90010008, 0x38600000 };
  // machine_idle prologue in Tiger 10.4.11 (0xAF3A0), replaced with XenonSMPIdleLow.
  static const UInt32 idlePrologue[4] = { 0x7D9142A6, 0x818C0200, 0xA14C0002, 0x816C0060 };
  UInt32  requested = 1;
  UInt32  startCpu;
  UInt32  syncTimebase;
  UInt32  orgSyncTimebase;
  UInt32  machineIdle;
  UInt32  orgMachineIdle;
  bool    idleLow;
  char    key[24];

  for (UInt32 pir = 1; pir < kXenonSMPMaxThreads; pir++) {
    snprintf(key, sizeof (key), "XenonSMPThread%lu", (unsigned long) pir);
    if (getProperty(key) == kOSBooleanTrue) {
      requested |= (1U << pir);
    }
  }
  if (requested == 1) {
    if (getProperty("XenonParkLowPriority") == kOSBooleanTrue) {
      XenonSMPInstallLowPriorityPark();
    }
    return;
  }

  startCpu     = resolveKernelSymbolExact("__start_cpu");
  syncTimebase = resolveKernelSymbolExact("_cpu_sync_timebase");
  if (syncTimebase == 0) {
    XESYSLOG("SMP disabled: cpu_sync_timebase not found");
    return;
  }
  for (UInt32 i = 0; i < 4; i++) {
    if (reinterpret_cast<const UInt32*>(syncTimebase)[i] != syncPrologue[i]) {
      XESYSLOG("SMP disabled: cpu_sync_timebase does not match");
      return;
    }
  }
  idleLow = (getProperty("XenonSMPIdleLow") == kOSBooleanTrue);
  if (!XenonSMPInstallRelease(startCpu, idleLow)) {
    XESYSLOG("SMP disabled: release routine not installed");
    return;
  }
  if (routeFunction(syncTimebase, (UInt32) &XenonSMPNoTimebaseSync, &orgSyncTimebase) != kIOReturnSuccess) {
    XESYSLOG("SMP disabled: cpu_sync_timebase not replaced");
    return;
  }

  // Optional low-priority idle loop; SMP keeps running with Tiger's idle loop if this fails.
  if (idleLow) {
    machineIdle = resolveKernelSymbolExact("_machine_idle");
    for (UInt32 i = 0; (machineIdle != 0) && (i < 4); i++) {
      if (reinterpret_cast<const UInt32*>(machineIdle)[i] != idlePrologue[i]) {
        machineIdle = 0;
      }
    }
    if (machineIdle == 0) {
      XESYSLOG("SMP: machine_idle not found or does not match, idle loop unchanged");
    } else if (routeFunction(machineIdle, (UInt32) &XenonSMPIdle, &orgMachineIdle) != kIOReturnSuccess) {
      XESYSLOG("SMP: machine_idle not replaced, idle loop unchanged");
    } else {
      XESYSLOG("SMP: idle loop at low thread priority");
    }
  }

  // Needed only to stop a secondary CPU again (IOCPUState = "stopped"); optional.
  gXenonPerProcTable      = resolveKernelSymbolExact("_PerProcTable");
  gXenonProcessorExitAddr = resolveKernelSymbolExact("_processor_exit");
  if ((gXenonPerProcTable == 0) || (gXenonProcessorExitAddr == 0)) {
    XESYSLOG("SMP: PerProcTable or processor_exit not found, secondary CPUs cannot be stopped");
  }

  gXenonStartCpuAddr  = startCpu;
  gXenonSMPThreadMask = requested;
  gXenonSMPDeferStart = (getProperty("XenonSMPDeferStart") == kOSBooleanTrue);
  XESYSLOG("SMP enabled for thread mask 0x%X%s", requested, gXenonSMPDeferStart ? ", start deferred" : "");
}

//
// The host UUID for Leopard (key XenonPlatformUUID in the XenonPE personality, off by default).
//
// Leopard publishes IOPlatformUUID only in IOPlatformExpert::registerNVRAMController() (xnu-1228.15.4,
// IOPlatformExpert.cpp), from /efi/platform's system-id or /options' platform-uuid. This platform has
// neither and never calls it, so gethostuuid() fails ("_CFGetHostUUIDString: ... Error: 35" from eight
// daemons on lap1, 2026-12-13). Here the UUID is a name-based one (version 5, SHA-1, the project's own
// namespace) over the Ethernet address that XeLL leaves in the controller's registers: the address every
// network the console joins already sees, not a key and not a serial number. The UUID does not give the
// address back. Neither is logged; the UUID is in the registry as IOPlatformUUID, which is what it is for.
// The registers' address comes from the device tree (the controller's assigned-addresses), not a constant.
//
static const char   kXenonEthernetDTPath[] = "/pci@d0000000/pci-bridge@0/pci1414,580a@7";
static const UInt32 kXenonEthernetRegMAC   = 0x62;

void XenonPE::publishPlatformUUID(void) {
  IORegistryEntry *node;
  OSData          *assigned;
  IODeviceMemory  *mem;
  IOMemoryMap     *map;
  OSString        *string;
  volatile UInt8  *regs;
  UInt32          phys = 0;
  UInt32          size = 0;
  UInt8           mac[6];
  UInt8           uuid[16];
  char            text[37];

  node = IORegistryEntry::fromPath(kXenonEthernetDTPath, gIODTPlane);
  if (node == NULL) {
    XESYSLOG("Platform UUID not published: no Ethernet node in the device tree");
    return;
  }
  assigned = OSDynamicCast(OSData, node->getProperty("assigned-addresses"));
  if ((assigned != NULL) && (assigned->getLength() >= 20)) {
    const UInt32 *cells = (const UInt32 *) assigned->getBytesNoCopy();
    if (((cells[0] & 0x03000000) == 0x02000000) && (cells[1] == 0) && (cells[3] == 0)) {
      phys = cells[2];
      size = cells[4];
    }
  }
  node->release();
  if ((phys == 0) || (size < kXenonEthernetRegMAC + sizeof(mac))) {
    XESYSLOG("Platform UUID not published: no usable address for the Ethernet registers");
    return;
  }

  mem = IODeviceMemory::withRange(phys, size);
  map = (mem != NULL) ? mem->map() : NULL;
  if (map == NULL) {
    if (mem != NULL) {
      mem->release();
    }
    XESYSLOG("Platform UUID not published: the Ethernet registers could not be mapped");
    return;
  }
  regs = (volatile UInt8 *) map->getVirtualAddress();
  for (UInt32 i = 0; i < sizeof(mac); i++) {
    mac[i] = regs[kXenonEthernetRegMAC + i];
  }
  map->release();
  mem->release();

  if (!xenonMACUsable(mac)) {
    XESYSLOG("Platform UUID not published: the firmware left no Ethernet address");
    return;
  }
  xenonUUIDv5(kXenonUUIDNamespace, mac, sizeof(mac), uuid);
  bzero(mac, sizeof(mac));
  xenonUUIDFormat(uuid, text);

  string = OSString::withCString(text);
  if (string == NULL) {
    return;
  }
  getProvider()->setProperty("IOPlatformUUID", string);
  publishResource("IOPlatformUUID", string);
  string->release();
  XESYSLOG("Platform UUID published as IOPlatformUUID (version 5, from the Ethernet address)");
}
