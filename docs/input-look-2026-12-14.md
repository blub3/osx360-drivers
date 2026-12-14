# The `input` thread's look of 2026-12-14 20:37

`XenonInput/tools/input-look.sh --go` at `974047d`, run once from the host at 20:37:26 (ssh exit 0 at 20:37:32), at the time the lead named ("input: look now", 20:37). The desk then read "free, quiet=no". Read only: nothing was loaded, written or started on the Xbox. The boot was the default `l3s` (three processors), up 3 h 39 min.

Below is the output exactly as the script filtered it: allowed keys only, every line with "serial" dropped, 0 such lines left. Sections 3 and 4 failed because Tiger's `ioreg` has no `-r` option and printed its usage. The script is fixed in `15d5410` and has not run again. Line numbers are left out; nothing else is changed.

```
## 0 desk: free, quiet=no
## 1 system: Mac OS X 10.4.11, kernel 8.11.0; 2026-12-14 20:36:54
20:36  up  3:39, 1 user, load averages: 0.18 0.41 0.44
## 2 USB plane (ioreg -p IOUSB -l -w0), named keys only
+-o Root  <class IORegistryEntry, retain count 10>
  +-o OHCI Root Hub Simulation@5  <class IOUSBRootHubDevice, registered, matched, active, busy 0, retain count 10>
  | |   "Device Speed" = 1
  | |   "Bus Power Available" = 250
  | |   "bDeviceClass" = 9
  | |   "USB Product Name" = "OHCI Root Hub Simulation"
  | |   "bNumConfigurations" = 1
  | |   "USB Vendor Name" = "Apple Computer, Inc."
  | |   "bcdDevice" = 400
  | |   "bDeviceSubClass" = 0
  | |   "bMaxPacketSize0" = 8
  | |   "locationID" = 83886080
  | |   "idProduct" = 32773
  | |   "USB Address" = 1
  | |   "bDeviceProtocol" = 0
  | |   "idVendor" = 1452
  | +-o IOUSBVendorSpecificDevice@5400000  <class IOUSBDevice, registered, matched, active, busy 0, retain count 6>
  |       "PortNum" = 4
  |       "Device Speed" = 1
  |       "Bus Power Available" = 250
  |       "bDeviceClass" = 255
  |       "bNumConfigurations" = 1
  |       "bcdDevice" = 816
  |       "bDeviceSubClass" = 255
  |       "bMaxPacketSize0" = 8
  |       "locationID" = 88080384
  |       "idProduct" = 682
  |       "USB Address" = 2
  |       "bDeviceProtocol" = 255
  |       "idVendor" = 1118
  +-o OHCI Root Hub Simulation@4  <class IOUSBRootHubDevice, registered, matched, active, busy 0, retain count 10>
  | |   "Device Speed" = 1
  | |   "Bus Power Available" = 250
  | |   "bDeviceClass" = 9
  | |   "USB Product Name" = "OHCI Root Hub Simulation"
  | |   "bNumConfigurations" = 1
  | |   "USB Vendor Name" = "Apple Computer, Inc."
  | |   "bcdDevice" = 400
  | |   "bDeviceSubClass" = 0
  | |   "bMaxPacketSize0" = 8
  | |   "locationID" = 67108864
  | |   "idProduct" = 32773
  | |   "USB Address" = 1
  | |   "bDeviceProtocol" = 0
  | |   "idVendor" = 1452
  | +-o USB Receiver@4100000  <class IOUSBDevice, registered, matched, active, busy 0, retain count 10>
  |       "PortNum" = 1
  |       "Device Speed" = 1
  |       "Bus Power Available" = 250
  |       "bDeviceClass" = 0
  |       "USB Product Name" = "USB Receiver"
  |       "bNumConfigurations" = 1
  |       "USB Vendor Name" = "Logitech"
  |       "bcdDevice" = 9225
  |       "bDeviceSubClass" = 0
  |       "bMaxPacketSize0" = 32
  |       "locationID" = 68157440
  |       "idProduct" = 50475
  |       "USB Address" = 2
  |       "bDeviceProtocol" = 0
  |       "idVendor" = 1133
  +-o EHCI Root Hub Simulation@4,1  <class IOUSBRootHubDevice, registered, matched, active, busy 0, retain count 12>
  | |   "Device Speed" = 2
  | |   "Bus Power Available" = 250
  | |   "bDeviceClass" = 9
  | |   "USB Product Name" = "EHCI Root Hub Simulation"
  | |   "bNumConfigurations" = 1
  | |   "USB Vendor Name" = "Apple Computer, Inc."
  | |   "bcdDevice" = 512
  | |   "bDeviceSubClass" = 0
  | |   "bMaxPacketSize0" = 64
  | |   "locationID" = 603979776
  | |   "idProduct" = 32774
  | |   "USB Address" = 1
  | |   "bDeviceProtocol" = 1
  | |   "idVendor" = 1452
  | +-o  SanDisk 3.2Gen1@24300000  <class IOUSBDevice, registered, matched, active, busy 0, retain count 8>
  | |     "PortNum" = 3
  | |     "Device Speed" = 2
  | |     "Bus Power Available" = 250
  | |     "bDeviceClass" = 0
  | |     "USB Product Name" = " SanDisk 3.2Gen1"
  | |     "bNumConfigurations" = 1
  | |     "USB Vendor Name" = " USB"
  | |     "bcdDevice" = 256
  | |     "bDeviceSubClass" = 0
  | |     "bMaxPacketSize0" = 64
  | |     "locationID" = 607125504
  | |     "idProduct" = 21905
  | |     "USB Address" = 2
  | |     "bDeviceProtocol" = 0
  | |     "idVendor" = 1921
  | +-o Ugreen Storage Device@24400000  <class IOUSBDevice, registered, matched, active, busy 0, retain count 8>
  |       "PortNum" = 4
  |       "Device Speed" = 2
  |       "Bus Power Available" = 250
  |       "bDeviceClass" = 0
  |       "USB Product Name" = "Ugreen Storage Device"
  |       "bNumConfigurations" = 1
  |       "USB Vendor Name" = "Ugreen"
  |       "bcdDevice" = 256
  |       "bDeviceSubClass" = 0
  |       "bMaxPacketSize0" = 64
  |       "locationID" = 608174080
  |       "idProduct" = 4435
  |       "USB Address" = 3
  |       "bDeviceProtocol" = 0
  |       "idVendor" = 5964
  +-o EHCI Root Hub Simulation@5,1  <class IOUSBRootHubDevice, registered, matched, active, busy 0, retain count 10>
    |   "Device Speed" = 2
    |   "Bus Power Available" = 250
    |   "bDeviceClass" = 9
    |   "USB Product Name" = "EHCI Root Hub Simulation"
    |   "bNumConfigurations" = 1
    |   "USB Vendor Name" = "Apple Computer, Inc."
    |   "bcdDevice" = 512
    |   "bDeviceSubClass" = 0
    |   "bMaxPacketSize0" = 64
    |   "locationID" = 620756992
    |   "idProduct" = 32774
    |   "USB Address" = 1
    |   "bDeviceProtocol" = 1
    |   "idVendor" = 1452
    +-o Xbox console USB communication device@25300000  <class IOUSBDevice, registered, matched, active, busy 0, retain count 8>
          "PortNum" = 3
          "Device Speed" = 2
          "Bus Power Available" = 250
          "bDeviceClass" = 0
          "USB Product Name" = "Xbox console USB communication device"
          "bNumConfigurations" = 1
          "USB Vendor Name" = "Marvell"
          "bcdDevice" = 4128
          "bDeviceSubClass" = 0
          "bMaxPacketSize0" = 64
          "locationID" = 623902720
          "idProduct" = 1893
          "USB Address" = 2
          "bDeviceProtocol" = 0
          "idVendor" = 1118
## 3 USB interfaces and the drivers on them (ioreg -r -c IOUSBInterface -l -w0)
[ioreg printed its usage: Tiger's ioreg has no -r option]
## 4 HID devices (ioreg -r -c IOHIDDevice -l -w0)
[ioreg printed its usage: Tiger's ioreg has no -r option]
## 5 system_profiler SPUSBDataType, named lines only
    USB Bus:
      Host Controller Location: Expansion Slot
      Host Controller Driver: AppleUSBOHCI
      PCI Device ID: 0x5806
      Bus Number: 0x05
        vend_device:
          Version: 3.30
          Speed: Up to 12 Mb/sec
          Product ID: 0x02aa
          Vendor ID: 0x045e
    USB Bus:
      Host Controller Location: Expansion Slot
      Host Controller Driver: AppleUSBOHCI
      PCI Device ID: 0x5804
      Bus Number: 0x04
        USB Receiver:
          Version: 24.09
          Speed: Up to 12 Mb/sec
          Manufacturer: Logitech
          Product ID: 0xc52b
          Vendor ID: 0x046d
    USB High-Speed Bus:
      Host Controller Location: Expansion Slot
      Host Controller Driver: AppleUSBEHCI
      PCI Device ID: 0x5805
      Bus Number: 0x24
        Ugreen Storage Device:
          Version: 1.00
          Speed: Up to 480 Mb/sec
          Manufacturer: Ugreen
          Product ID: 0x1153
          Vendor ID: 0x174c
        SanDisk 3.2Gen1:
          Version: 1.00
          Speed: Up to 480 Mb/sec
          Manufacturer: USB
          Product ID: 0x5591
          Vendor ID: 0x0781
    USB High-Speed Bus:
      Host Controller Location: Expansion Slot
      Host Controller Driver: AppleUSBEHCI
      PCI Device ID: 0x5807
      Bus Number: 0x25
        Xbox console USB communication device:
          Version: 10.20
          Speed: Up to 480 Mb/sec
          Manufacturer: Marvell
          Product ID: 0x0765
          Vendor ID: 0x045e
## 6 USB and HID kexts loaded
16 fish.goldfish64.osx360.XenonPlatform (0.0.5)
18 com.apple.iokit.IOHIDFamily (1.4.13)
21 fish.goldfish64.osx360.XenosAccel (0.0.5)
22 fish.goldfish64.osx360.XenonPCI (0.0.5)
23 fish.goldfish64.osx360.XenonFramebufferTest (0.0.5d3)
31 fish.goldfish64.osx360.XenonSATA (0.0.5)
32 com.apple.iokit.IOUSBFamily (2.8.1)
33 com.apple.driver.AppleUSBOHCI (2.5.5)
34 com.apple.driver.AppleUSBEHCI (2.5.9)
36 fish.goldfish64.osx360.XenonEthernet (0.0.6d1)
38 fish.goldfish64.osx360.XenonAudio (0.0.5)
39 fish.goldfish64.osx360.XenonSMC (0.0.5d2)
40 fish.goldfish64.osx360.XenosGPU (0.0.5)
44 com.apple.iokit.IOUSBUserClient (2.8.1)
45 com.apple.driver.AppleUSBHub (2.5.6)
48 com.apple.driver.AppleUSBComposite (2.8.1)
49 com.apple.iokit.IOUSBHIDDriver (2.5.5)
50 com.apple.iokit.IOUSBMassStorageClass (1.4.5)
## 7 controller drivers installed (none expected)
AppleIRController.kext
AppleLMUController.kext
IOHDIXController.kext
IOI2CControllerPMU.kext
IOI2CControllerPPC.kext
IOI2CControllerSMU.kext
## 8 game input frameworks and the HID user-space plug-in
CoreAudioKit.framework
DrawSprocket.framework
ForceFeedback.framework
IOKit.framework
/System/Library/Extensions/IOHIDFamily.kext/Contents/PlugIns:
IOHIDEventDriver.kext
IOHIDEventDriverSafeBoot.kext
IOHIDLib.plugin
IOHIDSystem.kext
IOHIDUserClient.kext

/System/Library/Extensions/IOUSBFamily.kext/Contents/PlugIns:
AppleUSBCDC.kext
AppleUSBCDCACMControl.kext
AppleUSBCDCACMData.kext
AppleUSBCDCDMM.kext
AppleUSBCDCECMControl.kext
AppleUSBCDCECMData.kext
AppleUSBCDCEEM.kext
AppleUSBCDCWCM.kext
AppleUSBEHCI.kext
AppleUSBHub.kext
AppleUSBMergeNub.kext
AppleUSBOHCI.kext
AppleUSBOpticalMouse.kext
AppleUSBUHCI.kext
AppleUSBVideoSupport.kext
IOUSBCompositeDriver.kext
IOUSBHIDDriver.kext
IOUSBHIDDriverSafeBoot.kext
IOUSBLib.bundle
IOUSBUserClient.kext
## 9 compiler on the Xbox
no /Developer/SDKs
no gcc in /usr/bin
## 10 Quake 3 executables: joystick, HID and mouse names (counts)
# Quake3 10.1.app/Contents/MacOS/Quake3 1362796 bytes
   1 CGGetLastMouseDelta
# Quake3 10.2 G4.app/Contents/MacOS/Quake3 G4 1045420 bytes
   1 CGGetLastMouseDelta
# Quake3 10.2.app/Contents/MacOS/Quake3 1045420 bytes
   1 CGGetLastMouseDelta
# Quake3.app/Contents/MacOS/Quake3 3716900 bytes
   1 CGGetLastMouseDelta
## 11 what Apple's USB drivers match (IOClass, provider, class keys)
# IOUSBHIDDriver
 IOClass   IOUSBHIDDriver 
 IOProviderClass   IOUSBInterface 
 bInterfaceClass   3 
 bInterfaceSubClass   1 
# AppleUSBComposite: no plist
## end
## ssh exit 0
```
