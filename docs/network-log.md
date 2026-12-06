# Network log (track NW)

Kept by the `network` thread (`osx360/docs/threads/network.md`). Newest entry
last. Track NW of the grand plan, section 6.7: `XenonEthernet`, the wireless
module.

## 2026-12-06: NW-1 prepared, NW-6 by looks

Branch `network/nw1-rx-hardening` from `main` `94e63e8`. Written in the
window while the owner was away (about 09:45 to 11:45): nothing was loaded,
unloaded or restarted, the stick was not changed, no flood was run.

### Baseline

- The Xbox: boot of 09:28 on `gdvfix` (`GDVFIX.ELF` `18949a37…`, `XGDV.MKE`
  `cdddf867…`), one processor. `XenonEthernet` 0.0.6d1 (plist version; the
  interface is `en3`).
- `main` built from clean on the G5 gives a XenonEthernet byte-identical to
  the one in `XGDV.MKE` (`7b58cbf1b8b59835ca4ca5963a500e98`, 68,832 bytes).
  So the changes below start from exactly the driver that boots.
- The Xbox's `system.log` (15 Nov to 6 Dec, one file, no rotation) has no
  line "Failed to get the packet?" or "Failed to set the packet?": the two
  failure paths below were never hit on record.

### The four cases

| Case | Where (on `main`) | What happens today | How known | Change |
| --- | --- | --- | --- | --- |
| 1. Receive halt (`RxHalt`) | `XenonEthernet_HW.cpp`: `initHardware()` unmasks `kXenonEthernetIntRxHalt` (BIT1) and `kXenonEthernetIntTxHalt` (BIT0); `handleInterrupt()` acknowledges every status bit but handles only Link, RxDone, TxDone | A halt is acknowledged and ignored. If the receiver stops until told to go on, it stays stopped: no SSH until a restart | Code. What the bit means is **not** in the project's sources (only its name). libxenon's driver (below) has no interrupt handling at all | `92cfcaa` (behind a key), counted since `f3131dd` |
| 2. NULL `inputPacket` | `XenonEthernet_TransmitReceive.cpp`, `handleRxInterrupt()`: when `replaceOrCopyPacket()` returns NULL it logs and still calls `inputPacket(NULL, length)`; the failed-set branch also sets `packetReceived = NULL` and reaches the same call | Tiger's `IONetworkInterface::inputPacket` (IONetworkingFamily 1.5.0, `397597c1…`, read from its code on the G5) uses the packet without a NULL check: `mbuf_next`, `mbuf_pkthdr_setlen`, `mbuf_setlen` on address 0. The kernel maps low memory, so this writes into it rather than faulting at once | Code of both, Tiger's disassembly (kept on the G5 in `~/osx360-build/network/tiger-ref/`, not in the repository) | `7ee7852` |
| 3. Freeing on failure | Same function, `if (!setRxDescriptorPacket(desc, packet)) { freePacket(packet); … }` | A failed set leaves the descriptor unchanged. The code then frees the buffer the descriptor still points at and gives the descriptor back to the controller: DMA into a freed cluster. With a replaced buffer, `_rxPackets[]` keeps the freed new buffer and the frame's own buffer leaks; with a copied frame, the copy leaks | Code; `replaceOrCopyPacket`'s behaviour from Tiger's code (below) | `49448a4` |
| 4. Send-path barriers | `sendTxPacket()`: descriptor words, then the owner bit, then the doorbell (`TxControl` \| Poll), with no barrier | The controller could read a stale address or length. Not seen: 0 retransmits and every checksum matched in the earlier tests (`docs/smp-driver-audit.md`, finding 6) | The audit; code | `ee1a30d`; the receive side's same pattern `c85c2e6` |

What Tiger's `IONetworkController::replaceOrCopyPacket` does (IONetworkingFamily
1.5.0): frames up to about 200 bytes are copied into a new small mbuf; on
failure it returns NULL and **leaves `*replaced` unset**. Larger frames get a
new ring buffer allocated with the old buffer's full length (so ring buffers
never shrink) and `*replaced = true`; on failure `*mp` is restored and NULL
returned. The fix for case 2 therefore also sets `replaced = false`.

### The changes (one commit each)

| Commit | What | Default |
| --- | --- | --- |
| `f3131dd` | Count RxHalt and TxHalt; counts as registry properties `XenonEth<Name>`, logged at powers of two | on (only counts) |
| `7ee7852` | No mbuf: drop the frame, keep the ring's buffer, count `XenonEthRxNoBuffer`, never pass NULL to `inputPacket` | on |
| `49448a4` | Failed set: keep the buffer the descriptor points at, free only the unused new buffer, count `XenonEthRxSetFailed` | on |
| `ee1a30d` | Send path: `eieio` before the owner bit, `sync` before the doorbell (audit finding 6) | on |
| `c85c2e6` | Receive path: `eieio` before giving a descriptor back, `sync` after reading its owner bit, `sync` before the ring base registers | on |
| `92cfcaa` | Key `XenonEthernetRxRestart`: on RxHalt give back every finished descriptor, then write the receiver's start value `0x00101C11` again; count `XenonEthRxRestart`; log register 0x1C (RxNext) before and after with the driver's position | **off** |
| `122d40f` | Key `XenonEthernetTestKnobs`: every 4096th receive handling a 100 ms hold (fills the ring under a flood), every 1024th frame down the no-mbuf path, one replaced frame per 1024 down the failed-set path; counts `XenonEthTest*` | **off** |
| `77b5375` | `XenonEthernet/tools/nw1-test.sh`, the sitting's test | |

Why the restart writes `0x00101C11`: it is the value `initHardware()` starts
the receiver with (it holds Enable, BIT0, and Poll, BIT4), and libxenon's
driver writes the same value to the same register after every frame it
sends, while it receives
(`https://raw.githubusercontent.com/Free60Project/libxenon/master/libxenon/drivers/lwip/xenon/netif/enet.c`,
read 2026-12-06): so the write is probably harmless while the receiver runs.
That it restarts a halted receiver is an assumption; the test decides. Also
from that file (not used for any change): libxenon polls and never enables
interrupts; it uses 16 descriptors per ring with fixed 1528-byte buffers; it
stores address and length before the owner word but has no barrier, only
cache flushes (`dcbst`/`dcbf`). Felix Domke's 2007 Linux driver
(`drivers/net/xenon_net.c`, linuxppc-dev, 7 March 2007) could not be read:
every mirror refused automated reading (lore.kernel.ime.usp.br, lore.kernel.org,
lists.ozlabs.org) or did not reach the date (marc.info).

### Build and checks

- G5 `~/osx360-build/network/src`, clean build of each commit with GCC 4.2.1
  and `ld_classic` (the command of `docs/handoff-gpu.md`): 0 warnings each
  time. Final XenonEthernet `bd65db3132741e0623a3cb01592a64c9`, 72,908 bytes.
- Imports against the booting XenonEthernet: one new, `_kOSBooleanTrue`
  (from `92cfcaa`), which XenonAudio and XenonPlatform in `XGDV.MKE` already
  import with the same `com.apple.kernel.iokit`/`kernel.libkern`
  dependencies. Nothing outside the union of `XGDV.MKE`'s imports.
- Machine code: `sendTxPacket` has `eieio`, the owner store, `sync`, the
  doorbell's `stwbrx`, in that order.
- Tiger's checks on the Xbox (10:10 to 10:13, nothing loaded, `kextstat`
  unchanged): `kextload -n -t -z` "appears to be valid" for both variants;
  `kextload -n -z -s` with the dependencies' load addresses: exit 0, 0
  undefined symbols, both variants. Tiger's `mkextunpack`: 8 kexts in each
  test mkext, the 7 others byte-identical to `XGDV.MKE`, XenonEthernet the
  new build.

### Test files (profiles not on the stick)

| Profile | ELF | mkext | XenonEthernet plist |
| --- | --- | --- | --- |
| `nw1t` (for the sitting) | `NW1T.ELF` `a353c68ee7a086acaf477e662312b093` | `XNWT.MKE` `01005cb379471dcf8c88f66bf34afc5b` | 0.0.6d2, `XenonEthernetRxRestart` and `XenonEthernetTestKnobs` true (`ed4fe1c8…`) |
| `nw1d` (keys off, as a later default would be) | `NW1D.ELF` `1bff826beb4e5a9e34a1581288688255` | `XNWD.MKE` `8c3c01d49daec34d5c01a652f72a8286` | 0.0.6d2, no keys (`617ae85a…`) |

Each ELF is `GDVFIX.ELF` with only the archive name changed (3 bytes, made
with `firmware-builds/tools/xbox360-profile-elf.py`), so it also boots from
the eject button. The plist is `XGDV.MKE`'s with the version and the keys
changed, nothing else. All four names are free on the stick. Copies: G5
`~/osx360-build/network/nw1/`, Xbox `~/osx360-network/nw1/`.

### Found, not changed (for later tasks)

- **NW-2:** the driver keeps no interface statistics: `netstat -in` shows 0
  packets in and out on `en3`. `disable()` only clears a flag (the
  controller keeps running) and a second `enable()` calls
  `_pciParent->open()` again, which an IOService that is already open
  refuses, so `ifconfig en3 down` then `up` probably leaves the interface
  down until a restart. **Never use `ifconfig down/up` as a way back in
  tests.**
- TxHalt is unmasked and only acknowledged; the new count shows how often it
  comes.
- `start()` returns false on its failure paths without releasing what it
  took; `free()` releases nothing; each `enable()` allocates 256 new receive
  buffers without freeing the old ones. All only on paths that do not run
  today (the driver is never unloaded and enabled once).
- Receive status bits (errors, checksum results) are not read; every frame
  goes up.

### The test for the sitting (profile `nw1t`)

Pass criteria, written before the run:

| No. | Criterion |
| --- | --- |
| P1 | `nw1t` boots to the desktop; `kextstat` shows XenonEthernet 0.0.6d2; the registry shows both keys `Yes` and the eight `XenonEth*` counts; `system.log` has "Receiver restart after RxHalt is on" and "Test knobs are on" for this boot; SSH works |
| P2 | 64 MiB up and 64 MiB down over `nc`: both MD5 sums equal the file's; `XenonEthTestNoBuffer` rises by at least 40 and `XenonEthTestSetFailed` by at least 20 (about 45 each expected: about 46,000 full frames up, one of each per 1024); `XenonEthRxNoBuffer` and `XenonEthRxSetFailed` rise at least as much |
| P3 | After each flood: ping answers again within 5 s of its end, an SSH command within 30 s; `XenonEthRxRestart` rises exactly as much as `XenonEthRxHalt`; a 10 MiB round trip over SSH has equal checksums. Over all floods `XenonEthRxHalt` rises by at least 1 (otherwise the restart is untested: fail as written) |
| P4 | Four floods of 30 s, each meeting P3: three of 1400-byte UDP datagrams paced at 8500/s (about 95 Mbit/s on the wire), one of minimum-size frames as fast as the host sends (about 175,000/s from Python; the link carries at most about 148,000/s) |
| P5 | 60 s after the last flood, mbuf clusters in use at most 32 more than at the start (`netstat -m`); no `panic.log`; WindowServer, Finder and Dock running |
| P6 | Regressions: `xbox-health.sh` (branch `gpu/xenos-driver`, the lead's): SSH login, WindowServer/Finder/Dock, an Ethernet transfer, audio playback |

How each case is forced: case 1 by the floods while the hold knob stops the
receive work for 100 ms (at 8500 frames/s about 850 frames arrive into 256
descriptors) and, without the knob's help, by the minimum-size flood; case 2
and case 3 by the injection knobs during the 64 MiB transfers (real mbuf
exhaustion is not forced: it would starve the whole system); case 4 cannot
be forced, so the checksums of P2, P3 and P6 stand for it.

Run sheet (the holder is the `network` thread; the lead orders it into the
queue):

1. Without the owner: claim the desk; baseline on `gdvfix`:
   `tools/host/eth-measure.sh now 64 3` (for information: the cost of the
   barriers is compared later on `nw1d`, since the knobs drop frames on
   purpose).
2. Stage by the boot safety protocol: checksum every file on `OSX360BOOT`;
   copy `NW1T.ELF` and `XNWT.MKE` from `~/osx360-network/nw1/`; save
   `kboot.conf.before-nw1t.bak`; add `nw1t="uda0:/NW1T.ELF"` and set
   `default=nw1t`; checksum again (every earlier file unchanged).
3. With the owner at the console and the owner's go: announce, wait 5 s,
   restart; the owner starts XeLL from Aurora.
4. P1 by looks. **Then at once put `kboot.conf.before-nw1t.bak` back as
   `kboot.conf`** (default `gdvfix`, MD5 `4a2b53e81f4a73cd04c13dd4049535a0`)
   and check it: from here any restart boots the default.
5. Announce, wait 5 s, run `XenonEthernet/tools/nw1-test.sh` (about 10 min;
   it writes a state line to `~/osx360-network/nw1/test-state.log` on the
   Xbox before each flood and aborts unless the test driver runs).
6. P6: `xbox-health.sh` (the owner listens for the audio).
7. Back to the base state: restart into `gdvfix` (Aurora, XeLL by hand) or
   `sudo shutdown -h now` and the eject button; checksums of the stick,
   health check, release.

Restarts: 2. The owner's part: both starts, at the console during step 5 in
case the link is lost, the audio in step 6; about 30 min in all.

Recovery:
- **The link is lost in step 5:** the script stops and says so. The default
  is already `gdvfix` again (step 4), so the owner restarts the console
  (power button, Aurora, XeLL) and `gdvfix` boots. Afterwards read the
  `nw1t` boot's `system.log` (it survives a restart, not a panic): the
  `RX restart` lines with RxNext, and `test-state.log`.
- **`nw1t` boots without network (P1 fails):** `kboot.conf` still says
  `nw1t`. The owner puts the `.bak` back: in Terminal on the Xbox if the
  desktop is up (`cp /Volumes/OSX360BOOT/kboot.conf.before-nw1t.bak
  /Volumes/OSX360BOOT/kboot.conf`), else with the stick on the PC; then a
  cold boot into `gdvfix` to check the recovery.
- **A panic:** nothing is left but `test-state.log`'s last line; restart as
  above.

### NW-6: the wireless module, for decision PD-6

**Read on the console** (by looks, 09:56, boot of 09:28; `system_profiler
SPUSBDataType`, `ioreg -p IOUSB -l`):

- "Xbox console USB communication device", manufacturer string "Marvell",
  vendor ID `0x045E` (Microsoft), product ID `0x0765`, `bcdDevice` `0x1020`
  (shown as version 10.20), serial "0000000000000000".
- USB 2.0 high speed (480 Mbit/s) on the EHCI controller PCI `1414:5807`
  (bus `0x25`), port 3, `locationID` `0x25300000`, USB address 2.
- Device class, subclass and protocol 0 (defined per interface), one
  configuration, `bMaxPacketSize0` 64.
- No Tiger driver matched it, so nothing set a configuration and its
  interfaces and endpoints are not in the registry. **To see them** one
  needs the configuration descriptor: a small user tool with IOUSBLib that
  only reads descriptors (no driver loaded), or USB Prober. Host-lane work,
  not done today.
- The other Microsoft device, `045e:02aa` "vend_device" (full speed, OHCI
  bus `0x05`), is not the network module and is not in the public USB ID
  list; probably the console's controller radio and front panel (not
  checked).

**Said on public pages** (read 2026-12-06):

- The Linux USB ID list, version 2026.11.25
  (`https://raw.githubusercontent.com/usbids/usbids/master/usb.ids`): "0765
  Xbox360 Slim Internal Wireless Module (1400) [Marvell 88W8786U]".
- TechInfoDepot, "Microsoft Xbox 360 Slim Internal Wireless Module (1400)"
  (`https://techinfodepot.shoutwiki.com/wiki/Microsoft_Xbox_360_Slim_Internal_Wireless_Module_(1400)`):
  Foxconn U72H003; Marvell 88W8786U; Skyworks SE2597L 2.4 GHz power
  amplifier; Winbond W25X40 SPI flash (4 Mbit); FCC ID C3K1400; 802.11b/g/n,
  2.4 GHz, one stream, up to 150 Mbit/s; USB 2.0; Linux driver "probably
  not".
- Linux `mwifiex` USB driver
  (`https://raw.githubusercontent.com/torvalds/linux/master/drivers/net/wireless/marvell/mwifiex/usb.c`
  and `usb.h`): Marvell's vendor ID `0x1286` only, chips 8766, 8797, 8801,
  8997; no 8786, no `0x045E`. Each chip first shows a download ID, the host
  sends Marvell's closed firmware (`mrvl/usb8797_uapsta.bin` and the like),
  then it shows a ready ID.
- Linux `libertas` USB driver
  (`https://raw.githubusercontent.com/torvalds/linux/master/drivers/net/wireless/marvell/libertas/if_usb.c`):
  88W8388 only (`1286:2001`, `05a3:8388`); no `0x045E`.
- The free60 wiki's adapter page (`https://free60.org/Hardware/Accessories/Wifi_Adapter/`)
  covers only the older external adapter (Marvell 88W8388), nothing on the
  Slim module.
- Not readable (refused automated reading): TechInfoDepot's pages on module
  1501 and on `mwifiex`, and the kernel bug 211497 on 88W8786U over USB.

**For PD-6:** the module is named: a Marvell 88W8786U on a Foxconn U72H003
board, with Microsoft's ID `045e:0765`. No open driver for it was found. No
open driver lists the 88W8786 over USB at all; the closest one, `mwifiex`,
drives sibling chips but only with Marvell's closed firmware and Marvell's
IDs. Whether the console's module runs its own firmware from its SPI flash
(it answers with Microsoft's identity before any host driver touched it,
which suggests so) or needs one uploaded, and what protocol it speaks, is not
known. So the proposal stands: **a USB adapter first (NW-7); the built-in
module (NW-8) has no open base to start from.** What could change that: the
configuration descriptor (interfaces and endpoints) and a comparison with
`mwifiex`'s USB protocol, at the start of any NW-8.

## 2026-12-06 10:24 to 11:56: the baseline that did not run, and `nc`

With the desk claimed at 10:24 (`gdvfix` boot of 09:28, nothing loaded, the
screen saver running), `tools/host/eth-measure.sh now 64 3` failed every
`nc` transfer: "nc up: Xbox received nothing of 67108864 bytes" (the PC's
`nc` ran about 127 s, until the listener's 120 s limit ended it) and "nc
down: received 0 of 67108864 bytes" (about 7 s). SSH worked in the same
minutes: 1.23 MiB/s up, 1.17 down (4.66 / 4.64 on 2026-11-25 with two
processors; 3.78 / 3.87 with one). The same commands moved 64 MiB at
11.2 MiB/s on 2026-11-25 (`platform-log.md`). The session then stopped at
the usage limit; the lead removed the claim at 11:31 after checking that
nothing was left. **No result; not a finding about the driver yet.**

Checked since, without the desk (looks only): the PC's `nc` is OpenBSD
netcat 1.226-1ubuntu2, installed 2024-04-08 and unchanged since; `-N` and
`-d` are as the script expects. The Xbox's is Hobbit `nc` 1.10 (Apple's
build of 2005), with `-l -p`. The Xbox's firewall passes everything
(`ipfw`: only rule 65535 allow). An SSH login takes 0.8 to 1.1 s, inside
the script's fixed 2 s wait, but not by much under load. The Xbox's
`system.log` of those minutes could not be read: the lead shut the Xbox
down at 11:53 for the sitting; it survives on the SSD for a later look.

Changed (both scripts are this thread's):
- `nw1-test.sh` waits until the Xbox listens (`netstat`, up to about
  30 s) instead of 2 s; counts the bytes that arrived; keeps `nc`'s
  messages in `$D/nw1-nc.err`; and checks 1 MiB up and down over `nc`
  first. If that check fails, P2 runs over SSH instead (the same TCP path
  through the driver, at a lower rate; the injection counts need received
  frames, not speed) and the log says so. P2's criteria are unchanged;
  "over `nc`" in P2 now reads "over `nc`, or SSH if `nc` fails its check".
- `eth-measure.sh`: the same listener wait, and on a failure the time
  `nc` ran and what it said.
- Tried on the PC against a local stand-in for the Xbox (a local listener
  and shell): both ways over `nc` and the fall-back to SSH give the right
  byte counts and checksums. Not tried against the Xbox (it is off for the
  sitting).

During the sitting block, with the claim: if `nw1-test.sh` falls back to
SSH, one `nc -v` transfer of 1 MiB with the Xbox's side watched
(`netstat -an`) tells the cause, before the baseline at the end.

## 2026-12-06: NW-2 prepared (link, statistics, down/up)

Branch `network/nw2-link`, cut from `network/nw1-rx-hardening` `e12a166`
(NW-2 builds on NW-1's event counts and keys). Host lane only: nothing was
loaded, nothing restarted, the stick not touched.

### The two findings

| Finding | Where | How known |
| --- | --- | --- |
| **No interface statistics.** `netstat -in` shows 0 packets in and out (and 0 errors) on `en3`; the byte counts are right | No `configureInterface()` override: the driver never fetches the interface's `IONetworkStats` buffer (`getParameter(kIONetworkStatsKey)`), and `handleRxInterrupt()`/`handleTxInterrupt()` (`XenonEthernet_TransmitReceive.cpp`) count nothing | Seen on the Xbox by looks (2026-12-06, `netstat -in`). Why, from Tiger's `IONetworkingFamily` 1.5.0 (code read on the G5): `IONetworkInterface::flushInputQueue()` and `inputPacket()` hand `ifnet_input()` the change of the driver's `inputPackets`, `inputErrors` and `collisions` since the last call; `output_shim()` hands `ifnet_stat_increment_out()` the change of `outputPackets` and `outputErrors`. Bytes the family counts itself from the mbufs. So whatever the driver does not count stays 0 |
| **`enable()` after `disable()` fails.** `ifconfig en3 down` then `up` leaves the interface without network until a restart (expected) | `XenonEthernet.cpp`: `disable()` only clears `_isEnabled`; the controller keeps receiving with its interrupts on and the PCI device stays open. The next `enable()` calls `_pciParent->open(this)` again | **From reading only, never run.** IOService's default `handleOpen()` admits one client and refuses a second open while it holds the device (IOKit's public source), so `enable()` returns `kIOReturnIOError`. Whether Tiger's `IOPCIDevice` changes that is not checked (its binary is on the Xbox). Even if the open passed: `initTransmitReceiveBuffers()` would allocate 256 new receive buffers without freeing the old ones (512 KiB per cycle), and packets still in the transmit ring would leak. **Never to be run on the Xbox without the owner at the console** (it cuts SSH, the only way in) |

Found while reading, for the link work:
- `phyGetActiveMedium()` (`XenonEthernet_PHY.cpp`) reads the PHY's own
  advertisement (ANAR, register 4) twice instead of ANAR and the link
  partner's abilities (ANLP, register 5), so it always reports the best
  mode the Xbox offers (100 Mbit/s full duplex), whatever the other end
  can do.
- `phyUpdateLinkStatus()` reads the PHY status once. The link bit of that
  register latches low (IEEE 802.3, clause 22): after a drop, the first
  read says "down" even when the link is back, and a quick drop between two
  reads is only visible in that first read.
- The link changes are logged only with the debug flag (`XEDBGLOG`), so
  `system.log` never shows a cable event; whether the controller's Link
  interrupt (status BIT16, unmasked) comes at all on a cable event is not
  known: nothing records it.
- The MAC's duplex is never set to match the link (the register for it is
  not known); with a half-duplex partner the two ends would disagree. Not
  changed (no source for the register).

### The changes (one commit each)

| Commit | What | Default |
| --- | --- | --- |
| `5af21c8` | Statistics: `configureInterface()` fetches the interface's `IONetworkStats`; counted are `inputPackets` (each frame passed up, before `flushInputQueue()`), `inputErrors` (each dropped frame), `outputPackets` (each packet the controller finished), `outputErrors` (a packet without segments) | on (counters only) |
| `35b5c5e` | Link reporting: the medium from ANAR and ANLP (the bug above), the auto medium when no mode is in common; the status read twice (latched link bit), a change reported only, a drop between two reads reported as down and up; every report in `system.log` ("Link down (n)", "Link up (n): 100 Mbit/s full duplex; PHY status, ANAR, ANLP") and counted (`XenonEthLinkDown`, `XenonEthLinkUp`), the Link interrupt counted (`XenonEthLinkIrq`) | on (the boot reports the same link, with one log line) |
| `62bb684` | Key `XenonEthernetLinkWatch`: a timer reads the PHY every 1000 ms while enabled (a change it finds is counted as `XenonEthLinkWatchFound`: the interrupt missed it); on link up the transmitter is told to look at its ring again if packets wait (`XenonEthTxKick`) and the output queue is served | **off** |
| `f5cdba4` | Key `XenonEthernetStopOnDisable`: `disable()` stops and flushes the output queue, stops the controller (`softReset()`, then 250 us), frees every receive buffer and every packet not yet sent, reports the link down (not counted as a link event), closes the PCI device; `enable()` opens it and starts as at boot; a failed `enable()` cleans up; an interrupt already on its way returns. `XenonEthEnable` (always) and `XenonEthStop` counted, "Enabled (n)"/"Disabled (n): …" logged | **off** |
| `819433f` | `XenonEthernet/tools/nw2-test.sh` and `nw2-cable.py`, the sitting's test | |

### Build and checks

- G5, clean build of each commit (GCC 4.2.1, `ld_classic`): 0 warnings each
  time. Final XenonEthernet `f9929a0ec8be2edd293105a1e8ceabc6`, 80,552
  bytes.
- Imports against the booting XenonEthernet (`main`): three new.
  `_kOSBooleanTrue` (NW-1) and `IOTimerEventSource::timerEventSource` are
  already imported by XenonAudio and XenonPlatform in `XGDV.MKE`.
  `IONetworkInterface::getParameter(const char *)` is the only one outside
  the union of `XGDV.MKE`'s imports: an export of Tiger's
  IONetworkingFamily 1.5.0 (`0001040c T` in its symbol table), not a
  kernel symbol. The `super::configureInterface()` call goes through
  `IOEthernetController`'s vtable; `setTimeoutMS`, `cancelTimeout` and
  `IONetworkData::getBuffer` are virtual: no import.
- Tiger's checks on the Xbox (12:12 to 12:14, the `smcsen` boot, nothing
  loaded, `kextstat` unchanged, desk note): `mkextunpack` of both test
  mkexts: 8 kexts, the 7 others byte-identical to `XGDV.MKE`, XenonEthernet
  `f9929a0e…`; `kextload -n -t -z` "appears to be valid" and
  `kextload -n -z -s` with this boot's load addresses (IONetworkingFamily
  `0x1e36e000`, IOPCIFamily `0x1925f000`): exit 0, 0 undefined, both
  variants.

### Test files (profiles not on the stick)

| Profile | ELF | mkext | XenonEthernet plist |
| --- | --- | --- | --- |
| `nw2t` (for the sitting) | `NW2T.ELF` `7b612ff6e649fdfa3cae3c85a4c72916` | `XN2T.MKE` `148f04a9d779652e6b09e055295db247` | 0.0.6d3, `XenonEthernetLinkWatch` and `XenonEthernetStopOnDisable` true (`e36650b0…`) |
| `nw2d` (keys off) | `NW2D.ELF` `acd20916e639217fe81c22130dd83551` | `XN2D.MKE` `7acbb54dba8579b0022741cf6d473547` | 0.0.6d3, no keys (`5a7dc508…`) |

Each ELF is `GDVFIX.ELF` (`18949a37…`) with only the archive name changed
(3 bytes), so it boots from the eject button. The plist is `XGDV.MKE`'s with
the version and the keys changed. The four names are free on the stick
(checked 12:12). Copies: G5 `~/osx360-build/network/nw2/`, Xbox
`~/osx360-network/nw2/`. `nw2t` carries NW-1's default changes (cases 2, 3,
4) but not its keys: **stage it only after `nw1t` passed**, or decide anew.

### The test for the sitting (profile `nw2t`)

Pass criteria, written before the run (the grand plan's NW-2 is done when
Q3 passes: "pulling and plugging the cable 20 times always brings the
network back"):

| No. | Criterion |
| --- | --- |
| Q1 | `nw2t` boots to the desktop; `kextstat` shows XenonEthernet 0.0.6d3; the registry shows both keys `Yes` and `XenonEthEnable`; this boot's `system.log` has "Stop on disable is on", "Enabled (1)" and "Link up (1): …" (the medium is recorded; 100 Mbit/s full duplex expected); `IOLinkStatus` 3; SSH works |
| Q2 | `netstat -in` on `en3`: input packets above 0 at the start; over a 10 MiB round trip over SSH (equal checksums) input and output packets each rise by at least 7,000 (about 7,240 full frames each way, plus acknowledgements); input and output errors do not rise |
| Q3 | 20 cable cycles (out about 5 s, in about 25 s), all 20 seen by the ping. For each: "Link down" logged at most 3 s after the last ping reply before the pull; "Link up" logged before the first reply after the plug; that reply at most 10 s after the "Link up" line; SSH at most 30 s after it. `XenonEthLinkDown` and `XenonEthLinkUp` rise equally, by at least 20. Afterwards `IOLinkStatus` 3 and a 10 MiB check with equal checksums. Recorded, no criterion: how many changes the interrupt reported (`XenonEthLinkIrq`) and how many the watch found (`XenonEthLinkWatchFound`); `XenonEthTxKick` |
| Q4 | 5 times `ifconfig en3 down`, 5 s, `up` (from a script on the Xbox): each time the ping stops; it answers again at most 30 s after the `up`, SSH at most 60 s after it; `XenonEthStop` and `XenonEthEnable` rise by 1 each; `system.log` has "Disabled (n): controller stopped, 256 receive and … transmit buffers freed". After the five: mbuf clusters in use at most 32 above the start (without the freeing about 1,280 more), a 10 MiB check equal |
| Q5 | After 60 s idle: mbuf clusters at most 32 above; no `panic.log`; WindowServer, Finder and Dock running |
| Q6 | Regressions: `xbox-health.sh` (SSH login, desktop, an Ethernet transfer, audio playback) |

Run sheet (the holder is the `network` thread; the lead orders it into the
queue):

1. Stage by the boot safety protocol: checksum every file on `OSX360BOOT`;
   copy `NW2T.ELF` and `XN2T.MKE` from `~/osx360-network/nw2/`; save
   `kboot.conf.before-nw2t.bak`; add `nw2t="uda0:/NW2T.ELF"` and set
   `default=nw2t`; checksum again.
2. With the owner at the console and the owner's go: announce, wait 5 s,
   `sudo shutdown -h now`; the owner starts it with the eject button.
3. Right after the boot: put `kboot.conf.before-nw2t.bak` back (default
   `gdvfix`) and check it.
4. Claim with `quiet`; `nw2-test.sh pre`, then `stats` (2 minutes, nothing
   for the owner to do).
5. Announce, wait 5 s: `nw2-test.sh cable`. The owner pulls the Xbox's
   Ethernet cable, keeps it out about 5 s, plugs it back, waits about
   25 s; 20 times (about 10 minutes). The script follows by ping and
   cannot speak while the cable is out.
6. Announce, wait 5 s: `nw2-test.sh downup` (about 4 minutes; the owner
   stays at the console in case the network does not come back).
7. `nw2-test.sh idle`; `xbox-health.sh` (the owner listens for the audio).
8. Back to the base state: shutdown and the eject button (`gdvfix`), the
   stick's checksums, the health check, release.

Restarts: 2 (both from "off" with the eject button). The owner's part: the
two starts, the 20 cable pulls, at the console during steps 6 and 7; about
30 minutes in all.

Recovery:
- **The network is not back after a plug (step 5):** look at the link
  light; pull and plug once more. If still nothing: restart (the default is
  `gdvfix`). Afterwards read the `nw2t` boot's `system.log` (the link lines
  with the PHY registers) and `~/osx360-network/nw2/test-state.log`.
- **The network is not back after a down/up (step 6):** at the console,
  Terminal: `sudo ifconfig en3 up`. If that brings it back, that is a
  finding (record it); if not, restart into `gdvfix`.
- **`nw2t` boots without network:** as for `nw1t`: the `.bak` back
  (Terminal on the Xbox, or the stick on the PC), cold boot into `gdvfix`.
- **A panic:** restart; `test-state.log`'s last line says the step.

## 2026-12-06: NW-4 prepared (a panic's text over the network)

Branch `network/nw4-panic-sink`, from `network/nw2-link` `9a554e9` (so the
kext also carries NW-2's code, its keys off). Asked for by the lead at
11:49; the `platform` thread's needs in `coordination/notes/network.md`
(11:52), my answer in `coordination/notes/platform.md` (12:30).

### The design

- **The interface** is the `platform` thread's: `include/XenonPanicSink.h`
  (their `shared:` commit `5b5af81`, cherry-picked here as `54bdd56`).
  XenonPE (key `XenonPanicSinks`) calls each registered sink once at a
  panic, after the RAM record and the panic screen, on the panicking
  processor with interrupts off; and from `XenonPanicSinkTest` with the
  flag `kXenonPanicSinkFlagTest`, from a thread, without a panic.
- **The key** `XenonEthernetPanicSink` (off by default). With it on,
  `start()` makes four 2048-byte frame buffers (one physically contiguous
  `IOBufferMemoryDescriptor`) and registers after `registerService()`;
  `stop()` unregisters first.
- **Sending (way (a) of the note):** the next slot of the driver's own
  transmit ring, the way `sendTxPacket()` fills one: wait for the slot's
  owner bit to clear (at most 50 ms), fill it, book it as a finished packet
  without an mbuf so the ring's bookkeeping stays consistent, `sync`, owner
  bit, `sync`, `TxControl | Poll`, wait for the owner bit to clear (at most
  100 ms). At most 500 ms in all, by `mftb`. No lock, no allocation, no
  logging, no call outside the driver. Nothing is sent if the controller is
  not enabled.
- **The frame:** Ethernet broadcast from the console's MAC; IPv4 from
  `0.0.0.0` to `255.255.255.255`, TTL 64, identification = part number,
  header checksum computed; UDP 6666 to 6666, checksum 0; payload
  `XPNC <part>/<parts> <mftbu mftb, 16 hex digits>\n` and at most 1400 bytes
  of text; at most 4 frames.
- **The test mode:** with the test flag the same sending runs inside
  `executeCommand()` (the work loop's gate closed, so neither the driver's
  sends nor its interrupt handler touch the ring), then the counts are
  published (`XenonEthPanicCall`, `...PanicNotSent`, `...PanicFrameSent`,
  `...PanicFrameLost`) and one line is logged. At a real panic the counts
  go into the event array only.
- **Not covered:** under an SMP profile another processor may be in the
  driver's send path at the moment of the panic; a frame may then be lost
  (bounded by the limits). The same for a panic inside XenonEthernet's own
  transmit path.

### The commits

| Commit | What |
| --- | --- |
| `54bdd56` | `shared:` the interface header (cherry-pick of `platform`'s `5b5af81`) |
| `3f876d7` | the panic sink behind `XenonEthernetPanicSink`, 0.0.6d4 |
| `ada6cad` | `XenonEthernet/tools/nw4-listen.py`, the listener on the PC |

### Build and checks

- G5, clean build (GCC 4.2.1, `ld_classic`): XenonEthernet 88,388 bytes,
  md5 `69ae964ddd6b18af75c1fc5d41bd7220`; test copy with the key on at
  `~/osx360-build/network/nw4/t/XenonEthernet.kext` (version `0.0.6d4`).
- Imports, 492: new against the booting XenonEthernet are
  `IOService::getPlatform()`, `IOTimerEventSource::timerEventSource`,
  `kOSBooleanTrue` (all in the union of `XGDV.MKE`'s imports) and
  `IONetworkInterface::getParameter` (IONetworkingFamily, not a kernel
  symbol). No 64-bit division.
- Two compile problems found and solved: `IOPlatformExpert` hides
  `IOService`'s `callPlatformFunction(const char *, ...)` (the call goes
  through `IOService *`), and `IOWorkLoop::closeGate()` is protected in
  Tiger (the test runs through `executeCommand()`).
- On the PC, `panicBuildFrame()` compiled for x86 with a 4096-byte text:
  3 frames of 1468, 1468 and 1364 bytes; IP checksums valid, IP and UDP
  lengths right; `tcpdump -v` reads them as
  `0.0.0.0.6666 > 255.255.255.255.6666: UDP` without complaint.
  `nw4-listen.py`, given the 3 payloads out of order over the loopback,
  wrote the 4096 bytes back byte for byte.
- Still to do: Tiger's no-load checks (`kextload -n -t -z`, and `-n -z -s`
  with this boot's addresses), when no claim says `quiet=yes`.

### The test (draft; the `platform` thread makes it final)

The profile needs two changed kexts: XenonPlatform 0.0.5d6 with
`XenonPanicSinks`, XenonEthernet 0.0.6d4 with `XenonEthernetPanicSink`.
Who composes that mkext is asked of the lead (the composition rule speaks
of one kext under test).

- **Stage one (no panic, no restart beyond the boot into the profile):**
  `python3 -I XenonEthernet/tools/nw4-listen.py OUT 120` on the PC, then
  `platform`'s `XenonPanicTest` calls `XenonPanicSinkTest`. Pass: 3 of 3
  frames within 1 s; the text equals the sample byte for byte;
  `XenonEthPanicFrameSent` +3, `XenonEthPanicFrameLost` 0; SSH works
  afterwards; `eth-measure.sh` shows no new loss.
- **Stage two (a real panic, the owner at the console):** all frames within
  2 s of the panic; the text equals the panic screen's.

## Next step

1. The sitting for `nw1t` (third block of today's sitting, run sheet in the
   NW-1 section; `nw1-test.sh` now falls back to SSH if `nc` fails its
   check). At its end, with the lead's five minutes: the baseline
   `eth-measure.sh now 64 3` on the fresh `gdvfix` boot, and if `nc`
   failed again, one 1 MiB `nc -v` transfer to find why.
2. After `nw1t` passed: the `nw2t` sitting (run sheet above), when the
   lead puts it into the queue. Then decide with the lead which keys
   become the default (`XenonEthernetRxRestart`; `XenonEthernetLinkWatch`
   if `XenonEthLinkIrq` stayed 0 in Q3; `XenonEthernetStopOnDisable` if
   Q4 passed).
3. NW-4 (branch `network/nw4-panic-sink`, section above): Tiger's no-load
   checks of 0.0.6d4 when the desk allows; then wait for the `platform`
   thread's answer and the lead's word on who composes the two-kext test
   mkext; the stage-one test runs in a sitting with that profile.
