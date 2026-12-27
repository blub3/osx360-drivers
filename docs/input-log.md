# The `input` thread's log

The thread for Xbox 360 controllers under Mac OS X 10.4.11 on the Xbox 360 Slim. Started by the lead on 2026-12-14 at 20:22 on the owner's question of 20:21:37 ("And can we open a new thread to analyze the use of xbox controller in mac OS X?"). Rules: `osx360/CLAUDE.md`; brief: `docs/threads/input.md` (both in the coordination folder). Branch `input/controller-study`; working folder `worktrees/drivers-input`.

Marks: [measured], [read], [inferred], [unknown], as in `docs/input-controller-study.md`.

## 2026-12-14 20:22 to 20:36: task 1, the study, on the host

- **Set up:** worktree `worktrees/drivers-input` on `input/controller-study` from `origin/main` `7013d3e` (20:23). First report to the lead at 20:23.
- **Read in the project:** the grand plan (6.9: US-2 wired pad, US-3 the console's radio module), `README.md` and `docs/default-boot.md` at `7013d3e`, `docs/network-log.md` NW-6 (the USB tree on Tiger of 2026-12-06), the saved Leopard record of 2026-12-13 (the full USB tree with properties), a saved Tiger `kextstat` (2026-12-10, D24a), `coordination/notes/gpu.md` (Quake 3 1.32c), `tools/gpu/desk-drive.c`, `common/kext.mk`, `MacPPCKernelSDK`.
- **Read on the web:** Linux `xpad`, Colin Munro's pages and the 360Controller source, libxenon's `usbctrl.c`, free60, two RF-module projects, id's Quake 3 source, SDL 1.2, ioquake3, Apple's `IOHIDFamily-172.8`. Addresses in the study, section 10, and in `coordination/notes/lead.md` (20:31). Nothing saved, nothing run, no binary or archive fetched.
- **Findings** (details and sources in the study):
  - The console's own receiver for the wireless pads is very probably `045e:02aa` on the internal OHCI bus 0x05, port 4: class 255, full speed, one configuration, no strings, never configured [measured: Leopard record; Tiger 2026-12-06 by `network`]. libxenon drives `0x2aa` as the wireless receiver, four pads on interfaces 0, 2, 4, 6 [read].
  - Nothing in Tiger takes a class 255 device, so it stays unconfigured [measured: "not configured"; inferred: why].
  - The protocol is documented: 20-byte reports, presence `08 80` / `08 00`, LED and rumble commands [read].
  - Quake 3's Mac code (GPL 1.32b) reads only keys and mouse; no joystick path [read].
  - Tiger: IOUSBFamily 2.8.1, IOHIDFamily 1.4.13, kernel 8.11.0 [measured: `kextstat`]. No `IOHIDManager` in Tiger's HID family source [read].
  - The kernel SDK's USB headers are later than Tiger's; its `IOHIDDevice.h` matches Tiger's slot layout only with a 10.4 minimum, and `OSX_VERSION=tiger` builds use 10.2 [measured: files; read].
  - The repository is BSD 3-Clause; 360Controller and `xpad` are GPL [read].
- **Made:** `XenonInput/tools/input-look.sh` (`ec3d42e`, `974047d`): the one read-only look, with an allow-list filter and the desk check in the same command. Host test behind a fake `ssh` on the saved Leopard records: 0 lines with "serial", stand-in host and account names replaced, a quiet claim refused (exit 1) [measured on the host]. Not run on the Xbox. Sent to the lead at 20:32 with the request for a time.
- **Written:** `docs/input-controller-study.md`: the answer, what is there, the protocol, Tiger's stack, the open drivers and their licences, Quake 3, the plan I1 to I5 with criteria written before any run, risks, decisions D1 to D4 for the owner.

## 2026-12-14 20:25 to 20:42: the owner's answer, the look, the study re-centred

- **The owner's controllers:** "Wireless only" (20:25, quoted by the lead at 20:33). The study is now about the built-in receiver; a wired pad, the PC receiver and the Play & Charge cable are options only, with what each would make easier and no recommendation.
- **The look** (`input-look.sh --go` at `974047d`; the lead's "input: look now" of 20:37): 20:37:26 to 20:37:32, exit 0, 0 lines with "serial"; the desk read "free, quiet=no"; the default `l3s`, up 3 h 39 min. Record: `docs/input-look-2026-12-14.md`. Nothing more ran on the Xbox. [measured]
  - The receiver `045e:02aa` ("vend_device"): OHCI `1414:5806`, bus 0x05, port 4, address 2, full speed, class 255/255/255, `bcdDevice` 0x0330, `bMaxPacketSize0` 8, one configuration, no name strings.
  - `IOUSBHIDDriver`'s plist on this disk matches `IOUSBInterface` with `bInterfaceClass` 3 only.
  - `ForceFeedback` and `DrawSprocket` present, InputSprocket absent; `IOHIDLib.plugin` and `IOUSBLib.bundle` present; no game pad driver; no compiler on the Xbox.
  - The four Quake 3 executables: `CGGetLastMouseDelta` once each, none of the joystick, HID, InputSprocket or SDL names.
  - **Lost:** sections 3 (interfaces and drivers) and 4 (HID devices): Tiger's `ioreg` has no `-r` and printed its usage. My mistake: the fake `ssh` test used Leopard's records and a stand-in `ioreg` that accepted `-r`. Fixed in `15d5410` (`-c` alone; the stand-in now refuses `-r`); not run again. Whether the receiver is configured on Tiger tonight is therefore not shown; the earlier records say not.
- **Read since** (study section 10; lead's notes 20:41): our `XenonSMC` gets the sync button as event `0x83 0x13` and only logs it [read]; the SMC drives the front board over a two-wire link, with commands that switch the radio and begin syncing [read: drtrinity]; free60's SMC table has no such command [read]. Play & Charge: Colin Munro says it only charges; the USB ID list names `045e:028f` "Wireless Controller via Plug & Charge Cable" and Linux `xpad` drives `028f` as a pad: open [read].
- **Study changed:** receiver at the centre; section 2.3 (pairing and the radio), 2.4 (options); Tiger's look in 2.1 and 4.1; I2 now starts with a pad paired under Aurora; decision D5 (the SMC pairing command) only if I2 finds no join.

## 2026-12-14 about 20:42 to 20:56: I1 prepared on the host; the standing rule for the SMC

- **The lead's orders** (sent at about 20:38 and 20:42; the lead's messages said 20:39 and 20:44, times not read from `date`, corrected by the lead at 20:57): prepare I1 on the host only (write `usbdesc`, build it on the G5, write its queue row, dry-run its runner behind a fake ssh); not run on the Xbox, not even as a dry run against the real host; it waits for the owner's word and the lead's slot. No look tonight: the Xbox is in `network`'s sitting from about 20:50 to 21:45. Nothing ran on the Xbox in this block.
- **The standing rule, written into the study (section 8) as the lead gave it:** no message that sets anything is ever sent to the system controller on this console (a rule since the fan and power work; the named commands `0x88`, `0x89`/`0x94` and `0x9A` are forbidden outright), and `XenonSMC` is never unloaded or reloaded on a running boot. D5 now asks only whether to read sources and put one named command to the owner, who decides in their own words.
- **Found while reading for D5:** `XenonSMC` logs "Sync button pressed" with `XEDBGLOG`, which prints only when the kernel argument `-xesmcdbg` is set (`include/XenonCommon.hpp`); this console has no boot-args. On the default the sync button leaves no trace that user space can read [read: `main`'s source]. Making it visible is a change to `XenonSMC` (the `platform` thread) and a new boot archive: not proposed, a note only.
- **Made** (`9dcf953`, pushed):
  - `XenonInput/tools/usbdesc.c`: read only; no open, no configuration, no device request, no strings; a 10 s watchdog. G5 build in `~/osx360-build/input/`: gcc exit 0, Mach-O ppc, 18,572 bytes, md5 `4d98c43159b540657e7ac5127ffca156` [measured].
  - Tried on the G5 (Mac OS X 10.5.8) against the G5's own USB receiver `046d:c52b`: one configuration, walk 84 bytes = wTotalLength 84, exit 0 in 0.01 s; `045e:02aa` there: exit 1, no device [measured]. Not Tiger: Tiger's IOUSBLib is 2.8.1 (read in its source, not run).
  - `XenonInput/tools/i1-run.sh` (`--dry`, `--go`, `--print`): the row's steps and criteria C1 to C5; refused unless `input` holds the Xbox. Its remote steps rehearsed on the G5 against the same receiver (20:52), in a folder under `~/osx360-build/input/`: node, 3 interfaces and 6 user clients the same before and after, 0 new usb lines, the folder removed [measured]. A first version counted 4 interfaces for a device with 3 (properties of the device itself are printed too); fixed before the commit, by counting only objects of class `IOUSBInterface`.
  - `XenonInput/tools/i1-fake-test.sh`: 13 cases behind a fake ssh and a fake desk (pass, dry, not the holder, wrong G5 build, no device, bad copy, claim lost, hang, walk failed, node changed, new usb line, system.log unreadable, health failed): 13 of 13 [measured on the host]. Three deliberate faults in a throwaway copy of the runner each made cases fail: a copy sent with `-n` (8 cases), no second claim check (1), C4 always passing (1).
- **Queue row 144** (I1) written at 20:54 with criteria C1 to C5, base the running `l3s` boot, no one at the console, waiting for the owner's word and the lead's slot.
- **Study:** section 7.1, I2's first write to the receiver and the way back (close the interfaces, `SetConfiguration(0)`, close the device; I1's state reading must match; never a reset or re-enumeration; if a call does not return: step lines, watchdog, host timeout, one look, one `killall -9`, no second try, the state left for the next restart in a sitting). I2's fallback no longer "checks the `XenonSMC` event": the default logs none.

## 2026-12-14 20:57: the owner's go for I1 to I3

- **The owner, 20:43:03** (desk log, the lead's question): "Yes, go ahead with I1 to I3", with D2, D3 and D4 as proposed: user space first; our own code, the GPL drivers as references only; Quake 3 as installed first. Relayed by the lead at 20:57 and checked in `coordination/xbox/log.md`. Study section 9 updated.
- **The lead's conditions:** each run in a slot the lead names, I1 and I2 under the claim, each with its row and criteria first and a dry run behind a fake ssh; I2 and I3 need the owner with a pad at the console, announced by the lead; I2's row carries the receiver's state after the first write and what happens if a call does not return; nothing to the system controller; nothing in /System, no kext, no restart; no slot before `network`'s sitting ends (about 21:45, the lead's word then).
- Row 144 updated: the owner's go; the base is the boot the lead names (at 20:56 the Xbox ran `network`'s test entry `nw1l`, not `l3s`); about 2 minutes on the Xbox, a slot of 5.

## 2026-12-14 20:58 to 21:10: I2 prepared on the host (padread, row 145)

- **Read** (IOUSBFamily-281.4.1 through `gh api`, nothing saved): `IOUSBDevice::SetConfiguration` (needs the device open; removes the interfaces synchronously, then SET_CONFIGURATION with a 5 s timeout; configuration 0 makes no interfaces); `IOUSBDeviceUserClient::clientDied` and `IOUSBInterfaceUserClient::clientClose` (a process that ends has the device, its pipes and interfaces closed); `IOUSBDeviceClass::CreateInterfaceIterator` (needs only an attached device). Study 7.1 updated from inferred to read where it applies.
- **Made** (`066273c`, pushed):
  - `padproto.h`: the decoder in plain C (presence, report, info, status; 15 named buttons; the LED command). An info packet differs per pad and is never printed raw. `padproto-test.c`: 48 of 48 checks on Linux and on the G5 (PowerPC, big-endian) [measured].
  - `padread.c`: open, SetConfiguration(1) only if the receiver has no interfaces, the pad interfaces (255/93/129) read for N s, one LED command per join, the put-back in study 7.1's order, the interface count checked after. A step line and a 10 s watchdog before each IOKit call; SIGHUP, SIGPIPE, SIGTERM, SIGINT end the reading and the put-back still runs. Built on the G5: no warnings, md5 `1760de03315c1025645196b3d2c58e7a`, 27,672 bytes. Run on the G5 (no receiver there): exit 1, nothing changed; bad arguments exit 2 [measured]. Never run against a receiver.
  - `i2-run.sh` and `i2-fake-test.sh`: 17 of 17 cases. Three deliberate faults in a throwaway copy: two caught at once; the third (C5 not checking that the leave came after the join) passed all 16 cases, so a 17th case (a leave before the join) was added and catches it [measured on the host].
  - `i1-run.sh` also records the kexts whose plists name vendor 1118 (any could take an interface once I2 configures the receiver); not a criterion. Fake test 13 of 13 again; on the G5 the listing found 2 of 412 kexts [measured].
- **Queue row 145** (I2) written at 21:09: the owner at the console with a pad already paired with this console; the state left and what happens if a call does not return are in the row, as the lead asked; criteria C1 to C7; after row 144. Row 144 names the runner change.

## 2026-12-14 21:13: I1 on the Xbox, PASS (queue row 144)

- **The slot:** the lead's "input: I1 now" (after `network`'s sitting; the owner's go 20:43:03). The default `l3s`, boot 21:11:22 by the owner's eject, three processors, cache boot (BootXCacheHits 0xc3), the nine drivers from the archive, no panic.log. Claimed 21:13, released 21:13:34. The lead's stall watch ran alongside (left alone).
- **Run** (`i1-run.sh --go` at `c5c6b71`, 21:13:05 to 21:13:26, record `docs/input-i1-2026-12-14.md`) [measured]:
  - C1 PASS: exit 0 in 0.054 s. C2 PASS: one device, one configuration, walk 321 bytes = wTotalLength 321.
  - C3 PASS: the node (USB address 2, locationID 0x05400000, sessionID unchanged), 0 interfaces, 0 user clients before and after; no usbdesc process. C4 PASS: no new usb line in system.log (3210 lines before and after). C5 PASS: folder removed, crash logs 20 unchanged, HEALTH PASS.
  - Not judged: both state readings printed one line "ioreg: error: can't obtain properties." (Tiger's `ioreg` on some object; the same before and after; the counts printed). Which command printed it is not known; I2's runner reads the same way.
- **What the receiver is** [measured]: one configuration (value 1, 260 mA, bus-powered); interfaces 0, 2, 4, 6 are 255/93/129 with interrupt IN 0x81/0x83/0x85/0x87 (32 bytes, 1 ms) and OUT 0x01/0x03/0x05/0x07 (32 bytes, 8 ms); interfaces 1, 3, 5, 7 are 255/93/130 (IN every 2 ms, OUT every 4 ms); a vendor descriptor of type 0x22 in each. The PC receiver's layout as the sources give it [read]; libxenon's pad interfaces 0, 2, 4, 6 [read]. Row 145 (I2) stands as written: `padread` opens the protocol-129 interfaces.
- **Recorded:** of 314 kexts on the Xbox only `BroadcomUSBBluetoothHCIController` names vendor 1118, none product 682.
- Reported to the lead at about 21:14 in 5 lines.

## 2026-12-14 21:32 to 21:38: I2 on the Xbox (queue row 145): a pad read; C4 FAIL on the triggers

- **The slot:** the owner's "yes" of 21:32:29 (desk note) and the lead's "I2 now"; the owner had the five steps since 21:14. The default `l3s`, boot 21:11:22 by the owner's eject, three processors, cache boot. Claimed 21:33, released 21:38:19. The lead's stall watch ran alongside (left alone).
- **Changed before the run:** `i2-run.sh` got `I2_START_AT` (start at a time told to the owner); fake cases pass, hang, no-join and the start-time path passed again (21:33). The lead had "input: I2 listens from 21:34:34 to 21:37:34" at about 21:33:56.
- **Run** (21:33:54 to 21:37:45, record `docs/input-i2-2026-12-14.md`) [measured]:
  - USBDeviceOpen, then **SetConfiguration(1) ok in 0.255 s**: the first write to the receiver under Tiger. Four pad interfaces (0, 2, 4, 6) opened; pipes as I1 found them.
  - **Join `08 80` on slot 0 at 0.302 s** (21:34:34.3): the pad was on already and joined as soon as the receiver was configured. The info packet at once; the LED command `00 00 08 42` sent and completed (0x0). No sync button, nothing to the SMC.
  - 1,321 reports. The 15 buttons in the given order from 46.7 s (up) to 70.6 s (the Xbox button); the sticks from 70.6 s to 85.0 s, each axis to -32768 and +32767. **Both triggers 0 in every report.** Leave `08 00` at 86.8 s.
  - Also: 265 status packets `00 00 00 f0` (the first 19 at 12.2 to 14.0 s), 5 packets `00 f8 02 00` (kind unknown), no read error.
  - Put-back: 4 aborts, 4 interface closes, SetConfiguration(0) (0.034 s) and USBDeviceClose all 0x0; "state after: interfaces 0 (before 0)".
  - C1 PASS, C2 PASS, C3 PASS (15 of 15), **C4 FAIL (triggers max 0; the four stick axes passed)**, C5 PASS, C6 PASS (node, sessionID, interfaces 0/0, user clients 0/0, no new usb line), C7 PASS (HEALTH PASS 21:37:45, crash logs 20). Verdict I2 FAIL as written.
- **What it settles** [measured]: under Tiger, from user space, the console's receiver works: configured, a pad paired before joins at once, every button and both sticks arrive in the documented report layout, and the receiver goes back to not configured. The radio is on after an eject start, when the console's own system never ran. D5 is not needed for a pad paired before.
- **Open:** the triggers. The pad left 2 s after the last stick movement, so they may not have been pulled; if they were, the trigger bytes are not where the sources put them (byte 4 and 5 of the report), although buttons (bytes 2, 3) and sticks (6 to 13) of the same report decode correctly. Asked of the owner through the lead at 21:38.
- Reported to the lead at about 21:38 in 8 lines.

## 2026-12-14 21:50: the owner on I2, and a new task: padview

- **The owner, 21:50:14** (desk note, relayed by the lead): "Sorry, I think I forgot the triggers, The ring of light showed one connected controller. A small tool with all buttons shown and lighting up when pressed would be perfect. I will be away for some minutes. Please continue on everything".
- So I2's C4 is **not tried**, not a decoding fault: the verdict stays FAIL as the criteria say, and the triggers are still owed. The LED command worked by the owner's eye (one quadrant lit). Row 145 says so.
- **New task from the lead (from the owner's wish), before I3:** `padview`, a Tiger program in the console user's session that shows the pad: the 15 buttons lighting while pressed, the two sticks as moving dots, the two triggers as bars, the slot and the status from the packets. The lead's conditions: built on the G5 for Tiger on PowerPC (10.4 SDK; Cocoa or Carbon, verified on the G5 first); a replay mode first (recorded packets from tonight's run), which is also its test; the reader is `padread`'s code with the same open, configure and put-back, the put-back also on quit and on a signal; started in the console user's session as `gpu`'s tools start GUI programs (read only); nothing in /System or /Library, the app in a folder of `input`'s in the home folder; no kext; its row with criteria first; a fake-ssh dry run; then the minutes and the owner's steps to the lead. It is also the triggers' test.

## 2026-12-14 21:51 to 22:08: padview built and tested on the G5; queue row 149

- **Built** (on the G5 in `~/osx360-build/input/`, ppc, 10.4u SDK; md5 `4394df10cff7aa080b03aa1cc5e41767`, 73,480 bytes):
  - `padusb.c`/`.h`: `padread`'s open, configure-if-unconfigured and put-back as a module, with the same step lines and the 10 s watchdog. `padread` itself is unchanged.
  - `padview.m`: Cocoa without a nib. The drawing is Quartz, the same code for the window and for PNG pictures.
  - `padview-bundle.sh` makes `padview.app`, which reads its arguments from `padview.args` next to it when started by `open`.
- **How `gpu` starts GUI programs** (read only, `tools/gpu/chess.sh` on `gpu/xenos-driver`): a wrapper app started by `open` from SSH in the console session. padview is its own app, so it needs no wrapper.
- **Tests on the G5** (Leopard, its console session) [measured]:
  - Replay pictures (`--snap`, no screen), each checked by eye:
    - tonight's I2 record at 0.2, 1, 46.75 (up lit), 57.2, 70.6, 84.9 and 87 s;
    - a made-up file covering what I2 lacks: triggers 128/255 and 255/64, all 15 buttons at once, the sticks in the corners, and a second slot that changes the ring and stays shown after the first one leaves.
  - The window: started by `open` with a replay, visible, key window, the app active, its own picture drawn through AppKit. `screencapture` over SSH writes nothing on Leopard, so `--shot`/`--end-shot` take the picture from inside.
  - Quit at the time limit, on SIGTERM, and on a quit request (the same path as Cmd-Q): each ran the end (summary and `done, exit 0`), with no process left.
  - The runner's replay step done by hand: passed.
- **Runner** `padview-run.sh` (row 149):
  - `padview-fake-test.sh`: 20 of 20 cases; three planted faults (trigger threshold, quit kind, window line) each caught.
  - The real `--dry` prints the plan and contacts nothing.
- Not tested: live reading in padview. The G5 has no receiver. The calls are `padread`'s from I2, in the same order, but the module is new code: V2 and V6 test it on the Xbox.

## 2026-12-14 22:17 to 22:27: padview on the Xbox (row 149); the text fault; the plan

- **Row 149** (claimed 22:18, released 22:25:08; record `docs/input-padview-2026-12-14.md`):
  - PASS: V1, V2, V3, V6, V7.
  - FAIL: V4 (8 of 15 buttons pressed) and V5 (on the right stick only).
  - Both triggers reached 255: the trigger bytes decode right, and I2's C4 is answered.
  - The replay window appeared on Tiger.
  - The pad joined 4.4 s after the open.
  - The put-back ran at the time limit: interfaces 0 before and after.
  - Kept as the owner's tool: `~/osx360-input/padview.app` (build `4394df10`) and the replay.
- **The owner's eye, 22:21:18:** "It is working. I pressed buttons and used the joysticks. But the font is to large."
  The lead read the photo: every label was about five times too large, and the shapes were right.
- **Found** [measured]: the run's own pictures, drawn by AppKit's `cacheDisplayInRect` (a fresh bitmap), show the text
  right on Tiger. So that path cannot show the fault.
- **Cause** [inference]: the window's own context on Tiger has a text matrix that is not the identity, and my code
  assumed the identity (Leopard's case).
- **Fix** (build `01cf6c4d`, 73,616 bytes):
  - the text matrix is reset before each label;
  - `--shot` and `--end-shot` read the window's own pixels (`initWithFocusedViewRect`), the same as the screen shows.
  Checked on Leopard; not yet on Tiger.
- **The owner, 22:24:05:** "the pad view application can we use and develop further, especially for configuring the
  xbox controller and checking the connection of more than one." The lead's reading went into
  `docs/input-padview-plan.md`: P1 text and triggers, P2 four slots with Identify and Rumble, P3 the mapping file, P4
  editing, P5 Send (padkeys inside padview: the receiver opens for one program at a time).

## 2026-12-14 22:28 to 22:34: P1 on Tiger (row 152): the text fault pictured, the fix installed

- **The lead's privacy condition** (22:31): a picture of the Xbox's screen shows the owner's desktop.
  - So padview got `--crop` (build `fe7a9602`, 77,996 bytes; checked on the G5): `padview-pic.sh` cuts each screen
    picture to padview's window on the Xbox, using the frame from the log, and deletes the full picture there.
  - No screen picture is committed. The window rectangles stay in `~/xbox-test-logs/pvpic-20261214-223217`.
- **My slip:** rows 149 and 152 had been written with real line breaks inside the queue table, and row 149's RAN line
  had landed mid-row. Repaired at 22:31: each is one row again (`<br>` between its items), and every other row was
  checked unchanged.
- **Row 152** (claimed 22:32, released 22:33:35) [measured]:
  - **P1a PASS:** the owner's app as it was (`4394df10`) shows on the real screen labels many times too large: the
    LB label 80 px tall where 8 is meant.
  - **P1b PASS:** the fix (`fe7a9602`) shows every label in its shape. In 7 label regions height and width equal the
    G5's to the pixel, and the shot is pixel-identical to the screen in 6 regions.
  - **P1c PASS:** interfaces 0 before and after, no padview left, HEALTH PASS.
  - **Installed** as `~/osx360-input/padview.app`.
  - `padview-run.sh` is pinned to `fe7a9602` (fake cases pass, dry and replay-nowindow rerun).
- **Cause, confirmed:** the window's own context on Tiger has a text matrix that is not the identity. Resetting it
  before each label fixes the size. The fresh bitmaps of `cacheDisplayInRect` and of `--snap` never had the fault.

## 2026-12-14 22:34 to 22:39: the owner's second look (row 149 again, the fixed build)

- **The owner:**
  - 22:34:55: "Can you please show again".
  - 22:36:38: "The text is right now, everything reacts".
- **Run:** claimed 22:34, released 22:38:15; record `docs/input-padview2-2026-12-14.md`.
- **Result:**
  - V1, V2, V6, V7 PASS. Ended by the owner's Cmd-Q at 76.9 s; interfaces 0 before and after.
  - Both triggers 255.
  - 12 of 15 buttons: the Xbox button and both stick clicks not pressed.
  - Left y reached only -13143; right x only -12118..1806.
- **Finding** [measured]: after `SetConfiguration(1)` the pad, already on, sent nothing for 55.4 s. Then it sent reports
  with no join packet and no info packet before them. In I2 and in row 149 the join came at 0.3 s and 4.4 s.
  - So padview must not wait for a join: a slot is present from its first report. padview already does this, so the
    window showed the pad.
  - The LED command, sent only on a join, was not sent. P2's Identify gives it by hand.
  - Why the pad was silent for 55 s is not known [unknown].

## 2026-12-14 22:39 to 22:44: P2 written and drawn on the G5

- **`padusb_rumble`:** the 12-byte command [read: Linux xpad] on the slot's out pipe, with separate "on" and "off"
  buffers, so an "off" is never blocked by a pending "on". The completion finds its slot from the buffer: a
  completion's arg0 is the byte count.
- **padview:**
  - a strip of four slot boxes above the pad (window 640 x 520);
  - Identify (`padusb_led`) and Rumble (0x40/0x40, off after 0.5 s; every rumbling slot is stopped before the put-back);
  - a click on a box holds that slot in the picture;
  - `--click T:X,Y` for the snapshot test.
- **G5 build `42450b0a`** (86,676 bytes): a four-slot replay with three clicks. Slot 1 Identify and Rumble and slot 2 held
  act as their rectangles say. The picture was checked by eye. The quadrant marks are at TL, TR, BL, BR for slots 0
  to 3, measured from the picture after one fix.
- **Not tested:**
  - the window's `mouseDown:` path (no click can be posted on the G5 from here);
  - rumble on a pad.

## 2026-12-14 22:51 to 22:56: P2 on the Xbox (row 154): PASS

- **The owner:** 22:51:33, "Then run the padview test with Identify and Rumble". One pad.
- **Run:** claimed 22:51, released 22:55:26; record `docs/input-p2-2026-12-14.md`.
- **Result: P2 PASS.**
  - Identify: 3 clicks, LED 0x0.
  - Rumble: 6 clicks, on and off 0x0, each off 0.51 to 0.53 s after its on. These were the first rumble writes
    [measured: the pipe took them; the shake is the owner's to say].
  - Only slot 0 sent packets.
- **The Tiger window's own picture:** slot 0 "a pad", slots 1 to 3 "no pad, nothing received", Identify and Rumble
  enabled.
- **Packets:** the pad left at 7.7 s and joined at 13.7 s, so the LED was sent at the join as well.

## 2026-12-14 22:57 to 22:59: P3, the mapping module

- **`XenonInput/tools/padmap.c/.h`:**
  - the mapping file's parser (`[profile NAME]`, `deadzone`, `threshold`, `CONTROL key NAME`, `CONTROL mouse
    buttonN`, `AXIS mouse dx|dy SCALE`, `none`);
  - a table of Mac virtual key codes;
  - the built-in `quake3` profile [Quake 3's default binds from memory, to be checked against the Xbox's
    q3config.cfg];
  - `pm_step`, once per tick: key and button downs and ups, counted per key, so two controls on one key give one
    down and one up; the ups go before the downs; the mouse move keeps its fraction for the next tick;
  - `pm_release` for Send off, a leave, a profile change and quit.
- **`padmap-test.c`** PASS on this host and on the G5 (ppc, 10.4 SDK):
  - the built-in profile's labels;
  - counted keys, the trigger threshold, the dead zone edge, the mouse scale and its kept fraction, the release;
  - eight parse errors with their line numbers; two profiles.

## 2026-12-14 22:59 to 23:03: P3 in padview (host and G5 only)

- **padview with padmap:**
  - **The map file:** `padmap.txt` beside `padview.app`, written from the built-in profile when missing, or
    `--map FILE`.
  - **The window:** it grows to 640 x 548, with a send row above the slot strip: "Send: off/on", the profile (a click
    moves to the next), and the last key or button sent. Every control's mapping is drawn small and blue beside it.
  - **Send:** off at each start; in a live run only the owner's click turns it on (`--send-on` works in a replay only).
    The shown pad's changes go out through `CGPostKeyboardEvent` and `CGPostMouseEvent`. A leave, another slot, Send
    off, a profile change and quit release every key and button. A replay never posts; `--dry-send` logs and posts
    nothing.
  - **The log:** `send: key N down/up`, `send: mouse button N`, the first 40 moves, and `send summary: ...` at the
    end.
- **G5 build `af2ea60b`** (108,624 bytes), replay `p3.txt` with `--send-on`, checked in the log:
  - a gave space; y and back together gave one tab down and one up (counted);
  - rt 200 gave mouse 1; ly 20000 gave the up arrow; rx at the edge moved the mouse 14 a tick (8 ticks);
  - lb gave `[`; lx -30000 gave the comma;
  - the leave released both keys.
  - A Send click in `--snap` turned Send on, and the keys held went down; quit released them.
  - The picture, checked by eye: the labels beside every control, and the send row.
- **Not tested:**
  - posting itself (only on Tiger, with the owner);
  - the window's own clicks;
  - the Quake 3 binds against the Xbox's `q3config.cfg`.

## 2026-12-14 23:03 to 23:06: Identify that cannot be missed (queue row 155)

- **The owner** (about 23:01, through the lead): "I honestly didn't notice anything when I clicked identify. Can I try
  again?" So in row 154 the three LED commands returned 0x0, but the ring showed no change to the eye.
- **Read in Linux xpad's source** (`xpad_send_led_command`, the wireless case):
  - byte 3 = `0x40 + command`;
  - command 2 + slot is "that quadrant blinks, then on"; on a ring already showing it, that looks like no change;
  - command 10 is "rotate";
  - the rumble bytes there match padusb's.
- **The change:**
  - `padusb_led_cmd(slot, command)`.
  - Identify now sends 10 (rotate) for 2 s, then 2 + slot.
  - The box says "ring: rotating, N s more", then "ring: light N again", in white.
  - A second click within the 2 s is ignored; a quit within the 2 s sends 2 + slot before the put-back.
- **G5 build `1b6aca81`** (108,652 bytes; it also carries P3):
  - a replay picture of both phases, checked by eye;
  - P3's dry replay unchanged (5 key downs, 1 button down, 8 moves).
- **The runner:** pinned to `1b6aca81`; the owner's line tells of the rotation; fake cases 25 of 25.

## 2026-12-14 23:06 to 23:10: Quake 3's binds read; P3's runner (row 156)

- **A look (the lead's words; the lead held the desk, quiet=no):**
  - `find` by name: `q3config.cfg` in `/Applications/Quake 3/baseq3`, in `/Applications/Quake 3/Q2K5` (a mod), and in
    the home folder's `Library/Application Support/Quake3/baseq3`.
  - Only the bind lines were read: 50 lines, the home copy and the baseq3 copy the same.
  - The binds [measured]:
    - movement: w a s d (and the arrows);
    - space +moveup, c +movedown;
    - mouse1 and ctrl +attack, mouse2 +strafe, mouse3 +zoom;
    - enter +button2, tab +scores, escape togglemenu;
    - `[` and `]` weapprev/weapnext; shift +speed; 1 to 9 the weapons.
  - My memory was wrong on comma and period (not bound).
  - gpu's `q3.sh` (read on its branch) sets no binds, only video `+set` lines.
- **The quake3 profile corrected:**
  - left stick w a s d;
  - LT mouse 3 (+zoom), not mouse 2 (+strafe).
  - `padmap-test` PASS on Linux and the G5.
  - G5 build `76f32616` (108,652 bytes): the dry replay gives w and a now.
  - Row 155 moved to this build, so the `padmap.txt` it writes is the corrected one (`1b6aca81` is not to be used).
- **`padview-run.sh PV_P3=1`:**
  - The runner opens TextEdit before padview, and quits it unsaved afterwards, only if it opened it.
  - Its checks:
    - P3a: the mapping read;
    - P3b: Send on only after a click;
    - P3c: every key and button down has its up; at least 4 key downs; posted;
    - P3d: at least 1 move;
    - P3e: no CGPost error.
- **`padview-fake-test.sh`:** 31 of 31, six P3 cases.
- **Queue row 156** (TextEdit; one pad, about 5 min). Quake 3 is left for a second row: gpu's `q3.sh` is gpu's test.

## 2026-12-14 23:10 to 23:17: row 155 on the Xbox, Identify that rotates: P2 PASS

- **The owner:**
  - 23:03:02: "Can I try again?"
  - 23:08:34, after a try with the old build: "I could not see anything while pushing identify."
- **Run:** claimed 23:10, released 23:16:13; record `docs/input-identify-2026-12-14.md`.
- **Result: P2 PASS.**
  - Two Identify clicks; each sent rotate `4a`, then `42` 2.0 s later, every result 0x0 [measured: the pipe took
    them].
  - Whether the ring rotated: the owner's word, through the lead.
  - Every stick axis reached its ends (V5 PASS).
  - `padmap.txt` was written with the corrected profile; Send was not clicked.
- **If the owner saw nothing again:** the next build shows the bytes sent and their result in the slot's box (the
  lead's word).

## 2026-12-14 23:17 to 23:19: the owner's two wishes in the P3 build (row 156)

- **`padusb_presence(slot)`:** Linux xpad's presence inquiry, `08 00 0f c0 00 ...` (12 bytes on the slot's OUT pipe),
  with its own buffer and completion line.
- **padview:**
  - sends the presence inquiry to every slot right after the configure, and on a "Rescan" button (the send row's right
    end);
  - a report with the Xbox button newly pressed lights that pad's box blue for 1.5 s ("Xbox button: this pad").
- **G5 build `924b8497`** (112,820 bytes):
  - a replay with an Xbox button press lit slot 1's box; a Rescan click in a replay logged "nothing sent";
  - the picture was checked by eye;
  - P3's dry replay is unchanged.
- **`padview-run.sh`:** pinned to `924b8497`, with P3f: the inquiry's results 0x0 and a join within 3 s; the owner
  switches the pad on before the start.
- **`padview-fake-test.sh`:** 32 of 32.
- **Row 156** updated. Not on the Xbox yet: whether the receiver answers the inquiry with a join [unknown until the
  row].

## 2026-12-14 23:20 to 23:22: a second Quake 3 profile; the rows for the morning

- **The owner went to bed at 23:18:07** (the lead): no console row tonight.
- **`padmap.c`:**
  - new keys: home, pageup, forwarddelete, end, pagedown;
  - a second built-in profile `quake3-keys`: the right stick turns with the arrows and looks with page down
    (`+lookup`) and forward delete (`+lookdown`) [assumed: Quake 3's PGDN and DEL on a Mac keyboard]; its click is
    `end` (centerview). This is in case Quake 3 takes no posted mouse moves while it holds the pointer [unknown].
  - `padmap-test` PASS on Linux and the G5, with turn and look in the second profile.
- **G5 build `92ebea09`** (112,820 bytes): a replay wrote the new two-profile file into a fresh folder, and a click on
  the profile switched to `quake3-keys` (held keys released, then pressed again). The picture was checked by eye.
- **`padview-run.sh`:** pinned to `92ebea09`. It removes `padmap.txt` only if it is still the unchanged built-in text of
  `76f32616` (md5 `3c3fc645`), so padview writes the new one; a file the owner changed is kept.
- **`padview-fake-test.sh`:** 32 of 32.
- **Queue:**
  - row 156 (TextEdit; build `92ebea09`) is first;
  - row 157 (Quake 3 with the pad; who starts the game is the lead's word) is second.

## 2026-12-15 07:30 to 07:36: ready for row 156; the switch for row 157

- **The owner is up** (desk note 07:28:59, the lead). Nothing run on the Xbox: rows 156 and 157 wait for the lead's
  "input: row 156 now".
- **Checked on the host at 07:30:** the branch at `54c2fbf` (= GitHub); the G5's `padview` md5 `92ebea09`, 112,820
  bytes (the runner's pin); the runner's host-only `--dry` as left; `padview-fake-test.sh` 32 of 32.
- **Row 157's handover** (the lead accepted it, on one condition):
  - gpu claims and starts q3.sh in the background with a map, then releases, naming the quit time;
  - input claims with the purpose "row 157; gpu's q3.sh, started under gpu's claim at HH:MM, still runs until
    HH:MM:SS";
  - input runs padview;
  - q3.sh's quit and results then run on under input's claim.
  - The reason: q3.sh needs the desk to name gpu (it checks only at its start), and padview-run.sh needs input; q3.sh
    quits the game itself after Q3_SECONDS (at most 599).
- **`padview-run.sh` `PV_TEXTEDIT`** (`dfb0c44`, the lead's yes):
  - Default: PV_P3. With PV_P3=1 and PV_TEXTEDIT=0 (row 157):
    - no TextEdit;
    - the game's owner lines;
    - P3d NOT-JUDGED when the pointer moved 0 times and the log shows `send: profile quake3-keys`.
  - Row 156's live commands are unchanged (diffed).
  - `padview-fake-test.sh`: 38 of 38. The four game and dry cases fail against the old runner.
- **Queue:** row 157 holds the handover; row 156 names the runner `dfb0c44`.

## 2026-12-15 07:36 to 07:42: row 156 on the Xbox, P3 into TextEdit: PASS

- **The owner at the console** (07:33:57: "I am at the television"); the lead's "input: row 156 now".
- **The desk:** claimed 07:36:46, released 07:42:07; `l3s`, the boot of 12-14 21:11:22. Runner `dfb0c44` with
  `PV_P3=1`, build `92ebea09`, 07:37:43 to 07:41:57.
- **P3 PASS** by V1, V2, V6, V7, P2c, P3a to P3f (`docs/input-p3-2026-12-15.md`).
- **The presence inquiry** found the pad that was already on: slot 0's join came 0.017 s after it, and slots 1 to 3
  answered leave. No battery pull, the owner's first wish of 23:14:27.
- **Sent:**
  - 9 key downs, all paired (space, c, return, tab, w, a, d, a, s);
  - 26 pointer moves;
  - 0 post errors.
- **The Xbox button** lit slot 0's box both times (the second wish).
- **The quit:** Cmd-Q with Send on released everything. Put back as found; HEALTH PASS.
- **The owner's eye:** 07:41:11 "It wrote text and moved"; 07:42:34 "Yes it shows itself and yes the light blue
  appeared. All windows closed". Both wishes work.

## 2026-12-15 07:43 to 07:55: row 157 postponed by the owner

- **The owner** (desk note 07:54:56): "The test controlling quake 3 with the controller we can postpone until we have
  at least 30fps in the game." And on the morning's work: "You are doing a great job so far. I love our progress."
- **Queue row 157** is marked POSTPONED: kept as written, not run.
- **Ready when it comes:** build `92ebea09`, and runner `dfb0c44` with `PV_TEXTEDIT=0`.

## 2026-12-15 08:30 to 08:35: the two-pad row written (queue 162)

- **The owner has a second wireless pad** (desk note 08:29:38, "Yes to all", the lead's question 2).
- **`padview-run.sh` `PV_TWO=1`** (`f259bc2`): the two-pad row's owner lines and verdict "TWO PASS by V1, V2, V6, V7,
  T0 to T5":
  - T0: 2 slots with packets.
  - T1: the inquiry finds both, each in its own slot, within 3 s.
  - T2: Identify on each pad slot.
  - T3: Rumble on each pad slot, the off within 1 s.
  - T4: the Xbox button on each pad slot.
  - T5: 0 read errors, 0 short packets, and A pressed together on both pads. Each slot must show the same count, 8 or
    more, each with its release, and the n-th presses within 0.5 s. A lost report would show as a press missing on
    one slot (the reports carry no counter, so a missing press is what can be counted).
- **No new padview build:** `92ebea09` logs every button change.
- **`padview-fake-test.sh`:** 46 of 46, eight of them new two-pad cases; three of them fail against the runner before.
- **Queue row 162** is written with the criteria first, about 5 minutes; the lead names the slot.

## 2026-12-15 08:39 to 08:47: row 162 on the Xbox, two pads: T0 to T4 PASS, T5 not exercised

- **The owner at the console with two pads** (08:39:16). Claimed 08:39:44, released 08:46:03; `l3s`, the new boot
  of 08:17:13. Runner `f259bc2` with `PV_TWO=1`, from 08:40:34 to 08:45:55.
- **TWO FAIL on T5 alone** (`docs/input-two-2026-12-15.md`):
  - The inquiry found both pads that were already on: slots 0 and 1 joined 0.017 s after it.
  - Identify, Rumble and the Xbox button each reached their own slot, with all results 0x0.
  - 0 read errors, 0 short packets.
  - But A was pressed once per pad, 23.1 s apart: the owner tried the buttons on one pad after the other. So the
    lost-report part was not exercised.
- **The owner:** 08:40:23 "They keep blinking." (before the start); 08:44:35 "Everything I tested worked." That
  covers steps 2 to 4, plus every button, both triggers and both sticks on each pad in turn.
- **Finding:** after a fresh boot the pads link only with the receiver's first configure.
  - SetConfiguration(1) ended at 0.271 s, the inquiry went out at 0.300 s, and both pads joined at 0.317 s.
  - That is 0.046 s after the configure and 0.017 s after the inquiry, the same as row 156's pad, which was already
    linked.
  - Whether the inquiry or the pads' own search brought them in is not separated.
- **Open:** step 5 alone again (about 3 minutes), on the lead's slot.

## 2026-12-15 08:52 to 08:55: row 162's rerun of step 5: T5 PASS; row 162 complete

- **The owner:** "Yes we can do the rerun" (08:52:02). Claimed 08:52:14, released 08:54:41. `PV_TWO=1
  PV_SECONDS=180`, from 08:52:41 to 08:54:35.
- **T5 PASS:**
  - A pressed 10 times on each pad, each released;
  - the pairs 0.000 to 0.101 s apart (median 0.012 s);
  - 0 read errors, 0 short packets;
  - 147 and 151 reports, both slots in the same second for 25 seconds.
- **T0 and T1 PASS again;** T2 to T4 were not asked for in the rerun.
- **Row 162 complete:** T0 to T4 from 08:40, T5 from 08:52 (`docs/input-two-2026-12-15.md`).

## 2026-12-27 18:46: the burst block (host and G5 only; the lead's message of 18:46)

The owner's words of 16:01 and 18:45 (desk log, by the lead): use the week's budget for progress before 19:00, and
work on as far as the 5-hour window allows. Stop when the 5-hour window is above 65 % (46 % at 18:47).

## Next step

I1 passed (21:13, row 144). I2 ran (21:34, row 145): a pad read under Tiger; the triggers were not tried (the owner, 21:50).

1. **Done:**
   - P2: row 154 PASS, and row 155 with the rotating Identify ("Now everything works").
   - P3: row 156 PASS on 12-15. The owner's eye: "It wrote text and moved"; "Yes it shows itself and yes the light
     blue appeared". Both wishes of 12-14 23:14:27 work.
2. **Row 157 (Quake 3 with the pad): postponed by the owner** (07:54:56 on 12-15) until Quake 3 runs at 30 frames a
   second or more. When it comes, as the row says:
   - gpu starts q3.sh with a map and releases;
   - input claims with the purpose naming q3.sh's start and quit times;
   - then `PV_P3=1 PV_TEXTEDIT=0 PV_SECONDS=360 padview-run.sh --go`;
   - profile `quake3` (mouse look), else `quake3-keys`.
3. **Row 162, the two-pad row:** ran 08:40 to 08:46 on 12-15. T0 to T4 PASS: both pads were found, each in its own
   slot, and the clicks reached their own slot. T5 was not exercised, because A was not pressed together.
   - The owner: "Everything I tested worked" (T2 to T4).
   - Finding: after a fresh boot the pads link only with the receiver's first configure, within 0.05 s of it.
   - The rerun of step 5 (08:52 to 08:55): T5 PASS. A was pressed together 10 times and seen 10 times on each pad;
     0 read errors. **Row 162 complete.**
4. **This block (2026-12-27 from 18:46, host and G5 only), in order:**
   1. **Done:** main `38a5f09` merged into the branch (`eae3cc3`; no conflict, nothing of XenonInput changed).
   2. **Done (`cc617a2`; padmap-test PASS on Linux and the G5):** P4, part 1: padmap writes a profile back as text (`pm_format`) and sets one control (`pm_set_key`,
      `pm_set_button`, `pm_set_none`). `padmap-test` checks the round trip (text, then the map, then text, then the
      same map) on Linux and the G5.
   3. **Done (`d882781`; G5 build `b3d2ff0b`, 121,720 bytes):** P4, part 2, the editor in the window.
      - A click on a control's label waits for a key. The next key becomes the control's key (Escape included);
        Delete sets none; a right click sets mouse 2, a middle click mouse 3, an Option click mouse 1; a second click
        cancels.
      - Each edit is saved to `padmap.txt` at once.
      - Tested by a replay on the G5: three edits saved, one cancel; a second start read and drew the edits.
   4. **Next with the Xbox and the owner** (a queue row, not written yet): build `b3d2ff0b`.
      - The owner clicks a label, presses a key, quits, starts padview again and sees the key.
      - Then Send with the new key into TextEdit.
      - Stopped at 18:52, with the 5-hour window at 61 % (the stop is above 65 %).
5. **On the host, when there is room** (no console work until the lead names a slot):
   - The mapping's defaults wired into padview (the built-in `quake3` and `quake3-keys` profiles and the dead zone):
     decide what should be set in the app rather than in `padmap.txt`.
6. **P5 and the rest** in the order of `docs/input-padview-plan.md` (P5's Send exists since P3).
