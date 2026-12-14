# padview on the Xbox, 2026-12-14 23:11: Identify that rotates the ring (queue row 155)

`PV_P2=1 XenonInput/tools/padview-run.sh --go` (at `05f8a7b`, padview build `76f32616de3457edd2e9e25ffd7fe856`, 108,652
bytes), under the claim of 23:10. The owner was at the console with one pad, after "Can I try again?" (23:03:02) and
"I finished my try. I could not see anything while pushing identify." (23:08:34, with the old build `42450b0a`). The
default `l3s`, boot 21:11:22.
**Result: P2 PASS** (V1, V2, V6, V7, P2a, P2b, P2c); V3 and V5 PASS too.
**Identify, two clicks:**
- At 36.81 s: the rotate command `00 00 08 4a` sent, result 0x0 at 36.90; then `00 00 08 42` (slot 0's quadrant)
  sent at 38.82, 0x0 at 38.91.
- At 39.82 s: `4a`, 0x0 at 39.90; then `42` at 41.82, 0x0 at 41.91.
**Also:**
- Rumble once, on and off 0x0.
- The owner clicked the slot boxes between 132 and 139 s.
- `padmap.txt` was written with the corrected quake3 profile. Send was never clicked: "send summary: posted; key downs
  0, button downs 0, moves 0".
- A pair of "other" packets, `00 f8 01 00` then `00 f8 02 00`, came at 24, 61, 111 and 217 s (not interpreted).
**End:** the owner's Cmd-Q at 224 s; interfaces 0 before and after; HEALTH PASS.
**The owner** (23:14:27, desk note): "Now everything works." So the rotation was seen. Two wishes came with it:
- a pad that is already linked when padview opens should show at once, without taking the battery out;
- pressing a pad's Xbox button should light its box.

The runner's output follows; the home folder is written `~`, and the reports that changed are left out.

```
padview-run --go 2026-12-14 23:11:08; output pv-20261214-231108
desk state: booted 12-14 21:11:22; firmware handle 07e69a14; kboot.conf 01f1f68ceeda4852851458cb94d865a6 default=l3s; drivers: XenonPlatform XenosAccel XenonPCI XenonFramebufferTest XenonSATA XenonEthernet XenonAudio XenonSMC XenosGPU; processors running 3; no panic.log; driver cache used (BootXCacheHits 0x000000c3)
## 0 padview from the G5
padview md5 76f32616de3457edd2e9e25ffd7fe856 (pinned 76f32616de3457edd2e9e25ffd7fe856), 108652 bytes
## 1 before
time 2026-12-14 23:10:52
system Mac OS X 10.4.11; processors running 3
23:10  up 2 hrs, 1 user, load averages: 0.02 0.14 0.20
node: "sessionID" = 50270962200 "locationID" = 88080384 "USB Address" = 2
ioreg: error: can't obtain properties.
interfaces 0
user clients 0
crash logs 20
system.log lines 3249
padview processes 0
console login yes
WindowServer 1; loginwindow 1; Finder 1; Dock 1; ScreenSaverEngine 0; 
## 2 copy
padview: md5 on the Xbox 76f32616de3457edd2e9e25ffd7fe856 (as sent)
padview-bundle.sh: md5 on the Xbox 01e22929f9f90035e363c3e6ee8e6b0f (as sent)
replay-i2.txt: md5 on the Xbox e84de6f46dab770c0b6899d5b12f6181 (as sent)
bundle: ./padview.app
bundle md5 76f32616de3457edd2e9e25ffd7fe856
## 3 replay check (23:11:14): tonight's I2 packets at 4x for 22 s, no device touched
OWNER: a window "padview (replay)" shows tonight's run for 22 s and closes by itself; please do not touch it
open exit 0
replay waited 23 s; padview processes 0
ioreg: error: can't obtain properties.
interfaces after the replay 0
  replay.log: padview: replay of 529 packets from ~/osx360-input/replay-i2.txt
  replay.log:   18.226 window: visible 1, number 111, miniaturized 0, key 1, app active 1, frame 640 445 640 570; shot ~/osx360-input/run/replay-18s.png written
  replay.log:   22.000 padview: the time is up: quit
  replay.log: padview: done, exit 0
V1 PASS: the window on Tiger (replay): 1 window line, quit at its time, exit 0, interfaces after the replay 0
## 4 live: padview opens the receiver at 23:12:08 (27 s from now), up to 300 s
OWNER: the window "padview" opens with four slot boxes on top; the pad on, press a button (its box shows "a pad");
OWNER: click Identify in that box and watch the pad's ring: it rotates for 2 s, then that quadrant blinks and stays
OWNER: on (the box says the same); then Rumble (a half-second shake); leave "Send" off; then Cmd-Q (it also ends by
OWNER: itself after 300 s); say what you saw and felt
## 4 live (23:12:08)
open exit 0
live waited 224 s; padview processes 0
## 4 live.log (the reports that changed are left out here; all are in live.log)
padview: the receiver 045e:02aa, 300 s at most; never a reset, nothing to the system controller
padmap: padmap.txt; profiles quake3
   0.000 step: find the device 045e:02aa
   0.003   -> 0x00000000 ok
   0.003 step: create the device interface (no open)
   0.007   -> 0x00000000 ok
state before: interfaces 0 (not configured); configuration value 1
   0.008 step: USBDeviceOpen
   0.008   -> 0x00000000 ok
   0.008 step: SetConfiguration(1): the first write
   0.260   -> 0x00000000 ok
   0.260 step: list the interfaces
   0.260   -> 0x00000000 ok
         interface 0 -> slot 0
   0.264 step: USBInterfaceOpen
   0.265   -> 0x00000000 ok
         interface 2 -> slot 1
   0.272 step: USBInterfaceOpen
   0.272   -> 0x00000000 ok
         interface 4 -> slot 2
   0.278 step: USBInterfaceOpen
   0.279   -> 0x00000000 ok
         interface 6 -> slot 3
   0.285 step: USBInterfaceOpen
   0.285   -> 0x00000000 ok
   0.288 reading on 4 slots
padview: padusb_open 0
  10.245 window: visible 1, number 113, miniaturized 0, key 1, app active 1, frame 640 445 640 570; shot ~/osx360-input/run/live-10s.png written
  23.024 slot 0 join (08 80)
  23.024 slot 0 LED command sent: 00 00 08 42, 0x00000000
  23.026 slot 0 info packet, 29 bytes (not printed: it differs per pad)
  23.032 slot 0 LED command: 0x00000000
  23.042 slot 0 status packet, 29 bytes: 00 00 00 13
  23.050 slot 0 status packet, 29 bytes: 00 00 00 20
  23.141 slot 0 status packet, 29 bytes: 00 00 00 30
  23.246 slot 0 status packet, 29 bytes: 00 00 00 40
  23.352 slot 0 status packet, 29 bytes: 00 00 00 f0
  24.168 slot 0 other packet, 29 bytes: 00 f8 01 00
  24.845 slot 0 status packet, 29 bytes: 00 00 00 f0
  25.044 slot 0 status packet, 29 bytes: 00 00 00 f0
  25.251 slot 0 status packet, 29 bytes: 00 00 00 f0
  26.340 slot 0 other packet, 29 bytes: 00 f8 02 00
  36.812 click: slot 0 Identify
  36.813 slot 0 identify: the ring rotates 2 s (LED command 10), then light 1 (command 2)
  36.813 slot 0 LED command sent: 00 00 08 4a, 0x00000000
  36.902 slot 0 LED command: 0x00000000
  38.822 slot 0 LED command sent: 00 00 08 42, 0x00000000
  38.909 slot 0 LED command: 0x00000000
  39.819 click: slot 0 Identify
  39.819 slot 0 identify: the ring rotates 2 s (LED command 10), then light 1 (command 2)
  39.819 slot 0 LED command sent: 00 00 08 4a, 0x00000000
  39.904 slot 0 LED command: 0x00000000
  41.822 slot 0 LED command sent: 00 00 08 42, 0x00000000
  41.906 slot 0 LED command: 0x00000000
  42.117 click: slot 0 Rumble
  42.117 slot 0 rumble sent: 00 01 0f c0 00 40 40 00 00 00 00 00, 0x00000000
  42.203 slot 0 rumble on: 0x00000000
  42.622 slot 0 rumble sent: 00 01 0f c0 00 00 00 00 00 00 00 00, 0x00000000
  42.707 slot 0 rumble off: 0x00000000
  46.627 slot 0 status packet, 29 bytes: 00 00 00 f0
  46.814 slot 0 status packet, 29 bytes: 00 00 00 f0
  47.046 slot 0 status packet, 29 bytes: 00 00 00 f0
  47.309 slot 0 status packet, 29 bytes: 00 00 00 f0
  47.607 slot 0 status packet, 29 bytes: 00 00 00 f0
  47.816 slot 0 status packet, 29 bytes: 00 00 00 f0
  48.027 slot 0 status packet, 29 bytes: 00 00 00 f0
  49.180 slot 0 status packet, 29 bytes: 00 00 00 f0
  49.376 slot 0 status packet, 29 bytes: 00 00 00 f0
  50.420 slot 0 status packet, 29 bytes: 00 00 00 f0
  52.007 slot 0 status packet, 29 bytes: 00 00 00 f0
  52.219 slot 0 status packet, 29 bytes: 00 00 00 f0
  60.573 slot 0 other packet, 29 bytes: 00 f8 01 00
  62.767 slot 0 other packet, 29 bytes: 00 f8 02 00
 111.357 slot 0 other packet, 29 bytes: 00 f8 01 00
 113.507 slot 0 other packet, 29 bytes: 00 f8 02 00
 132.096 click: slot 1 held in the picture
 133.613 click: slot 0 held in the picture
 136.561 click: slot 1 held in the picture
 137.922 click: slot 2 held in the picture
 139.416 click: slot 0 held in the picture
 217.275 slot 0 other packet, 29 bytes: 00 f8 01 00
 219.374 slot 0 other packet, 29 bytes: 00 f8 02 00
 223.950 padview: quit (the menu, the window or a quit request)
 224.179 window: visible 1, number 113, miniaturized 0, key 1, app active 1, frame 640 445 640 570; shot ~/osx360-input/run/live-end.png written
send summary: posted; key downs 0, button downs 0, moves 0
 224.187 put back: begin
 224.187 step: AbortPipe (in, out)
 224.191   -> 0x00000000 ok
 224.191 step: AbortPipe (in, out)
 224.196   -> 0x00000000 ok
 224.196 step: AbortPipe (in, out)
 224.200   -> 0x00000000 ok
 224.200 step: AbortPipe (in, out)
 224.204   -> 0x00000000 ok
 224.504 step: USBInterfaceClose
 224.508   -> 0x00000000 ok
 224.510 step: USBInterfaceClose
 224.514   -> 0x00000000 ok
 224.515 step: USBInterfaceClose
 224.519   -> 0x00000000 ok
 224.520 step: USBInterfaceClose
 224.524   -> 0x00000000 ok
 224.526 step: SetConfiguration(0): back to not configured
 224.561   -> 0x00000000 ok
 224.561 step: USBDeviceClose
 224.561   -> 0x00000000 ok
state after: interfaces 0 (before 0)
summary slot 0: joins 1 leaves 0 reports 147 info 1 status 71 other 8 short 0
summary slot 0: buttons 11 of 15 (up down left right lb rb xbox a b x y); lt max 255 rt max 255; left x -32768..32767 y -32768..32767; right x -32768..30480 y -32768..32767
padview: done, exit 0
report lines in live.log: 102
## 5 after
time 2026-12-14 23:15:40
system Mac OS X 10.4.11; processors running 3
23:15  up  2:04, 1 user, load averages: 0.26 0.21 0.21
node: "sessionID" = 50270962200 "locationID" = 88080384 "USB Address" = 2
ioreg: error: can't obtain properties.
interfaces 0
user clients 0
crash logs 20
system.log lines 3249
padview processes 0
console login yes
WindowServer 1; loginwindow 1; Finder 1; Dock 1; ScreenSaverEngine 0; 
new usb lines 0
## 7 clean and health
clean: run files removed; kept: padmap.txt padview.app replay-i2.txt 
HEALTH PASS
pictures: live-10s.png live-end.png replay-18s.png 
## 8 criteria
V2 PASS: padview: padusb_open 0; reading on 4 slots
V3 PASS: joins 1; first:   23.024 slot 0 join (08 80)
V4 FAIL: summary slot 0: buttons 11 of 15 (up down left right lb rb xbox a b x y); lt max 255 rt max 255; left x -32768..32767 y -32768..32767; right x -32768..30480 y -32768..32767
V5 PASS: each stick axis to -30000 and 30000, both triggers to 250 or more (the line above)
V6 PASS: ended by quit (the menu, the window or a quit request); state after: interfaces 0 (before 0); node same; interfaces 0 / 0; user clients 0 / 0; padview processes after 0; new usb lines 0
V7 PASS: clean: run files removed; kept: padmap.txt padview.app replay-i2.txt ; health exit 0 (HEALTH PASS)
V8 the owner's eye: each button lit while pressed, the dots followed the sticks, the bars filled and emptied, the ring showed the slot (asked by the lead)
P2a PASS: Identify clicks 2, LED results 5, not 0x0 0 (the quadrant: the owner's eye)
P2b PASS: Rumble clicks 1, on 1, off 1, not 0x0 0, off later than 1 s 0 (felt: the owner's hand)
P2c PASS: slots that sent packets: 1 (one pad: 1)
P3a PASS: padmap: padmap.txt; profiles quake3
P3b FAIL: Send clicks 0, Send on 0, on without a click 0
P3c FAIL: keys or buttons left down 0, ups without a down 0; send summary: posted; key downs 0, button downs 0, moves 0
P3d FAIL: pointer moves 0 (at least 1)
P3e PASS: post errors 0
P2 PASS by V1, V2, V6, V7, P2a, P2b, P2c (300 s; 23:16:08)
```
