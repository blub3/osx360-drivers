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

## Next step

The revised summary went to the lead at 20:43. Waiting for the owner's answers to D2 to D4 (and D5 only if I2 needs it).

1. After the owner's answers: step I1 (`usbdesc`, user space, read only), built on the G5 in `~/osx360-build/input/`; its run needs the claim. The interface and HID listing the look lost comes with I1's run (`input-look.sh` sections 3 and 4, fixed) if the lead wants it before.
