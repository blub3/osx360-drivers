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

## 2026-12-06 12:52 to 12:59: the `nw1t` sitting, block N: FAIL, link lost in the first flood

Profile `nw1t` (`NW1T.ELF` + `XNWT.MKE`), staged and started by the lead:
kernel 12:47:31 by the eject button, SSH 12:48:15; cache boot, 64691 free
pages; one processor; the stick's default already back on `gdvfix`. Desk
claimed by `network` with `quiet` at 12:52, released 12:59. Test
`XenonEthernet/tools/nw1-test.sh` from `e12a166`, log in
`~/xbox-test-logs/nw1-test.log` on this host.

| No. | Result | Numbers |
| --- | --- | --- |
| P1 | pass | XenonEthernet 0.0.6d2; `XenonEthernetRxRestart` and `XenonEthernetTestKnobs` `Yes`; the eight counts; both boot lines at 12:48:03; WindowServer, Finder, Dock; no `panic.log`; SSH |
| P2 | pass | over `nc` (the 1 MiB check passed): 64 MiB up in 17.6 s, down in 14.1 s, both md5 `9aa791611ec93ccd493bb44dfb08c96d` as the file; injected no-mbuf 68, failed-set 48; handled `RxNoBuffer` +68, `RxSetFailed` +48; `TestStall` 16 |
| P3 | **FAIL** | flood 1 (1400-byte UDP at 8500/s, 30 s, hold knob on) from 12:53:59: ping answered once (the first, 191 ms), then 153 of 154 lost; after the flood no ping and no SSH; the script stopped at 12:57:45. At 12:57:52 this host's neighbour entry for the Xbox was `INCOMPLETE` (no ARP answer). Counts before the flood: `RxHalt` 0, `RxRestart` 0, `TxHalt` 0 |
| P4 to P6 | not run | |

So the receiver-restart path did not keep the link when the ring
overflowed. Not known yet: whether the kernel panicked or kept running
(the owner's look at the screen and the link light, asked for through the
lead at 12:59), and, if it kept running, what the `RX restart` lines in
the `nw1t` boot's `system.log` say (`RxNext` before and after, the
driver's index): to read after the restart into `gdvfix`.

### Why the receiver may have died: read against the flood's numbers (13:10, before the console's data)

The timing. `XenonEthTestStall` was 16 after P2, so the handling counter
stood somewhere in its 4096-handling cycle; at 8500 frames/s with about one
handling per frame the next 100 ms hold came within about 0.5 s. The ping
lost everything after its first reply (191 ms). So the link most likely
died at the first hold: 850 frames arriving into 256 descriptors.

What 0.0.6d2 does then. The hold sits inside `handleRxInterrupt()`; after
it the same call takes all 256 full descriptors and gives them back. The
receiver is started again only by `restartReceiver()`, and only when an
interrupt's status has `RxHalt` (BIT1). The status that caused the hold's
handling was read and acknowledged before the hold.

The candidates, and what tells them apart:

| | Candidate | `XenonEthRxHalt` / `RxRestart` | `system.log` | The console |
| --- | --- | --- | --- | --- |
| A | The full ring does not raise `RxHalt` but "receive queue empty" (`IntStatus` BIT7, `RxIdle` in our header, `RxQEmpty` in sis190's, masked off by 0.0.6d2), or the `RxHalt` interrupt raised during the hold is never delivered. The receiver stays stopped; nothing starts it | 0 / 0 | no `RxHalt 1`, no `RX restart` line | desktop live |
| B | `RxHalt` comes, the restart value `0x00101C11` does not start a halted receiver again | 1 / 1 | one `RxHalt 1` and one `RX restart 1` line, nothing after | desktop live |
| C | The restart starts the receiver at the ring's start, the driver waits elsewhere | ≥ 1 | `RX restart` lines with `RxNext after` = `0x…` the ring's base and the driver's index elsewhere | live; might heal after one lap of 256 frames |
| D | The halt status stays set, every interrupt restarts again: an interrupt storm | counts doubling | `RxHalt`/`RX restart` lines at 1, 2, 4, … in quick succession | frozen |
| E | A panic | | lines stop | panic screen |

A is the most likely: libxenon writes the receiver's start value (with the
Poll bit) after every frame it sends (`enet.c`), which suggests that this
receiver stops when it runs out of descriptors and needs a kick, and Linux's
sis190 never handles `RxHalt` at all. The fix for A (and B to D) would not
wait for a halt: after `handleRxInterrupt()` has given descriptors back,
kick the receiver (write the start value) when the ring had been full, and
unmask BIT7 to learn what the hardware raises. A diagnostic for the next
build: the OR of every `IntStatus` seen, published as a registry property.

### What the console kept (read 13:19 to 13:21 on the `gdvfix` boot of 13:15:57)

- The owner, at the console before switching it off (to the lead, 13:17):
  the command ran, the system was "super slow" (not measured; this profile
  is slow anyway, so not read as a storm), and it shut down normally.
- `~/eth-stuck.txt` (the registry at 13:14, link dead for 20 minutes):
  every count exactly as at the flood's start: `RxHalt` 0, `RxRestart` 0,
  `TestStall` 16, `TestNoBuffer` 70, `TestSetFailed` 51, `RxNoBuffer` 70,
  `RxSetFailed` 51, `TxHalt` 0.
- `system.log`: the last XenonEthernet line is `TestStall 16` at 12:53:51;
  nothing from the driver after the flood began at 12:53:59; the system
  ran on (an audio line at 13:03, the owner's command, `shutdown: halt` at
  13:14:41).
- `test-state.log`: its last line is the flood's start (12:53:58).

**What follows.** No hold happened in the flood (`TestStall` stayed 16),
and the driver handled fewer than 1024 frames after the flood began (the
knob injects a no-mbuf drop at every 1024th: `TestNoBuffer` stayed 70).
So reception stopped within about 0.1 s, without any `RxHalt` and without
the knob's help. Candidate A, refined: at 8500 frames/s the 256 receive
descriptors hold 30 ms; one delay of the work loop longer than that fills
the ring, the receiver stops without raising `RxHalt` (bit 1), and 0.0.6d2
never starts it again: it handles the full ring once and then waits for an
`RxDone` that cannot come. B to E are out (no `RxHalt`, no restart, the
desktop ran, no panic).

**The fix to build:** after `handleRxInterrupt()` has given descriptors
back, write the receiver's start value (the Poll bit) as libxenon does
after every send, at least whenever the call found the ring full; a 1 s
timer that handles the ring and kicks the receiver when frames stopped
while the ring is full; and, for diagnosis, the OR of every `IntStatus`
read, published, to learn which bit (if any) the full ring raises. The
floods stay the test.

### A trace that survives a dead link (for the next run)

- `XenonEthernet/tools/eth-trace.sh` runs on the Xbox, started by the test
  before P2 (`sudo nohup nice -n -10`, ends by itself after 1200 s or on a
  stop file): once a second the driver's counts, en3's packet counts, mbuf
  clusters and the load, then `sync`, which also writes `system.log`'s
  newest lines to the disk. A gap in the seconds means user processes did
  not run (candidate D).
- `nw1-test.sh` now syncs after each state line and fetches the trace at
  the end; after a lost link it says where the trace stays on the Xbox.
  The driver version it expects is `WANT_VER` (default 0.0.6d2).

### Throughput baseline, `gdvfix` base state (13:21 to 13:24)

Fresh `gdvfix` boot of 13:15:57 (cache boot, 64697 free pages, one
processor, XenonEthernet 0.0.6d1, health PASS at 13:18 by the lead),
`tools/host/eth-measure.sh now 64 3`: `nc` up 4.94, 4.94, 4.93 MiB/s,
down 4.70, 4.69, 4.94 MiB/s; SSH up 3.40, down 3.42 MiB/s; 5355 to 5968
external interrupts/s; `top` during the transfers 52 to 55 % system,
19 to 26 % idle. (2026-11-25, another profile: 11.2 MiB/s over `nc`.)

`eth-trace.sh` on the same boot, 10 s: 8 samples; one sample takes
0.88 s of wall time (`ioreg -c XenonEthernet` alone 0.72 s) but about
0.05 s of CPU. en3's packet counts read 0 under 0.0.6d1 (the driver keeps
no statistics before NW-2).

## 2026-12-06 13:30 to 13:40: the fix, 0.0.6d7, and test profile `nw1u`

### The change (commit `5274f52`, one commit, all behind `XenonEthernetRxRestart`)

- `handleRxInterrupt()` returns the descriptors it handled. A handling that
  went round the whole ring (256 or more) kicks the receiver: event
  `RxFull`. A stall before or during a handling always ends in such a
  handling, because the receiver can only stop once all 256 descriptors
  hold frames.
- A 1 s `IOTimerEventSource` on the driver's work loop (so never at the
  same time as the interrupt handler), armed in `enable()`, cancelled in
  `disable()`, removed in `free()`. After a second with no frame handled it
  handles whatever waits (`RxLate` if it found frames) and kicks
  (`RxWatchKick`). It catches a stall the `RxFull` rule misses, for example
  a receiver that stops one descriptor early.
- A kick writes the receiver's start value `0x00101C11` to `RxControl`
  again, as libxenon does after every frame it sends while it receives;
  so it is taken to be harmless to a running receiver. That is not proven
  on this hardware yet: P1b and P5 below test it. At powers of two each
  kind logs `RX kick (full ring|watchdog|RxHalt N): RxNext before, after;
  driver at …`, to learn whether the write moves the receiver's position.
- `XenonEthIntStatusSeen`: the OR of every interrupt status read, masked
  bits included, published and logged when a new bit appears. It shows
  whether a full ring raises any bit (sis190 names 0x80 `RxQEmpty`).
- Without the key nothing of this runs: no timer is created, the counts
  stay 0, and the default boot behaves as before. A failure to create the
  timer is logged and the driver goes on without it.

### Build and archive

- Clean build on the G5 (GCC 4.2.1, `ld_classic`, SDK `12b9fac`), load
  0.01: no warnings; executable 75900 bytes, MD5
  `9ac095c2fa6c9c2cc1068882405d43f2`. Imports against 0.0.5: 2 new
  (`IOTimerEventSource::timerEventSource`, and `kOSBooleanTrue` from the
  keys of 0.0.6d2), none outside the booting mkext's union, none dropped.
- Test kext on the G5 `~/osx360-build/network/nw1/u/`: `CFBundleVersion`
  and `OSBundleCompatibleVersion` 0.0.6d7, keys `XenonEthernetRxRestart`
  and `XenonEthernetTestKnobs` true; the plist differs from `nw1t`'s only in
  the version (`plutil -lint` OK).
- `XNWU.MKE`: `XGDV.MKE` (MD5 `cdddf867bda5b42c39323edec16f4363`) with only
  XenonEthernet replaced (`repack_kext.py`: the 7 other kexts
  byte-identical); 358400 bytes, MD5 `93ed86476a885639ba5344e42b50ed67`.
- `NW1U.ELF`: `GDVFIX.ELF` (MD5 `18949a37f161c22a9f6a4205d05b3a6a`) pointed at
  `XNWU.MKE`, 3 bytes differ; MD5 `988dd2e9bdd871834c2e68f5646bd4ec`.
- Tiger's checks on the Xbox, 13:36:49 to 13:37:55 (the `gdvfix` boot of
  13:15:57, inside the `audio` thread's claim while it was not quiet,
  noted in the desk log; nothing loaded, `kextstat` showed XenonEthernet
  0.0.6d1 as booted before and after): `mkextunpack` gives 8 kexts, the 7
  others byte-identical to `XGDV.MKE`, XenonEthernet `9ac095c2…` with
  version 0.0.6d7; `kextload -n -t -z` "appears to be valid";
  `kextload -n -z -s` at this boot's addresses: exit 0, 0 undefined
  symbols. `XNWU.MKE` and `NW1U.ELF` are in `~/osx360-network/nw1/` on the
  Xbox (MD5s as above).

### The test for the sitting (profile `nw1u`): pass criteria, written before the run

`XenonEthernet/tools/nw1-test.sh` (now expects 0.0.6d7; `WANT_VER=0.0.6d2`
gives the `nw1t` checks). Unchanged from `nw1t` except where marked.

| No. | Criterion |
| --- | --- |
| P1a | `nw1u` boots to the desktop; `kextstat` shows XenonEthernet 0.0.6d7; the registry shows both keys `Yes` and the eleven `XenonEth*` counts; `system.log` has "Receiver restart is on: after RxHalt, after a full ring, and a 1000 ms watchdog" and "Test knobs are on" for this boot; SSH works. (New: the version, eleven counts, the line) |
| P1b | New. 20 s without a command: afterwards ping answers within 3 s and an SSH command within 30 s. `RxWatchKick` and `RxLate` are recorded |
| P2 | 64 MiB up and down: both MD5 sums equal; `TestNoBuffer` +40 or more, `TestSetFailed` +20 or more; `RxNoBuffer` and `RxSetFailed` rise at least as much |
| P3 | After each flood: ping within 5 s, SSH within 30 s; `RxRestart` rises exactly as much as `RxHalt`; the 10 MiB round trip has equal checksums. Changed: over all floods `RxFull` rises by at least 1 (expected about one per `TestStall` in a flood, more if the work loop stalls by itself as in `nw1t`) |
| P4 | Four floods of 30 s, each meeting P3: three of 1400-byte datagrams at 8500/s, one of minimum-size frames as fast as the host sends |
| P5 | 60 s after the last flood: mbuf clusters at most start + 32; no `panic.log`; WindowServer, Finder, Dock. New: then a 10 MiB round trip with equal checksums, and `RxWatchKick` 1 or more over the whole run (the idle kick was exercised) |
| P6 | Regressions: `xbox-health.sh`: SSH, WindowServer/Finder/Dock, an Ethernet transfer, audio playback |

Recorded, not judged: `XenonEthIntStatusSeen`, the `RX kick` lines (RxNext
before and after), `eth-trace.sh`'s samples, `RxLate`.

Run sheet: as for `nw1t` (section "The test for the sitting"), with
`NW1U.ELF` and `XNWU.MKE` from `~/osx360-network/nw1/`,
`kboot.conf.before-nw1u.bak`, the entry `nw1u="uda0:/NW1U.ELF"` and
`default=nw1u` while staging; step 4 puts the `.bak` back at once (default
`gdvfix`, its MD5 measured at staging), so a lost link needs only the
owner's restart. Restarts: 2 (into `nw1u`, back to `gdvfix`); the owner's
part about 30 min. Recovery as for `nw1t`; after a lost link the trace on
the Xbox (`~/osx360-network/nw1/trace-*.log`) and `system.log` tell which
kick ran last.

## 2026-12-06 16:45: the screen copy's deaf window (lead's finding of 16:40), prediction before measuring

The lead's finding (`session-baseline/2026-12-06-threads-sitting/FINDING-framebuffer-refresh.md`):
`XenonPE::refreshFramebuffer()` converts the whole screen with interrupts
off, then rests 500 ms. A ping every 20 ms on the 720p boot of 16:37:32
shows the Xbox deaf for about 290 ms every 0.8 s; at 1080p the copy is
about 0.7 s of every 1.2 s (the `audio` thread's timer count: interrupts
on about 41% of the time).

**Prediction, written before the 720p baseline runs.** If the deaf window
bounds TCP (the PC's sender stops once the Xbox's receive window, about
45 full frames, is unacknowledged, and resumes when the window ends), the
throughput scales with the share of time the Xbox is not deaf: 4.9 MiB/s
at 1080p with about 41% gives **7 to 9 MiB/s at 720p** (64% from the ping
pattern, 73% from `kernel_task`'s 26.6%). Near 4.9 MiB/s would mean
something else bounds it. The 20 ms ping beside the transfers should show
the same gaps as at rest.

## 2026-12-06 16:46 to 16:50: the 720p boot, measured (not the base state)

The `gdvfix` boot of 16:37:32 came up with the console at 1280x720 and
XenonFramebufferTest rejected ("probe rejected (mode=mismatch)" at
16:37:54), so XenonPE's screen copy works on 1280x720. Not the base state;
compared with the 1080p base-state boot of 13:15:57 only for the screen
size. Claimed with `quiet` 16:46:33, released 16:50; nothing loaded, no
restart, stick untouched. XenonEthernet 0.0.6d1 as booted.

| What | 1080p (13:21 to 13:24) | 720p (16:46 to 16:49) |
| --- | --- | --- |
| 20 ms ping at rest | not measured | 20 deaf windows in 15.7 s: median 302 ms, longest 311 ms, period 760 ms, deaf 38%; 0 of 750 lost |
| 20 ms ping beside the transfers | not measured | 165 windows in 131 s: median 304 ms, longest 317 ms, period 760 ms, deaf 38%; 0 of 6281 lost |
| `nc` up, MiB/s | 4.94, 4.94, 4.93 | 6.96, 6.43, 7.19 |
| `nc` down, MiB/s | 4.70, 4.69, 4.94 | 6.95, 6.71, 6.97 |
| SSH up / down, MiB/s | 3.40 / 3.42 | 4.92 / 4.95 |
| External interrupts/s | 5355 to 5968 | 7434 to 7972 |
| `top` during up / down | 52 to 55% system, 19 to 26% idle | 79% system, 12% idle / 60% system, 37% idle |

**Against the prediction (16:45, before the run):** 7 to 9 MiB/s
predicted, 6.4 to 7.2 measured: at the low edge, just under. The ratio
720p to 1080p is 1.41 for `nc` (means 6.87 and 4.86) and 1.45 for SSH,
against 1.51 from the time the Xbox is not deaf (62% and 41%). So the deaf
window accounts for most of the 1080p rate, not all of it. Divided by the
share of time not deaf, both boots give the same rate: 11.1 MiB/s (720p)
and 11.8 MiB/s (1080p), close to the 11.2 MiB/s of 2026-11-25 (another
profile). [arithmetic] The rest of the gap fits a cost of TCP per window
(Linux's smallest retransmission timeout, 200 ms, is shorter than the
window, so the sender may time out and start slowly again in every cycle).
[inference, not measured] The window does not grow under network load (38%
at rest and during the transfers).

### Read with the finding: the `nw1t` stop, 4.9 MiB/s, and 0.0.6d7

- **The `nw1t` boot (12:47:31) was at 1920x1080** (`system.log` 12:48:03:
  "attached to inherited 1920x1080 framebuffer"), so deaf about 0.7 s of
  every 1.2 s. At 8500 frames/s the 256 descriptors are full 30 ms into
  any window. The flood's first ping answered after 191 ms (inside a
  window), `TestStall` stayed 16 and no 1024th frame was handled: the ring
  filled in the flood's first window, without the knob.
- **So the window explains why the ring filled, not why reception stayed
  dead.** That part is the hardware (it stops at a descriptor it does not
  own, raises no `RxHalt` and does not look again) and 0.0.6d2 (it never
  wrote the start value again). Both were needed for the loss.
- **Why normal use survives:** TCP never has more than its window (about
  45 full frames) unacknowledged, so a deaf window holds the sender instead
  of filling the ring; at 1080p only traffic above about 365 frames/s
  (256 per 0.7 s) without such feedback fills it. The flood does.
- **4.9 MiB/s at 1080p:** mostly the window (TCP stalls in every cycle),
  as measured above; the driver itself moves about 11 to 12 MiB/s while it
  may run.
- **0.0.6d7 when the ring fills in every cycle (a flood at 1080p):** the
  ring fills 30 ms into each window and the frames after that are lost
  (about 5,700 per window at 1080p, 2,300 at 720p). When interrupts come
  back, the pending interrupt hands up the 256 waiting frames, the
  handling counts 256 and kicks the receiver (`RxFull`). So `RxFull` rises
  about once per window: about 25 in a 30 s flood at 1080p, 39 at 720p,
  and at most 41% (62%) of the flood's frames arrive. Nothing in the driver
  can act earlier: nothing runs while interrupts are off. If the hardware
  stops one descriptor early (255), `RxFull` misses it and the watchdog
  kicks after a second without frames: reception would then be mostly
  dead during a flood but come back after it; `RxFull` per flood tells
  which. A bigger ring would not help (0.3 to 0.7 s at 8500 frames/s is
  2,500 to 6,000 descriptors); the cure is the screen copy (the `gpu`
  thread's file): with interrupts on, or in bands of at most about 20 ms.
- **For the `nw1u` test** (`fc16baf`, and the screen-mode lookup fixed
  here): it logs the boot's screen mode, a 20 ms ping at rest, and a 20 ms
  ping beside the whole run, summed up by `XenonEthernet/tools/ping-gaps.py`.
  Recorded, not judged: `RxFull` per large flood, expected about the number
  of deaf windows in it (30 s / period). The pass criteria stay as written
  (13:30 to 13:40); a window of at most 0.7 s fits P3's 5 s for the ping.
  The boot's screen size changes the numbers: compare `nw1u` with boots of
  the same size only.

## 2026-12-06 17:12: criteria for the `network` slot on `rfsh1` (written before the run)

`rfsh1` (queue entry 24; the run sheet's "Addition (17:07)"): `XRF1.MKE`
differs from `XGDV.MKE` only in XenonPlatform (the `gpu` thread's
`bdee019`: the screen copy in bands of 16 rows, 10 ms apart, interrupts on,
a faster loop). XenonEthernet is the default's: `kextstat` showed 0.0.6d1
on today's `gdvfix` boots (the lead's message said 0.0.5); for this
question the same receive path: no counts, no kick, a receiver stopped by
a full ring stays stopped.

Program: `XenonEthernet/tools/rfsh1-net.sh` (about 4 minutes; it stops
unless `network` holds the desk). Bases of the same screen size: 1080p,
the `gdvfix` boot of 13:15:57 (`nc` up 4.94, down 4.78 MiB/s; ping not
measured, about 0.7 s of every 1.2 s deaf by arithmetic); 720p, the boot of
16:37:32 (`nc` up 6.86, down 6.88; deaf 302 ms every 760 ms, longest reply
291 ms).

| No. | Criterion |
| --- | --- |
| N1 | The screen size is read from `system.log` first (1920x1080 or 1280x720) and picks the base; XenonPE's "refresh candidates" line is there for this boot |
| N2 | 20 ms ping at rest, 1500 pings (30 s): all answered, longest reply at most 30 ms. 30 ms is the receive ring at the flood's rate (256 descriptors at 8500 frames/s); the script also prints the ring's fill for the longest reply (8.5 descriptors per ms) |
| N3a | `eth-measure.sh now 64 3`: the mean of the three runs each way at least 0.95 of the base of the same size (no regression) |
| N3b | Recorded, not judged: the prediction that both ways reach at least 6.5 MiB/s at 1080p (6.5 to 8.5 expected) or 8 at 720p (8 to 10): the copy keeps about 37% (21%) of the processor but no longer holds TCP for 0.3 to 0.7 s |
| N4 | The 20 ms ping beside the transfers: all answered, longest at most 30 ms, no reply over 50 ms |
| N5 | SSH works after the transfers; SSH's rates recorded (bases 3.4 and 4.9 MiB/s) |
| N6 | Only with `FLOOD=yes`, on the owner's word in the sitting: 10 s of 1400-byte UDP datagrams paced at 8500/s (as `nw1t`'s large flood) with a 20 ms ping beside; ping answers within 5 s after it, SSH within 30 s, a 10 MiB round trip equal. On this driver a filled ring stops the receiver for good, so a pass shows directly that the ring did not fill. A fail costs a start by hand (the stick's default is already `gdvfix` again) |

Whether the ring stays below the stop: N2 and N4 answer it by the
longest wait a frame can have (at most 30 ms at the flood's rate; 15 ms or
less gives the ring twice the room); N6 answers it directly, at a risk.
Normal TCP cannot fill the ring (about 45 frames unacknowledged at most),
so the transfers alone cannot show it.

**What it changes for `nw1u`.** If N2 and N4 pass, the screen copy stops
being the routine cause of a full ring on a profile with the fix. `nw1u`
still has to prove what it was built for: that the kick and the watchdog
do no harm to a running receiver (P1b, P5), and that the receiver comes
back after a full ring, which can still happen (the test knob's 100 ms
hold fills it; any other long stretch without interrupts would). `nw1u` as
built keeps the old XenonPlatform, so each deaf window fills the ring: the
worst case, which is the right test of recovery; its criteria stay. The
candidate for a new default would then be the two together (`rfsh1`'s
XenonPlatform and 0.0.6d7), with the floods filling the ring only on the
knob's holds. If N2 or N4 fails, `nw1u`'s role is unchanged and full rings
stay routine under UDP bursts until the copy is fixed further.

Fixed in passing: `nw1-test.sh` and `rfsh1-net.sh` set `LC_ALL=C`. This
PC's `de_DE` locale makes `mawk` read "6.96" as 6 and compare "12.3" and
"5" as strings, so a check like "ping back within 5 s" could pass at
12.3 s. `nw1-test.sh` had not run since its time checks were written.

## 2026-12-06 17:49 to 17:52: the `network` slot on `rfsh1`: N1 to N5 pass

The `rfsh1` boot of 17:32:14 (the owner's eject start, 1920x1080, cache
boot, one processor, XenonEthernet 0.0.6d1, nothing loaded by hand; the
stick's default already back on `gdvfix`). Claimed with `quiet` 17:49:50,
released 17:52:23; `rfsh1-net.sh` without N6 (the lead, 17:48: the owner
not asked, and a lost link would cost the sound start that follows). The
lead's numbers for this boot: copy 548 to 551 ms per screen in 68 bursts,
longest burst 8.65 ms.

| No. | Result | Base 1080p (13:15:57 boot) | Verdict |
| --- | --- | --- | --- |
| N1 | 1920x1080; "XenonPE::mapGPU(): refresh candidates: interrupts on, band 16 rows (10 ms apart), fast loop on, timing on" | | pass (see below) |
| N2 | 20 ms ping at rest: 1500 of 1500, no reply over 50 ms, longest 9 ms (about 76 of 256 descriptors at 8500 frames/s) | about 0.7 s of every 1.2 s deaf (arithmetic) | pass |
| N3a | `nc` up 9.50, 9.45, 9.40; down 9.59, 9.63, 9.66 MiB/s; means 9.45 and 9.63 | 4.94 and 4.78 | pass (1.91 and 2.01 times) |
| N3b | at least 6.5 both ways predicted (6.5 to 8.5) | | holds, above the range |
| N4 | 20 ms ping beside the transfers: 5141 of 5141, none over 50 ms, longest 23 ms (about 195 of 256) | | pass |
| N5 | SSH works; SSH up 5.12, down 5.22 MiB/s | 3.40 / 3.42 | pass |
| N6 | not run | | |

Also: external interrupts 7214 to 8729/s (base 5355 to 5968); `top`
during the upload 90% system, 6% idle; during the download 76% system,
23% idle. The upload is now bound by the processor.

N1's check in the script matched a `sudo` log line of another thread's
grep for the same words, not the kernel's line; the kernel's line was then
read by hand at 17:52 (quoted above), so N1 passes. The script now reads
only the kernel's line.

**What follows**
- **The ring:** the longest wait a frame had was 9 ms at rest and 23 ms
  while the processor was busy with the transfers. At the flood's rate
  that is 76 and 195 of the 256 descriptors: below the point where this
  driver's receiver stops, but under load with a margin of only 1.3 (256 /
  195), not the 2 I wanted (15 ms). Not proven by a flood (N6 not run).
- **Throughput:** twice the 1080p base and above my prediction (6.5 to
  8.5). I had scaled by the processor share the copy keeps (about a third);
  the gain is larger, so the deaf windows cost more than their share of
  time: the TCP restart after each window (inference, consistent with the
  720p result being just under its prediction). The driver is not the
  bound at these rates: the upload ran with 6% idle.
- **For `nw1u`: nothing in its criteria changes.** With `rfsh1`'s copy the
  floods would rarely fill the ring by themselves, but the margin under
  load is small, and the knob's 100 ms hold and any other long stretch
  still fill it; so the kick and the watchdog stay needed, and `nw1u` (old
  XenonPlatform, a full ring in every window) remains the right test of
  recovery. A candidate default would be `rfsh1`'s XenonPlatform together
  with 0.0.6d7.

## 2026-12-06 19:55 to 19:58: `nw1u` composed again on `rfsh1`: profile `nw1r`

The stick's default is `rfsh1` since 18:42 (the owner, 18:40: "Yes, make
it default"), so the base state is a fresh `rfsh1` boot. `XNWU.MKE` was
composed on `XGDV.MKE` (the old screen copy) and was never staged; it and
`NW1U.ELF` are withdrawn (copies on the G5 and in `~/osx360-network/nw1/`
on the Xbox stay, not for the stick).

**Archive** (host only; scratch and G5 `~/osx360-build/network/nw1/`):
- `XNWR.MKE` (414,080 bytes, MD5 `912eba0faddb266ef76192a337e903df`):
  `XRF1.MKE` (`a19b45b8b67320bc16ec1e0145db928e`, from `gpu-work/refresh/`)
  with only XenonEthernet replaced by the same test kext as before:
  executable `9ac095c2fa6c9c2cc1068882405d43f2` (commit `5274f52`, 0.0.6d7),
  plist `fc1cd7ca9fd32e31049da53fd4015095` (keys `XenonEthernetRxRestart`
  and `XenonEthernetTestKnobs` true). `repack_kext.py`: the 7 others
  byte-identical.
- `NW1R.ELF` (MD5 `22bd1c3c0c4103a2d0ad5aa556a4f36a`): `RFSH1.ELF`
  (`45f8849d…`) with the archive name changed, 3 bytes differ; made from
  `GDVFIX.ELF` instead it is byte for byte the same.
- `XenonEthernet/tools/mkext-diff.py XRF1.MKE XNWR.MKE XNWU.MKE`
  (`LC_ALL=C`; it reads each kext's plist and executable and the Mach-O
  symbol table itself):

| Kext | plist `XRF1` / `XNWR` | executable `XRF1` / `XNWR` | |
| --- | --- | --- | --- |
| IOGraphicsFamily | `7243f037` / `7243f037` | `79b73d0c` / `79b73d0c` | identical |
| XenonAudio | `dad0817c` / `dad0817c` | `1b5beed2` / `1b5beed2` | identical |
| XenonEthernet | `9a1324e1` / `fc1cd7ca` | `7b58cbf1` / `9ac095c2` | differs |
| XenonFramebufferTest | `ae5d2634` / `ae5d2634` | `4cd97a61` / `4cd97a61` | identical |
| XenonPCI | `56c74543` / `56c74543` | `8fdc57f9` / `8fdc57f9` | identical |
| XenonPlatform | `61534ef0` / `61534ef0` | `b8b590fa` / `b8b590fa` | identical |
| XenonSATA | `a6a84782` / `a6a84782` | `34385a84` / `34385a84` | identical |
| XenonSMC | `54c1c4c5` / `54c1c4c5` | `27d3948f` / `27d3948f` | identical |

- XenonEthernet's kernel imports: 492 (the default's 490); added
  `IOTimerEventSource::timerEventSource` and `kOSBooleanTrue`, both
  imported by kexts of `XRF1.MKE` (1516 distinct imports in all); none
  dropped. Plist, executable and imports identical to the earlier `nw1u`
  archive's XenonEthernet. The script's symbol reader gives the same 492
  names as the G5's `nm -u` of the build.

**Tiger's checks, done 21:15:10 to 21:15:24** on the `rfsh1` base boot of
21:11:20 (the owner's eject start; health PASS 21:14 by the lead), the desk
free, no claim; nothing loaded (`kextstat`: XenonEthernet 0.0.6d1 as
booted, before and after), the stick only read: `XNWR.MKE` and `NW1R.ELF`
copied to `~/osx360-network/nw1/` (MD5s as above); `mkextunpack` of
`XNWR.MKE` and of the stick's `XRF1.MKE` (`a19b45b8…`): 8 kexts each, the
7 others identical in plist and executable, XenonEthernet `9ac095c2…`
version 0.0.6d7; `kextload -n -t -z` "appears to be valid";
`kextload -n -z -s` at this boot's addresses: exit 0, 0 undefined
symbols. `nw1r` is ready for its sitting.

**Names on the stick** (all free in `osx360boot.rfdef.md5`): `NW1R.ELF`,
`XNWR.MKE`, the entry `nw1r="uda0:/NW1R.ELF"`, the backup
`kboot.conf.before-nw1r.bak`.

**Criteria on the base `rfsh1`.** The table of 13:30 to 13:40 stands, with
these changes (written before any run):
- **P0, new and judged** (`nw1-test.sh`, `fc16baf` recorded it; now
  judged): XenonPE's kernel line "refresh candidates: …" is in
  `system.log`, and the 20 ms ping at rest (750 pings) has its longest
  reply at most 30 ms (`rfsh1`'s base, 17:49: 9 ms). It checks that the
  base is `rfsh1`'s copy, so the floods fill the ring only where the test
  means to.
- **P1a:** `nw1r` in place of `nw1u`; the rest as written.
- **P3:** unchanged (`RxFull` at least 1 over the floods). Expected now:
  `RxFull` about the number of `TestStall` holds during the large floods
  (a 100 ms hold lets about 850 frames arrive into 256 descriptors), plus
  the small flood's own bursts; no longer one per deaf window.
- **Recorded, not judged:** the 20 ms ping beside the run (`rfsh1`'s base
  under load: longest 23 ms); P2's rates (the knobs drop frames and hold
  the receive work on purpose, so they are not compared with `rfsh1`'s
  `nc` 9.45 / 9.63 MiB/s). A comparison without the knobs needs a profile
  with `XenonEthernetRxRestart` alone (not built).
- **Run sheet:** as for `nw1t`, with `nw1r`'s names; step 4 puts
  `kboot.conf.before-nw1r.bak` back at once, so the default is `rfsh1`
  again before the first flood, and a lost link costs one start by hand
  into the base state.

## 2026-12-08 12:49: `nw5c`, the packet counts alone on the default (criteria written before the run)

The lead asked today, for the owner's question (quoted by the lead) "And I
don't see received and sensed packages for the Ethernet connection. What is
missing for the Ethernet driver?": the counting of `5af21c8`
(`network/nw2-link`) on `main`'s driver, without NW-1 or NW-2.

- **Branch** `network/nw5-counters` from `main` (`8cf146b`), commit
  `5d3f931`: `configureInterface()` fetches the interface's `IONetworkStats`
  buffer; `inputPackets`, `inputErrors`, `outputPackets` and `outputErrors`
  are counted where `5af21c8` counts them. `main`'s receive path is kept: a
  dropped frame still goes to `inputPacket(NULL)`, as in the default. 43
  lines in 3 files.
- **Build** from clean on the G5 (`~/osx360-build/network/nw5/`, GCC 4.2.1,
  `ld_classic`, `KEXT_VERSION=0.0.6d9`): 0 warnings; executable
  `c150f94e92c9759d8a6610eaf491e581` (69,740 bytes), plist `8d01c978…`.
- **Archive** `XN5C.MKE` `95dce713d4067b5d61033f422139948f` (431,552
  bytes) = `XRSN.MKE` `92025222…` (`platform`'s copy, checksum checked) with
  only XenonEthernet replaced (`repack_kext.py`). `mkext-diff.py`: the other
  7 kexts identical in plist and executable; XenonEthernet has 490 imports as
  before (the G5's `nm -u` gives 490 too): one added, one dropped
  (`IONetworkController::configureInterface`, now overridden). The added
  one, `IONetworkInterface::getParameter`, is in no kext of `XRSN.MKE`.
  It is not a kernel symbol: Tiger's IONetworkingFamily 1.5.0 (the copy in
  `~/osx360-build/network/tiger-ref/`) defines it (`T` at `0x1040c`), and
  XenonEthernet already lists `com.apple.iokit.IONetworkingFamily` in
  `OSBundleLibraries`, where all its other `IONetworkInterface` imports come
  from. Copies: G5 `~/osx360-build/network/nw5/`.
- **Names**, free on the stick (`osx360boot.2026-12-08-k1-after-restore.md5`):
  `XN5C.MKE`, `NW5C.ELF` (`firmware` makes it from the default's ELF, the
  archive name changed), entry `nw5c`, `kboot.conf.before-nw5c.bak`.
- **Open looks** (Xbox running, a claim, nothing loaded, about 2 minutes):
  Tiger's `mkextunpack` of `XN5C.MKE` against the stick's `XRSN.MKE`;
  `kextload -n -t -z` of the kext; the no-load link check
  `kextload -n -z -s DIR -a` with IONetworkingFamily's, IOPCIFamily's and
  XenonEthernet's addresses from `kextstat`. That check links
  `getParameter` against the running IONetworkingFamily.

### Criteria (`XenonEthernet/tools/nw5-test.sh`, about 3 minutes)

A 10 MiB copy is 10,485,760 bytes; a 1500-byte frame carries at most 1,460
bytes of TCP payload, so the fewest frames for it are 7,182 (with TCP
timestamps 1,448 bytes: 7,242; SSH adds under 1 %). A frame counted twice
would give 14,364 or more.

**Correction, 2026-12-11 13:01, before the run:** 10,485,760 / 1,460 = 7,182.03, so the
fewest frames are **7,183**, not 7,182 (a double count: 14,366 or more). `nw5-test.sh`
has always computed 7,183, so C3 and C4 judge at 7,183. Found by a host dry run with a
stubbed `ssh` (C1 to C6 judged, exit 0).

| | Pass |
| --- | --- |
| C1 | `kextstat` shows XenonEthernet 0.0.6d9; no "No interface statistics buffer" line in this boot's `system.log`; WindowServer, Finder and Dock running |
| C2 | First look at `netstat -inb -I en3` (link row): Ipkts and Opkts above 0 |
| C3 | 10 MiB into the Xbox through SSH: change of Ipkts 7,182 to 10,000; Opkts 1,000 to 10,000 (the acknowledgements: about one for every two segments, about 3,600); Ibytes / Ipkts 1,000 to 1,518 (the family counts the bytes itself, so this compares its count with ours); MD5 equal |
| C4 | 10 MiB out of the Xbox: the same with in and out swapped |
| C5 | Ierrs equals this boot's "Failed to get/set the packet" lines (expected 0); Oerrs 0 |
| C6 | `xbox-health.sh --no-gpu-suite` passes (SSH, desktop, no panic or new crash log, 8 MiB round trip, audio) |

Recorded, not judged: TCP's own counts (`netstat -s -p tcp`) beside each
copy, the boot kind (`vm_page_bootstrap`), uptime. No throughput is judged:
`rfsen` has no `nc` base.

**Where the owner sees the counts:** `netstat -in` in Terminal (Ipkts,
Ierrs, Opkts, Oerrs on the `en3` row; that is where the NW-2 look of
2026-12-06 saw 0). Network Utility's Info tab and Activity Monitor's network
view probably read the same counts, but no source read or run shows it. The
owner may look during the run; it is recorded, not judged.

### Reasons against, weighed

1. **The NULL packet path** (NW-1's finding 2): the counting does not need
   NW-1's fix. 0.0.6d9 keeps the default's path exactly and counts the drop
   before it, so the exposure is the default's. A drop needs an mbuf
   shortage; C5 shows any.
2. **Cost:** one test and one 32-bit add per frame and per sent packet. The
   frame's own copy moves up to 1,514 bytes. Not measurable.
3. **The new import** is the one new thing the boot links. By its letter the
   rule of section 12 is not crossed (not a kernel symbol), and the no-load
   link check proves it before staging. Were the link to fail at the boot
   anyway: no XenonEthernet, no SSH; the owner switches off and starts with
   eject into the default (the stick's `kboot.conf` goes back right after
   the test boot, as for `nw1r`).
4. **Merge:** NW-1 changes the same lines of `handleRxInterrupt()`. If both
   reach `main`, the conflict is small and `5af21c8` already holds its
   resolution. Not a reason against.

None is decisive.

## 2026-12-09 07:27 to 08:01: NW-1 and NW-3 composed on `rfsen`; Tiger's checks of all three pass

The lead's tasks of 12-09 morning (the owner is away all day: no start, no
stick change). The scratchpad copies of 12-08 were gone; the G5's copies
matched their sums and were used.

- **New names**, because `XNWR.MKE` and `XN3R.MKE` name the `XRF1.MKE` builds
  in the records (neither was ever on the stick): `nw1s` and `nw3s`, S for
  `rfsen`. All free in `osx360boot.2026-12-08-default-after-hw14-hang.md5`.

  | Profile | Archive | ELF | XenonEthernet |
  | --- | --- | --- | --- |
  | `nw1s` (was `nw1r`) | `XN1S.MKE` `3f8a5e364c9f50b54acb10bed926378d` | `NW1S.ELF` `8df8ebde2920604fa4201c1cba22363f` | 0.0.6d7 (`9ac095c2…`, plist `fc1cd7ca…`), as in `XNWR.MKE` |
  | `nw3s` (was `nw3r`) | `XN3S.MKE` `04b72f1474f9361216b33acc4255e086` | `NW3S.ELF` `b787d7163c1c2805bc8617a47fc8f796` | 0.0.6d8 (`ae7ac066…`, plist `f60df04a…`), as in `XN3R.MKE` |
  | `nw5c` | `XN5C.MKE` `95dce713d4067b5d61033f422139948f` | `NW5C.ELF` `25c02241…` (`firmware`'s) | 0.0.6d9 (`c150f94e…`) |

- **Composed** with `repack_kext.py` on `XRSN.MKE` `92025222…` (the copy in
  `gpu-work/mkext-compare/`, sum checked), the kexts taken unchanged from
  the old archives. The ELFs are `RFSEN.ELF` `19ec648b…` with the archive
  name changed (`xbox360-profile-elf.py`, 3 bytes each). `mkext-diff.py
  XRSN.MKE NEW OLD`: 7 kexts identical, XenonEthernet identical to the old
  archive's; `nw1s` 492 imports (+2, the timer event source and
  `kOSBooleanTrue`), `nw3s` 489 (+2, −3 filter methods). Every added import
  is in `XRSN.MKE`'s union. Copies: G5 `~/osx360-build/network/nw1s/` and
  `nw3s/`.
- **Tiger's checks** (`XenonEthernet/tools/tiger-check.sh`), under my claim
  07:59 to 08:00 on the `rfsen` cache boot of 06:55:54, one processor,
  XenosGPU b22 loaded by hand (`gpu`'s). For each of `XN5C.MKE`, `XN1S.MKE`
  and `XN3S.MKE`:
  - `mkextunpack` of the archive and of the stick's `XRSN.MKE` (only
    read): 8 kexts each; the 7 others identical with `diff -r`.
  - `kextload -n -t -z`: "appears to be valid".
  - `kextload -n -z -s` at this boot's addresses (IONetworkingFamily
    `0x1e2ed000`, IOPCIFamily `0x19270000`, XenonEthernet `0x1e316000`):
    exit 0, no output, 9 symbol files.

  `nw5c`'s new import, `IONetworkInterface::getParameter`, links against
  the running IONetworkingFamily. Nothing was loaded: `kextstat` had 50 lines
  before and after, with XenonEthernet 0.0.6d1 as booted. Files are on the
  Xbox in `~/osx360-network/nw5c/`, `nw1s/` and `nw3s/`.
- **A 20 ms ping at rest, 15 s:** 750 of 750 answered, longest 5 ms, no
  deaf window. This is a sample with b22 loaded, not the base.
- `nw1-test.sh` now names `nw1s` and takes `rfsen` as P0's base (the same
  screen copy as `rfsh1`; the longest reply at rest at most 30 ms, as
  before). The criteria of `nw1r` hold for `nw1s` unchanged.

## 2026-12-11 13:11: `nw5c` (queue 41): C1 to C6 PASS

On the owner's "Yes, run the sheet" of 12:32 (the lead's sheet, `nw5c` "if
time allows"). The lead staged and started: boot 13:09:02 by the owner's
eject, cache boot (`vm_page_bootstrap` 64673 free pages), one processor,
XenonEthernet 0.0.6d9 from `XN5C.MKE` `95dce713…` (`network/nw5-counters`
`5d3f931`), nothing loaded by hand; the stick's menu back to `default=rfsen`
before my run. `nw5-test.sh` from `5d3f931` under my quiet claim, 13:11:24 to
13:11:47 (released 13:12:03).

| | Measured | Pass |
| --- | --- | --- |
| C1 | 0.0.6d9; 0 "No interface statistics buffer" lines; WindowServer, Finder, Dock 1 each; up 2 min | PASS |
| C2 | first look: Ipkts 10,124, Opkts 8,215, Ierrs 0, Oerrs 0 (Ibytes 9,256,442, Obytes 9,136,348) | PASS |
| C3 | 10 MiB in: Ipkts +7,790 (7,183 to 10,000), Opkts +1,728 (1,000 to 10,000), 1,419 bytes per frame, MD5 equal | PASS |
| C4 | 10 MiB out: Opkts +7,851, Ipkts +3,614, 1,409 bytes per frame, MD5 equal | PASS |
| C5 | Ierrs 0 (0 drop lines this boot), Oerrs 0 | PASS |
| C6 | `xbox-health.sh --no-gpu-suite`: HEALTH PASS | PASS |

Recorded, not judged: TCP's own counts beside the copies. C4: TCP sent 7,848
against en3's 7,851 out, received 3,599 against 3,614 in (en3 slightly above,
as it also carries ARP and other frames). C3: TCP sent 1,896 and received
7,952, each about 165 above en3's 1,728 and 7,790. The surplus is the same in
both directions, which fits local TCP traffic over `lo0` 2 minutes after the
boot. That is not shown: `lo0` was not read. Tiger stretches its
acknowledgements: 1,728 for 7,790 frames in.

**Merge branch** `network/main-counters` (`e49c174`): `5d3f931` with
`origin/main` `575751c` merged in (a merge commit). XenonEthernet/ and
common/ are byte-identical to `5d3f931`. The only change in the build inputs
is `include/XenosSurfaceQuery.h` (new, not included by XenonEthernet). A clean
G5 build of the merged tree (`~/osx360-build/network/main-counters/`,
`KEXT_VERSION=0.0.6d9`): 0 warnings, executable `c150f94e…` and plist
`8d01c978…`, the tested binary byte for byte. It does not change the default
boot: `XRSN.MKE` keeps 0.0.6d1 until a new default is composed.

## 2026-12-13 22:09 to 22:20: why XenonEthernet does not load on Leopard (`lap1`; host only)

The lead's task after Leopard reached the desktop on `lap1` (`LAP1.ELF` with
`XLAP.MKE`). The owner, desk note 22:02:13: "We should identify why the
network driver can't be loaded. This should be a high priority." Host lane
only: the G5 (10.5.8, my folder `~/osx360-build/network/leo/`, no `sudo`)
and the lead's Leopard archive `leo-20261213-220619`. Nothing on the Xbox or
the stick.

**Step 1: the driver against 10.5.8** [shown on the G5; its `/mach_kernel`
`ba94e897…` is the Leopard disk's, by the lead's check of 12-12].
- `XLAP.MKE` `2d0e31bd…` has 8 kexts and no IONetworkingFamily. XenonEthernet
  in it is 0.0.6d1, executable `7b58cbf1…`, the default's.
- The bundle's libraries, IONetworkingFamily, IOPCIFamily, `kernel.iokit` and
  `kernel.libkern`, all at 1.1, are accepted by 10.5.8's 1.6.1, 2.6, 7.9.9
  and 7.9.9 (each compatible from 1.0.0b1).
- 490 imports: 484 found by name (351 kernel, 132 IONetworkingFamily, 1
  IOPCIFamily). The 6 others are vtable slots the linker fills: the
  `_RESERVED` pads IOService 3 and 4, IORegistryEntry 5, IOEthernetController
  0 and 1, and `IONetworkController::setAggressiveness`.
- `kextload -n -t`: "appears to be loadable". The real no-load link (`-a` for
  the G5's 76 loaded kexts, `-s`): exit 0, no undefined names. Apple's symbol
  files were deleted.
- kextload warns that the executable's MODULE_VERSION (0.0.5) differs from
  CFBundleVersion (0.0.6d1). That is harmless at boot: the kernel's loader
  writes the plist's version over it (xnu-1228.15.4 `libsa/load.c` l. 1331)
  [read].

**Step 2: what the Leopard boot shows.**

[shown]
- No XenonEthernet and no XenonAudio in `kextstat`.
- IONetworkingFamily 1.6.1 is loaded, but late: index 56, 0 references,
  after the boot-time chain (XenonPlatform 17 to IOUSBHIDDriver 49). It comes
  with kextd's loads (OSvKernDSPLib 51, IOAudioFamily 52, AudioIPCDriver 53,
  DiskImages, autofs, msdosfs).
- None of our kexts is on Leopard's disk.
- `pci1414,580a@7` is "registered, matched" with no child.
- `ifconfig -a`: only `lo0`, `gif0` and `stf0`; no `en` interface.
- The disk's `Extensions.mkext` is 10,760,442 bytes, the same size as the
  G5's 10.5.8 one, which holds 168 kexts and no IONetworkingFamily
  (`OSBundleRequired` Network-Root).
- On Tiger, IONetworkingFamily loads before the root and right before
  XenonEthernet: index 35 against 36, between AppleUSBOHCI 32 and
  AppleUSBEHCI 39 (`kextstat` of 2026-12-10, D24a).

[read, BootX-81 `drivers.c` and xnu-1228.15.4]
- BootX loads the boot archive whole when its time is right. Otherwise it
  loads only kexts whose `IONameMatch` meets a device-tree node, plus their
  libraries.
- Before the jettison the kernel links only from that start set. After it,
  loads go to kextd, which knows only the disk's kexts.
- A failed dependency prints "can't find extension …" (`libsa/kext.cpp`
  l. 637). `kmod_load_request` then reports success, because it compares a
  bool with `kIOReturnSuccess`, so IOKit prints `Couldn't alloc class`
  (`IOService.cpp` l. 2528). "IOCatalogue: … cannot be loaded" is never
  printed.
- `IOCatalogue::reset()` only prints "Resetting IOCatalogue.".

**The cause** [inferred from the above]: our archive brings XenonEthernet but
not its family, and Leopard's start set has no IONetworkingFamily. So the
load before the root fails. IONetworkingFamily arrives later from kextd, but
nothing loads XenonEthernet then. The same pattern stops XenonAudio, with
IOAudioFamily (`audio`'s area). Why Tiger's start set has IONetworkingFamily
is not known; it does not change the fix.

**The failure lines are lost.** This boot's part of `system.log` starts
mid-line, and `dmesg` holds only `XenonPE::handleFramebufferTimer` lines
(68 of them in `system.log`). That line fills the message buffer before
`syslogd` reads it (a finding for `platform`).

**Proposed to the lead** (nothing built, nothing staged):
1. A hand-load on the running Leopard (`/tmp`, not `/System/Library/Extensions`).
   It needs a queue row, one stick file, and the owner at the console and the
   owner's go. It also tests the open run-time question: whether XenonEthernet
   starts under IOPCIFamily 2.6 and IONetworkingFamily 1.6.1.
2. Durable: a Leopard-only archive, `XLAP.MKE` plus Leopard's IONetworkingFamily
   1.6.1 (an Apple binary, stick and G5 only). Its entry is used only with
   the Leopard disk, so a Tiger start never sees two versions of the family.

## 2026-12-14 15:40 to 16:00: NW-1 prepared again, for the default `l3s` (host only)

The lead's task of 15:41 (the owner: "proceed on the grand plan wherever
possible"). Host lane only: `gpu` held the Xbox, and nothing was put on the
stick.

**Why NW-1 is the next step on `l3s`.** The default now runs three
processors (PIR 0, 2, 4), and NW-1 brings the barriers of the SMP audit's
finding 6 to both rings. NW-2's link events, NW-3 and NW-4 wait behind it.
The counts (NW-2's first part, `nw5c`) are in `main` (0.0.6d9) but not in the
default: `XL3S.MKE` carries 0.0.6d1 `7b58cbf1…`, so `en3` still shows 0
packets. This build has both.

**Build.**
- `main` `85f9a83` merged into `network/nw1-rx-hardening` (`d3c3e41`).
- One conflict, in `handleRxInterrupt`'s hand-over. It is resolved so that a
  frame is counted first (a dropped frame is an input error) and only a real
  packet is passed up, never NULL.
- G5 `~/osx360-build/network/nw1l/`, `KEXT_VERSION=0.0.6d10`, from clean with
  the command of `docs/handoff-gpu.md`: 0 warnings. Executable
  `c65e08e8666dac68c61acfd81c8bbcc8` (76,808 bytes), plist `ffd5a2de…`. A
  second clean build gave both sums again.

**Imports** against `XL3S.MKE`'s 10 kexts (1523 distinct imports): 492
against 490.
- Added, and already in the archive's union: `IOTimerEventSource::timerEventSource`
  and `kOSBooleanTrue` (NW-1's, as in `nw1s`).
- Added, and in no kext of the archive: `IONetworkInterface::getParameter`.
  It is exported by IONetworkingFamily, a kext of Tiger's start set, not by
  the kernel, and `nw5c` booted and passed with the same import outside
  `XRSN.MKE`'s union (`mkext-diff.py XRSN.MKE XN5C.MKE`; 2026-12-11).
- Dropped: `IONetworkController::configureInterface` (the counts override
  it).

**Decision 34, the personality keys.**
- The built plist equals `XL3S.MKE`'s XenonEthernet plist (`9a1324e1…`)
  except for the version in its two places.
- The test plist `71d8988c…` is that plist with the version 0.0.6d10 and the
  two keys `XenonEthernetRxRestart` and `XenonEthernetTestKnobs` true in the
  personality. That is byte for byte `nw1s`'s plist (`fc1cd7ca…`) with its
  version changed.
- Personality keys: the default's five (CFBundleIdentifier, IOClass,
  IOPCIMatch `0x580A1414`, IOProbeScore 1000, IOProviderClass) plus the two
  test keys. Nothing else.

**Archive.**
- `repack_kext.py` on `XL3S.MKE` (`e50f827d…`, the lead's copy) under the
  working name `work-nw1l.mkext`: `cc15503288746cc80575c99384336da3`, 520,256
  bytes.
- `mkext-diff.py`: XenonEthernet differs; the 9 others identical (plist and
  executable).
- The G5's (Leopard's) `mkextunpack`: exit 0; 18 of 20 files identical to
  `XL3S.MKE`'s, the two different ones being XenonEthernet's.
- **Open before staging (needs the Xbox):** Tiger's own checks with
  `tiger-check.sh` on an `l3s` boot (`mkextunpack` against the stick's
  `XL3S.MKE`, `kextload -n -t -z`, and the link at that boot's addresses), and
  the names and the ELF (asked of the lead).

**Script.** `nw1-test.sh` (`a6b617c`) expects 0.0.6d10, takes `l3s` as P0's
base, and gets P7 for the counts.

**What must be measured again on three processors** (nothing of this thread
has been measured there):
- the `nc` throughput (9.45 and 9.63 MiB/s on `rfsh1`, one processor);
- the longest 20 ms ping reply at rest (9 ms) and beside the transfers
  (23 ms);
- SSH's rates;
- `nw5c`'s C1 to C6;
- Tiger's link checks (the old ones used `rfsen`'s addresses).

The audit measured Ethernet 25 to 35 % slower with two processors. So my
prediction for `l3s`, recorded and not judged, is 6 to 9.5 MiB/s each way.

### Criteria for `nw1l` (written before the run, 2026-12-14 16:00)

Part A, on a running `l3s` boot before the restart (the claim, no restart,
about 5 minutes): the base on three processors, recorded, not judged.
- A 20 ms ping at rest, 1500 pings: the longest reply.
- `eth-measure.sh now 64 3`: each way, three runs.
- The 20 ms ping beside the transfers.
- SSH's rates.
- The prediction is 6 to 9.5 MiB/s each way.

Part B, the start of `nw1l`, then `nw1-test.sh` (3 floods of 30 s plus the
small one):

| No. | Criterion |
| --- | --- |
| P0 | 20 ms ping at rest, 750 pings: longest reply at most 30 ms. The refresh line is recorded only, since `l3s` loses the boot's first kernel lines |
| P1a | `kextstat`: XenonEthernet 0.0.6d10. Registry: both keys `Yes`, and the `XenonEth*` counts including `TestStall` and `RxFull`. SSH works. `sysctl hw.availcpu` = 3 (as `desk.sh state` reads it). The "Receiver restart is on" and "Test knobs are on" lines: recorded, not required |
| P1b | 20 s without a command: ping answers within 3 s, an SSH command within 30 s |
| P2 | 64 MiB up and down: both MD5 sums equal. `TestNoBuffer` +40 or more, `TestSetFailed` +20 or more. `RxNoBuffer` and `RxSetFailed` rise at least as much |
| P3 | After each flood: ping within 5 s, SSH within 30 s, `RxRestart` rises exactly as much as `RxHalt`, and a 10 MiB round trip has equal sums. Over all floods `RxFull` +1 or more |
| P4 | Three floods of 1400-byte datagrams at 8500/s for 30 s, and one of minimum-size frames as fast as the host sends: each meets P3 |
| P5 | 60 s after the last flood: mbuf clusters at most start + 32; no `panic.log`; WindowServer, Finder, Dock 1 each; a 10 MiB round trip with equal sums; `RxWatchKick` 1 or more |
| P6 | `xbox-health.sh`: HEALTH PASS (SSH, the desktop, an Ethernet transfer, audio playback) |
| P7a | `en3`'s Ipkts and Opkts each +44,000 or more over P0 to P2. 64 MiB is at least 46,345 frames of 1448 bytes |
| P7b | Ierrs over P0 to P2 rises at least as much as `RxNoBuffer` in P2, and at most `RxNoBuffer` + `RxSetFailed` + 20 |
| P7c | Oerrs +0 over the whole run |

Risk:
- The floods can stop the link if the kick does not work. Then the owner
  power-cycles the console; the stick's default is `l3s` again right after
  staging.
- No race in the driver is known with three processors: the TX ring is taken
  through `IOGatedOutputQueue` on the work loop, and the counts are changed
  only there.
- A panic leaves nothing behind. So `nw1-test.sh` writes a state line with
  sync before each step, and `eth-trace.sh` writes the counts every second.

The run needs the owner's own words: this is another entry with three
processors (CLAUDE.md, rule 12), a restart, and the owner at the console.

### 15:42 to 15:55: names, ELF, decision 34, row 127

- The lead reserved `XN1L.MKE`, `NW1L.ELF`, entry `nw1l` and
  `kboot.conf.before-nw1l.bak` at 15:42. `work-nw1l.mkext` is renamed
  `XN1L.MKE` (`cc155032…`) on the host and the G5.
- The G5's `mkextunpack` lists both archives in `~/osx360-build/network/nw1l/lists.txt`:
  18 of 20 files identical, the other two are XenonEthernet's.
- `NW1L.ELF` `23018fdb7e63fc7e198257932e1f1574` (SHA-256 `8c3ebf40…`) is
  `L3S.ELF` `1398ec6b…` through `xbox360-profile-elf.py`. Three bytes changed,
  at 0x42A1E to 0x42A20: `XL3S.MKE` becomes `XN1L.MKE`.
- **Decision 34.** The personality keys of the default (`9a1324e1`), d7's
  `nw1s` (`fc1cd7ca`), d9's tested `nw5c` (`8d01c978`) and `XN1L.MKE`
  (`71d8988c`) are the same five. `XN1L.MKE` adds the two test keys, and only
  this entry has them.
  - The new plist is `nw5c`'s with the version and the two keys, and `nw1s`'s
    with the version. The top-level keys, libraries and OSBundleRequired are
    the same in all four.
- **The counts alone for the default** (the lead's question):
  - `XL3S.MKE` with only XenonEthernet replaced by `nw5c`'s tested 0.0.6d9
    (`c150f94e…` / `8d01c978…`). Composed under the working name
    `work-cnt3.mkext` `ee5ac3209174b02125a7af2449e2b2a9` (517,376 bytes);
    18 of 20 files identical.
  - Not named, no ELF.
  - `nw5-test.sh` now counts this boot's lines from `kern.boottime`, as the
    default loses the `vm_page_bootstrap` line. Tested on the host with a fake
    `sysctl`, `date` and log: 2 of 4 drop lines counted, as wanted.
- Row 127 is written as PROPOSED. It says what the owner does and what a
  stopped link looks like, and covers the counts-only option separately.
  Row 28 is marked replaced.

## 2026-12-14 20:21 to 20:30: tonight's slot, row 127's sitting, the wireless module (host only)

The lead's task of 20:21 passed on the owner's words of 20:21:37 (noted in
`coordination/xbox/log.md`): "when possible between the graphics run we can do
sound and Ethernet as well. Regarding ethernet, what about the wireless
module." `main` `7013d3e` is merged into this branch (`168f601`). No contact
with the Xbox.

- **Dry run of part A** (`l3s-base.sh`, 20:25:49, behind a fake `ssh`,
  `ping`, `nc` and desk in the scratchpad, logs in the scratchpad): exit 0,
  fails 0, 14 s. Every call went to the fakes (`127.0.0.9`); the only
  command the fake did not know is `eth-measure.sh`'s interrupt-counter read
  from `/dev/kmem` (read only; "rates=unavailable"). A first try stopped
  because a fake `ping` written in bash cannot catch the INT the script sends
  (a background job of a script ignores INT); the real `ping` sets its own
  handler, as `rfsh1-net.sh` and `nw1-test.sh` showed on the Xbox.
- **Xbox time, from earlier runs:** Tiger's checks took one minute for three
  archives on 2026-12-09 (07:59 to 08:00); `eth-measure.sh now 64 3` took
  1 min 46 s at about 9.5 MiB/s on one processor. With the copy, the stick's
  mount check, A0, A1's 30 s and slower transfers: about 8 minutes, 10 asked.
  Neither script restarts the GUI or calls `xbox-gui.sh`; the only kill on
  the Xbox is `killall nc`. Part A writes two small files in `/tmp`; Tiger's
  checks unpack about 1 MiB into `~/osx360-network/nw1l/chk`.
- **The wireless module, a fact from the lead's Leopard record**
  (`session-baseline/2026-12-13-lap1-leopard/.../10-ioreg-class-IOUSBInterface.txt`,
  22:06 on 2026-12-13): Leopard's IOUSBCompositeDriver set configuration 1
  of `045e:0765`, so its interface shows: one interface, "Wireless LAN
  Interface", class, subclass and protocol 255 (vendor specific), 6
  endpoints, no driver on it. Tiger set no configuration (12-06), so this is
  new. Endpoint types and sizes are not in the registry.
- Read again (public source, `torvalds/linux` master,
  `drivers/net/wireless/marvell/mwifiex/usb.h` and `usb.c`): `mwifiex` looks
  for up to five endpoint roles on its USB chips (command and event in and
  out, data in, data out on two channels) and first downloads firmware
  (`USB8XXX_FW_DNLD`). Six endpoints are close to that; this is no proof that
  the module speaks the same protocol.
- Beyond NW-6 by looks (2026-12-06) nothing was done on the wireless module.

## 2026-12-14 20:40: Tiger's checks of `XN1L.MKE` pass; part A, the base on three processors

The lead's slot of 20:37, after `audio` and `altivec` (row 142, released
20:39:50). My waiter looked at the desk every 90 s from 20:37:28 and claimed
at 20:40:28. The boot is `l3s` of 16:57:51 (cache boot, BootXCacheHits
`0xc3`), three processors, 51 kexts, XenonEthernet 0.0.6d1 as booted. The
stick's `XL3S.MKE` is `e50f827d…`. The Xbox's clock was 32 s behind the PC's.
The lead's disk probe ran alongside: two python processes, 4020 and 4024,
left alone.

- **Tiger's checks** (`tiger-check.sh` `09616b47…`, 20:40:48 to 20:40:53),
  `XN1L.MKE` `cc155032…` against the stick's `XL3S.MKE` (only read):
  - `mkextunpack`: 10 kexts each; the 9 others identical with `diff -r`,
    XenonEthernet differs (0.0.6d10, executable `c65e08e8…`).
  - `kextload -n -t -z`: exit 0, "appears to be valid".
  - `kextload -n -z -s` at this boot's addresses (IONetworkingFamily
    `0x1e318000`, IOPCIFamily `0x19285000`, XenonEthernet `0x1e341000`):
    exit 0, 0 lines naming undefined symbols, 9 symbol files. So
    `IONetworkInterface::getParameter` links against the running
    IONetworkingFamily on `l3s` too.
  - Nothing loaded: 51 kexts before and after, XenonEthernet 0.0.6d1.
  - **TIGER-CHECK ok.** Files on the Xbox in `~/osx360-network/nw1l/`.
- **Part A** (`l3s-base.sh` `a614eecf…` from a frozen copy, 20:41:00 to
  20:43:17; recorded, not judged; the lead's disk probe ran alongside):
  - A0: XenonEthernet 0.0.6d1, three processors, both Xenos kexts loaded,
    WindowServer, Finder and Dock 1 each, no screen saver.
  - A1, 20 ms ping at rest: 1500 of 1500 answered, no deaf window, longest
    reply 0 ms.
  - A2, `eth-measure.sh now 64 3`: `nc` **11.20 up and 11.21 down MiB/s**, the
    three runs alike (22 s each). That is the limit of TCP on 100 Mbit/s
    (about 11.2), as on 2026-11-25. It is above the prediction (6 to 9.5) and
    above `rfsh1`'s one processor (9.45, 9.63). SSH 7.54 up, 7.49 down
    (`rfsh1`: 5.12, 5.22). `top` during `nc`: 70.6 % idle up, 79.6 % down.
    Processor 0 took about 10,840 external interrupts a second, processor 1
    4 to 6.
  - A3, the 20 ms ping beside the transfers: 4841 of 4841, no deaf window,
    longest reply 6 ms.
  - A4: SSH works after the transfers. Fails 0.
  - Released 20:43:31. Nothing loaded; no `nc`; no test files in `/tmp`; the
    lead's python processes untouched; `~/osx360-network/nw1l/` holds the
    archive, `tiger-check.sh` and `chk/` (3.8 MB).
  - The prediction was wrong on the low side: the one-processor numbers it
    came from were not at the wire's limit, and three processors are. Why
    one processor was slower on `rfsh1` is not known (the screen copy then is
    a guess).
- The owner's "Yes, do ethernet" (20:38:16, the desk's log) is for row 127's
  sitting tonight, right after these checks; the lead runs the sheet.
- **Dry run of part B** (`nw1-test.sh` `55db07fe…` from a frozen copy, with
  `1 3`: one large and one small flood of 3 s; 20:43:05 to 20:45:05, on the
  host only): behind a fake `ssh` with rising counters and a remote file,
  and a fake `ping` and `nc`. Exit 0, failures 0, every step from the
  pre-checks to P7c reached, no command the fakes did not know, every call
  to `127.0.0.9`. `nw1-test.sh` has no desk guard of its own: it runs only
  under a `network` claim checked by hand (the lead's sheet).

## 2026-12-14 20:56 to 21:03: row 127 part B on `nw1l`: all PASS except P5 (mbuf clusters)

The sitting: the owner's "Yes, do ethernet" (20:38:16). The lead staged
`nw1l`, the owner's eject started it at 20:47:44 (cache boot, BootXCacheHits
`0xc3`, three processors), the lead put `default=l3s` back at 20:55:59 and
released at 20:56. The lead's go came about 20:56; my claim 20:56:22. The
lead's disk probe did not run on this boot; the Xbox ran about 8 minutes
untouched before the test (no ping record of the start: the lead's wait
pinged a name that did not resolve). `nw1-test.sh` `55db07fe…` from a frozen
copy, defaults (three large floods and one small, 30 s each), 20:56:34 to
21:02:18; then `xbox-health.sh --no-gpu-suite`.

| Criterion | Result | |
| --- | --- | --- |
| P0 | 20 ms ping at rest: 749 of 750, longest reply 0 ms (at most 30); no refresh line (l3s loses it) | PASS |
| P1a | 0.0.6d10, both keys Yes, `hw.availcpu` 3, SSH | PASS |
| P1b | after 20 s quiet: ping and SSH at once (RxWatchKick +0: the 20 ms ping beside brings a frame every second) | PASS |
| P2 | 64 MiB up in 8.8 s, down in 6.3 s, MD5 equal; injected no-mbuf 70, failed sets 55; RxNoBuffer +70, RxSetFailed +55 | PASS |
| P3/P4 | three large floods (254,990 to 254,996 datagrams of 1400 bytes in 30 s) and one small (4,464,000 of 18 bytes): after each, ping back in 0.0 s, SSH in 2.7, 2.7, 3.8 and 2.7 s, 10 MiB equal; RxFull +45, +45, +45, +7066 (7201 in all); RxHalt +0 = RxRestart +0. Ping loss during the floods 10.3 %, 10.8 %, 10.3 %, 56.1 % | PASS |
| P5 | mbuf clusters 538 after 60 s idle, start 350 (at most 382 wanted); no `panic.log`; WindowServer, Finder, Dock 1 each; 10 MiB equal; RxWatchKick 153 in all | **FAIL** (clusters) |
| P6 | HEALTH PASS 21:02:52 (crash logs 20, as before; 8 MiB round trip; `say` returned 0) | PASS |
| P7 | Ipkts +75,540, Opkts +76,569 over P0 to P2 (at least 44,000); Ierrs +133 (70 to 145); Oerrs +0 over the run | PASS |

- The 20 ms ping during the whole run: 13,867 of 15,354 answered, longest
  reply 104 ms; its losses are the floods' (by design).
- **The clusters, from the trace** (`trace-1214-2056.log`, one sync'd sample
  a second, 270 samples): 350 in use of 724 at the start. Three steps, each
  at the start of a new kind of traffic, each as the pool grew:
  - P2's start (20:57:26): 350 → 373, pool 724 → 906;
  - flood 1's start (20:58:14): 373 → 466, pool → 1618;
  - the small flood's first 8 s (21:00:21 to 21:00:32): 466 → 538.
- After each step the count stays flat (short peaks of up to 668 fall back
  within a second). From 21:00:32 to 21:03:46 it stayed at 538 while the driver
  handled 5,000 more full rings, about 1,000 more injected drops and failed
  sets, and the health check's 8 MiB. `netstat -an`: no socket queue holds
  data (SSH's 40 bytes only). `netstat -m`: 262 mbufs in use, 258 of them
  data.
- So the count does not grow per event. A bounded hold somewhere (the
  driver or IONetworkingFamily) or a kernel cache cannot be told apart from
  these records. **Not yet known.** The criterion was written before the run
  and stands: P5 FAIL.
- Left at the release (21:03:51): the Xbox on `nw1l` for the lead's shutdown,
  nothing loaded by hand, the trace ended and copied to the PC, no `nc`, no
  test files in `/tmp`.
- **What NW-1 is for holds:** on 2026-12-06 one full ring stopped the
  receiver until a restart (`nw1t`). Here 7201 full rings were each kicked
  and the link always came back within seconds.

### 21:05 to 21:09: two more small floods on the same boot (the lead's yes)

The lead's yes came after part B's result. Its reason: the run is inside the
owner's "Yes, do ethernet", getting this boot again costs two eject presses,
and the runs tell a leak per flood from a bounded hold. Script
`XenonEthernet/tools/nw1-xflood.sh` (`e742ad6e`): P4's generator, unchanged.
It was dry-run behind the fakes at 21:05:31 (exit 0, failures 0). It ran from a
frozen copy under my claim from 21:05:53 to 21:09:37. The trace sampled every
second.

| | mbuf clusters in use / pool | RxFull | RxNoBuffer | RxSetFailed |
| --- | --- | --- | --- | --- |
| before (21:06:03) | 538 / 1618 | 7201 | 2708 | 802 |
| after flood 1 and 60 s idle (21:07:41) | 542 / 1618 | 14187 | 4590 | 812 |
| after flood 2 and 60 s idle (21:09:19) | 542 / 1618 | 21185 | 6470 | 826 |

- Each flood: about 4,466,000 datagrams of 18 bytes in 30 s. Ping came back
  after 1.5 s and SSH after 2.2 s both times. RxHalt 0 = RxRestart 0.
- At the end: the 10 MiB check ok, ping, SSH; failures 0. The trace shows a
  +4 step in flood 1's first seconds, then flat.
- **Reading:** no leak per flood or per event. 14,000 full rings and 3,760
  drops added 4 clusters, and the second flood added none. The count is a bounded
  hold that reached its ceiling, about 190 above the boot's 350, once each kind
  of traffic had run. It came as the pool grew from 724 to 1618. Where the
  clusters sit (the driver, IONetworkingFamily's queues, or the kernel's
  pool) is not known.
- P5 stays FAIL as written: start + 32 assumed a pool that does not grow.
  A criterion measured from a second, identical flood would separate the two.
  That bound was written before the run without knowing that the cluster
  pool grows under a flood; a new P5 belongs to a new run, written before it
  with its reason (the lead, in a message after 21:11:22; row 127 says so).
- Left at the release: nothing loaded by hand, no `nc`, no test files, the
  trace ended and copied; the Xbox on `nw1l` for the lead's shutdown.

### 21:14 to 21:17: the control for P5 on the default, prepared (row 146, host only)

The lead's task after the sitting: the same count on the default's own
XenonEthernet 0.0.6d1, around traffic it can take, without a flood or a
restart. Part A (20:41) recorded no `netstat -m`, so none of it is measured
yet.

- `XenonEthernet/tools/l3s-clusters.sh`: two identical rounds of a 20 ms
  ping (1500), `nc` 64 MiB up, `nc` 64 MiB down and an SSH copy of 16 MiB
  each way. It takes `netstat -m` (clusters in use / pool, mbufs in use) at
  the start, after each kind and after 60 s idle. The Xbox's trace samples
  it every second. About 4 minutes; nothing loaded.
- Dry run behind fakes (21:16:41, 71 s): exit 0, failures 0, no command the
  fakes did not know. Its guards: without my claim it stops with exit 3
  before any contact; on any driver but 0.0.6d1 it stops with exit 1.
- **Reading, written before the run:**
  - (a) The default rises by 15 or more at the first `nc` transfers and
    keeps it (round 2 and the 60 s idle within 5 of round 1's end): the
    transfer step is the kernel's or IONetworkingFamily's, not 0.0.6d10's.
  - (b) It ends within its start + 5 after 60 s idle: `nw1l`'s transfer step
    (350 to 373) was 0.0.6d10's (its injections or the hold knob).
  - Anything else is recorded as it is.
- Limit: the flood steps (+93, +72) cannot be repeated on 0.0.6d1, because a
  full ring stops its receiver. This control decides only the transfer step.
- Row 146 is PROPOSED; the lead names a slot between `gpu`'s rows.

### 21:18 to 21:22: row 146, the control on the default's 0.0.6d1

The lead's slot ("YOUR SLOT IS NOW", free at 21:18:00). My claim was
21:18:14 on the default `l3s`, boot 21:11:22 (cache boot, three processors,
XenonEthernet 0.0.6d1 as booted, 51 kexts). The lead's stall watch ran
alongside: two python processes, 1204 and 1206, left alone.
`l3s-clusters.sh` `4a46f006` ran from a frozen copy, 21:18:26 to 21:21:43.
Released 21:22:02.

| Point | Clusters in use / pool | Mbufs in use |
| --- | --- | --- |
| start (21:18:34) | 373 / 906 | 261 |
| round 1: after the 20 ms ping (1500 of 1500, longest 8.4 ms) | 373 / 906 | 261 |
| round 1: after `nc` 64 MiB up (all bytes) | 373 / 906 | 261 |
| round 1: after `nc` 64 MiB down (all bytes) | 373 / 906 | 261 |
| round 1: after the SSH copy, 16 MiB each way | 373 / 906 | 261 |
| round 2: the same four | 373 / 906 each | 261 each |
| after 60 s idle (21:21:39) | 373 / 906 | 261 |

- The trace (164 samples) shows 373 to 378 during the transfers, with one
  peak of 402 at 21:19:31, and 373 between them. Failures 0.
- **The reading, by the rules written before the run.** (b) holds by its
  letter: the count ends within its start + 5. Its premise does not hold:
  the default never rose, because it was already at 373/906 when the run
  began.
  - That is the same plateau `nw1l` reached after P2's first transfers. Its
    start (350/724) was taken on a boot 9 minutes old, after the lead's
    checks.
  - So this run does not decide the transfer step as planned. It is
    recorded as it is.
  - What it does show: the default's 0.0.6d1 holds 373/906 after a boot's
    ordinary traffic and does not move with two more rounds. This suggests
    (not shown) that the first step (350/724 to 373/906, with the pool's
    growth) is the kernel's and not 0.0.6d10's.
  - The flood steps (+93, +72) remain open.

## 2026-12-27 18:48 to 18:58: P5, the receive paths read on the host (the burst)

Branch `network/nw1-rx-hardening` with `main` `38a5f09` merged (`2068d2f`;
nothing in `XenonEthernet/src` changed). Read: 0.0.6d10's
`XenonEthernet_TransmitReceive.cpp` and `XenonEthernet_HW.cpp`.

- **The ring owns a fixed 256 clusters.** `initTransmitReceiveBuffers`
  allocates one packet of `kXenonEthernetMaxPacketLength` (1524 bytes, one
  2 KiB cluster) for each of `kXenonEthernetRxDescCount` = 256 descriptors,
  once. They are part of the boot's 350.
- **Every path of `handleRxInterrupt` leaves one buffer per descriptor:**
  - Replaced: the old buffer goes up, the new one into the ring.
  - Copied (small frames): the copy goes up, and the ring keeps its buffer.
  - No mbuf (real or injected): the frame is dropped, and the ring keeps
    its buffer.
  - Failed set after a replace: the new buffer is freed (`freePacket`), and
    the old one stays in the ring. After a copy, the copy goes up and the
    ring is unchanged.
  - The hold knob only waits (`IODelay`).
  - Every handling ends in `flushInputQueue`, so the interface queue keeps
    nothing between handlings.
- **`kickReceiver`** (full ring, RxHalt, the watchdog) allocates and frees
  nothing.
- **The transmit ring** (256) frees each sent packet on completion in
  `handleTxInterrupt`. It holds only the packets in flight.
- **So, as far as this reading goes:** 0.0.6d10 keeps no clusters beyond its
  rings. No path explains a fixed +188 that stays after 60 s idle. With row
  146 (the default at 373/906 after ordinary traffic), the hold is most
  likely outside the driver: the kernel's cluster accounting or
  IONetworkingFamily. This is an inference; not shown.

## Next step

**Next (host only, for a fresh `network` session: this one is at its context limit):** the driver part of
the hand-over is done (section 2026-12-27 18:48: no path in 0.0.6d10 keeps clusters beyond its rings). Then
read, public source only:
1. xnu-792's `uipc_mbuf.c`: what "mbuf clusters in use" counts, and whether clusters stay counted in use
   after the pool grows.
2. Tiger's IONetworkingFamily: `replaceOrCopyPacket` and the interface input queue, for any cache.

The new P5 for the next run stays as proposed below.

0. Leopard: `XenonEthernet/tools/leo-kext-try.sh` (`329f54a`) is the
   hand-load try, given to the lead at 22:27 with both bundles from `XLAP.MKE`.
   Its pass criteria are in its head. Install is only after a pass and on the
   owner's y. It has not run on a Mac; a fake run on the host with stub
   commands passed every path. The owner decides whether it runs.
   - An install alone probably does not load the driver at the next start: the
     archive's copy is tried before the root, and the installed copy's
     personality is a duplicate (xnu-1228.15.4 `IOCatalogue::addDrivers`).
   - Proposed instead: a Leopard archive without our XenonEthernet and
     XenonAudio, so kextd loads the installed ones; or the archive with
     Leopard's IONetworkingFamily.
   - The first try ran at 22:32 on the owner's hands (row 97): E1, E2 and E7
     PASS, E3 FAIL. The module was loaded, but no instance came and no line was
     logged. Likely cause [inferred]: the personality was an exact duplicate of
     the archive's, so `addDrivers` started no matching.
   - `leo-kext-try2.sh` (`34fb202`, folder `2026-12-13-leo-net-try2`) unloads
     the instance-less driver and loads it with `IOKitDebug` 535, so IOKit logs
     each step. It changes nothing lasting and has no install. It went to the
     lead at 22:45; the owner decides.
   - Run 2 ran 22:47:27 to 22:48:32 (the owner's "Second Leopard round").
     U1 PASS (nothing loaded before), E1 to E3 PASS: one XenonEthernet, one
     IOEthernetInterface, `en3`. E4 FAIL: the interface was not up, because no
     Leopard service switches it on; my criteria asked too early. E7 PASS.
   - IOKit logged "Matching service count = 1", the probe, and "match category
     exists, skipping …start". So the boot archive's personality started the
     instance, and the debug one was skipped.
   - Since nothing was unloaded, the non-duplicate personality alone made IOKit
     match the device. Cause (a) is shown by the contrast with run 1.
   - The lead's `leo-net-up.sh` (DHCP, then UP and the link) is reviewed; I
     added `ifconfig up` as a fallback.
   - Proposed for every Leopard start (A): an archive without our two drivers,
     plus installed copies and a saved service.
   - (A) composed at 22:56 on the lead's yes: `XLNA.MKE` `f5272971…`
     (293,280 bytes) is `XLAP.MKE` without XenonEthernet and XenonAudio, made
     by `mkext_remove.py` (`788d5fa`). Leopard's `mkextunpack` on the G5 gives
     exit 0 and 6 kexts, with 12 of 12 files identical to XLAP's.
   - The archive is kept in G5 `~/osx360-build/network/leo/xlna-out/`, with
     `MD5SUMS` one folder up.
   - The au11 XenonAudio to be installed (`5b64665b…`) passes Leopard's
     checks: loadable, link exit 0.
   - Entry `lna1` and its names were reserved by the lead at 22:55. Queue row
     100 was written at 22:58; the lead combines it with `platform`'s rows
     98/99. Nothing is staged.
   - Run 3 (the lead's `leo-net-up.sh`, the owner's hands, 22:57:17 to
     22:58:03, Leopard 10.5.8 on `lap1`): all five checks passed.
     - E3 PASS: 1 instance, `en3`.
     - E4 PASS: up and active after 0 s. `ipconfig set` alone raised UP, so
       the `ifconfig up` fallback was not used.
     - E5 PASS: an address by DHCP; the script's counter said 1 s.
     - E6 PASS: the router answered 3 of 3.
     - E7 PASS.
     - The progress file shows 36 s between "E4 checked" and the ping. The
       counter counts loop rounds, not time, so `ipconfig` probably waited
       [inferred].
     - From the PC: SSH login and sudo work; `en3` is at 100baseTX
       full-duplex; ping 3 of 3.
   - **Row 97 is a PASS in three runs.** Run 1 loaded the driver with no
     instance, run 2 attached it, run 3 brought the network up.
   - Installed by the lead at 23:04 over SSH, on the owner's order of
     23:03:01: XenonEthernet in Leopard's `/System/Library/Extensions`,
     root:wheel, 755/644.
     - The exec is `7b58cbf1…`. The plist `abd0e691…` is XLAP's plus the
       personality key `XenonInstalledCopy`.
     - The no-load test said "appears to be loadable", and kextd re-read the
       folder at 23:04:31.
     - My variant (`OSX360InstalledCopy`, `1fc9f02a…`) stays only as a record
       in `session-baseline/2026-12-13-leo-net-install/`.
   - The installed XenonAudio is au11's, with IOProbeScore 2000 and a marker
     key, so the archive's old personality cannot win (the lead's report).
   - For the next Leopard start on `lap1`, the lead asked about an installed
     copy with one extra personality key. I answered yes: key
     `OSX360InstalledCopy` = "Leopard disk", plist `1fc9f02a…`, exec
     `7b58cbf1…`.
   - Not for XenonAudio: the archive's old personality could win the start.
   - Next: read that start's record. Row 100 (`lna1`) stays the clean way.
   `nw5c` passed (queue 41), and `network/main-counters` is in `main`
   (0.0.6d9). The default `l3s` still carries 0.0.6d1.
   - Leopard is parked by the owner (10:07 on 2026-12-14), and row 100 is
     marked so.
1. NW-1 on the default `l3s` (2026-12-14), which replaces `nw1s` (row 28):
   - 0.0.6d10 `c65e08e8…` = NW-1 plus main's counts.
   - Composed from `XL3S.MKE` as `work-nw1l.mkext` `cc155032…`, with the
     criteria above.
   - Names reserved 15:42. `XN1L.MKE` `cc155032…` and `NW1L.ELF`
     `23018fdb…` are in G5 `~/osx360-build/network/nw1l/`, and row 127 is
     PROPOSED.
   - The lead said yes (before 15:51) to Tiger's checks and part A in one claim,
     once `gpu` frees the Xbox (about 17:00; the lead sends word). Part A is
     `XenonEthernet/tools/l3s-base.sh`: recorded only, `eth-measure.sh now`
     (never `cycle`). Its guard was tested with a fake `ssh` and no desk: it
     stopped before any contact with the Xbox.
     - The plan: claim; copy `XN1L.MKE` and `tiger-check.sh` to
       `~/osx360-network/nw1l/`; check that the stick is mounted; run
       `tiger-check.sh` against the stick's `XL3S.MKE` (only read); run
       `l3s-base.sh`; release; send the lead one message with the numbers.
   - The counts-alone archive stays unnamed until the owner has heard both
     options (the lead).
   - **16:35: the slot is off.** The Xbox stopped answering SSH at about
     16:27 during `gpu`'s Chess run: ping answered, TCP port 22 connected, but
     no banner came (the lead). No contact from this thread until the lead
     says so.
     - My answer to the lead, from records only: not a driver stop. Ping and a
       SYN-ACK need the driver in both directions, and a stopped ring
       answered neither on 12-06 (no ARP answer).
     - The shape matches the lead's six-processor hangs of 2026-12-07
       (banner timeout while pings were answered).
   - 20:21: the lead asks again for Tiger's checks and part A tonight between
     `gpu`'s rows, without a restart. Part A's dry run passed at 20:25; about
     10 minutes of Xbox time asked. The lead names the slot.
   - **Ran tonight** (sections 20:40 and 20:56): Tiger's checks ok, part A
     11.2 MiB/s each way, part B every criterion PASS except P5 (mbuf
     clusters 538 against at most 382; three steps, then flat).
   - The extra floods (21:05 to 21:09, the same boot): 538, then 542, then
     542. A bounded hold, no leak per flood.
   - Row 146, the control on the default's 0.0.6d1 (21:18 to 21:22): 373/906
     at the start (the boot was 7 minutes old, with the lead's checks behind
     it) and 373/906 after every step of both rounds and after 60 s idle.
   - **HAND-OVER for a fresh `network` session (host only; the lead starts it):**
     the host-side reading of the receive paths for P5. Branch
     `network/nw1-rx-hardening` (latest commit at the end of this log). The
     driver is 0.0.6d10, executable `c65e08e8…`.
     - **The numbers to explain** (mbuf clusters in use / pool, `netstat -m`):
       - `nw1l` (0.0.6d10, test keys on, boot 20:47:44): 350/724 at the start;
         373/906 at P2's first transfers; 466/1618 at flood 1's start;
         538/1618 in the small flood's first 8 s.
       - Then flat: 538, 542, 542 through two more small floods (14,000 full
         rings, about 3,760 drops). Short peaks up to 668 fell back within a
         second. No socket queue held data.
       - The default (0.0.6d1, boot 21:11:22): 373/906 at the start, the same
         after two rounds of ping, `nc` and SSH traffic and 60 s idle.
       - Records: the sections 20:56 and 21:05 above and row 146's below;
         traces `trace-1214-2056.log`, `trace-xf-1214-2105.log` and
         `trace-cl-1214-2118.log` in the PC's test-log folder (not committed).
     - **What to read** (`XenonEthernet/src/XenonEthernet_TransmitReceive.cpp`):
       - `allocateTxRxBuffers` and `initTransmitReceiveBuffers`: how many
         clusters the ring owns (`_rxPackets`, `allocatePacket` at line 85).
       - `handleRxInterrupt` (from line 249):
         - the hold knob (line 259);
         - the test knobs' no-mbuf and failed-set paths (line 281);
         - `replaceOrCopyPacket` (line 296) and the `freePacket` at line 321:
           is every path's old or new packet either kept in the ring or
           freed?
         - `inputPacket` with `kInputOptionQueuePacket` (line 344), and
           whether every return reaches `flushInputQueue` (line 350);
         - `kickReceiver` on a full ring (line 357).
       - In `XenonEthernet.cpp`: the watchdog's kick, and `free` and `disable`
         (they show what the driver believes it owns).
       - Then IONetworkingFamily's input queue (the open source of
         `IONetworkInterface::inputPacket` and `flushInputQueue`, Tiger's
         IONetworkingFamily). Only public source, read under CLAUDE.md
         section 8.
     - **The question:** is there a fixed number of clusters that 0.0.6d10
       keeps after a flood (for example, replacements made during the
       holds and never given back to the pool), or is the step the
       kernel's pool growing, as the default's 373/906 suggests for the
       first step?
       - Row 146 cannot answer that for the flood steps (+93, +72): 0.0.6d1
         cannot take a flood.
     - **The new P5, proposed for a new run** (not yet agreed; write it into
       the run's criteria before the run, with this reason): measure from a
       second, identical small flood on the same boot. Clusters after the
       second flood and 60 s idle at most those after the first + 8. Pass
       means no growth per flood. The first flood's step is recorded, not
       judged.
     - Row 127 keeps P5 FAIL as written.
   - If P5 is explained (or the new P5 passes): the counts and the hardening
     as a default candidate (keys off), the lead's and the owner's call; then
     the kext of `network/nw4-panic-on-nw1` for `platform`.
2. N6 (the flood on the default) only if the lead and the owner want it.
3. NW-2's link events (row 19) and NW-3 (`nw3s`) after NW-1, both composed
   again on `l3s`.
