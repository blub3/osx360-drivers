# How today's default boot is made

State on 2026-12-14. This page says what the default boot profile is, how it was put together, and how it could be rebuilt from this repository. It says just as plainly where the repository is not enough. Every fact comes from a record (a log, a commit message, a script, a check file); where I found no record the page says **not found**. Nothing here was run again from this place: the console and the build machine were not touched when the page was written.

**Update 2026-12-15 (17:17).** The default is now the entry **`l3t`**. Its archive is `XL3S.MKE`, unchanged (`e50f827d36f222f33f2ea49710ba7617`); its firmware file is `L3T.ELF` (`fe41764134b22d8548a4e07d3b96394b`, 722,228 bytes) in place of `L3S.ELF`: the same firmware with only the declared time base changed, 49,875,000 Hz in place of 50,000,000 (OpenBIOS `1618c50`, merged into the firmware branch as [`25fed03`](https://github.com/blub3/openbios/commit/25fed03); 130,128 bytes differ from `L3S.ELF`, all explained in the build's record). The stick's `kboot.conf` with `default=l3t` is `87ed5ab21beaecb2e5734acc7c1e253b`. Everything below about the drivers, the three processors and the rebuild holds for `l3t`; read `L3T.ELF` where it says `L3S.ELF` for the firmware. The way back to `l3s`: `stick-l3t.sh restore`, then `stick-l3s.sh default`; `stick-l3t.sh` is **not found** in this repository. The first start of `l3t` as the default, after a power cycle, had not happened when this note was written; `l3t` itself ran on the console on 2026-12-15 (13:28) and passed its checks.

Built files (firmware files, `mkext` archives, `kboot.conf`) are not committed to this repository. They are kept on the build machine, on the boot stick and in the lead's working folder. The checksums below are MD5.

## 1. What the default is

The default is the boot entry **`l3s`**, since 2026-12-14 10:44 (the owner's "Yes, keep l3s", after a look of 11 minutes at the GPU-drawn desktop with sound). It is Tiger 10.4.11 on **three processors** (hardware threads 0, 2 and 4, one on each of three cores), with the two GPU kernel drivers loaded from the boot archive.

| File | Role | MD5 | Size |
| --- | --- | --- | --- |
| `L3S.ELF` | the firmware file; it names the archive `XL3S.MKE` | `1398ec6b3b76952c49ab079ef1d736d1` | 722,228 bytes |
| `XL3S.MKE` | the drivers archive (10 kexts) | `e50f827d36f222f33f2ea49710ba7617` | 492,864 bytes |
| `kboot.conf` | the stick's XeLL menu: the 21 older entries plus `l3s`, `default=l3s`, `timeout=0` | `01f1f68ceeda4852851458cb94d865a6` | – |

The boot that was checked after staging (2026-12-14 10:29:33, started by the eject button): three processors (`hw.ncpu`, `hw.availcpu` and `hw.activecpu` all 3), the driver cache used, the health check passed at 10:30. The kexts loaded were XenonPlatform 0.0.5, XenosAccel 0.0.5, XenonPCI 0.0.5, XenonFramebufferTest 0.0.5d3, XenonSATA 0.0.5, XenonEthernet 0.0.6d1, XenonAudio 0.0.5, XenonSMC 0.0.5d2 and XenosGPU 0.0.5. (`session-baseline/2026-12-14-l3s-lead/start1/start-check.txt`, in the coordination folder.)

What the default does **not** do: the desktop drawn by the GPU ("level 2") is not on. The OpenGL plug-in is installed for a session by a script and removed afterwards. The two GPU drivers are only loaded and idle until then.

## 2. The chain of profiles

Each step changed exactly one thing. The first column is the boot entry; the archive of an entry is named in its firmware file.

| Entry | Archive and MD5 | Changed against the entry before it | Default from |
| --- | --- | --- | --- |
| `gpudev` | `XGDV.MKE` `cdddf867bda5b42c39323edec16f4363`, 331,360 bytes | the tested `main6` set (`XMN6.MKE`) without XenonCoreGraphics, plus XenonPlatform's panic screen, GPU interrupt and GPU heap keys (`docs/gpu-dev-profile.md`) | 2026-11-25 |
| `gdvfix` | `XGDV.MKE` | the same archive, another firmware file | not found |
| `rfsh1` | `XRF1.MKE`, MD5 not found | only XenonPlatform: the screen copy in bands | 2026-12-06 18:42 |
| `rfsen` | `XRSN.MKE` `92025222f2581801b7bb043fd36d4149` | only XenonSMC: 0.0.5d2, the sensor poll on | 2026-12-07 11:03 |
| `au11` | `XAU11.MKE` `3b60369a6dea69c9efc782951fbc5325` | only XenonAudio: the sound driver with its five settings on | 2026-12-13 08:36 |
| `a3p` | `XA3P.MKE` `67243c9d80c3f878a064cfe7ca071bad`, 446,176 bytes | only XenonPlatform's `Info.plist`: four keys (section 3) | 2026-12-14 07:20 |
| **`l3s`** | **`XL3S.MKE` `e50f827d36f222f33f2ea49710ba7617`** | `XA3P.MKE` plus exactly two kexts, XenosGPU and XenosAccel | **2026-12-14 10:44** |

(Sources: `CLAUDE.md` section 4 and rule 12, `coordination/THREADS.md` section 6, `docs/platform-log.md`, `docs/audio-interrupt.md`, `docs/gpu-dev-profile.md`; all in the coordination folder or in this repository.)

## 3. Three processors: `main`'s source starts one

**`main`'s own source starts one processor.** `XenonPlatform/src/PE/XenonSMP.cpp` line 21 reads `UInt32 gXenonSMPThreadMask = 1;` and `main`'s `XenonPlatform/Info.plist` has no `XenonSMP…` key (its `XenonPE` personality has only `XenonPmapFastScan`). Build `main` as it is and you get a one-processor boot.

**The three processors come only from keys in the boot archive's `XenonPlatform` plist.** The archive of `au11` already asked for all five extra threads and kept them parked (`XenonSMPThread1` to `XenonSMPThread5` true, `XenonSMPDeferStart` true, `XenonSMPIdleLow` true), to be started by hand. `XA3P.MKE` is `XAU11.MKE` with only that plist replaced (plist MD5 `d4c5bd18a57bbf7382a1a6f065909ec0`; the executable is the same `b8b590fa…`):

| Key in the `XenonPE` personality | `au11` | `a3p`, `l3s` | Effect |
| --- | --- | --- | --- |
| `XenonSMPThread1` | true | **false** | thread 1 (the first core's second thread) stays parked |
| `XenonSMPThread2` | true | true | thread 2 starts, as logical processor 1 |
| `XenonSMPThread3` | true | **false** | stays parked |
| `XenonSMPThread4` | true | true | thread 4 starts, as logical processor 2 |
| `XenonSMPThread5` | true | **false** | stays parked |
| `XenonSMPDeferStart` | true | **false** | the started threads start during the boot, not by hand |

The thread mask is then 0x15. The comparison of the two plists (decision 34: every personality key that differs) named exactly these four values, and Tiger's `mkextunpack` read 16 files in each archive with only that plist differing (`session-baseline/2026-12-13-a3p/check-a3p.txt`, `a3p-tiger-check.sh`, `docs/platform-log.md`).

Why these three: every run that included the first core's second thread (thread 1) stopped the whole console after minutes to hours, and no run without it has; three on three cores ran 420 minutes under load on the default's drivers (and 480 minutes on an earlier profile). See the [start page](../README.md) ("The open problem") and `CLAUDE.md` rule 12. Any other thread mask needs the owner's own words for each run.

## 4. The kexts in `XL3S.MKE`

| Kext | Version at boot | Source in `main` (last commit that changed it) | The archive's executable: built from, and MD5 where a record has it |
| --- | --- | --- | --- |
| XenonPlatform | 0.0.5 | `1e24d06` (2026-12-11) | Built from `bdee019` (2026-12-06, in `main`: "candidates for the CPU refresh behind personality keys"), the source of the default's executable (platform log). MD5 `b8b590fae1aa9e36719e1cf762cd703f`, 146,872 bytes. `main` has changed since (`1e24d06`); whether a build of today's `main` equals this file: **not found**. |
| XenonPCI | 0.0.5 | `ba64264` (2026-06-26) | Byte-identical to the one in `XMN6.MKE` (2026-11-25, "built from this `main`"; `docs/gpu-dev-profile.md`). MD5 **not found**. |
| XenonSATA | 0.0.5 | `e4668a5` (2026-06-26) | As XenonPCI. MD5 **not found**. |
| XenonFramebufferTest | 0.0.5d3 | `2888ef6` (2026-11-23) | Same binary as `XMN6.MKE`'s; its plist is the one without `IOGLBundleName` and `IOCFPlugInTypes` (plist MD5 `ae5d263443b5145f141de6cea82e12ae`, `docs/gpu-dev-profile.md`). Executable MD5 **not found**. |
| XenonEthernet | 0.0.6d1 | `5d3f931` (2026-12-08) | Byte-identical to `XMN6.MKE`'s (2026-11-25) per `docs/gpu-dev-profile.md`; `main`'s source has changed since (`5d3f931`). The commit it was built from and its MD5: **not found**. |
| XenonAudio | 0.0.5 | `8e108b0` (2026-12-13; merged as `14f6f04`) | The `au11` build: built on the build machine from clean (`~/osx360-build/audio/au10/`), source `audio/main-au11` (`8e108b0`, in `main`). Executable `5b64665b7596173372687b18ecfda1b6`, 102,984 bytes; plist `1d3b846c802c43a66adc1fbfed57b6e8` (`docs/audio-interrupt.md`, merge message of `14f6f04`). |
| XenonSMC | 0.0.5d2 | `c595497` (2026-12-06; merged as `57f49da`) | The tested sensor-poll build. MD5 **not found**. |
| IOGraphicsFamily 1.4.2 | – | Apple's, not in this repository | Taken from `XWOV.MKE` (an earlier profile's archive). Not ours; no MD5 is given here. |
| XenosGPU | 0.0.5 | `8903ba4` (b23; merged as `c5b75d0`, 2026-12-11) | b23: executable `d4c6b686…`; plist `0855491e…` (the tested plist: `XenosGPUScreen` and three more keys than `main`'s). Full MD5s **not found** in what I read; the prefixes are in `docs/gpu-c05-boot-plan.md` (gpu branch). |
| XenosAccel | 0.0.5 | `960d431` (2026-12-01) | Executable `2b786aec…`, built from the build machine's `m1-src`, whose four XenosAccel sources are `main`'s (same MD5s; commit message of `cbb4b56`). Plist `9b9abc70…` with 8 keys. Full MD5s **not found**. |

Who composed `XL3S.MKE`, and how: `gpu`'s `tools/gpu/l3s-build.py` (commit `8313e29`, branch `gpu/xenos-driver`, **not in `main`**; run on the host on 2026-12-14 about 10:07). It reads `XL3P.MKE` (`48c77e10d932f6dffc5ab1857b50bfc3`, 486,272 bytes), `XA3P.MKE` and `XAU11.MKE`, adds XL3P's XenosGPU and XenosAccel to `XA3P.MKE` with `tools/gpu/mkext_add.py`, and checks the result both ways: (a) `XA3P` plus exactly those two kexts, byte-identical; (b) `XL3P` with only XenonAudio changed (to `au11`'s). Both passed; the lead repeated the check on the build machine (`docs/threads/lead.md`, entry of 10:23 on 2026-12-14).

`XL3P.MKE` is `XL2B.MKE` (`361bead6…`, 485,312 bytes; level 2's archive) with only XenonPlatform's plist replaced by `a3p`'s; made by `mk-xl3p.py`, which is on the build machine and **not found** in the repository. `XL2B.MKE` is `XL2A.MKE` (`852dac4b…`; `XRSN.MKE` plus XenosGPU plus XenosAccel) with only XenosGPU's plist replaced by the tested one (decision 34). That is why `XL3P` carried the older sound driver and `XL3S` was built from `XA3P` instead.

## 5. Keys that differ from `main`'s `Info.plist` files

The archive's plists are not the plists in `main`. What the records name:

| Kext | In `main` | In the default's archive |
| --- | --- | --- |
| XenonPlatform, `XenonPE` | only `XenonPmapFastScan` true | the six `XenonSMP…` keys of section 3, `XenonSMPIdleLow` true; the keys of the screen copy in bands and the others tested with gpudev (`XenonPanicScreen`, `XenonGPUInterrupt`, `XenonGPUHeap`): names and values **not found** as one list. The full plist (MD5 `d4c5bd18…`) is in the archive on the build machine. |
| XenonSMC | `XenonSMCSensorPoll` false | `XenonSMCSensorPoll` true (the temperatures in every boot, `CLAUDE.md` section 4); `XenonSMCSensorSeconds`: **not found** |
| XenosGPU | `XenosGPUEdramInit` true | the plist `0855491e…`: `XenosGPUScreen` and three more keys; names of the three: **not found** here |
| XenosAccel | no key | eight keys: `XenosAccelPublish`, `PlugIn`, `Revision`, `Surface`, `SurfaceShape`, `SurfaceQuery`, `LogGLD`, `Caps`; values **not found** here |
| XenonAudio | the five settings on | the same (`main` took au11's plist: `XenonAudioGainTop` 20, `SampleSwap` 1, `KeepRunning` 1, `IdleSignal` 4, `TimerWrap` 1) |

`tools/gpu/plist-keys.py` compares two plists and names every differing key (decision 34); run it on the archive's unpacked plists to get the full list.

## 6. Steps to rebuild

These are the steps the records show. I did not run them again.

1. **Build the kexts on the build machine** (a Power Mac G5, Mac OS X 10.5, Xcode 3.1): GCC 4.2.1, the classic PowerPC linker (`ld_classic`), `MacPPCKernelSDK` commit `12b9fac`, **always from clean** (`CLAUDE.md` section 9; the command line is under "Build and test" in `docs/handoff-gpu.md`). Check the imports: no kernel symbol import that no kext in the booting archive already imports, and no 64-bit division (`CLAUDE.md` rule 12).
2. **Take the base archive** `XRSN.MKE` (`92025222…`) from the boot stick. It holds Apple's IOGraphicsFamily, so it is not in the repository.
3. **Replace only the kext under test, and prove the rest unchanged** (the composition rule, `CLAUDE.md` section 9): `tools/host/repack_kext.py SOURCE.mkext BUNDLE_ID KEXT_DIR OUTPUT.mkext`, or `tools/host/mkext_edit.py SOURCE OUTPUT --plist BUNDLE_ID=Info.plist --binary BUNDLE_ID=executable`. Both decode the result and check every other entry byte for byte.
   - `XAU11.MKE` = `XRSN.MKE` with XenonAudio replaced (plist and executable of section 4).
   - `XA3P.MKE` = `XAU11.MKE` with XenonPlatform's `Info.plist` replaced by the plist of section 3. (`platform` did this with its own `mk-xa3p.py`; `mkext_edit.py --plist` does the same operation. I did not run it.)
   - `XL3S.MKE` = `XA3P.MKE` plus XenosGPU and XenosAccel: `tools/gpu/mkext_add.py XA3P.MKE XL3S.MKE XenosGPU.kext XenosAccel.kext`, the two kext folders taken from `XL3P.MKE` as `l3s-build.py` does.
4. **Check the archive before it goes anywhere.** On the build machine: the G5's `mkextunpack`, every file compared against the archive before. On the Xbox, as a look, in Tiger's own `mkextunpack`: the same comparison, and `kextload -n -t` (and `-z`) on the changed kext. Compare personality keys with `tools/gpu/plist-keys.py` (decision 34). Examples: `session-baseline/2026-12-13-a3p/a3p-tiger-check.sh` (coordination folder).
5. **Make the firmware file.** The firmware is the build of OpenBIOS `b0d742c` (the eject start fix, 2026-12-06, `blub3/openbios`, built on the owner's PC in the workflow's Docker image; see `docs/threads/firmware.md`). `L3S.ELF` is not a new build: it is `L2B.ELF` (MD5 `664f54205fcd2c7950f1e1b56c6c2647`) with the archive name `XL2B.MKE` changed to `XL3S.MKE` (two bytes, at `0x42A1F` and `0x42A20`). Use `utils/xbox360-profile-elf.py` of `blub3/openbios` (branch `gpu/quartz-extreme`): `python3 -I xbox360-profile-elf.py L2B.ELF XL2B.MKE XL3S.MKE L3S.ELF`. The base file's own build (`L2A.ELF`, `fcccd28a26c491c623b8f904d67c0d63`) comes from the same `b0d742c`; its build record is **not found** in what I read.
6. **Put it on the stick** by the boot safety protocol (`CLAUDE.md` section 10): short FAT 8.3 names; keep every existing entry; save `kboot.conf.before-l3s.bak` before the menu changes; checksum all pre-existing files before and after; never a file named `updflash.bin`; XeLL keeps at most 64 entries and does not check. The new entry is the line `l3s="uda0:/L3S.ELF"` added to the 21-entry file (MD5 `7cc608c9f2327de0e5f44feb9c53bb86`), and `default=l3s`. The two stick scripts as used are in [`tools/host/default-boot/`](../tools/host/default-boot/): `stick-l3s.sh` (`push`, `check`, `stage`, `default`, `restore`) and `stick-a3p.sh` (the same for `a3p`).
7. **Start it** by the eject button with the owner at the console (a restart always ends in the dashboard; `CLAUDE.md` rule 12), then check: three processors, the driver cache used, SSH, WindowServer, Finder and Dock, an Ethernet transfer, audio (`tools/host/xbox-health.sh`).

## 7. The ways back

- **To `a3p`** (three processors without the GPU drivers): `stick-l3s.sh restore` (puts the 21-entry file back from the `.bak`, `default=rfsen`), then `stick-a3p.sh default` (the 22-entry file with `a3p`).
- **To one processor** (`au11`): `stick-l3s.sh restore`, then `stick-au11.sh default`. `stick-au11.sh` is **not found** in the repository (it is in the coordination folder).
- **If a boot does not come up:** put the stick in a PC and copy `kboot.conf.before-l3s.bak` back, or set `default=` to an entry that boots; the files of older entries stay on the stick.
- At release the stick's default is the one that was found, unless the owner says otherwise (`CLAUDE.md` section 4).

## 8. Not reproducible from `main` alone

- **The three processors.** `main` starts one. The four plist values (section 3) are recorded, but the plist file itself, with all its other keys, is only in the archives on the build machine. A rebuild from `main` plus section 3's table has the right thread mask; whether it equals the default's plist: **not found**.
- **`XenonPlatform`'s executable** was built from `bdee019`, which is in `main`, but `main` has moved on. The shipped file is on the build machine only. That a build of `main` today gives the same bytes: **not found**.
- **`XenonSMC`'s sensor poll** is switched on only in the archive's plist; `main`'s plist has it off.
- **`XenosGPU` and `XenosAccel`:** their archive plists (more keys than `main`'s) and their tested executables are on the build machine. The sources are in `main`, but `l3s-build.py` (which composes `XL3S.MKE` from them) is on the branch `gpu/xenos-driver`, not in `main`.
- **Composition tools not in `main`:** `l3s-build.py` (`gpu/xenos-driver`), `mk-xa3p.py` and `mk-xl3p.py` (`platform`'s, on the build machine), and the stick scripts' own helpers (`coordination/xbox/desk.sh`, `stick.sh`: coordination folder).
- **Files kept only on the build machine or the stick:** `XRSN.MKE`, `XAU11.MKE`, `XA3P.MKE`, `XL3P.MKE`, `XL3S.MKE`, `XWOV.MKE` and Apple's IOGraphicsFamily inside them; `L2A.ELF`, `L2B.ELF`, `L3S.ELF`. None is committed (they hold Apple's files or are build output).
- **Per-kext executable MD5s** for XenonPCI, XenonSATA, XenonFramebufferTest, XenonEthernet and XenonSMC, and the commit XenonEthernet was built from: **not found**.
- **The firmware build** `b0d742c` itself: built on the owner's PC; its MD5 and the base ELF's build record: **not found** here.
- **One processor, `main`'s default build:** `make` and `make package` from the repository root (see `BUILDING.md`) build the kexts with Darling; they were not the files tested on the console, which come from the G5's build (start page, "Build and boot").
