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

## 2026-12-06: NW-3 prepared (multicast for Bonjour, promiscuous mode)

Branch `network/nw3-filters`, from `network/nw1-rx-hardening` `e12a166`
(asked for by the lead at 12:41, brief `docs/threads/network.md`).
Sources read on this morning's terms (public source, nothing saved):
Apple's IONetworkingFamily-46 (kext version 1.5.0, as in Tiger 10.4.11:
`IOEthernetController.cpp`, `IOEthernetInterface.cpp`,
`IONetworkController.cpp`) and Linux's `drivers/net/ethernet/sis/sis190.c`
and `include/linux/crc32.h`.

### What the driver does today

- XenonEthernet overrides none of the filter methods. Tiger's
  `IOEthernetController::getPacketFilters()` claims unicast, broadcast,
  multicast and promiscuous (0x113, checked in the 1.5.0 binary on the
  G5), but its `setMulticastMode()`, `setMulticastList()` and
  `setPromiscuousMode()` return `kIOReturnUnsupported` (0xE00002C7).
- So every multicast join fails: `SIOCADDMULTI` goes to
  `enableFilter(kIOPacketFilterMulticast)`, which calls
  `setMulticastMode(true)`; on the error the ioctl fails and
  `setMulticastList()` is never called. A promiscuous request (BPF) fails
  the same way.
- The hardware: `initHardware()` writes RxMacControl (0x60) = 0x0E38
  (own address, multicast, broadcast, and bits 3 to 5), and `softReset()`
  clears the 64-bit hash table at 0x68/0x6C. With the table at 0 no
  multicast frame passes: mDNS (224.0.0.251) cannot reach mDNSResponder.
- The registers are SiS 190's, offset for offset (TxControl 0x00 to
  RxMPSControl 0x78, the accept bits 0x0100 to 0x0800 of RxMacControl).
  sis190 sets the hash bit `ether_crc(addr) & 0x3F` and, in promiscuous
  mode, AcceptAllPhys and all 64 bits.
- After every enable, Tiger's `IOEthernetInterface::enableController()`
  sets its active filters to 0 and applies the required ones again
  (`setMulticastMode(true)`, then the whole list), so the driver only has
  to forget its state at enable.

### The changes (one commit each)

| Commit | Key (off by default) | What |
| --- | --- | --- |
| `b08cf02` | `XenonEthernetMulticast` | `setMulticastMode()`/`setMulticastList()`: the family's list into the hash table; state reset at enable; published as `XenonEthMulticastAddresses` and `XenonEthMulticastHash`; one log line per change |
| `aea379a` | `XenonEthernetPromiscuous` | `setPromiscuousMode()`: AcceptAllPhys (0x0100) and all hash bits; off restores the state before; published as `XenonEthPromiscuous` |
| `2283c2c` | | `XenonEthernet/tools/nw3-test.sh` and `nw3-check.py` |

Without the keys the family's calls go to `IOEthernetController` as
before. All three methods run in the family's gated command, never beside
the interrupt handler.

### Build and checks

- The hash bit equals Linux's `bitrev32(crc32_le(~0, addr, 6)) & 0x3F` for
  207 addresses (C code compiled on the PC against Python's CRC):
  `01:00:5e:00:00:fb` (mDNS) is bit 33, `01:00:5e:00:00:01` bit 27,
  `33:33:00:00:00:01` bit 58.
- G5, clean build (`aea379a`): 0 warnings, 77,960 bytes, md5
  `5ec9fed3e8d0165db90cc3138df88b4e`. Imports: one new against the booting
  driver (`kOSBooleanTrue`), none outside `XGDV.MKE`'s union; three dropped
  (the base class's three filter methods, now overridden).
- Test kext `~/osx360-build/network/nw3/t/XenonEthernet.kext`: version
  `0.0.6d5`, both keys `true`, plist md5 `c62cfc35ee3bfef22f60d399f5636244`.
- Test archive `XN3T.MKE` (358,976 bytes, md5
  `ab92a1db8649f194bf806507c09be5f3`) by `repack_kext.py` from `XGDV.MKE`
  (`cdddf867…`): every other kext byte-identical. Profile firmware
  `NW3T.ELF` (md5 `6a831e0229586801ddab2e8a41a7fcfc`) from `GDVFIX.ELF`
  with `xbox360-profile-elf.py`: 3 bytes differ. Both in this host's
  scratch folder; Tiger's `mkextunpack` and no-load checks still to do.

### The test for a sitting (profile `nw3t`)

Pass criteria, written before any run (`XenonEthernet/tools/nw3-test.sh`,
the G5 as the other Mac, this host as a third):

| No. | Criterion |
| --- | --- |
| Q1 | `nw3t` boots; `kextstat` shows XenonEthernet 0.0.6d5; `system.log` has both key lines for this boot; `XenonEthMulticastHash` equals the hash computed from en3's link-layer multicast addresses (`netstat -ian`) and `XenonEthMulticastAddresses` their number; en3 has joined `01:00:5e:00:00:fb` |
| Q2 | `tcpdump -p` on the Xbox (no promiscuous mode: only what the controller's filter passes) hears at least one mDNS frame of the G5 and one of this host while both browse and resolve (about 30 s) |
| Q3a | the G5 (`dns-sd -Q <host>.local A`, 4 s) and this host (`avahi-resolve-host-name -4`) get the Xbox's address |
| Q3b | the Xbox's SSH service is listed (`dns-sd -B`, 8 s) and resolved (`dns-sd -L`) by the G5 and listed by this host (`avahi-browse`) |
| Q3c | in the Xbox's capture, the Xbox answers at least one query of another host within 1 s |
| Q4 | the Xbox's published ARP entry answers this host; of 20 pings to the unused address (frames to `02:00:00:4e:33:01`, flooded by the switch) `tcpdump -p` sees 0 and `tcpdump` without `-p` at least 19; `XenonEthPromiscuous` `Yes` while it runs and `No` after; the ARP entry is gone afterwards |
| Q5 | afterwards the hash is still right, no `panic.log`, SSH works |
| Q6 | regressions: `xbox-health.sh` (its audio step shows only that `say` returned) |
| Q7 | the owner's eye: the console in the G5's Finder sidebar, if the Xbox offers a file service (to check first: the `before` run shows what it advertises) |

`MODE=before` runs the same parts on the driver of the day and records the
numbers without judging (expected: Q2 nothing heard from the others, Q3
only what announcements at boot left in caches, Q4 0 of 20 both times and
`tcpdump` without `-p` refused or not promiscuous).

Run sheet: as for `nw1t` (the lead stages `NW3T.ELF` and `XN3T.MKE`, sets
the default, the owner starts it, the default goes back to `gdvfix`);
then, with the claim and `quiet`: `nw3-test.sh all`, `xbox-health.sh`,
release. About 5 minutes for the test. Restarts: 2 (into `nw3t`, back to
`gdvfix`). The owner's part: the starts and Q7. Recovery: as for `nw1t`
(the default is `gdvfix` before the test begins).

The order: NW-3 stands on NW-1's code, which failed its sitting (section
above on `network/nw1-rx-hardening`). `nw3t` runs no flood, but it should
wait for NW-1's fix, then be rebuilt on it.

### Before-run on today's driver (13:24 to 13:26, `gdvfix` base state, XenonEthernet 0.0.6d1)

`MODE=before nw3-test.sh mcast`, then `promisc` (nothing loaded; the
tcpdumps and the published ARP entry were removed again, checked):

- **Q2:** in 30 s `tcpdump -p` on the Xbox saw 145 frames in all, of them
  1 mDNS frame: the Xbox's own. **0 from the G5, 0 from this host**, while
  both browsed and resolved. The controller passes no multicast.
- **Q3:** the G5 listed the Xbox's SSH service and both hosts resolved its
  address, but only from their caches of the Xbox's announcements at boot
  (the Xbox heard none of their queries); `dns-sd -L` (an SRV answer
  needed) got nothing, `avahi-browse -r` resolved nothing. **Q3c: 0
  queries answered.** So Q3a and the listing part of Q3b do not prove
  anything by themselves; Q2, Q3c and `dns-sd -L` do.
- **Q4:** `tcpdump` without `-p`: "WARNING: BIOCPROMISC: Operation not
  supported on socket", as the source said. **The published ARP entry did
  not work as designed:** Tiger answered this host's ARP request for the
  unused address with the Xbox's own MAC, not with `02:00:00:4e:33:01`, so
  the 20 pings went to the Xbox's own address and the counts (0 and 0 for
  the fake MAC) say nothing. Q4 needs frames to a foreign MAC by another
  way (below).

### Q4, changed after the before-run

1. **Multicast to a group the Xbox has not joined** (no privileges
   needed): this host sends 20 UDP datagrams to a group whose hash bit is
   not set in the Xbox's table (the script picks one from
   `XenonEthMulticastHash`); the switch floods multicast. Wanted: 0 with
   `-p`, at least 19 without `-p`.
2. **Unicast to a foreign MAC:** the Xbox itself sends, through BPF with
   the header complete, one ARP reply "unused address is at
   `02:00:00:4e:33:01`" from that MAC to this host, after this host has
   an entry for the address; Linux overrides an existing entry after its
   lock time (1 s), and the switch learns the fake MAC on the Xbox's port.
   Then 20 pings; wanted as above. Needs a small Perl tool on the Xbox
   (no binary); to be written and tried in a claim first.

### NW-3 on 0.0.6d7's code, and Q4 written (13:37 to 13:43)

- Merge of `network/nw1-rx-hardening` (`cb9d139`) into this branch,
  `447b2f8`: the code merged without conflicts (in `enable()`,
  `resetRxFilter()` after `initHardware()`, then the watchdog armed).
- G5 clean build of `447b2f8`, load 0.00: 0 warnings, 80,952 bytes, MD5
  `ae7ac066e7ba5d64ec413d90b2cbe0ee`. Imports: 2 new against the booting
  driver (`kOSBooleanTrue`, `IOTimerEventSource::timerEventSource`), none
  outside the union, the same 3 dropped as before.
- Test kext `~/osx360-build/network/nw3/u/`: version 0.0.6d8 (also
  `OSBundleCompatibleVersion`), keys `XenonEthernetMulticast`,
  `XenonEthernetPromiscuous` and `XenonEthernetRxRestart` true (the last
  one so that the receive fix runs under NW-3; no test knobs).
- `XN3U.MKE` (360,192 bytes, MD5 `1ed95fc32d195a418b3a7c8d0fa4487d`) from
  `XGDV.MKE` (`cdddf867…`), the 7 other kexts byte-identical; `NW3U.ELF`
  (MD5 `2a673d9b596cdaa9925d41c1aaeab0db`) from `GDVFIX.ELF`, 3 bytes
  differ. Copies: G5 `~/osx360-build/network/nw3/`, Xbox
  `~/osx360-network/nw3/`.
- Tiger's checks, 13:39:45 to 13:40:07 on the `gdvfix` boot of 13:15:57
  (inside the `audio` thread's claim while it was not quiet; desk log):
  `mkextunpack` 8 kexts, 7 identical; `kextload -n -t -z` valid;
  `kextload -n -z -s` at this boot's addresses exit 0, 0 undefined;
  nothing loaded. `XN3T.MKE`/`NW3T.ELF` (0.0.6d5) are not to be used any
  more.
- `nw3-test.sh` now expects 0.0.6d8 (`WANT_VER` for another) and has Q4's
  two ways (part `promisc`); `nw3-check.py group` picks the group;
  `XenonEthernet/tools/nw3-arp.pl` (Perl, no binary) sends the ARP reply
  through `/dev/bpfN` with `BIOCSETIF` and `BIOCSHDRCMPLT`. Its frame,
  dumped with `NW3_ARP_DUMP=1` and decoded here: 60 bytes, Ethernet type
  0x0806, ARP reply (1, 0x0800, 6, 4, 2) with the sender and target as
  given, zero padding. Not yet sent on the Xbox: that needs a claim.

Q4, replacing the row in the table above (written before any run of it):

| No. | Criterion |
| --- | --- |
| Q4a | After the Xbox's BPF reply, this host's neighbour entry for the unused address has `lladdr 02:00:00:4e:33:01` |
| Q4b | `tcpdump -p` on the Xbox, filter "ether dst GROUP-MAC or ether dst 02:00:00:4e:33:01": of 20 datagrams to the unjoined group (way 1) and 20 pings to the unused address (way 2) it sees 0 and 0 |
| Q4c | `tcpdump` without `-p`, the same: way 2 at least 19 of 20; way 1 at least 19 of 20, or 0 (then the network drops multicast for groups nobody joined, which is logged, and way 2 decides alone); 1 to 18 fails |
| Q4d | `XenonEthPromiscuous` `Yes` during the round without `-p`, `No` after |
| Q4e | The Xbox keeps no ARP entry for the unused address |

Profile and run sheet as written above, with `nw3u`, `NW3U.ELF` and
`XN3U.MKE` in place of `nw3t`; it waits for `nw1u` to pass. Before that,
in a claim without the owner: `MODE=before nw3-test.sh promisc` on the
default driver tries `nw3-arp.pl` for real (expected: Q4a's entry set,
0 of 20 in both rounds, `BIOCPROMISC` refused).

### The BPF reply tried (16:49, `MODE=before nw3-test.sh promisc`)

On the 720p `gdvfix` boot of 16:37:32 (not the base state), XenonEthernet
0.0.6d1, inside the `network` claim of 16:46 to 16:50; nothing loaded.

- `nw3-arp.pl` works on Tiger (Perl, `/dev/bpf`, `BIOCSETIF`,
  `BIOCSHDRCMPLT`): "sent 60 bytes on en3" twice, and this host's
  neighbour entry for the unused address .249 was `lladdr
  02:00:00:4e:33:01 REACHABLE` before both rounds (Q4a's step works).
- Group 239.255.78.1 (`01:00:5e:7f:4e:01`, hash bit 23). With `-p`:
  multicast 0, unicast 0 of 20; without `-p`: 0 and 0, "BIOCPROMISC:
  Operation not supported on socket". As expected for a driver without
  NW-3. The Xbox kept no ARP entry for .249; no `tcpdump` left.
- Whether the switch delivers multicast for an unjoined group is still
  unknown (it can only show under `nw3u`). The script said otherwise in
  this run: its "the network drops multicast" line is now written only
  when the driver was promiscuous and unicast arrived.

## 2026-12-06 21:49: NW-3's archive composed again on `XRF1.MKE`: profile `nw3r`

The stick's default is `rfsh1` since 18:42; `XN3U.MKE`/`NW3U.ELF` were
composed on `XGDV.MKE` (the old screen copy), never staged, and are
withdrawn (copies on the G5 and in `~/osx360-network/nw3/` stay, not for
the stick). Host only.

- `XN3R.MKE` (415,872 bytes, MD5 `c5c944a988181d8458745d47eebe8382`):
  `XRF1.MKE` (`a19b45b8…`) with only XenonEthernet replaced by the same
  test kext as `XN3U.MKE`: executable `ae7ac066e7ba5d64ec413d90b2cbe0ee`
  (0.0.6d8, built from `447b2f8`; no driver source changed since), plist
  `f60df04aa628153d2990d985586a311f` (keys `XenonEthernetMulticast`,
  `XenonEthernetPromiscuous`, `XenonEthernetRxRestart`). `repack_kext.py`:
  the 7 others byte-identical.
- `NW3R.ELF` (MD5 `1fc5f7423c7fe258ded4f236a2d3a956`): `RFSH1.ELF` with the
  archive name changed, 3 bytes.
- `mkext-diff.py XRF1.MKE XN3R.MKE XN3U.MKE` (the tool is on
  `network/nw1-rx-hardening`; `LC_ALL=C`): the 7 others identical in plist
  and executable (XenonPlatform `b8b590fa`); XenonEthernet 489 imports
  against the default's 490: added the timer event source and
  `kOSBooleanTrue` (both imported by kexts of `XRF1.MKE`), dropped the
  base class's three filter methods (now overridden); identical to
  `XN3U.MKE`'s XenonEthernet. The G5's `nm -u` of the build: 489.
- Copies: G5 `~/osx360-build/network/nw3/`.
- **Open for the next start, as looks (nothing loaded):** copy `XN3R.MKE`
  and `NW3R.ELF` to `~/osx360-network/nw3/`; Tiger's `mkextunpack` against
  the stick's `XRF1.MKE` (7 identical); `kextload -n -t -z` and
  `kextload -n -z -s` at that boot's addresses. About 2 minutes.
- **Names on the stick** (free in `osx360boot.after-au6-start.md5`):
  `NW3R.ELF`, `XN3R.MKE`, entry `nw3r="uda0:/NW3R.ELF"`,
  `kboot.conf.before-nw3r.bak`.
- **Criteria:** Q1 to Q7 as written (Q4 as rewritten at 13:37 to 13:43),
  with `nw3r` in place of `nw3t`/`nw3u`; the test expects 0.0.6d8. The run
  sheet's step "the default goes back" now means back to `rfsh1`. The
  screen copy does not touch these criteria (no flood; the mDNS and ping
  counts are far below the ring's size).

## Next step

1. At the next start, as looks: Tiger's checks of `XN3R.MKE` (above).
2. NW-3's sitting on `nw3r` after `nw1r` has passed; its start is the
   owner's.
