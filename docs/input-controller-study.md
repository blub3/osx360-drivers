# Xbox 360 controllers under Mac OS X 10.4.11 on the Xbox 360 Slim: a study

The `input` thread's task 1 (brief `docs/threads/input.md` in the coordination folder), started 2026-12-14 at 20:22 on the owner's question: "can we open a new thread to analyze the use of xbox controller in mac OS X?". Analysis only: nothing was loaded on the Xbox, nothing built for it, nothing downloaded.

Every fact carries its kind:

- **[measured]**: seen on this console, with the record named.
- **[read]**: read in a source, named in section 9.
- **[inferred]**: concluded from the facts around it; not seen.
- **[unknown]**: open; the step that answers it is named.

## 1. The answer in short

1. **Today no controller works, and nothing in Tiger can make one work.** The pads and receivers are vendor devices (USB class 0xFF), not HID devices. Apple's HID driver takes only HID interfaces, and nothing else configures a class 0xFF device, so the device stays unconfigured [measured: the console's receiver is "not configured" under Tiger on 2026-12-06 and under Leopard on 2026-12-13; read: the class values].
2. **The console has its own receiver for the wireless pads on its internal USB.** It is the Microsoft device `045e:02aa` on the internal full-speed bus. The console's own open library (libxenon) drives it exactly like Microsoft's wireless receiver for PCs [read]. A wired pad (`045e:028e`) plugged into a front port is the other way in.
3. **The protocol is small and documented.** Per pad: one interrupt pipe in, one out. Input reports are 20 bytes; LED and rumble commands are 3 to 12 bytes [read].
4. **Quake 3 as installed (1.32c for PowerPC) has no joystick input on the Mac.** Its Mac code reads only the keyboard and the mouse [read: id's GPL source 1.32b; the look checks the 1.32c executables]. For this game a pad must look like a keyboard and a mouse.
5. **The proposed way is user space first.** A program reads the pad through Apple's user-space USB library and posts key and mouse events. That needs no kernel code, no restart and no change to the boot stick. A kernel driver that turns each pad into a HID game pad comes second, and only if HID-aware software is wanted. Section 7 has the steps.

## 2. What is there

### 2.1 The console's USB tree

From the saved record of the Leopard look of 2026-12-13 22:06 (`session-baseline/2026-12-13-lap1-leopard/from-leopard/leo-20261213-220619/`, files `60-profiler-short.txt` and `10-ioreg-class-IOUSBDevice.txt`, serial lines left out) [measured, under Leopard 10.5.8]. Tiger's look (section 2.4) repeats it on Tiger.

| Controller (PCI) | Bus | Port | Device | Speed | State |
| --- | --- | --- | --- | --- | --- |
| OHCI `1414:5804` | 0x04 | 1 | Logitech USB Receiver `046d:c52b` (the keyboard and mouse) | full | HID, works [measured: grand plan, "Keyboard, mouse and storage work"] |
| EHCI `1414:5805` | 0x24 | 3 | the boot stick `0781:5591` | high | storage |
| EHCI `1414:5805` | 0x24 | 4 | the SSD's bridge `0bda:9201` | high | storage |
| EHCI `1414:5807` | 0x25 | 2 | a storage device `1f75:0918`, 14.65 GB | high | storage |
| EHCI `1414:5807` | 0x25 | 3 | the wireless network module `045e:0765` (Marvell 88W8786U; `docs/network-log.md`, NW-6) | high | no driver |
| **OHCI `1414:5806`** | **0x05** | **4** | **`045e:02aa`, "Vendor-Specific Device"** | **full** | **no driver, not configured** |

The device `045e:02aa`, from the same record [measured]:

| Field | Value |
| --- | --- |
| `bDeviceClass`, `bDeviceSubClass`, `bDeviceProtocol` | 255, 255, 255 (vendor-specific) |
| `bcdDevice` | 0x0330 (shown as 3.30) |
| `bMaxPacketSize0` | 8 |
| `bNumConfigurations` | 1 |
| `iManufacturer`, `iProduct` | 0, 0 (no name strings) |
| `locationID` | 0x05400000 (bus 0x05, port 4), USB address 2 |
| Current required | "Unknown (Device has not been configured)" |

The network thread saw the same device under Tiger on 2026-12-06 ("`045e:02aa` 'vend_device' (full speed, OHCI bus `0x05`) ... probably the console's controller radio and front panel (not checked)", `docs/network-log.md`) [measured].

### 2.2 What `045e:02aa` is

- **The console's built-in receiver for the wireless pads** [inferred, strong]:
  - libxenon, the library XeLL and the console's homebrew are built on, has one controller driver, `drivers/usb/usbctrl.c`. It treats the product IDs `0x291`, `0x2a9` and `0x2aa` as "wireless", keeps that device as `RFdev` (the RF module) and opens one pad per interface 0, 2, 4 and 6 [read].
  - `0x0291` and `0x0719` are Microsoft's wireless receivers for PCs, and `0x02a9` is listed as an "unofficial" receiver in Linux `xpad` [read]. Their device descriptor has the same class 255/255/255 [read: tattiebogle].
  - A builder who wired the Fat console's RF module to a PC found that it "works exactly like the official wireless receiver, the only difference is the PID" [read: agarmash.com].
  - So `02aa` is very probably the Slim's RF module, with the PC receiver's protocol. Its configuration descriptor (interfaces, endpoints) has never been read: step I1 reads it [unknown].
- **The PC receiver's layout** (`045e:0719`), the expected layout for `02aa` [read: tattiebogle]: eight interfaces, in pairs, one pair per pad slot (four slots). The even interface (class 255, subclass 93, protocol 129) carries the pad: an interrupt pipe in and one out. The odd one (protocol 130) is probably the headset.
- **Pairing (sync)** [read]: on the Fat console the RF module has two links to the motherboard: USB for the pads' data, and a slow two-wire "front bus" from the system controller (SMC) for the LEDs and the sync command (free60, agarmash, robot9706). Pads that were already paired with a module work without the front bus (agarmash, "I've read", not tried by him). The Slim's module uses another control bus than the Fat's (agarmash). Whether the Slim's sync button pairs a pad while Tiger runs, and whether the module needs a command from the system controller before it answers pads at all: [unknown]; step I2 tries it.

### 2.3 The pads

| Pad | USB identity | What it gives | Source |
| --- | --- | --- | --- |
| Wired Xbox 360 controller | `045e:028e`, class 255/255/255 | interface 0 (255/93/1): interrupt in and out, the pad; interface 1: headset audio; interface 2: one interrupt in; interface 3 (255/253/19): no endpoints, a security interface | [read: tattiebogle UsbInfo; Linux `xpad`] |
| Wireless controller | through a receiver only (the console's `02aa`, or the PC receiver `0719`) | the same 20-byte report, wrapped | [read: tattiebogle WirelessUsbInfo; libxenon; `xpad`] |
| Play & Charge cable | none for data | "the Play n Charge cable only charges, and won't allow you to use the wireless controller as a wired one" | [read: tattiebogle OsxDriver, FAQ] |

Which of these the owner has: asked through the lead (decision D1).

### 2.4 Tiger's own look

[pending: the look of `XenonInput/tools/input-look.sh` at the time the lead names. Its results go here: the USB plane on Tiger, interfaces and their drivers, HID devices, `system_profiler`, kexts, frameworks, a compiler, the Quake 3 executables' names, and what Apple's HID and composite drivers match.]

## 3. The protocol

All from public sources [read]. Byte values are hexadecimal.

**Wired pad** (`028e`, interface 0):

- In: report type 00, length 0x14 (20 bytes): `00 14 tt tt xx yy aaaa aaaa bbbb bbbb 00…`: two bytes of buttons, the left and right triggers (0 to 255), then the two sticks as four signed 16-bit little-endian values. Button bits: 0x0001 left shoulder, 0x0002 right shoulder, 0x0004 the Xbox button, 0x0010 A, 0x0020 B, 0x0040 X, 0x0080 Y, 0x0100 to 0x0800 the pad up, down, left, right, 0x1000 Start, 0x2000 Back, 0x4000 and 0x8000 the stick presses (tattiebogle; Linux `xpad` reads the same fields).
- Out: LEDs `01 03 nn` (nn 0 to 0x0D: off, blink, one quadrant, rotate …); rumble `00 08 00 bb ll 00 00 00` (big and small motor, 0 to 255).
- At start the pad sends short reports `01 03 0E`, `02 03 00`, `03 03 03`, `08 03 00`.

**Wireless pad through a receiver** (one even interface per slot):

- `08 80`: a pad joined the slot; `08 00`: it left (tattiebogle; `xpad` tests `data[0] & 0x08` and `data[1] & 0x80`).
- 29-byte packets: byte 1 = 0x01 carries a pad report from byte 4 on, in the wired format; byte 1 = 0x0F is the pad's information when it joins; byte 1 = 0x00 carries battery and power states (0x13 battery, 0xF0 low power).
- Out, 12 bytes: LEDs `00 00 08 (40+nn) 00…`, rumble `00 01 0F C0 00 bb ll 00…`, the presence question `08 00 0F C0 00…` (`xpad_inquiry_pad_presence`), and libxenon's poll `00 00 00 40 00…` ("Request headset status command, works as a poll").
- libxenon also sends a vendor control request to the receiver itself (request type 0x40, request 0x02, value = mask of the connected pads) to set the ring of light (`usbctrl_set_rol`). The Slim has no ring of light, so on this console it probably does nothing [inferred].

## 4. What Tiger offers and expects

### 4.1 The USB and HID stack

| Kext | Version on Tiger | Source |
| --- | --- | --- |
| `com.apple.iokit.IOUSBFamily` | 2.8.1 | [measured: `kextstat` of 2026-12-10, `session-baseline/2026-12-10-evening/D24a/kextstat.txt`, kernel 8.11.0] |
| `com.apple.driver.AppleUSBOHCI` | 2.5.5 | same |
| `com.apple.driver.AppleUSBEHCI` | 2.5.9 | same |
| `com.apple.driver.AppleUSBComposite` | 2.8.1 | same |
| `com.apple.iokit.IOUSBHIDDriver` | 2.5.5 | same |
| `com.apple.iokit.IOUSBUserClient` | 2.8.1 | same |
| `com.apple.iokit.IOHIDFamily` | 1.4.13 | same |

- **Why nothing takes the pads.** Apple's HID driver matches USB interfaces of the HID class (3), and the composite driver configures devices that leave the class to their interfaces (class 0). A class 255 device matches neither, so no configuration is ever set and no interfaces appear in the registry [inferred from the class values; measured: "not configured"; the look prints both drivers' matching keys from Tiger's own files].
- **User space can drive such a device.** Tiger's `IOUSBLib` (the plug-in of IOUSBFamily) lets a program open an unclaimed USB device, set its configuration and read and write its pipes. The registry entry of `02aa` already names `IOUSBDeviceUserClientV2` and the `IOUSBLib` plug-in [measured: Leopard record; read: the `IOCFPlugInTypes` key].
- **Posting key and mouse events works on this console.** The `gpu` thread's `tools/gpu/desk-drive.c` and `saver-wake.c` post events with `CGPostMouseEvent` and `CGPostKeyboardEvent`, run over SSH as the console user, in many unattended runs [measured by `gpu`].

### 4.2 What games read

- **The HID Manager of Tiger:** a program finds HID devices in the registry (`IOServiceMatching(kIOHIDDeviceKey)`) and talks to each through the `IOHIDLib` plug-in (`IOHIDDeviceInterface`, queues). Tiger's HID family source (`IOHIDFamily-172.8`, version 1.4, the nearest published tag to Tiger's 1.4.13) has no `IOHIDManager` header; that newer API is not on Tiger [read: the source tree].
- **SDL 1.2** (the library many Mac ports of that time use) lists HID devices and keeps those whose primary usage page is Generic Desktop and whose usage is Joystick or GamePad [read: `SDL_sysjoystick.c`]. So a pad is seen by SDL games once a kernel driver presents it as such a HID device.
- **InputSprocket, ForceFeedback:** Apple's old game input library and the rumble framework. Whether Tiger on this disk has them is in the look (section 8 of its output).

### 4.3 What a driver must provide

Two levels; each is enough for some software.

**Level A, user space (no kernel code).** A program that:

1. finds the device (`045e:02aa`, `045e:028e`) with `IOServiceMatching(kIOUSBDeviceClassName)`;
2. opens it, sets configuration 1, opens interface 0 (and 2, 4, 6 on the receiver);
3. reads the interrupt pipe without pause (asynchronous reads), and decodes section 3's reports;
4. sends the LED command for the slot (and rumble only when asked);
5. turns the pad into key and mouse events with `CGPostKeyboardEvent` and `CGPostMouseEvent`, from a mapping file, in the console user's session.

That is enough for Quake 3 1.32c and for every program that reads only keys and mouse.

**Level B, a kernel driver** (the design of Colin Munro's 360Controller [read: its `Controller.h`, `_60Controller.h`]):

1. an `IOService` matching the USB device by vendor and product (`IOProviderClass` `IOUSBDevice`);
2. it configures the device and reads the pipes as level A does;
3. for each pad it publishes an `IOHIDDevice` subclass that returns a report descriptor (Generic Desktop, GamePad: two sticks, two triggers, a hat or four buttons for the pad, eleven buttons) and hands each translated report to `handleReport`.

Then every HID-aware program sees a game pad: SDL games, emulators, a level-A-style mapper that reads HID instead of USB.

## 5. Open drivers that exist

| Source | Licence | What it covers | Fit for this console |
| --- | --- | --- | --- |
| **360Controller**, Colin Munro, 2006 to 2013; continued on GitHub (`360Controller/360Controller`) | GPL-2.0 [read] | wired pads; the PC receiver (its `WirelessGamingReceiver` kext matches `0x0719` and `0x0291`); force feedback plug-in; preference pane [read] | Universal binary since 0.02 (2006), the receiver since 0.04 (2007), "10.4 bugfix" in 0.07 (December 2007) [read: the author's revision list]. The GitHub history starts at 0.12 (2013, deployment target 10.5, `ARCHS_STANDARD_32_64_BIT`) [read]. Its kexts declare the KPI libraries 8.0.0 (Tiger's), IOHIDFamily 1.2 and IOUSBFamily 1.8 [read: `WirelessGamingReceiver/Info.plist`]. For the console's own receiver its plist would need `0x02aa` [inferred]. Old binaries (0.07) exist on the author's site: a download, and untested here. |
| **Linux `xpad`** (`drivers/input/joystick/xpad.c`) | GPL-2.0-or-later [read] | every 360 pad and receiver; presence, LEDs, rumble | a protocol reference; Linux code |
| **libxenon `usbctrl.c`** (Felix Domke, wireless part "slasher", on Broadcom's CFE USB code) | Broadcom CFE licence: use, copy, modify and distribute in source or binary form, the notice kept [read] | wired pads and the console's own receiver `02aa`, four slots, LEDs, rumble, ring of light | the only source that names `02aa`; a protocol reference that could also be reused with its notice |
| **tattiebogle.net** pages | the pages' own copyright; facts only | the wired and receiver protocols | a reference |

**Licences and this repository.** `osx360-drivers` is under the BSD 3-Clause licence (`LICENSE`). GPL code (360Controller, `xpad`) cannot be copied into a BSD kext without making that kext GPL. Facts about the protocol (byte values, report layouts) are not code and may be used. The proposal: write our own code under the repository's licence, with the GPL sources and the pages as references only (decision D3).

## 6. What would use it

### 6.1 Quake 3 Arena, the owner's named goal for OpenGL

- **Installed** (`/Applications/Quake 3`): `Quake3.app`, which says "Q3 1.32c MacOSX-ppc May 8 2006" at start, and three 1.3.2 builds for older systems [measured by the lead, `coordination/notes/gpu.md`, 2026-12-14 15:37]. It runs windowed on Apple's software renderer [measured by `gpu`].
- **Its Mac input code** (id's GPL source 1.32b, `code/macosx/macosx_input.m`) [read]:
  - keys come from Cocoa's key events;
  - the mouse comes from the deltas of Cocoa's mouse events (`[NSEvent deltaX]`, `deltaY`), with `CGGetLastMouseDelta` only to clear the old delta when the mouse is taken;
  - the files have no joystick, HID or InputSprocket code. The engine's common code has a joystick path (`CL_JoystickEvent`, `CL_JoystickMove`, axes for turning and moving) and keys for joystick buttons, but on the Mac nothing feeds them.
- Whether the 1.32c executables differ from the 1.32b source in this: the look counts the joystick and HID names in them [pending].
- **So with this game a pad works as keyboard and mouse (level A).** Buttons become keys that Quake 3 binds freely; the left stick becomes the four movement keys; the right stick becomes mouse movement, or the turn and look keys (`+left`, `+right`, `+lookup`, `+lookdown`) if posted mouse movement does not reach the game while it holds the pointer [unknown: test in step I3].
- **The other way:** ioquake3 (GPL-2.0) of the SDL 1.2 time reads joysticks through SDL (`in_joystick`, `j_side_axis` and the other `j_` settings), and its 1.36 build script makes a PowerPC build with the 10.4 SDK [read: a search result naming `make-macosx-ub.sh`; the page itself not opened]. It would see a level-B game pad with analog sticks. It is another game executable than the one the `gpu` thread works against (decision D4).

### 6.2 Other software on Tiger

- Games and emulators that use the HID Manager or SDL 1.2 see a pad only with level B.
- Programs that read only keys and mouse are served by level A.
- Rumble needs a ForceFeedback plug-in (360Controller has one); left out of this plan.

## 7. A plan in steps

Each step has its test and its criteria written now, before any run. "Effort" is working days of the `input` thread. None of the steps changes the boot stick, the boot archive or `/System/Library/Extensions`, so none needs a restart. Steps I1 to I3 run no kernel code at all.

| Step | What | Test and criteria | Needs | Effort | Risk |
| --- | --- | --- | --- | --- | --- |
| **I0** (tonight) | This study and the look | The look prints sections 0 to 11 with no serial number, host or account name | the lead's time, no claim | done but the look | none |
| **I1** | `usbdesc`: a user-space tool, built on the G5 for Tiger on PowerPC, that prints the device and configuration descriptors of `045e:02aa` (and of a wired pad, if one is plugged in). Read only: it uses the descriptors that IOUSBFamily read when the device appeared; it does not open the device and sets no configuration | Pass: exit 0 within 5 s; one configuration printed whose length equals its `wTotalLength`; each interface with class, subclass, protocol and each endpoint with address, type, packet size and interval; afterwards the device still "not configured" (`ioreg`); `xbox-health.sh` passes. Expected (inferred): four pairs of interfaces 255/93/129 and 255/93/130 as on the PC receiver | the claim (a test without a restart); not quiet | 0.5 | none to the kernel; user space, read only |
| **I2** | `padread`: the same tool opens the device, sets configuration 1, opens interface 0 and prints presence packets and decoded reports for 120 s; sends the slot's LED command once. The same for a wired pad if the owner has one | Pass: with a pad already paired to this console switched on, `08 80` within 10 s; each of 15 named buttons pressed in order by the owner gives a report with its bit set; each stick reaches at least ±30000 on both axes; the triggers reach 255; the pad's LED shows quadrant 1; on exit the interface and device are closed; no new IOUSBFamily error line in `system.log`; `xbox-health.sh` passes. **If no `08 80` arrives:** the owner presses the console's sync button and then the pad's; still nothing ends the step with the finding "the module needs the system controller" (decision for `platform` and the owner) | the claim; the owner at the console with a pad (eyes and hands, no restart) | 1 | low: user space; the USB host controller and the module's start are the unknowns |
| **I3** | `padkeys`: the reader of I2 posts key and mouse events from a mapping file, in the console user's session (as `desk-drive` does) | Before it, the mapping is written down. Pass, with Quake 3 1.32c windowed on Apple's renderer, the owner playing 5 minutes: walk in four directions, turn, look up and down, jump, fire, change weapon, open the menu: each of the 9 works when tried; the owner sees no lag that the keyboard does not have; no key stays down after `padkeys` ends (keys released, checked by typing in Terminal); `padkeys` uses under 5 % of one processor (`ps`, 60 s). If posted mouse movement does not turn the view: the right stick posts the turn and look keys instead, and the step is run again | the claim; the owner at the console; Quake 3 runs are coordinated with `gpu` | 1 to 2 | low: user space; posted mouse movement in a game that holds the pointer [unknown] |
| **I4** (only on the owner's decision D2) | `XenonInput.kext`: level B for `02aa` and `028e`, one `IOHIDDevice` per pad | Built on the G5 from clean; imports compared with Tiger's `IOUSBHIDDriver` (`nm -u`): no symbol that no loaded Apple kext exports; no 64-bit division; Tiger's link check `kextload -n -t` exit 0. Pass, loaded by hand from `/tmp` under the claim: a HID listing tool sees one GamePad per pad with vendor `0x045e`; every button and axis change of I2's list arrives; a pad joins and leaves 5 times without a stuck slot; `kextunload` exit 0 with a pad connected; 30 minutes with a pad in use on the default's three processors without a stop; `xbox-health.sh` passes | the claim; the owner at the console; a panic (rule 12) means a restart, so the owner's go for the run | 3 to 5 | kernel code: a mistake can stop the console, and a panic leaves nothing (rule 12). The SDK's headers are newer than Tiger (section 8) |
| **I5** (only on decision D4) | ioquake3 of the SDL 1.2 time, built on the G5 for Tiger on PowerPC, with I4's game pad | Pass: Quake 3 with analog movement and look from the pad, the same 9 actions as I3 | I4; the 10.4 SDK on the G5 [unknown]; coordination with `gpu`, whose target is the 1.32c executable | 1 to 2 | a second game executable for the GPU work to care about |

Not in this plan: the headset (the odd interfaces), the chatpad, Bluetooth, the infrared remote, the front panel's buttons (grand plan US-4, US-5, US-6), Kinect.

**Where it fits in the grand plan** (the lead's call): I1 and I2 answer US-3 ("the module is identified; a driver follows only if the protocol is documented": it is, [read]) and the wired half of US-2; I3 gives "a game sees the controller's sticks and buttons" for Quake 3 in the keyboard way; I4 gives it in the HID way.

## 8. Risks on this hardware

- **Kernel code (I4 only).**
  - A panic leaves nothing behind (`CLAUDE.md` rule 12): the kext logs before risky steps.
  - The default runs three processors (PIR 0, 2, 4): the driver does its work on its own work loop and command gate, never in the USB completion alone.
  - The project's kernel SDK (`MacPPCKernelSDK` `12b9fac`) has USB headers from a later IOUSBFamily line than Tiger's 2.8.1 (it has `IOUSBControllerV3.h`; `IOHIDInterface.h` is not in Tiger's HID family either) [measured: the files]. Its `IOHIDDevice.h` is version-conditional: with a 10.4 minimum it uses reserved slots 0 to 8, as Tiger's `IOHIDFamily-172.8` does [read]. The project's `OSX_VERSION=tiger` builds pass `-mmacosx-version-min=10.2` (`common/kext.mk`), which hides slots 4 to 8 [read]; a HID kext either lives with that (it then cannot override `newLocationIDNumber` and the like) or builds with 10.4 as its minimum. Tiger's link check (`kextload -n -t`) catches a symbol Tiger lacks; it does not catch a wrong slot.
  - Rule 12's import rule is about kexts in the boot archive. `XenonInput` is not needed to boot and would not be in the archive: it is loaded by hand from `/tmp` (the claim). Its imports are still kept to what Apple's own USB and HID kexts import.
  - Installing it in `/System/Library/Extensions` later changes the next boot (rule 12: the driver cache is rebuilt): that is a sitting, and not part of this plan.
- **User space (I1 to I3).** No kernel code runs. The tools run as the console user over SSH, as the `gpu` thread's posting tools do [measured by `gpu`]. They are not run during a GUI stop or restart (the stall of 2026-12-14 happened in one; rule 12).
- **The console's receiver.** It may need a command from the system controller before it answers pads, or to pair one [unknown]. If so, that is the `platform` thread's driver (`XenonSMC`), and a new decision.
- **The Xbox button on a pad.** On a console the wireless pads can switch the console on (free60: "It is possible to switch the box on via the wireless controllers") [read]. What the button does while Tiger runs is [unknown]; it is pressed last in I2, with the owner at the console.

## 9. Decisions for the owner

| | Question | Proposal | Why |
| --- | --- | --- | --- |
| **D1** | Which controllers do you have: wireless pads that were paired with this console, a wired pad, Microsoft's wireless receiver for PCs, a Play & Charge cable? | (a fact, no proposal) | I2 needs a pad, and which one decides whether I2 starts with `02aa` or `028e` |
| **D2** | User space first (I1 to I3: no kernel code, no restart), and the kernel driver (I4) only later and only if HID-aware software matters? | Yes | I1 to I3 give Quake 3 a pad with no risk to the system; I4 is kernel code on a machine where a panic leaves nothing |
| **D3** | Our own code under the repository's BSD licence, with 360Controller and Linux `xpad` (both GPL) read as references only? | Yes | GPL code in a BSD kext would make that kext GPL; the protocol facts are enough to write it |
| **D4** | Stay with Quake 3 1.32c (the pad as keyboard and mouse), or also build ioquake3 of the SDL 1.2 time for analog sticks (I5)? | 1.32c first; I5 only after I4, and only if you want analog control | I5 needs I4, and puts a second game executable in front of the GPU work |

## 10. Sources read

Read as text on 2026-12-14; nothing saved, nothing run. Each address is also in the lead's notes (`coordination/notes/lead.md`, entry of 20:31).

- Linux `xpad`: `https://raw.githubusercontent.com/torvalds/linux/master/drivers/input/joystick/xpad.c`. GPL-2.0-or-later.
- Colin Munro's pages, `https://tattiebogle.net/ProjectRoot/Xbox360Controller/OsxDriver`, `/UsbInfo` and `/WirelessUsbInfo`: the driver's revisions, the protocols. The driver is under the GPL.
- 360Controller: `https://github.com/360Controller/360Controller`, first commit `e1f77b3840` (2013-09-25, "Initial commit from upstream"): `360Controller/Controller.h`, `360Controller/_60Controller.h`, two `project.pbxproj`, `WirelessGamingReceiver/Info.plist`. GPL-2.0.
- libxenon: `https://github.com/Free60Project/libxenon`, `libxenon/drivers/usb/usbctrl.c` (Broadcom CFE licence) and `libxenon/drivers/xenon_smc/xenon_smc.c`.
- `https://free60.org/Hardware/Console/RF_Module/`; `https://agarmash.com/posts/xbox-360-controller-receiver/`; the READMEs of `https://github.com/agarmash/Xreceiver` and `https://github.com/robot9706/Xbox360RFController`.
- Quake 3: `https://github.com/id-Software/Quake-III-Arena`, `code/macosx/macosx_input.m`, `macosx_sys.m`, `code/client/cl_input.c`. GPL-2.0.
- SDL 1.2: `https://raw.githubusercontent.com/libsdl-org/SDL-1.2/main/src/joystick/darwin/SDL_sysjoystick.c`. LGPL-2.1.
- ioquake3: `https://raw.githubusercontent.com/ioquake/ioq3/main/code/sdl/sdl_input.c` and `Makefile`. GPL-2.0. The 1.36 build script only as a search result (`sources.debian.org`).
- Apple: `https://github.com/apple-oss-distributions/IOHIDFamily`, tag `IOHIDFamily-172.8` (`IOHIDFamily/IOHIDDevice.h`, the build's `Info.plist`, the file list); the tag lists of `IOHIDFamily` and `IOUSBFamily`. Apple Public Source License.
- In this project: `docs/OSX360-GRAND-PLAN.md` (6.9 USB and input), this repository's `README.md` and `docs/default-boot.md` at `7013d3e`, `docs/network-log.md` (NW-6, branch `network/nw1-rx-hardening`), `coordination/notes/gpu.md` (Quake 3), `tools/gpu/desk-drive.c`, `common/kext.mk`, `MacPPCKernelSDK`, the saved records named above.
