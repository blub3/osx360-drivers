# padview on the Xbox, 2026-12-14 22:18: the pad shown in a window on Tiger (queue row 149)

The `input` thread's padview run (`docs/input-padview-plan.md`), by `XenonInput/tools/padview-run.sh --go` (at
`ffe5e22`) under the claim of 22:18. The owner was at the console with the pad ("I am here and ready", 22:17:48). The
default `l3s`, boot 21:11:22 (eject start), three processors. padview G5 build md5 `4394df10cff7aa080b03aa1cc5e41767`.
**Result:** V1, V2, V3, V6, V7 PASS; **V4 FAIL** (8 of 15 buttons pressed); **V5 FAIL** on the right stick only (the
left stick went from -32768 to +32767; **both triggers reached 255**).
**The owner's eye** (22:21:18, through the lead, with a photo): "It is working. I pressed buttons and used the joysticks.
But the font is to large." The shapes were right, but every label was drawn about five times too large. The pictures
`--shot` and `--end-shot` (AppKit's `cacheDisplayInRect`, a fresh bitmap) show the text right, so they do not show what
the screen showed. The fix (the text matrix reset before each label; the shot taken from the window's own pixels) is
built after this run.
**Trigger and button reports** (from `live.log`):
- both triggers pulled: RT at 17.3 to 17.9 s, LT at 18.4 to 18.9 s (LT 97, then 255, then 59);
- buttons: rb 19.8, lb 20.8, rstick 23.6, lstick 25.8, b 27.2, x 27.9, y 28.4, a 28.9 s;
- the reports run from 4.4 s to 29.0 s.
The runner's output follows unchanged, except that the home folder is written `~` (the reports that changed are in
`live.log`, not shown here).

```
padview-run --go 2026-12-14 22:18:32; output pv-20261214-221832
desk state: booted 12-14 21:11:22; firmware handle 07e69a14; kboot.conf 01f1f68ceeda4852851458cb94d865a6 default=l3s; drivers: XenonPlatform XenosAccel XenonPCI XenonFramebufferTest XenonSATA XenonEthernet XenonAudio XenonSMC XenosGPU; processors running 3; no panic.log; driver cache used (BootXCacheHits 0x000000c3)
## 0 padview from the G5
padview md5 4394df10cff7aa080b03aa1cc5e41767 (pinned 4394df10cff7aa080b03aa1cc5e41767), 73480 bytes
## 1 before
time 2026-12-14 22:18:24
system Mac OS X 10.4.11; processors running 3
22:18  up  1:07, 1 user, load averages: 0.50 0.46 0.30
node: "sessionID" = 50270962200 "locationID" = 88080384 "USB Address" = 2
ioreg: error: can't obtain properties.
interfaces 0
user clients 0
crash logs 20
system.log lines 3222
padview processes 0
console login yes
WindowServer 1; loginwindow 1; Finder 1; Dock 1; ScreenSaverEngine 0; 
## 2 copy
padview: md5 on the Xbox 4394df10cff7aa080b03aa1cc5e41767 (as sent)
padview-bundle.sh: md5 on the Xbox 01e22929f9f90035e363c3e6ee8e6b0f (as sent)
replay-i2.txt: md5 on the Xbox e84de6f46dab770c0b6899d5b12f6181 (as sent)
bundle: ./padview.app
bundle md5 4394df10cff7aa080b03aa1cc5e41767
## 3 replay check (22:18:37): tonight's I2 packets at 4x for 22 s, no device touched
OWNER: a window "padview (replay)" shows tonight's run for 22 s and closes by itself; please do not touch it
open exit 0
replay waited 23 s; padview processes 0
ioreg: error: can't obtain properties.
interfaces after the replay 0
  replay.log: padview: replay of 529 packets from ~/osx360-input/replay-i2.txt
  replay.log:   18.256 window: visible 1, number 64, miniaturized 0, key 1, app active 1, frame 640 499 640 462; shot ~/osx360-input/run/replay-18s.png written
  replay.log:   22.000 padview: the time is up: quit
  replay.log: padview: done, exit 0
V1 PASS: the window on Tiger (replay): 1 window line, quit at its time, exit 0, interfaces after the replay 0
## 4 live: padview opens the receiver at 22:19:32 (27 s from now), up to 300 s
OWNER: the window "padview" opens; the pad on; press every button (it lights while pressed), move both sticks
OWNER: to all four edges (the dots follow), pull both triggers fully and let go (the bars fill and empty);
OWNER: then Cmd-Q or close the window (it also ends by itself after 300 s); say what you saw
## 4 live (22:19:32)
open exit 0
live waited 300 s; padview processes 0
## 4 live.log (the reports that changed are left out here; all are in live.log)
padview: the receiver 045e:02aa, 300 s at most; never a reset, nothing to the system controller
   0.000 step: find the device 045e:02aa
   0.003   -> 0x00000000 ok
   0.003 step: create the device interface (no open)
   0.014   -> 0x00000000 ok
state before: interfaces 0 (not configured); configuration value 1
   0.015 step: USBDeviceOpen
   0.015   -> 0x00000000 ok
   0.015 step: SetConfiguration(1): the first write
   0.269   -> 0x00000000 ok
   0.270 step: list the interfaces
   0.270   -> 0x00000000 ok
         interface 0 -> slot 0
   0.274 step: USBInterfaceOpen
   0.274   -> 0x00000000 ok
         interface 2 -> slot 1
   0.281 step: USBInterfaceOpen
   0.281   -> 0x00000000 ok
         interface 4 -> slot 2
   0.288 step: USBInterfaceOpen
   0.288   -> 0x00000000 ok
         interface 6 -> slot 3
   0.295 step: USBInterfaceOpen
   0.295   -> 0x00000000 ok
   0.298 reading on 4 slots
padview: padusb_open 0
   4.368 slot 0 join (08 80)
   4.368 slot 0 LED command sent: 00 00 08 42, 0x00000000
   4.376 slot 0 info packet, 29 bytes (not printed: it differs per pad)
   4.377 slot 0 LED command: 0x00000000
   4.386 slot 0 status packet, 29 bytes: 00 00 00 00
   4.823 slot 0 status packet, 29 bytes: 00 00 00 f0
   4.996 slot 0 other packet, 29 bytes: 00 f8 02 00
   8.855 slot 0 status packet, 29 bytes: 00 00 00 f0
   9.445 slot 0 status packet, 29 bytes: 00 00 00 f0
   9.770 slot 0 status packet, 29 bytes: 00 00 00 f0
   9.945 slot 0 status packet, 29 bytes: 00 00 00 f0
  10.224 window: visible 1, number 66, miniaturized 0, key 1, app active 1, frame 640 499 640 462; shot ~/osx360-input/run/live-10s.png written
  12.042 slot 0 status packet, 29 bytes: 00 00 00 f0
  13.212 slot 0 status packet, 29 bytes: 00 00 00 f0
  13.587 slot 0 status packet, 29 bytes: 00 00 00 f0
  13.874 slot 0 status packet, 29 bytes: 00 00 00 f0
  13.898 slot 0 status packet, 29 bytes: 00 00 00 f0
  14.923 slot 0 status packet, 29 bytes: 00 00 00 f0
  15.452 slot 0 status packet, 29 bytes: 00 00 00 f0
  15.903 slot 0 status packet, 29 bytes: 00 00 00 f0
  16.598 slot 0 status packet, 29 bytes: 00 00 00 f0
  18.549 slot 0 status packet, 29 bytes: 00 00 00 f0
  18.986 slot 0 status packet, 29 bytes: 00 00 00 f0
  19.181 slot 0 status packet, 29 bytes: 00 00 00 f0
  19.524 slot 0 status packet, 29 bytes: 00 00 00 f0
  19.843 slot 0 status packet, 29 bytes: 00 00 00 f0
  26.779 slot 0 other packet, 29 bytes: 00 f8 01 00
  30.888 slot 0 other packet, 29 bytes: 00 f8 02 00
 190.360 slot 0 other packet, 29 bytes: 00 f8 01 00
 192.502 slot 0 other packet, 29 bytes: 00 f8 02 00
 300.032 padview: the time is up: quit
 300.221 window: visible 1, number 66, miniaturized 0, key 1, app active 1, frame 640 499 640 462; shot ~/osx360-input/run/live-end.png written
 300.228 put back: begin
 300.228 step: AbortPipe (in, out)
 300.232   -> 0x00000000 ok
 300.232 step: AbortPipe (in, out)
 300.236   -> 0x00000000 ok
 300.236 step: AbortPipe (in, out)
 300.241   -> 0x00000000 ok
 300.241 step: AbortPipe (in, out)
 300.245   -> 0x00000000 ok
 300.545 step: USBInterfaceClose
 300.549   -> 0x00000000 ok
 300.550 step: USBInterfaceClose
 300.554   -> 0x00000000 ok
 300.556 step: USBInterfaceClose
 300.560   -> 0x00000000 ok
 300.561 step: USBInterfaceClose
 300.565   -> 0x00000000 ok
 300.566 step: SetConfiguration(0): back to not configured
 300.601   -> 0x00000000 ok
 300.601 step: USBDeviceClose
 300.602   -> 0x00000000 ok
state after: interfaces 0 (before 0)
summary slot 0: joins 1 leaves 0 reports 145 info 1 status 52 other 5 short 0
summary slot 0: buttons 8 of 15 (lstick rstick lb rb a b x y); lt max 255 rt max 255; left x -32768..32767 y -32768..32767; right x -5628..-1852 y -1709..4122
padview: done, exit 0
report lines in live.log: 71
## 5 after
time 2026-12-14 22:24:29
system Mac OS X 10.4.11; processors running 3
22:24  up  1:13, 1 user, load averages: 0.10 0.22 0.23
node: "sessionID" = 50270962200 "locationID" = 88080384 "USB Address" = 2
ioreg: error: can't obtain properties.
interfaces 0
user clients 0
crash logs 20
system.log lines 3222
padview processes 0
console login yes
WindowServer 1; loginwindow 1; Finder 1; Dock 1; ScreenSaverEngine 0; 
new usb lines 0
## 7 clean and health
clean: run files removed; kept: padview.app replay-i2.txt 
HEALTH PASS
pictures: live-10s.png live-end.png replay-18s.png 
## 8 criteria
V2 PASS: padview: padusb_open 0; reading on 4 slots
V3 PASS: joins 1; first:    4.368 slot 0 join (08 80)
V4 FAIL: summary slot 0: buttons 8 of 15 (lstick rstick lb rb a b x y); lt max 255 rt max 255; left x -32768..32767 y -32768..32767; right x -5628..-1852 y -1709..4122
V5 FAIL: each stick axis to -30000 and 30000, both triggers to 250 or more (the line above)
V6 PASS: ended by the time is up: quit; state after: interfaces 0 (before 0); node same; interfaces 0 / 0; user clients 0 / 0; padview processes after 0; new usb lines 0
V7 PASS: clean: run files removed; kept: padview.app replay-i2.txt ; health exit 0 (HEALTH PASS)
V8 the owner's eye: each button lit while pressed, the dots followed the sticks, the bars filled and emptied, the ring showed the slot (asked by the lead)
PADVIEW FAIL (377 s; 22:24:49)
```
