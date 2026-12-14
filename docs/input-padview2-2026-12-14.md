# padview on the Xbox, 2026-12-14 22:35: the owner's second look, with the text fix (queue row 149 again)

`XenonInput/tools/padview-run.sh --go` (at `6a288b4`, padview build `fe7a96026c62c354d6056c169ee9eb05`: the text fix of
row 152), under the claim of 22:34. The owner was at the console ("Can you please show again", 22:34:55). The default
`l3s`, boot 21:11:22.
**The owner's eye** (22:36:38, through the lead): "The text is right now, everything reacts". And at 22:44:04 (desk note):
"I tested it again after I send the message. Everything worked." That covers the controls used after 22:36:38: the 12
buttons, both triggers and the sticks in the record below.
**Result:**
- V1, V2, V6, V7 PASS. The owner ended it with Cmd-Q at 76.9 s; the put-back left interfaces 0 before and after.
- **V3 FAIL:** no join packet. The pad's first packet, a report, came at 55.4 s, with no join and no info packet
  before it. So no LED command was sent this time (it is sent only on a join).
- **V4 FAIL:** 12 of 15 buttons; the Xbox button and both stick clicks were not pressed.
- **V5 FAIL** on two directions: left y reached only -13143, right x only -12118..1806.
- **Both triggers reached 255.**
The runner's output follows, with the home folder written `~`.

```
padview-run --go 2026-12-14 22:35:31; output pv-20261214-223531
desk state: booted 12-14 21:11:22; firmware handle 07e69a14; kboot.conf 01f1f68ceeda4852851458cb94d865a6 default=l3s; drivers: XenonPlatform XenosAccel XenonPCI XenonFramebufferTest XenonSATA XenonEthernet XenonAudio XenonSMC XenosGPU; processors running 3; no panic.log; driver cache used (BootXCacheHits 0x000000c3)
## 0 padview from the G5
padview md5 fe7a96026c62c354d6056c169ee9eb05 (pinned fe7a96026c62c354d6056c169ee9eb05), 77996 bytes
## 1 before
time 2026-12-14 22:35:21
system Mac OS X 10.4.11; processors running 3
22:35  up  1:24, 1 user, load averages: 0.29 0.45 0.37
node: "sessionID" = 50270962200 "locationID" = 88080384 "USB Address" = 2
ioreg: error: can't obtain properties.
interfaces 0
user clients 0
crash logs 20
system.log lines 3240
padview processes 0
console login yes
WindowServer 1; loginwindow 1; Finder 1; Dock 1; ScreenSaverEngine 0; 
## 2 copy
padview: md5 on the Xbox fe7a96026c62c354d6056c169ee9eb05 (as sent)
padview-bundle.sh: md5 on the Xbox 01e22929f9f90035e363c3e6ee8e6b0f (as sent)
replay-i2.txt: md5 on the Xbox e84de6f46dab770c0b6899d5b12f6181 (as sent)
bundle: ./padview.app
bundle md5 fe7a96026c62c354d6056c169ee9eb05
## 3 replay check (22:35:37): tonight's I2 packets at 4x for 22 s, no device touched
OWNER: a window "padview (replay)" shows tonight's run for 22 s and closes by itself; please do not touch it
open exit 0
replay waited 23 s; padview processes 0
ioreg: error: can't obtain properties.
interfaces after the replay 0
  replay.log: padview: replay of 529 packets from ~/osx360-input/replay-i2.txt
  replay.log:   18.181 window: visible 1, number 79, miniaturized 0, key 1, app active 1, frame 640 499 640 462; shot ~/osx360-input/run/replay-18s.png written
  replay.log:   22.000 padview: the time is up: quit
  replay.log: padview: done, exit 0
V1 PASS: the window on Tiger (replay): 1 window line, quit at its time, exit 0, interfaces after the replay 0
## 4 live: padview opens the receiver at 22:36:31 (27 s from now), up to 300 s
OWNER: the window "padview" opens; the pad on; press every button (it lights while pressed), move both sticks
OWNER: to all four edges (the dots follow), pull both triggers fully and let go (the bars fill and empty);
OWNER: then Cmd-Q or close the window (it also ends by itself after 300 s); say what you saw
## 4 live (22:36:31)
open exit 0
live waited 78 s; padview processes 0
## 4 live.log (the reports that changed are left out here; all are in live.log)
padview: the receiver 045e:02aa, 300 s at most; never a reset, nothing to the system controller
   0.000 step: find the device 045e:02aa
   0.003   -> 0x00000000 ok
   0.003 step: create the device interface (no open)
   0.013   -> 0x00000000 ok
state before: interfaces 0 (not configured); configuration value 1
   0.014 step: USBDeviceOpen
   0.014   -> 0x00000000 ok
   0.014 step: SetConfiguration(1): the first write
   0.269   -> 0x00000000 ok
   0.269 step: list the interfaces
   0.269   -> 0x00000000 ok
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
  10.222 window: visible 1, number 81, miniaturized 0, key 1, app active 1, frame 640 499 640 462; shot ~/osx360-input/run/live-10s.png written
  58.046 slot 0 status packet, 29 bytes: 00 00 00 f0
  58.208 slot 0 status packet, 29 bytes: 00 00 00 f0
  59.446 slot 0 status packet, 29 bytes: 00 00 00 f0
  59.695 slot 0 status packet, 29 bytes: 00 00 00 f0
  60.022 slot 0 status packet, 29 bytes: 00 00 00 f0
  60.512 slot 0 status packet, 29 bytes: 00 00 00 f0
  61.251 slot 0 status packet, 29 bytes: 00 00 00 f0
  61.738 slot 0 status packet, 29 bytes: 00 00 00 f0
  61.988 slot 0 status packet, 29 bytes: 00 00 00 f0
  62.085 slot 0 status packet, 29 bytes: 00 00 00 f0
  62.341 slot 0 status packet, 29 bytes: 00 00 00 f0
  62.524 slot 0 status packet, 29 bytes: 00 00 00 f0
  62.678 slot 0 status packet, 29 bytes: 00 00 00 f0
  62.811 slot 0 status packet, 29 bytes: 00 00 00 f0
  64.064 slot 0 status packet, 29 bytes: 00 00 00 f0
  64.280 slot 0 status packet, 29 bytes: 00 00 00 f0
  64.446 slot 0 status packet, 29 bytes: 00 00 00 f0
  64.611 slot 0 status packet, 29 bytes: 00 00 00 f0
  64.776 slot 0 status packet, 29 bytes: 00 00 00 f0
  65.231 slot 0 status packet, 29 bytes: 00 00 00 f0
  76.940 padview: quit (the menu, the window or a quit request)
  77.122 window: visible 1, number 81, miniaturized 0, key 1, app active 1, frame 640 499 640 462; shot ~/osx360-input/run/live-end.png written
  77.129 put back: begin
  77.129 step: AbortPipe (in, out)
  77.133   -> 0x00000000 ok
  77.133 step: AbortPipe (in, out)
  77.137   -> 0x00000000 ok
  77.137 step: AbortPipe (in, out)
  77.142   -> 0x00000000 ok
  77.142 step: AbortPipe (in, out)
  77.146   -> 0x00000000 ok
  77.446 step: USBInterfaceClose
  77.450   -> 0x00000000 ok
  77.451 step: USBInterfaceClose
  77.456   -> 0x00000000 ok
  77.457 step: USBInterfaceClose
  77.461   -> 0x00000000 ok
  77.462 step: USBInterfaceClose
  77.466   -> 0x00000000 ok
  77.467 step: SetConfiguration(0): back to not configured
  77.502   -> 0x00000000 ok
  77.502 step: USBDeviceClose
  77.502   -> 0x00000000 ok
state after: interfaces 0 (before 0)
summary slot 0: joins 0 leaves 0 reports 102 info 0 status 41 other 0 short 0
summary slot 0: buttons 12 of 15 (up down left right start back lb rb a b x y); lt max 255 rt max 255; left x -32768..32767 y -13143..32767; right x -12118..1806 y -32768..32767
padview: done, exit 0
report lines in live.log: 74
## 5 after
time 2026-12-14 22:37:42
system Mac OS X 10.4.11; processors running 3
22:37  up  1:26, 1 user, load averages: 0.47 0.44 0.37
node: "sessionID" = 50270962200 "locationID" = 88080384 "USB Address" = 2
ioreg: error: can't obtain properties.
interfaces 0
user clients 0
crash logs 20
system.log lines 3240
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
V3 FAIL: joins 0; first: none
V4 FAIL: summary slot 0: buttons 12 of 15 (up down left right start back lb rb a b x y); lt max 255 rt max 255; left x -32768..32767 y -13143..32767; right x -12118..1806 y -32768..32767
V5 FAIL: each stick axis to -30000 and 30000, both triggers to 250 or more (the line above)
V6 PASS: ended by quit (the menu, the window or a quit request); state after: interfaces 0 (before 0); node same; interfaces 0 / 0; user clients 0 / 0; padview processes after 0; new usb lines 0
V7 PASS: clean: run files removed; kept: padview.app replay-i2.txt ; health exit 0 (HEALTH PASS)
V8 the owner's eye: each button lit while pressed, the dots followed the sticks, the bars filled and emptied, the ring showed the slot (asked by the lead)
PADVIEW FAIL (153 s; 22:38:04)
```
