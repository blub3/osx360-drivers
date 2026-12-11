# C-05: the GPU driver from the first login (level 2)

**Basis.**
- Decision 29 (the lead, 2026-12-11): a new boot-menu entry starts XenosGPU, the GLD and the plug-in with every boot, on
  both start routes (eject and Aurora), with a one-file off switch, tested by five cold starts in one sitting (3 by eject,
  2 through Aurora) beside the unchanged default.
- What C-05 builds on is in `main` since 8124f77: b22 + GLD b17, and GLD r8's `reuse` and `quick`.
- This file is the host-lane plan, written by the `gpu` thread on 2026-12-11, with the criteria fixed before any console
  run.

Marks: [V] measured on the Xbox; [S] read in a named source; [I] inferred; [U] not known.

## 1. What a hand-loaded run does today

From `tools/host/b22-run.sh` and `tools/host/ws-g3.sh` (queue 51's `--dry`, 2026-12-11).

| # | Piece | Today | Read by |
| --- | --- | --- | --- |
| 1 | XenosGPU b22 (`b30f388d…`) | loaded by hand from `/Library/OSX360Dev`; its plist has `XenosGPUEdramInit` true | IOKit |
| 2 | XenosAccel (`2b786aec…`) | loaded by hand with 8 keys: `XenosAccelPublish`, `PlugIn`, `Revision`, `Surface`, `SurfaceShape`, `SurfaceQuery`, `LogGLD`, `Caps` | IOKit; publishes `IOGLBundleName` = `GLDriverXenosLog`, the 2D plug-in, AccelCaps |
| 3 | The GLD (r8 `a36b1687…`) | copied into `/System/Library/Extensions/GLDriverXenosLog.bundle` | WindowServer's OpenGL, through the published name |
| 4 | The 2D plug-in `XenosNull2D.plugin` | copied into `/System/Library/Extensions` | WindowServer, through XenosAccel |
| 5 | The limits line | `/var/tmp/xenos-gld-limit`, owned by `windowserver`; the GLD uses up one start per WindowServer start (`xenos_gld_limits.h`) | the GLD at WindowServer's start |
| 6 | Apple's `Configuration.plist` (CoreGraphics) | `GLCompositorMinimumVRAM` 16 → 8 (`cg-config.sh edit`); the Xbox's framebuffer aperture is 8 MiB (`docs/gpu-tiger-gl-stack.md`, line 165) | WindowServer at its start |
| 7 | GUI restart | `xbox-gui.sh restart` | — |
| 8 | Way back | GUI stop, XenosAccel unloaded, limits file removed, `Configuration.plist` put back, the Extensions folder's time put back | — |

## 2. The boot-time form of each piece

1. **XenosGPU and XenosAccel in the entry's mkext.**
   - The mkext is the default's `XRSN.MKE` plus two kexts. Composition rule: every other executable byte-identical
     (Tiger's `mkextunpack`), and Tiger's no-load link check on both.
   - Their keys are set in the mkext's copies of the plists only. The repository's plists keep everything off, so the
     default and a hand load behave as today (CLAUDE.md, section 2.5).
   - **Imports:** both must pass `gpu-dev.sh --strict` (only symbols some boot kext already imports). The clean G5 build of
     2026-12-11 (`~/osx360-build/gpu/m1-src`) gives the count; see section 6, item 1.
   - **The firmware file** names the new archive; the `firmware` thread makes it from `RFSEN.ELF` (as for `FSW1.ELF`).
2. **The GLD and the plug-in stay on the disk.**
   - They go into `/System/Library/Extensions`, which is the only place WindowServer finds them [S: the published name is
     resolved there].
   - On the default entry nothing publishes their names, so they are not loaded [I].
   - Installing them changes the Extensions folder, so the install puts its time back as every run does now
     (`next-boot.sh` must then say "with the cache").
3. **A permanent configuration for the GLD (new, GLD only, host-testable):**
   - `/Library/OSX360/XenosGLD.conf`, root-owned and only read: the run line, for example
     `direct 2147483647 480000 3 paced cache lazy private pictures alphazero reuse quick`.
   - Without the file the GLD behaves exactly as today (the `/var/tmp` limits file).
   - **Crash guard:** the starts number becomes "starts per boot". The GLD keeps `kern.boottime` and a count in
     `/var/tmp/xenos-gld-starts` (owned by `windowserver`). From the fourth WindowServer start of the same boot it takes
     nothing, so a crash loop ends on the software desktop.
   - **The off switch:** if `/Library/OSX360/GPU-OFF` exists, the GLD takes nothing. Over SSH: `sudo touch` the file, then
     a GUI restart, gives the software desktop; remove it and restart the GUI to go back.
   - The words `texlog` and `stagetime` (logging only) are left out of the permanent line.
4. **`Configuration.plist`: the one-number edit stays, made once by the install** (`cg-config.sh edit`, the original's
   md5 checked, the backup kept).
   - The other way, the framebuffer reporting a 16 MiB aperture, would change a boot kext of the default, for no gain
     now.
   - With 8 in the file and the default entry, the GL compositor still stays off: the stock renderer's record reports 0
     video memory, below the minimum (`docs/gpu-tiger-gl-stack.md`, line 87) [S, I].
   - Criterion 6 checks that on the hardware.
5. **The pointer, pacing, the direct check:** as today, all inside the GLD and XenosGPU. Nothing new.
6. **Not in C-05's first try** (the roadmap's C-05 description; later steps):
   - the firmware marking the GPU heap reserved (R-20; `firmware`'s, a device-tree change);
   - removing `XenonCoreGraphics`, which is already not in `rfsen`'s boot set (its kexts: XenonPlatform, XenonPCI,
     XenonFramebufferTest, XenonSATA, XenonEthernet, XenonAudio, XenonSMC);
   - renaming the bundle from `GLDriverXenosLog`.

## 3. Host-lane work, in order

1. **H1, the GLD's permanent configuration** (section 2, item 3): code, host tests (the file present or absent, the
   fourth start refused, the off switch, a bad line refused, the `/var/tmp` path unchanged without the file), and a G5
   build from clean. GLD r10.
2. **H2, the imports:** XenosAccel imports nothing outside the boot set. XenosGPU imports `ev_try_lock` and `ev_unlock`,
   which only Apple's IOGraphicsFamily in the booting archive imports (section 6, item 1). b23 (decision 31) takes its own
   copy of the lock instead. One hand-loaded hardware run of b23 with queue 33's criteria comes before C-05 uses it.
3. **H3, the archive:** `XRSN.MKE` + XenosGPU (b22) + XenosAccel, with keys; the G5's `mkextunpack` check; size against
   the largest started so far (`XFS1.MKE` 462,976, staged; `XPSR.MKE` 444,832, booted); the lead weighs the size. The
   name is the lead's (proposal: `l2a`, `XL2A.MKE`).
4. **H4, `tools/host/l2-install.sh install|remove|verify`:**
   - the GLD bundle, the plug-in, `Configuration.plist`'s number, `XenosGLD.conf` with the run line, the Extensions
     folder's time put back;
   - `remove` undoes each, `verify` checks each by md5;
   - dry-run first. Running it changes the default's disk, so it needs the owner's go.
5. **H5, the sitting's run sheet** for the lead: staging by the boot safety protocol (section 10), the five starts, the
   way back.

## 4. Criteria for the sitting (fixed before any console run)

The sitting needs the owner at the console (Aurora starts), the stick change and the install on the disk, each on the
owner's go. One processor throughout.

1. **Each of the five starts** (3 by eject from off, 2 through Aurora) reaches the desktop with:
   - XenosGPU and XenosAccel in `kextstat` from the mkext (not from `/Library/OSX360Dev`);
   - XenosGPU's start lines: on an eject start the gate all 0 and "trained"; on an Aurora start the gate not 0 and no
     training (b20's rule);
   - no stall or hang line;
   - no `panic.log`.
2. **The first login is on the GPU** on each start, from the GLD's display log and the kernel log since the boot:
   - "direct" taken from `XenosGLD.conf`, starts used 1;
   - updates taken and GPU-shown;
   - 0 paced updates over one refresh;
   - `qe-probe` says Quartz Extreme on.
3. **Health PASS** (`xbox-health.sh`) on each start: SSH, WindowServer, Finder and Dock, Ethernet, audio. The desktop at
   1920 x 1080, normal by the owner's eye.
4. **5 of 5.** Any failed start stops the sitting: the way back (section 5) and a cold start of the default.
5. **The off switch over SSH**, on one eject start:
   - `GPU-OFF` plus a GUI restart gives the software desktop (`qe-probe` off, the GLD's log "off switch");
   - removing it plus a GUI restart gives the GPU again.
6. **The default is unchanged by the install:** a cold eject start of `rfsen` after the sitting, with the install still on
   the disk:
   - the cache boot, `vm_page_bootstrap` 64,679;
   - Quartz Extreme off;
   - XenosGPU and XenosAccel not loaded;
   - health PASS.
7. **Correctness on one start:** the direct check (0 pixels over 2) and the tiny scene accepted, as in queue 51's
   criterion 1. A scene run is not part of the sitting; it can follow on the last start as its own queue entry.

8. **The crash guard (the lead, 2026-12-11: the limit stays 3 per boot, the product's value):** on the start with the off
   switch (start 3, eject), after the scene, WindowServer is restarted until the guard refuses.
   - The off-switch restart takes no start (`XL_OFF` writes no count). So the boot's starts are the boot itself (1), the
     restart after `GPU-OFF` is removed (2) and one more GUI restart (3), each on the GPU (`qe-probe` on).
   - The next GUI restart must come up on the software path: `qe-probe` off, the GLD's display log "display: limits: no
     start left", `/var/tmp/xenos-gld-starts` still "BOOT 3", and health PASS.
   - The next cold start (start 4, Aurora) must be on the GPU again, with the count at "BOOT 1" for its own boot.

## 5. The way back

- Stick: the `kboot.conf` from its `.bak` (boot safety protocol, step 4); the default stays `rfsen` throughout.
- Disk: `l2-install.sh remove` (bundle, plug-in, `Configuration.plist` original, conf file, folder time), then
  `verify`.
- Nothing of C-05 is in the default's mkext. A start of the default is the way back at any point.

## 6. Not known yet

1. **Imports (H2), answered in part by the clean G5 build of 2026-12-11** (`~/osx360-build/gpu/m1-src`, the merge tree
   `2eb49de`).
   - The build reproduces the tested binaries byte for byte: XenosGPU `b30f388d…` (b22), XenosAccel `2b786aec…`
     (queue 51's), XenonPlatform `b8b590fa…` (the default's). No compiler helpers.
   - XenosAccel: 0 imports outside the boot set.
   - **XenosGPU: 2 outside that list, `_ev_try_lock` and `_ev_unlock`**, the shared cursor lock
     (`XenosGPU_Pointer.cpp`, lines 284, 535, 599 and 637).
   - **How that was established, and what it really shows** (correction, 10:35 the same day): the check compared
     XenosGPU's `nm -u` with `tools/gpu/main6-boot-imports.txt`. That list is the union of the imports of the `main6`
     profile's kexts (2026-11-25), not of the booting archive.
     - The booting archive is the default's `XRSN.MKE` (`92025222…`, unpacked on the G5 in
       `~/osx360-build/gpu/fbswitch/xrsn`). It holds 8 kexts: Apple's IOGraphicsFamily and our seven.
     - IOGraphicsFamily imports both symbols (`nm -u`); none of our seven does.
     - So the rule's words ("no kernel symbol import that no kext in the booting mkext already imports") do not forbid
       the two.
   - **What stays open:** IOGraphicsFamily declares the KPI libraries (`com.apple.kpi.iokit`, `.libkern`, `.mach`,
     `.unsupported`, 8.0.0). XenosGPU declares `com.apple.kernel.iokit` and `.libkern` 1.1 and `com.apple.kpi.bsd`.
     Whether the boot's linker resolves the two through XenosGPU's own libraries is [U]: XenonPlatform's `_copyin` failed
     at boot even with a KPI dependency declared (`XenonPE_Patcher.cpp`, line 179).
   - **b23 removes the question:** XenosGPU's own copy of the lock (`XenosGPU/src/XenosSharedLock.h`), so it imports
     neither symbol. The copy uses the same instructions on the same word as WindowServer's side; xnu-792.24.17
     `iokit/IOKit/ppc/IOSharedLockImp.h` is the reference read.
   - Tested on the G5 against the system's own lock, with a broken take as the positive control
     (`tools/gpu/shared-lock-test.c`).
   - That is a XenosGPU change (b23) and needs its own hardware run before C-05 uses it.
2. Whether XenosGPU's start during the boot, before WindowServer and while the boot console's framebuffer is in use,
   behaves as its start by hand after the desktop. In particular: the EDRAM training's timing, and the framebuffer handed
   over to IOFramebuffer. Only the first start can show it. Criterion 1 judges it, and the boot log keeps the lines.
3. Whether `/var/tmp` survives a restart on Tiger (it matters for the crash guard only through the boot time, which the
   design already keys on).
4. Which cap goes into the permanent line: 480,000 if queue 51 passes, otherwise 300,000.

### 6.2 H3 under way (2026-12-11 12:37)

- **The tool:** `tools/gpu/mkext_add.py` (f8fa4be) adds kexts to a copy of an archive and keeps the old ones byte-identical.
  - Host try: `XRSN.MKE` + b23 + XenosAccel gives 485,152 bytes and 10 kexts, with the 8 old kexts identical stored and decoded.
  - That is the largest archive yet: `XPSR.MKE` was 444,832 bytes and `XFS1.MKE` is 462,976. The lead (12-11): `XH22.MKE` and `XH23.MKE` (505,248 bytes) booted today, so this size is within what the firmware has loaded.
- **XenosAccel's keys** go into its personality before `IOMatchCategory` as `<true/>`, the same text edit `gpu-dev.sh load` makes on the Xbox.
  - The 8 keys: `XenosAccelPublish`, `PlugIn`, `Revision`, `Surface`, `SurfaceShape`, `SurfaceQuery`, `LogGLD`, `Caps`.
  - XenosGPU's own plist already carries `XenosGPUEdramInit` true.
- **[U] `OSBundleRequired`:** neither XenosGPU nor XenosAccel declares it.
  - In `XRSN.MKE`, XenonPCI, Platform, SATA and SMC say `Root`, XenonEthernet `Network-Root`, XenonFramebufferTest `Console`, IOGraphicsFamily `Safe Boot`. **XenonAudio has none**, and audio works on every start.
  - So a kext in the stick's archive likely loads by matching without the key. That holds only if XenonAudio is not also in `/System/Library/Extensions`, which is to be checked with one look.
  - If it is there, l2a's two plists get `OSBundleRequired` `Root` (as XenonPlatform), and that change is named in the archive's record.

### 6.3 H3: the archive built (12:40)

- **`XL2A.MKE` `852dac4bf0d01aec4afc99c5d3f0bc97`, 485,248 bytes, 10 kexts.** Built by `tools/gpu/l2a-build.sh`; two builds gave the same bytes.
  - XenosGPU b23 `d4c6b686` (plist `0767ea63…`, with `XenosGPUEdramInit`).
  - XenosAccel `2b786aec` (plist `9b9abc70…`, with the 8 keys).
  - The 8 kexts of `XRSN.MKE` kept.
- **The G5's `mkextunpack`:** the 8 old kexts are byte-identical to `XRSN.MKE`'s unpack (binaries and plists), and the two added match their files.
- **`OSBundleRequired` settled:** `XenonAudio.kext` is not in `/System/Library/Extensions` on the Xbox (a look at 12:39 on `fsw1`), and it loads from the stick's archive without the key. So the two added kexts need none.
- **Still to do before staging:**
  - Tiger's `mkextunpack` and the no-load link check of both added kexts (the mkext composition rule), at the next free desk.
  - `L2A.ELF` from `firmware`: `RFSEN.ELF` with the archive name `XL2A.MKE` (the lead orders it).
  - H5, the run sheet.

## 7. H5: the sitting's run sheet (12:43, a draft for the lead)

All console steps need the owner's go. The lead stages the stick; `gpu` holds the desk for its own steps. One processor
throughout.

**Before the sitting (host lane, done or to do):**
- `XL2A.MKE` `852dac4b…` built (6.3). **Tiger's checks PASS, 2026-12-11 13:54** on `rfsen` 13:49:47 (cache boot, nothing loaded): `mkextunpack` of `XL2A.MKE` against the stick's `XRSN.MKE` `92025222…`, the 8 kexts byte-identical (binaries and plists); XenosGPU `d4c6b686…` plist `0767ea63…`, XenosAccel `2b786aec…` plist `9b9abc70…`; `kextload -n -t -z` valid for both; the no-load link `kextload -n -z -a …` (33 loaded kexts' addresses from `kextstat`, the kext's own pretend address) exit 0 for both, symbol files written; no Xenos kext loaded after. Queue 57.
- `L2A.ELF` from `firmware`: `RFSEN.ELF` with the archive name `XL2A.MKE`.
- GLD r10: `~/osx360-build/gpu/r10-out/GLDriverXenos-direct` `ebd7cb2c3ca6274bae66e442ab7e0fd4`. The plug-in: `osx360-build/tools-out/null2d/XenosNull2D.plugin` `9ebd189035ec3f384871720f9d1a2270`.
- The configuration line: `direct 2147483647 480000 3 paced cache lazy private pictures alphazero reuse quick`.
  - This is queue 51's run line without the logging words `texlog stagetime`, with 3 starts per boot.

**The sitting:**
1. **On the running default** (base state; `gpu` claims):
   - `l2-install.sh install <GLD r10> ebd7cb2c… <plug-in> 9ebd1890… '<line>'`, then `verify` and `next-boot.sh` (the default's next start uses the cache).
   - Release.
2. **The stick** (the lead, boot safety protocol):
   - `L2A.ELF` and `XL2A.MKE`, the entry `l2a`, `kboot.conf.before-l2a.bak`, checksums.
   - `default=l2a` for the sitting's eject starts, as `fsw1` at 12:35. The default goes back to `rfsen` at the end.
3. **Five starts, each a shutdown on the owner's go:** 1 eject, 2 Aurora, 3 eject, 4 Aurora, 5 eject.
   - After each: the owner logs in. `gpu` claims, runs `tools/gpu/l2-start-check.sh <route> <N>` (criteria 1 to 3), releases, and the owner answers "does the desktop look normal at 1920 x 1080?".
   - Any FAIL stops the sitting (criterion 4): the way back (section 5).
4. **On start 3 (eject), the off switch (criterion 5), correctness (criterion 7) and the guard (criterion 8),** hands off, the pointer at the edge:
   - `sudo touch /Library/OSX360/GPU-OFF`, then `xbox-gui.sh restart`: `qe-probe` off and the GLD's log "off switch" (5, first half).
   - `tools/gpu/l2-scene.sh off`: the tiny scene's GL-off references.
   - `sudo rm /Library/OSX360/GPU-OFF`, then `xbox-gui.sh restart`: `qe-probe` on (5, second half).
   - `tools/gpu/l2-scene.sh on`: the scene against the references (`ws-scene.py`) and one direct check with 0 pixels over 2 (7).
   - `xbox-gui.sh restart` once more: `qe-probe` on (the third counted start).
   - `xbox-gui.sh restart` again: the software path, "display: limits: no start left" (criterion 8). The boot stays on the
     software path until the next cold start, which is start 4.
5. **The default back** (the lead): `default=rfsen`, checksums.
6. **Criterion 6:** a cold eject start of `rfsen` with the install still on the disk.
   - The cache boot (`vm_page_bootstrap` 64,679), `qe-probe` off, XenosGPU and XenosAccel not loaded, health PASS.
   - Then `l2-install.sh remove`, unless the owner keeps level 2 on the disk for the `l2a` entry.

**Open before the sitting (the lead's to weigh):**
- (a) **Criterion 7's tiny scene: answered by `tools/gpu/l2-scene.sh` (`6373126`).** It runs `ws-g3.sh`'s steps without its install, using the off-switch phase for the GL-off references. Dry runs only so far.
- (b) **The archive's size: settled by the lead (message received 12:43).** `XH22.MKE` and `XH23.MKE`, 505,248 bytes each, booted today, so 485,248 bytes is within what this firmware has loaded.
- (c) **The three starts per boot: settled by the lead.** The limit stays at 3, and the guard is tested as criterion 8 on start 3.

### 7.1 What `l2-scene.sh` does not exercise, against the hand-loaded `ws-g3.sh` run (the lead's (a))

The lead asked for `ws-g3.sh --installed`. It is a script of its own (`tools/gpu/l2-scene.sh`), made of `ws-g3.sh`'s steps,
because those steps are mixed with the install, the hand load and the way back in `ws-g3.sh`'s 699 lines. Against queue
51's and 52's runs it leaves out:
- **The driven desktop use:** no `desk-drive` (no five minutes of use, no A-02 scenes, no window-bench). The pointer holds,
  the stale checks and the paced counts come only from the login, the scene and the restarts. Queue 51 and 52 measured
  those with the same XenosGPU and XenosAccel binaries.
- **The log judgement:** no `g3-log.py` over the whole display log ("as direct must leave it"), and no comparison of
  attach answers against the GLD's own log. `l2-start-check.sh` checks the configuration, mode 3, the shown updates and
  "over one refresh" instead.
- **The GPU suite and the heap after the run:** `xbox-health.sh --no-gpu-suite` only. The suite needs the GPU without a
  WindowServer client and is a hand-loaded run's step.
- **The way back:** nothing is unloaded or removed between steps. That is the point of level 2; the way back is
  section 5's.
- **The reference's state:** the GL-off references are taken with the GLD installed but switched off (`GPU-OFF`), not
  with the GLD absent as in `ws-g3.sh`. That the off switch gives the stock path is criterion 5.
- **Different GLD and plists:** the GLD is r10 (the configuration file and the guard), where queue 51 ran r8 with the
  limits file. XenosAccel's eight keys come from its plist in the archive, not from `gpu-dev.sh` at load time.
