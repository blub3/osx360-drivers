# Xbox 360 wireless controllers under Mac OS X 10.4.11 on the Xbox 360 Slim: a study

The `input` thread's task 1 (brief `docs/threads/input.md` in the coordination folder), started 2026-12-14 at 20:22 on the owner's question: "can we open a new thread to analyze the use of xbox controller in mac OS X?". The owner's controllers: "Wireless only" (20:25, quoted by the lead). So this study is about the console's built-in receiver for the wireless pads. Analysis only: nothing was loaded on the Xbox, nothing built for it, nothing downloaded. One read-only look ran on the Xbox (2026-12-14 20:37, `docs/input-look-2026-12-14.md`).

Every fact carries its kind:

- **[measured]**: seen on this console, with the record named.
- **[read]**: read in a source, named in section 10.
- **[inferred]**: concluded from the facts around it; not seen.
- **[unknown]**: open; the step that answers it is named.

## 1. The answer in short

1. **The console's receiver for the wireless pads is on its internal USB, and Tiger sees it but does nothing with it.**
   - It is the Microsoft device `045e:02aa` ("vend_device"), full speed, on the internal OHCI controller (bus 0x05, port 4) [measured: the look of 20:37].
   - It is a vendor-class device (255). Apple's HID driver takes only HID interfaces (class 3) [measured: its plist on this disk], so no driver configures the receiver.
   - It was "not configured" under Leopard on 2026-12-13, and had no Tiger driver on 2026-12-06 [measured: earlier records].
2. **It speaks the PC receiver's protocol, which is public.**
   - libxenon (the library XeLL is built on) drives product `0x2aa` like Microsoft's wireless receiver for PCs: four pads on its interfaces 0, 2, 4 and 6 [read].
   - Per pad: a join/leave message, 29-byte packets that carry the pad's 20-byte report, and LED and rumble commands [read].
3. **Pairing: a pad already paired with this console joins under Tiger without any command** [measured: I2, 2026-12-14 21:34, after an eject start]. For a pad never paired here it is still the open question.
   - On this console the sync button reaches the host: the system controller (SMC) sends event `0x83 0x13`. Our `XenonSMC` receives it and does nothing with it; its log line for it is written only with the kernel argument `-xesmcdbg`, which this console cannot be given (no boot-args), so on the default the press leaves no trace [read: our source].
   - The front board starts pairing, and switches its radio on and off, on commands from the SMC [read].
   - No public source read names the host command that asks the SMC to start pairing [unknown]. None is tried: **no message that sets anything is ever sent to the SMC on this console** (the standing rule, section 8).
   - Pads already paired with this console may connect without it: under the console's own system (Aurora), before XeLL [inferred]. Step I2 tries that first.
4. **Quake 3 as installed reads only keyboard and mouse.** None of its four executables contains a joystick or HID name; each contains `CGGetLastMouseDelta` once [measured: the look]. id's GPL Mac source says the same [read]. For this game a pad has to post key and mouse events.
5. **The proposed way is user space first.**
   - A program reads the receiver through Apple's user-space USB library and posts key and mouse events. No kernel code, no restart, no change to the boot stick.
   - A kernel driver that makes each pad a HID game pad comes later, and only if wanted.
   - Section 7 has the steps, section 9 the decisions.

## 2. What is there

### 2.1 The console's USB tree on Tiger

From the look of 2026-12-14 20:37 on the default `l3s` [measured; `docs/input-look-2026-12-14.md`]:

| Controller (PCI) | Bus | Port | Device | Speed |
| --- | --- | --- | --- | --- |
| OHCI `1414:5804` | 0x04 | 1 | Logitech USB Receiver `046d:c52b` (the keyboard and mouse; HID) | full |
| EHCI `1414:5805` | 0x24 | 3 | the boot stick `0781:5591` | high |
| EHCI `1414:5805` | 0x24 | 4 | the SSD's bridge `174c:1153` ("Ugreen Storage Device") | high |
| EHCI `1414:5807` | 0x25 | 3 | the wireless network module `045e:0765` (Marvell 88W8786U; `docs/network-log.md`, NW-6) | high |
| **OHCI `1414:5806`** | **0x05** | **4** | **`045e:02aa`, "vend_device"** | **full** |

The receiver `045e:02aa` [measured: the look; the same values under Leopard on 2026-12-13]:

| Field | Value |
| --- | --- |
| `bDeviceClass`, `bDeviceSubClass`, `bDeviceProtocol` | 255, 255, 255 (vendor-specific) |
| `bcdDevice` | 0x0330 (816; "Version: 3.30") |
| `bMaxPacketSize0` | 8 |
| `bNumConfigurations` | 1 |
| Name strings | none ("USB Product Name" absent; `system_profiler` calls it "vend_device") |
| `locationID` | 0x05400000 (bus 0x05, port 4); USB address 2 |
| Configured, driver attached | not shown on Tiger tonight: the look's interface section failed (Tiger's `ioreg` has no `-r`; script fixed in `15d5410`). Under Leopard on 2026-12-13: "Unknown (Device has not been configured)". Under Tiger on 2026-12-06: "No Tiger driver matched it ... its interfaces and endpoints are not in the registry" (`docs/network-log.md`) |

### 2.2 What `045e:02aa` is

- **The Slim's front board ("RF board", Microsoft's "Front Power Module") with the pads' radio** [inferred, strong]:
  - The front board carries the power button, the LEDs and the RF module. Its USB lines go to the southbridge, and the wireless pads' traffic runs over that USB link, "handled by the Xbox 360 Kernel" [read: drtrinity]. This applies to all console types, though the commands may differ [read: drtrinity].
  - libxenon's controller driver (`drivers/usb/usbctrl.c`) treats product IDs `0x291`, `0x2a9` and `0x2aa` as "wireless", keeps that device as `RFdev` and opens one pad per interface 0, 2, 4 and 6 [read].
  - `0x0291` and `0x0719` are Microsoft's wireless receivers for PCs; `0x02a9` is an "unofficial" receiver in Linux `xpad` [read]. Their device class is the same 255/255/255 [read: tattiebogle].
  - The Fat console's RF module on a PC "works exactly like the official wireless receiver, the only difference is the PID" [read: agarmash]. The Slim's is not covered there.
- **Its configuration, read by I1 on 2026-12-14 at 21:13** [measured: `docs/input-i1-2026-12-14.md`, queue row 144]:
  - one configuration, value 1, 321 bytes; bus-powered, 260 mA (the port offers 500); eight interfaces, no strings;
  - interfaces 0, 2, 4 and 6: class 255, subclass 93, protocol 129; interrupt IN `0x81`, `0x83`, `0x85`, `0x87` (32 bytes, every 1 ms) and interrupt OUT `0x01`, `0x03`, `0x05`, `0x07` (32 bytes, every 8 ms); each with a 20-byte vendor descriptor of type 0x22;
  - interfaces 1, 3, 5 and 7: class 255, subclass 93, protocol 130; interrupt IN `0x82` to `0x88` (every 2 ms) and OUT `0x02` to `0x08` (every 4 ms); each with a 12-byte descriptor of type 0x22.
  - This is the layout the sources give for the PC receiver [read: tattiebogle]: one pair per pad slot, the even interface (protocol 129) the pad, the odd one (130) probably the headset; and libxenon's pads on 0, 2, 4, 6 [read]. Unconfigured under Tiger (0 interfaces in the registry before and after I1).
  - Of Tiger's 314 kexts only `BroadcomUSBBluetoothHCIController` names vendor 1118, and none names product 682 [measured]: no Tiger driver is expected to take the interfaces once I2 configures the receiver [inferred].

### 2.3 Pairing and the radio

| Question | What is known | Kind |
| --- | --- | --- |
| Who drives the front board? | The SMC (the 8051 in the southbridge), over its own two-wire link. Commands can set the LEDs, switch the radio on and off, and begin the pads' syncing process | [read: drtrinity, written on the Fat board, "applicable to all RF board revisions ... but may differ in commands"] |
| Does the sync button reach Mac OS X? | Yes: the SMC sends event `0x83` with `0x13` ("sync button"). `XenonSMC` sets a flag and logs "Sync button pressed" in debug builds; nothing else | [read: `XenonSMC/src/XenonSMC_Private.cpp`, `XenonSMCRegs.hpp`] |
| Which host command makes the SMC start pairing? | Not in free60's SMC command table (0x82 power, 0x85 clock, 0x88/0x89/0x94 fans, 0x8b tray, 0x8c power LED, 0x8d mute, 0x95 IR, 0x98, 0x99 ring of light, 0x9a wake) and not in libxenon's SMC driver | [read; unknown beyond] |
| Do already-paired pads connect without it? | **Yes, on this console:** on 2026-12-14 at 21:34 a pad joined slot 0 0.3 s after `padread` configured the receiver, with no command to the SMC and no sync button (I2, `docs/input-i2-2026-12-14.md`). Before: for the Fat module wired to a PC, "the RF module will work fine this way with the controllers that have been previously synced with it" (the author read it, did not try it) | [measured: I2; read: agarmash] |
| Is the radio on while Tiger runs? | **Yes, at least after an eject start:** the boot of 21:11:22 on 2026-12-14 was an eject start from off (the console's own system never ran), and a pad joined and sent 1,321 reports in I2 | [measured: I2] |
| Can pads be paired under the console's own system? | Every restart ends in Aurora, which runs on the console's own system (`CLAUDE.md` rule 12). Pairing there and then starting XeLL is the way a pad is most likely to be known to the receiver | [inferred] |

### 2.4 Other ways in, and what each would have made easier

The owner has wireless pads only. These are options, not recommendations:

| Option | What it is | What it would make easier |
| --- | --- | --- |
| A wired Xbox 360 controller | `045e:028e` on a front USB port; the same 20-byte report | No pairing, no radio, no SMC: input as soon as the pad is configured. 360Controller's most-used path |
| Microsoft's wireless receiver for PCs | `045e:0719` (earlier `0291`) on a front USB port; the same protocol as `02aa` | Its own sync button: pairing is done in the receiver itself, not through the SMC (it reports a pad "being paired with the receiver" as a plain join) [read: tattiebogle]. Supported by 360Controller as is |
| The Play & Charge cable | The pad on a USB cable | The sources disagree. Colin Munro: "the Play n Charge cable only charges, and won't allow you to use the wireless controller as a wired one" [read]. Yet the USB ID list names `045e:028f` "Xbox360 Wireless Controller via Plug & Charge Cable", and Linux `xpad` drives `028f` as a pad ("Microsoft X-Box 360 pad v2") [read]. So the cable gives the pad a USB identity, and whether input runs over it is open. If the owner has one, the next look with it plugged in shows its identity, and I2's reader would show whether reports arrive |

## 3. The protocol

All from public sources [read]. Byte values are hexadecimal.

**Through a receiver** (one even interface per slot):

- `08 80`: a pad joined the slot; `08 00`: it left (tattiebogle; `xpad` tests `data[0] & 0x08` and `data[1] & 0x80`). A pad joins when it is switched on or paired.
- 29-byte packets:
  - Byte 1 = 0x01: a pad report from byte 4 on, in the wired format below.
  - Byte 1 = 0x0F: the pad's information when it joins (four bytes from 0x0A differ per pad).
  - Byte 1 = 0x00: battery and power states (0x13 battery, 0xF0 low power: reports pause until an input changes).
- Out, 12 bytes:
  - LEDs: `00 00 08 (40+nn) 00…`;
  - rumble: `00 01 0F C0 00 bb ll 00…`;
  - the presence question: `08 00 0F C0 00…` (`xpad_inquiry_pad_presence`);
  - libxenon's poll: `00 00 00 40 00…` ("Request headset status command, works as a poll").
- libxenon also sends a vendor control request to the receiver itself: request type 0x40, request 0x02, value = mask of the connected pads (`usbctrl_set_rol`, the Fat's ring of light). The Slim has no ring of light. What the request does to `02aa` is [unknown], and the plan does not send it.

**The pad report** (the same wired and wireless):

- `00 14 tt tt xx yy aaaa aaaa bbbb bbbb 00…`: two bytes of buttons, the left and right triggers (0 to 255), then the two sticks as four signed 16-bit little-endian values.
- Button bits:
  - 0x0001 left shoulder, 0x0002 right shoulder, 0x0004 the Xbox button;
  - 0x0010 A, 0x0020 B, 0x0040 X, 0x0080 Y;
  - 0x0100 to 0x0800 the pad up, down, left, right;
  - 0x1000 Start, 0x2000 Back;
  - 0x4000 and 0x8000 the stick presses.
- Pad LED values `nn` 0 to 0x0D: off, blink, one quadrant flashing then on, one on, rotate, …

## 4. What Tiger offers and expects

### 4.1 The USB and HID stack

Loaded on Tiger [measured: the look's `kextstat`, kernel 8.11.0]: IOUSBFamily 2.8.1, AppleUSBOHCI 2.5.5, AppleUSBEHCI 2.5.9, AppleUSBHub 2.5.6, AppleUSBComposite 2.8.1, IOUSBUserClient 2.8.1, IOUSBHIDDriver 2.5.5, IOUSBMassStorageClass 1.4.5, IOHIDFamily 1.4.13.

On the disk [measured: the look]:

- `IOUSBHIDDriver`'s plist matches `IOUSBInterface` with `bInterfaceClass` 3 (and `bInterfaceSubClass` 1 in the same plist). A class 255 device is never taken.
- `IOUSBLib.bundle` (user-space USB) and `IOHIDLib.plugin` (user-space HID) are there.
- `ForceFeedback.framework` and `DrawSprocket.framework` are there; InputSprocket is not.
- No game pad driver is installed (the kexts with "controller" in their name are Apple's infrared remote, light sensor, disk image and I2C drivers).
- No compiler is on the Xbox (no `/Developer/SDKs`, no `gcc`): tools are built on the G5.

What follows:

- **User space can drive the receiver.** Tiger's `IOUSBLib` lets a program open an unclaimed USB device, set its configuration, and read and write its pipes. Under Leopard the receiver's registry entry already named `IOUSBDeviceUserClientV2` and the `IOUSBLib` plug-in [measured: Leopard record].
- **Posting key and mouse events works on this console.** The `gpu` thread's `tools/gpu/desk-drive.c` and `saver-wake.c` post events with `CGPostMouseEvent` and `CGPostKeyboardEvent`. They run over SSH as the console user, in many unattended runs [measured by `gpu`].

### 4.2 What games read

- **The HID Manager of Tiger.** A program finds HID devices in the registry (`IOServiceMatching(kIOHIDDeviceKey)`) and talks to each through the `IOHIDLib` plug-in. Tiger's HID family source (`IOHIDFamily-172.8`, version 1.4, the nearest published tag to Tiger's 1.4.13) has no `IOHIDManager` header; that API came later [read].
- **SDL 1.2** keeps the HID devices whose primary usage page is Generic Desktop and whose usage is Joystick or GamePad [read: `SDL_sysjoystick.c`].
- **InputSprocket** is not on this disk [measured]: games that need it are out of reach whatever the driver does.
- **ForceFeedback** is there [measured]. Rumble through it would need a plug-in of our own; it is left out of this plan.

### 4.3 What a driver for the receiver must do

**Level A, user space (no kernel code).** A program that:

1. finds `045e:02aa` with `IOServiceMatching(kIOUSBDeviceClassName)` and opens it;
2. sets configuration 1 and opens the pad interfaces (0, 2, 4, 6 if I1 confirms them);
3. reads each slot's interrupt pipe without pause (asynchronous reads) and decodes section 3's packets: joins, leaves, reports;
4. on a join, sends the slot's LED command, so the pad shows its player number;
5. maps the pads to key and mouse events (`CGPostKeyboardEvent`, `CGPostMouseEvent`) from a mapping file, in the console user's session;
6. on exit releases every key it pressed, closes the interfaces and the device.

That is enough for Quake 3 1.32c and every program that reads only keys and mouse.

**Level B, a kernel driver.** This is Colin Munro's 360Controller design: its `WirelessGamingReceiver` kext with a `WirelessHIDDevice` per pad [read: the file list and headers].

1. An `IOService` matches the receiver by vendor and product (`IOProviderClass` `IOUSBDevice`).
2. It configures the receiver and reads the four pipes as level A does.
3. On each join it publishes an `IOHIDDevice` subclass for that slot, with a game pad report descriptor (Generic Desktop, GamePad: two sticks, two triggers, the pad's four directions, eleven buttons). It hands each translated report to `handleReport`. On a leave it removes that `IOHIDDevice`.

Then every HID-aware program sees a game pad: SDL games, emulators, or a level-A-style mapper that reads HID.

**Pairing, either level.** A host command through the SMC (section 2.3) would live in `XenonSMC` (the `platform` thread's driver), not in the input driver. It is needed only if pads paired under the console's own system do not connect under Tiger (step I2 shows it). Under the standing rule (section 8) it is never found by trying commands: only by reading sources, and only sent if the owner decides on one named command in their own words (D5).

## 5. Open drivers that exist

| Source | Licence | What it covers | Fit for the built-in receiver |
| --- | --- | --- | --- |
| **360Controller**, Colin Munro, 2006 to 2013; continued on GitHub (`360Controller/360Controller`) | GPL-2.0 [read] | wired pads; the PC receiver (`WirelessGamingReceiver` matches `0x0719` and `0x0291`); force feedback plug-in; preference pane [read] | The same protocol as `02aa`. Its plist would need `0x02aa` [inferred]. Revision history [read: the author's list]: universal binary since 0.02 (2006), the receiver since 0.04 (2007), "10.4 bugfix" in 0.07 (December 2007). The GitHub history starts at 0.12 (2013, deployment target 10.5). Its kexts declare the KPI libraries 8.0.0 (Tiger's), IOHIDFamily 1.2 and IOUSBFamily 1.8 [read]. Old binaries are on the author's site: a download, untested here |
| **libxenon `usbctrl.c`** (Felix Domke; wireless part "slasher"; on Broadcom's CFE USB code) | Broadcom CFE licence: use, copy, modify and distribute in source or binary form, with the notice kept [read] | wired pads and the console's own receiver `0x2aa`: four slots, joins and leaves, LEDs, rumble, the ring of light | The only source that names `0x2aa`. Its wireless part is marked "beta status" [read] |
| **Linux `xpad`** | GPL-2.0-or-later [read] | every 360 pad and receiver; presence, LEDs, rumble | a protocol reference |
| **tattiebogle.net** pages | the pages' own copyright; facts only | the receiver's and the pad's protocol | a reference |

**Licences and this repository.** `osx360-drivers` is under the BSD 3-Clause licence (`LICENSE`). GPL code (360Controller, `xpad`) cannot be copied into a BSD kext without making that kext GPL. Facts about the protocol (byte values, report layouts) are not code and may be used. The proposal: write our own code under the repository's licence, with these sources as references (decision D3).

## 6. What would use it

### 6.1 Quake 3 Arena, the owner's named goal for OpenGL

- **Installed** (`/Applications/Quake 3`) [measured by the lead, 2026-12-14 15:37; the look]:
  - `Quake3.app`: 3,716,900 bytes; it says "Q3 1.32c MacOSX-ppc May 8 2006" at start;
  - three 1.3.2 builds: `Quake3 10.1.app`, `Quake3 10.2.app`, `Quake3 10.2 G4.app`.
  - It runs windowed on Apple's software renderer [measured by `gpu`].
- **None of the four executables contains** `in_joystick`, `joy_*`, `j_pitch`/`j_yaw`/`j_side`/`j_forward`, `IOHIDDevice`, `IOServiceMatching`, `IOCreatePlugInInterfaceForService`, `InputSprocket`, `ISpInit`, `ISpStartup` or `SDL_Joystick*`. Each contains `CGGetLastMouseDelta` once [measured: the look, `grep -a` counts].
- **id's GPL source 1.32b** (`code/macosx/macosx_input.m`) agrees [read]:
  - keys come from Cocoa's key events;
  - the mouse comes from the deltas of Cocoa's mouse events, with `CGGetLastMouseDelta` only to clear the old delta when the game takes the mouse;
  - the engine's own joystick path (`CL_JoystickEvent`, `CL_JoystickMove`) is never fed on the Mac.
- **So with this game a pad works as keyboard and mouse (level A).** Buttons become keys that Quake 3 binds freely, and the left stick becomes the four movement keys. The right stick becomes mouse movement. If posted movement does not reach the game while it holds the pointer, it becomes the turn and look keys instead (`+left`, `+right`, `+lookup`, `+lookdown`) [unknown: step I3].
- **The other way:** ioquake3 (GPL-2.0) of the SDL 1.2 time reads joysticks through SDL (`in_joystick` and the `j_` settings). Its 1.36 build script makes a PowerPC build with the 10.4 SDK [read: a search result naming `make-macosx-ub.sh`; the page itself not opened]. It would see a level-B game pad with analog sticks. It is another game executable than the one the `gpu` thread works against (decision D4).

### 6.2 Other software on Tiger

- Programs that read only keys and mouse are served by level A.
- Games and emulators that use the HID Manager or SDL 1.2 see a pad only with level B.
- Games that need InputSprocket are out of reach (it is not on the disk).

## 7. A plan in steps

Each step has its test and its criteria written now, before any run. "Effort" is working days of the `input` thread. None of the steps changes the boot stick, the boot archive or `/System/Library/Extensions`, so none needs a restart. Steps I1 to I3 run no kernel code.

| Step | What | Test and criteria | Needs | Effort | Risk |
| --- | --- | --- | --- | --- | --- |
| **I0** (done) | This study and the look | The look printed sections 0 to 11 with no serial number, host or account name: done 20:37, with sections 3 and 4 lost to `ioreg -r` (fixed) | the lead's time | done | none |
| **I1** (**done: PASS** 2026-12-14 21:13, queue row 144, `docs/input-i1-2026-12-14.md`) | `usbdesc`: a user-space tool, built on the G5 for Tiger on PowerPC, that prints the device and configuration descriptors of `045e:02aa`. Read only: it uses the descriptors IOUSBFamily read when the device appeared, does not open the device and sets no configuration. Source `XenonInput/tools/usbdesc.c`, runner `i1-run.sh`, fake test `i1-fake-test.sh`; G5 build md5 `4d98c431…` [measured: on the G5 against its own USB receiver, walk 84 bytes = wTotalLength 84] | The queue's row 144, criteria written 2026-12-14 20:54. Pass: (C1) exit 0 in at most 5 s; (C2) one device, every configuration walked to its `wTotalLength`; (C3) the device's node (USB address, locationID, sessionID), its number of interfaces (0 expected) and the number of user clients the same before and after, no tool process left; (C4) no new `system.log` line with "usb"; (C5) the tool's folder removed, the crash-log count unchanged, `xbox-health.sh` passes. Recorded: each interface with class, subclass, protocol, and each endpoint with address, type, packet size and interval. Expected [inferred]: four pairs of interfaces 255/93/129 and 255/93/130, as on the PC receiver. **Found so** [measured]: section 2.2 | the claim (a test without a restart); not quiet | 0.5 | none to the kernel: user space, read only |
| **I2** (**ran 2026-12-14 21:34**, queue row 145, `docs/input-i2-2026-12-14.md`: C1, C2, C3, C5, C6, C7 PASS; C4 FAIL, both triggers 0 in every report, whether they were pulled is the owner's to say) | `padread`: opens the receiver, sets configuration 1 (only if it has none), opens the pad interfaces (255/93/129), and for 180 s prints joins, leaves and decoded reports; on a join it sends that slot's LED command once; then puts everything back (section 7.1). The pad: one already paired with this console under its own system (no restart for I2). The kind of start of the boot is recorded (an eject start never ran the console's own system). Source `XenonInput/tools/padread.c` with `padproto.h` (the decoder, tested on any host: `padproto-test.c`), runner `i2-run.sh`, fake test `i2-fake-test.sh` | Row 145, criteria written 2026-12-14 21:09. Pass: (C1) `padread` exits 0 and its own state check after equals before, so every put-back step returned ok; (C2) at least one join (`08 80`), its time recorded (the runner cannot know when the pad was switched on, so the study's earlier "within 10 s" is recorded, not judged); (C3) on the slot with reports all 15 named buttons seen; (C4) each of the four stick axes reaches -30000 and +30000, both triggers 255; (C5) a leave (`08 00`) after the join; (C6) the device's node, interfaces and user clients the same before and after, no tool process, no new `system.log` line with "usb"; (C7) the folder removed, the crash-log count unchanged, `xbox-health.sh` passes. Recorded: the LED command's result and the owner's words on the pad's quadrant. **If no join comes:** the owner presses the console's sync button and then the pad's during the same reading; nothing is sent to the SMC (section 8). Under the default's `XenonSMC` the button press leaves no log line (section 1), so only the pipes can show an effect. No join ends the step with the finding "pads paired elsewhere do not join under Tiger", decision D5's question | I1 run first, and its interfaces as expected (else row 145 is rewritten before any run); the claim; the owner at the console with a pad (eyes and hands, no restart) | 1 | low: user space. Unknowns: the radio's state under Tiger, and the Xbox button (pressed last, briefly) |
| **padview** (the owner's wish of 2026-12-14 21:50; queue row 149, written 22:07) | `padview`: a Cocoa window on Tiger that shows the pad live: the 15 buttons lit while pressed, the sticks as dots with the box they reached, the triggers as bars with their maximum, the ring with the slots, the status packets. Reader `padusb.c`: `padread`'s open, configure and put-back as a module (also for I3). A replay mode feeds recorded packets (`--snap` draws PNGs without a screen; the test on the G5). Runner `padview-run.sh`: a replay check of the window first (no device touched), then live up to 300 s | V1 to V7 in row 149 (the window on Tiger, open, a join, 15 of 15 buttons, sticks to ±30000 and both triggers to 250 or more, the put-back on the owner's quit with the state as found, clean and health); V8 the owner's eye | the claim; the owner at the console with the pad; no restart | about 7 minutes on the Xbox | low: user space; as row 145, plus a window in the console session; a SIGKILL would leave the receiver configured until the next boot (no kext names it) |
| **I3** | `padkeys`: I2's reader posts key and mouse events from a mapping file, in the console user's session (as `desk-drive` does) | The mapping is written down before the run. Pass, with Quake 3 1.32c windowed on Apple's renderer and the owner playing 5 minutes: walk in four directions, turn, look up and down, jump, fire, change weapon, open the menu. Each of the 9 works when tried; the owner sees no lag that the keyboard does not have; no key stays down after `padkeys` ends (checked by typing in Terminal); `padkeys` uses under 5 % of one processor (`ps`, 60 s). If posted mouse movement does not turn the view, the right stick posts the turn and look keys instead and the step is run again | the claim; the owner at the console; Quake 3 runs coordinated with `gpu` | 1 to 2 | low: user space; posted movement in a game that holds the pointer [unknown] |
| **I4** (only on decision D2) | `XenonInput.kext`: level B for `02aa`, one `IOHIDDevice` per joined pad | Built on the G5 from clean. Its imports compared with Tiger's `IOUSBHIDDriver` (`nm -u`): no symbol that Tiger's loaded Apple kexts do not export; no 64-bit division; Tiger's link check `kextload -n -t` exit 0. Pass, loaded by hand from `/tmp` under the claim: a HID listing tool sees one GamePad per joined pad with vendor `0x045e`; every button and axis change of I2's list arrives; a pad joins and leaves 5 times without a stuck slot; `kextunload` exit 0 with a pad joined; 30 minutes with a pad in use on the default's three processors without a stop; `xbox-health.sh` passes | the claim; the owner at the console; a panic (rule 12) means a restart, so the owner's go for the run | 3 to 5 | kernel code: a mistake can stop the console, and a panic leaves nothing (rule 12). The SDK's headers are newer than Tiger (section 8) |
| **I5** (only on decision D4) | ioquake3 of the SDL 1.2 time, built on the G5 for Tiger on PowerPC, with I4's game pad | Pass: Quake 3 with analog movement and look from the pad; the same 9 actions as I3 | I4; the 10.4 SDK on the G5 [unknown]; coordination with `gpu`, whose target is the 1.32c executable | 1 to 2 | a second game executable for the GPU work to care about |

Not in this plan: the headset (the odd interfaces), the chatpad, rumble through ForceFeedback, Bluetooth, the infrared remote, the front panel's buttons (grand plan US-4, US-5, US-6), Kinect.

**Where it fits in the grand plan** (the lead's call):

- I1 and I2 answer US-3 ("the module is identified; a driver follows only if the protocol is documented": it is [read]).
- I3 gives US-2's "a game sees the controller's sticks and buttons" for Quake 3, the keyboard way; I4 gives it the HID way, through the built-in receiver instead of a wired pad.

### 7.1 I2: the first write to the receiver, and how it is put back

Opening the receiver and setting its configuration is the first write to that device under Tiger (the lead, about 20:38 on 2026-12-14). Written before I2 is built:

- **What I2 changes, in order.**
  1. `USBDeviceOpen`: the tool's user client takes the device; nothing goes on the bus [read: Tiger's IOUSBLib].
  2. `SetConfiguration(1)`: one standard SET_CONFIGURATION request, the first write. IOUSBFamily then publishes an `IOUSBInterface` for each interface of configuration 1, and matching runs on them [read]. Nothing should match: Apple's HID driver takes only class 3, and the receiver's interfaces are expected to be class 255 [inferred; I1 shows the classes].
  3. `USBInterfaceOpen` on the four pad interfaces, then reads on their interrupt-in pipes; nothing goes to the receiver.
  4. On a join, one LED command (4 bytes) on that slot's interrupt-out pipe: a write to the receiver and the pad, not to the SMC.
- **The state it leaves, and the way back.** At the end, in this order: abort and close the pipes and interfaces (`USBInterfaceClose`), `SetConfiguration(0)` (the device is unconfigured again and its interfaces leave the registry [read: IOUSBFamily]), `USBDeviceClose`. Then I1's state reading must show what it showed before: interfaces 0, the same node (USB address, locationID, sessionID), the same number of user clients, no tool process. Unconfiguring returns the device to the state of every boot so far (nothing configures it) [measured: the look; I1].
- **Never:** `ResetDevice` or `USBDeviceReEnumerate` (the receiver is inside the console; a reset or a new enumeration is a change I2 does not need), and no message to the SMC.
- **If a call does not return.**
  - Before each IOKit call the tool prints a step line ("step: SetConfiguration(1)"), unbuffered, so the host has the last step even if nothing more comes. The host keeps the run's state reading from before the start (rule 12: a panic leaves nothing).
  - The tool's own watchdog ends it after a fixed time per step (exit code 3); the host's `timeout` ends ssh after that.
  - Then one look (the process, the state reading), a wait of up to 20 s (the lost SSH connection ends `padread`'s reading by SIGHUP or SIGPIPE, and its own put-back runs), and one `killall -9` if it still runs. When a user client's process ends, IOUSBFamily closes what it held open: `IOUSBDeviceUserClient::clientDied` calls `clientClose`, which closes the device; `IOUSBInterfaceUserClient::clientClose` closes the pipes and the interface [read: IOUSBFamily-281.4.1]. The configuration stays set.
  - `SetConfiguration` itself sends its request with a 5 s timeout in the kernel, after removing the interfaces synchronously [read: `IOUSBDevice::SetConfiguration`, `TerminateInterfaces`], so it returns within the 10 s watchdog even if the receiver does not answer [inferred].
  - If the configuration stays set or the process cannot be ended: no second try, no `SetConfiguration` from another tool. The state is written into the log and the release, and the lead is told. It ends with the next restart, in a sitting with the owner.
  - The receiver's controller is not the system disk's. `02aa` is on OHCI `5806` (bus 0x05); the stick and the SSD are on EHCI `5805` (bus 0x24) [measured: the look]. If `5806` pairs with `5807`, as the device numbers suggest, a fault there touches the Wi-Fi adapter (bus 0x25), not the system disk [inferred].

## 8. Risks on this hardware

- **The standing rule for the system controller (the lead, about 20:42 on 2026-12-14).** No message that sets anything is ever sent to the SMC on this console. This has been a rule since the fan and power work; the named commands `0x88`, `0x89`/`0x94` and `0x9A` are forbidden outright. `XenonSMC` is never unloaded or reloaded on a running boot.
  - So pairing is never looked for by trying commands, by `input` or by `platform`.
  - What `XenonSMC` already logs may be read. For the sync button (`0x83 0x13`) that is nothing on the default: its line needs the kernel argument `-xesmcdbg` [read].
  - Making the press visible would be a change to `XenonSMC` itself, and so a new boot archive: a sitting. Not part of this plan (a note to `platform`).

- **Pairing (I2).** The receiver may need a command through the SMC before it accepts pads, or to pair one [unknown]. That command is in no source read. Under the standing rule above it can only be read about, written down and put to the owner as one named command (D5).
- **Kernel code (I4 only).**
  - A panic leaves nothing behind (`CLAUDE.md` rule 12): the kext logs before risky steps.
  - The default runs three processors (PIR 0, 2, 4): the driver does its work on its own work loop and command gate, never in the USB completion alone.
  - The project's kernel SDK (`MacPPCKernelSDK` `12b9fac`) has USB headers from a later IOUSBFamily line than Tiger's 2.8.1 (it has `IOUSBControllerV3.h`; `IOHIDInterface.h` is not in Tiger's HID family either) [measured: the files].
  - The SDK's `IOHIDDevice.h` is version-conditional: with a 10.4 minimum it uses reserved slots 0 to 8, as Tiger's `IOHIDFamily-172.8` does [read]. The project's `OSX_VERSION=tiger` builds pass `-mmacosx-version-min=10.2` (`common/kext.mk`), which hides slots 4 to 8 [read]. A HID kext either lives with that (it cannot then override `newLocationIDNumber` and the like) or builds with 10.4 as its minimum.
  - Tiger's link check (`kextload -n -t`) catches a symbol Tiger lacks; it does not catch a wrong slot.
  - Rule 12's import rule is about kexts in the boot archive. `XenonInput` is not needed to boot, would not be in the archive, and is loaded by hand from `/tmp` under the claim. Its imports are still kept to what Apple's own USB and HID kexts import.
  - Installing it in `/System/Library/Extensions` later changes the next boot (rule 12: the driver cache is rebuilt). That is a sitting, and not part of this plan.
- **User space (I1 to I3).** No kernel code runs. The tools run as the console user over SSH, as the `gpu` thread's posting tools do [measured by `gpu`]. They are not run during a GUI stop or restart (the stall of 2026-12-14 came in one; rule 12).
- **The Xbox button on a pad.** On a console the wireless pads can switch the console on [read: free60]. What the button does while Tiger runs is [unknown]. It is pressed last in I2, with the owner at the console.

## 9. Decisions for the owner

| | Question | Proposal | Why |
| --- | --- | --- | --- |
| **D1** | Which controllers? | Answered: "Wireless only" (the owner, 20:25, quoted by the lead) | |
| **D2** | User space first (I1 to I3: no kernel code, no restart); the kernel driver (I4) only later, and only if HID-aware software matters? | **Answered: yes.** The owner, 20:43:03 (desk log): "Yes, go ahead with I1 to I3", with D2 to D4 as proposed | I1 to I3 give Quake 3 a pad with no risk to the system; I4 is kernel code on a machine where a panic leaves nothing |
| **D3** | Our own code under the repository's BSD licence, with 360Controller and Linux `xpad` (both GPL) read as references only? | **Answered: yes** (the owner, 20:43:03, as D2) | GPL code in a BSD kext would make that kext GPL; the protocol facts are enough to write it |
| **D4** | Stay with Quake 3 1.32c (the pad as keyboard and mouse), or also build ioquake3 of the SDL 1.2 time for analog sticks (I5)? | **Answered: 1.32c first** (the owner, 20:43:03, as D2); I5 only after I4, and only if you want analog control | I5 needs I4, and puts a second game executable in front of the GPU work |
| **D5** (only if I2 finds no join; **not needed so far**: in I2 a pad paired before joined at once) | Should `input` read sources for the host command that starts pairing, write down what it would do, and put one named command to you? Or stop at "pads paired elsewhere do not join under Tiger"? | Decide after I2 | The standing rule (section 8): no message that sets anything goes to the SMC, and `XenonSMC` is never reloaded on a running boot. So it cannot be looked for by trying commands. A named command is sent only if you decide on it in your own words |

## 10. Sources read

Read as text on 2026-12-14; nothing saved, nothing run. Each address is also in the lead's notes (`coordination/notes/lead.md`, entries of 20:31 and 20:41).

- Linux `xpad`: `https://raw.githubusercontent.com/torvalds/linux/master/drivers/input/joystick/xpad.c` and `Documentation/input/devices/xpad.rst`. GPL-2.0-or-later.
- The Linux USB ID list: `https://raw.githubusercontent.com/usbids/usbids/master/usb.ids` (Microsoft's entries).
- Colin Munro's pages, `https://tattiebogle.net/ProjectRoot/Xbox360Controller/OsxDriver`, `/UsbInfo` and `/WirelessUsbInfo`: the driver's revisions and the protocols. The driver is under the GPL.
- 360Controller: `https://github.com/360Controller/360Controller`, first commit `e1f77b3840` (2013-09-25, "Initial commit from upstream"): `360Controller/Controller.h`, `360Controller/_60Controller.h`, two `project.pbxproj`, `WirelessGamingReceiver/Info.plist`. GPL-2.0.
- libxenon: `https://github.com/Free60Project/libxenon`, `libxenon/drivers/usb/usbctrl.c` (Broadcom CFE licence) and `libxenon/drivers/xenon_smc/xenon_smc.c`.
- `https://free60.org/Hardware/Console/RF_Module/` and `https://free60.org/Hardware/Console/SMC/`.
- `https://drtrinity-blog.pages.dev/blog/2025/05/12/reversing-the-rf-board-1` ("Reversing the Xbox 360 Front Power Module: The SMC Two-Wire Interface").
- `https://agarmash.com/posts/xbox-360-controller-receiver/`; the READMEs of `https://github.com/agarmash/Xreceiver` and `https://github.com/robot9706/Xbox360RFController`.
- Quake 3: `https://github.com/id-Software/Quake-III-Arena`, `code/macosx/macosx_input.m`, `macosx_sys.m`, `code/client/cl_input.c`. GPL-2.0.
- SDL 1.2: `https://raw.githubusercontent.com/libsdl-org/SDL-1.2/main/src/joystick/darwin/SDL_sysjoystick.c`. LGPL-2.1.
- ioquake3: `https://raw.githubusercontent.com/ioquake/ioq3/main/code/sdl/sdl_input.c` and `Makefile`. GPL-2.0. The 1.36 build script only as a search result (`sources.debian.org`).
- Apple: `https://github.com/apple-oss-distributions/IOHIDFamily`, tag `IOHIDFamily-172.8` (`IOHIDFamily/IOHIDDevice.h`, the build's `Info.plist`, the file list); the tag lists of `IOHIDFamily` and `IOUSBFamily`. Apple Public Source License.
- In this project:
  - `docs/OSX360-GRAND-PLAN.md` (6.9 USB and input), and `coordination/notes/gpu.md` (Quake 3);
  - this repository's `README.md` and `docs/default-boot.md` at `7013d3e`;
  - `docs/network-log.md` (NW-6, branch `network/nw1-rx-hardening`);
  - `XenonSMC/src`, `tools/gpu/desk-drive.c`, `common/kext.mk`, `MacPPCKernelSDK`;
  - the saved Leopard record of 2026-12-13 and Tiger `kextstat` of 2026-12-10, and the look of 2026-12-14 (`docs/input-look-2026-12-14.md`).
