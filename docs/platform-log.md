# OSX360 platform log

Non-GPU platform work on Mac OS X 10.4.11 for the Xbox 360 Slim. GPU results stay in the GPU tracker.

## Next step

**23:18 (2026-12-13): the owner's words for tonight's long run (desk note, arrived 23:17:42): "Run a3p. …", to the lead's question about the three processors on `a3p` after the graphics tests. The lead does the stick default, the shutdown, the eject start and `a3p-boot-check.sh`; on its release line: claim, then `OWNER_WORDS=… tools/host/smp6r/a3p-start.sh session-baseline/2026-12-13-a3p/R1 +420` (the scripts are the dry-run versions of `57baa8c`, unchanged; R1 is empty), and the start time to the lead. The `hw26` fallback is not covered by these words. Nothing on the Xbox until then (`gpu` holds it until about 23:40).**

**22:28 (2026-12-13): d29 (`XenonFBRefreshTimingOnChange`) and d30 (`XenonPlatformUUID`) built and host-tested on `platform/leo6-refresh-uuid` (entry "d29 … and d30 … built"); rows 98 and 99 proposed. Free for the long run from now (the lead's line at the end of the evening: `a3p`, row 88a, or the four on `hw26`).**

**22:20 (2026-12-13): Leopard on `lap1` read (entry "Leopard 10.5.8 on `lap1`"). The screen copy is as under Tiger (537.7 against 542 to 549 ms). The stall line is Apple's AppleTyMCEDriver. d28's executable carries XLAV's d26 version string. Mine from the list: the host UUID (IOPlatformUUID published by XenonPE, behind a key) and the refresh line flooding the message buffer; both small, to propose to the lead. Ethernet is `network`'s, memory firmware's and `gpu`'s, audio `audio`'s.**

**21:50 (2026-12-13): Leopard reached the desktop on `lap1` (the owner's desk note 21:46:42; the lead's message). The 20:54 reading held: with the AltiVec emulation, `launchctl` gets past its first message. I sent the lead a read-only command block for SSH (system, our kexts against Apple's families, our driver instances, this boot's kernel lines, XenonPE's keys, network, audio and sensors, what dies, desktop processes, System Profiler) and three console checks if there is no network. Next: read the output with the lead; host only, the claim is the lead's.**

**21:32 (2026-12-13): the owner chose a Leopard try on `lap1` (desk note 21:30:30). I sent the lead what to check: on the Tiger start of `lap1`, the three keys, the "Power tree by nub on" and "AltiVec emulation hook installed" lines, one processor and health. On the Leopard start, a video without a cut; the hook line before "BSD root"; the pass marker (any LaunchDaemon effect: "Jettisoning kernel linker." or the screen leaving text mode); the endings by time from "BSD root": about 30 s + fsck = launchd idle shutdown, about 3 s = PID 1 crash, power-off = fsck halt, panic text, hang. Next: read the video's frames with the lead; no look while its claim is on.**

**21:06 (2026-12-13): the class-code test PASSED (entry "the class-code test PASSED"): both values fill the pane with the same entry; `a` (0x030200) is left loaded by hand until the next restart. Proposed as a later row: the XenonPCI key (off by default) that sets the property at `publishNub`. From 22:00 only the `a3p` run (queue 88a).**

**21:03 (2026-12-13): the class-code test is built and dry-run (entry "the class-code test"); criteria P0 to P5 written. Next: when `gpu` releases (its claim runs until 21:45), claim, then `cc1-run.sh copy`, `pre`, `load b`, `unload`, `load a`; leave the better value loaded for the owner at 22:00 and say so in the release line. Then the `a3p` run (queue 88a).**

**20:54 (2026-12-13): Leopard's E 68 read further (entry "the restart needs no crash"): with AltiVec hidden, launchctl's SIGILL leaves PID 1 idle and its 30 s idle timeout reboots; the fix is `altivec`'s. Reading stops here (the lead: until 21:40). From 22:00 only the `a3p` run (queue 88a).**

**20:49 (2026-12-13): the graphics pane read (entry "what empties System Profiler's graphics pane"): the reporter skips a display-class PCI device whose class-code is exactly 0x038000, and `xenos@2` has that value; the IONDRVDevice tests are details. Smallest change: the class-code property (0x030000 or 0x030200) set by XenonPCI behind a key; not built, waits for the lead. From 22:00 only the `a3p` run (queue 88a).**

**20:44 (2026-12-13): the IODTNVRAM question answered (entry "why `ioreg -l` stops at `options`"): no controller, so no variables; the smallest fix is a RAM image behind a key (designed, not built); the graphics pane does not depend on it. Next: from 22:00 only the `a3p` run (queue 88a); building the NVRAM image only on the lead's word.**

**20:01 (2026-12-13): paused until 22:00 at the lead's word (the budget; `gpu` has priority tonight). From 22:00 only the `a3p` run (queue 88). Waits for another day: the lead's question on gpu's note of 19:26 (`coordination/notes/platform.md`): what IODTNVRAM needs to hand out its properties without NVRAM, and whether SPDisplaysReporter walks that node; not read yet. Leopard's next step waits too.**

**19:58 (2026-12-13): I1 built (entry "I1 built"): XenonPlatform 0.0.5d25 (`platform/hw1-hangwatch` `3f2edc9`), `XI1.MKE` `4820a562…` (G5 `osx360-build/platform/i1-mkext/`), `next12.sh` dry-run in 15 cases; the devices go to PIR 3. Not run.** Next: Tiger's checks and the ELF at a free desk (the lead, `firmware`); the run on another night with the owner's own words. Tonight the `a3p` sitting if the owner takes it.

**19:24 (2026-12-13): the hang's cause: I1 proposed (entry "the hang's cause, next test proposed: I1"): move every device interrupt from PIR 0 to PIR 2 at run time, then the five under the storm; the holder's core tells H-dev (the device load on a core with both threads in Tiger) from H-core0. Nothing built; it waits for the lead's word.** Next: build I1 (XenonPlatform 0.0.5d25) on the lead's word; at 22:00 the `a3p` sitting if the owner takes it.

**19:20 (2026-12-13): the 22:00 sheet for `a3p` is written (entry "`a3p` for 22:00"): `a3p-boot-check.sh` (B1 to B5, dry-run in five cases), the run's command line, what a photo must show.** The run is not decided: the owner's words at about 22:00. Next: the hang's cause (host only) until then.

**19:17 (2026-12-13): Leopard's E 68 read (entry "Leopard's E 68 read"): most likely a software reboot (the first run's "Continue" is most likely the kernel's "continuing" in `proc_shutdown`; `launchd` reboots after its own crash; a panic would hang instead), and E 68 from the console's own start with the Leopard disk attached; nothing built (Leopard parked).** Next: the 22:00 sitting for `a3p` (queue 83) if the lead and the owner take it; tonight's long run by `a3p-start.sh` or `night4b.sh` on the owner's words.

**19:11 (2026-12-13): `a3p` ready for the 22:00 sitting: `XA3P.MKE` `67243c9d…` (the default `au11` with XenonPE's mask 0x15: PIR 0, 2, 4 from the boot; plist only, executable the default's own; decision 34, the G5's and Tiger's `mkextunpack` PASS) and `a3p-start.sh` (dry-run: guards, end, hang). PIR 0, 2, 4 cannot run on `hw26` (its observer holds PIR 4).** Recommended for tonight: the a3p run; D24g by `night4b.sh` stays ready (fallback, or another night). Next: `A3P.ELF` from `firmware` and the staging by the lead with the owner; the boot check, then `a3p-start.sh` on the owner's words. Meanwhile, host only: the hang's cause; Leopard's E 68 (reading only).

**11:22 (2026-12-13): L of queue 74 ran on `lgp1` (11:14): Leopard found and mounted its root ("BSD root: disk2s3"), the power-tree fix shown; then the console's own E 68 screen, cause not known. Leopard parked on the owner's 11:20:38 note; `lap1` not tried.** Next: tonight D24g by `night4b.sh` on a fresh `hw26` boot, on the owner's words; after 19:00, host only, when the budget allows: what could reset the machine right after the root mount under 10.5.8 (AltiVec hidden), and what the next archive should log.

**11:09 (2026-12-13): T2 of queue 74 PASS by the lead's run (power plane `usb@4/5(,1)` → OHCI/EHCI; no hub line in Tiger's plane); L (the Leopard disk on `lgp1`) started 11:08:52, the photo's text comes from the lead.** Next: read L's photo text against L1 to L4 (queue 74); if Leopard still stops at the root device, check whether the EHCI's power state reaches On (the hub child's pull); `lap1` only after `lgp1`'s L. Tonight D24g by `night4b.sh` on a fresh `hw26` boot, on the owner's words.

**09:00 (2026-12-13): Tiger's checks of `XLGP.MKE` and `XLAP.MKE` PASS (08:57:51, `lgx1`); desk released 08:58:02; `night4b.sh` dry-run behind a fake ssh (STOP, clean end, key guard, O1 guard)** (entry "Tiger's checks of `XLGP.MKE` and `XLAP.MKE` PASS"). Next, on the lead's word and the owner's: queue 74 (T2 with `lgp1` and the Tiger SSD; L with `lgp1`, then `lap1`; `LGP1.ELF` and `LAP1.ELF` from `firmware`); tonight D24g by `night4b.sh` on a fresh `hw26` boot.

**08:56 (2026-12-13): the power tree by nub built** (entry "the power tree by nub built"): `XLGP.MKE` `99ad2042…` (from `XLGR.MKE`, d27) and `XLAP.MKE` `2d0e31bd…` (from `XLAV.MKE`, d28), key on; host checks PASS; T1 PASS (Tiger's plane flat). Queue 74 proposed (names `lgp1`/`LGP1.ELF`, `lap1`/`LAP1.ELF`). Next, on the lead's word: Tiger's checks (`pmt-tiger-check.sh`, under my claim, one processor); then T2 and L in a sitting. Tonight: `night4b.sh` (D24g, the four without PIR 1, 420 min) waits for the owner's words and its dry run.

**08:44 (2026-12-13): Leopard's root-disk stop read** (entry "Leopard's stop at \"Still waiting for root device\""). The base platform expert hangs every power-managed object under the root domain, so the EHCI is never held On by its root hub. The fix proposed: XenonPE overrides `PMRegisterDevice` (key `XenonPMTreeByNub`, off by default; `_gIOPowerPlane` resolved at run time), criteria H1, H2, T1, T2 and L written, nothing built. Next, on the lead's word: build it (branch from the archive the next Leopard start uses), H1 and H2; T1 at the next Tiger look.

**08:19 (2026-12-13): queue 71 PASS** (entry "queue 71 (part D) on `rfsen`"). TSCR `0x001D0000` and TTR `0x1000` on all six threads: the forward-progress timer is on, the same on every core, so this lead is dropped as written. CTRL and TSRR confirm that core 0 = PIR 0 + PIR 1. Desk released 08:17:33. Next: the next night's run on the owner's words (my recommendation: the four without PIR 1; then `hw27`).

**06:48 (2026-12-13): E47's photos decoded; Tiger's checks of `XH27.MKE` PASS (06:46:17); desk released 06:46:28** (entry "E47's photos decoded"). Holder PIR 1 at place 8, stage 3. PIR 2 ran the watch for at least 52 checks while four stood. No pre-scan in any of the 32 samples. Next: my recommendation for the next night is a third long run of the four without PIR 1 (PIR 0, 2, 3, 5), then `hw27`. Queue 71 and `hw27` wait for the owner's words.

**02:18 (2026-12-13): the pre-scan test is prepared** (entry "the pre-scan test prepared"): `XH27.MKE` `ee805c6d…` (only `XenonPmapFastScan` false, decision 34 checked, every executable byte-identical on the G5), `e15p.sh`/`next11.sh` dry-run behind a fake ssh, `xh27-tiger-check.sh` with `--dry` PASS, and the criteria and the owner's question written before any run. `HW27.ELF` is `firmware`'s: one byte from `HW26.ELF` (expected `fe06f3e2…`). Queue 72 holds the console part. Next, in the morning: the photo decode, then Tiger's check of `XH27.MKE` and queue 71 on the first one-processor boot, with the claim still mine.

**02:10 (2026-12-13): E47 hung after 113.3 minutes** (the five with B from 00:14:31, the last answer at 02:07:49; the network too; the watch fired nothing). By the criteria it is not shown either way (6.4 % if B did nothing; A gave 279.4). The claim stays with platform, and nothing is done to the Xbox until the owner's photo of the bottom rows. Next: decode the photo, then the power cycle and `stick-hw26.sh restore` (the lead's, on the owner's go). Then queue 71 on `rfsen`, and the pre-scan test (`hw27`) to build in the day.

**00:40 (2026-12-13): host work during E47 done:** XenonSMPProbe 0.0.6d2 (the SPR read by XenonPlatform's mailbox loop) is built and passed the host checks. Queue 71 is proposed with criteria, `q71-spr.sh` passed its dry and stub runs, and the pre-scan test's recipe and two morning lines are written (entry "XenonSMPProbe 0.0.6d2…"). Next: E47's end. Then queue 71 on the next `rfsen` boot with the owner at the console; the pre-scan test only after B's result.

**00:23 (2026-12-13): part E is running:** `e47.sh`, the five since 00:14:31 on the fresh `hw26` boot of 00:09:28, until 07:14:26 at the latest or a STOP. Next: read the end. After a hang, wait for the owner's photo and decode it as for D24s. After a clean end, judge it against the criteria of 2026-12-11 23:41 and check the release.

**22:44 (2026-12-12): part E put to the lead for the owner at about 23:35: `e47.sh` unchanged (`c5a2079e…`). Stub dry run 22:41 on today's files (NO_ARM=0): O6 PASS for 47, O4, O1, O2 (1.002) and O3 PASS, r3-start +420.**
- Tonight's photo findings do not change the run. Each is one observation and has no run ready tonight.
- The dcbz pre-scan (`XenonPmapFastScan`, true in `hw26`'s and `XRSN.MKE`'s plist) is a candidate for a later test with the key off. That needs a new mkext.
- Next: `e47.sh` only on the owner's own words passed on by the lead, after `stick-hw26.sh default` (kboot.conf `17c68322…`) and a fresh `hw26` start.

**21:17 (2026-12-12): on `rfsen` (boot 21:07:29): `XLGR.MKE` and `XLAV.MKE` Tiger checks PASS; part D not done (the probe wants `b .` at 0x60; today's firmware has the mailbox loop), nothing read; HEALTH PASS 21:16:19; desk released 21:16:45** (entry "on `rfsen` (boot 21:07:29)").
- Next: part D's probe for the mailbox loop (host lane) on the lead's word; part E only on the owner's own words.

**21:14 (2026-12-12): D24s's photo decoded (entry "D24s's photo"): PIR 0, place 8, stage 3, the fifth core 0 holder; PIR 0 and PIR 1 were in the idle spin at the last check; nothing more to photograph (told the lead 21:10).**
- Next, on the lead's word after the owner's power cycle and the eject start of `rfsen`: under the claim on one processor, the Tiger checks of `XLGR.MKE` and `XLAV.MKE`, then part D (queue 64), health, release.

**14:48 (2026-12-12): `XLAV.MKE` (`0a6a3b28…`) is built and composed (entry "(b) `XLAV.MKE`"); host test PASS; Tiger's checks for both archives wait for tonight's first `rfsen` boot.**
- Branch `platform/leo3-avhook` `210416d`, XenonPlatform 0.0.5d26 `27d3504b…`.
- Scripts: `xlgr-tiger-check.sh` `1d48d0e8…` and `xlav-tiger-check.sh` `ea93d8f5…`.
- The Xbox still stands from D24s's hang for the owner's photo.

**14:38 (2026-12-12): D24s HANG: PIR 0, 1, 2, 3 (parts 15) hung after 316.3 min (entry "D24s"); the Xbox stands untouched for the owner's photo; E47a is off.**
- platform keeps the claim. `XLGR.MKE`'s Tiger checks wait for tonight's first `rfsen` boot.
- Next: the photo's holder, place and stage into the D24s entry. Then (b) on the host. The night's `e47.sh` on the owner's words.

**14:28 (2026-12-12): `XLGR.MKE` (`7b2a861a…`) is built and composed (entry "(a) `XLGR.MKE`"); Tiger's checks wait for D24s's park.**
- Branch `platform/leo1-grade` `dd4e68a`, XenonPlatform 0.0.5d25 `5fbec098…`.
- Tiger's checks: `xlgr-tiger-check.sh` `1d48d0e8…`, after the park and health, before the release.
- (b) after E47a's start.

**14:23 (2026-12-12): L2 done (entry "L2"): no Leopard start reaches user space with today's XenonPlatform.**
- The `grade_binary` route refuses launchd's only PowerPC slice, `ppc7400`.
- d11's hook reads Tiger's thread offsets.
- Proposed (not built): (a) route `grade_binary` on Tiger only, (b) the hook's offsets from `vec_switch`. Both wait for the lead's word.

**13:44 (2026-12-12): E47a's criteria written (entry "E47a"); the run waits for D24s's end and the lead's word**.
- The owner's "Yes, run it" (desk note 13:42) covers one run on the running `hw26` boot after D24s: PIR 0, 1, 2, 3, 5, B (parts 47), up to 240 min or the owner's word. Runner `e47a.sh` `1ec26b50…`, stub-dry-run 13:43:41.
- D24s still running, no STOP (ends 15:04:46). gpu's disturbed windows (12:48:40 to 12:49:40, about 12:50:20 to 12:50:50) are marked in `D24s/DISTURBED.txt`; the run's records show no trace.
- Ready, not run: part D `session-baseline/2026-12-12-afternoon/q64/q64-spr.sh` `45ee1140…` (now in the evening); the night's `e47.sh` `c5a2079e…`.

**12:54 (2026-12-12): L1's additions done (the lead's three points of 12:48; entry "L1", section "Additions to item 5"); D24s still running, no STOP**.
- The commpage: Tiger's and Leopard's routine tables, capability code and processor table are identical, so every slot gets a routine [read]. The one `start.s` difference, an extra HID0 bit cleared on the 64-bit start path, goes to the firmware thread: what it does on Xenon is unknown.
- Tiger's IOGraphicsFamily 1.4.2 (byte-identical to `XRSN.MKE`'s, read in place on the G5) links on 10.5.8, and XenonFramebufferTest links against it. The verbose text needs neither: XenonPlatform's own timer copies the console to the screen.
- IOPCIFamily 2.6: XenonPCI's object layout holds. The new run-time parts (capability walk, Leopard's USB host drivers on our nubs) are the most likely place for a stop once linking has passed [inferred].
- Next: D24s to its end (15:04:46) or a STOP, then park, health and release; part D (queue 64) ready for about 15:25; part E proposal after D24s.

**12:45 (2026-12-12): L1 done: Leopard's own link check on the G5 (10.5.8) links all seven kexts of `XRSN.MKE`, against a control that fails as it should (entry "L1: Leopard's own link check"); D24s still running, no STOP**.
- The three open points from `cdba98f` are settled. The six names are in `kernel.6.0` (four, as indirect symbols; my 08:0x search missed those) or in kpi.bsd (two). `setAggressiveness` and the pad slots are filled by the patcher. XenonFramebufferTest's mixed dependencies give one warning and link.
- No change is needed in XenonPlatform, XenonPCI or XenonSMC, so no candidate branch. Notes are written for gpu, audio and network.
- Next: D24s to its end (15:04:46) or a STOP; then park, health and release. The SPR read (queue row 64) waits for the moment the lead names.

**09:20 (2026-12-12): D24s is running: PIR 0, 1, 2, 3 on `hw26` (boot 09:13:50 by the owner's eject, cache boot), parts 15, the quick load, up to 345 min; the four RUNNING at 09:19:50**.
- The owner's words: "Yes, run it" (desk note 09:07, to the lead's question for processors 0, 1, 2 and 3 on `hw26` for up to 5 h 45 min). Claimed 09:16:10, announced 09:16:17, started 5 s later; `sep4.sh` `6458b1c4…`, `NO_ARM=0`. O6, O4, O1 and O2 PASS.
- The criteria (entry "the owner's next decision", written before the run): a hang within about 34 min points to PIR 1 (1 % against the five's base); 345 min clean points to the processor count; a hang in between decides nothing. After a hang nothing is done to the Xbox: the owner's photo first. A clean end: park, health, release; no shutdown.

**08:35 (2026-12-12): the lead's three reading questions answered (entry "what can hold `ptesync`"); XenonSMPProbe 0.0.6d1 built and pushed (3f7cb44), not loaded**.
- 2a: of the queues `ptesync` waits for, only the bus completion of the holder's own `tlbie` and `tlbsync` depends on anything outside core 0; the sibling can enter only through core 0's own snoop of that `tlbie` [guess]. The handbook does not describe it.
- 2b: the observer stood 56 to 80 s after the stop (six hangs), not one fixed time. Nothing in our code or Tiger's ends it. The handbook names checkstops and watchdog timeouts without a time.
- 2c: the table is in the entry. The sibling's last decrementer was in the stop pass every time (D24n: 1 ms from the holder's).
- Waiting: D24s (queue row 63) on the owner's own words; then the read (row 64) at the moment the lead names.

**08:20 (2026-12-12): the forward-progress timer read and a proposal written (entry "the forward-progress timer"); nothing loaded**.
- XeLL's `init_regs` sets TSCR `0x001D0000` (FPCF on) and TTR `0x1000` on every thread, and core 0 very probably got them too. The handbook says a thread held at `ptesync` stops its sibling too, so the timer cannot act there.
- The read of TSCR, TTR, CTRL, TSRL and TSRR on all six threads (XenonSMPProbe, a second SPR set) waits for the lead's reading. It comes after D24s, on a default `rfsen` boot, with the owner reachable (an unimplemented SPR would panic).

**08:11 (2026-12-12): the separating run (D24s: PIR 0, 1, 2, 3, parts 15, up to 345 min) is prepared and dry-run; not started. The Leopard question is answered (entry "the Leopard try")**.
- The runner: `session-baseline/2026-12-10-evening/sep4.sh` `6458b1c4…` (night4.sh with PIR 1, 2, 3; MAINMIN 345; `NO_ARM` from the environment). It passed two dry runs at 08:01:39 (fresh boot) and 08:02:07 (`NO_ARM=1`, the present boot), with O3 PASS.
- Told the lead: for the record it needs a fresh `hw26` boot. All three base hangs started within about 6 min of a fresh boot. On the present, 8-hour-old boot only a hang would count.
- It waits for the owner's own words for PIR 0, 1, 2, 3, quoted by the lead with the time.

**07:54 (2026-12-12): D24f ran clean: PIR 0, 2, 3, 5 on `hw26`, parts 15, 480 min, no hang. The total without PIR 1 is now 643.2 min clean (0.32 % against the five's base). Health PASS 07:54:00; desk released 07:54:11 with `hw26` up on one processor** (entry "D24f on `hw26`").
- For the owner, through the lead: the run that separates PIR 1 from the processor count is PIR 0, 1, 2, 3 with parts 15, with its criteria written in that entry. Switch B with the five (Option 1) stays open.
- Nothing is prepared or dry-run for either; both wait for the lead's word. Base state needs a shutdown and an eject start.

**23:45 (2026-12-11): D24a's photo read (PIR 0, place 8, stage 3; no record because logical 5 stopped within one check); the desk released 23:44:04 (fresh `rfsen` boot 23:43:18); `night4.sh` (`0876f7e9…`, D24f: PIR 0, 2, 3, 5, parts 15, 480 min) dry-run** (entry "D24a's photo").
- Waits for the lead's release that names the owner's words for D24f; then claim, announce, 5 s, start; one silent watch. O3's check-side FAIL is expected and stops nothing.

**14:38 (2026-12-11): d24 built and the runner dry-run; not run** (entry "d24, parts A and B").
- `XH26.MKE` `08f47253…`; the ELF and Tiger's checks are the lead's.
- The run (`d24run.sh`): T11's set, leg A with A on for 60 min, then leg B with A off on the same boot. It needs the owner's own words for its processors.

**14:04 (2026-12-11): T12 prepared and dry-run; it starts on the lead's release after the `hw23` start** (entry "T12 on `hw23`, criteria").
- Leg 1 is PIR 0, 2, 3 for 40 min; leg 2, only without a hang, is 0, 2, 3, 5 for up to 360 min.
- The owner's words: 13:57.

**14:01 (2026-12-11): E1 and E2 prepared, not run** (entry "the next multicore test").
- E1 is PIR 0, 2, 3, 5 (core 0 alone); E2 is PIR 0, 1, 2, 3 (core 0's pair). Both on `hw23` under the storm, 40 min each.
- `next7e.sh` `2e058e2c`, `storm-after4.sh` `9c386ace`, dry-run PASS. No build.
- Running needs the owner's own words for each run's processors.

**13:56 (2026-12-11): T11's photo read** (entry "T11's photo read").
- PIR 0 holds the TLB lock at stage 3 of place 8, so it stands at `ptesync`.
- Place 8 is an unnamed 64-bit PTE-invalidate subroutine (0xa2d40) with 11 callers, not `hw_protect_gv` itself.
- `vm_page_queue_lock` is owned by thread 0x00f88340 (whose: unknown).
- Kind-1 signals reached PIR 0 and PIR 1 in the stop pass (`pmap_unnest` the likely sender).
- The options (a) to (e) are with the lead. Mine: (c) PIR 0, 2, 3 (or 0, 2, 3, 5) under the storm on `hw23`, with (d) `kextstat` at the start. The desk was released at 13:48.

**13:44 (2026-12-11): T11 on `hw23`: five processors (PIR 0 1 2 3 5) under the quick load hung after about 4.6 minutes (STOP 13:42:27, the last ping 13:41:57). Nothing done to the Xbox; the screen stands for the owner's photo** (entry "T11").
- The desk is held by platform until the lead or the owner says the photo is taken.
- Next: read the photo's row 0 with the `PerProcTable` in the entry. Then d23 (`XH25.MKE`) on the owner's words.

**11:51 (2026-12-11): T10 on `hw23`: no hang in 120 minutes with PIR 0, 2, 1 under the quick load (3,533 bursts, Fires 0, ping gap max 1.00 s); HEALTH PASS; the desk released at 11:50:11** (entry "T10").
- Ready for this evening, the owner's choice: six on `hw24` (`XH24.MKE` `c30ae617`, `next8.sh` `a3f6492c`) or five on `hw23` (`next7d.sh` `236bd271`).
- After that, the split builds A to D, if the lead orders them.

**09:23 (2026-12-11): T9 on `hw23` (the lock marks): no hang in 20 minutes with PIR 0, 2, 1 under the quick load (595 bursts, Fires 0); O1, O2 (1.64/1.65 s), O3, O4 PASS; HEALTH PASS; the desk released at 09:22:13** (entry "T9").
- The Xbox is on `hw23`, one processor; the lead restores the default to `rfsen`.
- Next is the lead's call: repeat T9 (the marks on), or a control with the marks off (`hw22`), to tell a change of timing from luck.

**08:55 (2026-12-11): d22 built, not run. The lock marks (per_proc | place << 4 | stage at the four 64-bit places, 2 stores more per take) in `XH23.MKE` `d7870b03…` (G5 `hw23-mkext/`, with `MD5SUMS`); host test, `lm-check.py` and the mode check PASS; two clean builds `f74d72c5…`, imports as `hw22`; the free bytes zero on a running Xbox; `next7c.sh` dry-run** (entry "d22").
- **Next, the lead's:**
  - `HW23.ELF`, and a sitting to stage `hw23` (Tiger's `mkextunpack` and the link check first);
  - the owner's words for a run: one processor first (O4, O2's cost), then three under the storm with `NO_ARM=0 next7c.sh`.

**08:25 (2026-12-11): T8b's photo read: the holder is PIR 0 (L = its per_proc), coming from user mode; no signal unanswered; PIR 2 in the screen copy, PIR 1 in our idle routine (base 0x1806b000 inferred); step 5's free memory found (0xcf4 bytes at the end of the kernel's `__TEXT`, 0x36030c to 0x361000); the desk released 08:06** (entry "T8b's photo").
- **Next, the lead takes to the owner:**
  - (b) PIR 0, 2, 3, to tell "the holder must be PIR 0" from "the holder needs a running sibling": the owner's words, `hw22` again, observer on PIR 4 or 5, no build;
  - (c) step 5's marks: about 200 lines, one host block, key off by default; not built.

**08:05 (2026-12-11): T8b hung. PIR 0, 2, 1 under the storm on `hw22` with the lock owner patch (8 of 8) and the screen saver running: STOP at 08:02:14, about 5.2 minutes with three; the last ping 08:01:45, the last burst B154 at 08:01:40. Nothing done to the Xbox; the desk held by platform** (entry "T8b on `hw22`").
- **Next:** read the photos for row 0's `L` and `h` (this boot's `PerProcTable` is in the entry "T8 on `hw22` not started"). The power cycle is the owner's; it boots `rfsen`. After it: confirm SSH, WindowServer, Finder and Dock, then release.

**07:48 (2026-12-11): T8 not started: O1 FAIL (passes +25) because ScreenSaverEngine started at 07:43:41 and takes 35 to 47 % of Tiger's processor (perl 7.8 s against 1.6 s); nothing started; the desk held by platform; the observer armed on PIR 4** (entry "T8 on `hw22` not started").
- **Next:** the lead's word on the screen saver and a rerun.

**07:41 (2026-12-11): K2 on `hw22` in the lead's order: L0b and L0c see; L5 (3 + 4 + 5) and L2 (3 + 4) HOLD, lost 0 and inside 0 in 402.7 and 268.4 million takes; L1, L3, L4 (one core) recorded; O2 1.013; HEALTH PASS 07:39:43; released 07:39:49** (entry "K2 on `hw22`").
- Across cores, Tiger's take holds in real mode. On one core the siblings' stores clear each other's reservations nearly always (the fails), but a rare double take there is not visible to this test.
- **Next (the lead's call):** d22 with the owner word for one core; the stick's default back by the lead.

**07:28 (2026-12-11): K1 on `hw22`: the control on one core (L0a, PIR 4 + 5, lock broken) lost 0, so the series stopped as written; across two cores (L0b) it lost 6,055,727; Tiger fine (Fires 0, HEALTH PASS 07:27:12); released 07:27:20** (entry "K1 on `hw22`").
- The lock owner patch applied on `hw22` for the first time (8 of 8), and Tiger ran on it.
- On one core, Tiger's barriers serialise the two threads [inferred from handbook 18964 and L0a]. So a lost-update test cannot see a double take there.
- **Next (the lead's call):**
  - d22 with an owner word (stored after the take, checked before the release), plus the same control first;
  - or L0b and L2 now (two cores), on the owner's words.
  - The stick's default is the lead's.

**06:08 (2026-12-11): d21 with the control (the lead's request): `XH22.MKE` `f4bc6024…` replaces `a7bf39a9…`; `next8.sh` `65550369` runs L0a and L0b (the lock broken on purpose) first and stops if they lose nothing** (entry "d21", sub-entry "The control and the inside word").
- `9135713`. On the G5 the control lost 5,530,159 and 24,467, and the real lock lost 0.
- L1 to L5 at 2^27 per thread: at most about 29 min.
- **Next:** the lead stages `XH22.MKE`, `HW22.ELF` and `~/xhwbeat-d21`. Then the series runs on the owner's words.

**05:52 (2026-12-11): d21 built (host lane, the lead's order after 05:29): `XH22.MKE` `a7bf39a9…` for `hw22`, `XH22N.MKE` `a2f25da7…` without the lock owner; the runner `next8.sh` dry-run; nothing on the Xbox** (entry "d21, test (C)").
- `387465c` on `platform/hw1-hangwatch`. Two clean G5 builds `d98dd80c…`, 502 imports as d20. The host test, the mode check and `lt-check.py` (our words against Tiger's) pass.
- The same loop on the G5 lost 0 in 2 × 2^24 takes in all four arrangements.
- **Next:**
  - the lead: `HW22.ELF`, the staging of `XH22.MKE` (or `XH22N.MKE`) and `~/xhwbeat-d21`, on the owner's words;
  - then the series L1 to L5 by the entry's run sheet, on the owner's words, Tiger on one processor;
  - the fix design is written for the case one core loses and two cores do not. Nothing is built for it.
- 05:5x additions (sub-entry "The lead's two messages after the build"): the lock owner key on, as the lead decided; S0 names the patch result and runs either way (`next8.sh` `435b3d2e`); `next7.sh` expects d21 (`ff3f918d`); Tiger's granule 0x5180 holds the lock alone; a ninth take in `cacheInit` (0xaf73c, stores 0x80 or 0x400) is outside the matcher.

**05:27 (2026-12-11): T7's photo read (entry "T7", the lead's four questions)** [host lane].
- No signal was pending at the stop. The last signals were all AST checks; cpu 1 sent them to cpu 0 and cpu 2 in the stop pass.
- PIR 1 had left `hw_rem_map`'s interrupts-off section about four decrementers before its last.
- `w` does not exclude a `sync`, the `mftb` wait, or the first 32 stores and 2 flushes of `a`'s glyph.
- The double-take chain fits all three results. Tiger's take is its ordinary sequence except that it runs in real mode [unknown there].
- **Next:** the lead names d21's content. I propose the matcher fix, O3 expecting `0 1 2`, and test (C): the real-mode take on PIR 4+5 against PIR 3+4, Tiger on one processor. Nothing is built.

**05:17 (2026-12-11): T7 on `hw21` hung after about 14.7 min with PIR 0, 1, 2 (last ping 05:16:20); the observer saw all three before; the lock owner's patch refused all eight places (my bug, fixed in `76071af`, not built)** (entry "T7").
- **Next:**
  - read P1 to P3 when the lead sends them: n, the phase cell, L/h, and the three slots' d, s, k and samples, against d19's table and the d20 additions;
  - then, if the lead wants the holder named, d21 = d20 + `76071af` (build, archive, O3 expecting `0 1 2`).

**22:04 (2026-12-10): d20 built (host lane, the lead's order of 21:42): `XH21.MKE` `c979be92…` for `hw21`, the runner `next7.sh` dry-run; nothing on the Xbox** (entry "d20").
- `9c45116` on `platform/hw1-hangwatch`. Two clean G5 builds `f8b6028b…`, 502 imports as d19, host test PASS, mode check PASS.
- The repairs: names at boot, the live row at 672, three slots picked up as they start, phase cells. The holder of 0x5180 named by `mfsprg rD,0` at all eight take places (proof table in the entry), key `XenonHangWatchLockOwner`, on in `hw21`.
- **Next:**
  - the lead: `HW21.ELF`, the staging, C1, on the owner's words;
  - the sitting by section 7 of the entry, on another day;
  - step 5 (where the holder stands) is designed only. Its first task is finding free real-mode memory near the kernel text.

**21:37 (2026-12-10): T6b's photos answered (entry "T6b's photos: the lead's six questions"); the desk released at 21:31:57; nothing built.**
- The lock at 0x5180 holds 1, so its holder came from `hw_rem_map`, `handlePF` or `hw_protect_gv` (64-bit paths). Between take and release there are only `tlbie`, `eieio`, `tlbsync`, `ptesync`.
- The blank live row is a d19 defect: the live row is drawn at the observer's row 0.
- `s` = 1: a SIGP from logical processor 1 was handled by cpu 0 at pass 0x209c.
- **Next:**
  - the fourth photo: P3 is the standing state (the owner, 21:33). Read at 21:40 in point 3b: the stop came between pass 0x2223's drawing and pass 0x2224's; no panic and no frozen time base;
  - the power cycle and the stick's default by the lead;
  - plan B (d20) only on the lead's word: the names at boot, the live row's y, all processors' slots, and the lock's holder named by `mfsprg`, behind a key of its own.

**21:26 (2026-12-10): T6b HANG after about 13.6 min with PIR 0, 2, 1 on `hw20` (STOP 21:25:17); the observer shows PIR 0 only; P1 and P2 by the owner, read by the lead** (entry "T6 on `hw20`").
- T6's O1 failed for two reasons: `xhwbeat`'s cached read, and the named words unresolved because the arm walks the jettisoned symbol table. So there is no further arm on d19.
- **Next:**
  - the lead's reading of P1 and P2 by the outcome table;
  - the power cycle at the lead's word;
  - then (B): resolve the names at boot, O1 and O3 through `ioreg`, `XH21.MKE`, the owner's words for the restart. Not before T6 is closed.

**20:48 (2026-12-10): the lead's three questions answered: the 64-bit check PASS without a rebuild (`4400247`), the RAM's source named, `next6.sh` dry-run in six cases** (entry "the lead's three questions on d19").
- **Next:** the lead stages `hw20` and `xhwbeat-d19`; C1 on the Xbox; then the sitting with `next6.sh`, on the owner's own words for the staging, the start and three processors.

**20:36 (2026-12-10): d19, the observer, is built: `XH20.MKE` `6508c40b…` for `hw20` (PIR 4), `XH20S.MKE` `1f438c7f…` (PIR 3); the criteria and the run sheet are written** (entry "d19, the observer").
- `c0f6b84` on `platform/hw1-hangwatch`: two clean G5 builds `424e0d82…`, 502 imports as d18, host test PASS.
- T5c's addresses are named: PIR 0 `_enable_preemption` from `ipc_kmsg_free`; PIR 2 `lck_mtx_unlock` from `mach_msg_overwrite_trap`. `mulckPatch_eieio` (T1b's PIR 1) is in `lck_mtx_unlock`, not in `mutex_lock`.
- **Next:**
  - the lead stages `hw20` and copies `xhwbeat` d19 to the Xbox; C1 (Tiger's checks) on the Xbox;
  - the runner, a copy of `next2.sh` for `hw20`, dry-run stubbed;
  - then the sitting by the run sheet, on the owner's own words for the staging, the start and three processors.

**16:06 (2026-12-10): T0: no STOP, `Fires` stayed 2 (no new fire), HEALTH PASS; the bursts took about 5 s on one processor** (entry "T0, the storm on PIR 0 alone: no STOP").
- **Next:**
  - d19 could publish the RAM record's text as a property, and claim a period only forward (`now > seen`). That is the lead's call.
  - The evening's T1 to T4 need the owner's words; the commands are in the entry "the fork-storm trials".
  - Released; the Xbox stays on `hw18` with one processor.

**15:32 (2026-12-10): R2 ran 480 min with PIR 0, 2, 4 without a hang; HEALTH PASS; P4 FAIL on 2 fires of the hang watch, not placed** (entry "R2 ran 480 min").
- The pointer is the sibling pair (cpu0 with PIR 1) plus a third processor.
- **Next:**
  - the two fires: make `Fires` readable over time (a reading every minute, or a log line per fire) before the next long run;
  - the storm trials: T4 is allowed now, since R2 passed;
  - `smp6r-run-storm.patch` can be applied now that R2 has ended; then the stubbed dry run.

**07:33 (2026-12-10): the fork-storm trials are prepared for an evening** (entry "the fork-storm trials").
- `fork-storm.sh` forks six perls every 2 s. `smp6r-run-storm.patch` is to be applied only after R2's end.
- Trials: T0 one processor, then T1 PIR 0, 1, 2; T2 0 + 2; T3 0 + 1; T4 0, 2, 4. 20 min each; each with more than one processor needs the owner's own words.
- **Next (after R2's end at 15:28):** `git apply tools/host/smp6r/smp6r-run-storm.patch`, a stubbed dry run of each trial's command, then `fork-storm.sh` to the Xbox. Then the evening on the owner's words.

**07:29 (2026-12-10): R2 running: PIR 0, 2 and 4 on `hw18` since 07:28:32, on the owner's "Yes do hw18" of 07:20** (entry "R2 started").
- The checks H1, H3 to H6 PASS (H6: 3.09 ms a second); L1 not shown (the owner had left); the main watch ends 15:28:29.
- **Next:** at 15:28 the run stops PIR 4 and PIR 2; then `xbox-health.sh --no-gpu-suite`, P1 to P5 here, the Xbox left on `hw18` with one processor. At a STOP nothing is done to the Xbox; the lead at once; the owner's photos of the bottom two rows tonight.

**07:15 (2026-12-10): `XH18.MKE` passes Tiger's checks; both three-processor hangs came at the load loop's process starts** (entry "Tiger's checks of `XH18.MKE`").
- R3 stopped within about a second of the six perl processes' fork; B at a cycle's start. Odds of that by chance: about 0.1 %. Process creation or exit with three processors is the suspected trigger.
- **Next:** `hw18` (`HW18.ELF`, staging) is the lead's; then R2 on the owner's own words. The hour of reading the sources is not started (context 86 %, Fable weekly 81 %): the lead's call, perhaps in a fresh session. A fork-storm load is a possible faster reproduction, on the lead's word.

**07:12 (2026-12-10): d18 built; `XH18.MKE` `adb3fab7…` for `hw18`; R2's criteria written** (entry "d18, the live row").
- d18 (`ca1c5f2`, `shared:` `775f1dc`): the live row: per processor a state cell and its PC field, and the copy cell. Host test PASS, two clean G5 builds `31d3f88a…`, 502 imports as d17.
- R2: PIR 0, 2 and 4 on `hw18`, 480 min or a STOP; the checks add H6 (the live row's cost) and L1 (the owner's eyes).
- **Next:** after `gpu`'s release of queue 44: Tiger's checks of `XH18.MKE` and R3's files on the Xbox (read only). Then, if time allows, an hour of reading the Linux and libxenon sources (the lead's list). R2 only on the owner's own words.

**06:59 (2026-12-10; first written as 07:10, a guessed time, corrected at 07:13 from the commit): R3's row read: all three stopped inside one period, no panic; the one change proposed: live state cells (d18)** (entry "R3's bottom row").
- The row is from the last period before the stop; it rules out every slow onset, a staggered stop and a panic, and leaves three kinds: a lock spin in Tiger, a hardware stall, or one of our own EE-off waits.
- **Next:** on the lead's word, d18 (host lane: build, host test); at the next start, the files on the Xbox (listed in the entry).

**06:52 (2026-12-10): R3 HANG after 65.0 min with PIR 0, 2 and 1 on `hw16`, XenosGPU not loaded** (entry "R3: HANG").
- Everything stopped at once, the pings too; all three processors counted in the last recorder second; the lock word 0.
- b22 is not needed for the hang. The kind is on the screen.
- **Next:** the owner's two photos, read by R3's "At a STOP"; at the next start `rec.txt` from the SSD and `system.log`. Then R2 (PIR 0 + 2 + 4) on the owner's own words.

**05:31 (2026-12-10): R3 running: PIR 0, 2 and 1 on `hw16` since 05:30:22, on the owner's "Yes, go ahead" of 05:10** (entry "R3 started").
- The checks H1, H3, H4, H5 PASS; the main watch ends 16:00:00; the records to the G5 every 10 min.
- **Next:** at 16:00 the run stops PIR 1 and PIR 2; then `xbox-health.sh --no-gpu-suite`, P1 to P5 here, the Xbox left on `hw16` with one processor. At a STOP nothing is done to the Xbox; the lead at once; the owner's two photos.

**05:15 (2026-12-10): R3's criteria are written; `r3-start.sh` is ready** (entry "R3"; the lead's message after 05:00).
- R3: PIR 0, then PIR 2, then PIR 1 on `hw16` with d17, XenosGPU not loaded, until 16:00 or a STOP.
- One command after the `hw16` start: the checks (H1, H3, H4, H5, about 30 s), then the run, detached. About 3 min from the command to three processors.
- `smp6r-run.sh`: `OUTDIR/.endnow` ends the main watch early.
- **Next:** on the owner's own words for R3, quoted with their time: claim the desk, quiet, the command. At a STOP nothing is done; the owner's two photos.

**23:12 (2026-12-09): R1 PASS: PIR 0 + PIR 1 ran 120 min on `hw16` without a hang** (entry "R1 PASS").
- P1 to P5 pass: `rec.txt` complete, 100 % line rate, 0 fires, the checks +5,351, PIR 1 stopped, HEALTH PASS.
- The Xbox is left on `hw16` with one processor; the desk released.
- Not one variable against part B: XenosGPU was loaded in B, not in R1; B had no hang watch.
- **Next:** proposed to the lead: R2 (PIR 0 + 2 + 4), on the owner's own words and a fresh boot; perhaps also R1 with XenosGPU b22 loaded, to rule the GPU driver out.
- No stick change, no start, and nothing with more than one processor without the owner's own words, quoted with their time.

**22:27 (2026-12-09): the PC restarted at about 22:21 during R1; R1 runs on; the PC-side watchers are back since 22:26:15** (entry "R1: the PC restarted").
- The Xbox's recorder and load loop ran on; the driving script and every PC-side stream were lost, with their files in `/tmp`.
- `smp6r-run.sh RESUME=1 END_AT=…` (`c7e7bab`) watches again, starting nothing on the Xbox, and ends R1 at 23:09:40 as planned.
- **Next:** at 23:09:40 S1, the records, the check, PIR 1 stopped, S2, `xbox-health.sh --no-gpu-suite`, the records to the G5; then P1 to P5 here. At a STOP nothing is done.

**21:10 (2026-12-09): `hw16` H1 to H4 PASS; R1 (PIR 0 + PIR 1) running since 21:07:22, on the owner's 21:05 words** (entry "`hw16` on one processor").
- H2 by the owner's eyes: the status row there and counting with the screen saver running ("Yes, start it", 21:05). H3: the row's draw takes 1.8 ms.
- The first start (21:05:55) stopped itself at the start check (a 3 s race with the recorder's first line); fixed, nothing started then.
- **Next:** R1 ends about 23:09:40. At a pass: PIR 1 stopped by the run, `xbox-health.sh --no-gpu-suite`, the Xbox left on `hw16` with one processor, the records to the G5, P1 to P5 written here. At a STOP: nothing is done; the owner's photos in the morning; read by the entry's "At a STOP".
- No stick change, no start, and nothing with more than one processor without the owner's own words, quoted with their time.

**20:53 (2026-12-09): part B's records read; Tiger's checks of `XH16.MKE` PASS** (entry "after the owner's restart"; the lead's message after 20:48).
- Part B: no kernel line after 10:06:02. The last fsynced line on the SSD is 10:58:22 (Xbox clock), 7 s before the last live line, 10:58:29.
- `XH16.MKE` `6baef650…`: 8 kexts, 7 byte-identical to the stick's `XRSN.MKE`, XenonPlatform `35088be6…`; valid; linked with 0 undefined.
- `smp6r-run.sh`'s snapshots now read the hang watch's counters (`ioreg -c XenonPE`), for P4.
- **Next:** the lead stages `hw16` on the owner's go; then H1 to H4 on the `hw16` start, then R1 only on the owner's own words.

**11:31 (2026-12-09): d17 replaces d16 as `hw16`'s XenonPlatform; `XH16.MKE` is now `6baef650…`** (entry "d17 for `hw16`"; the lead's message after 11:25).
- The screen copy leaves the status row alone under `XenonHangWatch` (`shared:` commit `e93256f` of `XenonPE_GPU.cpp`, for `gpu` through the lead), so the row stays after an all-at-once stop, screen saver or not.
- Two clean builds `35088be6…`, 502 imports as before, host test PASS. d16's archive is kept beside it as superseded.
- R1's H2 is now "the row stands for 60 s with the screen saver running".
- **Next:** unchanged from 11:24 (`HW16.ELF`, then the sitting S1 to S7).

**11:24 (2026-12-09): d16 and `XH16.MKE` are built; R1's criteria are written** (entry "the hang watch d16"; the lead's message after 11:10).
- **d16** (`5555763` on `platform/hw1-hangwatch`): the status row at every check, from the first on, so a photo after an all-at-once stop shows the last check.
  - The row: check, decrementers per period, the lock word, `panicstr`/`debugger_cpu`, externals per period with the last vector, idle marks.
  - The period stays 1.35 s. The draw's cost is published and measured at the sitting first.
  - Under the screen saver the row is on the screen about half the time [inferred].
- **`XH16.MKE` `47b24c5a…`** on the G5 (`hw16-mkext/`). Three clean builds `ff5d2085…`, 502 imports as d15's, host test PASS.
- **Next:**
  - the lead orders `HW16.ELF` from `firmware`;
  - the sitting: S1 to S7 of R1's criteria (power cycle, my looks at B, Tiger's checks of `XH16.MKE`, staging, H1 to H4 on `hw16`, then R1 on the owner's own words).
- d15, `XHW15.MKE` and `hw15` are unchanged, as the fallback.
- No stick change, no start, and nothing with more than one processor without the owner's own words, quoted with their time.

**11:03 (2026-12-09): two processors passed 120 min; three hung after 52.6 min** (entries "three processors … HANG", "part A2", "part A", the criteria's addenda).
- **Two (PIR 0 + PIR 2):** 08:04:26 to 10:05:14, no hang and no processor stop.
- **Three (+ PIR 1):**
  - from 10:06:31; everything, the pings too, ended between 10:59:06.48 and 10:59:06.69 PC time;
  - no warning in the last lines; the TLB-invalidate lock word 0 to the last read (against kind 1 as the start).
- **The Xbox is hung**, untouched since, and the desk was released as hung at 11:02. It needs the owner's power cycle.
- **Next:**
  - After the restart, a few minutes of looks: B's fsynced `rec.txt` and `load.txt` on the Xbox, and `system.log` from 10:58.
  - Proposed to the lead, each on the owner's own words and a fresh boot:
    - **R1:** PIR 0 + PIR 1 only, ideally on `hw15` with d15;
    - **R2:** PIR 0 + PIR 2 + PIR 4.
    - They separate "the cores that run both threads" from "the count" and "the pairs".
  - Host lane: the analysis, with the sibling question added.
- No stick change, no start, and nothing with more than one processor without the owner's own words, quoted with their time.

**07:56 (2026-12-09): the lead's points 3, 4 and 1 are done** (entries "the hang watch d15", "two, then three processors", "the console part").
- **d15:**
  - Commits `7c40b98`, `2ce3cf3` and `be517c4` on `platform/hw1-hangwatch`. XenonPlatform `f69ef938…`.
  - **`XHW15.MKE` `70be8a98…`** passed Tiger's checks at 07:55. It is on the G5 in `~/osx360-build/platform/hw15-mkext/`.
  - A record now names the kind: the TLB lock, `panicstr`, idle marks, external counts per period, pid and name, and the probe through `cpu_signal`.
- **The criteria for two (PIR 0 + 2), then three (+ PIR 1)** are written, 60 min each.
  - Not run: they need the owner's own words.
  - A hang today cannot be undone until the owner is back.
- **The console part:**
  - `hw14`'s and K1's records copied to the G5 (K1's `rec.txt` was written over by `hw14`);
  - `pmset`: no idle timer;
  - `u90002d14` is `_getenv`;
  - **`tbcheck` X1 PASS in both modes** (0 backward, 0 spurious zero);
  - the desk released at 07:55, nothing loaded.
- **Next:**
  - the lead's reading;
  - an ELF naming `XHW15.MKE` (`firmware`, through the lead) for the next start with the owner;
  - the two- and three-processor run only on the owner's own words with their time, with the new `smp6r-rec.pl` copied to the Xbox first.
- No stick change, no start, and nothing with more than one processor without the owner's own words, quoted with their time.

**07:30 (2026-12-09): the analysis of the `hw14` hang is written** (entry "why five processors stopped in `hw14`"). The ranking: first, a spin with no time-out in Tiger's VM code (the TLB-invalidate lock at `0x5180`); second, a panic whose signal to cpu0 failed; third, a stopped time base; fourth, an interrupt storm.
- **Next, in this order (the lead's message after 07:11):**
  1. the watch d15, so the next record names the kind (host lane; G5 build, composed on `XRSN.MKE`);
  2. criteria for two, then three processors on the running default;
  3. when `gpu` releases the desk: the read-only copy of the `hw14` records and `pmset -g`, then the 5-minute `tbcheck` on one processor.
- **My scratchpad was emptied by the PC's restart (07:06).** Last night's copies (K1's SSD copy, `rec-live.txt`, the `hw14` archive) are gone from it. The archives are still on the G5, and the logged numbers stand.
- No stick change, no start, and nothing with more than one processor without the owner's own words, quoted with their time.

**18:03 (2026-12-08): `hw14` HUNG at about 18:01:24, 12.4 min with six and 2.3 min after the screen saver started.** Pings were still answered at the STOP (entry "`hw14` Part 2: HANG"). The lead was told at once. Nothing was done to the Xbox, and the desk is released as hung.
- **When the owner is back:**
  - first the light, then the photos of the watch's record (the whole screen, and a close-up catching both line ends);
  - then the power cycle;
  - then a read-only copy of this run's `rec.txt`, `load.txt` and `system.log` (as for K1).
- **The temperatures:** "in between" for every sensor, and the poll never stopped.
- Nothing with more than one processor without the owner's new words.

**17:50 (2026-12-08): `hw14` runs with six processors from 17:48:58** (entry "`hw14`: W0, the state, Part 1 and V0 PASS"). Part 1 and V0 passed, and the owner photographed W4's record. The screen saver is left alone.
- At a hang: nothing is done to the Xbox, and the lead is told at once. The photos wait until the owner is back.
- At 120 min (19:48:58): the reads, the health check, the verdict, then the release.

**10:54 (2026-12-08): criteria for the owner's variant are written** (entry "the owner's variant"). The variant: six processors, the screen saver started by hand at the start of six, the temperatures recorded.
- On `hw14` it replaces Part 2's "screen saver left alone". V0 is a 1-minute `TEMP` check on the run's own boot before six; V2 is the hand start, the same as the hangs when the engine's parent is loginwindow.
- Nothing else changes below. The owner chooses the profile, and six processors need the owner's own words for it.

**08:10 (2026-12-08): K1 HUNG after 47.9 min with six on `smp6c`, with the CPU copy shown stopped** (entry "K1 … HANG"). The lead was told at 08:02 (a message and a note). I released the desk at 08:02 as hung: no ping and no SSH since 08:01:13. Nothing was done to the Xbox. The owner is away until about 19:00.
- **After the owner's power cycle and start:** copy the recorder's own `rec.txt` and `load.txt` from the SSD (`~/osx360-platform/smp6r/`, fsynced every second) and the `system.log` of the hung boot. Add them to the K1 entry. This is a look.
- **08:15: the hang watch d14 is built (`c3cb37b`), and its archive `XHW14.MKE` is composed** (entry "the hang watch d14"). K1's entry answers the lead's five questions.
- **08:35: `tbcheck` built and the G5 control PASS** (entry "the timebase check"); the Xbox run is the lead's to place. **Stopped until the owner is back** (the lead's word).
- **Next test, on the owner's words only:** `hw14` (`HW14.ELF` + `XH14.MKE`, by eject): the watch checked on one processor, then six with the screen saver left alone, up to 120 min. Criteria in entry "hw14 tonight". Before it: W0, Tiger's checks (a look on the default boot after the power cycle). After it: the no-screen-saver run (`ssidle`, 25 minutes on one processor first).
- **H1 and H2a are withdrawn as the next step.** Both ends of the halving hang. Their files stay on the PC and the G5.
- Nothing with more than one processor without the owner's new words.

**06:28 (2026-12-08): the halving plan is written** (entry "the halving plan from `smp6c` to `rfsen`"; the lead's note in `coordination/notes/lead.md`). Nothing composed, nothing staged; the Xbox is not mine.
- **Waiting for:** `gpu`'s answers to the six boot questions (`coordination/notes/gpu.md`, 06:24); the owner's words for K1 (six processors, `smp6c` through Aurora) through the lead.
- **Next, host lane:** the lead's six questions on the hang watch (`coordination/notes/platform.md`, 05:52), answered in writing; then its one-processor test (question 6) on the lead's word and the desk.

**06:20 (2026-12-08): the one-processor tests are done: no hang on one processor; HEALTH PASS; released 06:12:18** (entry "one processor: the real start traced…", with the results and what they say about the six). My note to the lead is in `coordination/notes/lead.md`.
- **Now, host lane (the lead's 06:04, the owner's 06:03 words on halving):** the halving plan from `smp6c` to `rfsen`:
  - the full list of differences, from the archives and plists;
  - which combinations can boot (asked of `gpu`);
  - the order, and how long a pass must run;
  - K1's start route;
  - where the hang watch fits.
- **Then:** the lead's six questions on the hang watch (`coordination/notes/platform.md`, 05:52), and its test on ONE processor.
- Nothing with more than one processor without the owner's new words.

**05:33 (2026-12-08): the owner restarted at 05:29:56. I copied the SSD's records and released at 05:31:52 in the base state.**
- **Next, on the lead's word that `gpu` has released (`gpu`'s queue 37 runs first on this boot):** `ssidle-check.sh OUT 30` on one processor, criteria I1 to I6 (entry "does `ssidle` keep the screen saver off?").
- Nothing with more than one processor without the owner's new words.

**05:27 (2026-12-08): the six-processor trial hung at 05:24:16, after 25.3 min with six** (entry "six processors on `rfsen` with the screen saver kept off"). U7 failed from 05:11:34: loginwindow relaunched the screen saver within a second of every kill (763 times), so this was not the "screen saver off" test.
- The Xbox is hung, with six processors. Nothing is done to it until the owner is back. **My claim stays.**
- Then:
  1. The owner's power-off and eject start.
  2. Copy the SSD records and release in the base state.
  3. The trial again with `ssidle` (the HID idle time reset, `59e7c626…` on the G5), first shown to work on one processor. It needs the owner's words.
- **The owner (through the lead, 2026-12-08 morning):** "I already set the screen saver to Never but i does not help." So Never is the `idleTime 0` I read, and whatever starts `ScreenSaverEngine` after 20 minutes does not read it.
  - To see which file it reads, on a boot with one processor, 20 minutes after login (the lead's idea, not yet tried on Tiger):
    - `sudo fs_usage -w -f filesys` for a few seconds on loginwindow and `ScreenSaverEngine`, to see which `com.apple.screensaver` preference files each opens;
    - `ps -ww -o pid,ppid,command` on a fresh `ScreenSaverEngine`, to see its parent.
  - `ssidle` does not depend on that answer.

**22:28 (2026-12-07): end of the work block.** The Xbox is off tonight by the owner's hand. Nothing of mine is loaded or staged; the desk is not mine. Everything for the next sittings is ready on the host (entry "ready for the next sittings" below).
1. **The six-processor trial with the screen saver kept off:** `smp6r-run.sh OUT 120 60 ssoff`, with criteria U1 to U7. It needs the owner's own words, a fresh `rfsen` boot, and the desk.
2. **The AltiVec speed measurements:** `av-speed.sh` on `avoff` and on `avcold` (M1, M3).
   - M2 needs a profile with XenonPlatform 0.0.5d12 (`99e8d8f`, `platform/av7-speed`, built, MD5 `338f5f25…`) and the key `XenonAltiVecTrapPages` on. It is composed by the rule when the lead asks; not tonight.
3. Earlier items: propose 0.0.5d11 for `main`; the user test; G13; A6's split; `rfsen` criterion 7; `psinkr`.

**21:34 (2026-12-07): the six-processor diagnostic trial on `rfsen` hung after 35.3 minutes** (entry "six processors on `rfsen`, the diagnostic trial"). The desk is released in the base state, and nothing of mine is loaded.
- Next, on the lead's word:
  1. The same trial with the screen saver kept off. First find the per-host setting it reads (a look), or let the recorder stop `ScreenSaverEngine`.
  2. Ask `gpu` whether the screen saver's drawing reaches `refreshFramebuffer()` with interrupts off.
- `smp6r-run.sh` now counts only real heartbeats and takes the record live over SSH.

**20:15 (2026-12-07): `avcold` passed: C1, C2 and C3 pass, and C4 stands** (entry "the `avcold` sitting"; `coordination/notes/lead.md` 20:14).
- XenonPlatform 0.0.5d11 is `9084ffc` on `platform/av6-cold`; `XAVC.MKE` `facf6b0a…`.
- Nothing of mine is loaded or changed on the Xbox; files are only in `~/osx360-platform/av6`.
- The shutdown and the return to `rfsen` are the lead's, with the owner.
- Next:
  1. Propose 0.0.5d11 for `main`, with the key off by default. The lead merges, on the owner's OK. Before that, merge the latest `main` into the branch.
  2. 0.0.5d12: `HookTicks` as a 64-bit sum, because the 32-bit counter wraps after about 86 s in the hook.
  3. The owner's "super slow": measure first. The full cost of one trapped word from user space (with `altivec`), a by-page census of the trapping addresses behind a key, then the same desktop actions timed on `avoff` and on `avcold`.
  4. Then the earlier list below: the user test, G13, A6's split, `rfsen` criterion 7, `psinkr`.

**15:23 (2026-12-07): the AltiVec sitting is over for me; nothing of mine is loaded or changed on the Xbox.** The results are in the entry "the AltiVec sitting, results" below:
- A0, A1, A2, A6 (my parts) and A7 pass.
- A3 and A4 fail at G13: only the first of 8 `vmsumshs` per window was emulated, and the 7 after it were refused as `NoVec`.
- A5 is not judged. The hook's own time is 2.28 µs per emulated word.
- Step B did not run.

**The cause** (the lead's source read, `coordination/notes/platform.md` 15:04):
- Tiger's exception exit `chkfac` (`hw_exception.s`, xnu-792.25.20) turns VEC off in SRR1 on every return.
- It turns VEC on again (`vmxena`) only for the owner of the live vector context, at the live level, on this processor.
- The census sets VEC by `mtmsr` without being the owner. My hook does not write SRR1.

Next, in this order:
1. **The user test, with `altivec` (host lane first):** a user program with 2 and with 8 of the 22 back to back, no `lvx`/`stvx` between.
   - Run it on the G5 first for the reference, then on `avtold` in a sitting.
   - Criteria are written before the run: every one of the 22 emulated (`EmulatedUser` up by exactly the count), results equal to the G5's, 0 `SIGILL`, and `Mismatch`, `RefusedVM`, `RefusedIntsOn` and `RefusedCaseB` unchanged. The prediction from the source is that an owning user thread keeps VEC.
2. **G13's criterion, with `altivec`.** As written, G13 tests kernel code that sets VEC without owning the vector context; Tiger's exit takes VEC from such code on every return.
   - My proposal: put the burst criterion (many of the 22 in a row) in the user test of point 1.
   - In the kernel, either give each window one word, or have the census take ownership the way Tiger's kernel does.
   - No change to the hook for this. Putting VEC into SRR1 by hand would run a thread on another thread's vector registers.
3. **A6's split:** why 906 user traps came as `NoVec` and 32,285 as `NotPassed` (`misc3` ≠ 1). Read `Emulate64`'s user path. `RefusedNotPassed` counts user traps too, which corrects my 12:01 note.
4. On the lead's word, merge the latest `main` into `platform/av5-emulate`.
5. Still open: `rfsen`'s criterion 7, and `psinkr`.

**17:32: two proposals to the lead** (`coordination/notes/lead.md` 17:32; the owner is free tonight, 17:27). Nothing started.
- **Step B tonight: yes in my judgment**, after `altivec`'s back-to-back test has passed on the G5.
  - G13's burst criterion moves to B3b on `avtold`.
  - Known gap: a user thread that loses the vector unit just before one of the 22 traps with VEC off. It is refused (`NoVec`) and gets `SIGILL`, where a G5 would reload the context.
  - B6 stops at 1 or more on `NoVec` + `CaseB`, `NotMine`, `Mismatch`, `VM` or `IntsOn`, on grown crash-log bytes, on a new PID of a GUI process, or on a new `Illegal instruction` line.
  - `av-read.sh` now prints those (tried 17:32 on `rsnq1`).
- **Six processors on `rfsen`:** started by hand with `xenon-cpu-start` on a fresh `rfsen` boot; processor 1 alone for 5 minutes, then all six for 30 minutes under `uptime6.sh`'s load.
  - A heartbeat from this PC every 10 s.
  - The owner photographs any panic, then switches off and starts by eject (the default comes back with one processor).
  - Needs the owner and a change of CLAUDE.md section 12.

**CP-6, panic records (2026-12-06, 11:58):** the study is in the entry "2026-12-06: CP-6 study" below. The lead's answers of 11:33 (`coordination/notes/platform.md`):
- the candidate's branch starts from `de8093b`;
- the Ethernet sink is the `network` thread's (NW-4).

Done:
- What the sink needs is in `coordination/notes/network.md` (11:52).
- The platform side is on `platform/cp6-panic-record` (own worktree `worktrees/drivers-platform-cp6`):
  - `5b5af81` (`shared:`, `include/XenonPanicSink.h`);
  - `de3e68d`: XenonPlatform 0.0.5d6, panic sinks behind `XenonPanicSinks`. Built from clean on the G5 (`~/osx360-build/platform/cp6`): 0 warnings, MD5 `98fa8f34…` on two clean builds, kernel imports identical to the booting XenonPlatform (501). A rebuild of `de8093b` gives the booting `9b71124e` byte for byte.
- Test profile `psink` (`XPSK.MKE` `fe9b63c3…`, `PSINK.ELF` `11d4e983…`):
  - composed by the rule;
  - Tiger's `mkextunpack` shows only XenonPlatform changed;
  - Tiger's link checks pass (12:10).

  It is not staged. Its criteria were written before any run (entry "CP-6 candidate" below); stage 1 is proposed to the lead as a queue entry.
- The altivec note of 10:08 is answered in `coordination/notes/altivec.md` (12:03).

- Stage 2 tools are built on the host: the test kext `XenonPanicTest` (`8c98c34`) and the listener `panic-listen.py` (`ca82ca1`, self-test PASS).

Next for CP-6:
1. Tiger's link check of `XenonPanicTest`: **done, pass** (13:34, a no-load check while `audio`'s claim was not quiet).
   - `kextload -n -t -z`: exit 0, "appears to be valid".
   - `kextload -n -z -s` at `0x1e4bd000`: exit 0, 0 undefined symbols.
   - Binary `9da80b7c…` as built; `kextstat` afterwards: not loaded.
2. The `network` thread's answer about the sink.
3. Stage 1 of `psink` when the lead puts it in a sitting.

**Since 21:49 (lead):** `psink` is replaced by **`psinkr`**, CP-6 on the default `rfsh1` (`platform/cp6-rfsh1`, XenonPlatform 0.0.5d7 `dc24fd67…`, `XPSR.MKE` `57b4152c…`). `smcwat` is replaced by **`smcwr`** (`XSWR.MKE` `02eac81d…`). Both are composed and checked on the PC and the G5, and Tiger's checks passed at 22:08. Next: a sitting when the lead puts them in the queue. The sensor poll merges cleanly into `main`, with the poll off by default. The lead merged it at 22:01 (`57f49da`). Entry "My test archives composed again on `XRF1.MKE`" below.

**Since 06:47 on 12-07 (lead):** temperatures today by one start of `smcwr`; criteria T1 to T6 written at 06:50 (entry "Temperatures today" below). A reload of XenonSMC on a running boot: no. For the default I propose `main`'s 0.0.5d2 with the key on, after one start of its own. Next: the reads of `smcwr` when the lead stages it and the owner starts it; `smcwat` 4 on the same boot on the lead's word. **06:56 (lead):** the default candidate `rfsen` (`XRSN.MKE` `92025222…`, `RFSEN.ELF` `19ec648b…`, XRF1.MKE with only `main`'s XenonSMC 0.0.5d2 and the poll on) is composed, and Tiger's checks passed at 06:56. Its criteria 1 to 7 were written at 06:57. The lead puts `smcwr` or `rfsen` to the owner; I read whichever starts. **08:16:** the owner chose `rfsen` (08:00). Its first start (kernel 08:03:30) passed criteria 1 to 6 and 6b: 64,679 free pages, CPU 61.73 to 62.37 °C at idle, ping longest 8.3 ms (entry "`rfsen`", results). Next: criterion 7 when this boot ends (the owner's word); whether `rfsen` becomes the default is the owner's decision. **10:09 (lead 10:02):** the AltiVec plan (AV-2, AV-5) is written, entry "AltiVec in the kernel, a plan": step A, the emulator on `perfTrapHook` in XenonPlatform behind the key `XenonAltiVecEmulate` with Tiger not told, shown by the census run again; step B, Tiger told by the firmware's processor table entry (`pfAltivec`, `kHasAltivec`), shown by AV-1's user program. Nothing built; waiting for the lead's word. **10:34 (lead 10:25): step A's code is on `platform/av5-emulate` `c001f65` (XenonPlatform 0.0.5d8, based on `bdee019`, XRF1's XenonPlatform source); host test pass. Next step: the G5 build from clean (check the load first), `nm -m` of `av_emu.o` and the hook (no float or vector instructions in compiled code, only the stub words), `nm -u` against `imports-boot-union.txt`, Tiger's link check as a look (say the Xbox's state), then `avoff` (XAVF.MKE) and `avemu` (XAVE.MKE) from `XRF1.MKE` with XRF1's XenonPlatform plist plus the key and the version only, ELFs from `RFSH1.ELF`, `mkextunpack` comparison, A0b's free-page number from the size.** **11:00 (lead): go on with step A, host lane only.** In order: (0) publish the `XenonAltiVec*` properties once at install too (the chaining census `altivec/census-chain` `e2ba763` reads `XenonAltiVecHookFunction` before each load; key `AVCensusChain`; 6 executions of each of the 22 per full run, 132 in all; cost group G13, 10,000 `vmsumshs` in windows of 8); (1) clean G5 build in `~/osx360-build/platform/av5/` (check the load; command as for d2on: `make -C XenonPlatform OSX_VERSION=tiger DARLING_SHELL= AS=/usr/bin/as CC=$HOME/osx360-build/bin/g5-cc CXX=/usr/bin/powerpc-apple-darwin9-g++-4.2.1 LD=/usr/bin/ld_classic`, `MacPPCKernelSDK` symlinked from `~/osx360-build/osx360-drivers/MacPPCKernelSDK`), 0 warnings, twice to the same MD5, `nm -u` equal to the booting XenonPlatform's imports; (2) `XAVF.MKE` (key off) and `XAVE.MKE` (key on) from `XRF1.MKE` with `tools/host/repack_kext.py`, XRF1's XenonPlatform plist plus the key and the version only, `mkextunpack` on the Xbox; `AVOFF.ELF` and `AVEMU.ELF` from `RFSH1.ELF` with `firmware-builds/tools/xbox360-profile-elf.py`; backup name `kboot.conf.before-avemu.bak` (names reserved in THREADS.md section 6); (3) Tiger's no-load link check as a look with a desk note before and after (the Xbox runs the boot of 09:41 with b21 loaded by hand; leave it); (4) read which commpage routines `kHasAltivec` selects (`osfmk/ppc/commpage/*.s`, xnu-792.24.17) and whether they use one of the 22 or `dcbz`; (5) report 8 to 12 lines in `coordination/notes/lead.md` (sums, file places, what the run sheet needs), and name in the criteria how the sitting shows the savearea offsets and that `trap()` calls the hook with interrupts off. Stop on any failure; never change `altivec`'s files. Run `date` before writing a time.

**11:20: the lead's 11:17, points 1 and 2, are done; all checks pass** (entry "AltiVec step A, 0.0.5d9 on `XRSN.MKE`"):
- 0.0.5d9 is `a60c6e1`, binary `60a1607c…`, imports as before.
- `XAVF.MKE` `c4dfc085…` and `XAVE.MKE` `91b8ad4e…` are on `XRSN.MKE`; the ELFs are unchanged.
- Tiger's checks pass.
- The 0.0.5d8 sets are under other names.
- A0b 64,663 ±1; `RefusedIntsOn` 0 over the whole sitting.

**Next:** the sitting (queue entry 32) on the lead's run sheet `session-baseline/2026-12-07-altivec-sitting/RUN-SHEET.md` (read 11:28) and the owner's go. My parts: step 2 `av-read.sh a0 A0`; step 4 `av-read.sh a0 A1`, `av-read.sh count G00` … `G13` after each of `altivec`'s loads, `av-read.sh a0 A6`. The script is in `/tmp/claude-1000/s/751118246243/scratchpad/av5/av-read.sh` (looks only; it appends to `av-reads.log` beside it). Then, on the lead's word, merge the latest `main` into `platform/av5-emulate`. Still open: `rfsen`'s criterion 7 (its 08:03 boot ended at the 09:41 restart, read from the record) and `psinkr`.

**11:18, the lead's 11:17 (it sums up 11:06 and 11:15; act on it), first:**
1. **Compose on `XRSN.MKE`** (`92025222…`) with the reserved names `XAVF.MKE`, `XAVE.MKE`, `AVOFF.ELF`, `AVEMU.ELF` (`firmware`'s `AVTOLD.ELF` `c5523993…` names `XAVE.MKE`). The earlier files go under other local names on the G5 and on the Xbox's disk, with their sums in this log, so no sum can be confused. This covers the 0.0.5d8 pair on `XRF1.MKE` (`755e7899…`, `ecf28680…`) and the 0.0.5d8 pair on `XRSN.MKE` (`94b583f1…`, `fe6a6e4d…`). A0 compares with `rfsen` (64,679 with the cache); write how A0b's number is got.
2. **The direct interrupts-on counter: yes.** It is a refusal with its own counter: the hook reads its MSR at entry and, with EE on, counts and returns failure before it touches the unit. Criterion: 0 over the whole sitting. Then:
   - version **0.0.5d9**;
   - the host test extended by that refusal;
   - two clean G5 builds to one MD5, imports as before;
   - Tiger's no-load checks again as a look (the desk is free; `rfsen` boot of 11:12:07, loaded one by one, nothing by hand).
3. B0: the lead gives `altivec` the go for the user-mode VRSAVE program today.
4. Report with the new sums and where the files lie. The lead writes the run sheet: `avoff` (A0), `avemu` (A1 to A7 with the census-chain run), the default back. B (`avtold`) only after A passed and B0 is answered.

**11:11: the lead's 11:00 order is done, all checks pass** (entry "AltiVec step A built, composed and checked on Tiger"):
- `729faaa`; XenonPlatform `deb602fb…` on two clean builds, 0 warnings; 501 imports as XRF1's.
- **Since 11:13, on `XRSN.MKE` (the lead's 11:06):** `XAVF.MKE` `94b583f1…`, `XAVE.MKE` `fe6a6e4d…`, `AVOFF.ELF` `03592cd9…`, `AVEMU.ELF` `18a288a4…` in G5 `~/osx360-build/platform/av5-out/`. The `XRF1.MKE` pair (`755e7899…`, `ecf28680…`) is set aside in `av5-out-xrf1/`.
- Tiger's `mkextunpack` and link checks pass for both pairs: the `XRF1.MKE` pair at 11:02, the `XRSN.MKE` pair at 11:15 on the `rfsen` boot of 11:12:07. Nothing loaded.
- A0b 64,663 ±1 (on `XRSN.MKE`); A4 132 + 10,000; A7 on `rfsen` (64,679).
- The commpage: B swaps in `bcopy_970` and `memset_g5`, and makes `bigcopy_970` live. None of the 22; their `dcbzl`/`dcbz128` are the 128-byte form `bzero_128` already runs; nothing for the patcher.
- **B0, new: VRSAVE in user mode must be probed before `avtold`.**

Next:
1. The sitting (queue entry 32) when the lead writes its run sheet and the owner gives the go. Order: `avoff` (A0), then `avemu` (A1 to A7) with `altivec`'s census-chain run after A2.
2. On the lead's word: the EE counter, or a recomposition on `XRSN.MKE`.
3. Merge the latest `main` (`8cf146b`) into `platform/av5-emulate` before it is merged.
4. Still open: `rfsen`'s criterion 7, `psinkr`.

After that, the platform track has nothing left in the host lane that is worth doing before the network sink exists. SC-1's second half needs a six-processor profile and the owner.

**SC-4, the clock (2026-12-06, 13:15):** the time base study and the method are in the entry "2026-12-06: Time base study (SC-4)" below.
- The firmware declares 50,000,000 Hz.
- libxenon declares 3,192,000,000/64 = 49,875,000 Hz.
- A first run started at 13:22:31 on the `gdvfix` boot of 13:15:57. That boot ends early for the `audio` thread's `tw1` start (the owner at 13:22: "We can do this."), so that run only records what it gets.
- The valid hour runs on the day's last `gdvfix` boot, on the lead's word: `clock-rate.sh -n 7 -i 600` (`platform/sc3-smc-watch` `4a9a487`), looks only, at least 5 minutes after SSH answers, never under a `quiet` claim. The decision rules (A, B, C) were written before it.
- Tiger's checks of `XSMW.MKE` (SC-3) and `XenonPanicTest` (CP-6) passed at 13:34 (entries below).
- **The second run** (16:43:54 to 17:44:03, on the lead's 16:44, on the `gdvfix` boot of 16:37:32):
  - 4 looks over 1,806 s; end fit −2,512.9 ppm, residual 0.001 s; −2,514.7 ppm with `ntpd`'s zero point; 49,874,350 Hz.
  - Five of the six rules pass. The first fails: 5 looks over 3,000 s were needed. Look 1 fell under a quiet claim, and the boot ended before 17:32 for `rfsh1`.
  - So it decides nothing. The two boots agree within 10 ppm, and both lie in decision A's band.
  - **Next:** the lead decides whether A stands on the two boots or the hour is repeated, as the rule says, on a boot that runs an hour without a restart. Either way the value goes to `firmware`.
- **The third run, valid: decision A** (18:22:33 to 19:22:51, on the lead's 18:22, on the `au5` boot of 17:56:14, under the amendment of 18:22):
  - 7 looks over 3,617 s; end fit **−2,513.3 ppm**, largest residual 0.005 s, standard error 1.3 ppm; **49,874,334 Hz**. All six rules pass.
  - `ntpd`'s own two polls, without SSH, give −2,512.1 ppm.
  - The value goes to `firmware`: `XBOX360_TIMEBASE_FREQ` 49875000. That is their change and their console test. Afterwards the same run should give about −13 ppm (the rule: |slope| ≤ 100 ppm).
  - The record is in the SC-4 entry below, "The third run's record".

**Desktop slowness (2026-12-06, 13:30; cut down at 16:55):** the plan is in the entry "Where the time goes on the default desktop" below. The cut-down version is in the entry "The screen copy with interrupts off" (lead 16:44). That entry also covers why the copy runs under `gdvfix` but not under `smp6c`, and the six-processor panic path.
- The G5 half of W1 is done.
- Stages 0 to 2 wait for the `gpu` thread's fix of the copy and its passing test. Before it, every CPU-bound number is inflated 1.7 to 2.4 times.
- After it, stage 0 runs on a boot that has been up for at least 5 minutes, with no claim on the desk. Stages 1 and 2 need the lead's word; stage 2 also needs the `gpu` thread's word.

**SC-1 and SC-2 (2026-12-06, branch `platform/sc1-sensors`):** XenonSMC 0.0.5d2 with a read-only temperature poll is built, link-checked on Tiger and composed into the test profile `smcsen` (`SMCSEN.ELF` + `XSMS.MKE`, entry below). The lead staged it on the stick at 11:39 on the owner's word. In block P of the sitting (`session-baseline/2026-12-06-threads-sitting/RUN-SHEET.md`), **all seven criteria passed** (1 to 6 at 11:57 to 12:08; 7, the power-off, at 12:17 by the lead's report; entry below). Next: the change of `xbox-health.sh` (proposed to the lead), then SC-1's second half (temperatures under six threads and the GPU, never under `gdvfix`/`gpudev`). Public sources read at about 10:10 (entry below): the `0x07` layout matches the driver, the fan byte is the controller's own fan target (0 to 100), and XeLL's `main.c` sends no fan message. Open: the scale of the fraction byte.

Task 1 (pmap dcbz patcher) is merged into `main` (`ae01a6d`). Open follow-ups: a faster path for the CoreGraphics fill routines, and a Finder launch measurement.

Task 2: SMP, branches `claude/smp` in both repos (OpenBIOS from `codex/usb2-ssd-boot`). Design: `docs/smp-design.md`.

**Stage 1a works, including start during boot** (`smp1c`, commit `c6155da`): `XenonSMPThread2` starts PIR 2 as CPU 1. `XenonSMPDeferStart` instead registers it stopped, to be started later with `sudo ./xenon-cpu-start 1` (`tools/smp`, installed in the Xbox home folder).

1. Two-hour uptime tests passed with three CPUs and with six CPUs (`smp6c`, below).
2. SMC lock hold (audit finding 2): fixed in `smp6c`, see below.
3. Optional: the same Ethernet measurement on a single-CPU boot (`pmapdef`), to compare with an SMP kernel that has CPU 1 stopped.
4. The display error the owner saw at two-CPU shutdown is still unexplained. Tiger's shutdown does not stop CPUs (`halt_all_cpus` calls `PEHaltRestart` directly), so it is not the empty `quiesceCPU`.
5. Stage 2 (all six threads) works with `smp6b` (below), with waiting and idle threads at low priority. Open: Tiger's scheduler, which does not know which CPUs share a core. Low-priority parking in the single-CPU boot gains only 2–4% (`park1`, below).

Gate everything behind a personality flag, because the firmware cannot pass boot-args. Keep the import rule below.

Rules learned: never import a kernel symbol in XenonPlatform that `pmapfast` does not already import. Tiger's offline link check accepts such builds, but they fail at boot. Resolve extra kernel functions at runtime with `resolveKernelSymbolExact`.

The boot stick defaults to `main6` (built from `main` after the SMP and GPU merges, six CPUs registered, started with `xenon-cpu-start`; staged 2026-11-25, not yet booted), with `main1` as its single-CPU variant. `smp6c` is the tested six-CPU fallback, `audfix` the three-CPU fallback and `pmapdef` the single-CPU reference. Backup: `kboot.conf.before-main.bak` (default `smp6c`). At the owner's request (2026-11-25) `kboot.conf` was cut from 64 entries (XeLL's limit) to 7: `smp6b`, `audfix`, `pmapdef`, `gpuwinoverlap`, `openbios`, `framebuffer`, `hdminative`. The 56 other GPU entries, `smp3a` and Claude's older test files went to the owner's PC (`stick-archive/2026-11-25-entries`, 137 files with MD5 manifest and restore notes); the stick booted `smp6b` afterwards. `kboot.conf.before-cleanup.bak` on the stick is the old file and needs the archived files back. Old test profiles were moved off the stick to the owner's PC (`stick-archive/2026-11-25`). Keep `kboot.conf` at 64 entries or fewer (XeLL limit). SMP driver audit: `docs/smp-driver-audit.md`. The owner decides when to restore `gpuwinoverlap`.

## Build notes

- The G5 has no `git`. Sync source with `rsync` to `~/osx360-build/osx360-drivers`.
- The Makefile expects Darling. On the G5, override its tools and use the local wrapper `~/osx360-build/bin/g5-cc`, which links with `ld_classic`:

```sh
make -C XenonPlatform OSX_VERSION=tiger DARLING_SHELL= AS=/usr/bin/as \
  CC=$HOME/osx360-build/bin/g5-cc \
  CXX=/usr/bin/powerpc-apple-darwin9-g++-4.2.1 LD=/usr/bin/ld_classic
```

- Firmware passes no boot-args and the console has no working NVRAM. Test builds enable a feature with a personality property in the test mkext, for example `XenonPmapStats`.

## 2026-12-13: XenonPlatform d29 (the refresh line only on change) and d30 (IOPlatformUUID for Leopard) built, each behind a key that is off by default; rows 98 and 99 proposed (host lane, 22:21 to 22:28 by `date`)

The lead's yes to items 4 and 5 of the Leopard reading, as host-lane builds, each behind an off-by-default key; 5 first. Branch `platform/leo6-refresh-uuid`, made from d28 (`168611a`, `platform/leo5-pmtree-av`, the code inside `XLAP.MKE`), worktree `drivers-platform-leo6`.

**d29, `2581d50`: key `XenonFBRefreshTimingOnChange`.**
- The rule is in `src/PE/xenon_refresh_log.h`: plain C, 32-bit, no division.
- **When a line is printed:**
  - the first line always;
  - then only when the screen size or the bursts per screen change;
  - or when the copy per screen moves by more than 1/16 of the last printed value;
  - or when the longest burst grows to more than twice the last printed one.
- Each printed line ends with "; N alike before not printed".
- Without the key, nothing changes.
- **Host test** `test/refresh_log_test.c`: PASS (15 checks, including both edges and the top of the range). The first run failed at the very top: twice the last value overflowed. The check is now written without the doubling.
- **Replay of real logs:**

  | Log | Lines kept |
  | --- | --- |
  | Leopard, tonight | 2 of 68 |
  | Tiger, 12-10 `r3` | 2 of 386 |
  | Tiger, `hw16` `r3` | 2 of 150 |
  | Tiger, `rfsen` 12-07 | 1 of 16 |

- **G5:** two clean builds, the same executable `f79b89e7c36bd01a190f1e7df81b29c7`, 0 warnings. Its 500 imports are d28's exactly.

**d30, `16bc0e2`: key `XenonPlatformUUID`.**
- With the key, `XenonPE::start()` sets `IOPlatformUUID` on the root device and publishes the resource. That is the two things Leopard's `registerNVRAMController()` would do (xnu-1228.15.4).
- **The per-console value** [read in the source, not run]:
  - It is the Ethernet address that XeLL leaves in the controller's registers (offset 0x62, as XenonEthernet reads it).
  - The registers' address comes from the device tree: the controller's `assigned-addresses`, which was 0xEA001400 in Leopard's registry tonight.
  - The address is what every network the console joins already sees. It is not a key of the console and not its serial number.
  - The UUID is a version 5 UUID (SHA-1 in the project's own namespace `c7e19887-…`), so it does not give the address back.
  - Neither the address nor the UUID is logged. The UUID stays out of the repositories, because it still names one console.
- **When nothing is published:** no Ethernet node, no address, a failed mapping, or an all-zero, all-ones or group address. Each case is logged by its reason.
- The registers are only read, in `start()`, before any Ethernet driver exists. Tiger has no `gethostuuid()`, so it gets one property and nothing else.
- **Host test** `test/uuid_test.c`: PASS on this PC and on the big-endian G5.
  - SHA-1 at 0, 3, 55, 56, 64, 119 and 1000 bytes, each in three splits, against Python's `hashlib`;
  - two v5 UUIDs for made-up addresses against Python;
  - the unusable addresses.
  - `refresh_log_test` also PASS on the G5.
- **G5:** two clean builds, the same executable `20109837585cd83f9984bf4ed29d9f86`, 0 warnings.
  - 501 imports: d29's plus `OSString::withCString`.
  - `XLAP.MKE`'s other kexts already import it, so 0 are new against the union of 1,515.
- Not composed into an archive, no stick file, not run.

**Rows proposed** in `coordination/xbox/queue.md`: **98** (d29's key) and **99** (d30's key). One archive from `XLAP.MKE` with d30 and both keys could serve both in one start. The pass criteria with numbers are in the rows.

## 2026-12-13: Leopard 10.5.8 on `lap1`, read from the lead's collection: the screen copy, the stall line, the version string, and what Leopard still lacks (host only, 22:15 to 22:20 by `date`)

Source: the lead's folder `session-baseline/2026-12-13-lap1-leopard/from-leopard/leo-20261213-220619/` (collected as root 22:06 to 22:08, cleaned of names). The Leopard disk's logs also carry its earlier life on a real Power Mac; only lines dated Dec 13 count here.

**1. The screen copy: the same as under Tiger, about 2 % faster** [measured, from records].

| System, record | Lines | Median copy per screen |
| --- | --- | --- |
| Leopard `lap1` tonight (system.log) | 68 | **537.7 ms** (537.3 to 538.6) |
| Leopard `lgp1` and `lgx` X2, this morning (photo text) | 1 and 2 | 535.3 and 534.3 to 534.9 ms |
| Tiger `rfsh1`, 12-06 | 3 | 549.1 ms |
| Tiger `rfsen`, 12-07 | 16 | 548.3 ms |
| Tiger, the AltiVec sitting of 12-07 (`avemu`, `avcold`) | 24 and 24 | 549.4 and 549.4 ms |
| Tiger, 12-10 (`r3` system.log) | 386 | 542.5 ms |

- The line is the same: 16 screens of 1920 x 1080, 68 bursts, longest about 8 ms, bands of 16 rows, the fast loop on.
- No refresh line from tonight's Tiger start on `lap1`, or from any `au11` boot, is in the records.
- Why Leopard is about 2 % faster is not known. 0.54 s per full screen is the copy's own cost on both systems, not Leopard's.

**2. "Xenon: stalling for module" is Apple's `AppleTyMCEDriver`, and harmless** [read].
- **Source:** xnu-1228.15.4 `IOService.cpp` line 2477, in `probeCandidates`. For each personality that passes the nub's passive match, `isModuleLoaded()` is asked; if the kext is not loaded yet, IOService logs "%s: stalling for module" and goes on. A reprobe follows the load.
- **The line prints only when the personality's `IOKitDebug` has `kIOLogCatalogue`.** None of our eight plists has the key (read in the unpacked `XLAP.MKE` on the G5).
- **Leopard 10.5.8's `AppleTyMCEDriver`** (on the G5) has the personality `AppleTyMCEDriver_OnPE`: `IOProviderClass` `IOPlatformExpertDevice`, no name match, `IOKitDebug` 65535, probe score 4000.
  - So it passively matches any root device, "Xenon" included, and kextd loads it after the kernel linker is gone.
  - The same disk's log from its real Power Mac shows "PowerMac11,2: stalling for module" 16 times.
  - It is not in tonight's `kextstat`, so it was loaded, refused and unloaded [inferred].
- **"xenos: match category IOFramebuffer exists"** is the same kind of debug print (line 2454), written before any matching. It also appears under Tiger (records of 12-07 and 12-10).

**3. The version string: 0.0.5d26 is expected; the executable is d28** [read].
- In `XLAP.MKE`, XenonPlatform's executable is `892d8e5334f79905ec68e10a0c31dd0f`, which is exactly the d28 builds (`pmt-d28a` and `-b`, entry "the power tree by nub built").
- Its plist is `XLAV.MKE`'s, with only `XenonPMTreeByNub` added (`mk-pmt.py`), so it keeps XLAV's string 0.0.5d26.
- The running code shows d28's two features: the "Power child … under their nub" lines and the AltiVec hook.

**4. What Leopard still lacks here, in the order I would fix it:**
1. **Ethernet** [shown]. XenonEthernet is not loaded. `en0` and `en1` are services left from the disk's earlier Mac, with no address and no device. This is `network`'s question, the owner's priority; not read here.
2. **Memory** [shown: `hw.memsize` 272 MiB, 1,058 free pages, 5,615 pageouts in 30 min, an object-cache hit rate of 1 %, load 4.5 to 6.9 with 68 % idle, "UI updates were forcibly disabled" for Finder, Dock and SystemUIServer 11 times from 21:38 to 22:05].
   - Tiger gets the same 272 MiB (its 64,670 free pages at boot) [inferred].
   - Leopard pages where Tiger did not, and that is the most likely reason the desktop took long to come up [inferred]. Spotlight indexing two volumes adds to it.
   - **The fix is the split of the 512 MB between the OS and the GPU's reserve**, firmware's and `gpu`'s to decide. XenosGPU is not in `XLAP.MKE`, so on `lap1` the reserve is unused [inferred]. Until then, Spotlight off on that disk would be a cheap relief (the owner's choice).
3. **Audio** [shown]. XenonAudio is not loaded (`IOAudioFamily` is, and `coreaudiod` runs). Probably the same cause as Ethernet [inferred]. For `audio`, after `network`'s answer.
4. **The host UUID** (mine) [shown: eight daemons log "_CFGetHostUUIDString: unable to determine UUID for host. Error: 35"; read in xnu-1228].
   - Leopard publishes `IOPlatformUUID` only in `IOPlatformExpert::registerNVRAMController()`, from `/efi/platform` `system-id` or `/options` `platform-uuid` (`IOPlatformExpert.cpp` l. 859 to 915). An admin process can also set it once through `setProperties` (l. 1295 to 1340).
   - XenonPE never calls `registerNVRAMController()`.
   - `IOBSDGetPlatformUUID` waits for that resource with the caller's timeout (`IOKitBSDInit.cpp` l. 844 to 858). Error 35 is `EAGAIN`/`EWOULDBLOCK` after that wait [the errno mapping inferred, the syscall's file not read].
   - **Smallest fix:** XenonPE sets `IOPlatformUUID` on the root device and publishes the resource, from a stable per-console value, behind a key. Tiger has no `gethostuuid`, so it does not care.
   - Each daemon may wait out its timeout at start [inferred].
5. **The kernel message buffer** (mine) [shown]. `dmesg` holds 4,118 bytes, all refresh lines: XenonPE's line every 16 screens (about 8.6 s) pushes out everything older than about 4 minutes. That is why the boot's own lines ("Power tree by nub on", the AltiVec hook line) were gone on Tiger tonight, and on Leopard before syslogd started at 21:37:19. **Fix:** print the refresh line once and then only on change. Small, mine.
6. **Graphics** [shown]: software only.
   - "AGCAttach: Couldn't find any matches", no Quartz Extreme, gamma unsupported (`e00002c7`); Dock used 5 min 27 s of CPU in 30 min.
   - XenonFramebufferTest's "diagnostic status=e00002d8" is the same as under Tiger (25 times in the records).
   - XenosGPU on Leopard is `gpu`'s. System Profiler's graphics pane would need the class-code key (mine, proposed at 21:06).
7. **NVRAM** [shown: `nvram -p`: "Error (-536870201)", that is `0xe00002c7`, `kIOReturnUnsupported`]. This is the same cause as `ioreg -l` under Tiger. Parked by the lead; item 4 does not need it.
8. **One processor** [shown], as under Tiger. More needs the owner's words.

**Working** [shown]:
- the root disk over USB;
- USB keyboard and mouse;
- the SMC (temperatures: CPU 72.6 °C, GPU 68.2 °C, EDRAM 63.4 °C, chassis 42.2 °C; 180 replies to 181 requests);
- the power plane as a tree ("30 under their nub, 9 under the root");
- the AltiVec emulation (no illegal-instruction line, no crash report);
- the framebuffer at 1920 x 1080.

**Not ours:**
- "disk3s1: media is not present" and msdosfs error 6, 21:54:49 to 21:55:11: a USB stick, most likely moved by hand [inferred].

**Saved** (never run, read with `python3 -I`), in `session-baseline/2026-12-13-e68-src/xnu-1228.15.4/`, from https://raw.githubusercontent.com/apple-oss-distributions/xnu/xnu-1228.15.4/:
- `iokit/Kernel/IOService.cpp`, `IOCatalogue.cpp`, `IOPlatformExpert.cpp`;
- `iokit/bsddev/IOKitBSDInit.cpp`;
- `libkern/c++/OSMetaClass.cpp`;
- `bsd/kern/kern_descrip.c`, `kern_proc.c`.

The unpacked `XLAP.MKE` is in G5 `~/osx360-build/platform/xlap-u-2215/`.

## 2026-12-13: the class-code test PASSED: with class-code 0x030200 or 0x030000 System Profiler's graphics pane shows Xenos, no restart (21:03 to 21:06 by `date`; recorded 21:06)

The run of the entry "the class-code test" below, under my claim from 21:03 to 21:06. The state was `au11`, booted 17:12:15, one processor, XenosGPU loaded, nothing loaded by hand. Commands: `tools/host/cc1/cc1-run.sh`. The raw records stay on this computer, because they name the account and the display.

**Two bugs in my script, both before any load:**
1. Tiger's `ps` has no `comm` (fixed to `ps -axc -o pid,command`, as the health check does).
2. The no-load link needs an address for the kext itself, since it is not loaded ("these modules don't have addresses set"). Fixed: the first page after the highest loaded kext.

Nothing was loaded at either stop, so `pre` simply ran again.

| | `pre` (B0) | `load b`: 0x030000 | `load a`: 0x030200 |
| --- | --- | --- | --- |
| class-code | `<00038000>` | `<00030000>` | `<00030200>` |
| `kextload` / `kextstat` | Tiger's `-n -t` and no-load link: exit 0 both | exit 0 / 1 line | exit 0 / 1 line |
| The reporter as root | exit 0, **0 lines**, 0 entries | exit 0, 22 lines, **1 entry** | exit 0, 22 lines, **1 entry**, byte-identical to `b` |
| PIDs (WindowServer, Finder, Dock, loginwindow) | four | the same four | the same four |
| Health | crash logs 19 | **HEALTH PASS** 21:05:31 (GPU suite 31 runs, 0 failed; Ethernet MD5; audio) | **HEALTH PASS** 21:06:04 (the same) |

- **Between the two (`unload`):** `kextunload` exit 0, 0 lines in `kextstat`, class-code back to `<00038000>`, and the kext's "back to 0x00038000" line in dmesg.
- **The entry, both times:**
  - "xenos": Chipset Model xenos, Type Display, Bus PCI, VRAM (Total) 8 MB, Vendor ID 0x1414, Device ID 0x5841, Revision ID 0x0001;
  - one display row: 1920 x 1080, 32-bit Color, Built-In Yes, Main Display Yes, Mirror Off, Online Yes, Quartz Extreme Not Supported, Core Image Not Supported.
  - The display's name is shown too; it stays out of the repository.
- **Shown:**
  - the pane is empty because of the class-code alone. With any value other than 0x038000 the same nub gives a full entry, with no IONDRVDevice and no other property.
  - The 8 MB matches the framebuffer's `IOFBMemorySize`, which the 20:49 reading says comes first. "xenos" matches the nub's `model`. Both sources are inferred, not traced.
- **Not shown:** whether the GUI System Profiler shows the same; the owner may look at 22:00.
- **Left loaded, by the tie rule written before the run:** `a` (0x030200), until the next restart. `sudo kextunload ~/osx360-platform/cc1/a/XenonClassCodeTest.kext` puts 0x038000 back. It is in the release line of 21:06.
- **The lasting fix:** a key in XenonPCI, off by default, that sets the property at `publishNub` (a later row, proposed to the lead). With it, "Quartz Extreme" and "Core Image" are the next things the pane reports for the GPU work, not a platform question.

## 2026-12-13: the class-code test, without a restart: built, and the criteria before the load (20:55 to 21:03 by `date`)

The lead asked at 20:50: show by experiment, tonight and without a restart, that the class-code is what empties System Profiler's graphics pane. The frame is the owner's of 19:00:56, which covers a driver loaded by hand under the claim.

**The kext: `XenonClassCodeTest`** (new folder; not in the top makefile's `KEXTS`, so never packaged).
- **Matching:** `IOPCIMatch` 0x58411414 in an `IOMatchCategory` of its own. The framebuffer and XenosGPU keep the nub.
- **`start()`:** copies the nub's 4-byte `class-code`, then sets it to the personality's `XenonClassCode`.
- **`stop()`:** puts the copy back.
- Nothing else is touched: no `registerService`, no power management.
- **Build:** on the G5 from clean, twice, the same executable both times (`7758d2c4…`), 0 warnings.
- **Imports:** 355, all among the 1,515 that the booting mkext's kexts already import (`XH26`'s union), 0 new.
- **Two bundles,** identical but for the plist value:
  - `a`: 197120 = 0x030200, PCI's 3D controller;
  - `b`: 196608 = 0x030000, the VGA class, as on the G5.

**The run:** `tools/host/cc1/cc1-run.sh` (`copy`, `pre`, `load b`, `unload`, `load a`).
- Every step needs the claim and stops at the first failure.
- The dry kit (fake ssh, desk and health) passed 9 cases: the pass path, no claim, load refused, wrong value, no entry, changed PIDs, health failure, no `pre`, and a second load.
- The reporter's text stays on this computer, not in the repository (it names the display).
- `b` goes first. A tie then leaves `a` loaded without a reload.

**Criteria, written before the load:**
- **P0 (`pre`):**
  - class-code reads `<00038000>`;
  - all four of WindowServer, Finder, Dock and loginwindow are running;
  - Tiger's `kextload -n -t` and the no-load link (`-n -s` with every loaded kext's address) exit 0 for both bundles;
  - the reporter's text as root (B0) is recorded with **0 device entries**. 1 or more would mean my reading of 20:49 was wrong: stop and report.
- **P1:** `kextload` exits 0, `kextstat` shows 1 line, and class-code reads the bundle's value (`<00030000>` for `b`, `<00030200>` for `a`).
- **P2:** `sudo system_profiler SPDisplaysDataType` exits 0 within 180 s with **at least 1 device entry**.
- **P3:** the four PIDs are the same as in `pre` (nothing restarted), and SSH answers.
- **P4:** **HEALTH PASS** with the crash-log count of `pre` unchanged. This includes the GPU suite when XenosGPU is loaded, the 8 MiB Ethernet MD5 and audio.
- **P5** (`unload`, between the two): `kextstat` shows 0 lines and class-code is back to `<00038000>`.
- **Outcome:**
  - **P0 to P4 for one value** shows the reading by experiment.
  - **P2 failing with P1 met** means the reading is incomplete. Stop and leave it.
  - **Which value stays loaded for the owner** (until the next restart): the one whose entry shows more of the fields the G5's entry shows (Chipset Model, Type, Bus, VRAM, vendor, device ID, a display row). On a tie, `a`, for two reasons:
    - Xenos is not VGA-compatible, and 0x0302 is PCI's class for such a display controller;
    - no Tiger kext matches either class (no `IOPCIClassMatch` for class 3; read 20:49).

## 2026-12-13: Leopard's E 68, read further: the restart needs no crash, launchd's 30 s idle shutdown is enough (reading only, host; up to 20:54 by `date`)

The lead's "the E 68 reading for Leopard as far as it goes", after the graphics pane. This adds to the entry of 19:17, "Leopard's E 68 read". Sources: launchd-258.25 (`launchd.c`, `launchd_core_logic.c`, `launchd_runtime.c` and `.h`, `launchctl.c`) and our XenonSMC. The 19:17 copies were not on disk, so they were fetched again.

**Every way Leopard's PID 1 and its first job end a boot after the root mount** [read]:
1. **PID 1 crashes** (SIGBUS, SIGSEGV, SIGILL, SIGFPE) → `sample`, then "We crashed …" (queued, not on the screen), `sync()`, `sleep(3)`, `reboot(0)`: a **restart**.
2. **SIGTERM to PID 1, or a `reboot2()` request from a root process** → `launchd_shutdown()` → every job stopped → `reboot(flags)` (`launchd_core_logic.c` l. 782 to 785, and l. 5718 to 5720 for `reboot2`).
3. **launchd's idle timeout.**
   - PID 1's message loop waits with a timeout of `RUNTIME_ADVISABLE_IDLE_TIMEOUT` = **30 s** whenever its busy count is 0 (`launchd_runtime.c` l. 1002 to 1007, `.h` l. 74).
   - When that timeout runs out with the count still 0, it calls `launchd_shutdown()` (l. 1023 to 1026).
   - The root job manager adds no reference of its own (`jobmgr_new`, l. 4580: only a manager with a parent does). Every started job adds one (l. 2684), and every reaped job takes it back (l. 2206).
   - The shutdown ends in `reboot(jm->reboot_flags)`. Nothing set the flags, so this is presumably 0, `RB_AUTOBOOT`: a **restart**.
4. **`launchctl bootstrap` halts:** "fsck failed!" (both `fsck -p` and `fsck -fy` failed) → `reboot(RB_HALT)`. The same happens after `/etc/rc.cdrom` or a failed netboot. A **halt**: our XenonSMC turns `kPEHaltCPU` into an SMC power-off, and `kPERestartCPU` into the soft reboot (`XenonSMC_Platform.cpp`). Whether the `lgp1` archive carried this XenonSMC was not compared.
5. **PID 1 exits or its exec fails** → kernel panic → hang (entry of 19:17).

**The order inside `launchctl bootstrap -S System`, PID 1's first and only job** [read, `launchctl.c` l. 1388 to 1548]:
- sysversion, hostname, loopback, `/etc/sysctl.conf`;
- `do_potential_fsck` (`fsck -p`, then `mount -uw /`);
- `mount -vat nonfs`, `dirhelper`, audit, BootCache;
- `_vproc_set_global_on_demand`;
- then `load_and_unload_cmd`, whose `launch_msg` is the first. The altivec thread's scan found that `launchd_msg_send` in libSystem runs `vxor` as its 14th instruction, before any branch, and predicted SIGILL there at the latest with AltiVec hidden (shared note `altivec-leopard-vecscan-2026-12-12.md`, their reading).

**So with AltiVec hidden, as on `lgp1`, the most likely chain is** [inferred from the reads above]:
1. `launchctl` dies of SIGILL at its first `launch_msg`, before any LaunchDaemon is loaded.
2. PID 1 reaps it normally. Its own vector words sit only in `job_reap`'s anonymous-job and wait4-failure branches (the `memset` of `ru`, l. 2165 to 2196), and neither runs here.
3. The busy count drops to 0, and 30 s later the idle timeout calls `launchd_shutdown()`. With no jobs left, that ends in `reboot(RB_AUTOBOOT)`.
4. The kernel prints "syncing disks", "Killing all processes" and "continuing" (the first run's "Continue"), then `PEHaltRestart(kPERestartCPU)` → XenonSMC's soft reboot.
5. The console starts its own system → E 68 with the Leopard disk attached (cause still unknown).

- This needs no crash of PID 1. It explains why nothing from a LaunchDaemon (loginwindow, WindowServer) ever appears, and why the restart comes after a pause rather than at once.
- **The alternative, a halt** (path 4: `fsck_hfs` itself crashing → "fsck failed!" → power-off), would switch the console off, not show its error screen. That fits the owner's account less well.

**What would tell, cheaper than the 19:17 list** (nothing built, Leopard parked):
- **The time from "BSD root" to the shutdown lines.**
  - About 30 s plus the fsck: the idle shutdown.
  - About 3 s after a crash: PID 1's own crash.
  - The owner's video of 11:14 could show this, if it is kept.
- **The Leopard disk's `/var/log/launchd-pid1.crash`** (written by `sample` on a PID 1 crash, once the root is writable) and `/cores`. This means reading the disk on the G5 or the PC, which needs the owner's hands.
- **The fix belongs to `altivec`** (AltiVec visible or emulated on Leopard), not to the platform. The 19:17 step 2 (XenonSMC printing the PEHaltRestart type and the caller) would still name `launchd` in both restart paths, so it cannot split them. The 30 s can.

**Saved**, never run, read with `python3 -I`: `session-baseline/2026-12-13-e68-src/`, from https://raw.githubusercontent.com/apple-oss-distributions/launchd/launchd-258.25/launchd/src/ (`launchd.c`, `launchd_core_logic.c`, `launchd_runtime.c`, `launchd_runtime.h`, `launchctl.c`) and https://raw.githubusercontent.com/apple-oss-distributions/xnu/xnu-1228.15.4/ (`bsd/kern/kern_shutdown.c`, `bsd/kern/bsd_init.c`, `osfmk/ppc/trap.c`; fetched, not used beyond the 19:17 reading).

## 2026-12-13: what empties System Profiler's graphics pane, and the smallest change that would fill it (reading and two looks; nothing built or changed; up to 20:49 by `date`)

The lead's question, sent after my message of 20:44, asked me to follow the lead I gave there. The source is Tiger's `SPDisplaysReporter` (MD5 `0d8ecd86…`): `otool -tV` on the G5, with each method's base register (Objective-C methods take their entry address from r12) and its strings, selectors and CFStrings named by a script. Everything below is read from that code unless marked.

**1. What leaves the list empty: the class-code test, not the IONDRVDevice tests.**
- **Where the list comes from:** the method at 0x2124 (`initWithRootRegistryEntry:` on the root entry). For each `IOPCIDevice` from `IOServiceGetMatchingServices`, it:
  1. needs a first child in the IOService plane whose properties can be read;
  2. makes an `SPDisplaysDevice`;
  3. adds that device to the list only if one of these holds:
     - `device_type` is "display", or the class-code's upper half is 0x0003; **and**
     - the whole class-code word is **not 0x00038000**. At 0x2400 to 0x2438 the reporter compares the four bytes of `class-code`, as one word, with the constant 0x00038000. Only when they differ does it add the device to the list (`addObject:`). When they are equal, it goes on to the `IOAGPDevice` name test, which a PCI device fails, so the device is left out;
     - or the class name is `IOAGPDevice`.
- **Why `xenos@2` is skipped:** it has `device_type` "display" and class-code `<00038000>` [measured at 20:47], so it falls out at exactly that test. The value is the hardware's own PCI class register: OpenBIOS `pci.c` line 1365 sets `class-code` from config space, and `pci_database.c` lists Xenos under the display subclass "other" (0x80). Nothing else in the list has class 3, so the list is empty.
- **The IONDRVDevice tests are details, not gates:**
  - The first one (0x1c9c, in the method at 0x1b70) only fills a dictionary of display nodes.
  - The second one (0x4584) only chooses what is handed to the function at 0x276c: the framebuffer's parent if it is an `IONDRVDevice`, another entry if not. That function fills a display's resolution, depth, online state and EDID through CoreGraphics, and it is called in both cases. Whether it then finds our display was not followed.
- **A detail for any test:** the display rows need the reporter to run as the console user or as root (`SCDynamicStoreCopyConsoleUser` and `geteuid` at 0x1bd8 and 0x27ac). The device entry itself does not.

**2. The G5 as the reference** [measured at 20:46; Leopard's registry, Tiger's reporter logic applied to it]:

| | G5 (Quadro FX 4500) | Xbox (`xenos@2`) |
| --- | --- | --- |
| PCI device | `NVDA,Parent@0`, `IOPCIDevice`, class-code `<00030000>`, `device_type` "NVDA,GeForce", `model` "Quadro FX 4500", `vendor-id` 0x10de, `VRAM,memsize`, `rom-revision`, `AAPL,slot-name` | `IOPCIDevice`, class-code `<00038000>`, `device_type` "display", `model` "xenos", `vendor-id` 0x1414, `AAPL,vram-memory`, no `VRAM,memsize` |
| Between the device and the framebuffer | two `IONDRVDevice` nubs (`NVDA,Display-A@0`, `-B@1`; `device_type` "display", `VRAM,memsize`) | nothing: the framebuffer sits on the PCI device |
| Framebuffer | `NVDA` (`IOFBMemorySize` 512 MiB) | `XenonFramebufferTest` (`IOFBMemorySize` 8 MiB), then `display0` → `AppleDisplay` |
| Pane | "NVIDIA Quadro FX 4500", Type Display, PCIe, VRAM 512 MB, vendor 0x10de, device 0x009d, two connectors | empty |

The G5 passes the 0x2124 test with class-code 0x030000. The missing `IONDRVDevice` layer only matters for the details above.

**3. The smallest change that would give the pane an entry: one property.**
- **The change:** the `class-code` property of `xenos@2` set to something other than 0x00038000 that keeps base class 3. Candidates:
  - 0x00030000 (VGA, as the G5's card);
  - 0x00030200 (3D controller; the reporter has a label for it, `spdisplays_3dcontroller`, and it fits Xenos, which has no VGA).
- **No driver matching changes:**
  - No kext in Tiger's Extensions matches display class by `IOPCIClassMatch`; the only class matches there are 0x02, 0x06, 0x07 and 0x0c [measured 20:47, three plugin levels]. Nothing matches `pciclass,03`.
  - `XenonFramebufferTest` matches `IOPCIMatch 0x58411414` [read in `XH26.MKE`].
- **Where it can be made:**
  - **XenonPCI (`platform`)**, the IOPCIBridge subclass that publishes the nubs: an override of `publishNub` sets the property on the Xenos nub (vendor 0x1414, device 0x5841) before `super::publishNub`. XenonPCI already imports `__ZN11IOPCIBridge10publishNubEP11IOPCIDevicem` [`nm -u`], so there is no new kernel import. Off unless a key in XenonPCI's personality names the value.
  - **`XenonFramebufferTest` (`gpu`):** set it on its provider in `start`, after matching.
  - **OpenBIOS (`firmware`):** set it in `xenos_config_cb`. This changes the device tree for every start, so it needs a firmware profile.
  - XenonPCI is the smallest of the three in our own files, and it runs before anything reads the nub.
- **What the entry would show** [inferred from the code, not run]:
  - one device with the PCI device's properties (vendor 0x1414, which is not in the reporter's vendor table);
  - "VRAM" from the framebuffer's `IOFBMemorySize` (8 MB), which the reporter reads before `VRAM,memsize`;
  - one display row (`spdisplays_display`), with its resolution and depth if the CoreGraphics lookup at 0x276c matches our display;
  - the model name: not followed.
- **Not shown:** that nothing later in the reporter drops the device again. A test needs one start with the key, then `system_profiler SPDisplaysDataType` as the console user.

**Saved:** nothing new from the web. Apple's reporter and its disassembly stay in the scratchpad and on the G5 (`osx360-build/platform/spdr-tiger/`), never in a repository.

## 2026-12-13: why `ioreg -l` stops at `options`, and System Profiler's graphics pane (reading and one look, nothing changed; 20:37 to 20:44 by `date`)

The lead's question of 20:36, on `gpu`'s note of 19:26. Sources: Tiger's `xnu-792.24.17` and `IOKitTools-34` (Tiger's `ioreg` prints 34's usage, with `-x`), our XenonPlatform, and Tiger's `SPDisplaysReporter`.

**Why `options` hands out nothing** [read, unless marked]:
- **How the node is made:** `IODTPlatformExpert::processTopLevel` makes an `IODTNVRAM` from the device tree's `/options` (OpenBIOS has one) and attaches it to the platform expert, XenonPE. `IODTNVRAM::init` replaces the node's properties with an empty dictionary, so OpenBIOS's options properties are dropped.
- **Why it refuses:** `IODTNVRAM::serializeProperties` returns false while `_ofDict` is 0, and so do `getProperty` and `setProperty`.
- **When the dictionary would be made:** `_ofDict` is made only by `initOFVariables`. That runs only at the end of `IODTNVRAM::registerNVRAMController`, when a driver registers an `IONVRAMController` with the platform expert. Even then, the 8 KiB image read through the controller must hold a partition named `common`, and the walk must be the new-world one, which XenonPE sets.
- **Why it never happens here:**
  - Nothing on the Xbox registers a controller. XenonPE only publishes the resource `IONVRAM`, so `IOKitResetTime` does not wait 30 s (`XenonPE.cpp`, the TODO there).
  - None of the 8 kexts in `XH26.MKE` imports `IONVRAMController`'s symbols [`nm -u`].
- **How ioreg stops:**
  - `is_io_registry_entry_get_properties` turns the false into `kIOReturnUnsupported`.
  - `ioreg` asks for an entry's properties only with `-l`, or when the entry matches `-c` or `-n`.
  - Its `assertion()` then prints "can't obtain properties" and exits with 1.
- **So** `ioreg -l` stops at `options` whatever `-c` is given. `ioreg -c IODTNVRAM` stops there too [measured 20:39: the error, exit 1], while `ioreg -c IOPCIDevice` runs through [measured 20:39].

**The smallest change in XenonPlatform that lets the node hand out properties** [designed, not built]:
- **What it does:** give `IODTNVRAM` an 8 KiB image in RAM through `registerNVRAMController`. The image holds a `common` partition (signature 0x70, 0x800 bytes, empty) and one free partition for the rest (`wwwwwwwwwwww`, 0x7f).
  - `IODTNVRAM` reads the image once and carves its panic-info partition out of the free one. Then `_ofDict` = { `boot-args` = "" }, and `options` hands that out.
  - `nvram` writes would land in RAM and be lost at power-off.
  - The image must be well formed: the partition walk follows each length field and never checks for 0, so an all-zero image would loop forever at boot (IONVRAM.cpp lines 85 to 128).
- **No new kernel imports:**
  - A real `IONVRAMController` subclass would need 5 imports that no kext in the mkext has: its metaclass, constructor, destructor, `start` and `sync`. Rule 12 forbids that.
  - The way around it: an `IOService` subclass of ours whose first new virtual methods are `sync`, `read` and `write`, in `IONVRAMController`'s order. They take the same slots after IOService's table, since both are built against the same SDK header.
  - XenonPE hands that object to `super::registerNVRAMController`. XenonPlatform already imports `__ZN18IODTPlatformExpert23registerNVRAMControllerEP17IONVRAMController` through its vtable [`nm -u` on d25].
  - `IODTNVRAM` uses the controller only through `read`, `write` and `sync` (lines 74, 210, 211) and never casts it. That the borrowed layout matches the kernel's is inferred, not shown.
- **Off by default:** a key `XenonNVRAMImage` in XenonPE's personality; without it nothing is called. With it, the boot changes in three places [read]:
  - at XenonPE's start, `IODTNVRAM` gets its controller;
  - at every halt and restart, `IODTPlatformExpert::haltRestart` calls `dtNVRAM->sync()`, which writes the 8 KiB image to RAM;
  - at a panic with `XenonPanicScreen` off, `IODTPlatformExpert::savePanicInfo` saves into the image and returns non-zero instead of today's 0. What the kernel then does differently is not read.
  - A test needs a profile of its own and a sitting.
- **Not chosen:** removing `/options`, either in an override of `processTopLevel` or in the firmware. Then there is no `IODTNVRAM`, `ioreg -l` passes, and `nvram` finds nothing. The question was how the node hands out properties.

**System Profiler's graphics pane does not depend on it** [read from Tiger's `SPDisplaysReporter`, 49,548 bytes, MD5 `0d8ecd86cbe003668655177ad87dbf86`, `otool -tV` on the G5]:
- The reporter asks for properties (`IORegistryEntryCreateCFProperties`) only from these entries:
  1. `IOPCIDevice` matches and each one's children (the methods at 0x1d20 and 0x2124);
  2. `IONDRVDevice` matches (0x1d20);
  3. the parent of every `IOFramebuffer`, and that parent's whole subtree (0x33d0);
  4. for each display CoreGraphics lists, its framebuffer's parent, which is tested for `IONDRVDevice` (0x1b70).
- `options` is a child of XenonPE: it sits under no PCI device and under no framebuffer's parent. So the change above would repair `ioreg -l` but not the pane [inferred from the code; SPSupport, the private framework the reporter links, is not read].
- **What empties the pane is not shown.** For `gpu`, what was read:
  - `XenonFramebufferTest` (`IOFBMemorySize` 8 MiB) sits under `xenos@2`. That is an `IOPCIDevice` with class-code 0x038000 and model "xenos", without `VRAM,memsize` [measured 20:39].
  - In two places the reporter tests a framebuffer's parent for `IONDRVDevice` (0x1c9c and 0x4584), and `xenos@2` is not one. Whether that test empties the pane is not shown: the branch after it was not followed.

**Saved, each in a folder of its own, never run, read with `python3 -I`:**
- `session-baseline/2026-12-13-iodtnvram-src/`, from https://raw.githubusercontent.com/apple-oss-distributions/xnu/xnu-792.24.17/ (`iokit/Kernel/IONVRAM.cpp`, `iokit/IOKit/IONVRAM.h`, `iokit/Kernel/IOPlatformExpert.cpp`, `iokit/IOKit/IOPlatformExpert.h`, `iokit/Kernel/IOUserClient.cpp`, `iokit/Kernel/IORegistryEntry.cpp`, `iokit/IOKit/nvram/IONVRAMController.h`) and https://raw.githubusercontent.com/apple-oss-distributions/IOKitTools/IOKitTools-34/ioreg.tproj/ioreg.c (and `IOKitTools-21`, the same).
- Apple's reporter, copied from the Xbox, and its disassembly are in the scratchpad and on the G5 in `osx360-build/platform/spdr-tiger/`, never in a repository.

## 2026-12-13: I1 built: XenonPlatform 0.0.5d25 and `XI1.MKE`, the runner dry-run; not run (host lane, 19:25 to 19:58 by `date`)

The lead's "yes, build I1" (after 19:24) asked for four things. This entry answers them in order, and the run's criteria are written before any run. The run needs the owner's own words; the lead puts it to the owner.

**What changed from the 19:24 proposal:** the devices go to **PIR 3**, not PIR 2. Vector 0x58 (the GPU's) is held toward PIR 2 and fired there at priority 0 on 11-24 [measured]. PIR 3 is core 1's other thread, so H-dev's prediction is unchanged: a holder on core 1 (PIR 2 or 3). Whether 0x58 is held toward PIR 3 as well is not known; if it is, it gets the handling thread 0 gives it (below).

### 1. Where the routing register comes from
- **Linux** [read] (`arch/powerpc/platforms/xenon/interrupt.c` in Free60's `patch-7.3-xenon0.30.diff`, saved 12-11, `session-baseline/2026-12-11-linux-tlbie-src/`): `connect_pci_irq(prio, target_cpu)` writes `bridge_base (0xea000000) + 0x10 + 4 × bridge IRQ` with the bits of its comment:
  - 0x00800000 "enable(?)", 0x00200000 "latched", 0x00003F00 "cpu target" = `(1 << target_cpu) << 8`, 0x00000080 "level sensitive", 0x0000007F the vector >> 2.
  - `iic_unmask` always passes `target_cpu` 0. Linux 3.10.7 (`patch-3.10.7-xbox0.11.1.diff`) writes `0x0800180 | vector/4`, also thread 0.
  - `disconnect_pci_irq` writes 0. Linux never reads these registers.
  - Each thread's controller block (`iic_base + cpu × 0x1000`) is set up by that thread itself: `xenon_init_irq_on_cpu` from `smp_xenon_setup_cpu`, with priority 0 and WHOAMI `1 << cpu`.
- **The firmware** [read] (`openbios_osx360`, `arch/ppc/xbox360/init.c`, the arch init after `ob_pci_init`): writes 0 to all 16 bridge registers, then acknowledges thread 0's block until 0x7C and EOIs it.
- **Tiger with d24** [read]: `XenonInterruptController::start` writes 0 to all 16. `enableVector` writes `BIT23 | (1 << 8) | 0x80 | vector >> 2`, Linux's word for target 0. `disableVectorHard` writes 0. Every secondary block runs at priority 0x74 (IPIs only).
- **Where the sources are silent** [unknown]:
  - whether a target other than thread 0 works (no source writes one);
  - whether the registers read back what was written (no source reads them);
  - what the bridge does with a level source that is still asserted when its target changes.
  - The firmware's order (disconnect, then acknowledge) suggests that a delivered vector stays in a block after a disconnect [inferred].

### 2. Read-back, the way back, and an interrupt pending at the move
- **Read-back:** `xhwbeat devirq read` reads the 16 words through the mapped bridge and prints them next to the shadow, the last word d25 wrote. It is a request of its own, never part of a move, because no source reads these registers.
  - The run makes it D0, on one processor, before anything starts. A read that differs from the shadow is recorded, and the read after the move is then not judged.
- **The way back:** `xhwbeat devirq 0` is the same procedure toward thread 0. It is always allowed.
  - The secondary stays at priority 0 until it parks, so anything still delivered to it is handled.
  - XenonCPU refuses to stop the thread that has the devices.
- **Pending at the move** (d25's order, `moveDeviceInterrupts`):
  1. The new thread opens first, then `sDevPIR` changes, so any source Tiger enables from then on goes to the new thread.
  2. Every enabled source is masked (0), and the code waits 10 ms of time base. The old thread keeps priority 0 and takes what was already delivered to it; PIR 0 and an open secondary both handle device vectors.
  3. Each source that Tiger has not disabled meanwhile is reconnected to the new thread.
  - All sources are level-sensitive (bit 0x80), so one still asserted is delivered again after the reconnect [inferred from "level sensitive"; not shown].
  - Not excluded [unknown]: one source handled on two threads at once, if the bridge redelivers before the old thread's EOI. D1b's "PIR 0 +0" would show any delivery to PIR 0 after the move.

### 3. What runs the handlers on PIR 3, from the code
- **`XenonInterruptController::handleInterrupt` had two PIR-0 assumptions; d25 changes both:**
  - the stray test (`pir != 0` drops device vectors): an open secondary now handles them;
  - the final EOI (EOI plus EOI-auto-update, as on thread 0): an open secondary now ends with a plain EOI and priority 0 written explicitly, as its IPIs. The auto-update reopened a secondary to 0 on 11-24 [measured]; d25 does not rely on that.
  - The acknowledge register is already per thread: `readICReg64(pir, Ack)` in the taking thread's own block. Unchanged.
- **`enableVector` wrote target thread 0:** it now writes `sDevPIR`. Without this, Tiger's re-enable of a level source (SATA and Ethernet disable and re-enable on every interrupt through `IOInterruptEventSource`) would send it back to PIR 0.
- **XenonSATA and XenonEthernet:** `IOInterruptEventSource`, whose actions run on the work loop. No CPU number or PIR in their code (grep).
- **XenonSMC:** `IOFilterInterruptEventSource`. The filter reads the message and takes `_lock` with `IOSimpleLockLockDisableInterrupt`, so it is safe on any processor [read].
- **XenonAudio:** a filter that acknowledges at the controller and counts against a time-base window. All six time bases are synchronized (`XenonSMPNoTimebaseSync`). Its counters are written only in the filter, one delivery at a time.
- **USB (OHCI/EHCI):** Apple's drivers, not ours. Whether they have ever taken an interrupt on a second processor is not known. D1b counts the root disk's EHCI traffic, and D2's health check exercises it.
- **Vector 0x58** (not a bridge interrupt; the controller cannot mask it): on an open secondary it takes thread 0's path, silenced at the GPU when no driver is registered. The move is refused if `XenonGPUInterrupt` is off (that path panics) or a driver is registered on 0x58 (its handler on another thread is untested). hw26 has `XenonGPUInterrupt` on and no XenosGPU.
- **The hang watch:** counts external interrupts per PIR (`xhw_marks[pir]`) and has no PIR-0 assumption for them. PIR 0 keeps the decrementer and its IPIs.

### Build and archive [measured]
- **Code:** `platform/hw1-hangwatch` `3f2edc9`, XenonPlatform 0.0.5d25, on d24 `68edb45`. `main`'s 56 newer commits touch no XenonPlatform file.
- **Host tests:**
  - `test/devirq_test.c` all passed: the word equals d24's for every vector 0 to 127, and Linux 7.3's for every vector and target 0 to 5. The refusals pass. The text is at most 681 characters and never runs past its buffer.
  - `xhw_test` PASS, 0 failures.
- **G5 builds:** two clean builds (`d25a`, `d25b`), identical `0c6bb9f6ade6e0864922bedaea26c0a4`, 0 warnings. The G5 source equals the commit (24 files). 502 imports, the list identical to d24's. No 64-bit division. The d24 reference build reproduces hw26's `8729cba5…`.
- **`xhwbeat-d25` `737f8a7f…`** (G5, 10.4 SDK, `-Wall` clean): the same libraries as the tested `xhwbeat-d23`.
- **`XI1.MKE` `4820a56275dbc0a7c936cf4ebf813257`**, 510,464 bytes, exactly `XH26.MKE`'s length:
  - Built by `mk-xi1.py` (`e6bca0b7…`) from `XH26.MKE` `08f47253…`, using `repack_platform.py` (`832bbd16…`) to append, then laid out without dead bytes and padded with zeros to XH26's length.
  - Every entry was read back. The other 7 kexts are byte-identical (executables and plists); XenonPlatform's executable is d25's.
  - Leopard's `mkextunpack` on the G5 agrees (7 identical, XenonPlatform different).
- **Decision 34:** `Info.plist.i1` `96fdb233…` = `Info.plist.hw26` (`8c471c17…`, the tested one) with one key added: XenonPE's `XenonDeviceInterruptMove` = 3. XenonCPU's and XenonInterruptController's personalities and the top-level keys are unchanged.
- **Where it is:** G5 `osx360-build/platform/i1-mkext/` with `MD5SUMS`.
- **Left for the lead and `firmware` at a free desk:**
  - Tiger's `mkextunpack` and the no-load link check;
  - the ELF. `xbox360-profile-elf.py` takes the shorter name `XI1.MKE` (it pads with NULs).
  - Names proposed, the lead's to reserve: entry `i1`, `I1.ELF`, `XI1.MKE`, `kboot.conf.before-i1.bak`.

### 4. The run (`session-baseline/2026-12-13-i1/next12.sh` `8ebd4834…`): criteria written before any run
Use: `OWNER_WORDS='…' PARTS=15 NO_ARM=0 ./next12.sh I1 "1 2 3 5" "5 3 2 1"`, on a fresh `i1` boot with the desk held by `platform`. It is next11.sh (hw26's five, T11's set, the observer on PIR 4, the marks at 15) with these additions:
- **Boot:** ioreg shows `"XenonDeviceInterruptMove" = 3`; otherwise nothing is done.
- **D0, on one processor after O6, O4, O1 and O2:**
  - `devirq read` gives device PIR 0, permitted 3, only PIR 0 open, no move yet, every enabled word to thread 0, and a read line present.
  - The read-back's equality is recorded, not judged. Any FAIL: nothing started.
- **D1, at five up after O3's reads, no load** (`storm-after5d.sh` `8dd2c147…` waits for `devirq.go`):
  - **D1a,** `devirq 3`: exit 0, device PIR 3, last "moved", PIR 3 open, the same sources as D0, all masked and reconnected to PIR 3.
  - **D1b,** two `devirq show` 30 s apart: handled on PIR 3 +60 or more (the runner's pings alone are 5 a second), on every other PIR +0, vector 0x58 +0.
  - **D1c,** `devirq read`: read = shadow and each word to PIR 3; not judged if D0's read differed.
- **D2,** `xbox-health.sh --no-gpu-suite` (SSH, the desktop, an 8 MiB Ethernet round trip, audio): HEALTH PASS, the handled count rising on PIR 3 only, and the hang watch's fires unchanged over D1 and D2.
- **GO, only if D1a, D1b, D1c and D2 all pass:** the storm for 120 min from GO, then the run ends (`.endnow`).
  - **NO GO** (any FAIL): `devirq 0`, no storm, the run ends; the record says why.
  - So a dead network or a refused move shows before the 120 minutes.
- **END (not a hang):** the storm stopped, `devirq 0` (BACK: device PIR 0, all words to thread 0), PIR 3 stopped last (it is left out of RSTOPS), then the health check.
- **A STOP:** nothing is done; the photos as for T11.
- **Dry runs** 19:46 to 19:56, behind a fake ssh fed with D24a's recorded reads and with `devirq` texts made by `xdi_format` itself; 15 cases, each as intended:
  - the full pass (GO, the way back, PIR 3's stop);
  - NO GO for a PIR-0 leak, a 0x58 on PIR 3, too few interrupts, a health FAIL, a hang-watch fire, a refused move, and a dead network after the move;
  - GO with D1c NOT JUDGED after a differing D0 read;
  - a hang after GO (nothing done after it);
  - nothing started for a wrong key, a wrong `xhwbeat-d25`, a desk held by another thread, and no owner words.

**What each outcome means:**
- **A hang with the holder on core 1 (PIR 2 or 3), place 8, stage 3:** the hang followed the device load to the core with both threads in Tiger. H-dev is supported; the device interrupts on a two-thread core are part of the cause.
- **A hang with the holder on core 0 (PIR 0 or 1), as all six before:** the device load is not needed on the holder's core. H-core0: something of core 0 itself, the boot thread or its firmware state (PIR 0 still takes the decrementer and its IPIs).
- **No hang in 120 min of storm:** the device load on core 0 is needed for the hang.
  - At the rate of the five with the marks alone (T11 4.6 min, D24's 33.7 min: 2 hangs in 38.3 min) a clean 120 min has a chance of 0.19 %.
  - Even at the slowest rate seen with five (all four hangs, the switch runs included: 431.0 min, 4 hangs) it is 33 %.
  - Next would be 0, 2, 3 with the devices on PIR 3, to see whether core 1 then hangs.
- **A NO GO:** no answer on the hang. The record names the step (a refused or failed move, a source left on PIR 0, 0x58 on PIR 3, or a dead network or audio).

**Not covered:**
- the observer's slots name only PIR 0, 1, 2, so a holder on PIR 3 is named from L and the PerProcTable, as in T11;
- the boot itself is hw26's except for XenonPlatform (key and code), so a hang in the first 120 s on one processor would be d25's and not the move's;
- one run is a weak rate, as for every five so far.

## 2026-12-13: the hang's cause, next test proposed: I1, the device interrupts moved from core 0 to PIR 2 (host only; nothing built, nothing run)

**What the runs so far separate, and what they do not:**
- **Every hang had both threads of core 0 in Tiger** (PIR 0 and 1), and every named holder is a core 0 thread: PIR 0 four times, PIR 1 twice. All were at place 8, stage 3, after `tlbsync`, at `ptesync`.
  - Core 1 with both its threads in Tiger (PIR 2 and 3, in 0, 2, 3 and 0, 2, 3, 5) ran 683 min without a hang.
  - Queue 71: no register difference marks core 0.
- **What does single out core 0 is the device load.** Every device interrupt goes to PIR 0 (`enableVector`: the PCI bridge's target field is thread 0 only, read). In E47, PIR 0 took 1,167,275 external interrupts against about 50,000 elsewhere (IPIs; queue 71's entry).
  - Each of them means non-cacheable accesses on core 0: the interrupt controller's acknowledge, priority and EOI registers, the bridge, and the drivers' registers.
- **The handbook's `ptesync` holds at issue and stops both threads of the core** (correction 6; queue 71's entry).
  - A non-cacheable access by one thread that does not complete would keep its sibling's `ptesync` from completing. The core would then stand with the lock held at stage 3, as seen six times. This is a hypothesis (call it H-dev), not shown.
  - Its rival, H-core0, is something about core 0 itself: the boot thread, the firmware's setup of that core, or the GPU's routing.
- **The runs so far cannot tell H-dev from H-core0:** the device load and core 0 have always been together.

**I1, the test that separates them:**
- **The setup:** `hw26`'s set (marks only, parts 15, the observer on PIR 4) plus a switch that moves every PCI bridge interrupt to PIR 2 (core 1) after the five are up. Then the five, PIR 0, 1, 2, 3, 5, under `fork-storm.sh`: 120 min or a hang.
- **The rate to expect:** the five hung after 4.6 and 33.7 min without switches.
- **Predictions, written before any build:**
  - **H-dev:**
    - a hang with the holder on core 1 (PIR 2 or 3) at place 8, stage 3; or none in 120 min if core 1's two threads need the device load *and* something of core 0's;
    - PIR 2's external count rising instead of PIR 0's, in any case.
  - **H-core0:** a hang with the holder on core 0, as before, at a rate like the five's.
  - **A clean 120 min:** the device load on core 0 is needed for the hang. The next run is 0, 2, 3 with the devices on PIR 2, to see whether core 1 then hangs.
- **Pass criteria for the switch itself (before the 120 min):**
  - PIR 2's external count rises and PIR 0's drops to IPIs only, within 30 s;
  - the network (ping), the USB root disk (the recorder's fsync), the SMC (the sensor poll) and the audio keep working;
  - no stray-vector count rising on PIR 0;
  - the observer's rows as before.

**The build it needs** (XenonPlatform 0.0.5d25 on `platform/hw1-hangwatch`, from d24, the executable of `hw26`):
- **Off unless asked:** a plist key `XenonDeviceInterruptMove` (absent = as before). Without it the command is refused, and the boot is always as before. The move is made at run time, after the processors are up, by a new `xhwbeat devirq N` (N = 0 or 2).
- **`XenonInterruptController`, read and sized:**
  - a global device PIR (0 by default) replaces the fixed `pir != 0` in the handler's stray-vector test and in the EOI choice;
  - the device PIR is opened (priority 0) by itself, on an IPI, before the bridge targets are rewritten;
  - each enabled bridge register's target field is rewritten from `1 << 0` to `1 << N` (`kXenonPCIBridgeRegIntTargetCPUShift`). It is taken to be the logical ID mask [inferred: `enableVector` writes `1 << 8` for thread 0, whose logical ID is 1, and `initCPUBlock` gives PIR n the ID `1 << n`];
  - the old device PIR then closes to 0x74 at its next EOI;
  - `enableVector` uses the device PIR for sources enabled later.
- **Level-triggered sources** (`getVectorType`) dropped in flight on the old thread are taken again by the new one [inferred].
- **`XenonCPU`:** refuse to stop the device PIR (as `XenonSMPReleaseThread` refuses the observer). The runner moves the devices back to 0 before any stop.
- **The GPU vector 0x58** is held toward PIR 2 (11-24: with priority 0 there it panicked once). On the device PIR it takes the same path thread 0 has today: dispatched, or silenced at the GPU when no driver is registered. XenosGPU is not loaded in `hw26`.
- **Size:** about 100 lines in three files plus the tool's subcommand. A host check of the bridge-word arithmetic, the G5 build, the mkext rule, decision 34, Tiger's link check, and a dry-run runner (next11 with a `DEVIRQ=2` step after the five are up).

**Not done:** nothing built. This waits for the lead's word. It is a change in the interrupt path, and the run needs the owner's words (more than one processor).

## 2026-12-13: `a3p` for 22:00: the boot check `a3p-boot-check.sh`, the run's command line, and what a photo must show (the lead's request after it checked row 83, received before 19:18; nothing run)

**Not decided:** the run. It starts more processors on the default's drivers, and section 12 needs the owner's own words for that run. Staging is a sitting too, with the owner's go.

**The boot check** (`tools/host/smp6r/a3p-boot-check.sh`, this commit; reads only, except HEALTH):
- Run it by the holder at the eject press, from the `osx360` folder. Its criteria were written before any a3p start:
  - B1 SSH within 300 s;
  - B2 `hw.ncpu` 3 and `hw.availcpu` 3;
  - B3 this boot's "SMP enabled for thread mask 0x15" and "release routine installed, thread mask 0x15" 0 to 600 s after the boot, and no "Failed to start CPU" or "is not enabled" line in it;
  - B4 the XenonPE keys of an a3p boot;
  - B5 HEALTH PASS (`xbox-health.sh --no-gpu-suite`, main's in the lead's working folder, or `HEALTH=`).
- It also prints, without judging: the boot kind (`vm_page_bootstrap`), the kexts, the desktop processes and panic.log.
- **Dry run** behind the fake ssh with a stub health script, five cases:
  - a pass ("A3P BOOT PASS");
  - a default boot (B2, B3, B4 FAIL);
  - no SSH (B1 FAIL: "the owner's photo of the whole screen first, nothing else");
  - a CPU start failure in the boot (B3 FAIL);
  - a health failure (B5 FAIL).
- `--dry` prints the plan and finds main's `xbox-health.sh`.

```
worktrees/drivers-platform/tools/host/smp6r/a3p-boot-check.sh session-baseline/2026-12-13-a3p/boot1.txt
```

**The run** (under `platform`'s claim, on the owner's words for this run, after A3P BOOT PASS). From the `osx360` folder:

```
OWNER_WORDS='<the owner's words, with their time>' worktrees/drivers-platform/tools/host/smp6r/a3p-start.sh session-baseline/2026-12-13-a3p/R1 +420
```

- It checks A1 to A5, notes "ANNOUNCED", waits 5 s and starts `smp6r-run.sh` detached.
- It waits for the end and notes END or HANG at the desk.
- If the waiting shell is lost: `a3p-start.sh --wait session-baseline/2026-12-13-a3p/R1`.
- To end early on the lead's word: `touch session-baseline/2026-12-13-a3p/R1/.endnow`.

**If the boot hangs** (B1 FAIL):
1. One photo of the whole screen, before anything else.
2. The owner's words: did the screen change after the eject start, and what does the power light show?
3. Then the boot safety protocol: power off, `kboot.conf` back from `kboot.conf.before-a3p.bak`, a cold boot, the checksums.

What I read from the photo:
- whether it shows the kernel's text, the grey screen or our panic screen;
- in the text, whether "SMP enabled for thread mask 0x15" and the release line are there, and what follows them. The two processors start in `XenonCPU::start` during the drivers' matching, before the root mount; `smp1b` (11-24) stalled there before the interrupt fix;
- on a panic screen: its text and the processor named.

**If the run hangs** (STOP, exit 3; no marks in the default):
1. Nothing is done to the Xbox until the photo.
2. One photo of the whole screen.
3. The owner's words: does the mouse pointer move; what does the menu bar's clock read; what does the power light show?

What I read:
- from the photo: a panic text, or a frozen desktop, and when it froze (the menu bar's clock against the last heartbeat);
- from the host's records, already written by the runner:
  - the last value of the lock word at 0x5180 in `kw.log` (1: the TLB lock held, as in every hang so far; 0: another kind of hang);
  - the recorder's last line in `rec-live.txt` (which of c0, c1, c2 stopped counting decrementers: logical 1 is PIR 2, logical 2 is PIR 4);
  - the load's last burst;
  - the ping (whether the network stopped too).

## 2026-12-13: Leopard's E 68 read: most likely a software reboot after the root mount, not a hardware reset (the lead's item 4 of 19:03; reading only, host)

The lead's question: what resets the machine after "BSD root: disk2s3" on `lgp1`? Both runs ended in the console's own "System Error" screen, E 68, and the first run's last line was "Continue" (the owner's words).

**Read** (public sources, saved in folders of their own; addresses in `coordination/notes/lead.md` 19:17):
- **A panic does not restart.** `Debugger()` in xnu-1228.15.4 `osfmk/ppc/model_dep.c` (l. 638 to 643) ends a panic with `PEHaltRestart(kPEHangCPU)` on a non-embedded system, so the machine hangs. Our Tiger hangs too stood for hours without a reset.
- **Our only restart path is XenonSMC.**
  - `XenonSMC::peHaltRestart(kPERestartCPU)` calls `rebootPowerOff(true)`, the SMC's soft reboot.
  - So does a power-button event (`handleInterrupt`).
  - Every restart ends in the console's own start chain (CLAUDE.md, section 12).
- **The kernel's reboot path prints "continuing".** `boot()` (xnu-1228.15.4 `bsd/kern/kern_shutdown.c`) runs, in this order:
  - it prints "syncing disks… ";
  - `proc_shutdown()` (l. 317 to 455) prints "Killing all processes", a newline, then "continuing";
  - it prints the sync count and "done";
  - `host_reboot()` follows: `halt_all_cpus(TRUE)`, then `PEHaltRestart(kPERestartCPU)`.
- **`launchd` reboots on its own crash.** Leopard's `launchd` (launchd-258.25 `launchd.c` l. 229 to 242) catches SIGBUS, SIGSEGV, SIGILL and SIGFPE: "We crashed …", `sync()`, `sleep(3)`, `reboot(0)`.
  - Its messages before `syslogd` are queued (`logmsg_add` in `launchd_runtime.c`), not written to the console. So a crash and reboot of PID 1 leaves no line of its own on the screen.
  - By contrast, PID 1 exiting makes the kernel panic ("launchd died", `kern_exit.c` l. 249 to 257), which hangs.

**Inferred** (not shown):
- **The first run's "Continue" is most likely the kernel's "continuing".** If so, the kernel ran an orderly `reboot()`, and the console's restart followed through XenonSMC's soft reboot. That is not a checkstop or a power fault.
- **The caller right after the root mount is most likely `launchd`,** the first user program: either its crash handler (an exception in PID 1, for example an instruction this processor or our setup does not allow, with AltiVec hidden), or its own decision to reboot.
- **The second run's stills end before any shutdown line.** The video's last frame before the error may simply be earlier than those lines; the stills do not tell.
- **E 68 most likely comes from the console's own system at the start that followed, not from Leopard.** The cause of E 68 is not known.
  - Restarts with the Tiger SSD attached never showed it.
  - The Leopard disk (a 2.5" TOSHIBA MK3255GSXF HDD, USB) was attached at those starts.

**What would tell, for whenever Leopard comes back** (the owner parked it at 11:20; nothing built):
1. **A console test without Leopard** (the owner, one Aurora start): start the console's own system with the Leopard disk attached.
   - E 68 again: E 68 belongs to that disk at the console's start, and says nothing about Leopard.
   - No E 68: E 68 needs the reboot from Leopard.
2. **In the next Leopard archive (XenonSMC):** before the soft reboot, print on the screen "reboot requested" with the PEHaltRestart type and the calling process. That uses `proc_selfname`, resolved at run time, so no new import. Then wait 20 s, so the photo shows the kernel's shutdown lines and the caller.
3. **If that names `launchd`:** a line from XenonPE for each user-mode program exception in PID 1 (the trap's type and address), to name the instruction. This needs a hook in Leopard's trap path and is a larger change; propose it only after 1 and 2.

## 2026-12-13: `a3p`, three processors (PIR 0, 2, 4) from the boot on the default's drivers: `XA3P.MKE` composed and checked; the runner `a3p-start.sh` dry-run; tonight's two runs side by side (the lead's request of 19:03; host and G5, one look)

**What three processors as the default needs** [read: `XenonPE::setupSMP`, `XenonCPU::start` in the default's XenonPlatform source]:
- **No new code is needed.** The default `au11` already asks for all five extra threads, and they stay parked:
  - Its XenonPE personality (`XAU11.MKE` `3b60369a…`, XenonPlatform `b8b590fa…`, read from the archive at 19:05) has `XenonSMPThread1` to `5` true, `XenonSMPDeferStart` true and `XenonSMPIdleLow` true.
  - `XenonSMPDeferStart` registers each extra processor stopped; until now every run started them by hand (`xenon-cpu-start`).
  - Without `XenonSMPDeferStart`, the boot processor's `XenonCPU::start` calls `processor_start` for each thread in the mask during boot.
  - So "off by default" (section 2.5) is the deferred start the default already has, and a plist change is enough.
- **`XA3P.MKE` `67243c9d…`** (446,176 bytes) = `XAU11.MKE` with only XenonPlatform's `Info.plist` replaced (`d4c5bd18…`):
  - **The change:** `XenonSMPThread1`, `XenonSMPThread3`, `XenonSMPThread5` and `XenonSMPDeferStart` true → false. `XenonSMPThread2` and `XenonSMPThread4` stay true, so the thread mask is 0x15. PIR 2 and PIR 4 start during boot as logical 1 and 2; PIR 1, 3, 5 stay in OpenBIOS's wait.
  - **The executable is the default's own** (`b8b590fa…`): the binary's entry keeps pointing at XAU11's bytes. The other 7 kexts are byte-identical.
  - **Made by** `mk-xa3p.py` (`9da4613f…`; on the G5 with the archive, `~/osx360-build/platform/a3p/`, `MD5SUMS`). It asserts the source's and the executable's MD5s, the four replaced values, the mask 0x15, and every other kext byte-identical.
  - **Decision 34's comparison** (`plist-keys.py`, the default's plist against the candidate's): exactly those 4 keys differ.
  - **The G5's `mkextunpack`:** 16 files each, only XenonPlatform's `Info.plist` differs.
  - **Tiger's check, as a look** (`session-baseline/2026-12-13-a3p/a3p-tiger-check.sh`; 19:08:54 to 19:09:31; `gpu`'s claim with quiet=no; the `l2b` boot of 17:12:15, one processor):
    - Tiger's `mkextunpack` reads 16 files in each archive, and only that plist differs, by the four values.
    - The executable is `b8b590fa…`, and `kextload -n -t` says "appears to be valid".
    - Nothing was loaded; `/tmp/a3p` was removed. The no-load link is not repeated: the executable is the one the default loads at every boot.
- **What a3p is not yet:**
  - The start during boot with more than one extra thread has not run since stage 1a: on 2026-11-24, `smp1c` started PIR 2 alone during boot.
  - The `au11` drivers (the new sound) have never run with more than one processor.
  - No run of PIR 0, 2, 4 has been on the default's drivers. The earlier ones were `hw18` (480 min, the older load; 20 min under `fork-storm.sh`).
  - XenosGPU and level 2 have never run with more than one.
  - The hang's cause is still not known.
- **Names to reserve:** entry `a3p`; `A3P.ELF` (from `firmware`: the `au11` ELF with the archive name `XA3P.MKE`); `XA3P.MKE`; `kboot.conf.before-a3p.bak`.
- **Without the hang watch, on purpose:**
  - **The question is the default.** The default's XenonPlatform has no hang watch. A run with the hang watch's executable (0.0.5d24) would test another XenonPlatform, and its marks change the hang's timing: three with PIR 1 hung after 8.0 min on average without them, and ran 140 min with them.
  - **`hw26`'s observer holds PIR 4.** `XenonSMPReleaseThread` refuses the observer's thread, so PIR 0, 2, 4 cannot run on `hw26` at all.
  - **What still records a hang:** the KW stream (the TLB lock word every 0.5 s by network), the recorder's last line, the heartbeat and the ping. The lock word's holder is not named without the marks.

**Tonight's long run, ready both ways** (the owner chooses at the console):

*(a) D24g by `night4b.sh`: PIR 0, 2, 3, 5 on `hw26`, marks only (parts 15), `fork-storm.sh`, 420 min.*
- **Ready:** `night4b.sh` `8b78b121…` and `next11.sh` `c20932bd…` are unchanged since their dry run of 08:59 (entry "Tiger's checks of `XLGP.MKE` and `XLAP.MKE` PASS"). That dry run went through the start, a STOP, a clean end and the key guard.
- **Needs:** a fresh `hw26` boot (the lead stages it; the default is `au11`) and the owner's words.
- **Before the start** (in the runner; any FAIL stops it before a processor starts):
  - O6 (parts 15 set, its 25 words);
  - O4, O1, O2;
  - O3 fails on the check side, as known.
- **Pass:** 420 min without a STOP. Then the four without PIR 1 have run 1,063.2 min clean. At the rate of the four with PIR 1 (one hang in 316.3 min) that has a chance of 3.5 %; it is 13.1 % now.
- **A hang would show:**
  - the first hang without PIR 1, so PIR 1 is not needed for it;
  - the lock word's holder, place and stage in the owner's photo (the marks).
- **It would not show:** why PIR 1 matters; anything about the default's drivers or three processors.

*(b) The a3p run by `a3p-start.sh`: PIR 0, 2, 4 from the boot on `XA3P.MKE` (the default's drivers), `fork-storm.sh`, 420 min.*
- **Ready:** `a3p-start.sh` is in `tools/host/smp6r` (this commit). It is dry-run behind a fake ssh, scp and ping, with the real `smp6r-run.sh` (results below).
- **Needs:**
  - `A3P.ELF` from `firmware`;
  - the staging of `a3p` by the lead with the owner (the boot safety protocol: a new entry, `kboot.conf.before-a3p.bak`, the checksums);
  - an eject start, a cache boot;
  - the owner's words.
- **The boot itself is the first check** (written before it):
  - SSH within 5 minutes;
  - `hw.ncpu` 3 and `hw.availcpu` 3;
  - "SMP enabled for thread mask 0x15" in `system.log`;
  - HEALTH PASS (`tools/host/xbox-health.sh`: SSH, WindowServer, Finder, Dock, an Ethernet transfer, audio playback).
  - If the boot hangs: the owner's photo, then `kboot.conf` back from the `.bak` and a cold boot.
- **Before the start** (A1 to A5 in the runner; any FAIL: nothing started):
  - A1 the XenonPE keys of an a3p boot;
  - A2 the mask line 0x15, 0 to 600 s after the boot;
  - A3 `hw.ncpu` and `hw.availcpu` 3;
  - A4 WindowServer, loginwindow, Dock, Finder; no panic.log; no Xenos kext;
  - A5 the four Xbox-side scripts by MD5.
- **Pass:** 420 min without a STOP (no heartbeat gap of 30 s); then HEALTH PASS.
  - Alone that is not strong: at the rate of the four with PIR 1 a clean 420 has a chance of 26.5 %.
  - It does put the mean time to a hang of PIR 0, 2, 4 under the storm above 140 min (95 %). With `hw18`'s 20 min under the storm, 147 min.
  - Against the three with PIR 1 without marks (8.0 min on average) a clean 420 would be decisive (a chance of 1.6e-23).
- **A hang would show:** three processors on three cores, without PIR 1, hang on the default's drivers. Then not a default, and the PIR 1 idea falls.
  - The records: the KW stream's last lock-word value (0/1), the recorder's and the load's last lines, the heartbeat and ping gaps.
  - No holder: the default has no marks.
- **It would not show:**
  - XenosGPU, level 2 or the new sound's load with three (XenosGPU is not loaded: A4);
  - more than one boot's start;
  - the hang's cause.

**My recommendation for tonight: (b), the a3p run.**
- **It answers the owner's question of 17:10 directly.** It is the first long run on the default's drivers with more than one processor, and the first start with two extra threads during boot since 11-24. If it passes, the default question moves on to the GPU and sound with three.
- **(a) adds one more night to a result that already stands at 13.1 %** (it would bring it to 3.5 %).
- **(a) stays ready for another night.** Its runner and its dry run are unchanged.
- **Should a3p's boot fail at the 22:00 sitting,** (a) is the fallback for the night on a fresh `hw26` boot.

**`a3p-start.sh`'s dry run** (19:06 to 19:12):
- **Setup:** behind a fake ssh, scp and ping and a stub desk, in a fresh scratch folder.
  - The real `smp6r-run.sh` ran behind them (`CPUS=none START_AV=3 LOAD=storm-after.sh KW=1`).
  - The fakes' loops end at the run's `.stop`. Nothing reached the Xbox or the network, and nothing was left running.
- **Guards** (nothing started, and a desk note for each failed check):
  - the desk held by another thread;
  - a default `au11` boot (A1 keys, A2 mask 0x3F, A3 `6 1` all FAIL);
  - a differing script (A5);
  - XenosGPU loaded (A4);
  - less than 10 min;
  - no owner's words.
- **The end path (E1):** A1 to A5 PASS, the announcement and 5 s, "3 RUNNING", the storm line, the KW stream's first read.
  - Ended by `.endnow` after 110 s: "END NOW", "TIME UP", S1, SUMMARY (53 heartbeats, longest gap 3 s, KW 210 reads all 0), exit 0, the desk note "a3p run END".
  - The end check `smp6r-check.py` failed on the fake's recorder lines (no `cN=a/b` fields). On lines of the real format with av=3 it reads logical 0, 1, 2 as moving and 3 to 5 as not started.
- **The hang path (E2):** heartbeat and ping stopped after 100 s.
  - "STOP: no heartbeat for 31 s … Pings still answered in the last 10 s: 0", exit 3.
  - The desk note "a3p run HANG: … nothing more until the owner's photo".
- **Under mask 0x15, logical n is not PIR n.** Logical 1 is PIR 2 and logical 2 is PIR 4 (the recorder's c1 and c2, `PerProcTable` 1 and 2).
  - The `PerProcTable` entries 3 to 5 hold no per_proc then [inferred from the mask: only three processors are registered].
  - So the recorder's c3 to c5 read the constant words at 0x814 and 0x824 (`rd(0 + 0x814)`, a read of low memory, harmless), and `smp6r-check.py` counts them as not started [read: `smp6r-rec.pl`, `smp6r-check.py`].

## 2026-12-13: L of queue 74 (`lgp1`, the Leopard disk): Leopard mounts its root; then the console's E 68 (the lead's sitting; the owner's video of 11:14; recorded 11:22)

Source: the lead's text of two stills, `session-baseline/2026-12-13-pmtree-lead/l-photo-text.txt`. What the text shows:
- **`XenonPE::start()`:** "Power tree by nub on (gIOPowerPlane at 0x0046d320)".
- **The new function's lines**, from 16 to 26 power children under their nub (3 to 6 under the root): both AppleUSBEHCI and the AppleUSBOHCIs under `usb`, an AppleUSBHub under each EHCI and under two OHCIs, two IOUSBMassStorageClass and one IOUSBHIDDriver under hubs.
- **No "CheckPowerModeBeforeGatedCall returned" line** (X2's stop).
- **The root:** "Got boot device = …/usb@4,1/AppleUSB…/TOSHIBA MK3255GSXF Media/IOApplePartitionScheme/Untitled@3", then **"BSD root: disk2s3, major 14, minor 5"**. Queue 74's L is met: the flat power tree was the cause of X2's stop, and the key fixes it.
- **After it:** one refresh line ("copy 535257 us per screen in 68 bursts"), a cursor, no further text.
- **Then the console's own error screen,** not Mac OS X's: "System Error", code **E 68**, a red light (the owner's words). What reset the machine is not known, and I add no reading here.
- **Two runs, not one** (the owner's desk note of 11:22:37; the stills' file has it at its end):
  - The stills are from the second run.
  - Of the first run, only the owner's words are recorded: the last line on the display before the error was "Continue", and their guess is that Leopard "wants to start the desktop and fails".
  - Both runs ended in E 68. Whether the first reached "BSD root" is not recorded.
  - Which program prints "Continue" there is not known.
  - Tiger was back on `lgp1` (the SSD) at 11:17:14, with no error screen; HEALTH PASS 11:21:47.
  - The stick's default is `au11` again (`kboot.conf` `d8b4d183…`, 11:21), and the desk was released 11:22.
- **Status:**
  - Leopard is parked on the owner's desk note of 11:20:38 ("Let us concentrate on the graphics driver").
  - `lap1` was not tried.
  - Later, host only and after 19:00: what could reset the machine right after the root mount under 10.5.8 with AltiVec hidden, and what the next archive should log to tell.

## 2026-12-13: T2 of queue 74 (`lgp1`, the Tiger SSD): the power plane is a tree (the lead's run, from its desk notes of 11:05 to 11:08; recorded 11:09)

The lead ran T2; I read its notes at `coordination/xbox/log.md` lines 1537 to 1543.
- **Setup:** `lgp1` = `LGP1.ELF` `f2d0cf38…` + `XLGP.MKE` `99ad2042…`; the stick's `kboot.conf` was `9daad16b…`, default `lgp1`.
- **Boot:** booted 11:06:53 by eject, a cache boot (64652 free pages), one processor; HEALTH PASS 11:08:21.
- **The key:** `XenonPMTreeByNub` = Yes in the registry.
- **The power plane:** `usb@4` → AppleUSBOHCI, `usb@4,1` → AppleUSBEHCI, `usb@5` → AppleUSBOHCI, `usb@5,1` → AppleUSBEHCI. Before, every controller hung under the root (T1 on `lgx1`, `session-baseline/2026-12-13-pmtree/t1-iopower-tiger-lgx1.txt`).
- **Not seen:** no hub line appears in Tiger's power plane at all. So my criterion "the root hub under its EHCI" cannot show under Tiger, and T2 is judged by the nub → controller edges. **T2 PASS** on that reading.
  - The hub's `joinPMtree` to its controller is the Leopard family's code (3.4.9 source, `IOUSBHubPolicyMaker::start`). Tiger's 2.x family has no such call.
- **Not read by me:** the "Power child … under …" syslog lines of the new function.
- **Next:** shutdown 11:08:52 for **L** (the Leopard disk on `lgp1`, the owner at the console, a photo; no SSH expected). The stick stays `lgp1` until the lead puts it back.

## 2026-12-13: Tiger's checks of `XLGP.MKE` and `XLAP.MKE` PASS on `lgx1`; `night4b.sh` dry-run behind a fake ssh (08:57:11 to 09:00:48 by `date`; the lead's word of 08:57; the owner away until about 09:50: no restart, no stick change, one processor)

**Tiger's checks** (`pmt-tiger-check.sh` `9f1af945…`; `lgx1`, boot 08:35:25, cache boot, one processor, nothing loaded by hand):
- Claimed 08:57:11. The output is in `session-baseline/2026-12-13-pmtree/check-pmt.txt`.
- **All criteria of queue 74 met, for both pairs:**
  - Both archives copied and their MD5s checked. Both unpack (exit 0): 16 files and 8 kexts each.
  - Exactly two files differ, in each pair:
    - `XenonPlatform.kext/Contents/Info.plist`: `08dfb3b9…` (XLGP) and `af96fc6a…` (XLAP);
    - the executable: `84b8425e…` (d27) and `892d8e53…` (d28).
  - The plist diff is the two added lines `<key>XenonPMTreeByNub</key>` and `<true/>`.
  - `kextload -n -t`: "appears to be valid".
  - The no-load link with the addresses of the 33 loaded kexts: exit 0. The `.sym` files are 83,520 bytes (d27) and 101,896 bytes (d28).
  - `hw.availcpu` 1; only the running XenonPlatform loaded.
- `/tmp/pmt` removed. Released 08:58:02: "PMT TIGER CHECKS PASS", base state as found.
- Queue 74's "before it" column updated.

**`night4b.sh`'s dry run** (`8b78b121…`, the third night of the four without PIR 1, D24g):
- **Setup:** behind the fake ssh of `dry15`, in a fresh folder `dry4b` of my scratchpad:
  - the stub desk, a stub `r3-start.sh`, and a stub copy of the evening folder;
  - **a stub `fires.sh` that calls no ssh at all.** `next11.sh` starts `fires.sh` with `setsid nohup`, and the real one polls the Xbox every 5 s.
  - The real `next11.sh` (`c20932bd…`). Nothing reached the Xbox or the G5, and no loop was left running afterwards.
- **A STOP:**
  - O6 PASS for value 15 (25 words), O4, O1, O2 PASS.
  - "ANNOUNCED: D24g (4 processors) starts now on hw26".
  - `r3-start` given `+420`, with `RCPUS=2 3 5`, `RSTOPS=5 3 2`, `LOAD=storm-after4.sh`.
  - The stub's STOP was taken as a hang, with its desk note.
- **A clean end** (the stub's TIME UP): "D24g END … storm stopped; availcpu 1".
- **The key at No:** "FAIL: XenonPmapFastScan is 'No', want Yes; nothing done". No run folder, no announcement.
- **An O1 FAIL:** the fake's counters were left over from the first run, so the readings looked stale. "O4, O1 or O2 FAIL, nothing started". The guard works.
- **O3** FAILs on the check side in every dry run, as the header says it will.
- **Still needed before tonight's start:**
  - the owner's words;
  - a fresh `hw26` boot. The stick's default is `au11` since 08:36, so that is the lead's staging.
  - The runner refuses a boot whose XenonPE shows `XenonPmapFastScan` other than Yes. O6 fails on any boot without the hang watch d24.

## 2026-12-13: the power tree by nub built: XenonPlatform 0.0.5d27 and d28 (key `XenonPMTreeByNub`, off by default), the archives `XLGP.MKE` and `XLAP.MKE` with the key on, host checks PASS; T1 PASS on Tiger; queue 74 proposed; tonight's runner `night4b.sh` prepared, not run (08:47 to 08:56 by `date`; the lead's word of 08:47; the Xbox: one look)

**T1, a look under Tiger** (`lgx1`, boot 08:35:25, one processor, nothing loaded; `desk.sh status` in the same command, not quiet; 08:46:31): `ioreg -p IOPower -w0`, saved in `session-baseline/2026-12-13-pmtree/t1-iopower-tiger-lgx1.txt`.
- **As predicted: flat.** Directly under `IOPMrootDomain`: `XenonPCI`; the PCI nubs (`usb@4`, `usb@4,1`, `usb@5`, `usb@5,1`, `xenos@2`, `ata@1`, `ata@2` and the rest); both `AppleUSBEHCI` and both `AppleUSBOHCI`; `IOUSBMassStorageClass` (2), `IOSCSIPeripheralDeviceType00` (2), `XenonAudioDevice`, `XenonFramebufferTest` (with `AppleDisplay` under it: IOFramebuffer adds that child itself).
- No `AppleUSBHub` in Tiger's power plane at all (Tiger's IOUSBFamily 2.8.1).

**The change** (the same code on two bases):
- `platform/leo4-pmtree` `00d5cd2`: 0.0.5d27, from `dd4e68a` (d25, `XLGR.MKE`'s source).
- `platform/leo5-pmtree-av` `168611a`: 0.0.5d28, from `210416d` (d26, `XLAV.MKE`'s source).
- `XenonPE::PMRegisterDevice` overrides the base:
  - With the key, a device goes under its nub when the nub is in the power plane (`inPlane`), else `root->addPowerChild`.
  - Without the key, `root->addPowerChild` only, which is the base's whole body in xnu-792 and xnu-1228.
- `_gIOPowerPlane` is resolved at run time in `start` (`resolveKernelSymbolExact`), before `super::start`, so before any device joins.
- Log lines:
  - "Power tree by nub on (gIOPowerPlane at 0x…)" once;
  - "Power child X under Y (n under their nub, m under the root)" for each move where either name contains "USB".

**The builds** (G5, clean from `git archive`, the handoff's command line, the same SDK link as d25 and d26; load 0.14):

| Folder | Source | Exit | Warnings | Executable | Bytes | `nm -u` |
|---|---|---|---|---|---|---|
| `pmt-d27a`, `pmt-d27b` | `00d5cd2` | 0 | 0 | **`84b8425e72d0e47017146b5dbdeb8368`** both | 149,532 | 500 |
| `pmt-d28a`, `pmt-d28b` | `168611a` | 0 | 0 | **`892d8e5334f79905ec68e10a0c31dd0f`** both | 173,888 | 500 |

- `nm -u` against d25 (`leo-d25a`) and d26 (`avleo-d26b`), 501 each: one name fewer, `__ZN16IOPlatformExpert16PMRegisterDeviceEP9IOServiceS1_`, now our override. **No new import.**
- The built plists differ from d25's and d26's only in the two version strings.
- **Leopard's checks** (G5 10.5.8, `~/osx360-build/platform/pmtree/link/`):
  - `kextload -n -t -z -k /mach_kernel`: loadable, for both.
  - The no-load link with `-a` for the 76 loaded kexts that have an address, and `-s`: exit 0, no undefined names, for both.
  - The first try passed `-a` for the kernel's built-in components at address 0, and kextload refused it ("address must be specified and non-zero"). The kernel's `.sym` files were deleted afterwards.

**The archives** (composed by `session-baseline/2026-12-13-pmtree/mk-pmt.py` `65cde6ce…`; kept in G5 `~/osx360-build/platform/pmtree/out/` with `MD5SUMS`):
- **`XLGP.MKE` `99ad2042619a5efba08d629a10472476`, 519,456 bytes:** `XLGR.MKE` (`7b2a861a…`) with only XenonPlatform replaced.
  - The executable is d27. The plist is `XLGR.MKE`'s own with `<key>XenonPMTreeByNub</key><true/>` added in the XenonPE personality (`Info.plist.xlgp` `08dfb3b9…`).
  - The script asserts the source's executable is d25's (`5fbec098…`) and that the parsed plists differ by that one key only.
- **`XLAP.MKE` `2d0e31bd2794df1a992a745c81ddc2b7`, 606,176 bytes:** `XLAV.MKE` (`0a6a3b28…`, executable asserted as d26's `27d3504b…`) with only XenonPlatform replaced: d28 and the same key (`Info.plist.xlap` `af96fc6a…`).
- The script's re-read: the seven other entries byte-identical, in both.
- **Decision 34** (`plist-keys.py`, with `--versions`): exactly one difference each, "personality XenonPE: XenonPMTreeByNub extra (True)".
- **The G5's `mkextunpack`:** 8 kexts each; against the source archive, only `XenonPlatform.kext/Contents/Info.plist` and its executable differ.

**Prepared for the console, not run:**
- **Tiger's checks:** `session-baseline/2026-12-13-pmtree/pmt-tiger-check.sh` (`9f1af945…`), from `xh27-tiger-check.sh`, both pairs in one run.
  - Its `--dry` mode works, and so does the guard: it stops when the desk is not platform's.
  - A full pass behind a fake ssh made the 12 calls in the planned order.
  - (The first fake ssh read its stdin on the copy commands and waited; the fake was wrong, not the script. Fixed in the fake.)
  - Criteria are in queue 74.
- **Queue 74** (proposed 08:55): the archives; the names proposed (`lgp1` with `LGP1.ELF`, `lap1` with `LAP1.ELF`, `kboot.conf.before-lgp.bak`); Tiger's checks; T2 (Tiger with the key on); L (the Leopard disk); what the owner photographs; the limits.
- **Tonight's run:** `session-baseline/2026-12-10-evening/night4b.sh` (`8b78b121…`), the third long night of the four without PIR 1.
  - It is run D24g: PIR 0, 2, 3, 5 on `hw26`, parts 15, `storm-after4.sh`, up to 420 min, by `next11.sh` (`c20932bd…`) with `PROFILE=hw26`, `PMAPFAST=Yes`.
  - Criteria in its header: a clean 420 makes 1,063.2 minutes without PIR 1. That is a chance of 3.5 % at the rate of the four with PIR 1 (one hang in 316.3 minutes); it is 13.1 % now.
  - `bash -n` only. By the lead's word, not even a dry run yet; the dry run is still owed before a start.

## 2026-12-13: Leopard's stop at "Still waiting for root device" (queue 73, X2) read in Apple's source: the base platform expert puts every power-managed object straight under the root domain, so Leopard's EHCI is never held On by its root hub. The fix belongs in XenonPE; a plan with criteria, nothing built (08:44 by `date`; host only, the Xbox in the lead's sitting)

The lead's word of 08:33 and the photo's text (`session-baseline/2026-12-13-morning/lgx/x2-photo-text.txt`).

**The sources read.** All are public text at github.com/apple-oss-distributions, saved as text in scratchpad folders and never run.
- **IOUSBFamily-349.4.3** (family 3.4.9, EHCI 3.4.6).
  - The G5's 10.5.8 has family 3.5.2 (SourceVersion 3520400, not published) and EHCI 3.4.6.
  - The photo's error line is 349.4.3's format string word for word.
  - Which IOUSBFamily the Leopard disk carries is not known: taken as 10.5.8's.
- **IOPCIFamily-110**: the G5's 2.6, SourceVersion 1100000.
- **xnu-1228.15.4** (Leopard's kernel) and **xnu-792.24.17** (Tiger's).

**1. What `CheckPowerModeBeforeGatedCall` checks** (`IOUSBControllerV3.cpp` l. 702 to 755) **[read]**
- It passes at once if the controller's own state `_myPowerState` is On (4).
- If not, it returns `kIOReturnNotResponding` = `iokit_common_err(0x2ed)` = **0xe00002ed** (xnu `IOReturn.h` l. 112) in two cases:
  - at once, when a power change to a state other than On is under way;
  - after waiting 100 × 10 ms for On, when the caller is not on the controller's work loop.
- `AcquireDeviceZero` (l. 1258) calls it and prints the photo's line.
- `DeviceRequest` (l. 1295), the path the hub uses for port status, first calls `changePowerStateTo(On)` and afterwards `changePowerStateTo(LowPower)`. `AcquireDeviceZero` does neither.
  - That fits the photo: the root hubs saw the connections, but enumeration at address 0 found the controller not On.
  - **[inferred]** Which of the two failing cases produced the five lines (1 to 27 ms apart) is not known. The at-once case fits directly. The 1 s wait fits only if the calls ran in parallel, one per port.

**What keeps the controller On** **[read]**
- The controller's states On and LowPower both need `IOPMPowerOn` from its power parent. That parent is the root domain here (below), which gives it.
- `InitForPM` (l. 670) starts the controller On. It then lowers its own wish to LowPower, "now that we know the child will be in charge". The child is the root hub's `IOUSBHubPolicyMaker`. Its On state needs `IOPMPowerOn` from its parent, which only the controller's On state gives.
- The hub joins with `_bus->joinPMtree(this)`, with Apple's comment "since this is a root hub, we attach to the controller in the power tree" (`IOUSBHubPolicyMaker.cpp` l. 207 to 213).
- `IOService::joinPMtree` (xnu-1228 `IOServicePM.cpp` l. 539) calls `platform->PMRegisterDevice(this, driver)`.
- **The base `IOPlatformExpert::PMRegisterDevice` ignores the nub: `root->addPowerChild(theDevice)`.** This is xnu-1228 `IOPlatformExpert.cpp` l. 447, and the same in xnu-792 l. 431. Its comment says a platform-specific subclass overrides it where that is wrong.
- XenonPE (an `IODTPlatformExpert`) does not override it. No kext of ours calls `PMRegisterDevice` or `addPowerChild`.
- **So on the Xbox the root hub is a power child of the root domain, not of its controller.** Nothing raises the controller to On. It stays at LowPower, except for the moments of each `DeviceRequest`.
- **On the G5** (`ioreg -p IOPower`, 08:40) the plane is a tree: `usb@B` (`IOPCIDevice`) → `AppleUSBOHCI` → `AppleUSBHub`, under `IOPCI2PCIBridge`. That is the Mac platform expert's override at work.
- **[inferred, not seen]** The Xbox's power plane is flat under Tiger too, since xnu-792 has the same base code. Tiger's IOUSBFamily 2.8.1 has no `IOUSBControllerV3` (V3 first appears in the 3.0 sources), so Tiger never needed the tree.
- **Side finding:** the photo's addresses are consistent. Apple's `AppleUSBEHCI::CheckSleepCapability` prints "AppleUSBOHCI[%p]::CheckSleepCapability - controller will be unloaded across sleep" (`AppleUSBEHCI_PwrMgmt.cpp`, a copy-and-paste slip in Apple's text).
  - So 0x13eb800 and 0x13d7800 are the two EHCIs (with no `AAPL,clock-id`, so they cannot sleep), and 0x138a800 and 0x1399800 are the two OHCIs.
  - That "cannot sleep" only affects the Sleep state's requirement, not On.

**2. Our two lines** **[read]**
- **"XenonPE: grade_binary not routed (kernel version 9)"** is expected and wanted.
  - Since `f8286ad` (`platform/leo1-grade`), `grade_binary` is routed on Tiger only. With the route, the wrapper grades Leopard's 7400 slices 0 and `/sbin/launchd`'s exec fails (errno 86).
- **"XenonPE::setupSMP(): SMP disabled: cpu_sync_timebase does not match"** is the guard working, not a fault.
  - `XLGR.MKE`'s XenonPE personality asks for threads 1 to 5 (`XenonSMPThread1..5`, `XenonSMPDeferStart`, `XenonSMPIdleLow` true; read from the archive before 08:44). Leopard's `cpu_sync_timebase` does not begin with Tiger's four words, so the release routine and the timebase route are not installed.
  - Leopard runs on one processor, and the five other threads stay in the firmware's parking loop.
  - Because threads were asked for, the low-priority park is skipped too. That park uses only physical memory and no kernel symbol (`XenonSMPInstallLowPriorityPark`), so it would work under Leopard.
  - **[inferred, not measured]** So PIR 1 spins at the firmware's priority beside PIR 0 on core 0, and PIR 0 may run slower than under Tiger.
  - For a Leopard archive, no thread keys plus `XenonParkLowPriority` would park them low. That is not needed for the root disk.

**3. The smallest change, and the plan**
- **Where:** XenonPlatform (XenonPE), about 20 lines. Override `PMRegisterDevice(IOService *theNub, IOService *theDevice)`:
  - If the new key **`XenonPMTreeByNub`** is true, and `theNub` is in the power plane, then `theNub->addPowerChild(theDevice)`, as a Mac does.
  - Otherwise `root->addPowerChild(theDevice)`, exactly the base code (`root` is protected in `IOPlatformExpert.h` l. 81, so there is no call to the base's symbol).
  - The key is off by default, so every existing archive behaves as before (CLAUDE.md 2.5).
- **The kernel-symbol rule:**
  - `addPowerChild` and `inPlane` are virtual. Every Xenon kext in `XLGR.MKE` already lists them (`nm -u` on the G5).
  - **No kext imports `_gIOPowerPlane` or `getPlane`**, so the plane is taken at run time with XenonPE's `resolveKernelSymbol("_gIOPowerPlane")`. If that fails, the root, as today, with a log line.
  - A count line at the first timer tick: so many under their nub, so many under the root.
- **Expected tree with the key on** (as on the G5):
  - XenonPCI under the root (its provider is a device-tree nub outside the power plane);
  - each `IOPCIDevice` under XenonPCI (`IOPCIDevice::attach` joins via its bridge, IOPCIFamily-110 l. 97 to 105);
  - each USB controller under its `IOPCIDevice` (`IOUSBController.cpp` l. 344 to 345);
  - each root hub under its controller.
- **Criteria written now, before anything is built or run:**
  - **H1:** the G5 build from clean, with no new warnings. `nm -u` of the new XenonPlatform equals `XLGR.MKE`'s XenonPlatform's list.
  - **H2:** Tiger's checks as for `XLGR.MKE`: `mkextunpack`, the seven other executables byte-identical, `kextload -n -t`, the no-load link. Decision 34's key comparison: only the new key and the version differ. Then the 10.5.8 link check on the G5 as in L1 (`f5ace3d`).
  - **T1, a look under Tiger** (no claim needed unless quiet; on the next Tiger boot): `ioreg -p IOPower -w0`. **Prediction:** `AppleUSBEHCI`, `AppleUSBOHCI`, their `IOPCIDevice`s and `AppleUSBHub` all directly under `IOPMrootDomain`. A tree instead means this reading is wrong: stop and read again.
  - **T2, under Tiger with the key on** (a sitting: the Tiger SSD with the new archive, as entry 65's dry run). Pass criteria:
    - Tiger starts to SSH and HEALTH PASS (the root disk is on USB, so this covers Tiger's USB under the new tree);
    - one processor;
    - `ioreg -p IOPower` shows `AppleUSBHub` under `AppleUSBEHCI` under its `IOPCIDevice` under XenonPCI;
    - the count line names more than 0 objects under their nub.
    - Fail: Tiger does not reach SSH within 5 minutes → restore by `.bak`, as section 10 says.
  - **What Tiger cannot show:** `IOUSBControllerV3`'s states (Tiger's family is 2.8.1), whether Leopard's EHCI reaches On, and whether the root mounts.
  - **L, under Leopard** (entry `lgx1`'s firmware with the new archive, key on). Pass criteria:
    - no line "CheckPowerModeBeforeGatedCall returned";
    - a "BSD root: disk…" line, and no "Still waiting for root device" within 60 s of the first USBF line;
    - the next stop is entry 65's (e) or later.
    - Recorded, not judged: whether the verbose text stays on screen (the framebuffer's power parent may change too).
- **Limits:**
  - Leopard's USB verbose log cannot be raised for the next try. 349.4.3's `gKernelDebugLevel` is 1, with no boot-arg (`IOUSBLog.cpp`).
  - If the controller then reaches On and something else stops (EHCI interrupts, doze), the next photo shows only `USBError` lines.
  - A narrower variant (only when `theNub` is a USB controller) is possible. The general rule is what the G5's Leopard does.
- **What the start needs after the root mount:**
  - (a) **The two families.** Before the root, only the archive's kexts exist, hence "cannot be found". After the root, Leopard's kextd loads XenonEthernet and XenonAudio only if they are installed on the Leopard disk's `/System/Library/Extensions` (not known; the owner's disk).
    - Or the archive carries Leopard's `IONetworkingFamily` and `IOAudioFamily` from the G5's 10.5.8 (the same kernel, 9.8.0). These are Apple binaries: on the stick and the G5 only, as `IOGraphicsFamily` already is.
    - The seven kexts link under 10.5.8 (L1). Without XenonEthernet there is no SSH: the owner's question "Is the Xbox reachable via ssh?" is answered no for now (no root, no user space, no Ethernet driver).
  - (b) **AltiVec hidden** (entry 65's (e), `altivec`'s count of 12-12 14:01): with the root mounted, the G4 slices meet AltiVec at once. `/bin/launchctl` dies of SIGILL at its first `launch_msg()` at the latest, unless the AltiVec route (`platform/leo3-avhook` `210416d`) or a firmware with AltiVec visible (`LGX2`, `LGX3`) is used. That is the `altivec` and `firmware` threads' choice.
  - (c) The Leopard disk's own state (sshd, accounts) is unknown here.

## 2026-12-13: queue 71 (part D) on `rfsen`: the six threads' TSCR, TTR, CTRL, TSRL and TSRR read. The forward-progress timer is on, the same on all three cores; the lead is dropped as written; PASS (08:16:46 to 08:17:33 by `date`; the owner's words of 07:00:55 and 07:53:34 by the lead's word of 08:16; the owner at the console; one processor throughout)

- **The run:** `q71-spr.sh` (`b0efefd7…`), XenonSMPProbe 0.0.6d2 (`244da101…`, plist `56d56969…`).
  - The boot: `rfsen` of 08:15:08 by the owner's eject, a cache boot (64679 free pages), one processor, nothing loaded by hand.
  - Claim, announcement, 5 s. Tiger's link check: valid, link exit 0.
  - `kextload` 08:17:13. "SPR probe by the mailbox loop: 0x60 7c210b78, code at 0x07e00d80, enter 48000d20, leave 7c210b78".
  - 7 records. "after the read 0x60 7c210b78 (as before), mailboxes not 0: 0". "SPR probe done, threads parked, areas restored".
  - `kextunload`: left 0, ncpu 1. HEALTH PASS: the Ethernet 8 MiB round trip matched, `say` returned 0, 17 crash logs, unchanged.
  - Released 08:17:33. The output is in `session-baseline/2026-12-13-q71/OUT-081646/`.
- **The pass criteria** (2026-12-12, entry "the forward-progress timer", written before the read), all met:
  - Six records, PIR 0 to 5.
  - HID6 `0001803800000000` in each.
  - Each secondary's TB within 0x1000 ticks of PIR 0's: 0x1e to 0xe4.
  - The word at 0x60 as before. The criterion said `48000000`; with 0.0.6d2 it is the loop's own word, `7c210b78`.
  - "areas restored", one processor, no panic, health PASS.
- **The values** (64-bit, as read):

  | PIR | MSR | TSCR | TTR | CTRL | TSRL | TSRR |
  |---|---|---|---|---|---|---|
  | 0 (first) | 1000000000001030 | 001d0000 | 1000 | 80c00000 | 0010000000001000 | 0008000000000ffd |
  | 0 (after) | 1000000000001030 | 001d0000 | 1000 | 80c00000 | 0010000000001000 | 0008000000000ff3 |
  | 1 | 9000000002003000 | 001d0000 | 1000 | 40c00000 | 0008000000000ff9 | 0010000000001000 |
  | 2 | 9000000002003000 | 001d0000 | 1000 | 80c00000 | 0008000000000ffe | 0008000000001000 |
  | 3 | 9000000002003000 | 001d0000 | 1000 | 40c00000 | 0008000000000fff | 0008000000001000 |
  | 4 | 9000000002003000 | 001d0000 | 1000 | 80c00000 | 0008000000000ffe | 0008000000001000 |
  | 5 | 9000000002003000 | 001d0000 | 1000 | 40c00000 | 0008000000000fff | 0008000000001000 |

  HID6 is `0001803800000000` in all seven records.
- **What the values say** (field layouts from the handbook, 10.4: CTRL l. 18038 to 18060, TSRL and TSRR l. 18079 to 18103, TSCR l. 18118):
  - **TSCR `0x001D0000` on all six:** WEXT, PBUMP, FPCF and PSCTP set, DISP_CNT 0 (= 32). **TTR `0x1000` on all six.**
    - That is XeLL's `init_regs` exactly. The forward-progress flush is on, with TTIM 4096, on all three cores, core 0 included.
  - **CTRL:** CT (bits 0:1) is `10` (thread 0 is reading) on PIR 0, 2 and 4, and `01` (thread 1) on PIR 1, 3 and 5. TE (bits 8:9) is `11`, both threads enabled, on every core.
  - **TSRL and TSRR:** TP (bits 11:12) is `10` on PIR 0 (Tiger's medium) and `01` (low) on the waiting threads, which wait at `or 1,1,1`. FWDP (bits 44:63) is 0xff3 to 0x1000, near TTIM.
    - Each thread's TSRR equals its sibling's TSRL: PIR 1's TSRR = PIR 0's TSRL; PIR 0's TSRR is PIR 1's TSRL a moment apart, with FWDP counting.
    - That holds within (0, 1), (2, 3) and (4, 5) [measured]. **Core 0 is PIR 0 and PIR 1**, as assumed for every holder named so far.
  - **The MSRs:** PIR 0, Tiger's kernel with EE off for the read, has HV, ME, IR and DR. The waiting threads have SF, HV, VEC, FP and ME, in real mode.
  - Whether TSCR and TTR are one register per core or one per thread is not shown: all six are equal.
- **Against the outcomes written before the read:** "**All equal, timer on** (FPCF 1, TTIM `0x1000`; the source's prediction)".
  - The timer has been on everywhere through every hang. Core 0 does not differ from cores 1 and 2.
  - With correction 6 (`ptesync` holds at issue and stops both threads of the core, so FWDP does not count), the timer is not the missing piece. **Drop this lead**, as written.
- **What it means for the hang:**
  - The holder's core is stuck where the handbook says the forward-progress timer cannot act: at an issue stall such as `ptesync`, which stops both threads. Place 8, stage 3 fits that reading; it is not proven by it.
  - No register difference marks core 0. What singles out core 0 is what runs there: PIR 0 takes all device interrupts (E47: 1,167,275 externals against about 50,000 IPIs elsewhere), and both its threads take part in every hang.

## 2026-12-13: E47's photos decoded: PIR 1 holds the lock at place 8, stage 3; PIR 2 kept running the watch for 52 checks while four stood; no pre-scan in any sample; Tiger's checks of `XH27.MKE` PASS (Xbox 06:45 to 06:46, host after; the lead's word of 06:46; one processor)

**Tiger's checks of `XH27.MKE`, PASS** (06:46:17, platform's claim from 06:45). The boot was the `hw26` one of 06:42:40, started by the owner's eject: a cache boot (64654 free pages), one processor, the seven default drivers, nothing loaded by hand.
- The copies on the Xbox were `ee805c6d…` (XH27) and `08f47253…` (XH26).
- Tiger's `mkextunpack` gives 16 files and 8 kexts each. The only differing file is XenonPlatform's Info.plist, and its diff is the one line (`XenonPmapFastScan` `<true/>` to `<false/>`). Every executable is byte-identical (XenonPlatform `8729cba5…`).
- `kextload -n -t` valid (exit 0); the no-load link with the 33 loaded kexts exits 0.
- `/tmp/xh27` removed; nothing loaded, nothing in `/System`, nothing on the stick. Released 06:46:28. The output is in `session-baseline/2026-12-13-hw27/check-*.txt`.
- Before that, the night's claim was released with E47's end state (the runner had stopped at 02:08:24, and no process of it was left).

**The photo.** The source is `session-baseline/2026-12-13-e47-photo/photo-text.txt`: the lead's text of the owner's three photos.
- The names come from `nm` on the G5: kernel `def99c6e…`, and XenonPlatform `8729cba5…` at 0x18075000 on that boot (`E47/kextstat.txt`), so kext offset = address − 0x18076000 as before.
- Single hex digits can be misread (the lead's note).

- **The holder:** L = 0x0156f083 = logical 1's per_proc (`E47/ppt.txt` line 2, phys 0x0156f000) + place 8, stage 3. That is PIR 1, cpu0's sibling.
  - It was held 3 checks at record 1 (check 5283), 27 at record 4 (check 5307) and 55 at the alive line (c5335), about 74 s at 1.34 s a check.
  - That makes six named holders, all threads of core 0 (PIR 0 four times, PIR 1 twice). All five hangs with the marks stood at place 8, stage 3.
- **New: the record, and a processor that kept running.**
  - PIR 2 (core 1's first thread) still took its decrementers ("still 0", age 0 ms; t at the alive line: 134 for logical 2, 0 for the others). It ran the watch from record 1 to the alive line, at least 52 checks.
  - PIR 0, 1, 3 and 5 had none for 2 periods.
  - PIR 2's 8 samples are all XenonSMPIdle +0x19c with LR `idle_thread` +0x88: the idle spin, which takes no TLB lock.
  - So the stop is no stop of the whole chip. The four that stood are those that wait (with EE off) on something PIR 1 does not finish; PIR 1 itself takes no decrementer inside place 8.
  - In D24s no processor ran on (r0). Why one did this time is not known; being idle is the visible difference.
- **Lost by that:** the record screen replaced the live row and the observer's rows. So this photo has no per-PIR SIGP words, no observer passes and no `i` history, unlike D24s's.
  - The alive line's `i o o o o - o` says that all were outside the idle spin at that check. That includes PIR 2, which was then in the watch. It is not the same as D24s's `i I2515 I2541 o o` at the last check.
- **The samples** (newest first; k = kernel, u = user):
  - **PIR 1 (the holder):** `shandler` +0xe8 / +0xb0, then 7 user samples (perl).
    - +0xe8 is the first instruction after the system call handler's `mtmsr` turns EE on (+0xe4), so a pending decrementer lands there [read: `otool`].
    - The sample says only that PIR 1's last decrementer came as it entered a system call (thread 624:perl). It does not say where it stood later. The same pair was PIR 3's live-row PC in D24s.
  - **PIR 0:**
    - `xhw_live_copy` +0xd8 with LR `XenonPE::hangWatchCopyMark` +0x48: the hang watch's own live-row copy;
    - then `ml_set_interrupts_enabled` +0x70 with LR `thread_continue` +0x84;
    - 4 user (perl);
    - `refreshCopyRows` +0x274 with LR `XenonPE::handleFramebufferTimer` +0x298 (the screen copy) ×2.
    - The last vector was 0x2c (OHCI0). PIR 0 took 1,167,275 externals against about 50,000 (IPIs only) on each of the others.
  - **PIR 3:** `mach_msg_overwrite_trap` +0xe0 / +0xd8 (79:lookupd), then 7 user.
  - **PIR 5:**
    - two commpage samples (0xffff893c and 0xffff8948, LR 0x903e08b8);
    - `mutex_try` +0x18 with LR `tws_insert` +0x2c;
    - user;
    - `vm_fault_unwire` +0x210;
    - user.
  - **The hook:** 0x1807b334 = `_xenon_hw_hook`.
- **The pre-scan:** `xenonPageHasDcbz` is in none of E47's 32 samples. In D24s it was 1 of PIR 0's 5. Its support stays one sample in one photo, and the `hw27` test (prepared, Tiger's checks PASS) has a weaker reason than at 22:44.
- **Against D24s:** the same place and stage; the holder on core 0 again; the other thread of core 0 stopped too.
  - D24s showed the pre-scan and `hw_map_seg` / `hw_protect` on the holder. E47's holder samples show only the system call entry and user code: nothing of the pmap path, which a decrementer sample cannot catch once EE is off.

**What changes for the next test:**
- The cause's picture is the same: one thread of core 0 does not finish place 8's section after `tlbsync`. The others then wait, and an idle processor can run on.
- The pre-scan lost its only support's weight. I would still run `hw27` only if nothing better is ready, because it is prepared and changes one thing.
- Better supported by numbers is the run without cpu0's sibling: 643 clean minutes in two runs, against hangs in every run of four or five with PIR 1. A third long night of the four (PIR 0, 2, 3, 5) would move "four processors without PIR 1" toward daily use (1,063 minutes with another 420). It answers the owner's "move forward", but it is not a test of the cause.
- My recommendation for the next night: that run. The pre-scan test follows after it.

## 2026-12-13: the pre-scan test prepared: `XH27.MKE` (only `XenonPmapFastScan` false), its runner, its criteria and the owner's question; queue 72; what the morning's photos should show (host lane and G5, 02:11 to 02:18 by `date`; the lead's task after E47's hang; nothing on the Xbox, which is hung)

**The archive** (`session-baseline/2026-12-13-hw27/`; the archive itself holds Apple's IOGraphicsFamily, so it lives only in the scratchpad `hw27/` folder and in the G5's `osx360-build/platform/hw27-mkext/`, with `MD5SUMS`):
- **`XH27.MKE` `ee805c6d06ba00448a077eccd8e3365e`, 511,520 bytes.** That is inside the window of earlier boots (479,840 to 556,288) and 1,056 bytes more than `XH26.MKE`.
  - It is `XH26.MKE` (`08f47253…`) with only XenonPlatform's Info.plist replaced, by `mk-xh27.py` (`2cfa195c…`; it uses `repack_platform.py`'s reader and writer).
  - The plist is appended. The executable's entry is left pointing at XH26's bytes, so no second copy of the binary goes in (`repack_kext.py` would have added 269 KB).
- **The plist:** `Info.plist.hw27` `489e5b6a…` = `Info.plist.hw26` (`8c471c17…`, the tested one, byte for byte XH26's) with one line changed: after `XenonPmapFastScan`, `<true/>` becomes `<false/>`.
- **Decision 34:** `plist-keys.py` (`gpu/xenos-driver` `48c600e`) finds 1 difference, "personality XenonPE: XenonPmapFastScan differs (tested True, candidate False)". With that key ignored, SAME, across all 3 personalities (XenonCPU, XenonInterruptController, XenonPE). Every other kext's plist is byte-identical.
- **On the G5:**
  - Leopard's `mkextunpack` of both archives gives 8 kexts and 16 files each.
  - `diff -r` shows only that one plist line.
  - Every executable is byte-identical; XenonPlatform is `8729cba5…`, the others `79b73d0c` (IOGraphicsFamily), `1b5beed2`, `7b58cbf1`, `4cd97a61`, `8fdc57f9`, `34385a84` and `ee7fc9cc`.
  - The host's reader agrees: 7 kexts byte-identical, XenonPlatform's plist replaced and its binary byte-identical.
- **What the key does** [read, `XenonPE_Patcher.cpp`]: false leaves `sPmapFastScanEnabled` off.
  - Every executable user page mapped through the hook is then scanned for `dcbz` with 1024 `ml_phys_read`s instead of by `xenonPageHasDcbz`, which runs with EE and DR off.
  - ioreg shows the key under XenonPE: an earlier dump has `"XenonPmapFastScan" = Yes` there, at `session-baseline/2026-12-05-xell-low-load/ref-gpudev/ioservice.txt` line 47.

**The ELF (`firmware`'s; not made by me):**
- `HW27.ELF` = `HW26.ELF` (`15d0bf6d…`, `firmware-builds/hw26-b0d742c-local/for-hw26-profile/`) with the archive name `XH26.MKE` changed to `XH27.MKE` by `firmware-builds/tools/xbox360-profile-elf.py`, as `HW26.ELF` came from `RFSEN.ELF`.
- The name occurs once, at 0x42A1D. So one byte differs, at 0x42A20 (`6` → `7`).
- A copy made the same way in my scratchpad, for the check only and not for the stick, has MD5 `fe06f3e2d3ed6d12f9d23169d93d4d5c` and 722,228 bytes.
- The names `XH27.MKE`, `HW27.ELF` and `hw27` are in none of the menus of `session-baseline/2026-12-11-hw26-low-priority/menus/` and none of `coordination/xbox/*.md`. The newest stick list I have is 12-11's (t12): the lead reserves the names.

**The runner** (`session-baseline/2026-12-10-evening/`):
- **`next11.sh` `c20932bd…`** = `next10.sh` (`9f32f209…`) with two changes only:
  - `PROFILE` names the profile in the desk's texts.
  - With `PMAPFAST` set, it stops before anything is written or started unless `ioreg -c XenonPE` shows `"XenonPmapFastScan" = No`.
- **`e15p.sh` `ce257c6a…`:** `PROFILE=hw27 PMAPFAST=No PARTS=15`, run name PS15. PIR 1, 2, 3 and 5 are started after PIR 0's 120 s (PIR 4 stays the observer's), at most 420 minutes, `NO_ARM=0`.
- **Dry runs behind a fake ssh** (`dry15`, 02:16 to 02:17):
  - With the key at No: O6 PASS for value 15 (25 words), O4, O1, O2 (ratio 1.002) and O3 PASS. "starts now on hw27". r3-start called with +420. The stub's RESULT is not judged.
  - With the key at Yes, or the key absent: "FAIL: XenonPmapFastScan is …, want No; nothing done". The run folder stays empty and there is no announcement.
- **Tiger's checks:** `session-baseline/2026-12-13-hw27/xh27-tiger-check.sh` (`2325e905…`, from `xlgr-tiger-check.sh`), with `--dry` PASS.
  - It copies both archives from the G5 to `/tmp/xh27`, unpacks them with Tiger's `mkextunpack`, compares every file, diffs XenonPlatform's plist (expected: the one line), runs `kextload -n -t` and the no-load link of XenonPlatform.

**The criteria, written before any run** (the base is the five with parts 15: 4.6 minutes on `hw23` (T11) and 33.7 on `hw26` (D24a); the chance of a clean t minutes if the key changed nothing is (1 + t/38.3)^-2):
- **Starts:** the key check, O6, O4, O1, O2 and O3 PASS, each start checked; any FAIL means nothing started.
- **A hang within about 20 minutes:** the pre-scan is not needed for the hang. Whether it adds to the hang is not shown.
- **No hang for 133 minutes:** 5 %. **For 345 minutes:** 1 %. **A clean 420 minutes:** 0.7 %.
  - Any of these means the pre-scan path or the slower scan that replaces it is involved. One run cannot separate the two.
  - A second run, or a variant that keeps the fast scan but changes its EE/DR window, is then needed. That variant needs a new build.
- **A hang between 20 and 133 minutes:** not shown either way (as for E47).
- **After a hang:** nothing is done until the owner's photo; no second try. **After a clean end:** park, health, release; no shutdown.

**What the test can and cannot separate:**
- The pre-scan appeared once in one photo: one of PIR 0's five samples in D24s (`xenonPageHasDcbz` +0x64, the `isync` after the MSR comes back). It is one observation.
- Whether PIR 0 ran it before or while taking the TLB lock is not known.
- The key changes two things at once: the window with EE and DR off goes away, and every executable mapping takes a slower scan with translation on. Under the quick load (forks and execs every 2 s) that also changes the timing.
- So a quick hang says the pre-scan is not necessary. A long clean run says something in that path matters, not which part.
- It runs without B and without A (parts 15), one change against the base.

**The owner's question, in plain words:**
"May we run five of the six processors (0, 1, 2, 3 and 5) for up to 7 hours tonight under the quick load, as in the last nights, but with one speed-up in our memory code switched off (the fast scan of program pages) and without the switches A and B? It needs a new start entry `hw27` and the stick's default at `hw27` until the morning.
- If the Xbox hangs within about 20 minutes, that speed-up is not the cause.
- If it runs 133 minutes without a hang, it is probably involved (5 % chance otherwise); a clean 7 hours (0.7 %) would need a second night to tell the speed-up from the slower scan that replaces it.
- After a hang: your photo of the bottom rows in the morning, then the power cycle."

**For the lead's reading of the morning's photos** (E47, boot 00:09:28):
- **The PerProcTable:** `session-baseline/2026-12-10-evening/E47/ppt.txt`, lines 1 to 6, the same in `ppt-run.txt` (read with all running).
  - Logical 0 phys 0x00366000, 1 0x0156f000, 2 0x01395000, 3 0x01397000, 4 0x01399000, 5 0x013d9000.
- **If the holder is a thread of core 0 again** (PIR 0 or PIR 1; the lock word is the per_proc's physical address plus place × 0x10 plus stage):
  - L reads 0x00366083 ("h 0p 8 3") for PIR 0, or 0x0156f083 ("h 1p 8 3") for PIR 1, if it stood at place 8, stage 3 like the four hangs with marks.
  - Another place shows as 0x…3s, 0x…4s or 0x…6s.
- **The other rows:**
  - Logical 0 to 2's `d` last changed at the lock word's pass (all stopped within one pass, as in D24n, D24a and D24s).
  - The alive row shows r0, because the hang watch fired nothing up to 02:07:43.
  - `e` as in D24s (`2c`, OHCI0, in the first column).
  - In D24s, PIR 0 and PIR 1 were in the idle spin at the last check (`i I…`). The same here would be a second time.
- A word naming another core's thread (0x01395083 or 0x01397083, or PIR 5's per_proc) would be the first holder outside core 0.

## 2026-12-13: E47 on `hw26`: PIR 0, 1, 2, 3, 5 with switch B (parts 47) under the quick load hung after 113.3 minutes, the network too; nothing done to the Xbox (written 02:10 by `date`)

- **The run:** the five from 00:14:31; the last answer, a ping, at 02:07:49. 3,339 bursts. The runner's STOP at 02:08:20: no heartbeat for 31 s, and no ping answered in the last 10 s. The last heartbeat was the Xbox's 02:07:31 with five available, as was the last recorder line.
  - The boot was 00:09:28, so the hang came 1 h 58 min into it.
  - Ping before the hang: 33,464 replies, the longest gap 0.2 s. Heartbeats: 3,386, the longest gap 31 s (the hang). KW: 13,802 reads, 29 not 0, never two in a row.
  - The hang watch fired nothing up to its last read at 02:07:43 (Fires 0, Checks 5276).
  - The screen saver was running at the last record (ss=1), as in earlier hangs.
  - The runner kept the files and noted the HANG on the desk at 02:08. The claim stays with platform. Nothing has been done to the Xbox since.
- **Against the criteria** (2026-12-11 23:41, written before any run with B; the base is the five with parts 15, 4.6 and 33.7 minutes):
  - The hang came after the 20 minutes ("B shows nothing") and before the 133 minutes ("B delays the hang, 5 %"). By those criteria, **not shown either way**.
  - If B did nothing, a clean 113.3 minutes has a chance of 6.4 % ((1 + 113.3/38.3)^-2). So B perhaps delays the hang, without the 5 % mark. It does not remove it.
  - With A the five ran 279.4 minutes before their hang: B did not do better than A.
  - No second try after a hang, as written.
- **The five hangs of five processors so far:**

  | Run | Switch | Minutes |
  |---|---|---|
  | T11 (`hw23`) | the marks | 4.6 |
  | D24a (`hw26`) | parts 15 | 33.7 |
  | D24n (`hw26`) | A (parts 31) | 279.4 |
  | E47 (`hw26`) | B (parts 47) | 113.3 |

- **For the morning:** first the owner's photo of the bottom rows (P1, then P2 at least 30 s later), then the power cycle. The stick's default stays `hw26` until the owner's go for `stick-hw26.sh restore` (the lead's).
- **What the photo should show:** the holder named in the lock word (place and stage). All five holders so far were threads of core 0, and the four hangs with marks stood at place 8, stage 3. I decode it as for D24s.
- **The morning line** (the "after a hang" line of the entry before, with the number): "Switch B did not stop the hang: the five hung after 113.3 minutes (without B 4.6 and 33.7; with A 279.4). That is over the 20 minutes and short of the 133 that would show a delay at 5 %. The photo's bottom rows tell who held the lock and where. Next I ask for the pre-scan test (`hw27`, the recipe in the entry before), after its build and Tiger's checks in the day. Queue 71, the register read, can run on the `rfsen` boot after the power cycle."

## 2026-12-13: XenonSMPProbe 0.0.6d2 reads the SPRs by XenonPlatform's mailbox loop (queue 71, queue 64's successor); the pre-scan test's recipe; two lines for the morning (host lane, 00:32 to 00:40 by `date`; the lead's task after the start of E47; nothing on the Xbox besides E47's runner)

**A correction first.** On 12-12 at 21:16 (entry "on `rfsen`…", queue 64) I wrote that today's firmware has the mailbox loop at 0x60. That is wrong:
- The loop is XenonPlatform's own. `XenonSMPInstallRelease` (`XenonSMP.cpp`) writes it at XenonPlatform's start: 0x64 to 0xC4 get `kReleaseLoop` (25 words), and 0x60 gets `b .+4`, or `or 1,1,1` with `XenonSMPIdleLow` [read].
- The words read at 21:15 are those words.
- A probe loaded by hand always comes after XenonPlatform, so it never finds OpenBIOS's `b .` there.
- What the firmware itself leaves at 0x60 before XenonPlatform runs I have not checked again.

**1. The probe (`XenonSMPProbe` 0.0.6d2; only the SPR mode changed).**
- **How it finds the parked threads:** a waiting thread passes 0x60 on every round of the loop (the `beq 0x60` at 0x7C).
  - The probe puts its code at 0x07E00D80, right after the records at 0xC00 to 0xD7F, in OpenBIOS's old 0xD00 vector.
  - The code begins with the word 0x60 held, so the priority stays as XenonPlatform set it.
  - It ends in `b 0x64`, the loop's mailbox check, so a start of Tiger's is still seen on every round.
  - 0x60 becomes `b 0xD80` (`48000d20`) for the read and gets its old word back after it. After 10 ms the code area and the records get their old words back.
  - With `b .` at 0x60 the probe works as up to 0.0.6d1: code at 0x64, `b .+4`, then `b .`.
- **What it reads:** the same as 0.0.6d1, by the key `XenonSMPProbeSPRSet` = 2.
  - Each thread writes MSR, TSCR, TTR, CTRL, TSRL, TSRR, HID6 and TB into its record.
  - Before anything is written, PIR 0 reads its own values ("PIR0 first").
- **When it refuses, writing nothing**, it logs which check failed:
  - 0x60 holds neither `b .`, `b .+4` nor `or 1,1,1`;
  - a word at 0x64 to 0xC4 differs from the 25 words of the plain loop. With the hang watch's observer armed the loop has 29 words, so the probe refuses on an armed `hw26`;
  - a mailbox at 0xF80 + PIR × 4 is not 0.
- **New log lines:** "SPR probe by the mailbox loop: 0x60 …, code at 0x07e00d80, enter 48000d20, leave …" and, at the end, "after the read 0x60 … (as before|CHANGED), mailboxes not 0: N".
- **Host checks, all PASS:**
  - Built from clean on the G5 with the documented command line (`probe3`), with no warning. Executable `244da101…`, plist `de6b5521…`.
  - The undefined symbols are the same 360 as 0.0.6d1's `5cff4e7e…`: no new kernel import.
  - The loop table is in the binary once.
  - The code that 0.0.6d2 builds was compiled on the G5 as a user-space model from the kext's own source lines. Its 23 words for the mailbox (`7c210b78` … `4bfff28c`) and the entry word `48000d20` equal the G5 assembler's words for the same instructions at 0xD80 and 0x60.
  - The `b .` path's code is word for word 0.0.6d1's (22 words, last `4bffffa8`).
  - The plain loop is byte for byte in the XenonPlatform of `XRSN.MKE` (`b8b590fa…`) and in that of `XH26.MKE`.
- **The run script** is `session-baseline/2026-12-13-q71/q71-spr.sh` (from q64-spr.sh, 1b07ab1f).
  - Plist `56d56969…`: q64's plist with only the version changed (`XenonSMPProbeSPR` true, `XenonSMPProbeSPRSet` 2).
  - New stops: "the probe refused"; "not by the mailbox loop as planned"; "0x60 or a mailbox not as before".
  - `--dry` PASS at 00:37. A stub run (fake ssh, desk and health) ends in "Q71 DONE" for a read and in "the probe refused… nothing written" for a mailbox not 0.
- **Queue 71's criteria, written before the run:**
  - **The base:** an `rfsen` boot in the base state (free pages 64679 or 61817, one processor, nothing loaded by hand); the owner at the console (an SPR this chip lacks would panic PIR 0 before anything is written).
  - **PASS:** Tiger's no-load link check passes, and the read gives 7 records (PIR0 first, PIR0 to PIR5). "by the mailbox loop" with 0x60 `7c210b78` on `rfsen`. "after the read … (as before), mailboxes not 0: 0". Unloaded, one processor, HEALTH PASS.
  - **Each of PIR 1 to 5:** its record's TB is behind PIR 0's by less than 0.1 s in both passes, which shows that it ran the code. A record of zeros means that thread did not run it. That is a finding and no failure, but the read is then incomplete.
  - **What the values mean:** the outcomes as written before the 12-12 read (entry "the forward-progress timer", ffe9ebb).
  - **A refusal:** nothing written; the line says which check failed.
  - **A panic:** the owner's photo, then the power cycle.
  - **When:** on the next `rfsen` boot after tonight's run (after `stick-hw26.sh restore`). About 10 minutes.

**2. The pre-scan test (recipe only; nothing built tonight).**
- **What the key does** [read]: `XenonPmapFastScan` false leaves `sPmapFastScanEnabled` off (`XenonPE_Patcher.cpp`).
  - Every executable user page that gets mapped is then scanned for `dcbz` by 1024 `ml_phys_read`s, instead of by `xenonPageHasDcbz`, which runs with EE and DR off.
  - **A confound:** that path is slower, so the timing changes too.
- **Which mkext, from which:** `XH27.MKE` = `XH26.MKE` (`08f47253…`) with only XenonPlatform's Info.plist changed (the personality's `XenonPmapFastScan` `<true/>` to `<false/>`).
  - The executable stays `8729cba5…`.
  - Repack under the new 8.3 name. The entry is `hw27` with `HW27.ELF`: `HW26.ELF` with the archive's name changed, as `L2B.ELF` came from `L2A.ELF`; cmp must show only that byte.
- **Decision 34's comparison:** dump `IOKitPersonalities` of every kext from both archives (Python with `-I`). Every key must be equal, except XenonPlatform's `XenonPmapFastScan` (true to false). The bundle versions must be equal too.
- **Tiger's checks:**
  - `mkextunpack`: 8 kexts each, every executable byte-identical (XenonPlatform's included), and exactly one file different (that plist);
  - `kextload -n -t` valid; the no-load link check of XenonPlatform.
- **The stick:** the lead's, by the boot safety protocol (`stick-hw27.sh` from `stick-hw26.sh`; `kboot.conf.before-hw27.bak`; checksums before and after).
- **The run:** `e15p.sh` = `e47.sh` with `PARTS=15` (the marks only; A and B off: the base's parts).
  - PIR 0, 1, 2, 3, 5 under the quick load, up to 420 minutes, `NO_ARM=0`, on a fresh `hw27` start.
  - An added check before the processors start: `ioreg -c XenonPE -w0` shows `XenonPmapFastScan` = No. Otherwise stop.
- **Criteria** (the base is the five with parts 15: 4.6 and 33.7 minutes):
  - **A hang within about 20 minutes:** the pre-scan is not needed for the hang.
  - **No hang for 133 minutes:** 5 %. **For 345 minutes:** 1 %. **A clean 420:** 0.7 %.
  - **Any clean end:** the pre-scan or the slower path is involved (the confound). Separating them needs one more run.
  - No second try after a hang. After a hang, the owner's photo.
- **Its place:** after tonight's B result. If B ends clean, B's second run comes first.

**3. Two lines for the morning.**
- **After a clean 420 minutes:** "Switch B kept the five processors, cpu0's sibling among them, running 420 minutes under the quick load. Without it they hung after 4.6 and 33.7 minutes, a 0.7 % chance if B did nothing. That equals what switch A gave before its hang (279.4 minutes), so it is no cure yet. Next I ask for the same run again the next night (`e47.sh` unchanged, a fresh `hw26` start); 840 clean minutes in all would leave about 0.2 %. In the day, queue 71 (the register read, about 10 minutes, the owner at the console)."
- **After a hang:**
  - The first line: "Switch B did not stop the hang: the five hung after N minutes (without B 4.6 and 33.7; with A 279.4). Within about 20 minutes B shows nothing; over 133 minutes B delays it."
  - Then: "The photo's bottom rows tell who held the lock and where. Next I ask for the pre-scan test (`hw27`: the same five, parts 15, `XenonPmapFastScan` off, up to 420 minutes), after its build and Tiger's checks in the day. Queue 71 can run on the `rfsen` boot after the power cycle."

## 2026-12-13: part E started: `e47.sh` on `hw26`, PIR 0, 1, 2, 3, 5 with switch B (parts 47) under the quick load; the five have run since 00:14:31, at most until 07:14:26 (00:10 to 00:23 by `date`; the owner's words of 00:07; the lead's word 00:10)

The owner's words for this run (desk note, 2026-12-13 00:07:02), answering the lead's question, which named this run (five processors, switch B, a fresh `hw26` start, up to 7 hours, the stick's default at `hw26` until the morning): "We do the test of course. Let any other thread, especially the graphics thread work tonight. I want to accomplish this and move forward."

- **The state:**
  - The lead shut the Xbox down at 00:07:37, and the owner started it with the eject button.
  - Booted 00:09:28 from a cache boot (BootXCacheHits 0xc2).
  - kboot.conf `17c68322…`, default=`hw26`; the lead read back `HW26.ELF` `15d0bf6d…` and `XH26.MKE` `08f47253…` before the shutdown.
  - The seven default drivers, one processor, no panic.log.
  - The line "Hang watch d24 (" appears once; the stick is mounted.
- **The claim:** platform at 00:10:54 with quiet=yes.
- **The start:** `e47.sh` (`c5a2079e…`, unchanged; `next10.sh` `9f32f209…`) with NO_ARM=0 and MAIN 420 min. Its output is in `session-baseline/2026-12-10-evening/E47/` and `E47.out`.
- **The checks before the run, all PASS:**
  - O6 at 00:11:22: value 47, its 25 words.
  - O4 at 00:11:54: 8 of 8 patched; marks 4 of 4 at places 3, 4, 6 and 8.
  - O1 at 00:11:54: passes 32 to 50, 5.78 a second.
  - O2: median 1.64 s before and 1.62 s after, ratio 0.993 (at most 1.050).
  - H1, H3, H4, H5 and H6.
  - XenonPlatform is at 0x18075000, as on D24n's and D24s's boots.
- **The start of the processors:**
  - 120 s on one processor from 00:12:16.
  - Then PIR 1, 2, 3 and 5 one at a time; "5 RUNNING at 00:14:31", and the storm from five up.
  - O3 PASS at 00:14:38: passes 1029 to 1044 (5.50 a second), slots PIR 0, 1 and 2.
  - The main watch ends at 07:14:26 at the latest.
- **At 00:22:40:** burst 242, heartbeat av=5, pings 0.3 ms, CPU at 68.2 °C, the fan at 27.
- **The criteria** were written 2026-12-11 at 23:41, before any run with B; the base is 4.6 and 33.7 minutes for the five without A:
  - a hang within about 20 minutes: B shows nothing;
  - no hang for 133 minutes: B delays the hang (5 %);
  - no hang for 345 minutes: 1 %;
  - a clean 420 minutes (0.7 %) matches what A gave (279.4 minutes, then a hang). That is not B better than A and not a fix, and needs a second run.
  - No second try after a hang.
- **After the end:**
  - After a hang, nothing is done to the Xbox until the owner's photo of the bottom rows, then the power cycle.
  - After a clean end, the runner parks the four, runs the health check and releases the desk; no shutdown.
  - The stick's default stays `hw26` until the owner's go in the morning (`stick-hw26.sh restore`, the lead's).

## 2026-12-12: on `rfsen` (boot 21:07:29): Tiger's checks of `XLGR.MKE` and `XLAV.MKE` PASS; part D (queue 64) not done, the probe found no `b .` at 0x60 and read nothing; HEALTH PASS (21:14 to 21:17 by `date`; the lead's word 21:11; the owner at the console; one processor throughout)

**The boot.** `rfsen`, started at 21:07:29 by the owner's eject after the power cycle that followed D24s. A cache boot: vm_page_bootstrap 64679, BootXCacheHits 0xc2. kboot.conf `7cc608c9…` default=rfsen. The seven default drivers. platform kept its claim from D24s and noted the new purpose on the desk at 21:14.

**`XLGR.MKE`** (`xlgr-tiger-check.sh` `1d48d0e8…`, done 21:14:39): **PASS**.
- `7b2a861a…` against `XRSN.MKE` `92025222…`. Tiger's `mkextunpack`: exit 0 for both, 16 files and 8 kexts each.
- Exactly one differing file: XenonPlatform's executable, `5fbec098…` (0.0.5d25).
- `kextload -n -t -z`: "appears to be valid", exit 0. The no-load link with the 33 loaded kexts' addresses: exit 0, symbol file written.

**`XLAV.MKE`** (`xlav-tiger-check.sh` `ea93d8f5…`, done 21:14:57): **PASS**.
- `0a6a3b28…` against `XAVC.MKE` `facf6b0a…`. 16 files and 8 kexts each.
- Exactly two differing files: XenonPlatform's executable `27d3504b…` (0.0.5d26) and its Info.plist `f0e58022…`.
- Valid, exit 0; link exit 0. Nothing was loaded for either check; `/tmp/xlgr` and `/tmp/xlav` were removed.

**Part D** (`q64-spr.sh`; XenonSMPProbe 0.0.6d1 `5cff4e7e…`, plist `7c08ade4…`): **not done, nothing read**.
- The first try (21:15:08) stopped at the link check on my script's expected string. It wanted "appears to be loadable"; Tiger's `-n -t -z` prints "appears to be valid", with test exit 0 and link exit 0. Nothing was loaded. The check now accepts "loadable" or "valid" together with test exit 0 (`q64-spr.sh` is now `1b07ab1f…`).
- The second try, 21:15:36:
  - The base state was as expected: 64679 free pages, one processor, nothing loaded by hand, 17 crash logs.
  - The link check passed, and `kextload` ran at 21:15:52.
  - The probe logged the words at 0x07e00000, 0x60 and 0xC0, then "SPR probe skipped, parking loop not found", and returned.
- **Why:** the probe (`3f7cb44`) reads registers only if 0x07e00060 holds `b .` (0x48000000), the park of the firmware of 11-24.
  - Today's firmware has a release loop there: `or r1,r1,r1`; `mfspr r3,PIR`; `slwi r3,r3,2`; `lis r4,0x07e0`; `ori r4,r4,0xf80`; `lwzx r5,r4,r3`; `cmpwi r5,0`; `beq` back to 0x60. That is a mailbox per PIR at 0x07e00f80, the low-load loop since 12-06. 0xC0 holds 0x7c4004ac and 0x48000102.
  - The guard did what it was written for. I did not check the parking area against today's firmware before the sitting: my miss.
- Unloaded at 21:16: "left: 0", hw.availcpu 1, `/tmp/q64` removed.
- The outcomes written before the read (entry "the forward-progress timer") are all still open.
- **Next for part D:** a probe that releases the threads through the mailbox loop. The hang watch's observer already does that (d19, `XHW_OBS_LOOP_WORDS`). Then a host test, Tiger's checks and a new moment with the owner at the console. Proposed to the lead; not built.

**Health:** HEALTH PASS at 21:16:19.
- WindowServer, Finder, Dock and loginwindow were running.
- The Ethernet 8 MiB round trip matched.
- Audio: `say` returned 0.
- Crash logs: 17, unchanged. No panic log.

**The desk:** released at 21:16:45. Base state (`rfsen`, one processor), nothing loaded by hand, the stick not touched. Queue row 64 is updated.

## 2026-12-12: D24s's photo decoded: PIR 0 holds the lock at place 8, stage 3; core 0's two threads were in the idle spin at the last check; nothing left to photograph (host lane, 21:09 to 21:14 by `date`; the lead's photo text; nothing on the Xbox)

The source is `session-baseline/2026-12-12-d24s-photo/photo-text.txt`: one photo by the owner, read by the lead (file 21:05:35, about 6.5 h after the stop). The fields are decoded from hw26's source (`origin/platform/hw1-hangwatch` `68edb45`, `XenonPlatform/src/PE/HangWatch/`). Addresses are named by `nm -n` on the G5: Tiger's kernel `def99c6e`, and the d24 kext `8729cba5…` (byte-identical to `XH26.MKE`'s). The kext was at 0x18075000 on this boot (the run's kextstat, 09:16:45), as on D24n's boot, so the load bias is 0x18076000.

- **The holder:** "L 00366083/9ce2", "h 0p 8 3". This boot's logical 0 is 0x00366000, so the holder is PIR 0, at place 8 (`hw_protect_gv`), stage 3. That is the fifth named holder, all threads of core 0 (PIR 0 four times, PIR 1 once).
- **Nothing more to photograph** (told to the lead at 21:10, before the power cycle):
  - A check draws its record before the alive row. A record after check 14374 would therefore show as "r1" there, and the row shows "r0".
  - A check stuck in its drawing would leave its processor's live cell at a green 'W'. All live cells read '.', so no processor stood in a check, in an external interrupt, or in an idle spin on a stopped time base.
  - The top of the screen therefore holds no hang-watch text.
  - The observer stood. n = 0x19e67 is 389 passes after the stop pass 0x19ce2. At 5.48 to 5.57 passes a second (O3's 16 in 2.92 s; 0x19ce2 passes from 09:19:50 to the stop) that is 70 to 71 s. A running observer would have been near 0x39000 at the photo.
- **The fifth row is the live row** (d18). For each PIR it shows the PIR, the state cell and the PC field.
  - The PC field is "k/u, SRR0, LR" of the decrementer sample. It is redrawn every 16th decrementer, so it is at most 15 decrementers older than the newest sample.
  - "c[.]" at the right end is the copy cell: '.' means between band copies (D24a: "c3", PIR 3 in a band).

  | PIR | Live row | Named |
  |---|---|---|
  | 0 | k 000a0b68 / 00099a5c | `hw_map_seg` +0xe8 / LR `MapUserMemoryWindow` +0xc0 |
  | 1 | u 005b2348 / 005b22f0 | user code (the screen saver's range in D24n's record) |
  | 2 | k 18093070 / 000340a8 | XenonSMPIdle +0x19c (the idle's exit, as D24n's logical 5) / LR `idle_thread` +0x88 |
  | 3 | k 000abd08 / 000abcd0 | `shandler` +0xe8 / +0xb0 (the system-call handler) |
  | 4, 5 | cell only | never took a decrementer under Tiger (4 is the observer) |

- **The observer's rows** (logical 0, 1, 2 = PIR 0, 1, 2). Each field is "value/the low 16 bits of the pass of its last change". The fields: `d` decrementers seen; `i` idle spins begun; `s` the SIGP word, per_proc +0x80 (busy, pass, function, sender); `k` the SIGP kind, per_proc +0x84 (cpu_signal's second argument). Then the five newest samples, newest first.
  - `d`: all three last changed at 9ce2, the stop pass, as in D24n, D24a and `hw21`.
  - `i`: logical 0 and 2 began a spin in the stop pass; logical 1 one pass before (9ce1). In D24a all three were one pass before.
  - `s`: none is busy or pending, so every signal was taken. Logical 0: sender 3 at 9ce0. Logical 1: sender 2 at 9cdc, kind 1 at 9cdd. Logical 2: sender 0 at 9ce2, its kind 0 unchanged since 9cc0. So in the stop pass PIR 0 signalled PIR 2, and PIR 2 took it. (D24a: PIR 0 and PIR 1 signalled each other in the stop pass. D24n: logical 5 signalled 0, 1 and 2 after the stop, and none took it.)
  - Logical 0's samples (PIR 0, the holder):
    - u 9000381c: user code. Its last decrementer came in user mode.
    - k `xenonPageHasDcbz` +0x64: the `isync` after the `mtmsrd` that turns interrupts back on. This is XenonPlatform's dcbz pre-scan of a page in the pmap patcher, run with interrupts off. The same kind of place as D24a's sibling sample in `hw_rem_map`.
    - k `mutex_lock` +0x24, k `hw_map_seg` +0xe8, k `hw_protect` +0x134.
    - So the take at place 8 came after a user-mode decrementer, within the stop pass (at most about 0.18 s).
  - Logical 1's samples (PIR 1, the sibling): all five are user code, in the screen saver's range (as the lead read).
  - Logical 2's samples (PIR 2):
    - k `lck_mtx_lock_acquire` +0x68 (newest);
    - u 90005dec;
    - k XenonSMPIdle +0x19c;
    - k `vm_fault` +0x78;
    - k `tws_traverse_address_hash_list` +0x17c.
- **Word 1** (`_vm_page_queue_lock`) is 0x00000002, changed at 9ce2, the stop pass. The owner field is 0 and bit 0x2 is set. D24a read bit 0x2 as the wait flag, which is not checked against this kernel. What owner 0 with that bit means is [unknown]. That PIR 2's newest sample is in a mutex path in the same pass is noted, not linked. Word 2 (`_vm_page_queue_free_lock`) is 0, last changed at 9c3a. Word 3 (`_processor_list_lock`) is 0 and never changed. (T11: 0x00f88340; D24n: 0; D24a: 0x01bebf02.)
- **The alive row:** "alive c14374 r0 | t 260 371 289 257 - - | L0/0 | P0 D- | e 198/2c 6/78 3/78 6/78 - - | i I2515 I2541 o o - -".
  - The last check saw all four taking decrementers and the lock word free. No record was made.
  - All four stopped before the next check, about 1.34 s later. There was no fifth processor to go on as logical 5 did in D24n.
  - `e`: logical 0 had 198 external interrupts in the period, the last one at vector 0x2c. 0x2c is `kXenonVectorOHCI0`, USB (`XenonICRegs.hpp`; `xhw_live_class` 'U'). This corrects D24n's entry, which said 0x2c is not named in our sources. Logical 1, 2 and 3 had 6, 3 and 6, the last each an IPI (0x78).
  - **New:** `i I2515 I2541 o o`. At the last check, PIR 0 and PIR 1, core 0's two threads, were both inside XenonSMPIdle's spin (the low 16 bits of the last time base each read there). In D24n and D24a every mark was 'o'. This is one check, up to one period before the stop: it shows where they were, not that the idle has a part in the hang.
- **What is new against D24n and D24a, in short:**
  - Four processors. No signal was left pending.
  - Core 0's two threads were in the idle spin at the last check.
  - The holder's last decrementer came in user mode, after kernel samples in the dcbz pre-scan, `mutex_lock` and the pmap's segment and protect code.
  - In the stop pass PIR 0 signalled PIR 2 (in D24a, PIR 0 and PIR 1 signalled each other).
  - Word 1 holds 2 with no owner.
  - The place and stage are the same as in every hang with marks: place 8, stage 3, four of four (T11, D24n, D24a, D24s). So the reading of D24s's entry stands.

## 2026-12-12: (b) `XLAV.MKE`: `XAVC.MKE` with XenonPlatform 0.0.5d26 (d11 + `grade_binary` on Tiger only + the AltiVec hook's thread offsets from `vec_switch`), built and composed; Tiger's checks pending (host lane, 14:39 to 14:48 by `date`; the lead's order after 14:24; nothing on the Xbox)

**The change.** Branch `platform/leo3-avhook` from d11 (`9084ffc`):
- `f8286ad`: (a), `dd4e68a` brought onto d11. The Makefile keeps d11's AltiVec lines, version 0.0.5d26.
- `210416d`: (b). `xav_find_thread_offsets()` (pure C in `xenon_av_hook.c`) reads `vec_switch`'s first 24 words and returns the thread's per_proc and curctx offsets.
  - Exactly one of each is required: `mfsprg r17,1` first; `lwz r26,ACT_PER_PROC(r17)`; `lwz r22,0x34(r26)` (VMXowner); `lwz r27,pcb(r17)` immediately followed by `lwz r29,curctx(r17)`; `lwz r18,0x18(r22)` (VMXcpu); `lwz r30,0x10(r22)` (VMXsave).
  - Also required: curctx = pcb + 8 and per_proc = pcb + 0x58 (`machine_thread`, the same in both xnu versions).
  - `installAltiVecEmulation` refuses with "vec_switch does not have the expected words" if they differ. The hook's two `#define`s became `xav_act_per_proc` and `xav_act_curctx`, published as `XenonAltiVecActPerProc` and `XenonAltiVecActCurctx`.
- `vec_switch`'s source (`cswtch.s`, comments and blanks removed) is identical in xnu-792.24.17 and xnu-1228.15.4: 332 lines, no difference. So the cold path's rules (`SAVlevel` against `SAVprev`, `VMXcpu`) are the same under Leopard.

**The host test** (`XenonPlatform/test/xav_test.c`, test 6): **XAV TEST PASS, 0 failures** (tests 1 to 5 unchanged).
- Tiger's and Leopard's sequences, built from the instruction formats, give 0x200/0x1B0 and 0x240/0x1F0.
- 15 changed, missing or doubled words are each refused with the outputs untouched: the first word, sprg0, no per_proc load, another register, two per_proc loads, VMXowner at 0x38, VMXowner before per_proc, curctx not next to pcb, curctx ≠ pcb + 8, per_proc ≠ pcb + 0x58, VMXcpu at 0x1C, VMXsave at 0x14, two VMXcpu loads, two pcb loads, negative displacements, and VMXcpu missing.
  - The first run caught a gap: a second pcb load in the last word was accepted. Every r27 and r29 load now counts.
- **Against the real kernels** (`otool -t` of `vec_switch` on the G5, read at test time, not committed):
  - `mach_kernel.tiger` gives 0x200/0x1B0: d11's constants, so Tiger is unchanged.
  - Leopard 10.5.8's `/mach_kernel` gives 0x240/0x1F0.

**The build** (G5, clean, `git archive`; load 0.12 at the start).

| Folder | Source | Exit | Warnings | Executable | Bytes | Imports |
|---|---|---|---|---|---|---|
| `avleo-d11` | `9084ffc` unchanged | 0 | 0 | `c5507545…`, the tested d11 byte for byte | 169,292 | 501 |
| `avleo-d26a`, `avleo-d26b` | `210416d` | 0 | 0 | **`27d3504b88a5a72fae92b609728c0cb7`** both times | 171,420 | 501, identical to d11's |

- **Leopard's link check of d26** (G5 10.5.8, as L1): `kextload -n -t` loadable; the no-load link with `-a` and `-s` exits 0 with no undefined names.

**The archive `XLAV.MKE`** (the name is my choice, for the lead to reserve):
- **`0a6a3b28297785191dc0c5dc8349dc68`, 538,880 bytes.** `XAVC.MKE` (`facf6b0a…`, 472,512 bytes) with XenonPlatform replaced, by `repack_kext.py`.
- The executable is d26's.
- The plist is `XAVC.MKE`'s with only the two version strings changed, 0.0.5d11 → 0.0.5d26, so that `kextstat` names the build. The keys `XenonAltiVecEmulate` and `XenonAltiVecColdEmulate` stay on, as in `XAVC.MKE`, since (b) is in and host-tested (the lead's condition).
- `repack_kext.py`: the other seven byte-identical. The G5's `mkextunpack`: 8 kexts; 7 executables and 7 plists identical; XenonPlatform's executable (`27d3504b…`) and plist (4 diff lines, the two strings) differ.
- The size lies within the earlier boots' 407,040 to 556,288.
- Kept in G5 `~/osx360-build/platform/xlav-out/` with `MD5SUMS`.

**Tiger's checks: pending, for tonight's first `rfsen` boot** (the lead's order).
- The script is `session-baseline/2026-12-12-afternoon/xlav/xlav-tiger-check.sh` (`ea93d8f5…`), dry-run. It is `xlgr-tiger-check.sh` with XLAV's names and MD5s, and `XAVC.MKE` from `av6-out` as the base.
- **Pass:** both unpack; 8 kexts each; exactly two differing files, XenonPlatform's executable (`27d3504b…`) and its `Info.plist`; valid; the link exit 0 with a `.sym` file; `hw.availcpu` 1.

**What a start is expected to do** (one processor only: the cold path changes a saved area without `VMXsync`; CLAUDE.md 12).
- **Tiger with AltiVec told** (`AVCOLD.ELF` or its copy): as `avcold` on 12-07, which passed.
  - The hook is installed with 0x200/0x1B0, the constants d11 used, and `grade_binary` is routed as before. The registry adds `XenonAltiVecActPerProc` 0x200 and `XenonAltiVecActCurctx` 0x1B0.
- **Leopard 10.5.8 with AltiVec visible** (`firmware`'s ELF):
  - Up to the root disk as L1 predicted. XenonPlatform logs "AltiVec emulation hook installed at 0x00475984" and "grade_binary not routed (kernel version 9)". The registry shows 0x240/0x1F0. The root disk through USB 3.5.2 is still the likely first stop.
  - If the root mounts: process 1 starts. A missing form with the unit on is emulated as on Tiger, on the live unit. With the unit off, it is emulated on the saved vector context.
  - Every offset the hook uses is checked or read from source as the same; `vec_switch`'s code is identical.
  - Unknown: instructions outside the 29 forms that Leopard's programs run and the Xenon lacks (Tiger's census saw only these). The speed, which was "super slow" under `avcold`, is expected to be the same.
- **Leopard with AltiVec hidden:** the hook installs, but `pfAltivec` is off. The cold path refuses ("no feature"), and the unit cannot be on. So it behaves as `XLGR.MKE` hidden: `altivec` predicts a stop at `launchctl`.

## 2026-12-12: D24s on `hw26`: PIR 0, 1, 2, 3 (four, with PIR 1; parts 15) hung after 316.3 minutes under the quick load; the network too; nothing done to the Xbox (written 14:38 by `date`)

**The run.** `hw26`'s boot of 09:13:50 (the owner's eject, a cache boot), runner `sep4.sh` `6458b1c4…` → `next10.sh`.
- 120 s on one processor, then PIR 1, 2 and 3 one at a time; the four RUNNING at 09:19:50.
- Parts 15 (the marks only), the quick load (`fork-storm.sh`). The screen saver was left running. The owner's words of 09:07.
- The checks before the start passed (H1 to H6; O3 PASS: 16 passes in 2.92 s, decrementers of PIR 0, 1, 2 advancing).

**The hang.**
- The last heartbeat came at 14:36:06 (the Xbox's 14:35:17). The last burst was B9261 at 14:35:18 (the Xbox's clock), and the last KW read was 14:35:18.855 (0, free). The last ping answer came at 14:36:07.
- The watch's STOP came at 14:36:37: "no heartbeat for 31 s", 0 pings answered in the last 10 s.
- **Four from 09:19:50 to the last answer 14:36:07: 316.3 min**, 9,260 bursts.
- SUMMARY: 9,309 heartbeats, the longest gap 31 s. Ping: 92,267 replies, the longest gap 0.2 s until the stop. 0 stalls. KW: 38,056 reads, 42 not 0, the longest run of not-0 values 1.
- gpu's two disturbed windows (12:48:40 to 12:49:40, about 12:50:20 to 12:50:50; `D24s/DISTURBED.txt`) are 106 min before the hang and left no trace.
- **Nothing has been done to the Xbox since.** It stands until the owner is back and has photographed it (the lead's 13:38 order). The holder, place and stage come from that photo.
- platform keeps the claim. Desk notes at 14:36 (the runner) and 14:37.

**Against the criteria** (D24f's entry, "What would separate the two"):
- The hang falls between 34 and 345 min, which the criteria read as "one run decides nothing". Written before the run, so it stands. With numbers:
  - **Four with PIR 1 can hang.** Every hang so far (D24s included) had PIR 0 and PIR 1 both running. No run without PIR 1 has hung (643 min, both runs with the marks).
  - **Against the five** (parts 15: 4.6 and 33.7 min): if the four with PIR 1 hung at the five's rate, 316.3 clean minutes would have a chance of 1.2 % (the formula of the E47a entry). So four with PIR 1 hang much more rarely than five: **the count carries much of the difference.**
  - **Against four without PIR 1** (643 min clean): if both sets of four hung at one rate of 1 per 316 min, 643 clean minutes would have a chance of about 13 % (exponential). **Not separated:** whether PIR 1 matters among four is still open.
- **The boot's age:** this hang came 5 h 22 min into the boot. So hangs do come on an old boot, which weakens the caveat in the E47a entry (one case).

**What follows.**
- **E47a (queue row 66) is off** (the lead's order: if D24s ends in a STOP, the afternoon run is off). It never started.
- **`XLGR.MKE`'s Tiger checks** move to tonight's first `rfsen` boot (the lead's order after 14:24).
- **The night proposal** (part E) is unchanged: `e47.sh` (`c5a2079e…`, B with the five, a fresh `hw26` boot, up to 420 min), on the owner's own words, with the criteria of 2026-12-11 23:41.
- **(b)** (the emulator's offsets from `vec_switch`) is host-lane work. With E47a off it can start now; nothing is under time pressure.

## 2026-12-12: (a) `XLGR.MKE`: `XRSN.MKE` with XenonPlatform 0.0.5d25 (`grade_binary` routed on Tiger only), built and composed; Tiger's checks pending (host lane, 14:24 to 14:28 by `date`; the lead's order after 14:24; nothing on the Xbox yet)

**The change.**
- Branch `platform/leo1-grade` from `bdee019`, the source of the default's XenonPlatform (`XRSN.MKE`'s executable `b8b590fa…`). One commit, `dd4e68a`.
- `XenonPE_Patcher.cpp`: `grade_binary` is routed only when `version_major` is 8 (Tiger).
  - Kernels before Tiger keep the `grade_cpu_subtype` route.
  - Later kernels keep their own table, with the log line "XenonPE: grade_binary not routed (kernel version %d)".
- `XenonPlatform/Makefile`: `KEXT_VERSION := 0.0.5d25`. No key: Tiger keeps today's route (the lead's order). For test archives only until it has run.

**The build** (G5, clean, from `git archive`; the handoff's command line; load 1.18 at the start, timing not measured).

| Folder | Source | Exit | Warnings | Executable | Bytes |
|---|---|---|---|---|---|
| `leo-base` | `bdee019` unchanged | 0 | 0 | `b8b590fae1aa9e36719e1cf762cd703f`, the tested binary byte for byte | 146,872 |
| `leo-d25a`, `leo-d25b` | `dd4e68a` | 0 | 0 | **`5fbec0984ee2757b15705b591afd9c4e`** both times | 147,136 |

- `nm -u`: 501 imports, identical to the base's. No new kernel symbol.
- The built plist differs from the base's only in the two version strings.

**Leopard's link check of d25** (G5 10.5.8, `/mach_kernel`, as in L1):
- `kextload -n -t`: loadable.
- The no-load link with `-a` and `-s`: exit 0, no undefined names.

**The archive `XLGR.MKE`** (the name is my choice, for the lead to reserve):
- **`7b2a861a5f60b12cea01c61b980bc1c9`, 462,816 bytes.** `XRSN.MKE` (`92025222…`, 407,040 bytes) with only XenonPlatform's executable replaced, by `tools/host/repack_kext.py`.
- XenonPlatform's plist is `XRSN.MKE`'s, byte-identical: versions 0.0.5, the same keys, as with the `hw` archives.
- `repack_kext.py`: the other seven entries byte-identical.
- The G5's `mkextunpack`: 8 kexts. 7 executables and all 8 plists are identical to `XRSN.MKE`'s; only XenonPlatform's executable differs (`5fbec098…`).
- Kept in G5 `~/osx360-build/platform/xlgr-out/` with `MD5SUMS`.

**Tiger's checks: pending.**
- The script is `session-baseline/2026-12-12-afternoon/xlgr/xlgr-tiger-check.sh` (`1d48d0e8…`), dry-run.
  - It refuses unless platform holds the desk and `hw.availcpu` is 1.
  - It copies both archives from the G5 to `/tmp/xlgr` and checks their MD5s.
  - Then: Tiger's `mkextunpack` of both with every file compared, `kextload -n -t`, and the no-load link (`-n -a -s`). It loads nothing and writes nothing to the stick.
- To run after D24s's park and health, before my release. Never during E47a.
- **Pass:** both unpack (exit 0); 8 kexts each; exactly one differing file, `XenonPlatform.kext/Contents/MacOS/XenonPlatform` with `5fbec098…`; valid; the link exit 0 with a `.sym` file written; `hw.availcpu` 1 afterwards.

**What a start is expected to do.**
- **Tiger** (with `RFSEN.ELF` or its copy): as `rfsen`. The route is made as before (`version_major` 8), with the same keys and the same seven other kexts.
  - The free-page count will differ from `rfsen`'s 64679 (cache boot) by some pages: the archive is 55,776 bytes larger. It belongs to the profile, so it is not predicted.
  - The size lies between `XRSN.MKE`'s 407,040 and the 556,288 of earlier boots.
- **Leopard 10.5.8** (with `firmware`'s ELF, one processor):
  - Up to the root disk as L1 predicted. XenonPlatform logs "grade_binary not routed (kernel version 9)". The root disk through USB 3.5.2 is still the likely first stop.
  - If the root mounts: launchd's and dyld's `ppc7400` slices are graded by Leopard's own table. With the processor taken as a 970 they grade 3, so process 1 starts and there is no errno 86 panic.
  - **AltiVec hidden:** the first AltiVec word ends the program that runs it. `altivec` predicts that user space stops at `launchctl`.
  - **AltiVec visible:** `XLGR.MKE` has no emulator (it is the default's XenonPlatform). The first program to run one of the 29 forms av_emu knows gets an illegal-instruction exception. If that is launchd, Leopard panics ("%s died", `kern_exit.c:253`). Which program comes first: `altivec`'s count.
- **(b)** (the emulator with Leopard's offsets, composed on `XAVC.MKE`) follows after E47a's start.

## 2026-12-12: L2: `XAVC.MKE` under Leopard 10.5.8: all kexts link, but no Leopard start reaches user space: XenonPlatform's `grade_binary` route refuses launchd's only PowerPC slice (host lane, 14:13 to 14:23 by `date`; the lead's task after 14:12; nothing on the Xbox)

**In short.**
- **The blocker.** Every PowerPC program of Leopard read on the G5 has only a `ppc7400` slice. XenonPlatform routes `grade_binary` to a wrapper that grades 7400, 7450 and 970 as 0. The kernel then refuses to start `/sbin/launchd`, and Leopard panics.
  - Expected text: "Process 1 exec of /sbin/launchd failed, errno 86".
  - Every XenonPlatform we have does this: the default's `bdee019` binary (`XRSN.MKE`) and d11 (`XAVC.MKE`). So `LEO1`, `LEO2` and `LEO3` all stop there, if the root disk mounts.
  - The 08:11 entry checked that the route links and holds on 10.5.8, but not what it does there. That was my miss.
- **The emulator does not work under Leopard as built.**
  - d11's hook installs (the trap check passes, and the hook word is 0).
  - It reads two thread fields at Tiger's offsets (0x200, 0x1B0), and Leopard's are 0x40 further on (0x240, 0x1F0).
  - The usual case (the vector unit already on) is refused every time. The cold case (unit off) reads through an unknown word.
- **The link check.** `XAVC.MKE`'s seven kexts link, d11 included.

**1. Leopard's no-load link check on `XAVC.MKE`'s own kexts** (G5 `~/osx360-build/platform/leo2/`, as L1).

| Kext | Version | Executable MD5 | Against `XRSN.MKE` | Link on 10.5.8 |
|---|---|---|---|---|
| XenonPlatform | 0.0.5d11 | `c5507545…` | differs (d11, `9084ffc`) | `-n -t`: loadable. Linked against `kernel.6.0` with `-a` and `-s`: exit 0, no undefined names, 501 imports |
| XenonAudio, XenonEthernet, XenonFramebufferTest, XenonPCI, XenonSATA, XenonSMC | 0.0.5, 0.0.6d1, 0.0.5d3, 0.0.5, 0.0.5, 0.0.5d2 | `1b5beed2…`, `7b58cbf1…`, `4cd97a61…`, `8fdc57f9…`, `34385a84…`, `ee7fc9cc…` | byte-identical | L1's results hold (all link) |
| IOGraphicsFamily | 1.4.2 (Tiger's) | — | in the archive as in `XRSN.MKE` | L1's result holds |

**2. XenonPlatform d11's parts under 10.5.8's kernel** (`/mach_kernel` read in place on the G5; xnu-792.24.17 against xnu-1228.15.4).
- **What d11 adds.** d11 is the default's XenonPlatform (`bdee019`, the screen copy in bands) plus the AltiVec emulator (`c001f65` to `9084ffc`: 5 files, 1,139 lines added, nothing else). So the 08:11 table holds for d11 as for the default.
  - SMP and idle refuse by their word checks.
  - The patcher's look-ups are found.
  - `Debugger`, `pmap_enter` and `grade_binary` are routed.
  - The dcbz patch in `wrapPmapEnter` applies as on Tiger: it works on page contents, not kernel words.
- **`grade_binary`, the blocker.**
  - XenonPlatform routes it whenever `version_major` ≥ 8 (`XenonPE_Patcher.cpp:943`). The wrapper gives 0 for the 970, 7450 and 7400 subtypes (`:776`).
  - On the G5's 10.5.8, these PowerPC slices are all `ppc7400`: launchd, launchctl, dyld, libSystem, sh, bash, mount, kextd, sshd, WindowServer, loginwindow, Finder. dyld and libSystem also carry `ppc64` (ALL), which a 32-bit process does not take. The others have only `i386` beside `ppc7400`.
  - Leopard's source: `fatfile_getarch` takes only a grade above 0 (`mach_fat.c:156-173`), else `LOAD_BADARCH`. `load_init_program` panics when the exec fails (`kern_exec.c:2929`). dyld goes through the same grading (`mach_loader.c:1640`).
  - The kernel's own table, with the processor taken as a 970, grades `ppc7400` at 3 (`kern_machdep.c:95-113`).
- **The AltiVec hook (`installAltiVecEmulation`, `xenon_av_hook.c`).**

  | Part | Under 10.5.8 | Read |
  |---|---|---|
  | `_perfTrapHook`, `_trap` (exact names) | Found: `0x475984` (`__DATA,__common`, so 0 at start), `0xb0588` | `nm -m` |
  | trap() loads the hook (the install check) | Passes: `lis r2,0x47; lwz r0,0x5984(r2)` at `trap`+0x80. On Tiger: `lis r2,0x36; lwz r12,0x39cc(r2)` | `otool -tv` |
  | Hook word 0 (CHUD not loaded) | Expected. **The hook installs** | — |
  | Trap contract: `misc2` = the word, `misc3` = 1 through `a64PassAlong` | Unchanged (`Emulate64.s:253`, `:851-854`) | xnu-1228.15.4 |
  | savearea offsets (`misc2`, `misc3`, `srr0`, `srr1`, `vscr`, `vrsave`, `vrvalid`, `vr0`) | `savearea.h`'s diff renames types and changes a comment, and adds `SAVinject`: no field moved | source diff |
  | per_proc: `cpu_number` +0, `spcFlags` +0x14, `VMX_owner` +0x34; `facility_context`: `VMXsave` +0x10, `VMXcpu` +0x18 | Same. The fields up to `VMX_owner` are identical, and `vec_switch` reads 0x0, 0x34, 0x10 and 0x18 in both kernels | `exception.h`; `otool -tv -p _vec_switch` |
  | SPRG1 = the current thread | Same (`vec_switch`: `mfspr r17,sprg1`) | `otool` |
  | **thread → per_proc (`XAV_ACT_PER_PROC` 0x200)** | **Wrong: Leopard has 0x240** (`lwz r26,0x240(r17)`). `machine_thread` is unchanged, so +0x200 is `facctx.FPUcpu` under Leopard (a processor number, by the source) | `vec_switch`, `thread.h` |
  | **thread → curctx (`XAV_ACT_CURCTX` 0x1B0)** | **Wrong: Leopard has 0x1F0.** Under Leopard +0x1B0 is a field of the machine-independent thread; which one was not determined | `vec_switch` |
  | `pfAltivec` in SPRG2 | Set when the firmware tells of AltiVec (`LEO2`, `LEO3`) | — |

  - **The effect on one processor.**
    - The hook takes the processor number (0) as its per_proc pointer. It reads the 16 bits at address 0 and the words at 0x14 and 0x34: Leopard's `__VECTORS` code, vmaddr 0.
    - Whether page 0 is mapped for the kernel's data accesses: not checked (inferred yes, as `lowGlo` at 0x5000 is in the same segment).
    - **User mode, vector unit on (the usual case: 33 million on `avcold`):** the owner check compares a vector-page word with the unknown field. It fails, so the hook refuses (`CaseB`), and the trap goes on as without a hook: the program gets an illegal instruction.
    - **User mode, unit off (the cold case, key on in `XAVC.MKE`):** the hook takes the unknown field as a context pointer and reads +0x10 and +0x18 through it.
      - If it is 0: refused.
      - If it points to mapped memory: refused, unless the four conditions of `xav_cold_pick` hold by chance. Then a write into a wrong area follows (not expected, but not excluded).
      - If it points nowhere: a data fault in the kernel inside `trap()` with interrupts off, and a panic.
    - **Kernel mode:** reads only the savearea and would emulate correctly. Leopard's kernel is not expected to run the 29 forms av_emu knows (the 22, mfvscr, mtvscr, vaddcuw, vsubcuw, vpkpx, vupkhpx, vupklpx; my first count said 27 and missed mfvscr and mtvscr; rechecked at 14:49 with them and the data-stream instructions: still none): Leopard's commpage copy and set routines (`bcopy_970`, `bigcopy_970`, `bcopy_g4`, `memset_g5`, `memset_g4`) contain none of them.
- **Things of 12-07 that later builds changed and that matter on one processor.**
  - d12 (`99e8d8f`, `platform/av7-speed`) only adds the trap-page speed path behind `XenonAltiVecTrapPages`.
  - The hang-watch builds touch SMP only.
  - The open points of 12-07 (the speed, the 32-bit `HookTicks`) do not stop a start.
  - Nothing else.

**3. The prediction for a `LEO3.ELF` start on one processor (`XAVC.MKE` as built).**
- **Up to the root disk:** as L1 predicted for `LEO1`. The kexts link, and XenonPlatform starts on one processor. Its log adds "AltiVec emulation hook installed at 0x00475984".
  - The root disk through Leopard's USB 3.5.2 on our nubs remains the likely first stop.
  - Unknown: the firmware's patches, the attn bit, and XenonAudio waiting for kextd.
- **If the root mounts:** "Process 1 exec of /sbin/launchd failed, errno 86" (EBADARCH) on XenonPE's panic screen. This happens before any AltiVec word runs, so the emulator plays no part.
- **`LEO2` beside `LEO3`:** as built, both stop at the same panic as `LEO1`. Each would show only what `LEO1` shows (kernel, kexts, root disk). So a second Leopard start in the sitting is not worth it with today's archives.
- **With the `grade_binary` fix (below):**
  - `LEO2` and `LEO3` behave alike: d11 emulates nothing under Leopard, and LEO3 only adds the cold-case risk. Then `LEO2` is the cleaner start.
  - With AltiVec visible, launchd runs. The first program to execute one of the 29 forms gets an illegal-instruction exception. If that is launchd itself, Leopard panics ("%s died", `kern_exit.c:253`).
  - Which program comes first: `altivec`'s count of Leopard's words would tell. I have not counted.
  - `LEO3` is worth a start only with a hook that takes Leopard's offsets.

**The smallest change** (not built; for the lead to decide).
- **(a) For every Leopard start:** route `grade_binary` only on Tiger (`getKernelVersion() == kKernelVersionTiger`).
  - Under Leopard the kernel's own table then applies (`ppc7400` = 3 on a 970).
  - The default (Tiger) behaves as before, with the same route, so no key is needed. If the lead wants a key anyway: `XenonGradeBinaryTigerOnly`, off by default, set in the Leopard archives' XenonPlatform.
  - Each Leopard archive then needs the new XenonPlatform, composed by the rule: on `XRSN.MKE` for `LEO1` and `LEO2`, and on `XAVC.MKE` (from d11) for `LEO3`.
- **(b) For `LEO3` also:** the hook takes the thread's per_proc and curctx offsets from `vec_switch`'s first loads after `mfspr r17,sprg1`, by a word check of that sequence (Tiger 0x200/0x1B0, Leopard 0x240/0x1F0). If the pattern differs, it does not install. Until then, `XenonAltiVecEmulate` should be off in a Leopard archive.
- **The cost:** (a) is about 30 to 45 minutes for one build on the G5, the composition, and Tiger's no-load checks, per archive. (b) is about an hour more, with the host test of the hook.

**Files.**
- G5 `~/osx360-build/platform/leo2/` (the unpacked kexts, `out/d11.t`, `out/d11.link`, our `.sym`).
- The xnu sources read: `xnu-792.24.17` and `xnu-1228.15.4` (`savearea.h`, `thread.h`, `exception.h`, `Emulate64.s`, `kern_exec.c`, `kern_exit.c`, `mach_fat.c`, `mach_loader.c`, `kern_machdep.c`, `commpage/*.s`) from `github.com/apple-oss-distributions/xnu`, in the scratch folder, not committed.

## 2026-12-12: E47a: switch B with the five on the running `hw26` boot after D24s: criteria (written 13:44 by `date`, before any start; queue row 66; the owner's words of 13:42)

**The owner's words:** "Yes, run it" (desk note 13:42 on 2026-12-12), to the lead's question of 13:39:
> "May `platform` use those hours for a run with up to five processors (0, 1, 2, 3, 5) on the running `hw26` boot?"

The owner was also told that a hang would stand until the owner is back and has photographed it.
- Covered: one run, after D24s has ended, on the running boot (no restart, no shutdown), with PIR 0, 1, 2, 3, 5 at most, until the owner is back.
- Not covered: a second try after a hang. After a hang nothing is done to the Xbox. The owner can end the run by word.
- Not started before the lead's word that the desk is free (after `audio`'s checks of `XAU10.MKE` and the lead's rehearsals).

**The run.**
- `session-baseline/2026-12-10-evening/e47a.sh` `1ec26b50…`: `next10.sh` with PIR 1, 2, 3, 5 added to 0 (D24a's set; PIR 4 is the observer's) under `fork-storm.sh` (`storm-after5.sh` from five up).
- **Parts 47:** the marks + B (`ptesync` after the take), A off. O6 sets the value on one processor and checks its 25 words (LMW 47 of `lmw-d24.txt`).
- **The boot:** `hw26`'s boot of 09:13:50, about 6 h old at the start, after D24s. The observer stays armed from D24s (`NO_ARM=1`).
- **Length:** up to 240 min of the main watch. It ends earlier on the owner's word (`touch E47a/OUT/.endnow`).
- **Stub dry run 13:43:41:** O6 PASS for value 47; O4, O1, O2 and O3 PASS; no arm call; the runner called with +240.

**The criteria.**
- **The base:** the five without A, parts 15, hung after 4.6 and 33.7 min. With F(2,4), a run clean for t minutes has a chance of (1 + t/38.3)^-2 if nothing changed:

  | Clean for | 20 | 34 | 60 | 90 | 120 | 133 | 150 | 180 | 240 min |
  |---|---|---|---|---|---|---|---|---|---|
  | Chance | 43 % | 28 % | 15 % | 8.9 % | 5.9 % | 5.0 % | 4.1 % | 3.1 % | 1.9 % |

- **The caveat:** all three hangs of the five so far started within about 6 min of a fresh boot (this log, 08:11). Whether a 6-hour-old boot hangs at the same rate is not known. So a clean run here is weaker than the same minutes on a fresh boot, and the chances above hold only if old boots behave like fresh ones.
- **A hang, at any time:** B does not remove the hang. This counts on any boot.
  - Within about 20 min: B shows nothing.
  - Later: B may delay the hang, as A did (279.9 min, then a hang), but is no fix.
  - The holder, place and stage are read from the owner's photo. A holder that is not a core 0 thread, or a place or stage other than 8/3, would mean B changed the mechanism.
- **No hang until the end** (240 min, or the owner's word at t min): B delayed the hang on this boot, at the chance in the table, read with the caveat above. It does not replace a fresh run; the night's `e47.sh` (`c5a2079e…`, fresh boot, 420 min) is that run.
- **A check failure before the start** (O6, O4, O1, O2): nothing starts, and the run is not tried again. An O3 failure stops nothing.
- **Disturbances:** none planned. A look by another thread during the run is marked in the run's folder (as `D24s/DISTURBED.txt`).

## 2026-12-12: L1: Leopard's own link check on the G5 (10.5.8): all seven kexts of `XRSN.MKE` link; the three open points are settled (host lane, 12:38 to 12:45 by `date`; the lead's task L1; nothing on the Xbox)

**What was checked.**
- **The executables:** the exact ones, unpacked by my own reader from the default's `XRSN.MKE` (`92025222…`, a local copy whose checksum matches). They are not rebuilds.

  | Kext | Version | Executable MD5 |
  |---|---|---|
  | XenonPlatform | 0.0.5 | `b8b590fa…` |
  | XenonPCI | 0.0.5 | `8fdc57f9…` |
  | XenonSMC | 0.0.5d2 | `ee7fc9cc…` |
  | XenonAudio | 0.0.5 | `1b5beed2…` |
  | XenonEthernet | 0.0.6d1 | `7b58cbf1…` |
  | XenonSATA | 0.0.5 | `34385a84…` |
  | XenonFramebufferTest | 0.0.5d3 | `4cd97a61…` |

  - Each was put back into a bundle with its own `Info.plist` from the archive.
  - The eighth entry, Apple's Tiger `IOGraphicsFamily` 1.4.2, was not copied and not checked.
- **Where:** on the G5 (Mac OS X 10.5.8 `9L31a`), in `~/osx360-build/platform/leo1/` only.
  - Run as the normal user: no `sudo`, nothing loaded, nothing written outside that folder.
  - The symbol files kextload writes for Apple's kexts were deleted after the run. Only our seven `.sym` files and the outputs remain.
- **The check, per kext:**
  1. `kextload -n -t -z -k /mach_kernel <kext>`: Leopard's own test report.
  2. `kextload -v 3 -n -z -k /mach_kernel <77 × -a id@address of the G5's loaded kexts> -a <id>@0x5a000000 -s sym <kext>`: the real link, against the 10.5.8 ppc kernel file, without loading. It writes a symbol file.
- **The control:** a copy of XenonPlatform with one import renamed (`_usimple_lock` → `_usimple_lozk`, one string in the symbol table) fails as it should:
  - `kld(): Undefined symbols: _usimple_lozk`, then `kld_load_from_memory() failed`, exit 1.
  - So the check catches a missing name.

**The result.**

| Kext | Test (`-t`) | Link | Undefined names | What it linked against (besides the kernel) |
|---|---|---|---|---|
| XenonPlatform | loadable | exit 0 | none | `kernel.6.0` |
| XenonPCI | loadable | exit 0 | none | `kernel.6.0`, IOPCIFamily (and the KPI sets it needs) |
| XenonSMC | loadable | exit 0 | none | the same as XenonPCI |
| XenonAudio | loadable | exit 0 | none | `kernel.6.0`, IOPCIFamily, IOAudioFamily, OSvKernDSPLib |
| XenonEthernet | loadable | exit 0 | none | `kernel.6.0`, IOPCIFamily, IONetworkingFamily |
| XenonSATA | loadable | exit 0 | none | `kernel.6.0`, IOPCIFamily, IOATAFamily, IOSCSIArchitectureModelFamily and its two device plug-ins, the four storage families |
| XenonFramebufferTest | loadable, **one warning** | exit 0 | none | `kernel.6.0`, IOPCIFamily, Leopard's IOGraphicsFamily 1.7.3, the five KPI sets (an "opaque link") |

The warning (Leopard's text): "Kext has immediate dependencies on both com.apple.kernel and com.apple.kpi components; use only one style". It is a warning only: the kext still "appears to be loadable" and links.

**Against my prediction (entry "the Leopard try", `cdba98f`).**
- **The six names: my reading was wrong.** None is missing.
  - Four of them are in `kernel.6.0` as indirect symbols:
    - `_usimple_lock` → `_usimple_lock_EXT`
    - `_usimple_unlock` → `_usimple_unlock_EXT`
    - `_mutex_lock` → `_mutex_lock_EXT`
    - `_mutex_unlock` → `_mutex_unlock_EXT`
  - `_proc_selfname` and `_proc_selfpid` are in the `BSDKernel` set (kpi.bsd), which XenonFramebufferTest asks for.
  - My 08:0x search compared whole lines ending in the name. `nm` writes an indirect symbol as `I _name (indirect for _name_EXT)`, so the search missed them all.
- **`setAggressiveness`** (XenonEthernet's inherited vtable entry, not in 10.5.8's IONetworkingFamily): no undefined name. Leopard's C++ patcher fills the slot, as it does the `_RESERVED` pad slots in all seven.
- **XenonFramebufferTest's mixed `kernel.*`/`kpi.*` dependencies:** accepted with the warning above. It links by the "opaque link" (the KPI sets plus `kernel.6.0`).

**Does this hold for the link at boot (not by `kextload`)?** [read, in Leopard's public `xnu-1228.15.4`]
- The kernel's own linker is the same code: `libsa/load.c`, `dgraph.c` and `kld_patch.c`, compiled with `KERNEL`.
- The only differences found are where the base image comes from.
  - In the kernel it is the running kernel's own header (`load.c` line 824).
  - Its symbol table is mapped automatically from `__LINKEDIT` (`kld_patch.c` lines 2627 to 2641).
  - The user-space-only reload of the raw kernel (`load.c` line 876) is used only for a dependency named exactly `com.apple.kernel`. None of the seven has one.
- So the seven are expected to link at boot too, **if** their dependencies are in the kernel's catalogue by then [inferred].
- This also settles one of 08:11's unknowns: the kernel's symbol table must be in memory while the boot archive's kexts link, so it is there when XenonPlatform starts [inferred].
- Not read: whether the kernel checks the mixed dependencies itself. The warning above comes from `kextload`'s check of the bundle.

**Item 4 (the smallest change).**
- None is needed for linking. XenonPlatform, XenonPCI and XenonSMC link under Tiger (they run there) and under 10.5.8 (this check), so no candidate branch was made.
- For the other threads' kexts the finding is in `coordination/notes/` (gpu, audio, network). Nothing of theirs was changed.

**Item 5: what a first Leopard start with `LEO1.ELF` and `XRSN.MKE` would do, by this evidence (a prediction).**
- **The kexts:** none of the seven fails to link for missing names. A kext whose family is not in the kernel's catalogue at boot waits; it is not refused.
  - The catalogue holds the Leopard disk's boot archive and `XRSN.MKE`.
  - IOAudioFamily and OSvKernDSPLib are probably not in a boot archive, so XenonAudio probably waits for `kextd` [inferred]. Whether `kextd` can load a kext that exists only in the boot archive is **unknown**.
- **IOGraphicsFamily:** `XRSN.MKE` brings Tiger's 1.4.2, while the disk probably has 1.7.3. Which one the kernel takes is **unknown**.
  - With 1.7.3, XenonFramebufferTest links (this check).
  - With 1.4.2, it is not checked here (an Apple binary, not copied).
- **XenonPlatform** (from `cdba98f`): it starts with one processor. The SMP set-up, the release routine and the idle routine switch themselves off by their word checks. All the kernel names it looks up exist in 10.5.8.
- **Where the boot stops: not predictable from this evidence.** Linking is not where it stops. Still untested are:
  - whether the firmware's patches are enough for Leopard's kernel on Xenon (the firmware thread: unknown);
  - the root disk through the Leopard disk's own USB and storage drivers;
  - the graphics stack (which IOGraphicsFamily, then WindowServer).
- **What to look for on the photo:** with `-v`, a failed link at boot would show `kld(): Undefined symbols:` followed by the names. The kernel prints the same messages as `kextload` (`load.c`, `kload_log_error`).
- The words were compared only with 10.5.8. If the owner's disk has another 10.5 release, this check and `cdba98f`'s word checks must be redone against that kernel.

**Additions to item 5 (the lead's three points of 12:48; 12:48 to 12:54 by `date`).** The lead checked (12:45 to 12:47) that the owner's Leopard disk has the same `mach_kernel` (`ba94e897…`) and BootX (`0c074e16…`) as the G5's own, so everything above holds for that disk exactly.

1. **The commpage: every slot has a routine. No stop there is expected** [read, Apple's public source].
   - What I compared: Tiger 10.4.11's `xnu-792.24.17` against Leopard 10.5.8's `xnu-1228.15.4`. In both, `commpage.c` panics with "commpage no match for last, next address" when a slot finds no routine (line 547 in Leopard).
   - Between the two these are identical:
     - the 53 routine descriptors with their must-have and can't-have bits (`osfmk/ppc/commpage/*.s`);
     - the routine list (including the non-AltiVec `bcopy_g3` and `memset_g3`);
     - the capability bits (`cpu_capabilities.h`);
     - `commpage_init_cpu_capabilities`, the function that sets those bits at start;
     - `commpage_populate`, apart from two map names.
   - The starting capability word comes from the processor table in `start.s`. That table is the same in both. The firmware's processor-table patch was found at the same place in Leopard (firmware thread, 2026-12-11).
   - So with AltiVec hidden and the processor reported as today, Leopard computes the same capability word as Tiger and picks the same routines. Tiger runs with that word. The copy slots go to the 64-bit, no-AltiVec routines: `bcopy_64`, `bzero_128` and `memset_64` [inferred].
   - **The one difference in `start.s`** (for the firmware thread): Leopard's 64-bit start path (`start64`, line 305) clears one more bit in HID0, with the comment "Disable the attn instruction". By my reading of `ori` and `sldi 32`, the value is `1 << 32`, which is IBM bit 31. The handbook's HID0 table, as extracted, lists `en_syserr` at bit 30 and no field at bit 31. It names an `en_attn` field, but the text does not show which bit it is. What clearing this bit does on Xenon is **unknown**. If XeLL left it 0, it changes nothing.
2. **Tiger's IOGraphicsFamily 1.4.2 under Leopard.**
   - **The copy:** the executable on the G5's "Macintosh HD Tiger" volume (`79b73d0c…`) is byte-identical to the one in `XRSN.MKE`. I read it in place on the G5 and copied nothing; the symbol files `kextload` wrote for Apple's kexts were deleted.
   - **It links on 10.5.8:** `kextload -n -t` says "appears to be loadable". The real link exits 0 with no undefined names (an opaque link against the KPI sets and Leopard's IOPCIFamily 2.6). The only warning is a matching-style one: "A personality matches on IOResources but IOMatchCategory is missing or not equal to its IOClass".
   - **XenonFramebufferTest links against it:** I ran the link with Leopard's own 1.7.3 kept out of the search (`-e -c`, `-r` the System.kext plug-ins, `-d` IOPCIFamily, `-d` the Tiger 1.4.2). It exits 0, and the linked file is the Tiger copy.
   - **What the kernel does with them:** the Leopard disk's boot archive has no IOGraphicsFamily, so 1.4.2 is the one loaded, for XenonFramebufferTest. Once it is loaded, `kextd` will not load Leopard's 1.7.3 under the same name [inferred]. The kexts on the disk that need IOGraphicsFamily 1.7 (Leopard's graphics drivers and IONDRVSupport) then fail their version check [inferred, not tested].
   - **The next stop it could cause:** whether Leopard's WindowServer and CoreGraphics accept 1.4.2's framebuffer user client is **unknown**. That would be the next place for a stop, after the verbose text: when WindowServer starts.
   - **The verbose text needs neither** [read, `main` `9cdabb8`]:
     - The kernel writes its text into the console framebuffer that BootX passes on (`PE_Video`).
     - XenonPlatform copies that framebuffer to the GPU's scan-out on its own timer (`XenonPE_GPU.cpp`; in bands with the default's key). XenonPlatform starts that timer itself (`XenonPE.cpp` line 36).
     - Only XenosGPU (and XenosGPUProbe) stop it (`kXenonFuncPlatformStopFB`), and neither is in `XRSN.MKE`. XenonFramebufferTest does not touch it.
     - Before XenonPlatform starts, the screen shows what the firmware's own copy shows. That is the firmware thread's area; `LEO1`'s Tiger dry run shows it.
3. **Leopard's versions of the families, not Tiger's.** All six of our kexts with a PCI dependency linked against Leopard's IOPCIFamily 2.6 (the check above). None of our kexts depends on IOUSBFamily.
   - **XenonPCI's object layout holds** [read, the G5's SDK headers]. XenonPCI subclasses `IOPCIBridge` and was compiled against the 10.4u headers.
     - In the 10.5 SDK, `IOPCIBridge`'s own fields are unchanged.
     - The changed fields (`hotplugFirstBus` → `linkChangeOnly`) belong to `IOPCI2PCIBridge`'s separately allocated expansion data.
     - So XenonPCI's own members keep their place.
   - **What XenonPCI inherits from 2.6** (it cannot override them: they did not exist in 10.4u):
     - `IOPCIBridge::stop` (new in 10.5); it runs only if the bridge is stopped.
     - Reserved slot 2, which 10.5.8's IOPCIFamily uses. In Apple's public source of the nearest version (IOPCIFamily-106, 2.4.1; 2.6's source is not public) it is `setDeviceASPMState`, which sets the power-saving state of a PCI Express link. XenonPCI gets the family's default [inferred: called only for PCI Express devices].
   - **Where it can matter at run time** [read in 2.4.1, not tested]:
     - When the family publishes a device, it now walks the device's capability list for PCI Express, MSI-X and MSI (`IOPCIBridge.cpp` lines 1489 to 1505), through XenonPCI's config-space reads. Tiger's family did not.
     - Apple's USB host drivers from the disk (IOUSBFamily 3.5.2, EHCI and OHCI) attach to XenonPCI's device nubs. On Tiger, Tiger's USB drivers do that.
     - Whether 3.5.2's drivers need anything those nubs or the bridge do not give (properties, interrupt sources, power management) is **unknown**.
     - This decides the root disk (USB mass storage), so it is the most likely place for a Leopard start to stop once linking has passed [inferred].

**Files.** The outputs are on the G5 in `~/osx360-build/platform/leo1/out/` (`*.t`, `*.link`, `ctl.link`, `XenonPlatform.v6`, `XenonFramebufferTest.v6`). The bundles are in `kexts/`, the control in `ctl/`, our symbol files in `sym/`. Nothing of this is committed.

## 2026-12-12: what can hold `ptesync` (2a), the observer's stand after about a minute (2b), the siblings at the four named hangs (2c); XenonSMPProbe 0.0.6d1 built (host lane, 08:21 to 08:34 by `date`; the lead's questions; reading only, nothing on the Xbox)
Marks: [read] = the CBE Programming Handbook 1.1 text (`session-baseline/2026-12-11-cbe-handbook-text/handbook.txt`, by line), our source, the photo texts and this log, or `otool` of `mach_kernel.tiger` `def99c6e…` on the G5 (output not kept); [inferred]; [guess]; [unknown]. The handbook describes the Cell's one PPE with its own L2. The Xbox's three cores share one L2, so every [read] about the L2 and the bus is about the Cell, and that Xenon behaves the same is [inferred].

**0. The probe (the lead's yes to the build).**
- XenonSMPProbe 0.0.6d1, commit 3f7cb44. With `XenonSMPProbeSPRSet` = 2 (and `XenonSMPProbeSPR` true) it records MSR, TSCR, TTR, CTRL, TSRL, TSRR, HID6 and TB per thread. Thread 0 reads its own set first, before anything is written, so an SPR the chip lacks stops on thread 0 with the parking area untouched. Without the key the probe is as before.
- Built from clean on the G5 in `~/osx360-build/platform/probe2/`: no warnings; binary md5 `5cff4e7e…`; `otool` shows `mfspr r5,921`, `922`, `136`, `896`, `897`, `1017`.
- Not loaded, not in an mkext. The read is queue row 64: after D24s, on a default `rfsen` boot, one processor, Tiger's no-load link check on that boot first.

**2a. What `ptesync` waits for, and what could keep it waiting.**

What the text says [read]:
- Table A-1, the `ptesync` row (about line 42760): the IU "holds at issue until all queues and pipelines have drained". It does not name them.
- 10.3.3: a stall at issue stops both threads. 10.7.2.10 (18963–18969): `sync` (L = 0 or 1) blocks both threads until it completes; `eieio` and `tlbsync` do not stall threads; `isync` stalls both threads until all previous instructions complete.
- The queues (6.1, 7394–7411; 7582–7590; 8072–8088), shared by both threads: the I-ERAT and D-ERAT miss queues, the TLB, the instruction prefetch queue, the load-miss queue (8 entries), the CIU store queue (8 × 16 B), the NCU store queue (4 × 64 B, caching-inhibited stores), the L2 store queue (8 × 64 B), the L2 reload queue (6 × 128 B), the L2 snoop queue (4 × 128 B).
- 6.1.3.11 (7814–7819): `sync` makes the pending stores above the L1 globally coherent before it completes.
- The RAM facility's list (12073): `sync`, `tlbie`, `tlbsync` and `eieio` are bus requests without data. 4.2.7.6 (5250–5252): `tlbie` goes to all processor elements, and only one may issue it at a time.
- 10.7.2.3 (18890–18901): one D-ERAT miss outstanding for both threads; a second, from the other thread, stalls both threads' dispatch until the first is resolved. 10.7.2.5 (18921–18928): an unmasked pending system-caused interrupt stalls dispatch of both threads until it is masked or serviced.
- **Not in the text:** what a `ptesync` after `tlbsync` waits for on the bus, and what a core does when it snoops a `tlbie` while its own threads have translations in flight [unknown].

The candidates: what could keep each non-empty while both threads stand at issue, and whether that needs the sibling to run Tiger (the hang's condition):

| # | Queue or pipeline | What could keep it non-empty | Needs the sibling running Tiger? |
|---|---|---|---|
| 1 | The execution pipelines (instructions issued before the stall) | Only an instruction that itself waits on a queue below (a load miss, a `stwcx.`); otherwise they drain in cycles [inferred] | Not by itself |
| 2 | Load-miss queue, L2 reload queue | A load waiting for memory. The observer on core 2 loaded, stored and flushed through the same L2 and memory for 56 to 80 s after each stop (2b), so the L2 and memory answered then [inferred from the records]. A cacheable miss that never returns is unlikely [inferred] | Entries can be the sibling's, issued before the stall; no sign either way [unknown] |
| 3 | CIU, L2 and NCU store queues | A store waiting for its line (same argument as 2 [inferred]), or a caching-inhibited store a device does not take: no record either way [unknown] | The device case would need a device store by the sibling or the holder just before the stall [guess] |
| 4 | The holder's own `tlbie` and `tlbsync` on the bus | That `ptesync` after `tlbsync` waits until the `tlbsync` has completed, and that a `tlbsync` completes when every processor (core 0 included) has finished the snooped `tlbie`, is the PowerPC architecture's meaning of the sequence [inferred; Book III is not in the files]. What a core waits for before it finishes a snooped `tlbie` is not in the text [unknown] | Yes, if core 0's own snoop must wait for its other thread's translations in flight (a D-ERAT miss or table walk; loads already translated with the old entry). This is the one place where the sibling's work could enter [guess] |
| 5 | D-ERAT and I-ERAT miss queues, the table walk | One D-ERAT miss for both threads at a time [read, 10.7.2.3]; a walk fetches a PTE through the L2. Whether a walk can wait on a pending `tlbie` of the same core is not said [unknown] | Yes when the miss is the sibling's. The sibling runs the storm's faults (rings in T8b and T11: `vm_fault`, `pmap_copy_page`, dyld) [read]; that a miss was in flight at the stop is [guess] |
| 6 | The snoop queue: another processor's `tlbie`, `sync` or `tlbsync` | A second `tlbie` at the same time would break the one-at-a-time rule [read, 4.2.7.6]. Tiger's `tlbie` sites are in `cacheInit` (1, boot), `handlePF` (2), the `hw_protect_gv` area (2, place 8's subroutine at 0xa2d40 among them), `hw_rem_map` (4) and `_tlbie` (1; no caller in the kernel, and no kext in `XRSN.MKE` imports it) [read: `otool`, the scratchpad's import list]. The run-time ones sit inside the four 64-bit take places [read: T6b's reading]. Our stubs add `ptesync` (switch B), never `tlbie` [read]. So a second `tlbie` is not expected [inferred] | Not as a second `tlbie`; a sibling's `sync` is row 8 |
| 7 | A pending interrupt | Dispatch of both threads stalls until it is masked or serviced [read, 10.7.2.5]. The holder runs with EE off at the take places [read: T8b's reading], so its own are masked. The sibling with EE on takes its interrupt when its committed instructions finish; nothing in the text needs issue for that [inferred]. Core 0 takes the device interrupts: in D24n PIR 0 had `ext` 3,141,079, the others about 135,000 [read] | Yes (the sibling takes them), but the text gives no way for one to keep `ptesync` waiting [inferred] |
| 8 | The sibling's own barrier at the same moment | Its `sync` or `isync` also stalls both threads [read, 10.7.2.10]; Tiger's mutex paths issue them (`mlckPatch_isync`, `mulckPatch_eieio` are among the last samples in D24n and D24a [read]). Two barriers of two threads at once: not covered by the text [unknown]. Only one instruction can hold the shared issue stage, so both cannot "hold at issue" in the strict sense [inferred from 10.3.3] | Yes [guess] |

So [inferred]: if `ptesync` holds issue for both threads, the sibling's spinning has stopped too. What is left of the sibling is work it issued before (2, 3, 5), an interrupt (7) or a barrier (8). Of all the queues only 4, the bus completion of the holder's own `tlbie` and `tlbsync`, depends on anything outside the core, and the sibling can enter it only through core 0's own snoop of that `tlbie` (4 with 5) [guess]. The text carries no more.

Against "any two threads of one core" [read]: in the four-processor runs PIR 2 and PIR 3 (core 1's pair) ran together for 643 min under the same load without a hang, and every named holder is a core-0 thread. What core 0 has that core 1 has not: PIR 0 takes the device interrupts [read: the `ext` counts]; PIR 0 is XeLL's start thread [read: `startup.S`]; core 0's TSCR and TTR against the others are [unknown] until queue row 64.

**2b. The observer's stand after about a minute.**
- **The handbook** [read]: 9.15 (17172–17180): a checkstop shuts down the PPE and the rest of the chip. Its named causes include two machine checks close together, "a watchdog timeout" and an external hardware signal. The details are left to the CBE Hardware Initialization Guide, which is not in the files. 8.7.2 (13347, 13355): an outstanding storage access "might timeout and a checkstop might occur" (the Cell's token manager). No time value for any watchdog or timeout. The words "hang detect", "hang pulse" and "recovery" do not occur in that sense.
- **The public Xenon sources:** the Linux Xenon patch (`session-baseline/2026-12-11-linux-tlbie-src/patch-7.3-xenon0.30.diff`) has no checkstop, watchdog or hang [read]. For libxenon and xell-reloaded GitHub's code search returned nothing, even for a word they contain, so the search says nothing [unknown]. XeLL's `startup.S` (read on 12-11) sets HIDs, TSCR, TTR and CTRL, no timer of this kind [read].
- **Our code** [read]: the observer leaves its loop only through its stop word, written only by `hangWatchObserverArm` (a new arm) and `haltRestart` (shutdown or restart). Neither runs in a hang. The observer takes no lock, takes no interrupt (EE off as XeLL left the thread: MSR 9000000002003000 in the 11-24 probe), and calls nothing. It needs only loads of Tiger's words, stores and `dcbf` to the scanout and its block, `mftb`, and one `sync` after each phase cell (5 a pass).
- **Where it stood** [read: the photo texts]: D24n and D24a "p w", f 00. It drew the 'w' cell, then stood in the `sync` after it, the load of its stop word, or the `mftb` loop. A standing time base is out: the loop ends after 1,000,000 equal reads (`kXenonObsFrozenLimit`), and the next cell would be 'a' with f 1.
- **The times are not one value** [read]: T8b 473 passes (about 80 s), T11 332 (56 s), `hw20` 66 s, `hw21` 60 s, D24n 373 passes (0x6dab − 0x6c36, about 67 s), D24a 329 (59 s). So 56 to 80 s, not 59 to 66.
- **So** [inferred]: nothing in our code or Tiger's ends the observer. It stands in an access to memory, in a barrier, or because its core stops dispatching. In `hw20` and `hw21` the other thread of its core ran no Tiger (PIR 0, 1, 2 only), and it stood all the same, so its own core's sibling is not the cause.
  - A chip timer with one fixed time would give one value. A timer read on a coarse pulse would give a window; 56 to 80 s fits a window of about 1.4 : 1 [guess, no text supports it].
  - Whether it is a checkstop, a stall of the path to memory (on the Xbox the memory controller sits in the GPU part), or something else is [unknown].
  - As the lead says, it is an effect either way: in every case the processors had stood 56 s or more before.

**2c. The sibling on core 0 at the four named hangs** (from the photo readings in this log and the photo texts).

| Hang | Holder | Sibling | Last seen doing | Age of that sample |
|---|---|---|---|---|
| T8b (`hw22`, PIR 0, 1, 2; 5.2 min) | PIR 0 (no marks then) | PIR 1 | Newest decrementer sample `vm_page_deactivate` +0x208 (kernel). Its `i` changed in the stop pass (it began our idle routine then). In the stop pass cpu 0 signalled it (kind 0, AST, answered) | Its last decrementer in the stop pass 0x152c, the pass the lock was taken: at most one pass (about 0.17 s) apart, order inside the pass unknown |
| T11 (`hw23`, five; 4.6 min) | PIR 0, place 8, stage 3 | PIR 1 | Newest sample at 0x19216668, in a kext that is neither the kernel nor XenonPlatform (which one is unknown); before it `refreshCopyRows` +0x3a4 (the screen copy) and `lck_mtx_lock` +0x168. A kind-1 signal from cpu 5 reached it in the stop pass and was handled | The stop pass 0x0a04; that its `d` last changed there, as in the others, is [inferred] (the entry names the stop pass only) |
| D24n (`hw26`, five, A on; 279.4 min) | PIR 1, place 8, stage 3 | PIR 0 | Newest sample user 0x8ef4b178 (thread perl 10587); before it `new_addr_hash` +0x10 (LR in `tws_insert`). After the stop cpu 5 signalled it (c0000405, never answered) | Record 1 of the hang watch: age 3988 ms, the holder's 3989 ms, so the sibling's last decrementer is 1 ms younger than the holder's. `d` last changed in the stop pass 0x6c36 |
| D24a (`hw26`, five, A off; 33.7 min) | PIR 0, place 8, stage 3 | PIR 1 | Newest sample `hw_rem_map` +0x77c: the `isync` right after `mtmsrd r17`, where `hw_rem_map` turns interrupts back on before it branches to its exit (0x9da78 to 0x9da80) [read: `otool`]. So it took its last decrementer the moment it left an interrupts-off section of `hw_rem_map`, which is one of the TLB lock's take places. In the stop pass it and PIR 0 signalled each other (kind 0, answered) | `d` last changed in the stop pass 0x2f9b, the pass of the lock word: at most about 0.18 s apart |

Read together [inferred]:
- Every time, the sibling took its last decrementer in the stop pass; in D24n within 1 ms of the holder's.
- At the sample it was in the kernel's mapping or page code twice (T8b, D24a), in user code once (D24n), in an unknown kext once (T11). In T8b and D24a cpu 0 and cpu 1 signalled each other in the stop pass.
- What the sibling did after its last decrementer is not on the screen: with EE off it takes none, so "spinning with EE off" and "stopped at issue" look the same.

**What this changes:** the lead's point stands in the text: a spinning sibling cannot hold an issue-stalled `ptesync`. If the hang is at `ptesync` itself, the one candidate in the handbook's terms is the bus completion of the holder's own `tlbie` and `tlbsync` (row 4), which the sibling can reach only through core 0's own snoop (rows 4 and 5) [guess]. That stage 3 means "at `ptesync`" and not "between it and the release" is still not separated. Nothing here needs the Xbox; D24s and row 64 are unchanged.

## 2026-12-12: the forward-progress timer (TSCR, TTR): what the handbook says, what XeLL writes, and a proposal to read it on all six threads (host lane, until 08:20 by `date`; the lead's question; reading only, nothing on the Xbox)

The lead's lead, from memory and unchecked: the PPE has a forward-progress timer against one thread starving the other, set in TTR (SPR 922) and switched on in TSCR (SPR 921). Tiger never writes either, so they hold what the loaders left.

Sources:
- The handbook text: `session-baseline/2026-12-11-cbe-handbook-text/handbook.txt`, CBE Programming Handbook 1.1. Line numbers below are in that file.
- Read through the GitHub API (text only; nothing saved):
  - XeLL: `Free60Project/xell-reloaded` at `b1bb00b51df8`, `source/lv1/startup.S` and `source/lv1/xenonsprs.h`.
  - libxenon: `Free60Project/libxenon` at `6be28d945d6a`: `libxenon/drivers/ppc/xenonsprs.h`, `startup/xenon/startup_from_xell.S`, `drivers/elf/elf_run.S`, `drivers/xenon_soc/cpusleep.S` and `drivers/xenon_soc/xenon_power.c`.
- Linux's Xenon patch: `patch-7.3-xenon0.30.diff`, already in `session-baseline/2026-12-11-linux-tlbie-src/`.
- Not read: Linux's `reg.h` and Cell's `pervasive.c` (raw.githubusercontent.com answered 429 and 404). They are not needed for the numbers below.

**1. The handbook (section 10.4.6 to 10.6.3, pages 307 to 317). The lead's memory holds in substance, with six corrections.**
- **TSCR** (10.4.6, l. 18118), a 32-bit register. Its fields:

  | Bits | Field | What it does |
  |---|---|---|
  | 0:4 | DISP_CNT | The dispatch duty cycle. 0 means 32 (l. 18327). |
  | 9, 10 | WDEC0, WDEC1 | Decrementer wake-up of a suspended thread 0 or 1. |
  | 11 | WEXT | External-interrupt wake-up. |
  | 12 | PBUMP | Raises a low-priority thread to medium while an interrupt is pending. |
  | 13 | FPCF | "Forward progress count flush enable". |
  | 15 | PSCTP | Privileged (not hypervisor) state may change thread priority. |
  | 16 | UCP | Problem state may change thread priority. |

  - FPCF only enables the flush. The text says it "should be set to '1'" in normal operation.
- **TTR** (10.4.7, l. 18217) has one field, TTIM (bits 44:63). It is copied into the thread's TSRL[FWDP] (bits 44:63, read only) at every instruction that thread completes.
- **How the timer works** (10.6.3, l. 18758):
  - FWDP counts down on each cycle in which this thread completes nothing while the other thread completes an instruction.
  - It does not change when neither thread completes.
  - At one, with FPCF set, the other thread is flushed after its next completion, and its dispatch is stalled until the starved thread completes an instruction. With FPCF clear, nothing happens, though FWDP still counts.
  - The handbook's example sets TTIM to 0x1000 (4096 completions of the other thread).
- **Correction 1: the SPR numbers are not in the handbook.** 921 (TSCR), 922 (TTR), 896/897 (TSRL/TSRR) and 136/152 (CTRL read/write) are from XeLL's and libxenon's `xenonsprs.h`.
- **Correction 2: per thread or per core, the handbook says both.**
  - Per core: 10.4 lists TSCR and TTR with HDEC, CTRL, HID0 and HID1 as "thread-independent" registers (l. 17738), and TSCR carries per-thread fields (WDEC0, WDEC1).
  - Per thread: 10.6.3 says each thread "has a dedicated set of these resources" (l. 18769).
  - Unknown which holds; a read on both threads of a core would show it.
- **Correction 3: reset values.** The handbook gives only UCP and PSCTP, both 0 after power-on reset (l. 17666). TTIM's and FPCF's are not given.
- **Correction 4: who may write.** The register table says R/W (l. 14014). The privilege needed for TSCR and TTR is not stated; writing CTRL's TE bits needs hypervisor state (10.3.2).
- **Correction 5: the handbook's example is inconsistent with its own figure.** The example sets FPCF with `(1<<19)`, which by the figure is PBUMP (bit 12). FPCF, bit 13, is `1<<18`.
- **Correction 6: whether the timer covers a thread at `ptesync`. By the text: no.**
  - Table A-1 (l. 42760): `ptesync` "holds at issue until all queues and pipelines have drained".
  - 10.3.3: stalls at issue "stop both threads" ("in general"), while blocks at dispatch stop one.
  - So while one thread of a core stands at `ptesync`, its sibling completes nothing either. FWDP does not count, and the timer never acts.
  - The timer only covers a thread blocked at dispatch while its sibling keeps completing.
  - This is inferred from three places. 10.6.3 does not name `ptesync`.

**2. Public Xenon sources, and our own start path.**
- **XeLL stage 1** (`startup.S`): `start_from_rom` begins with `bl init_regs`. Thread 0 comes there from `_start`. The others come through `other_threads_startup` (which runs `init_regs` on even PIRs, then sets CTRL to `0x00C00000`, both threads enabled) and then `rfid` to `start_from_rom`. So every thread runs `init_regs`, which writes:

  | Register | Value |
  |---|---|
  | HID0 | 0 |
  | HID4 | `0x3f00 << 32` |
  | HID1 | `0x9c301040 << 32` |
  | HID6 | `0x18038 << 32` |
  | TSCR | `0x001D0000`: WEXT, PBUMP, FPCF, PSCTP; DISP_CNT 0 (= 32) |
  | TTR | `0x1000` |

- **Our console ran `init_regs` on core 0 too, as far as the 11-24 probe shows.** The four HID values are exactly the table of 2026-11-24 for all six threads, PIR 0 included (entry "SMP thread state and time base probe"). `init_regs` writes TSCR and TTR right after HID6. So core 0 very probably got the same TSCR and TTR [inferred; not read].
- **libxenon** (stage 2 and the ELF start):
  - TTR is never written.
  - TSCR is written only in `prepare_sleep` (`xenon_power.c`, l. 55). It changes WDEC0, WDEC1 and WEXT (mask `0x700000`) and sets WEXT on even PIRs. FPCF is untouched.
  - CTRL is written in `wakeup_secondary` (`0xC00000`) and in `cpusleep` (0, the thread suspends itself).
  - `startup_from_xell.S` and `elf_run.S` write HID6 only.
- **Linux's Xenon patch:** no TSCR, TTR or CTRL access. `smp.c` uses `smp_generic_kick_cpu`.
- **Our own path writes none of the three:**
  - OpenBIOS, `origin/main` and `origin/codex/usb2-ssd-boot`.
  - The drivers, `origin/main` and the `hw` branch (XenonSMP's trampoline, the observer).
  - Tiger (this log's earlier reading of Tiger: no write to CTRL, TSCR or TTR).
  - So the secondaries keep what XeLL left.
- **Expected on all three cores, if our console's XeLL matches this source:** TSCR `0x001D0000` (WEXT may differ, per `prepare_sleep`) and TTR `0x1000`. That is the forward-progress flush **on**, at the handbook's own value. Which XeLL build is in our console's flash is not known.

**3. Proposal (not a run): read TSCR, TTR, CTRL, TSRL and TSRR on all six threads, with XenonSMPProbe's SPR mode.**
- **The change:** a second SPR set behind a key (e.g. `XenonSMPProbeSPRSet` = 2). It records MSR, TSCR (921), TTR (922), CTRL (136), TSRL (896), TSRR (897), HID6 (a control, known `0001803800000000`) and TB.
  - That is 8 values of 8 bytes, the present record. The stub's length and the restore path stay the same; only the SPR numbers change.
  - PIR 0 reads its own first, then the parked threads run the stub, as on 2026-11-24.
  - Built clean on the G5, with Tiger's no-load link check. Nothing goes into the default mkext.
- **Where:** a default `rfsen` boot, one processor, nothing loaded by hand, PIR 1 to 5 parked in OpenBIOS. Not on `hw26` (its observer holds PIR 4), and nothing before D24s.
  - Claim; `kextload` the probe; read `system.log`; `kextunload`; health; release.
- **What could go wrong:**
  - **An SPR this chip does not implement.**
    - On PIR 0, Tiger's kernel (MSR HV = 1 on 11-24, so the privilege is there) would take a program interrupt: a panic, so a restart through the owner.
    - On a parked thread (HRMOR 0), the interrupt lands in Tiger's 0x700 handler on a thread without a per_proc: unknown, likely a panic.
    - It is unlikely, because XeLL writes 921 and 922 and writes 152 on these threads at every start [source; not measured on our build]. Still, the run should be treated as one that may need the owner.
  - **The release itself:** run once without trouble (11-24, `pmapdef`); unchanged apart from the numbers.
- **Pass criteria:**
  - Six records, at `0x07E00C00 + PIR × 0x40`, PIR 0 to 5.
  - HID6 `0001803800000000` in each (the stub ran as built).
  - Each secondary's TB within `0x1000` ticks of PIR 0's (11-24: `0x33` to `0x246`).
  - Afterwards: the park word `48000000` again, "SPR probe done … areas restored" in the log, `hw.availcpu` 1, no panic, `xbox-health.sh` PASS.
- **What each outcome would mean:**
  - **Core 0 different from cores 1 and 2** (FPCF 0 or another TTIM on PIR 0/1): a lead. Next would be a build that gives core 0 the others' TSCR and TTR behind a key, then PIR 0, 1, 2 under the quick load. That set hung after 8.0 min on average in six runs without the marks, so a clean 60 min would have a chance of (1 + 60/48)^-6 = 0.8 % if nothing changed.
  - **All equal, timer on** (FPCF 1, TTIM `0x1000`; the source's prediction): the timer has been on everywhere through every hang. With correction 6 (the hold at issue stops both threads, so the timer cannot count), it is not the missing piece. Drop this lead.
  - **All equal, timer off** (FPCF 0 or TTIM 0): our console's XeLL differs from the source. Switching XeLL's values on in all cores behind a key is a testable change, with the same three and the same 0.8 % test. The handbook still says it cannot act on a thread held at `ptesync`, so it would test the reading of correction 6 as much as the hang.
  - **Per thread or per core:** equal values within each pair (PIR 0 = 1, 2 = 3, 4 = 5) fit one register per core. A difference within a pair would show per-thread copies.

## 2026-12-12: the Leopard try: what the default's XenonPlatform and the seven kexts assume of Tiger, checked against the G5's Leopard 10.5.8 kernel (host lane, 08:02 to 08:11 by `date`; the lead's request; nothing on the Xbox)

The question (lead, about 07:58): `LEO1.ELF` loads the default's `XRSN.MKE` under a Leopard kernel. Which parts depend on Tiger 10.4.11, do the looked-up symbols exist in Leopard, and would the kexts link?

**What was read.**
- Source: `main` `9cdabb8`. The keys come from the default's own mkext (`XRSN.MKE` `92025222…`, a local copy whose checksum matches).
  - The default's XenonPE keys: `XenonSMPThread1` to `5`, `XenonSMPDeferStart`, `XenonSMPIdleLow`, `XenonPmapFastScan`, `XenonGPUHeap`, `XenonGPUInterrupt`, `XenonPanicScreen` and the four `XenonFBRefresh` keys.
  - So the SMP set-up runs on every default boot, even with one processor.
- The G5's kernel: Mac OS X 10.5.8 (9L31a), the `ppc` half of `/mach_kernel`. Compared with Tiger's `mach_kernel.tiger` (`def99c6e…`), using `nm -p`, `otool -t` and `otool -l`. Symbol lists and words stay in the scratchpad.
- The Kernel.framework headers on the G5: the 10.4u SDK against 10.5.
- Leopard's public xnu source (`xnu-1228.15.4`) for five function declarations.
- **Not known:** which Leopard kernel `LEO1` boots. If it is not 10.5.8, the word checks below must be redone on that kernel.

**a. Parts that run on a one-processor default boot and depend on Tiger 10.4.11's layout or words.**

| Item | Depends without a check? | Under 10.5.8 | Where read |
|---|---|---|---|
| SMP set-up (`setupSMP`) | No: it compares `cpu_sync_timebase`'s first 4 words with Tiger's | They differ at word 1 (`bfa1fff4` against `bfc1fff8`). The set-up stops with "SMP disabled: cpu_sync_timebase does not match" before it writes anything: one processor, as now | `XenonPE.cpp:149`; `otool -t` |
| Release routine (`__start_cpu`) | No: 16 words checked | Not reached. It would differ at word 6 (`addi r29,r3,-0x234` against `-0x1f4`) | `XenonSMP.cpp:72`; `otool -t` |
| The idle routine (`machine_idle` → XenonSMPIdle) | No: 4 words checked | Not reached. It would differ at word 1 (`lwz r12,0x240(r12)` against `0x200`) | `XenonPE.cpp:153`; `otool -t` |
| per_proc offsets and `PerProcTable` layout | Only used with SMP on | Not reached. Leopard's per_proc differs: the two words above are 0x40 further on. The hang watch's offsets (the `hw` builds, not the default) would be wrong there | `XenonSMP.cpp:210` |
| Patcher: `Debugger`, `pmap_enter`, `grade_binary` routed | **Yes**: no word check. Their first 4 words are copied into a trampoline, and a missing name is not checked (it would write at address 0) | Found. The first 4 words of each have no branch and no read of r0 before it is set, so the trampoline holds. The argument lists are the same as Tiger's | `XenonPE_Patcher.cpp:697,829`; `otool -t`; xnu-1228.15.4 `osfmk/ppc/pmap.c`, `bsd/dev/ppc/kern_machdep.c` |
| Prefix look-up (`resolveKernelSymbol` takes the first name that starts with the given text) | **Yes** | For all seven names so looked up, the first match in 10.5.8's symbol table is the exact name | `XenonPE_Patcher.cpp:558`; `nm -p` |
| `kmem_alloc_pageable`, `mapping_make` (all device maps), `pmap_sync_page_data_phys` | **Yes**: called with Tiger's argument lists | Same declarations, and the same `mmFlg*` values | `XenonPE.hpp:19`; xnu-1228.15.4 `osfmk/ppc/mappings.h`, `osfmk/vm/vm_kern.c`, `osfmk/vm/pmap.h` |
| `PE_state.video` (screen copy, panic screen) | **Yes** | `PE_Video` has the same size, and the six fields used are at the same offsets (`v_resv[4]` became `v_offset`, `v_length`, `v_resv[2]`). The diff showed no other change in `PE_state_t` | Header diff on the G5 |
| `boot_args` (the GPU heap and panic-record RAM check) | **Yes** | Revision 2 adds `exdata` and `exdatalen` at the end. `PhysicalDRAM` is at the same offset | Header diff, `pexpert/ppc/boot.h` |
| `iso_font` (panic screen only) | **Yes**: exact name, the glyph format assumed | Found. Whether its format is unchanged: **unknown** | `XenonPE_Panic.cpp:119` |
| The kernel's Mach-O header and symbol table (looked for from `IOLog`'s page downwards) | **Yes** | `__TEXT` is at 0xe000 in both kernels, so the header is found. Whether the symbol table is still in memory when XenonPlatform starts depends on `LEO1`'s loader: **unknown** | `XenonPE_Patcher.cpp:473`; `otool -l` |
| Version gates (`version_major`) | — | Found. 9 takes the `>= Tiger` branches (as Tiger does). The `== Tiger` part (the flush patch) is off, and its key is not set in the default anyway | `XenonCommon.hpp:95`; `nm` |
| Emulation counter (low-memory word 0x5210), flush patch | Only with `XenonPmapStats` or `XenonPmapFlushPatch` | Not set in the default: not reached | `XenonPE_Patcher.cpp:352,810` |

**b. The kernel symbols looked up at start, in 10.5.8.**
- All found: `_kmem_alloc_pageable`, `_mapping_make`, `_pmap_sync_page_data_phys`, `_Debugger`, `_pmap_enter`, `_grade_binary`, `_Emulate64`, `__start_cpu`, `_cpu_sync_timebase`, `_machine_idle`, `_PerProcTable`, `_processor_exit`, `_iso_font`, `_PPCcalls`, `_commPagePtr32`, `_copyin`, `_copyout`, and the link-time `_version_major`, `_PE_state`, `_kernel_pmap`, `_PE_parse_boot_arg`.
- What a missing one would do (from the source):
  - The patcher's three function names: `initPatcher` fails, and XenonPE's `start` returns false (`XenonPE.cpp:38`). **This stops the start.**
  - The three routed names: not checked.
  - The SMP names: SMP off.
  - `PerProcTable` or `processor_exit`: no stopping of processors.
  - `iso_font`: the panic screen without its font.
  - `Emulate64` and the flush names: that feature off.

**c. Linking the seven kexts (and Apple's Tiger `IOGraphicsFamily` 1.4.2, the eighth entry in `XRSN.MKE`) under 10.5.8.**
- **Versions:** every requested version lies between the bundle's compatible version and its version on 10.5.8, so all are accepted.
  - `com.apple.kernel.iokit`, `libkern`, `mach` at 1.1: Leopard has 7.9.9, compatible from 1.0.0b1.
  - The `kpi` 8.0.0 and 8.11.0 requests: Leopard has 9.8.0, compatible from 8.0.0b1, 8.0.0d0 or 7.0.
  - The families:

    | Family | Requested | Leopard version | Compatible from |
    |---|---|---|---|
    | IOPCIFamily | 1.1 | 2.6 | 1.0.0b1 |
    | IOAudioFamily | 1.1 | 1.6.9fc5 | 1.1d25 |
    | IONetworkingFamily | 1.1 | 1.6.1 | 1.0.0b1 |
    | IOATAFamily | 1.5.1 | 2.0.1 | 1.0b1 |
    | IOSCSIArchitectureModelFamily | 1.0.0 | 2.1.1 | 1.0.0 |
    | IOSCSIMultimediaCommandsDevice | 1.0.0 | 2.1.1 | 1.0.0 |
    | IOGraphicsFamily | 1.4.2 | 1.7.3 | 1.0.0b1 |

- **Imports:** each kext's undefined symbols (read from the mkext's binaries) were checked against 10.5.8's kernel and the families it names. All are found except these:
  - **`_RESERVED…` vtable pad entries.** These are slots 10.5 has taken into use: IOService 3 and 4, IORegistryEntry 5, IOPlatformExpert 1, IOPCIBridge 0 to 2, IOAudioEngine 1 to 12, IOAudioDevice 3 to 5, IOEthernetController 0 and 1, IOSCSIMultimediaCommandsDevice 5 to 7, IOUserClient 0, IOFramebuffer 0.
    - Three of them (IOService 3, IORegistryEntry 5, IOPlatformExpert 1) are missing from Tiger's kernel too, and the kexts load on Tiger. So the linker fills such entries from the parent class, and the same is expected on 10.5 (inferred).
  - **`IONetworkController::setAggressiveness(unsigned long, unsigned long)`** (XenonEthernet) is not in 10.5.8's IONetworkingFamily. XenonEthernet's source does not name it, so it is an inherited vtable entry. Whether the linker fills it like the pad slots: **unknown**.
  - **Six names that are in 10.5.8's kernel but not in its `kernel.6.0` list:**
    - `_usimple_lock` and `_usimple_unlock`: XenonPCI, XenonPlatform, XenonSMC.
    - `_mutex_lock` and `_mutex_unlock`: XenonSMC, XenonFramebufferTest.
    - `_proc_selfname` and `_proc_selfpid`: XenonFramebufferTest.
    - They resolve if the old `com.apple.kernel.*` dependencies link against the whole kernel. On 10.5.8 those three bundles have no executable. **Unknown**, not checked.
  - **XenonFramebufferTest mixes** `com.apple.kernel.*` and `com.apple.kpi.*` dependencies. Whether 10.5's linker accepts the mix: **unknown**.
  - **Apple's Tiger IOGraphicsFamily 1.4.2** (kpi dependencies only): all 530 imports are in 10.5.8's KPI sets or IOPCIFamily, except the pad slots IOService 4 and IOUserClient 0. Whether this copy or Leopard's own 1.7.3 gets used depends on `LEO1`'s system disk: **unknown**.

**In short:**
- Nothing that runs on a one-processor default boot writes into Tiger-only words without a check. The SMP and idle parts refuse by their word checks.
- The unchecked parts (the three routed functions, the prefix look-ups, the device maps, `PE_state`, `boot_args`) match on 10.5.8.
- The link risks are the six whole-kernel names, `setAggressiveness`, and the mixed dependencies of XenonFramebufferTest. A log of `LEO1`'s boot would show which, if any, bites.

## 2026-12-12: D24f on `hw26`: PIR 0, 2, 3, 5 (no PIR 1) ran 480 minutes under the quick load without a hang; 643 minutes clean without PIR 1 in all

**The run.**
- Machine and code: `hw26`, boot 23:46:53 on 2026-12-11, a cache boot of XenonPlatform d24 (0.0.5). Parts 15: the marks only, A and B off.
- The go: the owner's "Yes please" (desk note 23:44), to the lead's question about processors 0, 2, 3 and 5 for up to 8 hours. Passed on by the lead at 23:48.
- The runner: `night4.sh` `0876f7e9…`, which calls `next10.sh` `9f32f209…`. Dry-run at 23:43; started 23:49:04.
- Checks before the start:
  - O6 PASS: value 15, all 25 words (23:49:16).
  - O4, O1, O2 PASS (23:49:48). The ratio before/after was 0.993.
- Processors: PIR 2, 3, 5 started 23:52:16 to 23:52:21. Four were RUNNING from 23:52:23 (`hw.availcpu` 4; IOCPUState Running for 0, 2, 3, 5).
- O3 FAILed on the check side as in T12, as named beforehand. Its slots expect logical 1 and 2 to be PIR 1 and 2. It stopped nothing.
- Load: `fork-storm.sh` from four up (`storm-after4.sh`), until the main watch ended at 07:52:19.

**What it did** (from `run.log`, `hb.log`, `ping.log`, `kw.log`, `fires.log` and `load-live.txt` in the run's folder):
- No hang in 480 minutes: 14118 bursts, at about 1,770 per full hour from 00 to 06 (226 in the part hour from 23:52, 1,492 in the part hour to 07:51).
- Heartbeats 14131, longest gap 3 s. Ping: 139972 replies, longest gap 0.2 s. Stalls 0.
- The hang watch fired 0 times in 21653 checks.
- The lock word at 0x5180 was read 57626 times every 0.5 s. It was not 0 in 84 reads, and never in two reads in a row.
- The end:
  - Parked 5, 3, 2 at 07:52:30 to 07:52:37, then `hw.availcpu` 1; the storm stopped.
  - Health PASS at 07:54:00: SSH, WindowServer, Finder, Dock and loginwindow; crash logs 17 (as before); no panic log; Ethernet 8 MiB round trip; audio.
  - The desk was released at 07:54:11. `hw26` was still up on one processor with parts 15; no shutdown.

**Against the criteria written at 23:41, before the run** (entry "the owner's next decision"):
- No hang, so "the hang needs PIR 1" is not refuted.
- The total without PIR 1 under the quick load is T12's 163.2 min plus 480 min = 643.2 min clean.
  - The base: the five with PIR 1, A off, hung after 4.6 and 33.7 min.
  - Against that base, if nothing changed, this has a chance of (1 + 643.2/38.3)^-2 = 0.32 %.
- The caveat stands as written: four processors against five. Fewer processors may lower the rate by themselves.
  - The marks alone already kept the three with PIR 1 (0, 1, 2) clean for 140 min on `hw23`. So the count matters too.
  - A clean night says "PIR 0, 2, 3, 5 with the marks runs". It does not yet say "PIR 1 is the cause".
- Both runs of this set had the marks. Four without PIR 1 have no run without the marks.

**What would separate the two:** PIR 0, 1, 2, 3 (four, with PIR 1), parts 15, the same load. It needs the owner's own words.
- A hang within 34 min (the slower of the five's two hangs): four with PIR 1 behave like five. Then the sibling, not the count, carries the difference.
- No hang for 345 min (1 % against the five's base): four with PIR 1 also run far longer than five. Then the count carries much of the difference.
- A hang between the two: one run decides nothing.

## 2026-12-11: D24a's photo: PIR 0 holds the lock at place 8, stage 3; why the hang watch made no record; word 1 (host lane, 23:44 to 23:45 by `date`; the lead's photo text; nothing on the Xbox)

The source is `session-baseline/2026-12-11-d24a-photo/photo-text.txt`: one photo, read by the lead. The fields are as decoded for D24n.

- **The holder:** "L 00366083/2f9b", "h 0p 8 3". This boot's logical 0 is 0x00366000, so the holder is PIR 0, at place 8, stage 3, the same as T11.
  - Logical 0, 1 and 2's decrementer counts (`d`) last changed at pass 0x2f9b, the same pass as the lock word, as in D24n and `hw21`.
  - The observer's n (0x30e4) is 329 passes later, about 59 s at 5.55 passes a second. Only one photo, so that it stood there is likely but not shown.
- **Why no record (r0, no stop screen):**
  - The hang watch's check runs from a processor's decrementer hook, once a period (about 1.34 s; `cpu_limit` 2 periods = 2.7 s). A record needs a check that finds a processor without a decrementer for 2 periods, so some processor must still take decrementers to run it.
  - The last check, 1774, saw all five ticking ("t 301 234 267 277 - 269") and the lock word free ("L0/0"). No later check ran. So within about one period of check 1774, the lock was taken (pass 0x2f9b), logical 0, 1 and 2 took their last decrementer, and logical 5 stopped taking them too.
  - In D24n, logical 5 was idle: all eight samples at XenonSMPIdle + 0x19c, the instruction after the `mtmsr` that turns interrupts back on. So it went on ticking and checking for about 47 checks (about 60 s).
  - Here logical 5's latest sample in the live row is in user code ("5 . u 8ef4b4dc 8ef4b4bc"): busy with the load, not idle. Where it stopped is [unknown]; with no record there are no later samples. That it spins with interrupts off at a TLB-lock place or another lock is a guess, not shown.
- **Word 1 = 0x01bebf02:** this is `_vm_page_queue_lock` (0x003e1200; `kXenonObsWordNames[0]`). It changed at pass 0x2f9c, one pass after the lock word.
  - As read for T11's photo, `lck_mtx_lock` stores SPRG1, the current thread, into the word. So the mutex's owner is thread 0x01bebf00.
  - The low bits 0x2 (bit 30) are set: one of the two bits the unlock path tests. Its name, by xnu's public `hw_lock.s` from memory, is the wait flag (a thread waits for the mutex) [not checked against this kernel].
  - Whose thread 0x01bebf00 is, is [unknown]: no processor's current thread is on the screen.
  - For comparison: T11 had 0x00f88340 (owner, no flag bits) since the stop pass; D24n had 0.
- **For the decision** (entry "the owner's next decision"): a core 0 thread holds the lock at place 8, stage 3 again, so by the rule written before the photo the order stands.

## 2026-12-11: the owner's next decision: switch B with the five, or PIR 0, 2, 3, 5 without PIR 1 (criteria written 23:41, before any run; host lane; nothing built or dry-run)

**The model and the base.**
- The model: the times to the hang scatter like waiting times at a fixed rate. Without A, the five (PIR 0, 1, 2, 3, 5, marks on, quick load) hung after 4.6 and 33.7 min, a mean of 19.15 min from two runs.
- The test: a run with no hang for t minutes, tested against that base, has a chance of (1 + t/38.3)^-2 if nothing changed (the F(2,4) form above).
- The thresholds:

  | Clean for | Chance if nothing changed |
  |---|---|
  | 133 min | 5 % |
  | 345 min | 1 % |
  | 420 min | 0.7 % |
  | 480 min | 0.55 % |

**Option 1: switch B with the five** (parts 47: the marks + B, A off; up to 420 min).
- A hang within about 20 min: B shows nothing.
- No hang for 133 min: B delays the hang (5 %). For 345 min: at 1 %.
- A clean 420 min (0.7 %) would only match what A gave (279.4 min, then a hang). It would not show B better than A, nor B a fix. That needs a second run.

**Option 2: PIR 0, 2, 3, 5 without PIR 1** (parts 15 as T12 and leg 1; up to 480 min; the observer's O3 fails as in T12, which stops nothing).
- A hang at any time refutes "the hang needs PIR 1".
- A clean 480 min, together with T12's 163 min of the same set under the same load, is 643 min clean without PIR 1, against a mean of 19.15 with it: a chance of 0.32 % (163 alone: 3.6 %).
- The caveat: four processors against five. Fewer processors may lower the rate by themselves, so a clean night says "this set runs", not yet "PIR 1 is the cause". A run of 0, 1, 2, 3 (four, with PIR 1) would separate the two later.

**Which first: Option 2.**
- It is the strongest lead in the records: every hang so far had PIR 0 and 1 together, and no run without PIR 1 has hung (223 min under the quick load, 600 min without it).
- A clean night gives a usable four-processor configuration (function first) whatever the mechanism.
- B rests only on Linux's order of instructions and would need a repeat even if clean.

**What would change the order:** the morning's photo of D24a.
- If the lock word is free after the stop, or the holder is not a core 0 thread, the lead "core 0's pair" weakens. B then stays the mechanism test, and Option 2 is still the practical one.
- If the holder is again a core 0 thread at place 8, stage 3, the order stands.

## 2026-12-11: the two-step test on `hw26`, leg 1 (D24a, parts 15: A off): PIR 0, 1, 2, 3, 5 hung after 33.7 minutes; no leg 2

- **The owner's words:** "Yes, run the two-step test tonight" (noted at the desk 22:53), to the lead's question "May I run that two-step test on `hw26` tonight, with processors 0, 1, 2, 3 and 5 as described, including the one shutdown in between?"
- **The boot:** `hw26`, booted 22:58:15 by the owner's eject (the lead's stick work and health PASS at 23:00).
- **The start:** `d24run.sh` (`234978d5…`) with PARTS1=15 MIN1=60 PARTS2=47 MIN2=420, as dry-run at 22:54. Claimed 23:00, announced 23:00:35, started after 5 s.
- **Checks before the start:**
  - O6: PASS for value 15, all 25 words, at 23:01:04.
  - kextstat 49 lines (XenonPlatform at 0x18075000); PerProcTable read.
  - O4, O1, O2: PASS at 23:01:37.
  - "5 RUNNING" at 23:04:15; O3 PASS.
- **The hang:** STOP at 23:38:26: no heartbeat for 30 s and no ping in the last 10 s.
  - Last heartbeat received 23:37:56 (av=5).
  - Last ping reply 23:37:58.
  - Last burst B997 "fork 6" (Xbox clock 23:37:52); the last finished was B996; 996 bursts.
  - 33.7 min from "5 RUNNING" to the last ping.
  - Before the hang: longest ping gap 0.2 s, 0 stalls; the lock word was non-zero in 6 of 4293 KW reads, longest run 1.
  - The result line: "RESULT D24a HANG … exit 3". The runner printed "no leg B" at 23:38:36.
  - Nothing done to the Xbox; the screen stands for the morning's photo. The desk stays with platform until the photo's text and the owner's switch-off.
- **Against the criteria** (entry "D24n's records", (c)): leg 1 hung within 60 min, a second sample of the hang without A.
  - Without A, the same five on `hw26`/`hw23` with the marks hung after 4.6 min (T11) and 33.7 min. That is about 19 min on average, two samples.
  - With A on, D24n hung after 279.4 min. The lead's test is the right one here: if the times scatter like waiting times at a fixed rate, 279.4 against the mean of 19.15 from two runs is F(2,4) = 14.6, with P(F > 14.6) = (1 + 14.6/2)^-2 = 0.0145. So if A did nothing, a time this long would have a chance of about 1.5 %. (My first figure, e^-14.6, treated the mean of two as exact; the 0.075 at the mean's 95 % bound was not a test.)
  - So A probably delays the hang (three runs) and does not remove it.
  - B (parts 47) was not run.

## 2026-12-11: D24n's photo decoded: PIR 1 holds the lock at place 8, stage 3; logical 5 signalled 0, 1, 2 and went on idle about 60 s (host lane, 22:51 to 22:55; the lead's photo text)

The source is `session-baseline/2026-12-11-d24n-photo/photo-text.txt`: the lead's text of the owner's three photos (22:50). The fields are decoded from `XenonPlatform/src/PE/HangWatch/` (d24).

- **The lock word:** 0x01571083, the same four times on the screen. It is logical 1's per_proc (this boot's `ppt.txt`) plus place 8 and stage 3. The observer's "h 1p 8 3" says PIR 1, matched by the per_proc's physical address. So the holder is PIR 1, the second thread of core 0, at T11's place and stage. It was held 3 checks at record 1 (check 12715) and 47 checks at the status line's last check (12759).
- **The observer's rows:**
  - Logical 0, 1 and 2's decrementer counts (`d`) last changed at pass 0x6c36, the same pass as the lock word. So all three stopped within one pass (about 1/5.7 s).
  - The SIGP word (per_proc +0x80; `xenon_hw.h`: "busy, pass, function, sender") of all three became c0000405 at pass 0x6c4f, about 4.4 s later, and stayed. Read in that order: busy and pass set, function 4, sender 5. Logical 5 signalled 0, 1 and 2, and none took it. Function 4's name is not in our sources.
  - The observer itself stood at pass 0x16dab, 373 passes (about 65 s) after 0x6c36, in phase 'w' (the stop check and the wait).
- **The status line:** "alive c12759 r4 | t 0 0 0 0 - 155 | L1571083/47 | P0 D- | e 0/2c 0/78 0/78 0/78 - 0/78 | i o o o o - o".
  - `t`: decrementers per period. At the last check only logical 5 took any (155).
  - `P0 D-`: no panicstr; debugger_cpu -1.
  - `e`: external interrupts in the last period and the last vector. 0x78 is the IPI vector (`XenonInterruptController.cpp`); 0x2c is not named in our sources. On logical 1, 2, 3 and 5, ext equals ipi in the records, so all their externals were IPIs. Logical 0 had ext 3141079 against ipi 134799.
  - `i`: every processor was outside XenonSMPIdle's spin; '-' means the hook never ran there.
  - With checks about 1.34 s apart (`cpu_limit` 2 periods = 2.7 s), 47 checks are about 63 s.
- **Logical 5:** all eight samples are k18093070. That is XenonSMPIdle + 0x19c, from the load bias 0x18076000 given by the hook's 0x1807b334 and `_xenon_hw_hook` at 0x5334. It is the instruction after the `mtmsr` that turns interrupts back on at the idle's exit. So logical 5 was idle, taking its decrementers. It went on about 60 s after the take, and then the checks (from its hook) and the observer stood: hw21's "60 s later" again.
- **Against (c) of the entry below:** another holder, so the plan stands, with this noted. Also weighed, on the lead's question:
  - Every hang so far had PIR 0 and PIR 1 together.
  - No run without PIR 1 has hung: 0, 2, 4 for 480 + 20 min; 0, 2 for 120 min; T12 for 203 min. Under the quick load that is 223 min clean, against a mean of about 8 min to the hang for sets with both.
  - All named holders (T8b, T11, D24n) were core 0's threads, and core 0 takes the device interrupts.
  - So a long run of PIR 0, 2, 3, 5 (no PIR 1) is the most practical next question after the two-step test.
- **The two-step test** (the owner's "Yes, run the two-step test tonight" of 22:53, from the desk's log): `d24run.sh` (`234978d5…`) with PARTS1=15 MIN1=60 PARTS2=47 MIN2=420, dry-run at 22:53.
  - Leg A: "RESULT D24a END".
  - Leg B in the chain: "NOT STARTED" on O1 "pirs=012", the stub's known artifact (it does not park).
  - Leg B alone, parked: "RESULT D24b END" with O6 PASS for 47 and `+420`.
- **The desk** was released at 22:54:56. The Xbox was on a fresh boot from 22:50:58 on one processor. By its XenonPlatform size (0x13000, no Hang watch line), that is `rfsen`.

## 2026-12-11: D24n's records before the stop, what it does to the earlier clean runs, and the next run on `hw26` (host lane, after 22:38; the lead's questions; nothing on the Xbox)

**(a) What the records show before the stop.** The source is `D24n/OUT` (`rec-live.txt`, `kw.log`), compared with T11 (`T11/OUT`, 4.7 min, A off) and T12 (`T12a`, `T12b`). The analysis script is in the scratchpad, `recan.py`.

- **What the columns mean,** per `tools/host/smp6r/smp6r-rec.pl`'s header:
  - One line a second, fsynced.
  - `cN=a/b`: for logical processor N, the words at per_proc + 0x814 and + 0x824. The header names them the external-interrupt count and the decrementer count. Per_proc of N is read from the PerProcTable at 0x365000.
  - `ss`: the number of ScreenSaverEngine processes.
  - `kw`: the word at 0x5180, the TLB-invalidate lock, read last in the line.
  - `kw.log` is a second reader (`kwread.pl`), every 0.5 s.
  - The meaning of the two counters beyond the header's names is not checked here.
- **Rates per second, in 30-minute windows** (logical 0, 1, 2, 3, 5; logical 4 is the observer's and reads 0/0 in all runs):

  | Run | Window | External interrupts/s (0; 1, 2, 3, 5) | Decrementer/s (0; 1, 2, 3, 5) |
  |---|---|---|---|
  | D24n | 17:55–18:25 | 165; 7.0–7.3 | 200; 193–195 |
  | D24n | then each half hour | 170, 172, 175, 182, 187, 189, 194, 196; about 8 | 210–215; about 203 |
  | D24n | the last minute, 22:33:13–22:34:13 | 204; 8.0–8.7 | 219; 200–208 |
  | T11 | 4.7 min | 156; 6 | 193; 184–187 |
  | T12b (four, no PIR 1) | 163 min | 171–175, flat; 11 | 232–236; 213–217 |

  - **One trend:** logical 0's external-interrupt rate rose steadily in D24n, by 23 % over 279 min (165 to 203). It stayed flat in T12b. What these interrupts are is not known here. The load's own rate did not fall: about 1770 bursts in every full hour.
  - **The other rates** were flat to the end.
  - **The last three recorder lines** (Xbox clock 22:34:11 to 22:34:13) still show every one of the five processors' counters advancing each second. Up to the recorder's last line, all five took decrementers. Nothing in the records announces the stop.
- **The lock word.**
  - In `rec-live`, 21 of 16853 reads were not 0.
  - In `kw.log`, 36 of 33648 were not 0. The longest run of non-zero reads was 1, so no hold was seen across two reads 0.5 s apart.
  - The holders seen were all five logical processors: 0x00366000 is logical 0, and 0x01571000, 0x0156f000, 0x016d0000 and 0x016f6000 are logical 1, 2, 3 and 5 by this boot's `ppt.txt`.
  - Only places 3 and 8 appeared, never 4 or 6, at stages 1, 2 and 3.
  - T12b looked the same: 36 of 19757 not 0, places 3 and 8 only, longest run 1. T11 had 0 of 819.
  - The last `kw.log` read before the stop was 0 (Xbox clock 22:34:13.937). The stream ends with the hang, so it cannot show the word after the stop: that is the observer's, in the photo.
- **The screen saver:** `ss` ≥ 1 from 18:10:27 (Xbox clock) to the end, never stopped. T12b had it the whole run without a hang; T11 had none in its 4.7 min. So it does not separate the runs.

**(b) What D24n does to the earlier clean runs.** I would correct "they prove nothing" to "they prove less than we read into them".
- **What they still show:** under the quick load without marks, PIR 0, 1, 2 hung after 5.5, 7.1, 2.0, 13.6, 14.7 and 5.2 min. If the hang were memoryless at that rate (mean about 8 min), 20 + 120 min clean with the marks on `hw23` would have a chance of about e^-17. So the clean runs still show the hang became much rarer with the marks.
- **What they do not show:** that the hang is gone. D24n, a hang after 279.4 min, shows that a long clean run is compatible with a hang that is still there. That is with five processors and A on, a different set and build.
- **T12's 163 min with PIR 0, 2, 3, 5** has no run of that set without the marks to compare with. It says only that this set's mean time to a hang, under a memoryless model, is probably above about 54 min (163/3, the usual 95 % bound for no event).
- **Nothing is proven between sets either:** with one run each, the times 4.6 min (T11, A off) and 279.4 min (D24n, A on) do not show that A lowers the rate. T11 may have been a quick draw.

**(c) The next run on `hw26` as built.** A proposal for the lead; it needs the owner's own words.

- **Recommendation:** one boot, two legs, `d24run.sh` as it is, with other values. No new build and no new script.
  ```
  PARTS1=15 MIN1=60 PARTS2=47 MIN2=420 OWNER_WORDS=... ./d24run.sh
  ```
  - Leg 1 is the control: parts 15 (A off, B off, T11's words) on the same five for up to 60 min.
  - Leg 2 runs only if leg 1 had no hang. It sets parts 47 (the marks + B, A off) on one processor after the park, on the same boot, for up to 420 min.
  - **Why the control first:** D24n's 279 min can only be read against a rate without A, and the one sample of that (T11, 4.6 min) was on another build (`hw23`). Leg 1 costs at most 60 min.
  - **Why B without A in leg 2:** this keeps one switch per comparison: leg 2 against leg 1 on the same boot, and against T11.
- **Criteria, written now:**
  - Leg 1: if the rate without A is T11's (mean 4.6 to 8 min), a clean 60 min has a chance of e^-7.5 to e^-13.
    - A hang within 60 min would be a second sample of the fast hang without A. Against it, D24n's 279.4 min with A on would be unlikely at the same rate (e^-35 at a mean of 8 min), which would support "A lowers the rate". A is not a fix.
    - A clean 60 min says T11 was a quick draw, so A's effect is not shown.
  - Leg 2: a hang means B is not a fix. A clean 420 min with B is read together with leg 1. After a clean leg 1 it does not separate B from a low rate without A. That limit is accepted to save a sitting.
- **What in the photo would change this:**
  - **Same signature as T11** (the word names logical 0 at place 8, stage 3, and stays): A did not touch the stuck step. The holder waits in `ptesync` after `tlbsync`, and the plan stands. B, `ptesync` before the `tlbie`, as in Linux, is the switch aimed at that step.
  - **Another holder, or place 3, 4 or 6:** the hang is not tied to logical 0 or place 8. The plan stands, since B covers all four places, but the entry must say so.
  - **The word 0 (free) after the stop:** the hang is not inside this lock, so neither A nor B is aimed at it. No run of 47 or 63. Instead, a look at where each processor stands, which may need a build: the observer reading each processor's PC, or a wait in one of the 39 `li rX,0x5300` loops A does not reach.
  - **A processor shown waiting in one of those 39 loops:** extend A to that loop (a build) before any B run.
- **Each leg as in D24n:**
  - O6 must pass for the leg's value, or nothing starts.
  - A STOP: nothing is done.
  - A clean end: park, health, release.

## 2026-12-11: D24n on `hw26`: PIR 0, 1, 2, 3, 5 with A on (parts 31) hung after 279.9 minutes under the quick load

- **The owner's words**, as the desk's log has them:
  - 17:41: "You can immediately start it, but don't you need a restart?", to the lead's question "May I run the night test on `hw26` after tonight's other tests: processors 0, 1, 2, 3 and 5 with the new switch on, for up to 8 hours?"
  - 17:42: "We can do that", to the shutdown and the eject start.
- **The boot:** `hw26`, booted 17:49:56 by the owner's eject. Cache boot (`vm_page_bootstrap` 64654), no panic.log. Health PASS at 17:51:05 (the lead's).
- **The runner:** `night24.sh` (`0052c186…`) through `next10.sh` (`9f32f209…`). Desk claimed 17:51.
- **Checks before the start:**
  - O6: PASS for value 31, all 25 words, at 17:52:22.
  - PerProcTable read; kextstat 49 lines (XenonPlatform at 0x18075000).
  - O4, O1, O2: PASS at 17:52:54.
  - PIR 1, 2, 3, 5 started 17:55:23 to 17:55:31 (availcpu 2 to 5). "5 RUNNING" at 17:55:33. O3: PASS (pirs 0 1 2).
- **Before the hang:**
  - Bursts per hour by the Xbox's clock: about 1770 (18:00 1770, 19:00 1771, 20:00 1769, 21:00 1767).
  - The longest ping gap was 0.2 s. There were 0 stalls.
  - The longest heartbeat gap before the stop was 3 s (hb.log).
- **The hang:** STOP at 22:35:25 by this machine's clock: no heartbeat for 30 s and no ping answered in the last 10 s.
  - Last heartbeat received 22:34:55 (av=5).
  - Last ping reply 22:34:56.
  - Last burst B8221 "fork 6" (22:34:13 by the Xbox's clock, which runs about 43 s behind); the last finished was B8220; 8219 counted.
  - ssh timed out at 22:35:10.
  - The result line: "RESULT D24n HANG … exit 3". Nothing done to the Xbox.
- **Against the criteria (d24 entry, leg A stretched to 480 min):** FAIL, a hang. With A on, T11's set ran 279.9 min, against 4.6 min for T11 with A off. That is one run each. A did not prevent the hang. Whether it made the hang rarer is not shown by one run: the times of the hangs with three spread from 2.0 to 65 min, and T12 with A off ran PIR 0, 2, 3, 5 (four, without PIR 1) 163.2 min clean after 40 min of three. Which processor holds the lock word at the stop, and at which place and stage, is in the observer's view and the photo; not read yet.

## 2026-12-11: T12 leg 2 on `hw23`: PIR 0, 2, 3, 5 ran 163.2 minutes under the quick load without a hang, ended on the owner's words; the night runner for d24

- **Ended early on the owner's words.** The lead passed on the owner's words at about 17:41 by this machine's clock (the lead timed them 17:44): "You can immediately start it, but don't you need a restart?" They answered the question about the night test on `hw26`. The lead's order was to end T12 leg 2 now, with no health run, and release at once.
  - `.endnow` was touched at 17:41:52.
  - The run parked PIR 5, 3 and 2 by 17:42:08 (availcpu 1) and stopped the storm.
  - The desk was released at 17:42:37.
  - The Xbox stayed up on `hw23` (boot 14:07:25), on one processor.
- **Numbers** (`T12b/OUT`), four processors from 14:58:40 to 17:41:52 (163.2 min):
  - 4811 bursts. The full hours had 1773 (15:00) and 1775 (16:00).
  - 4851 heartbeats; the longest heartbeat gap was 3 s.
  - 48081 ping replies; the longest reply gap was 0.2 s.
  - 0 stalls.
  - The screen saver ran the whole time and was not stopped.
  - O1, O2 and O4 passed. O3 failed as expected (the observer's slots 0 2 3 against PIR 0 2 3 5), which stops nothing.
  - Result line: "RESULT T12b ended by the owner's words … no hang, 163.2 min … 4811 bursts".
- **What it shows:** with the d22/d23 marks (parts 15), PIR 0, 2, 3, 5 ran 40 min (leg 1, three) plus 163.2 min (four) on one boot without the hang. That is four processors with a core pair (2, 3) but without PIR 0's sibling. T11's set (PIR 0, 1, 2, 3, 5) hung after 4.6 min with the same marks. This is one run, not a proof.
- **The night runner** `night24.sh` (session-baseline, `0052c186…`) is `d24run.sh`'s leg A only:
  - D24n, PIR 0, 1, 2, 3, 5 under `storm-after5.sh`.
  - Parts 31 (A on).
  - Up to 480 min.
  - The observer armed fresh.
  - No leg B: the owner's words cover "with the new switch on" only.
  - It calls `next10.sh` (`9f32f209…`) unchanged: O6, this boot's PerProcTable, kextstat, then O4, O1, O2, O3.
  - The dry run on the stubs at 17:43 passed, and r3-start received `+480`. On a boot that is not `hw26` it stops at the boot-line check with nothing started.
- **Criteria** (d24 entry's leg A, stretched to 480 min):
  - A STOP is a hang: nothing is done, the screen stays for the photo.
  - No STOP in 480 min, with O6 passing for value 31, is a clean night. At T11's rate (a hang in 4.6 min; mean of the quick-load hangs with three about 8 min) it would be strong evidence that A matters. One run is not a proof.

## 2026-12-11: T12 leg 1 on `hw23`: PIR 0, 2, 3 ran 40 minutes under the quick load without a hang; leg 2 (PIR 0, 2, 3, 5) running since 14:58:40

The boot: `hw23`, eject start 14:07:25, HEALTH PASS 14:08:44 (the lead's release). The owner's words: 13:57 (entry "T12 on `hw23`, criteria").

**Leg 1 (T12a)** [measured]:
- 3 RUNNING at 14:12:46; the main watch ran to 14:52:46: **no hang in 40 min**, 1,179 bursts of `fork-storm.sh`.
- Heartbeat lines: 2,399 for 2,399 s (100.0 %), no gap over 2 s.
- The start checks O4, O1, O2 PASS (O2 ratio 0.994). O3 FAIL at start and end ("pirs 0 - 2"): the runner's expectation of slots 0 2 3 was wrong, the observer's slots are logical 0, 1, 2 (reported at the start). The run was not stopped by it.
- PIR 3 and 2 parked at 14:52:53 and 14:52:57, `hw.availcpu` 1; `RESULT T12a END` at 14:53:18.
- By the criteria: PIR 0 with its sibling parked and core 1's pair running gave no hang in 40 min. With the marks, three had already run 140 min clean (T9, T10), so this alone does not separate "core 0's pair is needed" from "the marks hold three".

**Leg 2 (T12b)** [measured, so far]:
- On the same boot, one processor: KEXTSTAT (XenonPlatform at 0x1806f000), the PerProcTable, O4, O1, O2 PASS (ratio 0.970).
- PIR 2, 3, 5 started at 14:58:32, 14:58:35, 14:58:38 (`hw.availcpu` 2, 3, 4): the restart after a park works on this boot.
- 4 RUNNING at 14:58:40; the watch ends at 20:58:22 at the latest. The PerProcTable at 4 RUNNING is the one before the start.

## 2026-12-11: d24, parts A (the waiters at low priority) and B (`ptesync` after the take) (`hw26`; host lane, 14:25 to 14:38 by `date`; built, not run); the run's criteria, written before any run

The order: the lead's after the Linux page ("build d24 now, host lane only"), under the owner's 13:53 words "Perhaps Platform can prepare the next multicore test." Running it needs the owner's own words for its processors.

**What it does** (`platform/hw1-hangwatch` `68edb45`, XenonPlatform 0.0.5d24; main `9cdabb8` merged first, `fbdb9e9`):
- `XenonHangWatchLockMarksParts` now 0 to 63, default 15: the marks exactly as d22/d23 (`hw23`, T11), A and B off.
- **A (16):** the five wait loops jump at their first word to a stub `or 1,1,1; li rK,0x5300; stwcx.; lwz; test.; bne -8; or 2,2,2; b retry`. A waiter spins at low thread priority while the word is held and is back at medium before every retry, as Linux's `HMT_low` / `HMT_medium` around its spin.
- **B (32):** the word after each take's `bne` jumps to `isync; ptesync; <that word>; b <next>`, Linux's barrier between the lock and the `tlbie`. At place 4 this site is the `tlbie` loop's head, so the barrier runs before every `tlbie` of a block (Linux: once before the loop).
- Stubs in the free `__TEXT`: A at 0x360500 to 0x3605A0, B at 0x3605C0 to 0x360600; d22's stay at 0x360380 to 0x360480. At 15 they are written and unreached.
- Boot checks before any word: the six words of each wait loop and the word at each B site exactly Tiger 10.4.11's, V=R, the free bytes zero.
- The runtime switch is d23's (`xhwbeat-d23 parts VALUE`, refused while a second processor runs Tiger). `XenonHangWatchLockMarksState` now has 25 words: per place li, tlbsync, the two stores, the wait loop's first word, the B site; then `G` and the group lock's. Boot line `Hang watch d24 (`.

**The handbook check for A** [read: CBE Programming Handbook 1.1, 10.6.2, Tables 10-6 and 10-7; measured: MSR]:
- `or 1,1,1` sets low priority, `or 2,2,2` medium, `or 3,3,3` high. In hypervisor state every change is allowed. In supervisor state some depend on TSCR, and a disallowed change is ignored without an exception.
- Tiger runs with MSR[HV] = 1 (`0x1000000000009030` on PIR 0, measured 2026-11-24), so both changes take effect. Real mode (IR = DR = 0) does not change the privilege state.
- **Every path out of the stub passes `or 2,2,2`:** the only branch leaving it is the last word, after `or 2,2,2`; the `bne` goes back inside [measured: `lmab-check.py` on the G5's `otool` of the stub words].
- **Not covered by this check** [unknown]: whether the chip changes the thread's priority on an interrupt. An interrupt taken inside the stub runs its handler at the priority the stub set (slower, not wrong) and returns into the loop, which still leaves through `or 2,2,2`. At the four places Tiger has external interrupts off around the take [read]; for the group lock's callers this was not checked.

**What A reaches, and what it cannot** (the test's limit) [read: `otool` and `nm` of `mach_kernel` `def99c6e`]:
- Tiger has 44 spin idioms `li rX,0x5300` (Tiger's 970 spin hint). A changes 5:
  - the TLB-lock waits of places 3, 4, 6, 8 (0x9da24, 0x9dd0c, 0xa0400, 0xa2de4);
  - the PTE group lock's wait at 0xa2e20 (the routine at 0xa2e00 that places 7 and 8 call).
- Not reached: `hw_lock_lock` / `hw_lock_to` (`hwllck`, `hwltlck`), `lck_mtx_lock` and its unlock waits (`mlck*`, `mltlck*`, `mulck*`), the simple and spin locks (`slck`, `stlck`), the rw locks (`rwl*`, `rwtl*`, `rwld`), the funnel (`entfsect`, `retfsect`), `hw_lock_mbits`, `hw_dequeue_atomic`, `hwcsatomic`, five more waits in and after `hw_protect_gv` (0xa29cc, 0xa2b00, 0xa2f04, 0xa2f60, 0xa2fc0), one in `handlePF` (0xa0494), `hw_rem_map`'s none, and the waits in `save_recover`, `hw_test_rc`, `invalidateSegs`, `switchSegs`, `fpu_*`, `vec_*`. The function names are the nearest `nm` symbol before each address.
- So a clean run with A says: the TLB and group lock waiters at medium priority are needed for the hang. A hang with A says only that these five are not enough; the other 39 still spin at medium.

**Checks** [measured]:
- Host test PASS, 0 failures: values 0 15 16 31 32 47 48 63; addresses, Tiger's words and the targets in the test read from `otool`, not from the code under test.
- `lmab-check.py` PASS, 0 failures, against the G5's `otool -tv`/`-t` of `mach_kernel.tiger` and of the 56 stub words: each wait loop has Tiger's shape, its retry is a `lwarx`, and its first word is entered only from its take's `bne`; the B sites follow the take's `stwcx.`/`bne` and are no branch (place 4's is also the `tlbie` loop's target from 0x9dc48); value 0 leaves Tiger's words; 48 branches to the stubs.
- Two clean G5 builds (`d24a`, `d24b`): 0 warnings, identical `8729cba5…`. 502 imports, the list identical to `hw23`'s; no 64-bit division. `xenon_hw_obs.o` byte-identical to d23's.
- **`XH26.MKE` `08f47253db540641b4aa049642e0cf54`**, 510,464 bytes, inside the window of earlier boots (479,840 to 556,288). From `XRSN.MKE` `92025222…` by `repack_kext.py`; the other 7 kexts byte-identical.
- `Info.plist.hw26` `8c471c17…`: byte-identical to `hw25`'s (Parts 15; the observer on PIR 4). Archive: G5 `osx360-build/platform/hw26-mkext/` with `MD5SUMS` (14:33:22). `xhwbeat-d23` `7c9e36d5…` unchanged (d24 changed only its comment).
- The ELF and Tiger's checks are the lead's at a free desk.

**The runner** (session-baseline): `d24run.sh`, two legs on one boot, each `next10.sh` (`next7f.sh`, T12's, plus d23's O6 for 25 words, `lmw-d24.txt` from the host test).
- **Leg A (D24a):** parts 31 set on one processor and its 25 words checked (O6), then O4, O1, O2; PIR 1, 2, 3, 5 started one at a time (T11's set); O3 on slots 0 1 2; the storm from five up; 60 min or a STOP.
- **Leg B (D24b),** only after `RESULT D24a END`: parked to one by leg A's end, parts 15 (A off: T11's words exactly), O6, the same set started again, the observer not re-armed; 60 min or a STOP.
- Dry runs 14:34 to 14:36: leg A PASS; leg B PASS with the slots parked; the chain from leg A's END to leg B; O6 FAIL and nothing started for a wrong value, a wrong word, a refused set and a wrong `xhwbeat` MD5. (In the chained dry run leg B's O1 failed from the stub's carried-over counter, as in T12's dry run; T12's leg 2 shows the real case at about 14:53.)

**Criteria** (for D24, written 14:38 by `date`, before any run):
- **HANG** = the runner's STOP: no heartbeat for 30 s and no ping in the last 10 s. After a hang nothing is done; the screen stands for the owner's photo, and L is read as for T11.
- **Starts:** O6, O4, O1, O2 PASS, each start checked by `hw.availcpu`, O3 PASS; any FAIL: nothing started.
- **The base:** the same set with the marks hung once, after 4.6 min (T11). Three without the marks hung after a mean of 8.0 min (six runs). One run of five is a weak rate; the numbers below use the three-processor mean as the slower case.
- **Leg A, A on:**
  - **Hang:** these five waiters at low priority do not prevent the hang. L names holder, place and stage as in T11.
  - **No hang in 60 min:** if A changed nothing, at a mean of 8.0 min a clean hour has a chance of e^-7.5, about 6 in 10,000 (at T11's 4.6 min, e^-13). Leg B follows.
- **Leg B, A off, the same boot:**
  - **Hang within 60 min after a clean leg A:** the control. A is then strongly indicated: one boot, one run each, nothing else changed but A's five words.
  - **No hang in 60 min:** neither leg hung. T11's rate is in doubt (two clean hours of five with the marks), and A is not shown. Next: a longer leg B, or B's boot.
- **B** stays for the next boot's question (parts 47: B on, A off; or 63).
- **At the end without a hang:** park, `xbox-health.sh --no-gpu-suite`, release with the Xbox up on one processor.
- **Reports to the lead:** "5 RUNNING" of each leg, leg A's end, each 30 min in one line, a STOP at once, the end.

## 2026-12-11: what Linux does at place 8 on this chip: the same four instructions, but a `ptesync` before the `tlbie` and its waiters spinning at low thread priority (host lane, 14:18 to 14:22 by `date`; while T12 runs; the lead's request after the owner's question of 14:18)

**Sources** (public text, read with `python3 -I` only; addresses in `session-baseline/2026-12-11-linux-tlbie-src/SOURCE.txt`):
- the Xbox 360 Linux patches (`Free60Project/linux-kernel-xbox360`: `patch-7.3-xenon0.30.diff`, `patch-3.10.7-xbox0.11.1.diff`, `xenon-7.3.defconfig`);
- Linux v6.17 (`hash_native.c`, `mmu.h`, `processor.h`, `simple_spinlock.h`, `vdso/processor.h`);
- the CBE handbook text;
- Tiger's kernel disassembly (scratchpad).

**(1) Does Linux on this chip issue the same sequence as Tiger's routine at 0xa2d40?**
- **The four instructions are the same and in the same order:** `tlbie; eieio; tlbsync; ptesync` under one global lock, with interrupts off [read: `hash_native.c` 215 to 236; callers use `local_irq_save`].
- The Xbox patches change nothing in it [read: no `tlbie`/`tlbsync`/`ptesync` line in either patch]. Xenon's MMU flags are `MMU_FTRS_DEFAULT_HPTE_ARCH_V2 | MMU_FTR_CI_LARGE_PAGE`, which include `MMU_FTR_TLBIEL` and not `MMU_FTR_LOCKLESS_TLBIE`, so the lock is taken [read]. The defconfig has `SMP=y`, `NR_CPUS=6` [read].
- How stable Linux is with six threads under a load like ours: [unknown].
- **The differences** [read]:
  - **a. A barrier between the lock and the `tlbie`.**
    - Linux: lock (acquire: `isync`), **`ptesync`**, then the `tlbie`.
    - Tiger: clears the PTE, does a `sync` (L = 0) **before** it takes the lock (0xa2d9c), takes it without `isync`, and goes straight to the `tlbie`.
  - **b. The waiters' thread priority.**
    - Linux spins on the tlbie lock at low thread priority (`arch_spin_lock`: `HMT_low` = `or 1,1,1` while the lock is held, `HMT_medium` = `or 2,2,2` after). It spins the same way on the PTE lock (`native_lock_hpte`: `spin_begin`/`spin_end`, the same two instructions on this architecture level).
    - **Tiger's waiters spin at unchanged priority:** the TLB-lock spin at 0xa2dec to 0xa2df8, the group-lock spin at 0xa2e28 to 0xa2e34, and the `hw_lock_to` and `lck_mtx_lock` spins have no priority instruction.
  - **c. Local invalidation.** Linux uses `tlbiel` (no broadcast, no global lock) when the caller says the mapping is used only by this processor. Tiger always broadcasts.
  - **d. Translation.** Linux runs this with translation on; Tiger runs it in real mode.
- Every other `tlbie` in Tiger is under the same lock, except the exported bare `_tlbie` (no caller in the kernel) [read]. XenonPlatform has none; its start code uses `tlbiel` once per thread start [read].

**(2) Is there a documented condition under which `ptesync` cannot complete?**
- **None found for the PPE** [read: the handbook searched for deadlock, livelock and hang].
- The nearest:
  - `ptesync`: "The IU holds at issue until all queues and pipelines have drained" (42765ff).
  - `sync` with L = 0 or 1 blocks both threads; for `ptesync` this is not said (18965).
  - The TLB has 1024 entries shared by both threads (4223).
  - Only one processor element per partition may have a `tlbie` out at a time (5254).
  - In the SPEs' memory unit (not on this chip), a pending TLBIE is not forced to complete under three livelock conditions, one of them PTE fetch, unless `SMM_HID[ATO_TLBIE_Comp]` is set (6206 to 6212). That is the only documented "TLBIE does not complete" case in the family.
- **[inferred], a candidate, not shown:**
  - The two threads share the issue unit.
  - If `ptesync` does not block the sibling (unlike `sync`), a sibling spinning at full priority keeps issuing loads, and "all queues drained" may not come.
  - That would need the holder's sibling to be running and spinning, which fits "every hang had core 0's pair". It does not by itself explain why 0 + 1 alone never hung, or the marks' effect on three.

**(3) Which change in our stubs follows**, each a candidate with its test:
- **A. Waiters at low priority, as Linux.**
  - In the spin loops of the eight take places, and of the group lock, `or 1,1,1` while waiting and `or 2,2,2` before the retry.
  - It is one or two stub words per loop, in d23's frame, behind a new parts bit.
  - Test: T11's set (PIR 0, 1, 2, 3, 5) under the storm for 60 min with the bit on. A clean run has a chance of e^-13 at T11's rate. A hang names the holder and stage as now.
- **B. Linux's barrier.** A `ptesync` (and an `isync`) after the take, before the `tlbie`. One more stub word, its own bit, the same test.
  - A and B are separate bits. So a pass of one can be checked with the other off on the same boot, by d23's runtime switch on one processor.
- **C. `tlbiel` for local pages:** not possible in this low routine. It has no information about which processors use a mapping [read: its inputs are the mapping and the page table]. Not proposed.
- **A first:** it is the one difference that bears on the two threads of a core, where every hang had a pair running. That is [inferred]; the test decides.
- A and B can be built as d24 on `hw25`'s frame. Both are stores of instructions into the free `__TEXT` bytes, like d22's stubs. No new imports.

## 2026-12-11: T12 on `hw23`, criteria (written 14:04 by `date`, before the run): leg 1 PIR 0, 2, 3 for 40 min; leg 2 PIR 0, 2, 3, 5 for up to 360 min

The owner's words, 13:57 through the lead: "Yes, run the test while I am away", to: "May I run that test while you are away: processors 0, 2 and 3 on `hw23` for 40 minutes, then, only if there was no hang, with processor 5 added for up to 6 hours?" (under the quick load; desk log 13:57). The lead chose this order in place of E1/E2 above.

**The runner** (session-baseline): `t12.sh` `077dd2c6`.
- **Leg 1 (T12a):** PIR 2 and 3 started after PIR 0, the observer armed fresh, 40 min.
- **Leg 2 (T12b):** only if leg 1 printed `RESULT T12a END`. PIR 2, 3 and 5 started again on the same boot, the observer not re-armed (slots 0 2 3 kept), up to 360 min.
- Each leg runs `next7f.sh` `0d70243d`, which is `next7e` with the storm script chosen by the count: `storm-after.sh` `b687eac8` for three, `storm-after4.sh` `9c386ace` for four, each checked by its MD5 on the Xbox.
- Before any processor starts, on one processor: `kextstat` with load addresses (`kextstat.txt`) and the `PerProcTable` (`ppt.txt`). The `PerProcTable` is read again at "N RUNNING" (`ppt-run.txt`).
- The start checks: O4, O1, O2, each start checked by `hw.availcpu`, and O3 on slots 0 2 3 in both legs.
- Dry runs at 14:03:
  - leg 1 PASS;
  - leg 2 PASS with slots 2 and 3 parked from leg 1;
  - the wrapper's chain from leg 1's END to leg 2.

**Criteria.**
- **HANG** = the runner's STOP: no heartbeat for 30 s and no ping in the last 10 s. After a hang nothing is done to the Xbox; the screen stands for the owner's photo.
- **Leg 1** (PIR 1 parked; core 0 runs PIR 0 alone, core 1 a pair):
  - **Hang, L names logical 0:** PIR 0 holds while its sibling is parked. "The holder's own sibling must run" is out, and "PIR 0 must hold" stands.
  - **Hang, L names logical 2 or 3:** "PIR 0 must hold" is out. The holder had its sibling running, so "a running sibling" stands.
  - **No hang in 40 min:**
    - PIR 0, 1, 2 without the marks hung after a mean of 8.0 min (six runs). By that rate, 40 min clean has a chance of e^-5, about 7 in 1,000.
    - But PIR 0, 1, 2 with the marks ran 140 min clean (T9, T10). So with the marks a clean leg 1 alone does not separate "core 0's pair is needed" from "the marks hold three".
    - Leg 2 then adds the count.
- **Leg 2** (four in Tiger, PIR 5 beside the observer on core 2):
  - **Hang, L names logical 0:** as above, with four.
  - **Hang, L names logical 2, 3 or 5:** "PIR 0 must hold" is out. Logical 5's sibling is the observer, so a sibling outside Tiger would count.
  - **No hang in 360 min:**
    - Five with core 0's pair hung in 4.6 min. At that rate 360 min clean has a chance below e^-78.
    - Then "core 0's pair is needed" is strongly favoured over "the count alone": four without the pair against five with it, one run each.
- A holder outside slots 0 to 2 shows `h ?` with its place and stage; `ppt-run.txt` names it by L's page.
- Reports to the lead: leg 1's "3 RUNNING", leg 1's end, leg 2's "4 RUNNING", each hour of leg 2 in one line, a STOP at once, the end.

## 2026-12-11: the next multicore test, E1 and E2: four processors with and without core 0's pair on `hw23` (designed and prepared on the host lane, 13:57 to 14:01 by `date`; not run; criteria written before any run)

The order: the owner's words of 13:53 through the lead, "Perhaps Platform can prepare the next multicore test". Preparing is covered; running needs the owner's own words for each run's processors.

**What it must decide.**
- T11's photo shows PIR 0 holding at `ptesync`. Two hangs named a holder, both PIR 0.
- Every hang so far ran core 0's pair (PIR 0 + 1) plus at least one other core. Without the pair (0, 2, 4) or with the pair alone, none hung.
- Open: **"PIR 0 must hold"** against **"the holder's own sibling must run"** against **"the count alone"** (five with the marks hung, three with the marks did not).

**The runs**, both on `hw23` as staged (d22 marks, the observer on PIR 4), under `fork-storm.sh`, 40 minutes each or a STOP:
- **E1: PIR 0, 2, 3, 5.** Core 0 runs PIR 0 alone (PIR 1 parked); core 1 runs a pair; core 2 runs PIR 5 beside the observer.
- **E2: PIR 0, 1, 2, 3.** Core 0's pair and core 1's pair; core 2 the observer only.
- Both have four processors in Tiger.
- If E1 ends without a hang, E2 follows on the same boot after the parks, with the observer armed fresh. A hang needs the owner's power cycle before the next run.

**Criteria** (written now, before any run):
- The start checks are next7d's:
  - O4 (8 of 8 patched, the marks 4 of 4);
  - O1 and O2 on one processor;
  - each start checked by `hw.availcpu` (2, 3, 4);
  - O3 at "4 RUNNING": slots 0 2 3 for E1, 0 1 2 for E2.
- **HANG** = the runner's STOP: no heartbeat for 30 s and no ping answered in the last 10 s.
- **E1 hangs, L names logical 0:** PIR 0 holds with its sibling parked. "The holder's own sibling must run" is out.
- **E1 hangs, L names logical 2 or 3:** "PIR 0 must hold" is out; the holder's sibling ran. Logical 5 counts the same, with the observer as the sibling.
  - A holder outside slots 0 to 2 shows `h ?`; this boot's `PerProcTable` (the runner's `ppt-run.txt`) names it.
- **E1 runs 40 min clean:**
  - At five's rate (one hang in 4.6 min) the chance of that is e^-8.7, about 2 in 10,000. At the mean of three without the marks (8.0 min) it is e^-5, about 7 in 1,000.
  - Then E2 decides:
    - **E2 hangs within 40 min:** with four, core 0's pair is needed.
    - **E2 also clean:** four with the marks stay under the hang; neither the pair nor PIR 0 is shown, and the count (five) is what differs.
- One run each: a 40-minute clean run is evidence against those rates, not proof.
- **The photo should show:**
  - row 0 (L, `h`, words 1 to 3);
  - the three slot rows (d, i, s, k and the samples);
  - the live row (PIR 3's and PIR 5's cells);
  - the status row.

**Prepared** [checked on the host]:
- `storm-after4.sh` `9c386ace…` (`storm-after5.sh` waiting for four, "FOUR UP").
- `next7e.sh` `2e058e2c…` (session-baseline): next7d with the storm from four, `MAINMIN` 40, and **`kextstat` recorded after O4** on one processor (`kextstat.txt`, XenonPlatform's line in the record).
  - That names samples outside the kernel, like PIR 1's 0x19216668 in T11, and fixes XenonPlatform's base.
- Dry runs at 13:59 to 14:00:
  - E1 PASS with slots 0 2 3;
  - E2 PASS with 0 1 2;
  - E1 against slots 0 1 2 gives O3 FAIL as it should;
  - a wrong `storm-after4.sh` MD5 gives "not started".
- No build: `XH23.MKE` is on the stick and passed Tiger's checks at its staging.

**Not chosen now** [inferred]:
- **The stage 4 after `ptesync`:**
  - Its likely result, L staying at stage 3, confirms what T11 already shows.
  - A store more per take may move the race, as the marks did for three.
  - After E1 and E2 if L is PIR 0 again.
- **The observer reading PIR 0 after the stop:** another thread's time base and PC are registers. Our sources have no way to read them from another core [unknown]. From memory, word 1's owner +0x200 would name whose thread holds `vm_page_queue_lock`; thread structures are not V=R, so the observer would need a page-table walk.
- **d23's split (`XH25.MKE`):** it still decides which of the marks' stores keeps three from hanging, which says what moves the race around `ptesync`. Since five hang with every part on, none of them is a fix. Five variants of at least 40 min on three take about four hours; after E1 and E2.
- **A control of three on a second boot:** it serves d23 only. If d23 runs, its first variant (B) on a fresh boot shows it too.

## 2026-12-11: T11's photo read: PIR 0 holds the TLB lock in place 8's `ptesync` step; place 8 is a shared 64-bit PTE-invalidate routine, not `hw_protect_gv` itself; the options (host lane, 13:49 to 13:56 by `date`; nothing on the Xbox; the desk released 13:48)

The photo's text comes from the lead (desk log 13:47; the photo is the owner's, kept on the PC; slot 2's `09fe` and `09f9` are the least certain digits). Pass 0x0a04 is the stop pass. The observer stood at 0x0b50, 332 passes later (about 56 s at 5.9 passes a second).

Marks: [read] = `nm`/`otool` of `mach_kernel.tiger` `def99c6e…` and of `hw23`'s XenonPlatform `f74d72c5…` on the G5 (the symbol lists stay in the scratchpad), or our source; [measured]; [inferred]; [unknown]. The handbook is the CBE Programming Handbook 1.1 text (`session-baseline/2026-12-11-cbe-handbook-text/`). It describes the Cell's PPE; that the Xbox's cores behave the same is [inferred].

**1. Row 0.**
- `L 00366083/0a04`: per_proc 0x00366000 = logical 0 = PIR 0 (`ppt-run.txt`), place 8, stage 3, since the stop pass. `h 0p 8 3` agrees.
- Word 1, `vm_page_queue_lock` (0x003e1200), reads 0x00f88340 since 0x0a04. It was 0 in every earlier photo (the lead).
  - `lck_mtx_lock` stores SPRG1 into the word (`mfspr r6,sprg1` … `stwcx. r6,0,r3` at 0xa43a0 to 0xa43cc) [read].
  - This kernel reads the per_proc from SPRG1's value + 0x200 (0x939ec) [read]. So SPRG1 holds the current thread, and **0x00f88340 is a thread: the mutex's owner**. Its low bits are 0, so no interlock or wait bit is set [read: the unlock path tests bits 30 and 31].
  - **Whose thread it is, is [unknown]:** no processor's current thread is on the screen.
- Word 2 (`vm_page_queue_free_lock`) 0 since 0x07c5; word 3 (`processor_list_lock`) 0 since 0x0001.

**2. The samples.**
- XenonPlatform's base on this boot is **0x18070000** [inferred; `kextstat` was not recorded].
  - It is the only page base from 0x18050000 to 0x1807f000 that puts all four XenonPlatform samples in code.
  - It puts PIR 0's and PIR 2's idle samples on `XenonSMPIdle` +0x19c, the offset found on `hw18` and in T8b.
  - `hw22`'s base was 0x1806b000.
- The rings, newest first, by slot:
  - **Slot 0 (PIR 0):** `lck_mtx_unlock` +0x2c; `XenonSMPIdle` +0x19c; `hw_add_map` +0x264; `XenonSMPIdle` +0x19c twice.
    - +0x2c is the `bne` after the `stwcx.` that writes 0, the release [read].
    - The live cell: PC 0xa4b4c (`lck_mtx_unlock` +0x2c), LR 0x62950 (`vm_fault` +0x380). So at its last decrementer PIR 0 was releasing a mutex inside `vm_fault`.
  - **Slot 1 (PIR 1):** 0x19216668; `refreshCopyRows` +0x3a4 (the screen copy, the same offset as T8b's PIR 2); `ml_set_interrupts_enabled` +0x70; `lck_mtx_lock` +0x168 (the `li r8,1` after the `mtmsr` in the spin path) [read]; `ml_set_interrupts_enabled` +0x70.
    - The live cell: PC 0x19216668, LR 0x1921ec8c. Both lie in neither the kernel nor XenonPlatform: **another kext, which one is [unknown]**.
  - **Slot 2 (PIR 2):** `ml_set_interrupts_enabled` +0x70; `MapUserMemoryWindow` +0x38; `hw_walk_phys` +0x238; `XenonSMPIdle` +0x19c twice.
    - The live cell: PC `xenonPageHasDcbz` +0x64, LR `XenonPE::wrapPmapEnter` +0x1ec (our `pmap_enter` wrapper).
  - **PIR 3 (live row only):** PC = LR = `vm_map_lookup_locked` +0x68.
  - **PIR 5 (live row only):** PC 0xa3d98 = `hw_lock_to` +0xb8, LR 0xa4538 = `lck_mtx_lock` +0x198.
    - `lck_mtx_lock`'s slow path calls the bit lock (0xa3cd0) on the mutex word's bit 31 (the interlock); +0xb8 is the instruction after the `mtmsr` that opens EE for a moment every 128 time-base ticks of the spin [read].
    - So PIR 5 was waiting for a mutex's interlock. Which mutex is [unknown].
  - The live row is older than the rings. PIR 0 draws it at its checks [read: T7's reading].

**3. The signals (`s` = the sender, `k` = the kind, per_proc +0x80 and +0x84).**
- **Slot 0: from cpu 2, kind 1, both in the stop pass. Slot 1: from cpu 5, kind 1, both in the stop pass.** Slot 2: from cpu 5 since 0x09fe, kind 0 since 0x09f9.
- All are handled: the handler masks +0x80 with 0x1fff00ff, which clears the busy bits and the function byte [read: 0x93a44 to 0x93a50]. So **PIR 0 took and handled a signal in the stop pass before it stood**.
- **Kind 1 is new: every earlier photo had kind 0 (AST) only.** The handler's kind table (0x93a84) sends kind 1 to a second table on per_proc +0x88, which is not on the screen [read]:
  - 0: a message path (0x93bc0);
  - 1: `cpu_timebase_signal_handler`;
  - 2: nothing beyond the count at +0x994;
  - 3: `ml_scom_write` or `ml_scom_read`;
  - 4: a hook at 0x3622ec;
  - 5: `ml_set_processor_speed_slave`.
- The kernel's six senders of kind 1 [read: every `bl cpu_signal` with `li r4,1`]:
  - `cpu_sync_timebase` (request 1);
  - **`pmap_unnest` (request 2)**: it walks the `PerProcTable`, sets halfword +0x1a0 to 1 in each per_proc whose +0x198 matches, and signals each one that is not itself;
  - `ml_set_processor_speed` (5);
  - `diagCall` (3);
  - a CHUD routine (4);
  - `cpu_broadcast` (its kind is passed in).
- Under the storm, with all processors started at 13:37, **`pmap_unnest` is the only one of these that fits** [inferred; the request word is not shown]. If so, two processors ran `pmap_unnest` in the stop pass: PIR 2 (signalling PIR 0) and PIR 5 (signalling PIR 1).

**4. Place 8, from the stage-3 store to the release** [read].
- **Correction: place 8 is not `hw_protect_gv` itself.**
  - It lies in an unnamed 64-bit subroutine at **0xa2d40**; `nm` names it after the symbol below, `hw_protect_gv`.
  - It is called from 11 places: `hw_rem_map`, `hw_walk_phys`, `hw_protect`, `hw_test_rc`, `hw_protect_gv` and six other `_gv` routines.
  - Place 7 is its 32-bit twin at 0xa2c40.
- So under the storm it is reached from `hw_protect` (protecting pages, as for copy-on-write), `hw_rem_map`, `hw_walk_phys` or `hw_test_rc` [inferred; the caller is not on the screen].
- What the subroutine does:
  1. Takes another lock first (`bl 0xa2e00`: a `lwarx`/`ori 1` lock on a word computed from SDR1, i.e. the page-table group's control word [inferred]).
  2. Clears the PTE's valid bit and does a `sync`.
  3. Takes the TLB lock, then runs `tlbie`, `eieio` and `tlbsync`.
  4. Runs `ptesync`, then releases the TLB lock.
- **With d22 (`hw23`), after the stage-3 store at 0x360460 comes exactly:**
  - `li r0,0` (0x360464);
  - `ptesync` (0x360468);
  - `b 0xa2dd4` (0x36046c);
  - the release, `stw r0,0x5180(0)` with r0 = 0, at 0xa2dd4.
  - Tiger's own `ptesync` at 0xa2dd0 is skipped.
- So PIR 0 stands **at the `ptesync`**. A `li` and a `b` cannot wait, and a stopped store at the release is the alternative: then 0x83 would be its last visible store.
  - The observer on PIR 4 (core 2) saw the stage-3 store, so that store did leave PIR 0's store queue.
- **What `ptesync` waits for, by the handbook:**
  - line 42765ff: "The IU holds at issue until all queues and pipelines have drained. After issue, the ptesync forces previous stores to finish into the cache or memory hierarchy; that is, out of the store queues. Still broadcasts sync transaction onto the EIB (but does not block)."
  - line 18965f: `sync` with L = 0 or 1 "blocks both threads"; `eieio` and `tlbsync` "do not cause threads to stall".
  - line 5253f: `tlbie` "is broadcast to all processor elements in the system"; only one processor element per partition may issue one at a time.
  - So on this kind of core, **the wait after a `tlbie` is not in `tlbsync` but in what follows it: the queues draining before `ptesync` issues** [inferred from the handbook].
  - Which queue does not drain, and whether the sibling thread's queues are part of "all queues" (the instruction unit is shared by both threads), the handbook does not say [unknown].

**5. Does "PIR 0, every time" fit one cause?**
- **The count:** I count two named holders, T8b on `hw22` (0x00366000, place and stage not named) and T11 on `hw23` (0x00366083). T6b and T7 read 1 (no holder named).
- **What one picture fits** [inferred]:
  - PIR 0, inside the 64-bit invalidate subroutine with EE off, holds the TLB lock (and the group lock taken before it). It waits after its `tlbie` for something that never finishes.
  - Every other processor stops at its next take of a lock that a stopped processor holds, also with EE off.
  - This fits T8b (holder PIR 0 from user mode, all stopped in one pass) and T11 (stage 3: past `tlbsync`, at `ptesync`).
- **What the data say about the processors needed** [measured, earlier entries]:
  - Hangs came only with core 0's pair (PIR 0 + 1) and at least one more core: PIR 0, 1, 2 eight times; five once.
  - PIR 0, 2, 4 never hung (480 min slow, 20 min storm). PIR 0 + 1 alone never hung (120 min slow, 20 min storm).
- **The limit:** two of two for PIR 0 is weak.
  - If the holder were either thread of core 0 at random, that happens 1 time in 4.
  - Even with every running processor equally likely (1 of 3, then 1 of 5), it happens 1 time in 15.
  - What only PIR 0 does: the watch's checks and its rows, and possibly the external interrupts [unknown: their routing was not read here].
- New in T11, not in T8b: word 1 held and kind-1 signals (`pmap_unnest`, if [inferred] holds) in the stop pass.

**6. The options (no build yet; each needs the owner's words for its processors).**
- **(a) A stage 4 after `ptesync`**, a store just before the release. One more parts bit in d23's frame, so `hw25` plus a small change.
  - L at stage 4: `ptesync` completed and the release store is stuck.
  - L at stage 3: `ptesync` never completed, or no store of PIR 0 leaves any more.
  - It runs on five, where the hang still comes with the marks (4.6 min).
  - The marks changed three's result, so a fourth store may change five's too.
- **(b) The observer reads per_proc memory, not registers.**
  - Reading another thread's SPRs from another core: no means in our sources [unknown].
  - From memory it can show **word 1's owner thread +0x200 (that thread's per_proc, i.e. whose processor)**, and each per_proc's +0x198/+0x1a0 (the `pmap_unnest` flag).
  - Decides whether PIR 0 also holds `vm_page_queue_lock`, and whether an unnest was in flight. An observer change (d24), host-tested; no kernel patch.
- **(c) Without core 0's pair, under the storm with the marks (`hw23`):**
  - **PIR 0, 2, 3**: core 0 alone, core 1 a pair.
    - A hang with L = PIR 2 or 3: "PIR 0 must hold" is out.
    - L = PIR 0: "the holder's own sibling must run" is out.
    - No hang in 40 min: fits "core 0's pair is needed".
  - Or **PIR 0, 2, 3, 5**: four in Tiger, core 0 alone. That is quicker to judge if four hang as fast as five.
  - Needs only the runner (`next7c`/`7d` with other lists); no build.
- **(d) `kextstat` with load addresses at each run's start:** names PIR 1's 0x1921xxxx and fixes the XenonPlatform base. A runner change, dry-run first. Worth adding to any run above.
- **(e) d23 (`hw25`) on three** still answers which part of the marks keeps three from hanging. After T11 it answers less: with five the marks do not prevent it.
- My order: (c) with (d) first, because it needs no build and splits "PIR 0" from "the pair". Then (a) or (b) by its result.

## 2026-12-11: T11 on `hw23` (the lock marks): five processors hung after about 4.6 minutes under the quick load

The order: the owner's "Yes, run the sheet" of 12:32, to the lead's question naming five processors on `hw23` under the quick load for up to 8 hours (desk log line 1082).
- The state: `hw23` booted at 13:31:41 by the owner's eject (the cache boot, one processor, the marks 4 of 4; the lead's checks, HEALTH PASS 13:33:00).
- `next7d.sh` `e50ced1a`, `MAINMIN=480`. The claim from 13:33:5x.

**The checks** [measured, 13:34:41]:
- O4 PASS; O1 PASS (fresh arm, 5.78/s, pirs 0 - -); O2 PASS 1.64/1.65 s (no screen saver yet).
- PIR 1, 2, 3 and 5 came up one at a time (avail 2, 3, 4, 5 at 13:37:08, :11, :14, :17).
- The storm started at 13:37:17 ("FIVE UP"); five processors ran from 13:37:19.
- O3 PASS at 13:37:26: pirs 0 1 2, 5.56/s.
- This boot's `PerProcTable` with all running (`ppt-run.txt`):

| Logical | Physical | Virtual |
| --- | --- | --- |
| 0 | 0x00366000 | 0x00366000 |
| 1 | 0x01565000 | 0x01173000 |
| 2 | 0x0138b000 | 0x010f6000 |
| 3 | 0x0138d000 | 0x010f8000 |
| 4 (the observer, not in Tiger) | 0x0138f000 | 0x010fa000 |
| 5 | 0x013cf000 | 0x01137000 |

**The hang** [measured]:
- The last ping reply came at 13:41:57 (PC); the last burst was `13:41:56 B138 fork 6`, with 137 done.
- The recorder's last line was `13:41:56 av=5`.
- The KW stream (the lock word every 0.5 s) gave 819 reads, all 0; the last at 13:41:56.230 (Xbox clock).
- STOP at 13:42:27: no heartbeat for 30 s and no ping in the last 10 s.
- That is about 4.6 minutes with five running. Nothing has been done to the Xbox since; the screen stands for the owner's photo.
- The screen saver had not started (the login was about 13:32).
- Records: `T11/` (session-baseline) and G5 `records/2026-12-11/T11/`.

**What it says** [inferred]:
- With the marks on, three processors (PIR 0, 2, 1) ran 140 minutes without a hang (T9, T10). Five hung in 4.6 minutes.
- So the marks do not keep the hang away with five. Their effect on three is still to be split (d23).
- Row 0's photo should name the holder, place and stage. A holder on logical 3 or 5 shows `h ?` with its place and stage, and L's page is then matched in the table above.

## 2026-12-11: d23, the marks' parts one by one (`hw25`; host lane, 12:20 to 12:42 by `date`; built, not run)

The order: the lead's after T10, "please build d23 on the host lane this afternoon". Running it needs the owner's own words for each variant's processors; none exist yet.

**What it does.**
- The integer key `XenonHangWatchLockMarksParts` (0 to 15; default 15 = d22) sets four words per place:
  - bit 1: the take's li goes to the take stub (else the lock owner's `mfsprg rD,0`);
  - bit 2: Tiger's `tlbsync` goes to the sync stub (else Tiger's own word);
  - bit 4: the stub's store before `tlbsync`;
  - bit 8: the stub's store before `ptesync`.
- A cleared store bit makes that `stw` a `nop`. Its `ori` stays, so the stage-3 store of D (11) still names the place.
- The series: A = 1, B = 3, C = 7, D = 11, the control 0.
- **Value 0** puts the four places' li and `tlbsync` words back to `hw22`'s patched state, word for word [measured: lm-check V0 against the kernel's `tlbsync` and the owner's encodings]. The stubs stay in the free bytes, unreached; there `hw22` had zeros.
- At boot the value comes from the plist. Later it is set through `setProperties` (`xhwbeat parts VALUE`):
  - refused while a second processor runs Tiger (`XenonSMPPIRInTiger`; a parked PIR no longer counts);
  - interrupts off around the writes; each word written only if it differs, and read back.
- `XenonHangWatchLockMarksState` gives the value, the boot's value, the number of sets, the last set's result, and the 16 words read back (place: li, tlbsync, two stores).
- The boot line is `Hang watch d23 (`. At 15 the marks' line is d22's, so O4 is unchanged.

**Checks** [measured]:
- Host test PASS: values 0 1 3 7 11 15, each place's four words against independent encodings, and refusals.
- `lm-check.py` with a new VALUE argument PASS for each value against the G5's `otool` of `mach_kernel.tiger` and of that value's stub words: 33 checks each.
- The mode check PASS.
- Commits `f2b54ac` (d23) and the check tool (`lmv-check.py`).
- Two clean G5 builds (`d23a`, `d23b`): 0 warnings, identical `3a4fdde4…`. 502 imports, the list identical to `hw23`'s; no 64-bit division.
- **`XH25.MKE` `9d9dd2c0…`**, 507,712 bytes, inside the window. Composed from `XRSN.MKE` by `repack_kext.py`; the 7 others byte-identical. The archive's executable is `cmp`-identical to `d23b`'s.
- `Info.plist.hw25` `8c471c17…`: `hw23`'s plus `XenonHangWatchLockMarksParts` 15. The observer stays on PIR 4.
- `xhwbeat-d23` `7c9e36d5…`, the same libraries as d21's.
- G5 `hw25-mkext/`, with `MD5SUMS`.

**The runner** `next9.sh` `11651d9e` (session-baseline) is `next7c.sh` with O6 before O4, on one processor:
- `xhwbeat-d23` is copied to the Xbox and checked by its MD5;
- `parts PARTS` is set;
- `lmv-check.py` checks the State against `lmv-d23.txt` (`813257b4`, the host test's LMV lines). The value, the last set's result and all 16 words must be the value's, else nothing is started.
- The main watch defaults to 40 minutes.
- Dry-run at 12:40: PASS; a wrong word, a refused set and a wrong `xhwbeat` each give O6 FAIL, not started.

**The run order** (the lead's plan): B (3) first, then C (7) if B hangs or A (1) if it holds, then D (11), and 0 last as the control. Each runs at least 40 minutes with PIR 0, 2, 1 under the quick load. If 0 does not hang on a boot where B, C or D held, the boot is what differs, not the part.

## 2026-12-11: T10 on `hw23` (the lock marks): no hang in 120 minutes with PIR 0, 2, 1 under the quick load

The order: the owner's "Yes, run the three processors for 120 minutes on hw23." of 09:25 (desk log line 1048), through the lead. The state: `hw23` as T9 left it (boot 08:55:07, the marks 4 of 4, the observer armed), one processor. The claim ran from 09:40 to 11:50:11.

**Two starts that did not start** [measured]. The check was wrong both times, not the Xbox, and nothing was started (records `T10-notstarted-0929`, `T10-notstarted-0942`):
- **09:29:20, O1's PIR rule after a park.** After T9's parks, slots 1 and 2 read `pir 1 d 0` and `pir 2 d 0`, while O1 wanted `0 - -`.
  - The fix, `next7c.sh` `9d8cd9a6`: a PIR with d 0 in both reads counts as parked.
  - Dry-run in three cases; the lead's go at 09:40.
- **09:42, r3-start's H6.** "The longest draw 37731 ticks" is the maximum since the boot, carried over from T9 and unchanged in all five reads; the rate was 4.70 ms/s.
  - The fix, `r3-start.sh` `1000bd3`: above 20,000 and unchanged during the reads, it is noted and not judged; a maximum that rises is still judged.
  - Tested on T10's and T9's checks and three made-up reads. Started again under the lead's standing word for check failures of this kind.

**The run** (`next7c.sh` `9d8cd9a6`, `MAINMIN=120`, `NO_ARM=1`) [measured]:
- O4 PASS; O1 PASS (5.68/s, pirs 0 1 2 parked); O2 PASS, 7.48 and 7.62 s with the screen saver running (ratio 1.019; without it, T9 had 1.64 s). H6 PASS: 4.65 ms/s, the old maximum noted.
- The storm started at 09:48:59 (Xbox clock); three processors ran from 09:49:08 to 11:49:05.
- O3 PASS: pirs 0 1 2, 5.41/s.
- 3,533 bursts; `Fires` stayed 0 (7,756 checks); the longest ping gap was 1.00 s.
- The screen saver ran the whole time (pid 13959): 62 samples, mean 65 %, highest 94 %.
- No STOP. PIR 1 and 2 were parked at 11:49:07 and 11:49:11 (avail 1).
- `HEALTH PASS` at 11:50:06: SSH, WindowServer, Finder and Dock, an 8 MiB Ethernet round trip, audio.

**What it means** [inferred]:
- Without the marks, the same three hung under this load after 5.5, 7.1, 2.0, 13.6, 14.7 and 5.2 minutes (`hw18` to `hw22`), a mean of 8.0 minutes.
- With the marks: 20 minutes in T9 and 120 minutes in T10, on one boot, without a hang.
- If the hang came at random at that mean, 120 clean minutes would have a chance of about e^-15, under one in a million. So the marks change the behaviour.
- Which part does it, the two stores or the changed code layout, is open. The split builds A to D (the plan in the lead's notes) would name it.
- Both runs are on one boot, with the screen saver running in T10 (not in T9's first 17 minutes).

## 2026-12-11: five on `hw23` prepared for a night (the lead's request of about 10:10; host lane; not run)

- **The runner `next7d.sh` `236bd271`** (session-baseline) is `next7c.sh` with these changes:
  - the observer is armed fresh (`NO_ARM=0` by default);
  - after O4 it reads this boot's `PerProcTable` (six entries at 0x00365000 through `/dev/kmem`) into `ppt.txt`;
  - the processors `1 2 3 5` start one at a time, with a check after each. PIR 4 is the observer's: `XenonSMPReleaseThread` refuses it, so it is skipped;
  - O3 runs at "5 RUNNING" on slots 0 to 2 (PIR 0 1 2);
  - the storm starts from "FIVE UP": `storm-after5.sh` `1eb19b0d`, copied to the Xbox and checked by its MD5;
  - the main watch is `MAINMIN` (default 600).
  - Use: `MAINMIN=600 OWNER_WORDS=... ./next7d.sh N "1 2 3 5" "5 3 2 1"`.
- Dry-run at 10:11: PASS through to the stub's end; a wrong MD5: not started; the `PerProcTable` unread: noted, and the run goes on.
- Never run on the Xbox: Tiger on PIR 5 with the observer spinning on PIR 4, the same core.
- **How row 0 shows a holder outside slots 0 to 2** [read: `xenon_hw_obs.c`]:
  - The observer matches L's page (L & 0xFFFFF000) only against the per_proc pages of slots 0 to 2 (`XHW_OBS_CPUS` 3). If none matches, `h` shows `?` and a blank for p/v.
  - The place and the stage are decoded from L alone, so the row reads, for example, `h ?  6 3`, and the full L stays.
  - The photo reader takes L & 0xFFFFF000 and finds it in `ppt.txt` as one entry's phys or virt: that is the logical processor, and logical n is PIR n under the mask 0x3F.
  - No host test covers a marked L with no matching slot. It follows from the code: the place and stage cells read L whatever the match.

## 2026-12-11: `hw24` prepared for a night with six (the lead's request of about 10:00; host lane; not staged, not run)

- **`hw24` changes only `hw23`'s plist.** The XenonPlatform executable is the same `f74d72c5…` (`cmp` on the G5).
  - `XenonHangWatchObserver` is removed. With it, `XenonSMPReleaseThread` refuses the observer's PIR 4 ("PIR 4 is the hang watch's observer, not released").
  - `XenonHangWatchLockTestOn` is false: the test needs the observer's dispatch.
  - `XenonSMPThread1` to `5` stay true, as in `hw23` (mask 0x3F; under it logical n is PIR n). The lock owner and the lock marks stay on.
- **`XH24.MKE` `c30ae617…`** (505,248 bytes) is composed from `XRSN.MKE` by `repack_kext.py`; the other 7 kexts are byte-identical. `Info.plist.hw24` is `c8b0073a…`. G5 `hw24-mkext/`, with `MD5SUMS` (10:07:05).
  - Tiger's `mkextunpack` and link check are not done here: the executable is `hw23`'s, which passed them at 08:51. The holder runs them at staging.
- **The runner `next8.sh` `a3f6492c`** (session-baseline) is `next7c.sh`'s order with these changes:
  - O1 and O3 are gone. O5 takes O1's place: `XenonHangWatchObserver` must read "pir 0: off".
  - O4 (both lines) and O2 stay.
  - The processors `1 2 3 4 5` start one at a time; `smp6r-run.sh` checks `hw.availcpu` after each, and a processor that does not come up stops the start.
  - The storm starts from "SIX UP": `storm-after6.sh` `f92a27d6`, which the runner copies to the Xbox before the start and checks by its MD5.
  - The main watch is `MAINMIN` (default 600).
  - Dry-run 10:08: observer off PASS; observer on O5 FAIL, nothing started; a wrong MD5 stops the start.
- **`fork-storm.sh` for 600 minutes** [inferred from T9's 23 minutes]:
  - the records: `load.txt` about 0.6 MB, `rec.txt` about 3.9 MB, the PC's `ping.log` about 14.5 MB;
  - each burst waits for its six perls, so nothing accumulates in the process table;
  - about 18,000 bursts, and two `sync`s every 2 s.

## 2026-12-11: T9 on `hw23` (d22, the lock marks): no hang in 20 minutes with PIR 0, 2, 1 under the quick load

The order: the owner's "Yes, go ahead with hw23" of 08:52 (desk log line 1034), through the lead. It covers PIR 0, 2 and 1 under `fork-storm.sh` on `hw23`, 20 minutes at most.

**The state.**
- `hw23` booted at 08:55:07 by the owner's eject: a cache boot, one processor. `HW23.ELF` and the stick are the lead's.
- XenonPlatform 0.0.5d22 `f74d72c5`.
- The boot log and ioreg had the owner line "8 of 8 patched; none left" and the marks line "places 3 4 6 8 (4 of 4 marked …)".
- `next7c.sh` `f76d1748`, with `NO_ARM=0`. The claim was from 08:57 to 09:22:13.

**The checks** [measured, 08:57:52]:
- O4 PASS: both lines as expected.
- O1 PASS: +16 passes in 2.77 s, 5.77/s.
- O2 PASS: the median before 1.64 s, after 1.65 s, ratio 1.003. `hw22`'s median was 1.62 s, so the marks cost about 1 % or less on one processor, within the spread of one boot to the next.
- This boot's `PerProcTable` (0x00365000, read at 08:56:57; logical follows PIR):

| Logical | Physical | Virtual |
| --- | --- | --- |
| 0 | 0x00366000 | 0x00366000 |
| 1 | 0x01565000 | 0x01173000 |
| 2 | 0x0138b000 | 0x010f6000 |

**The run** [measured]:
- The storm started at 09:00:20 (Xbox clock); three processors ran from 09:00:23.
- O3 PASS: pirs 0 1 2, d +685 +681 +765.
- 595 bursts.
- `Fires` stayed 0 (1,130 checks), and the longest ping gap was 1.00 s.
- The screen saver started at about 09:17 (pid 13959, 83 to 87 %). It was recorded and left alone.
- At about 09:20:30, PIR 1 and 2 were parked: avail 2, then 1.
- No STOP. The observer's `L` was 0 at every look (`ObserverSeen` at the end: `L 0x00000000 h -  - -`), so no mark was seen during the run.
- `HEALTH PASS` at 09:22:06: SSH, WindowServer, Finder and Dock, an 8 MiB Ethernet round trip, audio (`T9/health.txt`).

**What it means** [inferred]:
- The same three hung under this load after 5.5 and 7.1 (`hw18`), 2.0 (`hw19`), 13.6 (`hw20`), 14.7 (`hw21`) and 5.2 minutes (`hw22`). T9 ran 20 minutes with the marks on and did not hang.
- One run proves nothing: the two extra stores on the lock's line while it is held may change the timing.
- If more runs without a hang follow, that would itself be a finding about the window between `tlbsync` and `ptesync`. It is not one yet.
- The marks are applied and Tiger runs through them (HEALTH PASS, 20 minutes on three processors).

## 2026-12-11: d22, the lock marks: the TLB lock word names holder, place and stage (`hw23`; host lane, 08:38 to 08:55 by `date`; built, not run)

The order: the owner's 08:37 "Yes, let platform build the marks now." (desk log line 1030), through the lead with seven bounds. It covers a host-lane build only: not the stick, a restart, or more than one processor.

**What it does.**
- The key `XenonHangWatchLockMarks` is off by default and needs `XenonHangWatchLockOwner`.
- At Tiger's four 64-bit places that take the lock at 0x5180 (the owner's numbers 3, 4, 6, 8: `hw_rem_map` ×2, `handlePF`, `hw_protect_gv`), the lock word holds **per_proc | place << 4 | stage**:
  - stage 1: the take's own store;
  - stage 2: stored just before `tlbsync`;
  - stage 3: stored just before `ptesync`.
- The release still stores 0.
- **Two stores more per take** (the lock word's line: 2 before, 4 now). About 9 instructions more, four of them branches.
- The 32-bit places keep the owner patch alone; they do not run here.
- **How:**
  - the take's `li rD,1` becomes `b` to a 3-word stub: `mfsprg rD,0; ori rD,rD,place<<4|1; b li+4`. The `bne` and the `stwcx.` follow in place, and CR0 is still the `or.`'s.
  - Tiger's `tlbsync` (after its `eieio`) becomes `b` to the sync stub: mark 2, `tlbsync`, Tiger's words up to `ptesync` (at place 6 `rldimi r7` and `rldicl r2`), mark 3, [`li rS,0`], `ptesync`, `b` back after Tiger's `ptesync`.
- **The stubs** lie at 0x00360380 to 0x00360470 (64 bytes per place). That is the free space at the end of the kernel's `__TEXT`: 0x36030c (the end of `__destructor`, its last section) to 0x361000 (`__DATA`).
  - It is kernel text, V=R, so it runs with translation off like the code around it.
  - It is 2.8 MB from the places; a relative `b` reaches ±32 MiB.
- **Row 0** now shows `h <PIR><p|v> <place> <stage>`, for example `h 0p 6 3`, and the full `L` stays. The holder is matched by the word's page.
  - A word with no mark shows `- -`: the owner patch alone, Tiger's 1, `cacheInit`'s 0x80 or 0x400, a stage outside 1 to 3, or bits 8 to 11 set.
  - **The phase cell moves from column 122 to 126.**
  - `ObserverSeen` gives `h 0p 6 3` the same way.

**Safety (bound 3)** [read: `XenonPE_HangWatch.cpp`]:
- Before anything of the marks is written, all of these must hold, else nothing of the marks is written and the boot goes on as `hw22`'s:
  - each place's words from the take's `li` to its release equal Tiger 10.4.11's, word by word: 11, 18, 19 and 11 words, from mach_kernel `def99c6e`;
  - the places and the stubs' page are V=R;
  - all 0xcf4 free bytes are zero;
  - every stub builds, and its branches reach.
- The check runs before the owner patch writes. Then:
  1. the stubs are written; nothing reaches them yet;
  2. per place, the branch at `tlbsync`, then the one at the `li`. Each word is read back through the physical and the virtual address.
- Each stub alone keeps Tiger's semantics, so a place left half done stays correct.
- The boot log line `Hang watch lock marks: …` and the property `XenonHangWatchLockMarksPatch` name what was applied, or why not. The boot line is `Hang watch d22 (`.

**The proofs, place by place** (`tools/host/hangwatch/lm-check.py`, against the G5's `otool -tv`/`-t` of `mach_kernel.tiger`; our stub words decoded by the G5's own `as -arch ppc64` and `otool`): **LM CHECK PASS**, every row [measured].
- **A, all eight places:** `li rD,0x1` with the owner table's rD; the `lwarx` before and the `stwcx.` after it; the release `stw rZ,0x5180(0)` with `li rZ,0x0` before it. **Every release stores 0.**
- **B:** our copy of Tiger's words equals the kernel's, 59 words.
- **C:** all 49 stub words, decoded:
  - the take stubs return to the `bne` to the wait;
  - the sync stubs return to `li r0,0x0` (3), the release `stw r2` (4), `xor r7,r7,r2` (6) and the release `stw r0` (8);
  - there is no record form;
  - the branch words the kernel writes, for example place 6: 0xa0384 → `482c0088` (b 0x36040c), 0xa0350 → `482c00b0` (b 0x360400).
- **D, the registers:**

| Place | rS | From `tlbsync` to the return | After the return |
| --- | --- | --- | --- |
| 3 | r0 | not used | the return writes it (`li r0,0x0`) |
| 4 | r2 | only `li r2,0x0` (the stub sets it after its mark) | only the release |
| 6 | r0 | not used | Tiger had it 0 since 0xa0370; the stub sets it 0 again |
| 8 | r0 | not used | Tiger had it 0 since 0xa2dc0; the stub sets it 0 again |

- **E, the readers:** each take's `bne` goes to a wait `li rX,0x5300; stwcx.; lwz; or.; beq++ <lwarx>; b`, which tests zero or nonzero. So the new values hold the lock exactly as 1 and the per_proc did.
  - The take itself tests with `or.`/`bne`.
  - `cacheInit`'s ninth place and the observer only read the word; no other reader of 0x5180 was found (T6b's search).
- **Free bytes on a running Xbox** [measured, 08:51, `rfsen` boot of 08:05:13, `/mach_kernel` `def99c6e`]: 3,316 bytes at 0x36030c to 0x361000 read through `/dev/kmem`, all zero. The words before them (0x00304a88, 0x00305558, 0x003068e0) are `__destructor`'s.

**Builds and checks** [measured]:
- Host test PASS. It covers the observer's decode of ten lock words, the stub words against independent encodings, the branch's reach, and refusals.
- `lm-check.py` PASS.
- The 64-bit mode check (`obs-mode-check.py`) of the new `xenon_hw_obs.o`: 1,638 instructions, PASS.
- Commits `16dd4a3` (d22) and `a1e6635` (the stub buffer as `unsigned int`: Tiger's `UInt32` is `unsigned long`; the first G5 build stopped there).
- Two clean G5 builds (`d22a`, `d22b`): 0 warnings, identical `f74d72c5…`. 502 imports, the list identical to `hw22`'s XenonPlatform; no `__divdi3`/`__moddi3`.
- **`XH23.MKE` `d7870b03…`**, 505,248 bytes, inside the window of earlier boots (479,840 to 556,288). Composed from `XRSN.MKE` `92025222…` by `repack_kext.py`; the other 7 kexts byte-identical.
- `Info.plist.hw23` `07893ba7…`: `hw22`'s plus `XenonHangWatchLockMarks` true.
- G5 `~/osx360-build/platform/hw23-mkext/`, with `MD5SUMS` (08:49:32). `HW23.ELF` is the lead's.
- Tiger's own checks (`mkextunpack`, `kextload -n -t -z`) need the Xbox; they are not done.

**The runner** `next7c.sh` (`f76d1748`, session-baseline):
- It is `next7b.sh` with the boot line `Hang watch d22 (`, the text "hw23", and O4 judging both lines.
  - The owner line is as `hw22`'s.
  - The marks line must be `places 3 4 6 8 (4 of 4 marked; stubs 0x00360380 to 0x00360480; stage 1 take, 2 tlbsync, 3 ptesync; 2 stores more per take)`.
- Dry-run at 08:50: right line PASS; a refused marks line O4 FAIL, nothing started; with `NO_ARM=0` (a fresh boot: the observer not armed yet) the arm and O1 PASS.

**What a boot failure would look like** [inferred], and the way back:
- **Refused marks:** the boot is `hw22`'s. The log says `Hang watch lock marks: not applied: <why>`, and O4 fails, so the runner starts nothing.
- **A wrong stub despite the checks:** the first TLB invalidation through a marked place, early in the boot just after XenonPlatform starts, would:
  - take an exception in real mode with EE off: the panic screen, or a stop without text;
  - or leave the lock word nonzero: the one processor would spin in the wait with EE off. The screen stands, with no panic text, no SSH and no network.
- **The way back:** `hw22` and `rfsen` stay on the stick unchanged. `kboot.conf.before-hw23.bak` by the boot safety protocol, then a cold boot. Nothing on the SSD changes.

**What one hang would show:** row 0's `L`, for example `00366063`: PIR 0 holds the lock from place 6 (`handlePF`) and stands in `ptesync` (stage 3), or in the two register ops before it.
- Stage 2 means it stands in `tlbsync`; stage 1, in `tlbie`/`eieio` (at place 4 including its `tlbie` loop).
- The cost: two more stores on the lock's line while it is held. They could move the hang's timing or hide it [inferred]; O2 measures one processor's cost.

## 2026-12-11: T8b's photo: the holder is PIR 0; the samples, the signals, a test of "PIR 0 or a running sibling", and step 5 sized (host lane, 08:06 to 08:25 by `date`; nothing on the Xbox)

The photo's text comes from the lead (desk note owner 08:05: "The numbers stood still."). Its reading, by the lead: row 0 `L 00366000/152c`, `h 0p`. That is logical 0's per_proc, so **the holder is PIR 0**, taken in pass 0x152c and never released. All three processors took their last decrementer in that pass. The observer stood 473 passes later, about 80 s. The desk was released at 08:06:13; the next start is `rfsen` and belongs to `gpu`.

Marks: [read] = `nm`/`otool` of `mach_kernel.tiger` `def99c6e…` and of `hw22`'s XenonPlatform `7b1cd899…` on the G5, or our source; [measured]; [inferred]; [unknown].

**a. The samples (newest first in each slot) and `s`.**
- **Where XenonPlatform sat** [inferred]: this boot's kext addresses were not recorded. The base 0x18062000 that `kextstat` gave on hw18 puts all three of PIR 2's samples in `drawPanicLastRowCells`, which does not run then.
  - Of the 27 page-aligned bases from 0x18078000 down to 0x1805e000, only **0x1806b000** puts both processors' samples in code that runs at that time. PIR 1's sample then lands on **`XenonSMPIdle` +0x19c**, the instruction after the `mtmsr` that turns EE back on. That is the same offset the hw18 reading found at its own base.

| Slot | Samples, newest first |
| --- | --- |
| 0 (PIR 0) | user 0x90042200 (libSystem's range); `vm_fault` +0x6b8; **0x01044944 [unknown]**; `pmap_copy_page` +0x1d0; user 0x8fe10500 (dyld's range) |
| 1 (PIR 1) | `vm_page_deactivate` +0x208; `mutex_lock` +0x18; user 0x8fe056b4 (dyld); `XenonSMPIdle` +0x19c; user 0x002b8fe4 |
| 2 (PIR 2) | `refreshCopyRows` +0x3e4, +0x2dc, +0x3a4 (the screen copy in bands: `lwbrx` from the frame buffer and the stores after it); `ml_set_interrupts_enabled` +0x70; user 0x005b3fc0 |

  - 0x01044944 is a kernel address in neither Tiger's text (which ends at 0x30cc48) nor XenonPlatform. It lies in the same range as logical 1's and 2's per_procs (0x01172000, 0x010f5000), which the kernel allocated. Whose code it is [unknown]: kexts' addresses are not recorded at a run's start.
  - The live row is drawn by PIR 0 at its checks, so it is older than the rings [read: T7's reading]:
    - PIR 0: `ml_set_interrupts_enabled` +0x70, LR `trap` +0x57c;
    - PIR 1: `vm_fault` +0xccc (PC = LR as shown);
    - PIR 2: user 0x2b9c98, LR 0x2ba938.
  - PIR 0's ring [inferred]: dyld, `pmap_copy_page`, `vm_fault`, then user. That is the storm's new processes faulting in their pages and copying on write. Its newest sample is user, so PIR 0 entered the kernel from user mode after its last decrementer, and then took the lock.
- **`s` (per_proc +0x80; T7's reading of `cpu_signal`)** [read + inferred]:
  - slot 0 = 2 since 0x1527: PIR 0's last signal came from cpu 2, about 5 passes (0.8 s) before the stop;
  - slot 1 = 0 since **0x152c**: in the stop pass cpu 0 signalled cpu 1;
  - slot 2 = 1 since **0x152c**: in the stop pass cpu 1 signalled cpu 2.
  - `k` = 0 in all three, unchanged in the stop pass (it last changed at 0x151a, 0x14fb, 0x1519), so these were AST checks.
  - **No signal is unanswered:** none reads 0xC00004nn.
  - Two limits: a repeat from the same sender changes nothing on the screen, and the order within the pass is not resolved.
  - `i` changed in the stop pass on all three. Each ran our idle path in that last sixth of a second [inferred: T7's reading of `i`].

**b. What PIR 0 as the holder rules in and out.**
- **Out:**
  - PIR 1 or PIR 2 as the holder in this run;
  - an unpatched take (1) or `cacheInit`'s count (0x80, 0x400);
  - a double take: one holder is named, and test (C) found the take sound across cores.
- **In** [inferred, from the code read in T6b's reading]:
  - PIR 0 took the lock at one of the four 64-bit places (`hw_rem_map` ×2, `handlePF`, `hw_protect_gv`), coming from user mode, and never reached the release `stw 0`.
  - Between the take and the release there are only `tlbie`, `eieio`, `tlbsync` and `ptesync`, with EE and translation off. So PIR 0 stands in one of them, or took an exception there.
  - PIR 1 and PIR 2 stopped taking decrementers in the same pass. That fits two waiters spinning with EE off; nothing marks them as waiters directly.
- **The handbook** (lines 18964 to 18966): `sync` with L = 0 or 1 blocks both threads of the core; `eieio` and `tlbsync` do not stall. `ptesync` is `sync` with L = 2 (line 33059). Whether it also blocks the sibling is not said [unknown].
- **One run only:** T6b's and T7's holders are unknown, because their L read 1 (no owner patch then). "Always PIR 0" is not shown.
- **A test:** PIR 0, 2, 3. Core 0 runs PIR 0 alone (its sibling PIR 1 parked); core 1 runs a pair (PIR 2 and 3).
  - **Hang, L = PIR 2 or 3:** "the holder needs a running sibling" is in, and "the holder must be PIR 0" is out.
  - **Hang, L = PIR 0:** "PIR 0" is in, and "a running sibling" is out, since PIR 0's sibling is parked.
  - **No hang in the time:** neither is shown. That would fit "the pair must include PIR 0": PIR 0, 1, 2 hung six times under the storm (2.0 to 14.7 min: 5.5 and 7.1 on `hw18`, 2.0 on `hw19`, 13.6 on `hw20`, 14.7 on `hw21`, 5.2 on `hw22`), and PIR 0, 2, 4 never hung (20 min under the storm, 480 min under the slow load).
  - The 20-minute cap is only 1.4 × the longest hang seen so far; 40 minutes would test more [inferred].
  - **It needs:**
    - the owner's own words for that run and its length;
    - `hw22` started again: the owner picks it at XeLL, or the stick's default is changed in a sitting;
    - the observer armed on PIR 4 or 5. PIR 3 now runs in Tiger, and the arm refuses such a PIR;
    - `next7b.sh … "2 3" "3 2"`: O3 then expects 0 2 3;
    - this boot's `PerProcTable`, read at the start (by hand, as in T8).
  - No build: the d21 runs that started all six processors started PIR 3 too. A line to record `kextstat` with load addresses at the start would name samples like 0x01044944. That is a runner change, dry-run first.

**c. Step 5 (the design: entry "d21", part 4), now sized.**
- **The open point is settled** [read]. The kernel's `__TEXT` ends at 0x361000, and its last section (`__destructor`) ends at 0x36030c.
  - That leaves **0xcf4 bytes** (3,316). The file holds zeros there, and our code does not use them: the flush patch uses the commpage.
  - The gap is V=R kernel text, so it runs as is with translation off, and a relative `b` from 0x9d000 to 0xa3000 reaches it (about 2.8 MB, the limit is ±32 MiB).
  - Still to check: that the running kernel has zeros there too. One `/dev/kmem` read of 0x360300 to 0x361000, at the next platform slot.
  - A correction to the design: `ba` reaches only below 32 MiB, not 64 MiB. Not needed now.
- **The marks:** the lock word itself, per_proc | place << 4 | stage.
  - The per_procs are page aligned, so 12 bits are free [measured: 0x00366000, 0x0155f000, 0x01384000, 0x01172000, 0x010f5000].
  - Stage 1 = passed into `tlbie`, 2 = `eieio`, 3 = `tlbsync`, 4 = `ptesync`. Stage 0 = between the take and the first mark; at place 4 that includes its `tlbie` loop.
  - Place: the matcher's number (3, 4, 6, 8 run here).
  - Waiters see the word as nonzero throughout, and the release still stores 0.
- **Size:**
  - four stubs of about 18 to 23 words (some 330 bytes);
  - at places 3, 6 and 8 the `tlbie`, at 4 the `eieio`, becomes `b stub`. The stub runs the run with a mark (`mfsprg rS,0; ori rS,rS,place<<4|stage; stw rS,0x5180(0)`) before each instruction and branches back after `ptesync`;
  - in the patcher: per-place descriptors on top of the matcher, the stub writer and its read-back;
  - in the observer: `h` matches `L & ~0xFFF` (one line); the raw L on the photo already shows the place and the stage;
  - a host test of every stub word against the G5's disassembly, as `lt-check.py`;
  - a key (off by default) and `XH23`.
  - About 200 lines with the tests, one host-lane block of 2 to 3 hours. Not a small patch.
- **Risk:**
  - Tiger's TLB path runs through our stubs. A wrong register proof shows at the first unmapping, on one processor at boot, before any SMP; the key keeps the default boot as it is.
  - Each take adds 4 stores to the lock's line, which the waiters read. More traffic while the lock is held could move the hang's timing, or hide it [inferred]. O2-like timing measures the cost.
- **What one hang would then show:** row 0, e.g. `L 00366063`: holder PIR 0, place 6 (`handlePF`), stage 3, so it stands in `tlbsync`.
  - That names the instruction PIR 0 stands in, at which of the four places, in one photo.
  - It does not say why that instruction does not finish.

## 2026-12-11: T8b on `hw22`: PIR 0, 2, 1 hung after 5.2 minutes under the storm, with the screen saver running (07:48 to 08:05 by `date`)

The owner's words of 07:42 (see T8 below). On the lead's call after T8 (07:4x, in the lead's thread): rerun as T8b, with two runner changes, dry-run first. The screen saver is part of the load and is left alone (it ran at T6b's and T7's hangs).

**The runner:** `next7b.sh`, `next7.sh` with these changes. MD5 `ee279f52` at the start; afterwards `a26f213f`, with the screen saver's `ps` line fixed for later runs (the running copy was not touched, since `sed -i` writes a new file). Dry-run at 07:50 with the observer passing at 5.89, 2.60 and 9.98 a second: PASS, FAIL, FAIL as wanted.
1. **O1 and O3 by rate.** They judge the observer's passes per second, over the interval of its own time base (the `tb` it stores with each pass, at 49.875 MHz). The window is 4.71 to 7.07 a second, 5.89 ±20 %, replacing "+10 to +18 in 2 s". There is no arm (`NO_ARM=1` by default); O1 only reads. Under this rule T8's O1 reads give 5.69 a second, which would have passed.
2. **The processors first, then the storm** (T5c's order, `LOAD=storm-after.sh`). 120 s quiet on one processor, then PIR 2 and 1. The storm starts at "THREE UP".
3. **The screen saver is recorded** every 2 minutes. `ss.txt` holds only the load: without `ww`, Tiger's `ps` cuts the command short, before the name. `ss2.txt`, a recorder from the PC started at 07:52 with `ps -c`, has the pid and the share.

**The run** [measured]:
- **O4:** PASS, 8 of 8 (07:53:48).
- **O1:** PASS. +27 passes in 4.74 s of the time base, 5.69 a second; frozen 0, full 40, slot 0 d +1627.
- **O2:** PASS. Medians 8.10 and 8.13 s, against 1.62 s in K2; ratio 1.004.
- **Row 0 on one processor**, 8 reads from 07:53:45 to 07:53:57: L 0x00000000 and h - in all of them.
- **H1 to H6:** PASS at 07:54. H4 lists `ScreenSaverEngine` 2918. H6: PIR 0 drew 5.16 ms a second, the longest draw 12,893 ticks.
- **"3 RUNNING"** at 07:56:32 (PC).
- **O3:** PASS at 07:56:39. PIRs 0 1 2, d +805 +582 +579, 5.52 passes a second.
- **The storm:** "THREE UP: the storm starts" at 07:56:26 (Xbox clock, `load.txt`). The live view missed that line because its `tail` started after it.
- **Row 0 with three running,** 3 reads at 07:57:53 and 3 at 07:59:57: L 0x00000000, h - in all of them.
- **The screen saver** (pid 2918):

| Time | Share | CPU time | Load |
| --- | --- | --- | --- |
| 07:52:28 | 41.7 % | 4:33.67 | 2.16 |
| 07:58:35 | 53.5 % | 7:32.10 | 3.68 |
| 08:00:37 (last) | 33.1 % | 8:55.44 | 5.54 3.83 2.35 |

- **The hang.** STOP at 08:02:14: no heartbeat for 30 s, no ping answered in the last 10 s.
  - The last ping: 08:01:45.71 (PC).
  - The last burst: B154, fork 6 at 08:01:38, done at 08:01:40 (Xbox clock); 154 bursts.
  - The last recorder line, 08:01:40: av=3, c0=296648/714750, c1=7244/72223, c2=7144/75618, ss=1 (`2918<93:Rs`), kw=0.
  - ssh timed out from 08:01:52.
  - So about 5.2 minutes with three under the storm: from 07:56:26 to 08:01:40 on the Xbox clock, and from 07:56:32 to 08:01:45 on the PC.
- **Nothing was done to the Xbox after the STOP.** The lead was told at 08:02. The photos are the reading now.
  - This boot's `PerProcTable` (in T8 below) turns row 0's `L` into a PIR.
  - An `L` of 1, 0x80 or 0x400 would be a take that is not patched (`cacheInit`'s stores, entry "d21": the lead's messages).

**For comparison,** PIR 0, 1, 2 under the storm earlier [records]: 5.5 and 7.1 min on `hw18`, 2.0 on `hw19`, 13.6 on `hw20`, 14.7 on `hw21`. This run was the first with the lock owner patch on (8 of 8), and the first with the screen saver running from the start.

**Records:**
- G5 `osx360-build/platform/records/2026-12-11/T8b/` (with `ss.txt` and `ss2.txt`).
- G5 `osx360-build/platform/records/2026-12-11/T8-first/`: T8's records, `next7.sh` and `next7b.sh`.

- **Next:** the photos (P1, P2), read for row 0's `L` and `h` and rows 1 to 3. Then the owner's power cycle; it starts `rfsen`, the stick's default since 07:41.

## 2026-12-11: T8 on `hw22` not started: O1 failed on its pass count because the screen saver had started (07:43 to 07:48 by `date`; nothing started; the desk held)

The owner's words: "Yes. you may run the three processors under the quick load on hw22 for 20 minutes at most, once the series has finished." (07:42, in the lead's thread; desk log line 1014). They cover T8 only: PIR 0, 2, 1 under `fork-storm.sh` on `hw22`, on the boot of 07:23:11.

- Claimed 07:43. `next7.sh` (`ff3f918d`) dry-ran again at 07:44.
- This boot's `PerProcTable` (0x00365000), read through `/dev/kmem` at 07:43 [measured]. For a photo where `h` is unreadable, `L` names the PIR through this table (logical follows PIR, as T7's O3 measured):

| Logical | Physical (+4) | Virtual (+0xC) |
| --- | --- | --- |
| 0 | 0x00366000 | 0x00366000 |
| 1 | 0x0155f000 | 0x01172000 |
| 2 | 0x01384000 | 0x010f5000 |

- The runner started 07:44:46 and gave up at 07:46:40 (exit 2, "RESULT T8 NOT STARTED"). Nothing was started:
  - **O4 PASS** (8 of 8).
  - **O1 FAIL**, only on passes +25 (limit +10 to +18). Otherwise: rate 1,677,743, frozen 0, full 2, 4 words, 3 slots, slot 0 d +1496.
  - **O2 PASS** on the ratio (0.971), with medians of 7.81 and 7.59 s, against 1.62 s in K2 at 07:32.
- **The cause** [measured: `ps` 07:47]: `ScreenSaverEngine` (pid 2918) started at 07:43:41, about 20 minutes after login, and takes 35 to 47 % of Tiger's one processor; load 2.43.
- [inferred] Slowed that way, O1's two `ioreg` reads, timed 2 s apart, were about 4 s apart: 25 passes at 0.168 s each.
- The observer stays armed on PIR 4 from O1's arm, as in T7. The lock test is finished (run 9). Fires 0.
- `next7.sh`'s desk text says "hw21" in its ANNOUNCED line; the profile is `hw22` (noted on the desk).
- **Next:** the lead's word. A rerun needs O1's window widened for slow reads (a runner change, dry-run first), with the screen saver recorded as part of the load. Alternatively the screen saver could be dealt with: it relaunches within 1 s of a kill, and Never does not stop it (seen before).

## 2026-12-11: K2 on `hw22` (d21), in the lead's order after K1: both controls see; **L5 and L2 hold** (lost 0, inside 0 in 402.7 and 268.4 million takes); L1, L3, L4 recorded (07:29 to 07:40 by `date`)

The owner's words: the same "Yes" of 06:24, which covers the lock test series on the spare threads with Tiger on one processor; the lead passed it on for this order. The lead's rule, written before any of L1 to L5 ran:
- L0b decides the detector across cores.
- Then L0c (3 + 4 + 5, broken), L5 and L2, judged: lost and inside 0 means "the take holds".
- Then L1, L3, L4, recorded only.

The runner: `next8.sh` `a32f7f8d734f8698824067bde0e8aeb0`. It was changed for this order: labels ending "-nj" are not judged, every thread's seconds come from its time-base stamps, and S0 accepts a finished earlier run. Dry-run in five cases before the start.
- Claimed 07:31; ran 07:31:59 to 07:39:25.
- Tiger: one processor throughout (uptime 8 to 16 min, boot 07:23:11). O2 median before 1.621 s, during L5 1.642 s, **ratio 1.013**. Fires 0 throughout. Mailboxes 0 and lock 0 after. **HEALTH PASS 07:39:43** (`--no-gpu-suite`).
- Released 07:39:49. Records: `session-baseline/2026-12-11/K2` and G5 `records/2026-12-11/K2`.

| Test | PIRs | Takes per thread | Counter | Lost | Inside | Waits | Fails | Seconds (time base) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| L0b, broken | 3 + 4 | 2^24 | 27,390,556 | 6,163,876 | 709 / 525 | 3,929,688 / 3,500,389 | 0 / 0 | 4.52 / 4.43 |
| L0c, broken | 3 + 4 + 5 | 2^24 | 44,230,332 | 6,101,316 | 660,203 / 1,146,050 / 982,099 | 1,692,037 / 5,240,852 / 5,352,423 | 0 / 0 / 0 | 4.25 / 7.56 / 7.58 |
| **L5** | 3 + 4 + 5 | 2^27 | 402,653,184 | **0** | **0** | 21,299,401 / 254,129,812 / 268,090,022 | 20,865,044 / 177,302,233 / 184,880,663 | 38.31 / 99.91 / 103.11 |
| **L2** | 3 + 4 | 2^27 | 268,435,456 | **0** | **0** | 129,849,266 / 134,082,560 | 128,873,304 / 133,326,771 | 60.33 / 61.31 |
| L1 (not judged) | 4 + 5 | 2^27 | 268,435,456 | 0 | 0 | 134,206,986 / 109,497,516 | 67,054,977 / 54,709,343 | 70.09 / 64.39 |
| L3, no kill (not judged) | 4 + 5 | 2^27 | 268,435,456 | 0 | 0 | 134,191,393 / 134,047,711 | 134,170,985 / 133,805,240 | 69.95 / 69.92 |
| L4, own line (not judged) | 4 + 5 | 2^27 | 268,435,456 | 0 | 0 | 59,531,776 / 88,073,530 | 53,621,670 / 48,629,889 | 60.91 / 66.61 |

The time base is read at 49.875 MHz. The rate across cores with the real lock: about 2.2 million takes per second per thread (L2).

**Reading:**
- [measured] **Tiger's take, in real mode, on a lock of our own, held across cores**:
  - between two cores (L2): 268 million takes;
  - with the pair plus a third (L5): 403 million takes.
  In both, lost 0 and inside 0. The same detector, in the same arrangements, lost 18 % (L0b) and 12 % (L0c, plus 2.79 million overlaps) with the lock broken. **The pair-plus-third fault was not seen.**
- [measured] **Limits:**
  - The threads of one core stay outside what this detector can see (K1's L0a).
  - The `tlbie` half of Tiger's section is not in the test.
  - 2^27 per thread is minutes of hammering. How many takes of 0x5180 Tiger makes in its 2 to 65 minutes before a hang is [unknown].
- [measured] **On one core with the real lock (L1, L3, L4), the siblings meet constantly:**
  - In L1 and L3 there is about one wait per take.
  - There are 0.4 to 1 failed `stwcx.` per take. A failed `stwcx.` means the lock word read 0 and the reservation was gone by the store.
  - Without the kill store (L3) the fails rise to one per take, so they do not come from our kill.
  - [inferred from the fails, against handbook 8164] The sibling's stores to the lock's granule do clear the other thread's reservation on this core, at least nearly always. That is the mechanism the double-take hypothesis needed to fail, and here it works.
  - Whether it fails rarely is not shown: a rare failure on one core would show only as a missing fail, which no count here can see [inferred].
- [measured] **Layout:** with the lock alone in its granule (L4, Tiger's layout), there are fewer waits and fails than with the counter beside it (L1). Lost 0 either way.
- [unknown] Why L0c's overlaps (2.79 million) are so much higher than L0b's (1,234).

**What is left for the hypothesis:** a double take between the two threads of one core, which this test cannot see. To see it, the owner word (entry "K1", design only): each thread stores its PIR right after the take and checks it just before the release, with the broken-lock control on 4 + 5 first. One build (d22). Otherwise the hang's cause lies outside the take's lock word: the `tlbie` half, or something else (entry "T7", answer 3).

## 2026-12-11: K1 on `hw22` (d21): the control on one core is blind, so the series stopped after L0 as written; across two cores the control sees (07:24 to 07:28 by `date`)

The owner's words: "Yes" (06:24, in the lead's thread; desk log note owner 06:24). It answered the lead's question: "may I put hw22 on the stick, shut down for your eject press, and run the lock test on the spare threads with Tiger on one processor?" The lead passed it on; it covers this series only, not `next7.sh`.

State [records]:
- The lead staged `hw22`, and the owner started it with the eject button at 07:23:11: a cache boot, one processor.
- system.log showed "Hang watch d21 (… lock test on)" and "Hang watch lock owner: … (8 of 8 patched; none left)". **The lock owner patch applied for the first time**, and Tiger ran on it through K1.
- The lead's HEALTH PASS 07:24:27.
- The desk was claimed by platform at 07:24 and released at 07:27:20.

The runner: `next8.sh K1` (`65550369`), started 07:25:07, exit 4 at 07:25:51 ("THE DETECTOR IS BLIND ( L0a-45control): L1 to L5 not run for the record"). Records: `session-baseline/2026-12-11/K1` and G5 `osx360-build/platform/records/2026-12-11/K1`.

| Test | PIRs | Takes per thread | Counter | Lost | Inside | Waits | Fails | Time base (s at 49.875 MHz) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| L0a (0x180430), lock broken | 4 + 5, one core | 16,777,216 | 33,554,432 | **0** | 0 + 0 | 132,389 / 331,998 | 0 / 0 | 302,864,850 / 304,888,009 (6.07 / 6.11) |
| L0b (0x180418), lock broken | 3 + 4, two cores | 16,777,216 | 27,498,705 | **6,055,727** (18 %) | 834 + 654 | 3,972,112 / 3,537,444 | 0 / 0 | 226,350,015 / 221,924,159 (4.54 / 4.45) |

- **Tiger:** S0 PASS (one processor, the lock test on, "none started"). O2 before: perl median 1.618 s (1.608 to 1.624). O2 during was not measured, because it falls in L1, which did not run. Fires 0 before and after. Mailboxes 0 and lock 0 after both runs. HEALTH PASS at 07:27:12 (`--no-gpu-suite`; XenosGPU is not loaded on `hw22`).
- The rates are taken from each slot's time-base stamps, at 49.875 MHz: the rate this log measured from the clock's drift (entries of 2026-12-10) [read]. With the lock broken, both threads together did 5.5 million takes per second on one core and 7.4 million on two.
- The time for a real-lock test here is not measured. On the G5 a real lock cost 1.3 to 1.9 times the control. That would make 2^28 per thread about 1.6 to 3.2 min per test here [estimate].

**Reading:**
- [measured] **On one core, the two threads' sections never overlapped, even with no lock.** 33.5 million takes gave no lost update and an inside count of 0. Only 0.8 % and 2 % of the takes found the lock word set.
- [measured] **Across two cores, they overlap all the time.** 18 % of the updates were lost, the inside word saw 1,488 overlaps, and 22 to 24 % of the takes found the lock set.
- [read, CBE handbook 18964 to 18966] A `sync` "blocks both threads until the sync instruction completes", and an `isync` "stalls both threads until all previous instructions complete". `eieio` and `tlbsync` do not stall threads.
- [inferred] Our loop has three such barriers per take: Tiger's `sync` before the `lwarx`, our `isync` after the take, and our `sync` in place of `ptesync`. They serialise the two threads of one core, so one thread's section runs out before the other's starts. **A lost-update detector of this design cannot see a double take on one core.** "0 lost" from L1, L3 or L4 would therefore say nothing, and the runner was right to stop.
- [inferred] Tiger's own section is `tlbie`, `eieio`, `tlbsync`, `ptesync`. Two of those do not stall the sibling (18964), so Tiger's section is less serialised than our stand-in. Whether two siblings can both win the `stwcx.` remains [unknown]; K1 neither shows nor excludes it.
- L0b says the instrument works across cores. L2 (PIR 3 + 4, the real lock, 2^27) would therefore be a valid measurement of double takes between two cores. It was not run, because the runner stops on any blind control.

**What could see a double take on one core** (design only, not built; the lead's call):
- **An owner word instead of the counter.** Right after the take, before the `isync`, the thread stores its PIR into a word of its own line. Just before the release, it reads the word back. A value that is not its own means another thread took the lock while it held it.
- This needs no overlap of the two sections, only that the second thread's take falls between the first thread's take and its release. When both win at once, both owner stores come before either thread's section ends [inferred].
- The control (lock broken, flag 0x4) must show mismatches on 4 + 5 before any real-lock result counts, exactly as L0 here.
- Cost: about 4 words in the section and one more slot count. One build (d22). A rerun of K1's order with the owner's words.
- **Without a new build:** L0b and L2 alone (`./next8.sh K2 27 "L0b-34control:0x180418 L2-34:0x18"`) would measure two cores now, on the owner's words.

## 2026-12-11: d21, test (C): Tiger's take of the TLB lock on the spare threads, on a lock of our own; `XH22.MKE` for `hw22`; criteria and run sheet (host lane, after the lead's order "Build d21 now, host lane only, one pass" after 05:29; built 05:40 to 05:51 by `date`; written before any run; nothing on the Xbox)

Marks: [read] = Tiger's code (`mach_kernel.tiger` `def99c6e`) or our source; [measured]; [inferred]; [unknown].

**What was built** (`387465c` on `platform/hw1-hangwatch`, XenonPlatform 0.0.5d21):
- `xenon_hw_lt.h`: the take loop, word for word Tiger's 64-bit take, wait and release at `hw_rem_map` (take 0x9d960 to 0x9d99c, wait 0x9da24 to 0x9da38) [read]. It differs only in:
  - the addresses (our lock, our counter, our kill word, in place of 0x5180 and 0x5300);
  - the four words in the lock's middle: `isync`, the counter update (`lwz`, `addi`, an `xor`/`or` pair that makes the store depend on the load, `stw`) and `sync`, where Tiger has `tlbie`, `eieio`, `tlbsync`, `ptesync`;
  - one count on the wait path and one on the `stwcx.` fail path.
  `isync` and `sync` stand where Tiger has barriers, so that a lost update cannot come from reordering alone.
- `xenon_hw_lt.c`: the kernel copy. Entry (medium priority `or 2,2,2`, as Tiger's threads), then blocks of 65536 takes. After each block the counts go to the thread's slot and the stop word is checked. At the end: the time base, `done`, the thread's own mailbox set to 0, and back into the release loop.
- It runs in real mode from the observer's code area (0x0810A000), the block at 0x0810E000 (0x500 bytes, in the unused RAM below the GPU heap at 0x08200000). It is started by the same mailbox dispatch as the observer (value 2) [read].
- Keys: `XenonHangWatchLockTestOn` (plist, bool) allows it. `XenonHangWatchLockTest` (set at run time, `xhwbeat locktest VALUE`) starts one run: bits 0 to 7 the PIRs (of 3, 4, 5, at least two), bit 8 no kill store, bit 9 the counter in its own line, bits 16 to 23 log2 of the takes per thread. The value 0 stops a run after the current block. `XenonHangWatchLockTestState` reports it (read through `ioreg`).
- It refuses:
  - while the observer is armed (both use the same code area), and the observer refuses while a test runs;
  - while Tiger runs on any of PIR 1 to 5;
  - while a test thread's mailbox is not 0.
  `XenonSMPReleaseThread` refuses to give a test thread to Tiger.
- The variants:
  - no kill: the wait's `stwcx.` to the kill word is copied as a `nop`;
  - own line: the counter in a cache line of its own, so the lock is alone in its line. That is how Tiger's 0x5180 sits: no other access touches 0x5181 to 0x51ff (entry "T7", answer 3) [read].
  Neither costs anything beyond one flag.
- Included: the lock owner matcher fix `76071af`, and `next7.sh`'s O3 now expects the PIRs in order (`0 1 2`).

**Checks on the host** [measured]:
- Two clean builds on the G5 are identical: `d98dd80c…`, 246,272 bytes, 0 warnings. 502 imports, the same list as d20.
- `xenon_hw_lt.o`: no relocations, 0x150 bytes. Every address comes from a load or from r3 plus a small offset, so 64-bit mode cannot widen one. `xenon_hw_obs.o` is byte-identical to d20's, and `obs-mode-check.py` passes (1557 instructions).
- `tools/host/hangwatch/lt-check.py` compares our words with Tiger's: PASS. Every shared word is identical, including `rldicl r23,r23,0,16`, `rlwinm r2,r21,28,29,31` and the kill `stwcx. r5,0,r5`. The four branches keep Tiger's opcode, BO and BI, so the hints `bne--` and `beq++` are Tiger's.
- `tools/host/hangwatch/xhw-lt-g5.c`, the same loop in user space on the G5 (two processors, 05:41, load 0.31): 2^24 takes per thread in all four arrangements (kill or not × counter in the lock's line or its own). **0 lost in all four**, with about 15.9 million waits per thread, 18 to 20 s each. So the loop itself counts right on a correct processor.
- Host test: PASS, 0 failures (section 13: every offset, the size, `xhw_lt_config`, the state text).
- `xhwbeat` d21 `558fcc06…` (10.4 SDK). `lt` reads all properties, because only a whole-entry read runs XenonPE's publish. The runner reads through `ioreg` in any case.

**Archives** (G5 `~/osx360-build/platform/hw22-mkext/`, `MD5SUMS` there; from `XRSN.MKE` `92025222…` by `repack_kext.py`; the other seven kexts' plists and binaries byte-identical to `XRSN.MKE` and to `XH21.MKE`):

| File | MD5 | What |
| --- | --- | --- |
| `XH22.MKE` | `a7bf39a99c78b30981c3a89a9e2a4c2c` | d21; plist = `Info.plist.hw21` + `XenonHangWatchLockTestOn` true; the lock owner key true (as `hw21`) |
| `XH22N.MKE` | `a2f25da76fda771dbf9051a997042c5e` | the same with `XenonHangWatchLockOwner` false |
| `Info.plist.hw22` / `.hw22n` | `7fce830c…` / `3d3d086c…` | |
| `xhwbeat-d21/xhwbeat` | `558fcc061f945ffa8c24886cda374e60` | to the Xbox as `~/xhwbeat-d21` |

The firmware entry `HW22.ELF` is the lead's.

**What the test does to Tiger's one processor** [inferred, measured by O2]:
- Tiger runs on PIR 0, which is core 0. The tests use core 1 (PIR 3) and core 2 (PIR 4, 5). No test thread shares a core with Tiger.
- What they share is the memory system. The lock's and the counter's lines move between the test threads at a high rate (on the G5, about 1.7 million takes per second per thread). That load lands on the shared cache and the bus. How much it slows Tiger is [unknown]; O2 measures it.
- The test writes only its block, its code area and the test threads' mailboxes. It reads nothing of Tiger's.
- A lock left at 1 (a lost release) would leave the test threads spinning in the wait. The stop word is read only between blocks, so they would not stop. Tiger would see only the load of a `lwz` spin [inferred]. That outcome would itself be a finding.

**Criteria** (written 05:51, before any run; each test is one `xhwbeat locktest`):
- **S0** (once): `hw.activecpu` 1; the boot's line "Hang watch d21 (… lock test on)"; the state "none started". With `XH22.MKE`, also the lock owner line, for the record.
- **I1, the arm:** within 1 s of the arm, `ioreg` shows "run R … each: running … | started".
- **I2, the end:** every thread "done 1", "mb 0", and the lock 0, within TMAX = 1200 s. A run stopped at TMAX keeps only whole blocks, so its takes are a multiple of 65536; its loss still counts.
- **I3, the counts:** each thread's takes = 2^28 (268,435,456), or the stopped count; waits > 0 on each thread, so the threads did collide.
- **The result:** lost = the sum of the takes − the counter. 0 means no double take in that many takes. Above 0 means double takes; each lost update needs at least one, so lost is a lower bound. Below 0 is an instrument fault.
- **O2:** perl's loop 5 times before L1 and 5 times during it. A median ratio of at most 1.05 counts as no measurable cost. Above that, the ratio is recorded; it is not a gate for the lock result.
- **Tiger:** `ssh` answers throughout. 30 s without an answer is a STOP: the desk note, nothing done to the Xbox, the lead told at once.
- **The G5 reference:** 0 lost in all four arrangements. PASS, above.

**The run sheet** (`session-baseline/2026-12-11/next8.sh`, MD5 `b3b99c9bed995aca4b444428873ca209`):
- Preconditions: the desk held by platform; `hw22` booted fresh on one processor; `~/xhwbeat-d21` on the Xbox.
- The command: `OWNER_WORDS='…' ./next8.sh K1` (2^28 each).
- The tests, in order:

| Test | Value | PIRs | Variant |
| --- | --- | --- | --- |
| L1-45 | 0x1C0030 | 4 + 5, one core | kill, counter in the lock's line |
| L2-34 | 0x1C0018 | 3 + 4, two cores | the same |
| L3-45nokill | 0x1C0130 | 4 + 5 | no kill store |
| L4-45ownline | 0x1C0230 | 4 + 5 | the lock alone in its line |
| L5-345 | 0x1C0038 | 3 + 4 + 5 | the pair plus a third on another core |

- How long a run takes on the Xenon is [unknown]. On the G5, 2^24 per thread took about 19 s, so 2^28 would take about 5 min there. TMAX bounds each test at 20 min; the whole series at most about 1 h 50 min.
- Dry runs with stubs [measured, 05:45 to 05:51]: all five PASS; a loss (shown as "lost 5 = DOUBLE TAKES" and in the desk note); a refused arm (series ended); a hang during an arm (STOP after 30 s, exit 3); the stop at TMAX (judged on whole blocks); O2 over 1.05 (marked OVER).
- Every start needs the owner's own words: the staging, the boot and the series. The test runs code on the spare threads even with Tiger on one processor.

**How to read it:**

| L1 (4+5) | L2 (3+4) | Reading |
| --- | --- | --- |
| lost > 0 | 0 | Two threads of one core can both win Tiger's take in real mode. That is the first half of the lead's chain; the `tlbie` half is not tested. |
| 0 | 0 | No double take in 2 × 2^28 takes. The hang then needs the `tlbie` half or another cause; next would be (B), the check at the release. |
| lost > 0 | lost > 0 | Not a sibling effect: the real-mode reservation itself [inferred]. |

- L3 and L4 against L1 say which part matters: the kill store, or a store into the lock's line inside the lock.
- L5 is the chain's three-party shape without `tlbie`.

**The smallest change to Tiger's take, if one core loses and two cores do not** (design only, not built):
1. **If L3 (no kill) is clean and L1 is not:** replace the wait's kill `stwcx. r5,0,r5` (0x7CA0292D) with a `nop`, at the four 64-bit take places' waits (`hw_rem_map`'s is at 0x9da28 [read]; the other three are found the same way by the matcher). One word each, through the existing patcher, behind a key of its own.
   - Without the kill, a waiting thread keeps the reservation from its failed `lwarx`. Its next attempt starts with a new `lwarx`, so the take stays correct [inferred].
   - The test that shows the fix works is L3 itself. A rerun of the series with three of Tiger's processors would show whether it closes the hang.
2. **If L3 loses as well:** no one-word change closes it. The smallest change I see:
   - after the winning `stwcx.`: a `sync`, a load of the lock word, and a compare with the thread's own value. The lock owner patch already makes that value the thread's `per_proc` instead of 1. A mismatch goes back to the wait.
   - That needs room the take place does not have: step 5's out-of-line stubs in real-mode memory (open since the d20 entry).
   - It narrows the double take; whether it closes it depends on store visibility between siblings, which is [unknown]. It would be tested first as a fourth flag in test (C).
   - The fallback with no code change: one Tiger thread per core (PIR 0, 2, 4 passed 480 min).

**The lock owner key** (the lead's call with the owner): I would keep it on in `hw22` (`XH22.MKE`). Tiger stays on one processor for this test, so the patch gets real exposure, with O4's "8 of 8 patched", at no risk to the lock test, and the next sitting with three processors then has it proven on one. `XH22N.MKE` is the same build without it.

### The lead's two messages after the build (host lane, 05:52 to 05:55 by `date`; nothing on the Xbox)

Marks: [read] = Tiger's code (`otool -tv` and `nm -n` of `mach_kernel.tiger` `def99c6e` on the G5), our source, or the CBE Handbook v1.1 as text (`session-baseline/2026-12-11-cbe-handbook-text/handbook.txt`, line numbers below). For the Xenon, every handbook line is [inferred].

- **The lead's decision** (lock owner key true in `hw22`) is how `XH22.MKE` is built. `next8.sh`'s S0 now says either "8 of 8 patched" or "NOT 8 of 8 (the test runs anyway)", and the series runs in both cases. Dry-run both ways; MD5 now `435b3d2e5ff55e2eef5d35be7dbdfb78`.
- **`next7.sh`** (the three-processor run, separate, with its own `OWNER_WORDS`): its recorder now expects the boot line "Hang watch d21 (" (`HWLINE` sets another). Dry run: O3 PASS with "pirs 0 1 2". MD5 `ff3f918ddec687a26df4d1baf78966bf`.
- **What lies in Tiger's granule 0x5180 to 0x51FF** (128 bytes, handbook 34357 to 34358):
  - No symbol: `_saveanchor` is at 0x5100, and the next symbol is `_dgWork` at 0x5200 [read, `nm -n`].
  - Base-0 accesses: only `stw rX,0x5180(0)`, at nine places [read].
  - Base-register accesses: nine `li rX,0x5180`, each followed by `lwarx`/`stwcx.` through that register [read].
  - 50 other words have a displacement of 0x5180 to 0x51FF from a base register. The three I read are `lis r2,0x37` pairs: kernel data at 0x3751xx, not low memory [read]. The other 47 are [unknown], most likely the same kind.
  - So, as far as Tiger's code shows, the lock word is alone in its granule, at offset 0. Whether the firmware or a device writes there is [unknown].
- **A ninth take place, outside the matcher's eight** [read]:
  - It is in `cacheInit`, at 0xaf73c (take) to 0xaf79c (release). It flushes the whole TLB (`tlbie` 0x80 or 0x400 times, then `tlbsync` and `ptesync`) and stores **0x80 or 0x400** into the lock, not 1.
  - Its wait is a plain `lwarx` spin: no kill store, no `rldicl`.
  - It is called from `__start` (each processor's start), `ml_enable_cache_level`, `ml_ppc_do_sleep`, `diagCall`, and the CHUD code after `chudxnu_per_proc_free` (named by the nearest symbol).
  - In T6b and T7 the stuck word was 1, so the holder there was not `cacheInit` [inferred from the measured value]. The lock owner patch does not touch this place. It does run when PIR 1 and 2 start [inferred].
- **Our lock's place:** 0x0810E080, offset 0 in its 128-byte granule, like 0x5180 [read: `XHW_LT_O_LINE` 0x080 in a block at 0x0810E000]. The kill word 0x0810E180 is in a granule of its own, as 0x5300 is apart from 0x5180.
  - L4 (counter in its own line) is Tiger's arrangement exactly: the lock alone in its granule. L1 to L3 and L5 add the holder's counter store to the lock's granule, which is harsher.
  - A Tiger-faithful pair on its own is `./next8.sh NAME 28 "L4-45ownline:0x230 L6-34ownline:0x218"`.
- **What the handbook says about this test** [read for the CBE]:
  - What clears a reservation (34414 to 34438): the holder's next `lwarx`, or **any** `stwcx.` by the holder "regardless of whether its address matches". Or "some other processor element" storing to the granule.
  - The list speaks of processor elements. A PPE with its two threads is one processor element. What one thread's store does to its sibling's reservation is not in that list.
  - 8164 to 8166: the L2 keeps "two reservation bits (one per thread)", and the snoop "is not a thread-based comparison". That leaves open whether a store by one thread clears the other thread's reservation in the same core [unknown]. Test (C) on 4+5 measures exactly that.
  - 18964 to 18966: a `sync` blocks both threads until it completes. Our loop has Tiger's two: the `sync` before the `lwarx`, and the `sync` standing for `ptesync`. So on 4+5 each thread's `sync` stalls its sibling, as on Tiger's core 0.
  - The lead's reading of 5441 to 5510 (RMI set, so real-mode accesses to RAM are cached) is not re-checked here. If it holds, it removes "real mode is uncached" from the explanations of entry "T7" (answer 3a).

### The control and the inside word (the lead's request after 05:56; host lane, 05:57 to 06:07 by `date`; written before any run; nothing on the Xbox)

**Why:** as first built, "0 lost" could not be told from a detector that is blind on this chip. After a double take, the two sections start about four instructions apart, and each passes its own `isync`, which stalls both threads (handbook 18964). The counter's load-to-store window is five instructions. Whether two such windows overlap on the Xenon is [unknown].

**What was added** (`9135713` on `platform/hw1-hangwatch`; still 0.0.5d21, `XenonHangWatchLockTest` as before):
- **The control, flag 0x4** (`XHW_LT_F_BROKEN`): the arm copies the take's `stwcx. r5,0,r9` (`_xhw_lt_take`, 0x7CA0492D) as `stw r5,0(r9)` (0x90A90000). CR0 still holds `or.`'s "free", so the flow is unchanged, and two threads that both read 0 both enter. The arm checks the word before copying and reads it back after.
- **The inside word** at the counter + 4. Each take loads it and counts it if not 0 (`addic`/`addze` into r11, the slot's `inside` at 0x2C), stores 1, does the counter's work, then stores 0 before the `sync` and the release. Any two sections that overlap can show here, not only two load-to-store windows. On a correct processor it stays 0: the release follows a `sync`, and the next holder's load follows its `isync` [inferred; measured on the G5 below].
- The commit also carries `xhwbeat`'s `lt` read of the whole entry; `xhwbeat-d21` `558fcc06` was built from it.

**Checks** [measured]:
- Two clean G5 builds are identical: `7b1cd8999ecbfdf7401548c6ac723284`, 247,104 bytes, 0 warnings. 502 imports, the same as d20. `xenon_hw_lt.o` has no relocations; `xenon_hw_obs.o` is unchanged (`aebf0c45`).
- `lt-check.py` at the new offsets: PASS. Every shared word is still Tiger's (the take at 0x84, the kill at 0xe4). The inside word's seven words stand among ours, between `isync` and `sync`.
- The host test passes with 0 failures. It now also checks the three patched words' encodings, the control's config and the state text.

**The G5 with the same loop** (`xhw-lt-g5`, 2^24 per thread, two processors, 06:00, load 0.15) [measured]:

| Arrangement | Lost | Inside | Time |
| --- | --- | --- | --- |
| kill, counter in the lock's line | 0 | 0 + 0 | 18.18 s |
| kill, own line | 0 | 0 + 0 | 19.01 s |
| no kill, lock's line | 0 | 0 + 0 | 18.24 s |
| no kill, own line | 0 | 0 + 0 | 20.80 s |
| **control**, lock's line | **5,530,159** | 25 + 25 | 14.59 s |
| **control**, own line | **24,467** | 23 + 24 | 10.56 s |

- So the detector works on two real processors.
- On the G5, the counter is by far the stronger detector: the inside word saw fewer than 50 overlaps where the counter lost thousands to millions. A store waits in its queue before the other processor can see it, and that hides the inside word as it hides the counter [inferred].
- How the Xenon's sibling threads behave here is what L0a measures.

**How long it takes:**
- On the G5 one test of 2^24 per thread took 18 to 21 s. So 2^27 would take about 2.5 to 2.8 min, and 2^28 about 4.9 to 5.5 min there [extrapolated ×8 and ×16].
- The Xenon's rate is [unknown]. The runner logs each test's seconds (to the 10 s poll), so L0a gives the first measured rate.
- At 2^28, the five tests alone would take about 25 to 28 min at the G5's rate: over the lead's 30 min with the control and the reads, if the Xenon is any slower. **So L1 to L5 now run at 2^27.** That is about 14 min at the G5's rate.
- TMAX caps each test at 300 s and each control at 120 s, so the series takes at most about 29 min plus the reads. A test stopped at TMAX keeps its whole blocks, and its loss still counts.

**Criteria added before any run** (to those of the entry above):
- **L0a** (`0x180430`, PIR 4 + 5) and **L0b** (`0x180418`, PIR 3 + 4): the lock broken, 2^24 per thread, run first.
  - Each must lose updates (lost > 0, "control SEES"). The inside count is recorded.
  - If either shows lost 0, or does not finish, the detector is blind here. L1 to L5 are not run for the record: the runner says so, notes it on the desk and exits 4.
- **L1 to L5:** 2^27 per thread (I3: each thread's takes = 134,217,728, or a stopped count). A double take is lost > 0 **or** inside > 0.
- The rest as above: S0, I1, I2, O2 (now during L1, not during a control), Tiger answering throughout.

**The runner:** `session-baseline/2026-12-11/next8.sh`, MD5 `65550369f159c34e36a85e9ba8eadac5`.
- Command: `OWNER_WORDS='…' ./next8.sh K1`. Order: L0a, L0b, then L1 to L5.
- Dry runs [measured, 06:04 to 06:06]: all pass; a blind control (L0b, exit 4, L1 to L5 not run); a loss in L2 ("lost 5 inside 2 = DOUBLE TAKES"); a hang during L1 (STOP, exit 3); every test stopped at TMAX.

**Archives** (G5 `~/osx360-build/platform/hw22-mkext/`, `MD5SUMS` there; the first d21 archives, without the control, moved to `superseded-0544/`):
- `XH22.MKE` `f4bc60241d752f36a73dcf03e5ad706d`, 501,888 bytes, the lock owner key on;
- `XH22N.MKE` `91fbab61f94f81db69042c8e7308a60b`, the key off;
- the plists unchanged (`7fce830c` / `3d3d086c`);
- the other seven kexts byte-identical to `XRSN.MKE`.

## 2026-12-11: T7 on `hw21` (d20): PIR 0, 1, 2 under the storm hung after about 14.7 minutes; the observer saw all three before; the lock owner's patch refused all eight places because of a bug of mine (fixed, not built)

The owner's words: "Let's go" (04:51, in the lead's thread, to the lead's question of 2026-12-10 22:08). The lead passed them on; they cover T7 only. The lead staged `hw21`, and the owner started it with the eject button at 04:54:39 (a cache boot, one processor). I claimed the desk with quiet=yes at 04:56. The runner was `next7.sh` (`91b5f926…`, with `O4_GATE=0`: O4 recorded and not judged, as the lead decided). The records are in `session-baseline/2026-12-10-evening/T7` and on the G5 in `osx360-build/platform/records/2026-12-11/T7`. Times are from the runner and `date`.

| Criterion | Result |
| --- | --- |
| O4 | not judged. Published: "(0 of 8 patched; 0x9d4b4 0x9d82c 0x9d974 0x9dc18 0xa0170 0xa0350 0xa2ca8 0xa2dac)". Tiger's TLB path was unchanged, so Tiger here is the same as in T1 to T6b |
| O1 (04:59:06) | PASS. Passes 33 to 47 in 2 s (+14), rate 1,677,725, frozen 0, full 1. 4 words, all with addresses: L 0x5180, 0x003e1200, 0x003e11e0, 0x003e0830, each the same physical address as virtual. 3 slots, phase `w`, PIRs `0 - -`, slot 0's d +762 |
| O2 | PASS. Median 1.63 s before, 1.68 s after, ratio 1.032 |
| H6 | PASS. PIR 0 drew 3.22 ms a second |
| O3 (05:01:46) | FAIL as written, but only on the order I predicted. Slot 0 is PIR 0, slot 1 PIR 1, slot 2 PIR 2, each d rising (+609, +576, +609 in 2 s), passes +15, L 0, h `-` |
| The run | "3 RUNNING" 05:01:39. Last ping 05:16:20, last burst B479 at 05:16:16, last recorder line 05:16:17 (`av=3`), STOP 05:16:49. About 14.7 min with three running, 477 bursts |

- **The order of the slots** [measured]: with `r3-start` "2 1", PIR 2 started first: its d was higher in both O3 reads (2311 vs 1241). Yet it sits in slot 2. So the logical number follows the PIR here, not the start order. The d20 entry's [inferred] "slot 1 is PIR 2" was wrong, and O3's PIR check should expect `0 1 2`.
- **Before the stop** [measured, `run.log` SUMMARY]: ping replies never more than 0.2 s apart; stalls 0; KW 2007 reads, 1 not 0. The hang came all at once, as in T1 to T6b.
- **Why the patch refused** [measured on the PC]:
  - `lockSiteMatches` marked "no lwarx found" with `lw = -1`. A real hit is an offset from -1 to -16, so `if (lw < 0)` refused every place.
  - Compiled on the host and run on the words of `mach_kernel.tiger` (`def99c6e`, `otool -t` on the G5): the old code refuses all eight. With `lw = 0` and `lw == 0`, it matches exactly the eight (r5 r2 r5 r2 r0 r0 r0 r0) and none of the other 18 `li rD,1` words in 0x9d000 to 0xa2fff.
  - The fix is `76071af` on `platform/hw1-hangwatch`. It is not built, and it has no hardware test.
  - The d20 entry's host test did not cover this function. The proof table in that entry stands; only the check that guarded the patch was wrong.
- **The photos:** one photo, taken after the observer's counter stood. Its text came through the lead; it is read below.

### T7's photo: the lead's four questions (host lane, 05:21 to 05:27 by `date`; the photo's text from the lead, desk note owner 05:21; nothing on the Xbox)

Marks: [read] = Tiger's code (`otool -tv`, `nm -n` and `otool -d` of `mach_kernel.tiger` `def99c6e…` on the G5) or our source; [inferred]; [unknown].

**1. The kernel samples and `s`/`k`.** In each slot the newest sample is on the left. The ring takes one sample at each decrementer of that processor (`xenon_hw.c` line 19) [read]. So the five samples cover that processor's last five decrementers before its `d` stood.

| Slot (PIR) | Samples, newest first [read: symbols] |
| --- | --- |
| 0 (0) | user; `ml_set_interrupts_enabled` +0x70 (the `isync` after its `mtmsr`); user; user; user |
| 1 (1) | `vm_page_lookup` +0xe4; `strcmp` +0xc; `mutex_try` +0x8; `hw_rem_map` +0x77c (the `isync` after `mtmsrd r17` at the end of the 64-bit path, just before `b 0x9d640`); `mutex_lock` +0x24 |
| 2 (2) | `tws_traverse_object_hash_list` +0x144; `tws_traverse_address_hash_list` +0x104; user; `copyinmsg` +0xb0; user |

- Two samples sit on the `isync` right after a `mtmsr`/`mtmsrd`: `ml_set_interrupts_enabled` +0x70 and `hw_rem_map` +0x77c. That is where a decrementer that waited while interrupts were off is taken [inferred]. PIR 1's means it had just left `hw_rem_map`'s interrupts-off section, which contains the take and the release of 0x5180, about four decrementers before its last [inferred].
- The live row shows older samples than the observer's rows. Tiger's PIR 0 draws the live row at its checks (1.35 s), but the observer read the rings until it stopped [inferred: `d` stood from 0x16f5 in all three].
- **`s` (per_proc +0x80)** [read: `cpu_signal` 0x93844, `cpu_signal_handler` 0x939d8]:
  - The sender locks the word with `hw_lock_mbits`. It then stores the kind at +0x84 and the parameters at +0x88 and +0x8c, runs `sync`, and stores the sender's `cpu_number` | 0xC0000000 | 0x400.
  - The handler reads the four words, runs `isync`, and stores the word ANDed with 0x1FFF00FF. That clears busy, pass, ack and the function and keeps the sender's number. Only then does it act on the kind.
  - So `s` 0x00000001 means: the last signal to this processor came from cpu 1, and the handler has taken it. A signal waiting for its handler would read 0xC00004nn.
  - **No signal is pending** in the photo: slots 0 and 2 read 1, slot 1 reads 0.
  - Slots 0 and 2 changed in the stop pass 0x16f5. So cpu 1 signalled cpu 0 and cpu 2 within that pass (or the one before it), and both took the signal. Slot 1 last took one from cpu 0, in 0x16f2.
- **`k` (+0x84)** is 0 on all three [read]. The handler's table (0x93a84) sends kind 0 to: count at per_proc +0x990, then a tail call of `ast_check` (0x25388). So every last signal was an AST check. The stop-pass signals were kind 0 too: +0x84 is written with every signal, and `k` did not change in 0x16f5.
  - Tiger sends no signal for a TLB invalidation in `hw_rem_map`; it uses broadcast `tlbie` under the lock [read: no `bl` to `cpu_signal` there].
- **`i`** last changed in 0x16ef on all three, 6 passes (about 1 s) before the stop. None of the three ran our idle loop in the last second [inferred].

**2. What phase `w` means** [read: `xhw_obs_main`, `obs_phase`, `obs_glyph` in `xenon_hw_obs.c`].

Between the `w` and the next change on the screen, the observer runs:
1. the end of `obs_phase('w')`: one `sync`. Each row pair of `w` was already pushed by its own `dcbf`, so `w` can be visible before this `sync` completes;
2. three loads from its own block: `stop`, `interval`, `frozen_limit`;
3. the wait: `mftb` in a loop, in registers only. It ends after 2^23 ticks, or after `frozen_limit` equal reads, when it counts as frozen;
4. `obs_phase('a')`: one store (`phase`), then the glyph. For each of the 16 rows: one font load from the block's copy and 8 frame-buffer stores. After each row pair: one `dcbf`. Then a `sync`.

- **`a` and `w` share their first rows.** In Tiger's `iso_font` (0x36e51c), `a` is 00 00 00 00 00 3e 60 7e 63 63 73 6e 00 00 00 00, and `w` is 00 00 00 00 00 63 6b 6b 6b 3e 36 36 00 00 00 00 [read: `otool -d`]. Rows 0 to 4 are 0 in both, so the first two row pairs of `a` change nothing on the screen. The first visible difference is the line of rows 4 and 5, after its `dcbf`.
- **A standing `w` excludes:** the next pass's steps `a` to `d` (no read of Tiger's memory, per_procs or rings), and `a`'s draw from rows 4 and 5 on.
- **It does not exclude:**
  - the `sync`;
  - the loads from the block;
  - the `mftb` loop;
  - the `phase` store;
  - `a`'s first 4 font loads, 32 frame-buffer stores and 2 `dcbf`;
  - the stores of rows 4 and 5 before their `dcbf`.
- **A standing time base alone does not explain it.** The wait would have ended as frozen, and the next pass would have run: `n` rising, `f` counting [read]. `f` is 00 and `n` stands. Something of the above that never completes does explain it: an `mftb`, a load, a store, a `dcbf` or a `sync` [inferred]. Which one is [unknown].
- **A check on the photo, for the owner or the lead:** in row 5 of the phase cell, `w` has two pixel pairs at the edges (0x63) and `a` a bar of five (0x3e). If the cell's row 5 shows a bar, the stop came after that `dcbf`, inside `a`'s draw.
- **The observer's own stop:** 60.1 s after Tiger's stop pass; in T6b, 66.1 s [measured]. Why about a minute both times is [unknown].
- **To narrow it next time** (not built): phase glyphs that differ from the first row on (a filled block per step), and one more cell drawn right after the wait.

**3. The lead's hypothesis (a double take by the two threads of one core)** [checked against the code; not believed or rejected].

- **The chain it needs** [inferred]:
  1. siblings A and B both win `lwarx`/`stwcx.`;
  2. A releases (stores 0) while B is still between `tlbie` and `ptesync`;
  3. processor C on another core then takes the lock;
  4. B's and C's `tlbie`/`tlbsync` sequences overlap across cores.
  The pair alone has no C. Three cores have no siblings. All three results follow. Other causes would give the same three results, for example a thread whose state blocks its sibling's or another core's `tlbsync` (entry "d20", section 5).
- **What is ordinary in Tiger's take** [read]: the same `sync; lwarx; …; stwcx.; bne` pattern, and the same reservation kill in the wait (`li rX,0x5300; stwcx. rX,0,rX`), appear at 44 places. They include the lock routines' patch sites (`slck`, `stlck`, `rwtl*`), `fpu_switch`, `vec_switch` and `switchSegs`. No other base-0 access touches 0x5181 to 0x51ff; only the releases at 0x5180 do (base-register accesses are not excluded).
- **What is different about this lock:**
  - (a) It is taken and released with data translation off. Tiger's other locks run translated [read]. What storage attributes real-mode data accesses have on this processor, and whether a reservation behaves the same there, is [unknown].
  - (b) It is the only lock whose critical section talks to the other cores (`tlbie`, `tlbsync`). A double take of a mutex corrupts data, which would show as panics. A double take of this one would only let two invalidations overlap [inferred].
  - Against a general fault in the siblings' reservations: PIR 0 and 1 alone passed 120 min (and 20 min under the storm) with Tiger's mutexes and atomics on both threads [measured, `lead.md`]. So a general fault is unlikely, and (a) is what remains [inferred].
- **What decides it** (to read, not from memory): IBM's Book II on when a reservation is lost, in particular a store by another processor to the granule, and whether two threads of one core count as two processors there. The CBE Handbook's PPE chapters on reservations with two threads and on real-mode storage attributes. The Xenon is not the PPE [unknown: how close].
- **Three cheap tests:**
  - **(A) A user-space counter test** (the lead's first):
    - Two threads, a `lwarx`/`stwcx.` lock over a plain counter, plus an atomic counter. Run on PIR 0+1, then on PIR 0+2, under Tiger.
    - It runs translated, so it tests only the general sibling fault that the pair-alone runs already argue against, not (a).
    - Tiger 10.4 cannot pin a thread to a processor [unknown: I know of no such call before 10.5]. With two processors and two busy threads, both run most of the time.
    - Cost: about an hour on the G5, minutes per run. Two runs with two Tiger processors, each on the owner's words.
  - **(B) A check at the release** (with the fixed lock owner patch):
    - At the four 64-bit releases, compare the word with the releaser's own SPRG0 before storing 0. Count the mismatches and keep the first pair of names in the hang record.
    - It is direct and under the real load. It needs step 5's out-of-line stubs, and so the open point of free memory reachable with translation off.
    - Cost: one host-lane block, then a sitting with three processors. It changes more of Tiger's TLB path.
  - **(C) My proposal: the same take, in real mode, on the threads Tiger does not run:**
    - Copy Tiger's exact take, wait and release sequence into observer-style code, on a word of its own in the unused RAM (not 0x5180).
    - Run it on PIR 4+5 (core 2's two threads), then on PIR 3+4 (two cores), and later on PIR 4+5+3 (the pair plus a third), with the observer not armed. Each thread takes the lock N times and increments a plain counter inside it. A lost update is a double take.
    - Tiger stays on one processor, and its TLB path is untouched.
    - It tests (a) and the siblings together, at a far higher collision rate than Tiger's. It does not test the `tlbie` half.
    - Cost: about half of d19's observer work (the mailbox start exists: a second dispatch value, results through `ioreg`). One build, d21, which also carries the matcher fix and O3 expecting `0 1 2`. Runs of minutes. The owner's words are needed for running code on spare threads, even with Tiger on one processor.
- **Which I would build:** (C) first. If it shows no double take, (B) next. (A) adds little after the pair-alone passes. Not built.

**4.** The matcher fix is `76071af` (above). No build until the lead names the next profile.

## 2026-12-10: d20, the observer repaired and the lock's holder named; `XH21.MKE` for `hw21`; the sitting's criteria and run sheet (host lane, after the lead's message of 21:42 to 22:03 by `date`; written before any run; the owner's 19:58 order "build the proposed observer" covers the repair, through the lead; nothing done to the Xbox)

Marks: [read] = in our source, or Tiger's code (`otool -tv` of `mach_kernel.tiger` `def99c6e…` on the G5; the disassembly stays there); [measured] = on the G5 or the PC; [inferred]; [unknown].

**What exists:**
- **Commit** `9c45116` on `platform/hw1-hangwatch` (pushed): XenonPlatform 0.0.5d20. No `shared:` commit: `XenonPE_GPU.cpp` is unchanged; the band copy asks `xhw_keep_span`, which now keeps four rows.
- **The build** [measured]:
  - two clean G5 builds (`~/osx360-build/platform/d20`, `d20b`) are identical: `f8b6028bab13f60d54e7ad5f5385fb57`, 232,828 bytes, 0 warnings;
  - `xenon_hw_obs.o` has no relocations. `xhw_obs_main` is 6,228 bytes (the copy's limit is 8,176);
  - `obs-mode-check.py` over the whole copied code (end 0x1854): PASS, 1,557 instructions;
  - the undefined symbols are the same 502 as d19's, and so as d18's;
  - the block fits 8 KiB by a compile-time check;
  - host test `xhw_test.c`: PASS, 0 failures, 0 warnings.
- **The archive** (G5 `~/osx360-build/platform/hw21-mkext/`, `MD5SUMS`) [measured]:
  - `XH21.MKE` `c979be92dce0a16886df423752686daa`, 496,416 bytes (inside 479,840 to 556,288);
  - composed from `XRSN.MKE` (`92025222…`) with `repack_kext.py`, only XenonPlatform replaced; the other 7 kexts' plists and binaries are byte-identical;
  - the plist `Info.plist.hw21` `99c3817f…` is `Info.plist.hw20` plus `XenonHangWatchLockOwner` true. The observer stays PIR 4.
- **`xhwbeat`:** d19's (`4c4103f6…`). d20 reads the same property `XenonHangWatchObserve`.
- **The runner:** `session-baseline/2026-12-10-evening/next7.sh` (`ae0952f8…`), dry-run with stubs: a hang, the time up, O4 FAIL (no arm), O2 FAIL, no `OWNER_WORDS`.
- **Not done:** Tiger's checks (C1). They need the Xbox.

### 1. The repairs (the lead's steps 1 to 3)

- **The names at boot** [read]: `setupHangWatch` resolves the three names with the hook's symbols, before the jettison. The arm now walks no symbol table.
  - XenonPlatform's other symbol walks are at boot or in `xe_pmapflush` (`XenonPE_Patcher.cpp` 813 to 817; when that runs was not checked). None is on the arm's path.
- **The live row** [read, host test]:
  - `xhw_live_top(y0)` = the status row's top − 16. `XenonPE_Panic.cpp` draws the live row there.
  - `xhw_obs_rows` puts the observer's rows above it.
  - At 720p: rows 608, 624, 640, 656; live row 672; status row 688; the keep span 608 to 704. The same relation holds at 1080p.
  - The test checks that no row lies on another. d19's defect (the live row at the keep span's top) would fail it.
- **All three processors, without a re-arm** [read; host test]:
  - The arm fills logical slots 0 to 2 whether they run yet or not. Every address is fixed:
    - `xhw.pir_of[i]`;
    - `xhw_cpus[i].ticks` and the samples;
    - `xhw_marks[p].idle_count` for each PIR;
    - the entry `PerProcTable[i]`.
  - Each pass the observer reads the slot's PIR and its `PerProcTable` entry:
    - +4 is the low word of `ppe_paddr`, the per_proc's page (`cpu_per_proc_register` 0x93390: `pmap_find_phys` « 12 stored at +0 and +4) [read];
    - +0xC is `ppe_vaddr` [read];
    - the per_proc's physical address = the page + the virtual address's low 12 bits. That assumes the per_proc lies inside one page [inferred].
  - Each row shows:
    - `s` (+0x80);
    - `k` (+0x84), the SIGP kind: `cpu_signal` stores its second argument there (`or r29,r4,r4` … `stw r29,0x84(r31)`), and the handler branches on it (0 to 4) [read];
    - the five latest samples.
  - A slot not yet known shows `-` and is picked up when its PIR and per_proc appear (host test).
  - Logical numbers follow registration (`cpu_per_proc_register` stores the table's count as `cpu_number`) [read]. So with `r3-start` "2 1", slot 1 is PIR 2 and slot 2 is PIR 1 [inferred].
- **The arm with three running:** the code still allows it (the re-arm remains), but it is no longer needed and the run sheet does not use it. d20 is armed once, on one processor. O3 only reads.
- **O1 and O3 through `ioreg`:** the new property `XenonHangWatchObserverSeen` is read from the observer's block at each registry read:
  - its passes and phase;
  - the lock word and its holder;
  - per slot: the PIR, `d`, `s` and `k`.
  - `xhwbeat`'s own print is no longer judged.

### 2. The phase cells

- **Where:** row 0, column 122 (label `p` at 120).
- **How:** before each step the observer draws the step's letter and runs `sync`:
  - `w` — the stop check (one load from its own block) and the wait (`mftb` in registers only);
  - `a` — the words;
  - `b` — the slots' PIR, `PerProcTable` entries, `d`, `i`, `s`, `k`;
  - `c` — the samples;
  - `d` — the drawing (font loads from its own copy, frame-buffer stores, `dcbf`, the last `sync`).
  - `d` is one letter more than the lead asked for. Without it, a stop in the drawing would read as `c`.
- **Cost:** five glyphs a pass: about 640 frame-buffer stores, 40 `dcbf` and 5 `sync` at 5.9 passes a second [read: sizes]. O2 measures it with the rest.
- **Reading a standing cell:**
  - `w`: the core or `mftb` stopped (or the load of its own `stop` word);
  - `a`, `b` or `c`: a load in that step never completed;
  - `d` with `n` of the new pass drawn: a later draw, `dcbf` or `sync`;
  - `d` with `n` not yet new: the first cells.
  - A visible cell means its own `sync` completed. If a flush stops, the cell keeps showing the step before.

### 3. Step 4: the holder's name in the lock word (key `XenonHangWatchLockOwner`, off by default, on in `hw21`)

**The eight take places** [read, every row]:
- the take is `li rB,0x5180` … `lwarx rD,0,rB`, `or. rD,rD,rD`, **`li rD,1`**, `bne` (to the wait), `stwcx. rD,0,rB`;
- the release is `li rZ,0` and `stw rZ,0x5180(0)`, with no write to rZ in between.

| # | `li rD,1` | Function, path | rD | Release (stores 0) | rD after the `stwcx.` |
| --- | --- | --- | --- | --- | --- |
| 1 | 0x9d4b4 | `hw_rem_map`, 32-bit | r5 | `li r0,0` 0x9d4dc, `stw` 0x9d4e4 | not read up to the return (below) |
| 2 | 0x9d82c | `hw_rem_map`, 32-bit, block | r2 | `li r2,0` 0x9d850, `stw` 0x9d868 | `li r2,0` 0x9d850 before any read |
| 3 | 0x9d974 | `hw_rem_map`, 64-bit | r5 | `li r0,0` 0x9d994, `stw` 0x9d99c | not read up to the return (below) |
| 4 | 0x9dc18 | `hw_rem_map`, 64-bit, block | r2 | `li r2,0` 0x9dc54, `stw` 0x9dc5c | `rldicr r2,…` 0x9dc28 writes it |
| 5 | 0xa0170 | `handlePF`, 32-bit | r0 | `li r0,0` 0xa0190, `stw` 0xa01a8 | `rlwinm. r0,…` 0xa018c writes it |
| 6 | 0xa0350 | `handlePF`, 64-bit | r0 | `li r0,0` 0xa0370, `stw` 0xa0398 | `li r0,0` 0xa0370 before any read |
| 7 | 0xa2ca8 | `hw_protect_gv`, 32-bit | r0 | `li r0,0` 0xa2cbc, `stw` 0xa2cd4 | `rlwinm. r0,…` 0xa2cb8 writes it |
| 8 | 0xa2dac | `hw_protect_gv`, 64-bit | r0 | `li r0,0` 0xa2dc0, `stw` 0xa2dd4 | `li r0,0` 0xa2dc0 before any read |

- **r5 at 1 and 3** [read]:
  - No instruction of `hw_rem_map` reads r5 between the store and its return at 0x9d6ac. The 64-bit path joins the shared tail at 0x9d640; the next r5 write at 0x9dad0 is on another path.
  - The routines called on the way:
    - 0x9fb80, a loop on the mapping's busy count, reads r4 only;
    - `mapRemove` 0xa3680 writes r5 first, and so do its branch targets 0xa3c64 (no r5) and 0xa3710;
    - 0xa2fe0 and 0x9fac0 have no r5;
    - 0x9fa40, 0x9fae0, 0x9fb00 and 0x9fb20 write r5 before any read.
  - `hw_rem_map` has one caller, `mapping_remove` (the only `bl 0x9d300`). That is C code, where r5 does not survive a call [inferred from the calling convention].
- **Every reader tests only zero or nonzero** [read]:
  - every take place (nine, `cacheInit` included) tests with `or.` and `bne`;
  - the four 64-bit waits spin on `lwz; or.; beq++`;
  - no other instruction names 0x5180. The other hits of the constant are other things: `iptime` and `key_randomfill` `ori`; `krpc_call` `lis 0x32` + `addi 0x5180` = 0x00325180; `kernel_sysctl` offsets from r31;
  - the users of the base 0x5100 (`save_*`) use no offset 0x80;
  - a reader that computes 0x5180 some other way is not excluded [unknown], as before.
- **The value is nonzero** [read + inferred]: `mfsprg rD,0` gives SPRG0. `handlePF` (`mfspr r4,sprg0`, then `lwz r7,0x8fc(r4)`) and `mapRemove` use SPRG0 as the per_proc's base, so it is nonzero while Tiger runs.
- **The encoding** [read]: `mfsprg rD,0` = 0x7C1042A6 | rD « 21. Tiger's own `mfspr r4,sprg0` at 0xa0140 is 0x7C9042A6.
- **Whether SPRG0 holds the per_proc's physical or virtual address** is [unknown]. The observer matches both: `p` or `v` after the PIR. For cpu 0 both may be equal (`BootProcInfo` in V=R kernel memory) [inferred].
- **None of the eight is unproven, so all eight are patched.** The 32-bit four do not run on this machine (`pf64Bit`); they are patched by the same proof.
- **How it is applied** (`setupLockOwner`, at boot from `setupHangWatch`):
  - only when no PIR 1 to 5 runs Tiger, and only with the hang watch installed;
  - each place is checked word by word first: the `lwarx` within 16 words before it, the `or.` between, a branch and the `stwcx.` within 8 words after, `li rB,0x5180` within 24 before the `lwarx`, and the release within 48 after. A place that does not match is left alone and named;
  - it is written like the other kernel patches here (`ml_phys_write` through `pmap_extract`, interrupts off), then `dcbst`, `sync` and `invalidate_icache`, and read back through both the physical and the virtual address;
  - the result goes into `XenonHangWatchLockOwnerPatch` and `system.log` (`Hang watch lock owner: …`). The expected text is in O4.
- **The observer's row 0** shows `L` with the word in full (8 hex digits and the pass of its last change), then `h` and the holder:
  - its PIR and `p` or `v`;
  - `-` when free;
  - `?` for a value that is no slot's per_proc (`cacheInit`'s count, or Tiger's 1 at a place left unpatched).
- **Cost:** the same number of instructions. Whether `mfsprg` is slower than `li` on the Xenon is [unknown]. It changes what Tiger runs, slightly, so a hang's timing may differ; O2 measures the cost on one processor.

### 4. Step 5, a design only (not built): where the holder stands

- **What:** two marks, before `tlbsync` and before `ptesync`, at the four 64-bit places (3, 4, 6, 8; the 32-bit ones do not run here).
- **The mark is the lock word itself.** The holder owns it until the release, so no other word and no index register is needed:
  - before `tlbsync`: `mfsprg rS,0; ori rS,rS,1; stw rS,0x5180(0)`;
  - before `ptesync`: the same with `ori … 2`.
  - The word stays nonzero (still held for every reader) and the release still stores 0.
  - The observer reads `L & 3`: 0 = in `tlbie` or `eieio`, 1 = in `tlbsync`, 2 = in `ptesync`; `L & ~3` names the holder.
  - This needs the per_proc's low two bits to be 0 [inferred: page-aligned; the observer's `v` column on `hw21` will show the addresses].
- **The scratch register rS:** at 3 and 6, r0 (both set it to 0 for the release only after `ptesync`, so the stub ends with `li r0,0`); at 4, r2 (dead after the `tlbie` loop, set to 0 for the release); at 8, r0 [read: the sequences above]. Each choice is to be proved like the table above.
- **How:** the run `eieio` … `ptesync` (with the instructions interleaved there at 6: `or r7`, `rldimi r7` twice, `rldicl r2`, `xor r7`) moves into a stub, and its first word becomes `b stub`. The stub runs the run with the marks and branches back after the `ptesync`. Four stubs of about 10 to 14 words.
- **The open point:** the stubs must run with translation off. So they must lie in physical memory that a branch from 0x9d000 to 0xa3000 reaches (`b`: ±32 MiB; `ba`: below 64 MiB) and that nothing else uses. Our unused RAM at 0x08100000 is too far. Which low memory is free (the vector area, the end of the kernel's text page, or memory allocated below 32 MiB without a new import) is [unknown]. Finding it is the first task of step 5.
- **Cost:** per take, about 8 instructions and 2 more stores to the lock word's line, which the waiters are reading. Each store moves the line once more between cores. Invalidations come with every address space's teardown, so many under `fork-storm.sh`. O2-like timing would measure it.
- **Risk:** more of Tiger's TLB path changes than in step 4. A stub error shows at the first page unmapping (at boot). The key makes it a choice.
- **Estimate:** one host-lane block: the free-memory question, four stubs with their proofs, a host test of the stub words, the build.

### 5. What we do not know about `tlbsync` and `ptesync` on this processor, and where to read it

No source in the project says:
- what the Xenon's `tlbsync` waits for. Whether it waits for every core's and thread's answer to the broadcast `tlbie`, and whether one thread can wait without end because another thread (its own core's sibling, or another core's) does not answer: while it spins with interrupts off, or while it is itself in `tlbie`/`tlbsync`;
- whether `ptesync` waits for more than `tlbsync` already did;
- whether two `tlbie` sequences may overlap at all (Tiger's and Linux's global lock say they must not);
- whether a hardware thread's state can block another's `tlbie`.

Where to read it (public documentation and source only):
- IBM's *PowerPC Architecture Book III* (Operating Environment), the sections on `tlbie`, `tlbsync`, `ptesync` and TLB management;
- IBM's *Cell Broadband Engine Programming Handbook*, the PPE's chapters on the MMU and TLB invalidation in multithreaded operation. The PPE is the closest public relative of a Xenon core: two threads per core [inferred: not the same chip];
- Linux `arch/powerpc/mm/book3s64/hash_native.c` (the global `tlbie` lock and when it is skipped);
- xnu-792's `osfmk/ppc/hw_vm.s` at these places (the source of the code above, with its comments).

I have a web-reading tool but did not use it tonight, to stay inside the week's budget. The four are left for the lead.

### 6. Criteria for the sitting (written by 22:03, before any run)

- **C1, Tiger's checks** (the holder, before staging): `mkextunpack` of `XH21.MKE` lists 8 kexts and XenonPlatform's binary is `f8b6028b…`; `kextload -n -t -z` of it links without an unresolved symbol.
- **S0:** `hw21` starts.
  - `system.log` has `Hang watch d20 (` with `observer PIR 4`, the install line with `record mapped at 0x8104000`, and `Hang watch lock owner: 0x9d4b4 r5 0x9d82c r2 0x9d974 r5 0x9dc18 r2 0xa0170 r0 0xa0350 r0 0xa2ca8 r0 0xa2dac r0 (8 of 8 patched; none left)`.
  - `desk.sh state` names the boot kind.
  - SSH, WindowServer, Finder and Dock run: the patched TLB path has run thousands of times by then [inferred].
- **O4:** `XenonHangWatchLockOwnerPatch` has exactly that text (the runner, before anything else; a FAIL starts nothing, not even the arm).
- **H1, H3, H4, H5, H6:** as in T1 (`DLINE='Hang watch d20 ('`, `LIVE=1`).
- **O1, the arm on one processor:** `xhwbeat observe`, then two `ioreg` reads 2 s apart:
  - `pir 4 armed (0 again)`;
  - passes +10 to +18;
  - `rate` > 0, `frozen` 0, `full` ≥ 1;
  - four words with a physical address, three slots;
  - `XenonHangWatchObserverSeen`: a phase of `w a b c d`; slot 0 shows PIR 0 with `d` rising; slots 1 and 2 show `-`.
  - On the screen: four rows starting `o4`, the live row visible between them and the status row (the repair), and `h -` most of the time.
- **O2, the cost:** perl's loop 5 times before the arm and 5 after. The median after is at most 1.05 × the median before. It now includes the lock owner patch's cost only in both halves, so it does not measure it.
- **O3, after "3 RUNNING", reads only:** two reads 2 s apart of `XenonHangWatchObserverSeen`:
  - slots 0, 1, 2 show PIR 0, 2, 1;
  - each slot's `d` rises;
  - passes +10 to +18.
  - On the screen: three processor rows, each `d` green in turn.
- **The run:** T1's PIR 0, 2, 1 under `fork-storm.sh`, 20 min or a STOP.
- **The photos at a STOP:** nothing is done to the Xbox.
  - P1 within 1 min; P2 at least 30 s later; P3 when the owner sees the observer's `n` stand. Same framing.
  - The five rows above the status row must be readable: the observer's four and the live row.
- **The instrument passes** if O1 to O4 pass and the photos read as d19's (a), (b) or (c) [entry "d19"]. In addition:
  - `h` shows a PIR, `-` or `?`;
  - the phase cell is readable.
  - (d) is a FAIL. No STOP in 20 min is no result on the hang.

### 7. Run sheet (one sitting, on another day; each item that needs the owner's words says so)

1. **The lead, before the sitting:**
   - stages `hw21` by the boot safety protocol: `XH21.MKE`, `HW21.ELF` and a new XeLL entry;
   - `xhwbeat-d19` is already on the Xbox;
   - C1.
   - The staging and the start need the owner's words.
2. Start `hw21` (the owner at the console). Claim the desk with `quiet=yes`; check S0.
3. **The runner:** `OWNER_WORDS='"…" (the owner, HH:MM)' ./next7.sh T7 "2 1" "1 2"`. It runs O4, O2a, O1, O2b, then T1's order: H1 to H6 and 120 s with the storm on one processor. Then three processors, **on the owner's own words for three processors**.
4. At "3 RUNNING": O3, by the runner's watcher (reads only). Then wait.
5. At a STOP: the desk note, the lead at once, P1, P2 and P3 by the owner. Nothing else.
6. After the photos: the owner's power cycle at the lead's word. The lead puts the stick's default back to `rfsen` and releases.

**Reading the photos, in addition to d19's table:**
- `h` names the processor whose per_proc is in the lock word. Its row shows whether it still takes decrementers (`d`) and its last samples from before the take (with EE off a holder takes no decrementer) [inferred].
- If `h` names one processor and the other two rows' `d` stand from about the same pass: a holder in `tlbie`…`ptesync` and two waiters. Where in the sequence the holder stands is step 5's question.
- The phase cell says where the observer itself stopped (section 2).

## 2026-12-10: T6b's photos: the lead's six questions (host lane, 21:32 to 21:37 by `date`; the lead's message after 21:30; nothing done to the Xbox; the desk released 21:31)

Marks: [read] = in our source or in Tiger's code (`otool -tv` of `mach_kernel.tiger` `def99c6e…` on the G5; the disassembly stays there and in the scratchpad); [measured]; [inferred]; [unknown].

- **1. The desk:** released at 21:31:57 with the state: the Xbox hung on `hw20` since about 21:24:46, nothing done after the STOP, the observer armed on PIR 4, the stick's default `hw20`.

- **2. The lock at 0x5180 in Tiger's kernel** [read]:
  - **Nine places use it:**
    - `hw_rem_map`: 0x9d4a4 and 0x9d81c (32-bit), 0x9d960 and 0x9dc08 (64-bit);
    - `handlePF`: 0xa0134 (32-bit), 0xa032c (64-bit);
    - `hw_protect_gv`: 0xa2c8c (32-bit), 0xa2d8c (64-bit);
    - `cacheInit`: 0xaf73c.
    - A search for `0x5180` in every instruction found no other reader. A reader that computes the address in a register would escape the search [unknown].
  - **The variant this machine runs: the 64-bit ones.** Our firmware gives Tiger a processor table entry with `pf64Bit` and `pfSMPcap` (the platform log, "Telling Tiger (AV-2)") [read].
  - **The take:** `lwarx`, test, `li rX,1`, `stwcx.`. Every place but `cacheInit` stores **1**. `cacheInit` stores its `tlbie` count, 0x80 or 0x400. **Since the photos show 1, the holder came from `hw_rem_map`, `handlePF` or `hw_protect_gv`** [read + inferred].
  - **Between take and release (64-bit):**
    - `hw_rem_map` 0x9d984: `tlbie; eieio; tlbsync; ptesync`, then `stw 0`;
    - `hw_rem_map` 0x9dc28: a counted loop of `tlbie` (`addic.`/`bge`, finite), then `eieio; tlbsync; ptesync`;
    - `handlePF` 0xa0374: `tlbie; eieio; tlbsync; ptesync`;
    - `hw_protect_gv` 0xa2dc4: the same.
    - There are no loads, calls or software loops between take and release. **A holder that never stores 0 is stopped in `tlbie`, `eieio`, `tlbsync` or `ptesync`, or took an exception there** [inferred from the code]. Which of those, and whether `tlbsync` can wait without end on the Xenon, is [unknown].
  - **Interrupts:** `hw_rem_map` and `hw_protect_gv` call `mapSetUp` (0xa0ea0) first, which clears EE, IR and DR in the MSR (`ori 0x8030`, `andc`, `mtmsrd`) [read]. `handlePF` calls neither `mapSetUp` nor `mtmsr`: it runs as the fault handler, with interrupts off [inferred]. **So taker and waiters run with EE off and translation off.**
  - **The waiters (64-bit):** after a failed take they leave the reservation (`stwcx.` to 0x5300), then spin `lwz; or.; beq++ retry; b loop` on 0x5180: a plain load, no priority change, no time-out [read]. A waiter takes no decrementer.
  - **Linux** (the lead's notes 5455, 5611; `platform.md` 1240 to 1253): the Xenon port uses the stock hash path, `tlbie` under a lock then `tlbsync`, with no workaround named for `tlbie` [read there]. Nothing in our sources says how the Xenon itself behaves in `tlbsync` [unknown].
  - **PIR 0 in the photos** [measured + inferred]:
    - its four samples before the latest are all user mode (`u0056fdec u002ba920 u0056fe38 u002ba78c`);
    - its `d` and `i` stood from pass 0x209e, the pass in which 0x5180 became 1.
    - A user fault taken into `handlePF` (EE off), as holder or waiter of 0x5180, would fit both. That is a hypothesis: one sample set, and no way to tell holder from waiter.

- **3. What can stop the observer after 66 s alone,** and what the fourth photo would show:
  - **Its stop path** [read]: `stop` in its block, written only by the arm (a re-arm) and by `haltRestart`. A panic reaching `PEHaltRestart` would set it. But the panic screen (`XenonPanicScreen` true) draws full screen first. **Photo: a panic text.**
  - **A write to its block, code or mailbox** [read]:
    - 0x08108000 to 0x0810E000 is outside Tiger's DRAM banks;
    - the panic record ends at 0x08104000, the hang record at 0x08106000;
    - `XenonSMPReleaseThread` refuses PIR 4; XenosGPU was not loaded (T6b's H5: PASS).
    - A device's DMA there is [unknown]. **Photo: rows standing or garbled.**
  - **An exception:** its MSR (0x9000000002003000) has EE off, so no external, decrementer or monitor interrupt; ME is on, so a machine check is taken [read: the MSR bits]. System reset cannot be masked.
    - Whether a hypervisor decrementer or a thermal interrupt can reach it with HV=1 and EE=0 on the Xenon is [unknown].
    - Any vector leads to Tiger's low-memory handlers at physical 0x100 to 0x2000 (HRMOR 0, as the release path's `ba 0x100` shows). PIR 4 has no per_proc there, so the thread would run astray or stop [inferred].
    - **Photo: the rows stand cleanly; `n` is beyond P3's 0x2223, `f` 00.**
  - **Its own memory access blocking** [inferred]: each pass reads 0x5180 and PIR 0's words and samples, and flushes its changed lines with `dcbf`. If the shared bus or L2 stops serving core 2 (for example behind an unfinished `tlbie`/`tlbsync` [unknown]), it stops inside a pass.
    - **Photo: the rows stand.** A half-drawn glyph (pixel row pairs) would mean it stopped while drawing.
  - **The time base stopping alone** [read: the frozen check]: passes end after 1,000,000 equal reads (about 0.1 s at the measured rate). **Photo: `n` counting, `t` standing, `f` red and rising.** The owner's "everything stands still" speaks against it.
  - **Heat, power or the core itself:** [unknown]. **Photo: the rows stand.**
  - So most stops look alike. Only a panic, a frozen time base or a torn glyph would be told apart by the fourth photo.

- **3b. The standing state is P3** (the lead's addition after 21:33: the owner's words "The latest photo is the one how they stood, it did not change anymore"; written 21:40 by `date`):
  - **What P3 shows:** `n 00002223`, `t e83d93ea`, `f 00`, nothing red, 389 passes (66.0 s at 5.89/s) after 0x209e. The owner reports no panic text and mentions no torn glyph [measured: the owner].
  - **So the stop lies between two drawings** [read: `xenon_hw_obs.c`]. Pass 0x2223 drew its changed cells: `n`, `t`, and `r` (the read count changes every pass). Pass 0x2224 would have drawn `n` again, so it never got that far. In between run:
    1. the rest of 0x2223's changed cells: each glyph reads its 16 font bytes from Tiger's `iso_font`, writes the frame buffer and `dcbf`s each row pair;
    2. `sync`, which waits for those `dcbf`s;
    3. the stop check: one load from its own block;
    4. the wait: `mftb` in registers, about 0.17 s, no memory access;
    5. 0x2224's reads, all at the same addresses as the 389 passes before: 0x5180; PIR 0's `dec`, `idle` and `sigp` words; the four samples (two loads each).
  - **Ruled out by P3:**
    - a panic: no panic text;
    - a time base the observer saw stand: `f 00` and no red, and with a frozen time base the observer keeps counting passes with `f` rising [read];
    - the time base's wrap: the wait subtracts and compares low words only (`subf`, `cmplw`), which is wrap-safe, and `obs_pass` keeps 32 bits. The low word was 398,617,622 ticks (7.99 s) short of its wrap, and the observer had passed about 17 wraps since 21:00:48 [read + computed];
    - something special in the observer at 0x2224: it is not a full redraw (0x2224 mod 64 = 36) [read].
  - **Not ruled out by P3, and P3 cannot tell them apart:**
    - (a) a load miss, a `dcbf` or the `sync` that never completes, i.e. the memory path no longer serving core 2. Every memory access goes over the front-side bus to the GPU's memory controller [inferred]. This would stop the observer before 0x2224's `n`, with clean rows;
    - (b) core 2 no longer running: `mftb` not returning, heat, power, or a machine check or system reset taken into Tiger's vectors with no per_proc for PIR 4 [unknown whether any of these happens];
    - (c) `stop` written: only a re-arm or `haltRestart` writes it, and Tiger had stood for 66 s [inferred: not it];
    - (d) the screen no longer showing memory while the observer ran on [unknown whether the scanout can stop that way].
  - **[inferred] Something changed about 66 s after the hang.** For 389 passes the observer loaded the held lock word and PIR 0's words and drew without trouble. A stall that came straight from the held lock (for example a `tlbsync` that blocks the bus) would have stopped it at once. What changed at about 66 s is [unknown]. The time base's wrap and the observer's own cycle are ruled out above.
  - **For plan B (cost: four glyphs per pass, about 64 stores and 8 `dcbf`s each):** a phase cell drawn and flushed before each step: `a` before the lock word, `b` before PIR 0's words, `c` before the samples, `w` before the wait.
    - A standing `w` means the core or `mftb` stopped.
    - A standing `a`, `b` or `c` means a load stopped.
    - A cell that stands behind `n` means a flush stopped.
    - (d) still cannot be separated from these by the observer alone [inferred].
- **4. The blank live row: a d19 defect** [read]:
  - The live row's y is the top of the keep span (`XenonPE_Panic.cpp:372`, `sLiveY = k0` from `xhw_keep_span`).
  - d19 makes the keep span three rows taller when the observer is configured (`xhw_keep_extra = 3`, set at boot before the first status row). **So the live row was drawn at y 624, the observer's row 0**, and the intended row at 672 stayed as the first draw blanked it.
  - The observer's full redraw every 64 passes (10.8 s) wrote its row 0 over the live row's cells. Each processor's changed PC characters wrote back over it while Tiger ran [inferred].
  - After the stop only the observer draws: P1 (29.7 s after) shows its row 0 clean.
  - **T6b's photos therefore lost the live row: PIR 1's and 2's last PCs and the state cells.** The host test did not cover `sLiveY` (it is in XenonPE).

- **5. `s` = 1 since pass 0x209c** [read: `cpu_signal` 0x93984 to 0x939a0, `cpu_signal_handler` 0x93a28 to 0x93a50]:
  - per_proc +0x80 is the SIGP status word. `cpu_signal` waits for its busy bits (0xC0000000) to clear, with a time-out (`bl 0xa3e40`).
  - It then writes 0xC0000000 (busy, passed), function 4 << 8 (SIGP) and **the sender's processor number** (per_proc +0, `lhz`). Parameters go to +0x84, +0x88, +0x8c.
  - The handler reads the word and clears it with the mask 0x1FFF00FF: busy, ack and function go, **the sender's number stays**.
  - **So 1 means: a SIGP from logical processor 1 reached cpu 0's handler**, which cleared it, between passes 0x209b and 0x209c, one to two passes (0.17 to 0.34 s) before cpu 0's last decrementer at 0x209e.
  - Logical 1 is PIR 2 by the start order [inferred]. The signal's kind (+0x84: AST, cpu request, debug, …) was not shown [unknown].

- **6. Plan B's change list** (not built; each with its cost):
  1. **No symbol walk after the jettison:** resolve the three names in `setupHangWatch` at boot, and grep that no other resolver call can run later. Cost: none at run time.
  2. **The live row back at y0 − 16** (`sLiveY` from the status row, not from the keep span), and its y computed in `xenon_hw.c` so that the host test covers the live row, the observer's rows and the keep span together. Cost: none.
  3. **Every Tiger processor without a re-arm:** the arm fills each logical slot's addresses (`xhw_cpus[i]`, `xhw_marks`, per_proc +0x80/+0x84 from `PerProcTable`) for slots 0 to 2. The observer reads `xhw.pir_of[i]` each pass and shows a slot once its PIR is known. Cost: one word more per slot per pass. Add the latest sample (five, not four) and the SIGP kind at +0x84.
  4. **Naming the holder of 0x5180:** at boot, behind a key of its own (off by default), patch the eight take places (four 64-bit, four 32-bit; not `cacheInit`)' `li rX,1` into `mfsprg rX,0` (SPRG0 = this processor's per_proc base, used so by `handlePF` at 0xa0140 [read]).
     - The lock word then holds the holder's per_proc address: nonzero, as before. Every reader tests zero/nonzero and the release stores 0 [read: all nine places; `cacheInit` already stores other values].
     - The observer shows L, and which logical processor that per_proc belongs to.
     - Cost: the same number of instructions, one instruction changed per take place, patched before the other processors start (XenonPE already patches kernel text). Whether `mfsprg` is slower than `li` on the Xenon is [unknown].
     - It changes what Tiger runs, slightly; the key makes it a choice.
  5. **Optional, second step: where the holder stands.** A per-processor step word written before `tlbie`, `tlbsync` and `ptesync`. That needs branches to a stub (three stores per take): more change to Tiger's path and more risk. Only if 4 names a holder and the question remains.
  - Then the usual: host test, two clean G5 builds, the imports as d18's, `XH21.MKE`, the owner's words for staging, the restart and three processors.

## 2026-12-10: T6 on `hw20`, the observer: O1 FAIL (two causes), then T6b: HANG after about 13.6 min with PIR 0, 2, 1 under the storm (my claim 21:00; the owner's "yes" of 20:40 and "Yes I am seeing the additional rows. Please start" of 21:08, through the lead)

- **The state** (the lead's records): `hw20` staged and started by the lead.
  - Boot 20:58:09 by the owner's eject: a cache boot, one processor.
  - Tiger's checks of `XH20.MKE` PASS at 20:41.
  - `system.log` has "Hang watch d19 (… observer PIR 4)", "record mapped at 0x8104000" and "observer dispatch in the release path".
  - HEALTH PASS 20:59:28.
- **T6** (`next6.sh T6`, 21:00:30): **O2 PASS, O1 FAIL; nothing started.**
  - O2: median 1.66 s before the arm, 1.67 s after (ratio 1.002) [measured].
  - The arm: 21:00:48 (`system.log`: "Hang watch observer PIR 4: armed").
  - `xhwbeat observe` printed the same line twice, 2 s apart: "passes 9 tb 0x74408751 rate 1677723 rate0 1677722 frozen 0 full 1". The words were `L 0x00005180`, and 1 to 3 were `0x00000000`.
  - **Cause 1, the runner:** `xhwbeat`'s single-property read returns the value published at the last `ioreg` (`fires.sh`'s, every 5 s) [inferred from the reads]. `ioreg` itself showed 21:01:31 passes 252, tb 0xf03944b4 and 21:01:34 passes 266, tb 0xf779141f. That is 2.44 s by the time base, 14.5 passes expected, 14 seen; rate 1,677,743, frozen 0, full 5 [measured]. **The observer counts at its pace.**
  - **Cause 2, d19:** the three named words are unresolved. `system.log` shows "Jettisoning kernel linker" at 20:58:27, then at the arm three "Failed to locate symbol" lines [measured].
- **The arm's read of the freed symbol table** (T6, 21:00:48):
  - `resolveKernelSymbolExact` walks `_symTabNumSymbols` 12-byte `nlist` entries at `_symTab`. Each `strcmp`s the name against `_strTab + n_strx`. Both pointers are into the kernel's `__LINKEDIT`, set at the start from its `LC_SYMTAB` (`XenonPE_Patcher.cpp` 531 to 533) [read].
  - Tiger jettisoned the kernel linker at 20:58:27 [measured: `system.log`]. The resolver's own comment says it is valid only before that [read].
  - **It only reads:** the entry array, and for each entry at least the first byte at `_strTab + n_strx`. It writes nothing but one log line per name [read].
  - **If the freed pages held other data:** `n_strx` is arbitrary, and so the read could reach any kernel virtual address up to 4 GiB past `_strTab`. An unmapped address there is a kernel data access fault: a panic, not corruption [inferred].
  - It did not fault, and it found none of the three names [measured: three "Failed to locate symbol" lines, no panic]. Whether the pages were still mapped, zeroed or reused is [unknown].
  - The same path runs at every arm, so there was no second arm on d19. The boot-time callers (`__start_cpu`, `_PerProcTable`, `_iso_font` and the others) run before the jettison [read: the `system.log` order at 20:58:27].
- **(B), the fix** (after T6; host lane, then the owner's words for a restart):
  1. Resolve the three names in `setupHangWatch` at boot, where `_iso_font` is resolved, into static addresses. The arm then only translates them with `pmap_extract`. Grep that no resolver call can run after the jettison.
  2. The runner reads O1 and O3 through `ioreg`, because `xhwbeat`'s single-property read is cached. Then the host test, two clean G5 builds, the imports as d18's, and `XH21.MKE` from `XRSN.MKE`.
  3. Stage as `hw21` (new names) on the owner's words for the staging, the restart and three processors. Then T6 again with O3, which shows all three processors and the named words.
- **T6b** (`NO_ARM=1 ./next6.sh T6b "2 1" "1 2"`, started 21:08:28; no arm, no O3):
  - The observer stays armed from 21:00:48 on one processor, so **it shows PIR 0 only**. PIR 2 and 1 are only in the live row.
  - The owner saw the three `o4` rows with `n` counting (21:08, through the lead).
  - O0 PASS: `ioreg` passes 2,716 to 2,732 (+16) in about 2.4 s, frozen 0.
  - H1, H3, H4, H5 PASS. H6 PASS: PIR 0 drew 2.99 ms a second, the longest draw 12,895 ticks.
  - **"3 RUNNING" at 21:11:10.**
- **The stop:**
  - **STOP 21:25:17; the last ping reply 21:24:46.8 (PC clock): about 13.6 min with three.** Before that: 4,628 replies, the longest gap 0.2 s.
  - The last burst: `21:24:41 B442 fork 6`, `21:24:42 B442 done` (Xbox clock). B443's fork never came. 440 bursts were done in all.
  - The last recorder line, 21:24:42: `av=3 c0=239549/436919 c1=14545/183783 c2=15006/188987 kw=0`.
  - The last `Fires` read, 21:24:45 (PC): Checks 1,190, LastMask 0, Fires 0.
  - The lock-word reader: 1,878 reads, 2 not 0 (each alone), the last 0.
  - Nothing was done to the Xbox. The owner's photos P1 and P2 are to be read by the lead (the outcome table in the entry "d19, the observer").
- **The time to the hang:** T1 5.5 min, T1b 7.1, T5 2.0 (`hw19`), T6b 13.6 [measured]. Whether the observer changed it is [unknown]: one run.
- **The records:** PC `session-baseline/2026-12-10-evening/T6`, `T6b`, `T6.out`, `T6b.out`; G5 `records/2026-12-10/evening/T6b/` and `T6-o1/`.

## 2026-12-10: the lead's three questions on d19: 64-bit mode checked, the RAM's source, the runner `next6.sh` dry-run (host lane, 20:43 to 20:48 by `date`; the lead's message after 20:37; nothing done to the Xbox)

- **1. The observer's code in 64-bit mode** (the waiting thread's MSR has SF set; the C is compiled as 32-bit code). **Choice (a): the disassembly checked, no rebuild.**
  - **Why (a):** clearing SF would also leave the release loop in 32-bit mode after a stop. No source of ours shows a thread in this state running real mode with SF clear [unknown]. The check needs no change to the binary that is being staged.
  - **The rule used** [inferred from the PowerPC architecture's computation modes; no copy of the book is in the project]: in 64-bit mode the low 32 bits of every result equal those of 32-bit mode. The mode matters only for:
    - effective addresses;
    - CTR/LR branch targets and the CTR test of `bdnz`/`bdz`;
    - CR0 of record forms;
    - CA/OV and the instructions that use them;
    - compares with L=1.
  - **What the copied code has** (`otool -tv` of `xenon_hw_obs.o`, 1,074 instructions) [measured]:
    - no record form, no carry or overflow user (`addic`, `adde`, `addze`, `subfc`, `subfe`, `subfic`), no `o` form;
    - no 64-bit compare (only `cmpw`, `cmpwi`, `cmplw`, `cmplwi`), no `bdnz`/`bdz`, no division, no `lha`/`extsh`/`extsw`;
    - no `rlwinm` with a wrapping mask.
  - **Upper halves:** `tools/host/hangwatch/obs-mode-check.py` (`4400247`) follows, block by block, which registers hold zero in their upper half. Every one of the 544 loads, stores and `dcbf`, and the one `mtctr`, uses such a register: PASS [measured]. Planted faults are reported.
    - The values that can carry an upper half are `mftb`, `subf`, `neg`, `srawi` and negative `addi`. They end in `cmplw`, in a non-wrapping `rlwinm`, as a `srw` shift count, or in an `stw` (the low word) before any use as an address [measured].
    - That no sum of zero-upper values passes bit 31 follows from the arm's checks (every address below 512 MiB) and the loop bounds in the code [inferred].
- **2. The RAM 0x08108000 to 0x0810E000:**
  - `docs/gpu-memory-map.md` (drivers repo): 0x08100000 to 0x0FFFFFFF lies between OpenBIOS's hash table (ending 0x080FFFFF) and Tiger's DRAM bank 1 (from 0x10000000). Bank 0 ends at 0x01FFFFFF. The banks come from the boot arguments [read].
  - Each boot checks it: `setupHangWatch` maps the record at 0x08104000 only if no `PhysicalDRAM` bank of the boot arguments reaches into 0x08100000 to 0x0FFFFFFF. The install line then says `record mapped` [read: `XenonPE_HangWatch.cpp`].
  - The arm does not repeat that check, so **S0 adds: the install line says `record mapped at 0x8104000`**.
- **3. The runner `session-baseline/2026-12-10-evening/next6.sh`:**
  - It is `next2.sh` (T1's order: checks, 120 s on one processor with `fork-storm.sh`, then PIR 2 and 1; `LIVE=1`; `DLINE='Hang watch d19 ('`; `hw20` in the announcement).
  - Before the run it does O2a, O1 and O2b; any FAIL means nothing is started. When `run.log` says "3 RUNNING", a watcher arms again for O3.
  - It refuses without `OWNER_WORDS` or without the desk held by platform. It expects `xhwbeat` d19 at `./xhwbeat-d19` on the Xbox (`XHWBEAT` to change).
  - O2 is now timed by perl's own `Time::HiRes` (core in Tiger's perl 5.8), not `/usr/bin/time -p`, whose `-p` on Tiger was not checked. The number (+5 %) is unchanged.
  - **The dry run** (20:48, stubbed `ssh`, `scp`, `desk.sh` and `r3-start.sh` in the scratchpad) [measured]:
    - no words: refused;
    - a hang: O1, O2, O3 PASS, RESULT HANG, the desk note asks for P1 and P2;
    - O2 10 % slower: FAIL, not started;
    - O1 unarmed: FAIL, not started;
    - time up: RESULT END, the storm stopped;
    - an existing folder: refused.
    - In each, the records went to the G5 stub. `fires.sh` ended.
    - **It found one fault:** with this PC's locale, `awk` read and wrote decimal commas. The fix is `LC_ALL=C`, as in `r3-start.sh`.
  - Not covered: the real `r3-start.sh` (run in T1 to T5) and anything on the Xbox.

## 2026-12-10: d19, the observer: a thread outside Tiger that keeps drawing after a hang; `XH20.MKE` for `hw20`; the sitting's criteria and run sheet (host lane, 19:58 to 20:36 by `date`; written before any run; the owner's 19:58 words through the lead: "build the proposed observer"; nothing done to the Xbox)

Marks: [read] = in our source, the project's notes, or Tiger's symbol table or code; [measured] = on the G5 or the PC; [inferred] = follows from what is read or measured, not seen; [unknown] = nobody knows yet.

**What exists:**
- **Commits** on `platform/hw1-hangwatch` (pushed): `99ecc68` (d19) and `c0f6b84` (it can be armed again; the named words fixed in the code). No `shared:` commit: the band copy already asks `xhw_keep_span`, and `XenonPE_GPU.cpp` is unchanged.
- **The build:** two clean G5 builds are identical: `424e0d822bc1b9d7c7e4c0c9ffa4fefe`, 224,952 bytes, 0 warnings. `xenon_hw_obs.o` has no relocations. `xhw_obs_main` is 4,296 bytes. The undefined symbols are the same 502 as d18's [measured]. Host test `xhw_test.c`: PASS, 0 failures [measured].
- **The archives** (G5 `~/osx360-build/platform/hw20-mkext/`, `MD5SUMS`):
  - `XH20.MKE` (observer PIR 4): `6508c40bd8a8b55d9a77bdee4709ee8e`, 492,960 bytes.
  - `XH20S.MKE` (observer PIR 3): `1f438c7f38a466f325f5f7f4e962d5bd`, 492,960 bytes.
  - Both are composed from `XRSN.MKE` (`92025222…`) with `repack_kext.py`, only XenonPlatform replaced. Against both `XRSN.MKE` and `XH18.MKE`, the other 7 kexts' plists and binaries are byte-identical [measured]. The size is inside 479,840 to 556,288.
  - The XenonPlatform plist is `XH18.MKE`'s plus `XenonHangWatchObserver` (4 or 3): `Info.plist.hw20` `c9580295…`, `Info.plist.hw20s` `7ac25661…`.
- **`xhwbeat`** d19 (`observe`, `show`): G5 `~/osx360-build/platform/xhwbeat-d19/xhwbeat`, `4c4103f6…`.
- **Not done:** Tiger's checks (`mkextunpack`, `kextload -n -t -z`, the no-load link check). They need the Xbox, so they are left for the sitting.

### The design

- **Which thread** [read + inferred]:
  - `hw20`: PIR 4, the third core's first thread. T1's three (PIR 0, 1, 2) share no core with it. If it still counts after a hang, the chip and memory still work.
  - `hw20s`: PIR 3, PIR 2's sibling on core 1. Its spin rate `r`, against its first pass `r0` and against the rate before the hang, would show whether core 1 still issues instructions [inferred; not measured that a stalled sibling slows the rate].
  - The key `XenonHangWatchObserver` (3 to 5) chooses the thread. It is read only with `XenonHangWatch` true. `XenonSMPReleaseThread` refuses to give that PIR to Tiger [read].
- **How it starts** [read]:
  - The release loop (physical 0x07E00060) gets a check of the mailbox for 2 in its release path (`cmpwi r5,2; beq`). It is built from the 25 known words and refuses any other loop. The waiting loop's own words are unchanged.
  - The arm (`xhwbeat observe` sets `XenonHangWatchObserve`) runs in a thread. It does these steps in order:
    1. builds the block (`struct xhw_obs`, 6,096 bytes [measured on the G5]) at 0x08108000;
    2. copies `xhw_obs_main`'s code behind a 4-word stub (r1 = 0x0810DFC0, r3 = the block) to 0x0810A000;
    3. calls `invalidate_icache`, reads both back, then writes 2 to the mailbox 0x07E00F80 + PIR × 4.
  - The writes use `ml_phys_write`, the observer's own kind of access. The waiting thread branches to 0x0810A000 in the state it waits in: real mode, MSR 0x9000000002003000, EE off.
  - The RAM 0x08108000 to 0x0810E000 lies between the hang record (0x08104000, 8 KiB) and the GPU heap (0x08200000) [read].
- **What it may do** [read; measured where said]:
  - It only reads words and writes pixels in its own three rows. It takes no lock, sends no interrupt, touches no other thread's register and calls nothing.
  - The code has no calls (always inline), no data and no literals: `otool -r` shows no relocations [measured].
  - Between passes it spins on `mftb` only, in registers. It sets no priority of its own, so it keeps the priority it had in the release loop (`or 1,1,1` on `hw18`'s plist, which `hw20` keeps) [read].
- **Its pace and the frozen check** [read; the rate measured on the host only]:
  - One pass every 2^23 time-base ticks, 0.168 s (5.95 a second at 49.875 MHz).
  - If the time base reads the same 1,000,000 times in a row, the pass ends early as "frozen" and `f` counts it in red.
  - A full redraw every 64th pass (10.8 s). Otherwise only the cells that changed are redrawn, each with one `dcbf` per 16 × 2 pixel line.
- **The frame buffer** [read]:
  - `_gpuPhysAddr`, the scanout's physical address that XenonPE already keeps. The geometry comes from `getConsoleInfo` at the arm.
  - The arm checks that every pixel the observer can write lies inside `kXenosFramebufferLength`, and that every address is below 512 MiB.
  - **If the mode changes:** the observer keeps the arm's address and width. It writes only inside the old scanout region, so a new mode would show its rows in the wrong place, but never outside that region [inferred]. A new arm takes the new geometry.
  - Whether Tiger can change the mode on this machine is [unknown]. Only 1280×720 has been seen [measured in every run so far].
- **What the screen copy leaves alone** [read, host test]: with the key, the keep span grows by three rows: 624 to 704 at 720 lines (976 to 1056 at 1080). Without it, it stays 672 to 704, as d18.
- **The rows** (above the live row; 720p: y 624, 640, 656) [read, host test]:
  - Row 0:
    - `o4` (the PIR);
    - `n` (passes since the arm, green);
    - `t` (the time base's low word, which wraps every 86.1 s);
    - `r` (spins in this pass) and `r0` (in the first pass);
    - `f` (frozen passes, red if not 0);
    - then the words: `L` = the lock word at physical 0x5180, `1` to `3` = the named words. Each is shown as value/pass of its last change.
  - Rows 1 and 2, per Tiger processor that had ticked at the arm (up to three):
    - `d` = its decrementer count (`xhw_cpus[i].ticks`, which rises only with EE on);
    - `i` = its `XenonSMPIdle` spins;
    - `s` = its SIGP message word (per_proc +0x80 [read: `cpu_signal_handler`, xenon_hw.h's notes]);
    - and its four decrementer samples before the latest (u or k, SRR0).
  - A value that changed in the latest pass is green. The pass number of its last change is 16 bits, so it wraps after 3.06 h.
- **The three named words** [read: `nm -n` of `mach_kernel.tiger` `def99c6e…`]:
  - `_vm_page_queue_lock` 0x003e1200, `_vm_page_queue_free_lock` 0x003e11e0, `_processor_list_lock` 0x003e0830. Each is translated once at the arm with `pmap_extract` (already imported).
  - They are fixed in the code. A list in the plist would have needed `OSString`'s metaclass, which no kext of the booting mkext imports.
  - Whether these locks matter for the hang is [unknown]. They were chosen by name, after T1's page-in path and T1b's and T5c's mutex code.
  - Their first word is shown. That a nonzero first word means "held" is [read] for `hw_lock_to`'s lock word; for these three symbols' layout it is [inferred] from their names.
- **Question 2, a word per processor that changes while it spins:** none exists in Tiger's spin. `hw_lock_to`'s spin loop stores nothing [read: its code]. What is shown instead:
  - `d`, which stops while that processor has EE off or is stopped;
  - `i`, which moves only in our idle;
  - `s`;
  - the lock words changing hands.
  - A processor whose `d` stands while the observer counts is in EE-off code or stopped. Which of the two cannot be told from `d` [inferred].
- **What changes for Tiger's processors against d18:**
  - **Without `XenonHangWatchObserver`** [read]: the release loop, the keep span and the processor set are d18's. Two d19 changes run with `XenonHangWatch` alone, because the brief asked for them:
    - the check claims a period only forward (`xhw_period_ahead`): a lagging time base no longer claims an old period back;
    - `XenonHangWatchRecord` and `XenonHangWatchRecordSeq` publish the RAM record's text. This runs only when the registry is read.
  - **With the key:**
    - one more compare and branch in the release path, run only at a release [read];
    - the copy skips 48 more rows, so a little less copy work [read];
    - the arm's few milliseconds in a thread [inferred];
    - after the arm, the observer's reads and writes on the bus. Per pass that is about 40 word reads, plus its changed cells (512 bytes each); a full redraw writes about 240 KB every 10.8 s [read: sizes].
    - A read by another core does not clear a reservation (only a store does) [inferred from the PowerPC architecture; not measured on the Xenon].
    - O2 measures the cost.
- **The cheap extras the brief named:** a forward-only claim: done. A ring of the last samples: four per processor, shown. The fire record's text: published.

### T5c's addresses, named [read: `nm -n` of `mach_kernel.tiger` `def99c6e…` on the G5]

| PIR | Photo | SRR0 | LR |
| --- | --- | --- | --- |
| 0 | `k 000a4d44 0001a434` | `_enable_preemption` +0xa4 (symbol `__enable_preemption` 0xa4ca0; the next is `__disable_preemption` 0xa4d60) | `ipc_kmsg_free` +0xdc |
| 1 | `u 8ef4c388 8ef4c384` | user code | user code |
| 2 | `k 000a4b48 00023194` | `lck_mtx_unlock` +0x28 (0xa4b20, also named `mutex_unlock_rwcmb` and `mulckPatch_isync`; the label `mulckPatch_eieio` is at 0xa4b24) | `mach_msg_overwrite_trap` +0x974 |

- **A correction to T1b's reading:** `mulckPatch_eieio` lies 4 bytes into `lck_mtx_unlock` (0xa4b20), not in `mutex_lock` (0xa43a0 to 0xa46c0). So T1b's PIR 1 was in the mutex **unlock** path, from `vnode_put` +0x2c [read: the symbol order].
- **What it says** [inferred, one sample each, up to about 75 ms before the stop]:
  - PIR 0 and PIR 2 were both in the Mach IPC path (`ipc_kmsg_free`, `mach_msg_overwrite_trap`). PIR 2 was releasing a mutex, PIR 0 turning preemption back on.
  - Together with T1b, a mutex unlock appears in two of three photos.

### Pass criteria for the sitting (written by 20:36, before any run)

- **C1, Tiger's checks** (before staging, by the holder):
  - `mkextunpack` of `XH20.MKE` lists 8 kexts, and XenonPlatform's binary is `424e0d82…`;
  - `kextload -n -t -z` of the unpacked XenonPlatform links without an unresolved symbol.
- **S0:** `hw20` starts:
  - `system.log` has `Hang watch d19 (` with `observer PIR 4`, and the install line with `record mapped at 0x8104000` (added 20:48, entry above);
  - `desk.sh state` names the boot kind.
- **H1, H3, H4, H5, H6:** as in T1 (`r3-start.sh`, `DLINE='Hang watch d19 ('`, `LIVE=1`; H6 at most 10 ms a second).
- **O1, the arm on one processor:** `sudo ./xhwbeat observe` prints:
  - `pir 4 armed (0 again)` twice, 2 s apart;
  - `passes` rising by 10 to 14 between the two prints;
  - `rate` > 0, `frozen` 0, `full` ≥ 1;
  - `XenonHangWatchObserverWords` with 4 words, each with a nonzero physical address.
  - On the screen: three rows above the live row, starting `o4`, with `n` green and changing.
- **O2, the cost** (on one processor; perl on the Xbox, 5 runs before the arm and 5 after; timed by `Time::HiRes` since 20:48, entry above):
  ```sh
  ssh xbox 'for k in 1 2 3 4 5; do perl -MTime::HiRes=time -e "\$t=time; for(1..3000000){} printf qq(%.3f\n), time-\$t"; done'
  ```
  The median after is at most 1.05 × the median before.
- **O3, the arm again after "3 RUNNING":** `xhwbeat observe` prints `pir 4 armed (1 again)`. The screen shows three processor blocks (PIR 0, 2, 1 by logical number), each `d` green in turn.
- **The run:** T1's PIR 0, 2, 1 under `fork-storm.sh`, 20 min or a STOP. The hangs so far came after 5.5 and 7.1 min (T1, T1b) and 2.0 min (T5).
- **The photos at a STOP:** nothing is done to the Xbox.
  - P1 within 1 min; P2 at least 30 s after P1, same framing. Both must make the five bottom rows' hex readable. The photos' own times give Δt.
  - P3 only if P1 or P2 is not readable.
- **The instrument passes** if O1 to O3 pass and P1 and P2 can be read as (a), (b) or (c) below.
  - (d) is a FAIL of the instrument.
  - No STOP in 20 min is no result on the hang. That the observer changed the timing would then be one possible cause [inferred].

### Run sheet (one sitting; each item that needs the owner's words says so)

1. **The lead, before the sitting:**
   - stages `hw20` by the boot safety protocol: `XH20.MKE` plus `HW20.ELF` (by a `stick-hw20.sh` modelled on `stick-hw19.sh`) and a new XeLL entry;
   - copies `xhwbeat` d19 to the Xbox beside d18's;
   - C1 on the Xbox.
   - The staging and the start need the owner's words.
2. Start `hw20` (the owner at the console). Then claim the desk with `quiet=yes`, and check S0.
3. (O2's 5 runs before, O1, O2's 5 runs after: done by the runner, step 4.)
4. **The runner:** `session-baseline/2026-12-10-evening/next6.sh` (made and dry-run 20:48, entry above). It does O2 and O1 itself, then T1's order, and O3 at "3 RUNNING". Run as `OWNER_WORDS='"…" (the owner, HH:MM)' ./next6.sh T6 "2 1" "1 2"`.
   - The runner first runs the checks H1 to H6 and 120 s on one processor with the storm.
   - Then three processors, **on the owner's own words for three processors**.
5. At "3 RUNNING" in `run.log`: O3, by the runner's watcher. Then wait.
6. At a STOP: the desk note, the lead at once, P1 and P2 by the owner. Nothing else.
7. After the photos: the owner's power cycle at the lead's word. The stick's default stays `rfsen`, and the lead releases.
8. **`hw20s`** only after a reading (a), and only on the owner's words, to ask whether core 1 still issues.

### How the photos are read

For each photo: `n` and `t` of row 0, the four words with their pass numbers, and each processor's `d`, `i` and `s` with their pass numbers and its four samples.

**Expected from P1 to P2:** `n` rises by 5.95 × Δt, ±10 % [read: the pace].

| | What P1 and P2 show | Reading |
| --- | --- | --- |
| (a) | `n` rises; all three processors' `d`, `i`, `s` stand, with their last-change passes before the stop's pass; the words stand | The chip and memory work. Tiger's three take no decrementer: each is in EE-off code or stopped. A nonzero, standing word names the held lock, and the samples give the last places. Next: `hw20s` |
| (b) | `n` rises; some processor's `d` or a word still changes (green, or its pass rises) | That processor still runs with interrupts. The stop is not all three stuck with EE off: look at what the moving word belongs to |
| (c) | `n` and `t` stand (the same in P1 and P2), or `f` is not 0 | The observer stopped too, on its own core: the chip, the time base or the memory path stopped as a whole [inferred, given O1 passed] |
| (d) | The rows are missing, garbled, or not `o4` | The observer did not run, or was drawn over. The run says nothing about the hang; find why before another |

## 2026-12-10: T5, PIR 0, 2, 1 on `hw19` (`XenonSMPIdleLow` off) under the storm: HANG after about 2 min (the owner's 19:27 words through the lead; my claim)

- **Two starts that did not run:**
  - 19:36: H6 failed by its number (PIR 0's longest draw 24,285 ticks, limit 20,000). The lead: run with H6 recorded failed and not judged.
  - 19:40: the storm on one processor overloaded `hw19` (load 10.41; the PIR 2 start's ssh timed out); PIR 2 was not started. The waiting sibling spins at medium priority without the key, and takes half of core 0.
- **T5c, the deviation from T1 and T1b:** no storm during the 120 s on one processor. `storm-after.sh` (`b687eac8`) starts it when `availcpu` is 3. H6 not judged. The load was under 2 (1.96 at 19:47:04) before the start.
- **The run:** PIR 2 up 19:49:47, PIR 1 19:49:51, "3 RUNNING" 19:49:53; `THREE UP` and `B1 fork 6` at 19:49:49 (Xbox clock).
- **The stop:**
  - **STOP 19:52:19; the last ping 19:51:50, about 117 s with three.**
  - The last burst `19:51:47 B59 fork 6`, inside a fork again, as in T1b.
  - The last recorder line 19:51:47, `av=3`.
  - `Fires` 0 at 19:51:45.
  - 58 bursts done.
- **What it says** (by the lead's criterion, written before): with the low-priority idle off, the three hang too, and sooner. **The low-priority idle is not needed for the hang.**

## 2026-12-10: the evening's storm trials on `hw18` (the owner's 18:01 words through the lead; my claim 18:23 to 19:28)

| Trial | Processors | Boot (hw18) | Three/two since | Bursts done | Result |
| --- | --- | --- | --- | --- | --- |
| T1 | PIR 0, 2, 1 | 07:23:46 (warm, 10 h) | 17:43:45 | 191 (163 with three) | HANG after about 5.5 min (last ping 17:49:15) |
| T1b | PIR 0, 2, 1 | 18:20:51 (fresh) | 18:26:05 | 252 (about 228 with three) | HANG after about 7.1 min (last ping 18:33:13) |
| T4 | PIR 0, 2, 4 | 18:37:54 (fresh) | 18:43:37 | 628 | PASS 20 min, `Fires` 0 |
| T3 | PIR 0 + 1 | 18:37:54 (not fresh: after T4) | 19:07:10 | 524 | PASS 20 min; **1 fire** at about 19:22:08 (`Fires` 0 to 1), no STOP |

- **The runner:** `session-baseline/2026-12-10-evening/next2.sh` (`next.sh` had an empty boot-time read; fixed in the copy).
- **What the pattern says** [inferred]: cpu0, its sibling and a third processor hung twice. Three cores without the pair, and the pair alone, each held 20 min.
- **T1b's photo** (read by the lead):
  - PIR 0 and PIR 2 were in `XenonSMPIdle` +0x19c, from `idle_thread` +0x88;
  - PIR 1 was in `mutex_lock` (`mulckPatch_eieio`) from `vnode_put` +0x2c;
  - the copy cell was `c0`, inside a band.
- **T3's fire, about 19:22:08:** the owner saw the error screen for a moment. Afterwards PIR 1's `t` column reportedly stood while the recorder's c1 still rose about 289 a second; not settled.
- **Next:** `hw19` (`XenonSMPIdleLow` off) and T5 (PIR 0, 1, 2 on it), staged by the lead. Released to the lead.

## 2026-12-10: T1 (queue 45), PIR 0, 2, 1 under the storm on `hw18`: HANG after about 5.5 min with three (the owner's 17:39 words through the lead; my claim; nothing done to the Xbox after it)

- **The checks** (17:40 to 17:41): all PASS on the second start.
  - The first start stopped at H3 on `Fires` 2, R2's two fires since the boot. Nothing had been started. `FIRES0=2` (`c5e6e6f`) made H3 ask for no new fire, as T0 judged.
  - H6: PIR 0 drew the live row for 4.83 ms a second.
- **The start:** PIR 2 up 17:43:39, PIR 1 17:43:43, **"3 RUNNING" 17:43:45** (PC clock). The storm ran on one processor from 17:39:52 (Xbox clock).
  - With three processors a burst went from fork to done in about 1 s.
- **The stop:** STOP at 17:49:45: no heartbeat for 31 s, no ping in the last 10 s.
  - **The last ping reply:** 17:49:15.2 (PC clock).
  - **The last recorder line:** 17:47:40 (Xbox clock, about 95 s behind the PC): `av=3`, `kw=0`, c1 at 7,017/75,938.
  - **The last burst:** `B192 fork 6` 17:47:39, `B192 done` 17:47:40. B193's fork line, due about 2 s later, never arrived.
  - **The last lock-word read:** 17:47:41.005, 0.
  - **The last `Fires` read:** 17:49:11 (PC): `Fires` 2, `LastMask` 0, `Checks` 27,896. No new fire up to 4 s before the stop.
- **The time to the hang:** about 330 s with three processors, about 163 bursts with three. Under the minute loop it was 52.6 min (B) and 65.0 min (R3). **The storm brings the hang about ten times sooner** [inferred from three runs].
- **The records:** PC `session-baseline/2026-12-10-hw18-t1/OUT_T1/`; G5 `records/2026-12-10/t1-hw18/` (`rec-live.txt` checksums equal).
- **The photos** (the owner, read by the lead, `coordination/notes/platform.md` 17:53): every cell `.`; `r2`; `c27898`.
  - **PIR 0:** `k 0005e6f4 0005e6c8` = **`tws_insert` +0x970, LR +0x944.**
  - **PIR 1:** `u 005b3db8 005b3d98`, user code.
  - **PIR 2:** `k 000af2f0 00033058` = **`ml_set_interrupts_enabled` +0x70, LR `thread_continue` +0x84.**
  - The names are from `nm -n` of `mach_kernel.tiger` `def99c6e…` on the G5.
- **What it says** [inferred]: all three were in Tiger's code, and none was in an interrupt of ours. PIR 0 was in the working-set cache that page-ins fill: the work of exec and of a new process's first touches.
- The owner power-cycled at the lead's word; `rfsen` started 17:55:44. The lead released my claim at 17:57.
- **Next:** the lead's order T4, T3, T2, with a T1 repeat first for a second sample of the PC fields; each on the owner's own words.

## 2026-12-10: T0, the storm on PIR 0 alone: no STOP, no new fire; Q2 FAIL by its number (the bursts took about 5 s on one processor); HEALTH PASS (15:38:04 to 16:06, my claim, one processor)

**The result:**
- **Q1 PASS:** "1 RUNNING" at 15:39:16 and END at 15:49:52 with no STOP. 688 recorder lines, all `av=1`. Ping: 3,464 replies, the longest gap 0.2 s. The heartbeat's longest gap was 3 s. The KW stream gave 1,344 reads, all 0.
- **Q2 FAIL by its number:** 111 `done` lines in the 10 min (the limit 250).
  - **The bursts took about 5 s each on one processor, not 2:** six perl processes of about 0.3 s each, plus their start, on one processor. The storm ran 198 bursts from 15:36:56 to `STORM END` at 15:53:00, Xbox clock.
  - With three processors a burst should fit in 2 s [inferred]. T1's count in 20 min is a measurement, not a given.
- **Q3 PASS:** `Fires` was **2 in all 67 reads** from 15:38:04 to 15:49:40, and `LastMask` 0. `Checks` rose from 22,050 to 22,570, so 520 in 696 s.
- **Q4 PASS:** HEALTH PASS 16:05 (`health-T0.txt`).
- **The records:** PC `session-baseline/2026-12-10-hw18-t0/` (`OUT_T0`, `fires.log`, `load-T0-xbox.txt`); G5 `records/2026-12-10/t0-hw18/`.

**What it says:** the storm on one processor does not fire the check, and the Xbox stayed well. It cannot test the cause that needs two cores.
- **Checks against periods** [inferred]: R2 ran 21,406 checks in 28,797 s, T0 520 in 696 s. Both are near the period count (1.3456 s) within the precision of the clock rate and of the read times. Neither shows clear extra checks.

**What makes a fire** [read: `xenon_hw.c` 54 to 100 and 815 to 830; `XenonPE_HangWatch.cpp` 8 to 16, 160 to 164, 202 to 216]:
- `xhw_check` counts a fire when a watched processor's own decrementer count (`ticks`, raised by its hook at every decrementer) is the same at two checks in a row after a first (`same >= cpu_limit`, 2). At most 4 fires are counted, and none within 8 checks of the last.
- **A fire leaves no log line:** it calls `xenonHangWatchEmit` from inside the interrupt. That writes the text to the RAM record at 0x08104000 (`sequence` = `fires`) and draws it with the panic screen's code; with `XenonHangWatchSinks` off, nothing goes to a log. The next check's status row (d16: at every check) draws over it, so only the count is left: the status row's `r` field and `Fires`.
- **How a fire could be false** [inferred, not tested]:
  - The check runs on whichever processor's decrementer first finds a new period, claimed by `xhw_claim` when `now != seen` (815, 816), not only when `now > seen`.
  - If one core's time base lags another's at a period's start, it can claim the old period back. Then two or three checks run within milliseconds, and a third processor that took no decrementer between them counts as stalled.
- **The second fire's text is still in the RAM record now.** `XenonHangWatchTest` would overwrite it: not used.

## 2026-12-10: T0, the storm on PIR 0 alone, with the hang watch's fires read every 5 s: criteria (written 15:37, before the run; the lead's message after 15:32; the claim only, no second processor for any reason)

**Applied:** `smp6r-run-storm.patch` is now in `smp6r-run.sh` (`LOAD=`, `load-live.txt`), after R2's end.
- The dry run with a stubbed `ssh`: the load started as `sh fork-storm.sh load.txt …`, its burst lines arrived in `load-live.txt`, and the run reached "1 RUNNING".
- The storm runs a few minutes past the run's end: the load gets the run's minutes plus a margin, as `smp6r-load.sh` does. The health check waits for its `STORM END` line.

**The state:** `hw18`, booted 07:23:46 by the owner's eject, one processor since R2's end at 15:28:40, nothing loaded by hand. A warm boot of 8 h, not a fresh one: noted, not a criterion.

**The run:** `CPUS=none LOAD=fork-storm.sh KW=1 smp6r-run.sh OUT_T0 60 10`. 60 s with the load, then 10 min, PIR 0 alone; the screen saver left alone. Beside it, a PC loop reads `ioreg -c XenonPE` every 5 s: `Fires`, `Checks`, `LastMask`, into `fires.log`.

**Pass:**
- **Q1:** no STOP; `av=1` in every recorder line.
- **Q2:** the storm ran. At least 250 `B<n> done` lines in the 10 min, at 2 s each with some slip.
- **Q3:** `Fires` 2 in every read (R2's two; that is, no new fire). `Checks` rise by at least 400 in the 10 min (600 s / 1.3456 s = 446).
- **Q4:** the health check PASS after `STORM END`.

**What it says:**
- **A new fire on one processor under the storm:** a stall that the per-second recorder does not see is possible, and R2's fires may be real.
- **No new fire:** the storm with one processor does not fire the check. That fits the other cause: two checks close together, when the cores' time bases disagree near a period's start. One processor cannot test that cause.

## 2026-12-10: R2 ran 480 min with three processors on three cores (PIR 0, 2, 4) on `hw18`, no hang; P4 FAIL: the hang watch counted 2 fires, their time unknown (07:28:32 to 15:28:43; the end read 15:28 to 15:32)

**The run (PC clock):** three processors from 07:28:32 to the main watch's end. S1 15:28:30; PIR 4 stopped 15:28:35 (`avail=2`), PIR 2 15:28:38 (`avail=1`); S2 15:28:42; END 15:28:43.

**The criteria:**
- **P1 PASS:** no STOP for 480 min.
- **P2 PASS:** 28,727 recorder lines after the third start, every one with `av=3`.
- **P3 PASS:**
  - every processor's decrementer count advanced in every line: `smp6r-check.py`, T3: 0 lines without for PIR 0, 2 and 4;
  - per second: PIR 0 107 externals and 233 decrementers; PIR 2 4 and 215; PIR 4 4 and 216;
  - the line rate 28,727 / 28,800 s = 99.7 %;
  - no recorder gap of 3 s or more, and no ping gap over 3 s.
- **P3b PASS:**
  - no `panic.log`;
  - the GUI pids at S1 are S0's (63, 79, 150, 154, 155), and ScreenSaverEngine 7051 runs too (left alone);
  - 479 load cycles finished after the start, the last L481 at 15:26:46.
- **P4: `Checks` PASS, `Fires` FAIL.**
  - Checks: 216 at S6, 21,622 at S1, so 21,406 checks (the limit 20,335).
  - **`Fires` 2** (0 at S6 07:28:33; 2 at S1 and still 2 at 15:29). `LastMask` 0. No line in `system.log`: a fire only draws the status row and counts.
  - **What a fire is** [read: `xhw_check` in `xenon_hw.c`]: one processor's `ticks` the same at 2 checks in a row, about 2.7 s with no decrementer on it.
  - **Not placed** [read]: the recorder shows every processor's decrementer count advancing in every line (once a second), with no gap of 3 s, and the ping had none either. A 2.7-s stop of one processor's decrementers should have shown in at least one recorder line.
  - **So, two open causes** [inferred, not tested]: a stall that the recorder's reading did not see, or a false fire of the check. A false fire could come from two checks close together, if the cores' time bases disagree about the period's start.
  - **The records cannot tell them apart.** A next run should read `Fires` over time (a `hangwatch:` reading every minute, or a log line at each fire).
- **P5 PASS:**
  - PIR 4 and PIR 2 stopped, `avail=1`;
  - `xbox-health.sh --no-gpu-suite` **HEALTH PASS** 15:31:45 (`health-end.txt`);
  - the Xbox left on `hw18` with one processor.

**Information:**
- **The lock word read 1** in 12 of 28,858 recorder lines (07:29:09, 07:46:38, 08:10:49, 09:04:42, 09:38:43, 10:05:15, 10:10:47, 12:34:23, 12:50:23, 13:35:36, 13:40:45, 14:21:28), and 0 otherwise. It was taken and given back as usual.
- **The live row's drawing time** (S1, time base ticks since the boot or the start):
  - PIR 0: 1,559,606,011, longest 12,849;
  - PIR 2: 2,019,286,841, longest 13,250;
  - PIR 4: 1,989,142,657, longest 12,824;
  - the copy cell: 1,572,990,529, longest 120,928.
  - PIR 2's figure is 40.5 s in 28,800 s, **1.4 ms a second**; PIR 4's about the same.
  - PIR 0's figure is lower than at H6 (3.09 ms a second). If its 32-bit counter wrapped once, it was about 4.0 ms a second. Not settled.
- **The records:** PC `session-baseline/2026-12-10-hw18-r2/` (`OUT_R2`, `health-end.txt`); G5 `records/2026-12-10/r2-hw18/`. `rec-live.txt` `48928760…` and `run.log` `6c5ca908…` are the same on both.
- `g5copy.sh` ended at about 15:32, after the final copy.

**What it says** [inferred, by the criteria written before]:
- Three processors on three cores ran 8 h under the same load that hung PIR 0, 1, 2 after 52.6 and 65.0 min.
- Under the "added processors" or "pairs" rates of 12-09, a hang by 8 h was 99.8 % or 96 % likely.
- **The pointer is the sibling pair:** cpu0 and its sibling together with a third processor. With two fires unexplained, the pass is a pass with a question attached.

## 2026-12-10: the fork-storm trials for an evening with the owner: the load, the criteria, the order, the photo table (host lane, 07:29 to 07:33 by `date`; written before any run; nothing run on the Xbox; the lead's message after 07:29)

**Why a storm.**
- R3 stopped within about a second of the load loop's fork of six perl processes (L68), and B at a cycle's start (L54) [read: the times in `load-R3.txt` and B's records].
- Each cycle starts one perl process, then six at once. Each of the six computes for about 9 s on three processors and then exits; their exits fall close together.
- The heartbeat makes the Xbox start a shell process every 2 s (about 1,800 an hour), **one at a time**, and no stop came at a heartbeat alone [inferred: nothing in the records ties the stops to it].
- So the chosen burst is **six processes at once**: created together, run, and ending together. That means address spaces built and torn down on several processors at the same time, with the TLB work that goes with it [inferred].

**The load: `tools/host/smp6r/fork-storm.sh OUT [MIN] [PERIOD] [N]`** (Xbox side; new file).
- Every 2 s it forks 6 perl processes; each computes about 0.3 s (1..300,000; the loop's 2.5 M took 2.70 s) and exits. That is the loop's six, 30 times a minute instead of once.
- It writes `B<n> fork 6` before each burst and `B<n> done` after it, each followed by `sync`.
  - The disk names the last burst begun, read after the power cycle.
  - The PC sees each line within a second (`load-live.txt`).
- Tested on the PC: 4 bursts in 7 s, the lines as above.
- **`smp6r-run-storm.patch`** (13 lines; `git apply --check` clean, not applied):
  - `LOAD=fork-storm.sh` picks the load script;
  - a second live stream `live2` copies `load.txt` to `OUTDIR/load-live.txt`;
  - the end stops it.
  - **It is applied only after R2's end.** R2 is running from `smp6r-run.sh` and `r3-start.sh` this minute; a rewrite of a running shell script corrupts it.

**Rates to compare** [read: the cycle counts; inferred: the rates].
- With three processors including a sibling pair, the hang came after 54 (B) and 68 (R3) six-bursts: about **1 in 60 per burst**.
- With two (A: 0 + 2; R1: 0 + 1), 120 bursts each passed.
- At 30 bursts a minute:
  - **if the burst is the trigger, three processors hang in about 2 minutes** (mean 60 bursts);
  - 20 minutes is 600 bursts. A pass after 600 bursts has a chance of about e^-10 under that rate: the burst is not the trigger by itself.

**The order** (each trial starts by `r3-start.sh` with `LOAD=fork-storm.sh … +20` after its checks; each with more than one processor needs **the owner's own words for that trial**; after a hang, the owner's power cycle, with `hw18` the stick's default for the evening on the owner's go):

| # | Processors | Limit | Pass | A hang says |
| --- | --- | --- | --- | --- |
| T0 | PIR 0 alone (the claim only) | 10 min | 300 bursts, no STOP | The storm breaks one processor: our code or Tiger at one processor; the evening stops there |
| T1 | PIR 0, 1, 2 (B's and R3's set) | 20 min | No STOP: the burst is not the trigger by itself; then the evening stops, and the list is rethought | The trigger reproduces; the burst count against 54 and 68; the live row says where each one was |
| T2 | PIR 0 + 2 (two cores) | 20 min | 600 bursts, five times A's: two cores are safe at this rate | Two cores suffice, with no sibling pair; the rate decides, not the pair |
| T3 | PIR 0 + 1 (the sibling pair) | 20 min | 600 bursts: the pair alone is safe | The pair alone suffices |
| T4 | PIR 0, 2, 4 (only if R2 passed) | 20 min | R2's set holds under the storm too | Three cores suffice under the storm, not under the loop |

- **About two hours:** T0 13 min; then each trial at most 23 min, plus about 8 min for the power cycle and the checks after a hang. T0 to T3 take at most about 106 min. T4 only with 30 minutes left.
- **Each trial passes:** no STOP for its limit with `av=N`; `Fires` 0; the burst lines advancing to the end (`load-live.txt`); the added processors stopped and the health check PASS.
- **A STOP:** nothing is done to the Xbox until the photos. Then the owner's power cycle. Then the SSD's `load.txt` and `rec.txt` are copied before the next trial, which deletes them.
- **Before T0:**
  - a stubbed dry run of every trial's command;
  - `fork-storm.sh` copied to `~/osx360-platform/smp6r/` on the Xbox (MD5).

**What the owner photographs after each hang:** the whole screen, then **the bottom two rows close up** (sharp enough to read 8-pixel letters); and says whether the pointer moves. How to read them:

| In the photo | What it means | What it points to |
| --- | --- | --- |
| Cell `.` grey | That processor was in Tiger's own code | A Tiger lock or wait, or a stall in Tiger's code; the PC field names the function |
| Cell `P` red | Inside an inter-processor signal (Tiger's `cpu_signal_handler`) | A processor waiting for another's answer: the TLB shootdown and signal paths |
| Cell `U` `N` `S` `G` `M` `A` `K` `X` orange | Inside that device's interrupt (USB, Ethernet, SATA, GPU, SMC, audio, clock, other) | A stall in that device's handler |
| Cell `W` green | Inside the hang watch's own check | Our watch stuck |
| Cell `I` blue | Our idle spin, the time base stopped | A hardware stall that stops the clock |
| Field `k 0009b2c4 00093a10` | The kernel (`k`) or a program (`u`), the instruction (SRR0) and the return address (LR), at most about 60 ms before the stop | Looked up in Tiger's symbols (`nm /mach_kernel` on the G5) and in XenonPlatform's |
| Copy cell `c` + magenta digit | The screen copy was inside a band begun on that processor | The copy was running at the stop; `.` = it was not |
| The status row | The last check: as in R3's criteria | The same as R3 |

## 2026-12-10: R2 started: three processors on three cores (PIR 0, 2, 4) on `hw18` since 07:28:32 (my claim; the owner's "Yes do hw18" of 07:20, through the lead)

**The owner's words:** the lead asked at 07:18: "May I put hw18 on the stick, shut down for your eject press, and then let three processors on three different cores run on it through the day?" The owner, 07:20: "Yes do hw18" (desk note owner 07:20). It covers PIR 0 + 2 + 4 on `hw18` through the day; no fourth processor, no sibling pair, no other profile, no restart.

**The state:** `hw18` (`HW18.ELF` `185f6650…`, `XH18.MKE` `adb3fab7…`), booted 07:23:46 by the owner's eject, a cache boot (`BootXCacheHits` 0xc2, 64,642 free pages; the lead's release 07:25), one processor, nothing loaded by hand, no XenosGPU; HEALTH PASS 07:25:23 (the lead).

**The checks (07:25:58 to 07:26:13, `checks.txt`): all PASS.**
- H1: the d18 line 19 s after the boot; XenonPlatform 0.0.5.
- H3: `AliveTicks` 97,806, 97,096, 95,561, 97,567, 95,403 (about 1.95 ms; the limit 500,000); `Checks` 103 to 112; `Fires` 0.
  - `AliveMax` 575,782 (11.5 ms): the first draw now blanks two rows, d17's one (297,773). Not judged, as in R1's criteria.
- H4: WindowServer 63, loginwindow 79, Dock 150, Finder 155; no `panic.log`.
- H5: one processor; no XenosGPU.
- **H6: PIR 0 drew the live row for 3.09 ms a second over 13 s** (the limit 10; my estimate 3.5). The longest single draw was 12,849 ticks (257 µs; the limit 20,000): the PC field's first draw.
  - The copy cell over the same reads: 677,439 ticks in 13 s, **1.04 ms a second** on the copy's thread (my estimate 1.3).
  - In the lead's read at 07:25 PIR 0 had drawn 61.8 M ticks in the boot's first minutes; that is the start's interrupts, not the steady rate.
- **L1: not shown.** The owner had left. By program: PIR 0's `XenonHangWatchLive` and `XenonHangWatchLiveCopy` rose through the reads, so the live row and the copy cell are being drawn. That they show on the screen is not seen.

**The start (PC clock):** GO 07:26:14; the recorder's first line 07:26:19 (`av=1`); the KW stream from 07:26:22 (0). PIR 2 up 07:28:27 (`avail=2`), PIR 4 up 07:28:30 (`avail=3`); "3 RUNNING at 07:28:32".
- S6 07:28:33: `cpus 6/3`; the same GUI pids; the hang watch at 216 checks, 0 fires, `Ticks` 100,958 / 0 / 1,688 / 0 / 625 / 0. **PIR 2 and PIR 4 were drawing their own live fields:** 1,114,103 and 447,049 ticks, longest 13,250 and 12,824.
- The recorder 07:28:35: `av=3`, c2 and c4 rising, `kw=0`.
- The main watch ends at **15:28:29**: 480 min with three. The load loop is the same as R3's.
- The records: `session-baseline/2026-12-10-hw18-r2/OUT_R2/` on the PC; every 10 min to the G5 (`records/2026-12-10/r2-hw18/`, `g5copy.sh`).
- The desk: my claim, quiet since 07:28.

## 2026-12-10: Tiger's checks of `XH18.MKE` PASS; R3's files on the SSD: **both three-processor hangs came at the load loop's process starts** (07:13 to 07:15 by `date`, my claim, read only; after `gpu`'s release at 07:00)

**Tiger's checks of `XH18.MKE` `adb3fab7…`** (on the default start of 06:56:47, `~/osx360-platform/hw18/`): **PASS.**
- `mkextunpack -d`: exit 0, 8 kexts.
- 7 kexts byte-identical (executables and plists) with `XH16.MKE` as unpacked on 12-09. The stick's `XH16.MKE` reads `6baef650…`.
- XenonPlatform: executable `31d3f88a…`, plist `81b7fabf…`.
- `kextload -n -t -z`: "appears to be valid", exit 0.
- `kextload -n -z -s sym -a fish.goldfish64.osx360.XenonPlatform@0x1e4bd000`: exit 0, no output, 0 undefined; symbol file 139,900 bytes.
- `/mach_kernel` `def99c6e…`.

**R3's files** (copies `rec-R3.txt` `b86d8c6e…`, `load-R3.txt` `5233619a…`, `system-log-R3.txt` `16283aac…` on the Xbox, the PC (`session-baseline/2026-12-10-hw16-r3/`) and the G5 (`records/2026-12-10/r3-hw16/`), MD5-checked):
- The SSD's last fsynced recorder line is 06:35:08, 3 s before the live copy's 06:35:11 (B: 7 s). `rec.err` and `load.err` are empty.
- `system.log`: after PIR 1's start (05:30:19) the kernel wrote only the screen copy's timing lines, the last at 06:35:04. Nothing else.
- The 17th crash log is `???.crash.log`, 0 bytes, from 05:00 (before R3; the 05:02 start). Not R3's.

**The finding: both hangs with three processors came at the load loop's process starts** [read: the times; inferred: the phase].
- **How `smp6r-load.sh` works** [read]: every 60 s it writes `L<n> begin` and runs `sync`, then one perl process alone (`one=2.70` s), then forks six perl processes at once (about 9 s), then writes the result.
- **R3:** `06:35:08 L68 begin` is the last line. The six would be forked about 3 s later (sync, perl's start and 2.70 s), so near 06:35:11. The stop came at about 06:35:11.6 on the Xbox clock (the last ping reply 06:35:21.6 on the PC, 10 s ahead), **within about a second of the six perl processes' start.**
- **B:** the last line is L53's result (10:57:40). L54 would begin at 10:58:29, and the last live line is 10:58:29: **the stop came at L54's start.** Its `begin` line never reached the disk; the loop writes it, then `sync`, then forks perl.
- Each 60-s cycle forks processes in two short bursts (at its start, and the six), about 1 to 2 s in all. Two stops both landing in such a burst by chance has odds of roughly (2/60)², about 0.1 %. My judgment: the hang is set off by process creation or exit (fork, exec, exit: new and freed address spaces, page faults, pmap work, TLB invalidations across processors), with three processors running.
- With two processors, A (PIR 0 + 2) and R1 (PIR 0 + 1) each passed 120 cycles without a hang.
- **What it changes:**
  - A load that forks and exits processes continuously should bring the hang in minutes rather than an hour, if this holds.
  - It points the reading of the Linux and libxenon sources at the TLB invalidation path (`tlbie`, `tlbsync`, the lock at 0x5180), which runs at every address space's teardown.
  - R2 as written keeps the same load, so its hang time stays comparable with B and R3. A fork-storm variant would be a separate run on the lead's word.

**Not done: the hour of reading** (the Linux and libxenon sources). This session's context is at 86 % and the week's Fable limit at 81 % (`get_usage`, 07:15). The lead decides whether it runs, and where (a fresh session would start with an empty context).

## 2026-12-10: d18, the live row, and its archive `XH18.MKE` for the profile `hw18`; R2's criteria (host lane, 07:00 to 07:12 by `date` and the commits; written before any run; the lead's message after 06:59)

**What d18 adds** (`ca1c5f2` on `platform/hw1-hangwatch`, my files; `775f1dc` `shared: XenonPE_GPU.cpp`, that file alone, for `gpu` through the lead): a **live row** one text row above the status row. It is drawn straight into GPU memory by each processor itself, so a photo after an all-at-once stop shows where each processor was, with no check running after the stop.
- **Per PIR, 25 columns from column 25 × PIR:** the PIR, its **state cell**, and its **PC field** `k 0009b2c4 00093a10` (`k` or `u`, then SRR0 and LR of its latest decrementer sample).
- **The cell** is a letter on a coloured background. It is drawn only on a change, with interrupts off, by its own processor:
  - `.` grey: none of our paths (Tiger's code);
  - `W` green: the watch's check and its status row;
  - an external's class, from the ack in `handleInterrupt` to its return: `P` red (an IPI: Tiger's `cpu_signal_handler` runs inside it); on orange `U` USB, `N` Ethernet, `S` SATA, `G` Xenos, `M` SMC, `A` audio, `K` clock, `X` others;
  - `I` blue: `XenonSMPIdle`'s spin read the same time base 100,000 times in a row (about 1 ms), so the time base has stopped and the spin cannot end. Back to `.` if it ends.
- **The PC field** is redrawn every 16th decrementer of that processor (about 60 ms at about 270 a second), only the characters that changed.
- **The copy cell** (`c` at column 151, the cell at 152): the PIR of the processor that began the band being copied, on magenta, until the band ends; `.` between bands. It is set by `XenonPE::hangWatchCopyMark` from the band copy: the `shared:` commit, two calls.
- **The screen copy leaves both rows alone** (`xhw_keep_span`: rows 1024 to 1056 at 1080p). The first status row blanks both.
- **The drawing time** is published: per PIR, `XenonHangWatchLive` "in all/longest", in time base ticks; the copy cell's apart, `XenonHangWatchLiveCopy`, since it is drawn with interrupts on.
- It fits 720p's 156 columns. **No new key:** it is on with `XenonHangWatch`, like d16 and d17. The status row is unchanged.

**What I chose on the lead's two points:**
- **The PC and LR: included.** Each processor draws its own, every 16th decrementer, about 60 ms old at the stop at most, plus the time since its last decrementer. As the lead says, that gives a neighbourhood, not a verdict.
- **The cell is a letter, not the 8×4 block of my 06:59 note.** Classes have to be told apart in a photo, and a letter can be read where colours might not. It costs a whole character: 128 stores instead of 32.

**The cost** [estimated from H3 of 12-09: 1.77 ms for about 75 characters, each pixel stored twice, so about 90 ns a stored pair]:
- A character in GPU memory alone takes about 8 to 12 µs.
- **cpu0:** about 106 externals a second × 2 characters (class, then `.`) gives about 2 ms/s. The PC field is about 17 draws a second × about 8 changed characters, about 1.5 ms/s. **About 3.5 ms a second with interrupts off (0.35 %).**
- **cpu1 and cpu2:** about 17 externals a second, so about 0.4 ms/s, plus the PC field: **about 2 ms/s.**
- **The copy cell:** about 65 bands a second × 2 characters, so about 1.3 ms/s on the copy's thread, with interrupts on.
- The longest single draw is the PC field's first: 19 characters, about 0.2 ms.
- Measured at the sitting (H6 below); not measured yet.

**Checks:**
- **Host test: XHW TEST PASS, 0 failures** (case 10 new).
  - It covers: the keep span, the vector classes, the PC text (`k`/`u`), the layout within 156 columns, nothing drawn while off, a cell drawn only on a change at PIR × 25 + 2, the PC field only on every 16th call and only its changed characters, the copy cell, and the costs per PIR with the copy cell's apart.
  - Three broken versions fail with 1 or 2 failures each: a cell redrawn without a change, the PC field every 15th, the PC field redrawn whole.
- **G5, from clean twice** (`hw18`, `hw18b`; load 0.98 then): exit 0, 0 warnings.
  - **XenonPlatform `31d3f88a8e8dac717993ea5af41feb2b`** (202,552 bytes) both times.
  - `nm -u`: **502 imports, the same list as d17's** (`imports-d18.txt`); none outside the boot union.
  - No 64-bit division (`otool`: no `divd`/`divdu`; no `__divdi3`).
- **The archive `XH18.MKE` `adb3fab7e5c16d4a66a594b558eee965`** (556,288 bytes): `XH16.MKE` with only XenonPlatform's executable replaced (`repack_kext.py`); the other 7 entries byte-identical; XenonPlatform's plist the same bytes (`81b7fabf…`).
  - On the G5 in `~/osx360-build/platform/hw18-mkext/` (`MD5SUMS`); a copy on the PC in `session-baseline/2026-12-10-hw18/`.
- **Not done yet:** Tiger's checks of `XH18.MKE` (mkextunpack, `kextload -n -t -z`, the no-load link): after `gpu`'s release, on the default start. `HW18.ELF` is the `firmware`/lead's; staging is the lead's.

### R2's criteria (written by 07:12, before any run)

**Not without the owner's own words** for this run (three processors), quoted with their time. The start into `hw18` is the lead's and the owner's.

**What it asks:** three processors have hung twice with cpu0's sibling among them (B 52.6 min, R3 65.0 min). R2 runs three processors on three cores, one thread each: **PIR 0, 2 and 4** (on `hw18`, as on `hw16`, logical n is PIR n), XenosGPU not loaded.
- [my estimate, the rates of 12-09] The chance of a hang within 8 h:
  - "added processors" (75 min for two): 99.8 %;
  - "pairs" (150 min for three pairs): 96 %;
  - "a core with both threads": none, since R2 has none.
- **A hang:** the sibling pair is not needed, and the live row says where each processor was.
- **8 h without a hang:** the pair is the pointer.

**The checks on one processor, after the `hw18` start** (`r3-start.sh` with `RUN=R2 LIVE=1`, about 30 s; any FAIL starts nothing):
- **H1:** the watch's line "Hang watch d18 (" and "Hang watch installed on perfIntHook", both 0 to 600 s after this boot's `kern.boottime`; `kextstat` XenonPlatform 0.0.5.
- **H3:** 5 reads 3 s apart: `Fires` 0, `AliveTicks` at most 500,000, `Checks` rising.
- **H4:** WindowServer, loginwindow, Dock and Finder; no `panic.log`.
- **H5:** one processor; no XenosGPU.
- **H6 (new): the live row's cost.** PIR 0's `XenonHangWatchLive` over the H3 reads: at most **10 ms a second** (my estimate is 3.5), and its longest draw at most **20,000 ticks** (0.4 ms).
- **L1 (new), by the owner's eyes:** above the status row, a row with `0` and a grey `.` cell (often a red or orange letter for a moment), a PC field `k …` that changes several times a second, the digits 1 to 5 with `.` cells and empty fields, and near the middle `c` with a cell flickering between a magenta digit and a grey `.`.

**The run:**
```
RUN=R2 RCPUS="2 4" RSTOPS="4 2" DLINE='Hang watch d18 (' LIVE=1 \
OWNER_WORDS='<the owner's words, with their time>' tools/host/smp6r/r3-start.sh <durable folder>/OUT_R2 +480
```
- 120 s on one processor, then PIR 2, then PIR 4, 2 s apart; **480 min with three**, or until a STOP.
- At the end: S1, the records, `smp6r-check.py OUT 3`, then PIR 4 and then PIR 2 stopped, S2.
- The readers as in R3: the recorder with `kw=`, `kwread.pl` every 0.5 s, the ping every 0.2 s, the heartbeat every 2 s, the load loops every 60 s; **the screen saver left alone**.
- The records go to the G5 every 10 min (`g5copy.sh`). `OUT_R2/.endnow` ends it early on the lead's word, as "N h without a hang".

**Pass:**
- **P1:** no STOP for the 480 min.
- **P2:** every recorder line after the third start has `av=3`.
- **P3:** the three decrementer counts advance in every line (`smp6r-check.py OUT 3`, T3: 0 lines without), and the line rate is at least 99 % (T2).
- **P3b:** no `panic.log`; the GUI pids are kept from S0 to S1.
- **P4:** `Fires` 0; `Checks` up by at least 95 % of 28,800 s / 1.3455 s (20,335).
- **P5:** PIR 4 and PIR 2 stopped, `av=1`, `xbox-health.sh --no-gpu-suite` PASS; the Xbox left on `hw18` with one processor.
- **Information, not criteria:**
  - S1's `XenonHangWatchLive` for PIR 0, 2 and 4: the drawing time per second over the run;
  - the lock-word reads that were not 0;
  - the temperatures.

**At a STOP:** nothing is done to the Xbox, and the lead is told at once. The owner takes two photos: the whole screen, and **the bottom two rows close up**. The owner also says whether the pointer moves.
- The status row is read as in R3's criteria.
- **The live row, per started PIR (0, 2, 4):**
  - **the cell:**
    - `.`: in Tiger's code (kind A, or B during Tiger's code);
    - `I`: in our idle spin with the time base stopped (kind C, our fix);
    - `P`: inside an IPI, in Tiger's `cpu_signal_handler` (its waits);
    - another class letter: inside that device's interrupt (B for that device);
    - `W`: in the watch's own check.
  - **the PC field:** where it was at one of its last 16 decrementers. It is read against Tiger 10.4.11's symbols (`nm` of `/mach_kernel` on the G5, not committed), and against XenonPlatform's own addresses (the hook's address from the d18 line) for our code.
- **The copy cell:** a magenta digit means the band copy was inside a band, begun on that PIR; `.` means between bands.
- **Not expected after L1 passed:** a live row missing or Flurry over it. Then its causes are written down, not guessed between.

## 2026-12-10: R3's bottom row after the stop: what it rules out, what it leaves, and the one change for the next hang (host lane, 06:53 to 06:59 by the commit; first headed 06:56 to 07:10, guessed times; the lead's message after 06:52)

**The row** (the owner's close-up, read by the lead, `coordination/notes/platform.md` 06:52): `alive c3124 r0 | t 372 309 288 - - - | L0/0 | P0 D- | e 146/2c 15/78 20/78 - - - | i o o o - - -`. Also: Flurry standing, a horizontal break at about half the height, no panic text, no record screen. The owner at 06:54: "Normal light and mouse pointer does not move."

**When check 3124 ran** [inferred from two reads of `Checks` during the run]: H3's last read had 123 at 05:28:03 and S6 had 227 at 05:30:23 (the Xbox clock and the PC agreed then), 1.346 s a check. So check 3124 came at about **06:35:20.8 (PC clock, ±1.5 s)**, 0 to 2 s before the last ping reply (06:35:21.6). The lead's 06:35:25 counts from the boot; the first check came later, so that count does not fit. Either way the row is from the last period before the stop.

**What each field says** [read in `xenon_hw.c`/`.h` on `platform/hw1-hangwatch`]:
- The check runs in the decrementer hook: the first processor to take a decrementer in a new period does it. A record fires when a processor that ticked before has no decrementer for `cpu_limit` = 2 periods.
- `t 372 309 288`: decrementers in the period before the check, normal (387 a period on one processor, H3 of 12-09).
- `L0/0`: the TLB-invalidate lock word 0 at this check, and not held at the check before.
- `P0 D-`: `panicstr` not set, `debugger_cpu` −1.
- `e 146/2c 15/78 20/78`: normal rates (R1: about 143 and 23 a period); the last vector on cpu0 was 0x2c, USB OHCI0; on cpu1 and cpu2 0x78, the IPI (`XenonICRegs.hpp`).
- `i o o o`: at the instant of the check, none of the three was inside `XenonSMPIdle`'s 10 µs EE-off spin. The checking processor is always `o` (it is in its decrementer interrupt). It is one instant up to 1.35 s before the stop, so it says nothing about where any processor was at the stop.

**What it rules out** [inferred]:
- **Any slow onset:** a storm, a starved processor or a lock held across a check before 06:35:20.8. All three ticked normally through the last full period.
- **A staggered stop:** no check ran after 3124. Any processor still taking decrementers after the next period began (about 06:35:22.2) would have run check 3125 and redrawn the row. So all three stopped taking decrementers between 06:35:20.8 and 06:35:22.2. The network stopped between 06:35:21.6 and 06:35:21.8 (the next ping, 0.2 s later, got no reply) [read].
- **A panic as the cause.** `panicstr` is set as `panic()` begins. Tiger's `Debugger` calls `PESavePanicInfo`, where XenonPE draws the panic text, before it signals the other processors (read 12-08, `0x95ac4` then `0x95b5c`). So a panic after check 3124 either draws its text, or it stops on the panicking processor before that. Then the other two keep taking decrementers and draw check 3125 with `P1`. Neither is on the screen.
  - What remains: a panic whose first step stalls every processor at once, which would be a hardware stall, not the panic.
  - This rests on `XenonPanicScreen` being on in `hw16`. It is one of `rfsen`'s 7 keys (read 12-08), and `hw16`'s plist adds the watch's keys to `rfsen`'s; I did not re-read it today.
- **The band copy's break at half height says little** [inferred]: a pass takes about 542 ms, then about 500 ms of rest. A stop falls inside a pass about half the time.

**What it leaves** [inferred]: all three stopped together inside one period (1.35 s), the network too. Three kinds fit, and the row cannot tell them apart, because nothing ran after the stop:
- **A.** All three spinning with EE off in Tiger's own code: a lock taken in the last second and never released. It could be the TLB-invalidate lock, held at no check but read 0 by `kwread.pl` 0.8 s before the stop, or another spin lock.
- **B.** All three stalled in hardware: a load or store that never completes (GPU memory, a device register), or a checkstop.
- **C.** A processor stuck in one of our own EE-off waits, and the others caught as they wait for it (an IPI or TLB shootdown answer). For example, `XenonSMPIdle`'s spin, whose exit needs the time base to move.

**Not a stalled time base before the stop** [inferred]: the Xbox clock lost about 10 s against the PC's from 05:28 to 06:35 (and about 12 s in 79 min during R1). That is 0.25 %, exactly 49.875 against 50 MHz. The check count, which assumes 49.875 MHz, kept PC time. So Tiger's clock most likely runs on a time base frequency of 50 MHz while the time base ticks at 49.875 MHz. That is a calibration offset, not a stall. I have not read which frequency the firmware passes.

**The one change: live state cells (d18 of the watch)**:
- **What:** each started processor writes its state into its own cell at the right end of the bottom row, straight into the row's GPU memory, at the entry and exit of the paths we own. The cell shows the state at the stop without any check running. The check's text stays as it is.
  - `XenonSMPIdle`'s EE-off spin (XenonSMP.cpp): in the spin, blue; out of it, grey.
  - `handleInterrupt` (XenonInterruptController.cpp): inside an external handler, a colour for each vector class (IPI, USB, Ethernet, GPU, SMC, others); out of it, grey.
  - The watch's decrementer hook: green while inside.
  - The band copy, per band (one call in `gpu`'s `XenonPE_GPU.cpp`, a `shared:` commit of that file alone): magenta while copying a band.
- **What the next hang's photo would then say, per processor:**
  - grey on all three: Tiger's own code (A, or B during Tiger's code);
  - blue: stuck in our idle spin (C, our fix);
  - a vector's colour: stuck in that device's handler (B for that device);
  - magenta: stuck in a store of the band copy to GPU memory (B, the GPU path);
  - green: the watch itself.
  - That splits our code from Tiger's, and names the device if it is one.
- **Cost:** one cell of 8×4 pixels is 32 uncached stores. The row's draw took 1.77 ms for about 30,000 pixels (H3), so 32 stores take about 2 µs. The idle spin pays it twice per 10 µs spin, on idle time only; the interrupts pay it twice per interrupt (about 500 a second per processor).
  - A property keeps the longest cell write. Its limit, written before the sitting: 5 µs.
- **Why not the other options:** a shorter period only narrows when the stop came, and it is already inside one period. The kinds differ in where the processors were, not when. A mark in Tiger's own lock and panic paths would need patching Tiger's code; the cells cover every path that is ours.
- **One sitting:**
  - d18 is built and its host test passes (host lane);
  - Tiger's checks; the stick staged by the holder; a start;
  - H1 to H5, plus the cells' cost, plus the owner's eyes: the three cells are there and changing;
  - then R3 again (the two hangs so far came at 52.6 and 65.0 min).

**Files to read on the Xbox after the default start** (read only, about 5 min, the desk claimed):
- `~/osx360-platform/smp6r/rec.txt` and `load.txt`: the SSD's last fsynced lines against the live copy's 06:35:11;
- `rec.err` and `load.err`;
- `/var/log/system.log` from 05:25:22 on: the last lines before the hang;
- the newest crash log's name and time: the 17th, new since 12-09.

## 2026-12-10: R3: HANG after 65.0 min with three processors (PIR 0, 2, 1) on `hw16`, XenosGPU not loaded; everything stopped at once, the pings too (written by 06:52 by the commit; first headed 06:55, a guessed time; nothing done to the Xbox)

**The run:** three processors from 05:30:22 (PC clock); the STOP at 06:35:51, 30 s without a heartbeat; `r3-start.sh` exit 3. The hang came at about 06:35:21 (PC clock): **65.0 min with three**. Part B, the same three with b22 loaded and no watch: 52.6 min.

**The last signs** (Xbox clock unless marked; it ran about 10 s behind the PC's at the end, after agreeing within 1 s at 05:28, as on 12-09 during R1):
- The last recorder line, 06:35:11 (received 06:35:21 PC): `av=3`, c0 496,449/987,542, c1 15,513/834,361, c2 15,492/840,851. **All three counts rose from the line before**, so all three ran in the last recorded second. `kw=0`.
- The last heartbeat 06:35:10; the last ping reply 06:35:21.6 (PC); none in the last 10 s before the STOP. The pings stopped with everything else, as in B.
- The last lock-word read 06:35:10.79: 0. Over the run 8,030 reads, 2 not 0 (06:14:50 and 06:17:32), never two in a row; the recorder's `kw=` 0 in every line.
- The last `VM` and `TEMP` lines (06:35:10): 5,664 pages free, 10,232 wired; cpu 70.16 °C (the run's highest 70.99 °C), gpu 65.96, fan 27.
- The screen saver from 05:46:00 (`ss=1`), running at the hang.
- The recorder: 3,892 lines with `av=3`, 05:30:20 to 06:35:11, one a second without a gap over 1 s. The readers' sessions restarted only after 06:35:31.

**Against the criteria:** P1 FAIL (STOP), so R3 FAILS; P2 and P3 held to the last line.

**What it says:**
- **b22 is not needed for this hang.** The same three processors hang without XenosGPU, under the hang watch, 65.0 min in against B's 52.6.
- R1 (PIR 0 + 1, 120 min) passed and A (PIR 0 + 2, 120 min) passed; three hang twice. Under the rates of 12-09 R1's pass and these two hangs do not separate "a core with both threads" from "added processors" from "pairs"; R2 (PIR 0 + 2 + 4, three processors, no sibling) still does.
- The kind is on the screen: the owner's two photos, read by the R3 criteria's "At a STOP". The row's last check came within 1.35 s of the stop.

**What was done:** nothing to the Xbox. The desk: note and release as hung at 06:36; the stick not touched by platform. The records: `session-baseline/2026-12-10-hw16-r3/OUT_R3/` on the PC, and on the G5 `records/2026-12-10/r3-hw16/` (the final copy 06:38:26; `rec-live.txt`, `run.log`, `hb.log`, `kw.log`, `rec-xbox.txt` MD5-checked; `rec-xbox.txt` is the 06:28:12 read, as the 06:38 read found the Xbox hung). The SSD's `rec.txt` is read at the next start.

## 2026-12-10: R3 started: three processors (PIR 0, 2, 1) running on `hw16` since 05:30:22 (my claim; the owner's "Yes, go ahead" of 05:10, through the lead)

**The owner's words:** the lead asked at 05:09: "After gpu releases the Xbox, may I make hw16 the stick's default for one start, shut down for your eject press, and then let cpu0, its sibling and one processor on another core run on hw16 through the day?" The owner, 05:10: "Yes, go ahead" (desk note owner 05:10). It covers PIR 0 + 1 + 2 on `hw16` through the day; no fourth processor, no other profile, no restart.

**The state:** `hw16`, booted 05:25:22 by the owner's eject, a cache boot (`BootXCacheHits` 0xc2, 64,661 free pages; the lead's release 05:27), one processor, nothing loaded by hand, no XenosGPU; HEALTH PASS 05:27:01 (the lead).

**The checks (05:27:48 to 05:27:59, `checks.txt`): all PASS.**
- H1: the d17 line and the install line at 05:25:45, 23 s after the boot; XenonPlatform 0.0.5.
- H3: `AliveTicks` 90,367, 88,790, 87,652, 87,885, 87,982 (1.8 ms); `Checks` 113 to 123; `Fires` 0.
- H4: WindowServer 74, loginwindow 126, Dock 195, Finder 197; no `panic.log`.
- H5: one processor; no XenosGPU.
- H2 short (the owner's look at the row) was not asked for separately: the lead's release names the d17 line and 67 checks with 0 fires at 05:26.
- Information: 17 crash logs (16 on 12-09), the same 2,214,232 bytes.

**The start (PC clock; the Xbox clock agreed within 1 s):** GO 05:28:03; the recorder's first line 05:28:09 (`av=1`); the KW stream from 05:28:11 (0). PIR 2 up 05:30:16 (`avail=2`), PIR 1 up 05:30:20 (`avail=3`); "3 RUNNING at 05:30:22".
- S6 05:30:23: `cpus 6/3`; the same GUI pids; no `panic.log`; the hang watch at 227 checks, 0 fires, `Ticks` 106,802 / 766 / 1,796 (cpu1 and cpu2 counting), `AliveTicks` 104,618 (2.1 ms).
- The recorder 05:30:32: `av=3`, c1 and c2 rising, `kw=0`.
- The main watch ends at 16:00:00: 629.6 min with three.
- The records: `session-baseline/2026-12-10-hw16-r3/OUT_R3/` on the PC; every 10 min the Xbox's `rec.txt` (read over SSH) and that folder to the G5 (`records/2026-12-10/r3-hw16/`, `g5copy.sh`).
- The desk: my claim, quiet since 05:30.

## 2026-12-10: R3: part B's three processors (PIR 0, 1, 2) on `hw16` with the hang watch d17, XenosGPU not loaded: criteria (host lane, 05:05 to 05:15, written before any run; the lead's message after 05:00)

**Not without the owner's own words** for this run (three processors), quoted with their time. R1's words (21:05 on 12-09) are used up. The start into `hw16` is the lead's and the owner's.

**What it asks:** part B (PIR 0 + 2 + 1, XenosGPU b22 loaded, no watch) hung after 52.6 min. R1 (PIR 0 + 1, no b22, the watch) passed 120 min. R3 is B's three processors with the watch and without b22.
- XenosGPU not loaded: the lead's choice, and mine too. A hang then names its kind on a row the owner has seen standing (H2 of 12-09) only without XenosGPU. A pass makes b22 the next run's one change.
- [fitted on 12-09, my estimate] The chance of a hang by 16:00 (about 9.5 h with three) is 98 % or more under each rate I fitted: a core with both threads (mean 90 min), each added processor (150 min, so 75 min for two), each pair (450 min, so 150 min for three pairs). By 2 h: 74 %, 80 % and 55 %.
- So a pass to 16:00 says the rate here is far lower than in B. That points at b22, at the watch itself (it runs every 1.35 s on every started processor and draws the row), or at chance (B is one hang). It cannot tell those apart.

**The checks on one processor, after the `hw16` start** (`r3-start.sh` does H1, H3, H4 and H5 in about 30 s; any FAIL starts nothing):
- **H1:** `system.log` has the d17 line ("Hang watch d17 (status row at every check, kept from the screen copy)") and "Hang watch installed on perfIntHook", both 0 to 600 s after this boot's `kern.boottime`; `kextstat` shows XenonPlatform 0.0.5.
- **H2, short, by the owner's eyes (not in the script):** the bottom row is there and its number counts up, about 3 in 4 s. Its shape on one processor:
  `alive c<n> r0 | t <about 387> - - - - - | L0/0 | P0 D- | e <n>/<hex> - - - - - | i <o or I and 4 hex> - - - - -`
  - The full H2 (60 s over Flurry) is not repeated: the same `HW16.ELF` and `XH16.MKE` passed it at 21:05 on 12-09, and H1 names the binary.
- **H3:** 5 reads 3 s apart (`ioreg -c XenonPE -w0`): `Fires` 0, `AliveTicks` at most 500,000 (10 ms), `Checks` rising.
- **H4:** WindowServer, loginwindow, Dock and Finder running; no `panic.log`.
- **H5 (new):** `hw.availcpu` 1; no XenosGPU in `kextstat`.
- The state goes into `checks.txt`: `desk.sh state` (the boot's kind, free pages), and the owner's words.

**The run** (the desk held by platform, quiet):
```
OWNER_WORDS='<the owner's words, with their time>' tools/host/smp6r/r3-start.sh <durable folder>/OUT_R3 16:00
```
- `r3-start.sh` (`d1732e3e`) runs the checks, then `smp6r-run.sh` (`f1c024da`) detached from the shell (it outlives the app, not a PC restart), then waits for it and prints how it ended.
- 120 s on one processor, then **PIR 2 first, then PIR 1**, 2 s apart: B's order (PIR 2 was up 2 h before PIR 1 joined).
- The main watch ends at 16:00 or at a STOP. At 16:00: S1, the records, `smp6r-check.py OUT 3`, then PIR 1 and then PIR 2 stopped, S2.
- The readers as in R1: the recorder with `kw=` (1 s, fsynced), `kwread.pl` every 0.5 s, the ping every 0.2 s, the heartbeat every 2 s, the load loops every 60 s; **the screen saver left alone** (it starts about 20 min in).
- **An early end on the lead's word** (the console needed elsewhere): `touch OUT_R3/.endnow` ends the main watch as if 16:00 had come. The result is then "N h without a hang", not a pass to 16:00.
- After a lost waiting shell: `r3-start.sh --wait OUT_R3`. After a PC restart: `RESUME=1 END_AT=…`, as for R1.
- From the command to three processors: about 3 min (30 s of checks, 120 s of base, the two starts).

**Pass:**
- **P1:** no STOP to 16:00: the heartbeat never misses 30 s.
- **P2:** every recorder line after the third start has `av=3`.
- **P3:** each of the three processors' decrementer counts advances in every recorder line (`smp6r-check.py OUT 3`, T3: 0 lines without an advance); the line rate stays at 99 % or more (T2).
- **P3b:** no `panic.log`; WindowServer, loginwindow, Finder and Dock keep their pids from S0 to S1.
- **P4:** `Fires` still 0 at the end, and `Checks` up by at least 95 % of the main watch's seconds / 1.3455.
- **P5:** PIR 1 and PIR 2 stopped, `av=1`, and `xbox-health.sh --no-gpu-suite` passes (SSH, WindowServer, Finder, Dock, an Ethernet transfer, audio). The Xbox is left on `hw16` with one processor.
- Information, not criteria: the lock-word reads not 0, the temperatures, the screen saver.

**At a STOP:**
- Nothing is done to the Xbox. The lead is told at once; the records go to the G5.
- The owner takes two photos: the whole screen, and the bottom row close up and readable. The owner says whether the pointer moves. The switch-off is the owner's.
- **How the row was while the run was healthy** (three processors; slots are cpu0 to cpu5, and on `hw16` cpu n is PIR n):
  `alive c<n> r0 | t <~387> <~350> <~350> - - - | L0/0 | P0 D- | e <n>/<v> <n>/<v> <n>/<v> - - - | i <m> <m> <m> - - -`
- **Each field at the stop** (the values of the last check before it):
  - `c<n>`: checks since the watch began; n × 1.3455 s after the install line is the last check's time, within 1.35 s of the stop. It is set against the recorder's last line.
  - `r<n>`: records taken. `r0` means the watch never saw one processor stall while the others ran (an all-at-once stop, as in B). `r1` or more: a staggered stop, with a full record above the row (the `hw14` picture), read by the "Kind 1, 2, 3" lines of the entry "the hang watch d15".
  - `t a b c`: decrementers per period for cpu0, cpu1, cpu2. All three at their usual size: all three ran until the last check, so the stop came within one period. **A 0 beside counts:** that processor was silent for the whole last period, so it stopped first. Far above 400: a decrementer storm.
  - `L<hex>/<k>`: the TLB-invalidate lock word at 0x5180 and the checks in a row it was not 0. `L0/0` or `/1`: normal. **`/2` or more: the lock held over a whole period: kind 1** (a stuck TLB-invalidate lock).
  - `P1`: a panic was under way; `D<n>` names the processor in the debugger (`D-`: none).
  - `e <n>/<v>`: external interrupts in the last period, each processor, and the last vector (hex). Tens to a few hundred are normal. **Tens of thousands: kind 2** (a storm); the vector names its source.
  - `i`: `o` = outside `XenonSMPIdle`'s spin; `I` + 4 hex = in the spin, with the low 16 bits of the last time base it read. It says which processors were idle and which were working at the last check; read with the other fields, not alone.
  - **The row missing or partly Flurry:** not expected with d17. Write the possible causes down, without choosing: the stop came during a draw (a few ms of each 1.35 s; 2.6 ms with two processors on 12-09), the watch was off, or something else wrote there. Then smp6r's readers speak alone, as in B.

## 2026-12-09: R1 PASS: PIR 0 + PIR 1 (cpu0's sibling) for 120 min on `hw16` (21:09:38 to 23:09:40; my claim; the owner's 21:05 words)

**The state:** `hw16` (d17, `XH16.MKE` `6baef650…`), the cache boot of 20:58:21. XenosGPU **not** loaded (in part B, b22 was loaded by hand). The screen saver ran from 21:01:39 to the end (`ss=1` in all 7,316 lines). PC-side streams only from 22:26:06 (entry "R1: the PC restarted").

**The result, by the criteria of 11:24 (amended 20:53):**
- **P1: PASS.** There was no STOP.
  - From 22:26:06 to the end, the PC's heartbeat: 1,261 beats, the longest gap 3 s; the ping: 12,653 replies, the longest gap 0.2 s; 0 stalls.
  - For the time before (the hole), `rec.txt`: 7,188 lines in 7,188 s from 21:09:37 to 23:09:24, no gap over 2 s.
- **P2: PASS.** After the start, 0 recorder lines have an `av` other than 2.
- **P3: PASS.** `smp6r-check.py`, T3: the decrementer advanced in every line on both processors (per second: cpu0 270 decrementer and 106 external, cpu1 262 and 17). T2: a line rate of 100.0 %.
- **P3b: PASS.** No `panic.log`. WindowServer 74, loginwindow 95, Finder 159 and Dock 152 kept their pids from the start to S1 and S2. Crash logs: 16 before and after.
- **P4: PASS.** `XenonHangWatchFires` was 0 at every snapshot. `XenonHangWatchChecks` went from 509 (S6, 21:09:42) to 5,860 (S1, 23:09:42): **+5,351**, which is exactly the expected 7,200 s / 1.3455 s (the limit was 5,080).
- **P5: PASS.**
  - `xenon-cpu-start 1 stop` at 23:09:49: `IOCPUState=stopped`, `avail=1` at 23:09:51. S2: 6/1, the same pids, the hang watch at 0 fires with cpu1's count back to 0.
  - `xbox-health.sh --no-gpu-suite --crashes 16` at 23:10 (PC clock): **HEALTH PASS** (desktop processes, 16 crash logs, no panic log, an 8 MiB Ethernet round trip, audio `say` 0).

**Information:**
- **The lock word:**
  - the recorder's `kw=`: 0 in all 7,316 lines;
  - the KW stream (22:26 to 23:09): 5,180 reads, 1 not 0 (value 1 at 22:38:38.248, Xbox clock), never two in a row.
  - This is like A2 and B.
- **The load:** 120 cycles after the start. From L4 on, one loop took about 5.4 to 5.5 s and six loops 18.6 to 19.2 s (L3 at the start: one 12.25 s).
- **Temperatures:** cpu at most 69.57 °C (22:24:10), 69.08 °C at the end; fan 27.
- **Memory:** free pages from 3,167 to 5,256; wired from 9,934 to 10,325; 77 pageouts in all.
- **The status row:** `AliveTicks` 128,562 to 181,799 ticks (2.6 to 3.6 ms) with two processors. `AliveMax` stayed at 297,773 (the first draw).

**What R1 shows and does not show:**
- **Shown:** cpu0 and its sibling, the two threads of core 0, ran 120 min together on this boot with the screen saver and the load loops, without a hang.
- **Against the three readings of 11:24:**
  - If the cause were "a core runs both threads" (mean 90 min), a hang within 120 min had a 74 % chance. Not hanging had a 26 % chance.
  - Under "added processors" (mean 150 min) it was 45 %; under "pairs" (mean 450 min) it was 77 %.
  - One run is weak evidence. It lowers "a core runs both threads" but does not exclude it.
- **Not the same as part B** in two ways besides the processors:
  - XenosGPU b22 was loaded in B (and in A, which passed with 0 + 2), and not in R1;
  - R1 ran d17 with the hang watch, and B ran `rfsen` without it.
  - So R1 against B is not one variable.
- **R2** (PIR 0 + 2 + 4: three processors on three cores, no core with both threads) is the next step that separates the readings. It needs the owner's own words.

**Records:**
- PC: `session-baseline/2026-12-09-hw16-hangwatch/r1-platform/` (`OUT_R1c/`, `rec-R1.txt`, `load-R1.txt`, `MD5SUMS`).
- G5: `records/2026-12-09/r1-hw16/` (MD5s checked).
- Xbox: `~/osx360-platform/smp6r/rec-R1.txt` (`6337d3bb…`) and `load-R1.txt` (`fc3cc711…`), the whole files with the lines after the stop.
- `rec.txt` fetched at the end: `788db46c…`.

**Left:** the Xbox on `hw16` with one processor. The recorder and the load loop were stopped by hand at 23:10 after the end (their records were already fetched). Nothing loaded by hand. The stick was not touched by me (the lead restored `default=rfsen` at 20:59).

## 2026-12-09: R1: the PC restarted at about 22:21; the watchers resumed at 22:26:15 (my claim; the lead's message after 22:24)

**What happened:** this PC restarted at about 22:21 (`uptime` 3 min at 22:25:07). The owner, 22:23 in the lead's thread: "I accidentally shut you down. The program from platform is still running on the xbox, can you save the current run?" (desk note owner 22:24).
- Lost: `smp6r-run.sh` (the driver of R1), the ping, the heartbeat stream, the live copy of `rec.txt`, the KW stream and `kwread.pl` on the Xbox (it ended with its SSH session), and all their files: they were in my scratch folder under `/tmp`, which the restart emptied. That includes `OUT_R1-failed-start` and `OUT_R1b`.
- **Not lost:** on the Xbox, the recorder (`smp6r-rec.pl`, pid 1605, to about 23:17) and the load loop (pid 1607, to about 23:14) ran on. `rec.txt` and `load.txt` are complete there.
- The lead's read-only look at 22:24, under the owner's word: two processors active, the hang watch at 3,833 checks with 0 fires, the screen saver running, cpu 69.4 °C. It copied `rec.txt` (5,537 lines, 21:07:28 to 22:24:20, no gap over 3 s, `kw=0` in all 4,612 data lines) and `load.txt` to `session-baseline/2026-12-09-hw16-hangwatch/r1-saved/`.

**My look at 22:25 (Xbox clock 22:25:03):** `hw.availcpu` 2; recorder 1605 and load loop 1607 running; the last line `22:25:03 av=2`, with `c0` and `c1` both rising; `load.txt` L78. `kwread.pl` was not running.

**The watchers again**, from 22:26:06 (PC clock), started from nothing on the Xbox:
- `RESUME=1 CPUS=none START_AV=2 STOP_AFTER=1 STOP_LIST=1 KW=1 END_AT=1796854180 smp6r-run.sh OUT_R1c 0 45` (`c7e7bab`), in `session-baseline/2026-12-09-hw16-hangwatch/r1-platform/` (on disk, not `/tmp`).
- `RESUME=1` reads `rec.txt`'s last line in place of the start check and starts no recorder, loop or processor. It writes one `logger` line on the Xbox.
- S0 (22:26:09): 6/2 processors; the GUI pids as at R1's start (WindowServer 74, loginwindow 95, Dock 152, SystemUIServer 158, Finder 159, the screen saver 1283); no `panic.log`; 16 crash logs, as at R1's start; the hang watch 3,918 checks, 0 fires, `AliveTicks` 181,799.
- `[resume]`: `22:25:59 av=2 …`. `kwread.pl` again (pid 25321, its first read 22:26:02 on the Xbox clock, 0). "2 RUNNING at 22:26:15".
- The ping, the heartbeat and the live copy of `rec.txt` are running. The Xbox clock is now about 13 s behind the PC (the heartbeat 22:26:11 at PC 22:26:24).
- **The hole:** the PC-side streams have nothing from R1's start (21:07:22) to 22:26:06. `rec.txt` on the Xbox has no hole, and it is the record P1 to P3 are judged on. P1 (the heartbeat) can be judged by the PC only from 22:26:06; before that, `rec.txt`'s line rate and the hang watch's check count stand for it.
- **The end:** the main watch ends at 23:09:40, the planned end (120 min after "2 RUNNING at 21:09:40"). Then, by the same script: S1, `rec.txt` and `load.txt` fetched, `smp6r-check.py OUT 2`, PIR 1 stopped (`xenon-cpu-start 1 stop`), S2. Then `xbox-health.sh --no-gpu-suite --crashes 16`, and the folder copied to the G5 (`records/2026-12-09/r1-hw16/`). The Xbox stays on `hw16` with one processor; no shutdown.

## 2026-12-09: `hw16` on one processor: H1 to H4 PASS; R1 started (21:00 to 21:06, my claim; the lead's messages after 20:58 and 21:05)

**The state:** `hw16` (`HW16.ELF` `bc2efb4c…`, `XH16.MKE` `6baef650…`), booted 20:58:21 by the owner's eject, a cache boot (`BootXCacheHits` `0xc2`, 64,661 free pages), one processor. The lead staged it and restored the stick's default to `rfsen` (20:59); HEALTH PASS 21:00:06 (the lead). Nothing loaded by hand. The screen is 1920×1080: the copy takes about 542 ms a screen in 68 bands, so the row is at rows 1040 to 1055.

**S5 (criteria of 11:24, amended 20:53):**
- **H1: PASS.** `system.log` 20:58:38: "Hang watch installed on perfIntHook at 0x00363ab8: record mapped at 0x8104000" and "Hang watch d17 (status row at every check, kept from the screen copy): … probe on". `kextstat`: XenonPlatform 0.0.5.
- **H3: PASS.** 5 reads 3 s apart (21:00:46 to 21:00:58, Xbox clock):
  - `Fires` 0;
  - `AliveTicks` 88,217, 88,860, 87,882, 87,896 and 87,873 ticks (1.76 to 1.78 ms; the limit 500,000);
  - `AliveMax` 297,773 ticks (6.0 ms), from the first draw, which blanks the whole row once;
  - `Checks` 111 to 120 in 12 s, one per 1.33 s.
  - `Ticks` (cpu0's decrementer count) rose about 288 a second, so the row's `t` shows about 387 a period.
- **H4: PASS.** WindowServer 74, loginwindow 95, Dock 152, Finder 159; SSH; no `panic.log`.
- **H2: PASS by the owner's eyes.**
  - I started the screen saver at 21:01:39 (Xbox clock; `open` of `ScreenSaverEngine.app`, pid 1283, Flurry, 32 % of the processor); `Checks` was 150 then.
  - The lead asked the owner at 21:03: "Is the line there and counting, and may cpu0's sibling start for the 120-minute run?"
  - The owner at 21:05 (desk note owner 21:05): "Yes, start it".
  - Not read by the owner: the exact rise of the check number in 60 s. The 44 to 45 a minute rests on `Checks` (one per 1.33 s in H3's reads).

**S6:** the same answer is the owner's own words for R1: PIR 0 + PIR 1 on `hw16`, up to 120 minutes, hands off. It covers no further processor, no other profile and no restart.

**S7, R1:**
- **The first start (21:05:55, PC clock) stopped itself at the start check.**
  - The recorder (started 21:06:04, Xbox clock) wrote its first line at 21:06:05, just after the run's 3 s check looked for it.
  - So "FAIL: the recorder wrote no line with av=1; nothing more started" (exit 2). No processor was started and the KW stream was not begun.
  - The recorder and the load loop it left running on the Xbox were killed (21:06:47; `logger` line). None was left (21:07).
  - The check now waits up to 15 s more for the first line (`smp6r-run.sh`). The folder is kept as `OUT_R1-failed-start`.
- **R1 started again at 21:07:22 (PC clock, `run.log`'s GO line)**, the same command into `OUT_R1b`: `CPUS=1 KW=1 STOP_AFTER=1 smp6r-run.sh OUT_R1b 120 120`, in my scratch folder (copied to the G5 at the end).
- 120 s on one processor, then `xenon-cpu-start 1` (PIR 1), then 120 min, then PIR 1 stopped.
- **PIR 1 up:** `xenon-cpu-start 1` at 21:09:35, `IOCPUState=Running`, `avail=2` at 21:09:38; "2 RUNNING at 21:09:40". The 120 min end at about 23:09:40.
  - S6 (21:09:42): `hw.availcpu` 2; the same GUI pids as S0 (the screen saver 1283 too); no `panic.log`; the hang watch at 509 checks, 0 fires, cpu1's decrementer count 1,413 and rising, `AliveTicks` 128,562 (2.6 ms; the row now has two processors' fields).
  - The recorder's lines have `av=2` with `c1` rising (21:09:41 to 21:09:43); the KW stream read 0 throughout.
- The recorder `smp6r-rec.pl` `a0792637…` (1 s, fsynced, `kw=`), `kwread.pl` `f54bb9f0…` every 0.5 s, the ping every 0.2 s, the heartbeat every 2 s, the load loops every 60 s; the screen saver left alone (running since 21:01:39).
- The desk: my claim, quiet since 21:05.
- At a STOP nothing is done to the Xbox, and the screen is left for the owner's photos in the morning. At a pass: PIR 1 stopped by the run, then `xbox-health.sh --no-gpu-suite` (XenosGPU is not loaded on `hw16`), and the Xbox left running on `hw16` with one processor.

## 2026-12-09: after the owner's restart: part B's records, Tiger's checks of `XH16.MKE` (20:50 to 20:53, my claim; the lead's message after 20:48)

**The state:** the default `rfsen`, booted 20:44:48 (64,679 free pages: a cache boot), one processor, after the owner's power cycle following the hang of 10:59. Nothing loaded by me.

**Part B's records (S2), read only:**
- Copies beside the originals: `rec-partB.txt` (`6d92953e…`, 3,813 lines) and `load-partB.txt` (`ab1fb712…`). `system.log`'s lines 10890 to 11986 (the hung boot, from just before its kernel start of 06:55 to its last line) are in `system-log-06-55-boot.txt` (`e32dcc9a…`). All three are on the G5 in `records/2026-12-09/run0912/three-xbox/` (`MD5SUMS` checked there).
- **`system.log`:** the hung boot's last line is 10:06:02, "processor_start returned for PIR 1, state 3". Nothing from the kernel or anyone else in the 52 minutes after it, and nothing at the hang.
- **`rec.txt` on the SSD:** the last line is 10:58:22 (Xbox clock). The last line copied live over the network is 10:58:29 (`av=3`, `ss=1`, `kw=0`). So the SSD again lagged 7 s (12-07: 6 s).
- **The last signs, on the Xbox clock** (the offset is 36.6 s, from the last KW read: Xbox 10:58:29.643 at PC 10:59:06.241):
  - the heartbeat 10:58:28;
  - the KW read 10:58:29.643, still 0;
  - the ping reply at about 10:58:29.88 (PC 10:59:06.48).
- **`load.txt`:** the last line is 10:57:40 (L53: one 2.70 s, six 8.22 to 8.36 s).
  - The loops began at :29 each minute (L52 10:56:29, L53 10:57:29), so L54 was due at 10:58:29, within about 1 s of the stop.
  - Its "begin" line is not on the SSD. The SSD lagged 7 s, so its absence says nothing.
  - **A fact for the record, not a cause:** the stop came at the start of a load cycle, when 7 short perl processes start within about a second. Earlier hangs have not been checked against their load cycles yet.

**Tiger's checks of `XH16.MKE` (S3): PASS** (20:52 Xbox clock, in `~/osx360-platform/hw16/`):
- `XH16.MKE` `6baef65093d715fef4eca8be33a519a4` (copied from the G5); the stick's `XRSN.MKE` `92025222…`, read in place and copied.
- `mkextunpack -d`: exit 0 and 8 kexts for each.
- IOGraphicsFamily, XenonAudio, XenonEthernet, XenonFramebufferTest, XenonPCI, XenonSATA and XenonSMC: executable and plist byte-identical. XenonPlatform: executable `35088be6…` (d17), plist `81b7fabf…` (`XHW15.MKE`'s).
- `kextload -n -t -z`: exit 0, "appears to be valid".
- `kextload -n -z -s` at `0x1e4bd000`: exit 0, 0 undefined, symbol file 134,736 bytes. Two controls linked the same way, both exit 0 and 0 undefined: `rfsen`'s XenonPlatform (81,800 bytes) and d15's `f69ef938…` (130,304 bytes).
- `/mach_kernel` `def99c6e…`.

**For R1, prepared:**
- On the Xbox, as in part B: `~/xenon-cpu-start`, `smp6r-rec.pl` `a0792637…`, `kwread.pl` `f54bb9f0…`, `smp6r-load.sh` `526b5b29…`. The run deletes `rec.txt` and `load.txt` at its start; part B's copies are kept.
- `smp6r-run.sh` (`9f5faac`): each snapshot (S0, S6, S1, S2) now has a `hangwatch:` line.
  - It holds the `XenonHangWatch*` properties of `XenonPE`, read with `ioreg -c XenonPE -w0`.
  - `ioreg -l` cannot be used here: it stops at `IODTNVRAM` with "can't obtain properties".
  - Under `rfsen` the line is empty.
  - This is a reader change; nothing on the Xbox changes.
- H1 is amended: `kextstat` shows 0.0.5, the plist's version.

**Left:** nothing loaded or changed; the stick only read. Released at 20:53.

## 2026-12-09: d17 for `hw16`: the screen copy leaves the status row alone; `XH16.MKE` rebuilt (host lane, written by 11:31; the lead's message after 11:25)

**Why:** with d16 the row would be on the screen after only about half of the all-at-once stops. The screen saver paints the frame buffer's row over, and the screen copy writes that band to GPU memory about every 1.24 s (entry below). The screen saver cannot be kept off. The lead asked whether the copy could leave the row alone under `XenonHangWatch`, the default path unchanged without it, and counted it as part of the same change.

**What changed** (two commits on `platform/hw1-hangwatch`; d16's `5555763` and d15's `be517c4` below them unchanged):
- **`5e0cd15`, my files (0.0.5d17):**
  - `xhw_row_span` (the row's rows for a screen height, the layout the draw uses: 688 to 704 at 720 rows) and `xhw_copy_ranges` (a copy's rows without the row's, up to two ranges), in `xenon_hw.c`, host-tested;
  - `XenonPE::hangWatchCopyRanges`: false until the row was drawn once, and while the watch is off (shutdown), so without the key the copy is as before;
  - the first draw blanks the row's whole width once, since that band is no longer refreshed from the frame buffer.
- **`e93256f`, `shared: XenonPE_GPU.cpp`** (the `gpu` thread's file, alone in its commit, through the lead):
  - the timer's band copy asks `hangWatchCopyRanges` before its timed copy;
  - on false it makes the unchanged call with `first` and `end`; on true it copies the ranges it gets, so the row's band (43 of 45 at 720 rows) copies nothing.
  - `refreshFramebuffer()` (the start, the panic path, and the timer without band or interrupt keys) is not touched. So the row is kept only on profiles with a band or interrupt key, as `hw16` (from `rfsen`) has.
- **The frame buffer store is kept:** it costs half the stores of a draw, but `refreshFramebuffer()`'s full copies (at a panic) then carry the row too.
- **Timing, as I see it:** the copy does one band of 45 less per cycle (about 6 ms of copying in about 1.24 s, with interrupts on under `rfsen`'s key). The processors' timing changes by no more than that. I agree with the lead that this is part of making the row visible, not a second variable for R1.

**Checks:**
- **Host test: XHW TEST PASS, 0 failures**, case 9 new.
  - The row is at 688 to 704 for 720 rows and at 1040 to 1056 for 1080.
  - For bands of 32, 16, 8 and 720 rows, the copy's own loop leaves the row uncopied and copies every other row exactly once.
  - Three broken versions each fail with exit 1: the row one text row up (2 failures); the row copied (4); the row above it never copied (3).
- **G5, from clean twice** (`hw17`, `hw17b`; load 0.14): exit 0 and 0 warnings.
  - **XenonPlatform `35088be6fda97ff98c1acf5acb9a5de3`** (193,348 bytes) both times.
  - `nm -u`: **502 imports, the same list as d15's and d16's** (`imports-d17.txt`).
  - One 32-bit `divwu` more (the division by the font height in `xhw_row_span`); no 64-bit division, no float.
- **The archive `XH16.MKE`, now `6baef65093d715fef4eca8be33a519a4` (479,840 bytes):**
  - `XRSN.MKE` with only XenonPlatform replaced, by `repack_kext.py`; the other 7 entries byte-identical.
  - Against `XHW15.MKE` only XenonPlatform's executable differs; the plist is the same bytes (`81b7fabf…`).
  - On the G5 in `~/osx360-build/platform/hw16-mkext/`, with d16's archive beside it as `XH16-superseded-47b24c5a.MKE`; `MD5SUMS` lists all three files.
- **Not done:** Tiger's checks (the Xbox is hung; S3 of R1's criteria), `HW16.ELF` (`firmware`, ordered by the lead in the message after 11:25), staging.

**R1's criteria (below) changed for d17:**
- S3: XenonPlatform `35088be6…`;
- H1: the d17 log line and 0.0.5d17;
- **H2: the row stands for 60 s with the screen saver running** (started by hand, the owner's eyes or two photos);
- H3: judged on `AliveTicks`, since `AliveMax` includes the one-time blanking;
- a missing row after a stop is no longer expected.

## 2026-12-09: the hang watch d16 and its archive `XH16.MKE`; R1's criteria (host lane 11:12 to 11:24, written before any run; the lead's message after 11:10)

**What changed against d15** (commit `5555763` on `platform/hw1-hangwatch`, on top of d15's `be517c4`, which stays as the fallback): one thing, the status row.
- d15 drew its one-line status on the screen's last row only after a first record. A stop of all processors at once (part B, 10:59) leaves no surviving processor to write a record, so its screen kept what was there.
- **d16 draws the row at every check, from the first on**, so a photo after any stop shows the last check.
- The line, in the lead's order (`-` for a processor the hook never ran on):
  `alive c<check> r<records> | t <decrementers in the last period, each processor> | L<word at 0x5180, hex>/<checks it was held> | P<panicstr set: 1> D<debugger_cpu, - for -1> | e <external interrupts in the last period>/<last vector, hex>, each processor | i <idle marks>`
  - The decrementers are counted per period, not as totals. So a processor that was already silent in the last period before an all-at-once stop shows 0 beside the others, a stop that began on one processor and spread within d15's 2.7 s limit, before any record.
  - The idle marks come last: on a 156-column row only they can be cut, and only when the counts are long (a storm).
- How it is drawn: every text cell at each check, background and glyph in one pass; no cell is skipped as unchanged, because WindowServer and the screen saver paint over the row between checks. About 85 to 95 cells for R1's two processors.
- **Its cost is kept:** each draw's time base ticks, published as `XenonHangWatchAliveTicks` and `XenonHangWatchAliveMax` (`ioreg`).
- Unchanged: the period (2^26 ticks, 1.35 s), the limits (`cpu_limit` 2, `beat_limit` 8, `refire` 8, `max_fires` 4), the record, the probe, the keys. The plist is `XHW15.MKE`'s, byte for byte: no new key.

**The period: kept at 2^26 (1.35 s), not 2^25 or 2^24.** The lead asked for a shorter one only if it costs nothing measurable. It does cost something:
- [inferred] A draw of about 12,000 pixels, each a store to the frame buffer and to GPU memory, with interrupts off. At the screen copy's 315 ns a pixel (0.29 s for 921,600 pixels, the lead's finding of 12-06 16:40), that is about 4 ms a draw. At 2^24 that would be three bursts a second, about 1 % of one processor with interrupts off. Not nothing, and not yet measured.
- The limits are counted in periods. A shorter period would need `cpu_limit`, `beat_limit` and `refire` multiplied by 2 or 4 to keep d15's times: a second change.
- What 2^24 would buy, [inferred] from `XenonPE_GPU.cpp` (bands of 16 rows 10 ms apart, then a 500 ms rest: the row's band, 43 of 45, is copied from the frame buffer once in about 1.24 s):
  - With the screen saver (Flurry, full screen, which ran through all of part B), the frame buffer's row is painted over between checks. The GPU's row then keeps the drawn line only until its band is next copied.
  - So at 2^26 the line is on the screen during about 46 % of the time, and at 2^24 about 86 %. Without the screen saver (the first 20 min of a run) about 100 % either way.
  - The line's age at the stop: at most 1.35 s, against 0.34 s.
- **So:** the sitting measures the draw first (H3 below). If `XenonHangWatchAliveMax` stays under about 50,000 ticks (1 ms), a d17 with 2^24 and the three limits times 4 is a small build for the run after R1.

**Checks:**
- **Host test: XHW TEST PASS, 0 failures** (case 8 new; case 7's line updated to d16's).
  - Four broken versions fail, each with exit 1: the first period's count not 0 (1 failure); a count after a park not from 0 (2); `debugger_cpu` -1 not shown as `-` (2); the line cut at 120 columns (1).
  - Six processors fit the 156-column row; in a storm on all six only the idle marks pass column 156.
- **G5, from clean three times** (`hw16`, `hw16b`, and `hw16c` after a comment moved; load 0.09): exit 0 and 0 warnings each time.
  - **XenonPlatform `ff5d2085951663f0ca443394cd58d6c7`** each time.
  - `nm -u`: **502 imports, the same list as d15's** (`imports-d16.txt` against `imports-d15.txt`); none outside `imports-boot-union.txt`.
  - In the changed objects no division or float beyond the four 32-bit `divwu` d15's `XenonPE_Panic.o` already had.
- **The archive `XH16.MKE`, `47b24c5a6b07b897cf592a705f1651b5` (479,008 bytes):**
  - `XRSN.MKE` (`92025222…`) with only XenonPlatform replaced, by `repack_kext.py`; the other 7 entries are byte-identical to `XRSN.MKE`'s.
  - Entry by entry against `XHW15.MKE`: every plist equal (XenonPlatform's too, `81b7fabf…`), every executable equal but XenonPlatform's.
  - On the G5: `~/osx360-build/platform/hw16-mkext/` (`XH16.MKE`, `Info.plist`, `MD5SUMS`). `hw15-mkext/` is untouched.
- **Not done:**
  - Tiger's checks: they need the Xbox, which is hung. They are the first minutes of the sitting (S3 below).
  - `HW16.ELF`: `firmware`, through the lead.
  - Staging (the holder, with the owner).

### R1's criteria (written 11:24, before any run; S3, H1 to H3 and the reading of a missing row changed by 11:31 for d17, entry above)

**Not without the owner's own words** for this run (two processors), quoted with their time. Each step that restarts the Xbox needs the owner's go.

**The sitting, in order:**
- **S1. The owner's power cycle.** The Xbox is hung since 10:59. Off, then the eject button: the default `rfsen`, one processor.
- **S2. My looks at part B's files** (about 5 min, read only, the desk claimed):
  - `~/osx360-platform/smp6r/rec.txt` and `load.txt`: the last fsynced lines against the PC's last live line (10:59:06);
  - `system.log` from 10:58: the last line before the hang, anything from the kernel.
  - Copies `rec-partB.txt` and `load-partB.txt` next to them (R1's recorder writes `rec.txt` again), and all three to the G5 (`records/2026-12-09/run0912/three-xbox/`).
- **S3. Tiger's checks of `XH16.MKE`** (about 5 min, on the same start). Each must pass, or there is no `hw16` today:
  - Tiger's `mkextunpack`: exit 0 and 8 kexts for `XH16.MKE` and for the stick's `XRSN.MKE` (read in place, copied);
  - the other 7 executables and plists byte-identical; XenonPlatform `35088be6…` (d17; `XH16.MKE` `6baef650…`);
  - `kextload -n -t -z`: "appears to be valid"; the no-load link: exit 0, 0 undefined;
  - `/mach_kernel` `def99c6e…`.
- **S4. Staging** by the holder, by the boot safety protocol: `XH16.MKE`, `HW16.ELF`, the XeLL entry `hw16`; then the start into `hw16` on the owner's go. `desk.sh state` names the boot's kind; the record names it.
- **S5. `hw16` with one processor, the first 2 min.** Each must hold, or no R1 on `hw16` (the lead decides: `hw15` is the fallback):
  - **H1:** `system.log` has "Hang watch d17 (status row at every check, kept from the screen copy)" and "Hang watch installed … record mapped"; `kextstat` shows XenonPlatform 0.0.5. (Amended at 20:53 on 12-09, before any run: `kextstat` shows the plist's `CFBundleVersion`, which is `0.0.5` in `XH16.MKE` as in `rfsen`, not the Makefile's 0.0.5d17. The d17 log line names the binary.)
  - **H2: the row stands for 60 s with the screen saver running** (needs the owner's eyes or two photos):
    - I start the screen saver as the console user (`open` of `ScreenSaverEngine.app`, as T0 on 12-08) and note the time;
    - for 60 s the last row stays readable over Flurry, whole and steady, not flickering and not covered;
    - its check number rises by 44 to 45 in those 60 s (60 / 1.3455 s), and `XenonHangWatchChecks` does the same.
  - **H3:** `XenonHangWatchFires` 0; **`XenonHangWatchAliveTicks` at most 500,000 ticks (10.0 ms) in each of 5 reads a few seconds apart**, well under the 31 ms that `cpu_signal_handler` waits for a sender's message (d15's header, [read] at 0x93a10).
    - `AliveMax` is recorded but not judged: it includes the first draw, which blanks the row's whole width once (about 20,000 more pixels).
    - `AliveTicks` and `AliveMax` go into the record: the draw's measured cost.
  - **H4:** SSH, WindowServer, Finder and Dock running.
- **S6. The owner's own words for R1.**
- **S7. R1:** PIR 0 + **PIR 1** (cpu0's sibling), with smp6r's readers as in part B:
  `CPUS=1 KW=1 STOP_AFTER=1 smp6r-run.sh OUT_R1 120 120`
  - 120 s on one processor, then logical 1 (PIR 1), then 120 min;
  - the recorder with `kw=` (1 s, fsynced), `kwread.pl` every 0.5 s, the ping every 0.2 s, the heartbeat every 2 s, the load loops every 60 s;
  - **the screen saver left alone**, as in A, A2 and B (it starts about 20 min in).

**Pass:**
- **P1:** no STOP: the heartbeat never misses 30 s over the 120 min.
- **P2:** every recorder line after the start has `av=2`.
- **P3:** each started processor's decrementer count advances in every recorder line (`smp6r-check.py OUT_R1 2`, T3: 0 lines without an advance), and the line rate stays at 99 % or more (T2).
- **P3b:** no `panic.log`; WindowServer, loginwindow, Finder and Dock keep their pids from S0 to S1.
- **P4:** `XenonHangWatchFires` still 0 at the end, and `XenonHangWatchChecks` up by at least 5,080 (5,351 expected in 120 min; 95 %).
- **P5:** at the end PIR 1 is stopped (`STOP_AFTER=1`), `av=1`, and `xbox-health.sh` passes: SSH, WindowServer, Finder, Dock, an Ethernet transfer, audio.
- Information, not a criterion: the lock-word reads not 0 (A2: 3 of 10,786; B: 3 of 9,500, never two in a row).

**At a STOP:**
- Nothing more is done to the Xbox. The owner photographs the whole screen and the last row close up, says whether the pointer moves, then switches off.
- **The row is there** (`alive c…`):
  - the check number: the watch's age at the last check (× 1.3455 s);
  - `t`: a 0 for one processor beside a count for the other means that processor was already silent for a whole period before the stop;
  - `L`: the lock word, and held over 1 means kind 1 (a stuck TLB-invalidate lock);
  - `P1`: a panic was under way (`D` names the processor in the debugger);
  - `e`: tens of thousands a period means kind 2 (a storm), and the vector names its source;
  - `i`: `I` with 16 bits means that thread was in `XenonSMPIdle`'s spin.
- **The row is missing or partly Flurry:** with d17 the screen copy no longer writes the row, so this is not expected after H2 passed. Possible causes, to be written down, not guessed between: the stop came during a draw (about 4 ms of each 1.35 s), the watch was off, or something else wrote GPU memory there. Then smp6r's readers speak alone, as in B.
- **A full record on the screen** (a staggered stop, the `hw14` picture): read it by the "Kind 1", "Kind 2" and "Kind 3" lines of the entry "the hang watch d15".
- **The hang time, set against R1's start:** the chance of a hang within 120 min is 74 % if the rule is cores running both threads (mean 90 min), 55 % for added processors (150 min), and 23 % for pairs (450 min). R1 alone separates the rules weakly; R2 (PIR 0 + 2 + 4: never, 75 and 150 min) makes the pair.

## 2026-12-09: the console part: the records, `pmset`, `getenv`, `tbcheck` on one processor, Tiger's checks of `XHW15.MKE` (07:42 to 07:55, my claim; the lead's message after 07:11, point 1)

**The state, named:**
- The default `rfsen`, the cache boot of 06:55:54 (64,679 free pages, `BootXCacheHits` `0xc2`).
- XenosGPU loaded by hand at `0x1ea68000`: b22, by the lead's release of 07:33.
- One processor running (`hw.ncpu` 6), no `panic.log`.
- The menu's `kboot.conf` is `7cc608c9…`, `default=rfsen`.
- Nothing loaded by me.

**The records, copied read-only** (07:43) to the G5, `~/osx360-build/platform/records/2026-12-08/` (`MD5SUMS` verified after the copy):
- **`hw14/`:**
  - `rec.txt` (102,868 bytes, the last line 18:01:22), `load.txt` (last line 18:00:43), `chk-temp.txt`, `xhwbeat.txt`;
  - the recorder and load scripts as they ran;
  - `system-log-17-38-boot.txt`: lines 10562 to 10716 of `system.log`, from the hung boot's kernel start (17:38:44, 64,663 free pages) to the next boot.
- **`k1/`:**
  - `system-log-07-08-boot.txt`: lines 9705 to 10466, the `smp6c` boot of 07:08:29 (64,645 free pages), to the next boot;
  - `smp6r-rec.pl.k1`, the recorder K1 ran.
  - **K1's own `rec.txt` and `load.txt` are gone:** `hw14`'s run wrote over them in the same folder at 17:46. No other copy is on the Xbox (`~/osx360-lead/k1` holds only a menu).
- `system.log` has not rotated since 12-07 03:15 (1.8 MB), so both boots are in it.

**`pmset -g`:**
- `displaysleep 0`, `disksleep 0`, `sleep 0`, `powerbutton 1`.
- No idle timer of the power manager is set, so none can have started at 20 minutes. The screen saver's start is its own.

**`u90002d14/90002ca8` (cpu5's sample in `hw14`):**
- The Xbox has no `nm` or `otool`, so its `libSystem.B.dylib` (`04e90098…`) was read on the G5. The copy stays in `~/osx360-build/platform/hang-dis/` and is never committed.
- [read] `0x90002c90` is `_getenv`. pc `0x90002d14` is in its loop over the environment strings, and lr `0x90002ca8` is right after its first call.
- So cpu5's last user sample was ordinary library code.

**`tbcheck` on the one processor, criterion X1 (written 12-08 08:24):**
- Run with nothing loaded and the load below 0.5 at the start (0.30), mode 64 from 07:44:40 and mode 32 from 07:49:40, 300 s each.
- **X1: PASS in both modes:** 0 backward reads and 0 spurious zero low words.
- The carries match the high word's advance: 4 in mode 64 (`0x22` → `0x26`) and 3 in mode 32 (`0x26` → `0x29`). At 50 MHz, 300 s holds 3.5 carries.

| Mode | Reads | Per second | Carries | Zero low (at a carry / spurious) | Backward | Largest step |
| --- | --- | --- | --- | --- | --- | --- |
| 64 | 11,439,964,160 | 38.1 M | 4 | 4 / 0 | 0 | 4,289,361 ticks (85.8 ms) |
| 32 | 3,312,451,584 | 11.0 M | 3 | 0 / 0 | 0 | 20,128,772 ticks (402.6 ms) |

- Both loops read slower than the time base ticks (50 MHz). So not every tick is sampled, and mode 32 read none of its 3 carries at a low word of exactly 0. This is not a fault.
- The largest steps are times the loop was not running. 402.6 ms in mode 32 came about 214 s in, near 07:53:14. What ran then is not known.
- **What this closes**, by the limits written on 12-08: on this thread, in user mode, the time base never went backward and never read a spurious 0 in 7 carries. It does not cover reads by the kernel, other threads, six processors, or heat.
- Records on the G5: `~/osx360-build/platform/records/2026-12-09/tbcheck/` (`tb64.txt` `332e168b…`, `tb32.txt` `2f20a885…`).

**Tiger's checks of `XHW15.MKE`:** PASS at 07:43 (`b740e4c1…`) and again at 07:55 for the final `70be8a98…` (entry "the hang watch d15").

**Left:** nothing loaded or changed. Files only, in `~/osx360-platform/hw15/` and `~/osx360-platform/tbcheck/`. The stick was not written. Released at 07:55.

## 2026-12-09: what a core's two threads share that Tiger or our code treats as per processor (host lane, one pass, written by 11:09; the lead's message after 11:03)

[read] means read in rfsen's XenonPlatform source (`bdee019`) or in Tiger 10.4.11's `mach_kernel` (def99c6e). [inferred] means concluded from what was read. [not read] means neither: what Xenon itself shares (the TLB, the time base, the HIDs) is the lead's list, not checked against a Xenon document here.

**1. Writes that happen once, when a thread starts.** When PIR 1 starts, they hit core 0 while cpu0 runs. All of them ran at 10:06:31, 52 min before the hang.
- **Our release loop** [read, `XenonSMP.cpp` `kReleaseLoop`]: the released thread runs `tlbiel` 256 times (0x9C to 0xA4) and once more with L=1 (0xB8), outside the lock at 0x5180.
  - If the TLB is one per core [not read], that clears cpu0's TLB as well.
  - [inferred] Clearing too much is harmless, because entries reload from the hash table.
- **`cacheInit`** [read, 0xaf6c0; called once per thread start]:
  - It takes the lock at 0x5180 and invalidates the whole TLB with `tlbie` and `tlbsync`.
  - On 64-bit it then writes HID0 (bits 8 to 11 cleared, restored at the end to the value read at entry), HID1, HID4 three times, and SPRs 276/277 (SCOM on the 970), with a `dcbf`/`icbi` pass.
  - [inferred] cpu0 ran the same code at boot, so the core's final HIDs equal what cpu0 already had; on core 0 the writes are a transient. Only HID0's end value was read; the 64-bit path's other writes were read in outline only.
- **`cpu_sync_timebase`** [read, 0x93c78, called once from `cpu_machine_init+0xe0`]:
  - The new thread signals cpu0 through `cpu_signal`, takes cpu0's time base value, and writes it with `mttbl 0`, `mttbu`, `mttbl`.
  - Our trampoline skips only `__start_cpu`'s three time base words.
  - If the time base is one per core [not read], PIR 1 set cpu0's time base back by the handshake time.
  - [inferred] cpu0 sits in its signal handler during the write, so its code does not see the moment with the low word 0. The step back is about the length of the handshake.
  - [guess] It may be the same mechanism as the known "a restart after a stop sets the time base back".
- **In A**, PIR 2's start did the same to core 1, where only the waiting PIR 3 was.

**2. Things that are shared while the threads run.**
- **Thread priority:**
  - [read] `XenonSMPIdle` goes low (`or 1,1,1`) only with EE off, for 10 µs, and returns to medium before EE goes on. So no interrupt arrives while the thread is low.
  - [read, hw15's plist, which is rfsen's plus the two watch keys] `XenonSMPIdleLow` is true and `XenonParkLowPriority` is absent. So the park loop's word at 0x60 is `or 1,1,1`, and a waiting thread runs at low priority on every pass.
  - [inferred] In A, core 0 had the waiting PIR 1 at low priority beside cpu0's low-priority idle for 120 min without a hang. Both threads low at once is therefore not enough by itself.
  - [not read] What the core does when both threads are low.
- **Per-core registers written while running:** [read] Tiger writes HID0, HID1, HID4, HID5 and HID6 only on these paths:
  - start and sleep (`__start`, `cacheInit`, `ml_ppc_do_sleep`);
  - power management (`ml_set_processor_speed_*`, `ml_set_processor_voltage`);
  - `machine_idle` (replaced by `XenonSMPIdle` under rfsen);
  - probes, CHUD and diagnostics (`ml_probe_read*`, `chudxnu_*`, `mtspr64`, `fwEmMck`);
  - `ml_phys_read`/`ml_phys_write` and `bcopy_phys`. These set HID4 bit 23 (real-mode cache inhibit on the 970) only for a physical address with `(addr >> 31) == 1`, the 2 to 4 GB window ([read], the `cmpldi cr7` at 0xaf1d0 and 0xacac4).
  - [inferred] Xenon's RAM lies below 0x2000_0000 and its devices above 0x200_0000_0000, so no caller should reach that window. Not checked on the running system.
  - [read] **No write at all** to CTRL (SPR 136/152), TSCR or TTR (921/922). LPCR (318), HRMOR (313) and HDEC (310) are written only in `mtspr64` and CHUD. There is no `tlbiel`, `tlbia` or `slbia` in Tiger.
- **The TLB:** Tiger invalidates with `tlbie` only, under the lock at 0x5180 [read]. If the TLB is one per core [not read], one thread's `tlbie` reaches both threads; it reaches the other cores anyway, so [inferred] nothing new.
- **The interrupt controller:** our code writes each PIR's own registers (priority 0x74 or 0x7C at start and stop; the EOI per interrupt) [read]. A per-thread unit, so [inferred] nothing shared through it.

**3. Ranking for the sibling result** [inferred]:
- Nothing read writes a per-core register, or the time base, on a running system. The shared-state candidates are all one-time writes at the start, 52 min before the hang.
- So for a cause that needs a sibling, the stronger candidates are things the hardware shares and that no code writes, all [not read]:
  - the core's caches and their reservation (`lwarx`/`stwcx.`) under two threads;
  - issue and dispatch;
  - one thread's spin with EE off starving the other at medium priority.
- One check needs only the start: R1's hang time, set against R1's start.

**4. What R1 (PIR 0 + PIR 1) on `hw15` with d15 can and cannot show:**
- **It can show** (only if one processor stops while another still takes decrementers, the `hw14` picture, so that d15 writes a record):
  - the stopped thread's last samples (`srr0`, `lr`, pid and name);
  - whether it was inside `XenonSMPIdle`'s low-priority spin (the idle marks, with their time base value: frozen or not);
  - its external counts per period (a storm or silence);
  - the lock word at 0x5180, and the probe through `cpu_signal`.
- **It cannot show:**
  - **anything after a stop of everything at once** (the B picture). d15 writes its record and the alive line only when a surviving processor sees another stop. With nobody left, its screen keeps what was there before. Then only `smp6r`'s readers speak, as in B, so **R1 should run them too** (the recorder with `kw=`, `kwread.pl`, ping).
  - **the one-time writes at the start** (the time base, `cacheInit`, `tlbiel`), long overwritten in d15's rings by the time of a hang;
  - **any SPR value, or the priority state of a thread that is not in our idle.**
- **Options for the lead** (none built):
  - **d16:** draw the alive line from the first check, not only after a record, so that a photo after an all-at-once stop shows the last check: idle marks, external counts and the lock word of each thread. Whether a drawn row reaches the screen after the screen copy has stopped is [not read].
  - **A key** that skips `cpu_sync_timebase`'s three time base words when the new thread's sibling already runs.
- **Criteria to write before the sitting, with numbers** (a draft):
  - pass = no STOP in 120 min and no processor stop;
  - a hang is read against the means: both-threads rule 90 min, added processors 150 min, pairs 450 min;
  - the record names the kind by the "Kind 1", "Kind 2" and "Kind 3" lines of the entry "the hang watch d15" when it is a `hw14` picture.

## 2026-12-09: three processors (PIR 0, 1, 2), part B: HANG after 52.6 min; everything stopped at once, the pings too; the lock word 0 to the last read (written 11:02)

- **The state:**
  - The same boot as A and A2: `rfsen`'s cache boot of 06:55:54, with XenosGPU b22 (`gpu`'s).
  - PIR 2 had run since 08:04:26, 2 h 55 min at the hang.
  - The screen saver ran all the time (pid 3621, `ss=1` in every line).
- **The run:**
  - B started at 10:05:53. `xenon-cpu-start 1` (PIR 1) returned `0x0`, and `avail=3` at 10:06:31; "3 RUNNING" at 10:06:33.
  - Records: scratchpad `run0912/three/`, and on the G5 under `records/2026-12-09/run0912/three/`. The checksums of `rec-live.txt`, `kw.log`, `hb.log` and `run.log` are the same on both.
- **The end** (PC times; the Xbox's clock was then 37 s behind):
  - The last heartbeat at 10:59:05 (Xbox 10:58:28).
  - The recorder's last line in the live copy: Xbox 10:58:29, received 10:59:05.
  - `kwread.pl`'s last read: Xbox 10:58:29.643, received 10:59:06.241.
  - The last ping reply at 10:59:06.482 (`icmp_seq` 15353). The next ping, 0.2 s later, had no answer, nor any after it.
  - **So all of it ended between 10:59:06.48 and 10:59:06.69, after 52 min 35 s with three.**
  - SSH: "not responding" at 10:59:13, "connect timed out" at 10:59:21, "No route to host" at 10:59:35 (ARP no longer answered).
  - STOP at 10:59:36. Nothing has been done to the Xbox since.
- **The last lines, one a second** (no warning at this resolution):
  - Every processor's decrementer advanced in each of the last 6 lines: cpu0 170 to 203, PIR 1 330 to 486, PIR 2 185 to 217 a line.
  - External interrupts at the usual rates: cpu0 76 to 114 a line, PIR 1 and PIR 2 0 to 5. Over B the averages were 105, 3.2 and 3.0. PIR 1's count was unchanged in the last 2 lines; runs of up to 10 lines occurred earlier in B.
  - At 10:58:20: CPU 71.76 °C, GPU 67.76 °C, EDRAM 62.71 °C, the fan at 27; free pages 10,178, wired 11,453.
- **The lock word:**
  - `kwread.pl`'s last 8 reads (Xbox 10:58:26.140 to 10:58:29.643) were 0, and so was `kw=` in the recorder's last lines.
  - Over B: `kwread.pl` 2 of 6,353 not 0 (10:13:36.463 and 10:14:48.537), the recorder 1 of 3,147 (10:45:40). Each was alone.
- **Against the criteria (addendum 2):**
  - **Kind 1:** "0 in each reader's last four reads while the heartbeat still came" holds. So this hang speaks **against a stuck holder of the TLB-invalidate lock as the start.**
    - It does not exclude one that got stuck after the last read. That read came about 0.45 s before the first unanswered ping.
    - Page faults ran at about 3,700 a second (44.2 M at 10:58:20, against 5.4 M at 08:02). [read] `handlePF` takes that lock in two places; how often a fault passes them is not read. So a pile-up within 0.5 s is possible, not shown.
  - **Kind 2:** no storm built up in the last lines. One would have to start within the last second.
  - **Kind 3:** no decrementer stopped before the end.
  - **Unlike `hw14`:**
    - There, five processors stopped while cpu0 went on and the pings were answered.
    - Here cpu0, which takes the Ethernet interrupts, stopped with the others, within 0.2 s of their last sign.
- **What the lengths say** (addendum 2's table, with the 120-min pass of two):
  - **The joint likelihood** of "two passing 120 min, three hanging at 52.6 min", by the rule for the rate, for a six-processor mean of 29.9 min (and of 54 min):
    - with the added processors: 0.0030 (0.0032);
    - with the pairs: 0.0036 (0.0026);
    - three at once: 0.0015 (0.0009).
  - **So three are enough.** A pile-up that needs more than three processors is now the least likely of these.
  - **The only change from the 120-min pass to this hang is PIR 1, cpu0's sibling on core 0.** This was the point of starting PIR 1 last (the 07:58 addendum).
  - **A fourth rule fits best: the rate goes with the cores that run both threads.** Six processors have 3 such cores, three have 1, two have 0.
    - Its likelihood is 0.0062 (0.0045).
    - It predicts a mean of 90 (162) min with three, and no hang with PIR 0 + PIR 2.
    - [guess] One hang does not decide it.
  - **Two runs would separate the rules:**
    - **PIR 0 + PIR 1** (one core, both threads): both-threads 90 min, added processors 150, pairs 450.
    - **PIR 0 + PIR 2 + PIR 4** (three cores, one thread each): both-threads never, added processors 75, pairs 150.
    - Each needs the owner's own words and a fresh boot. The hang watch d15 (`XHW15.MKE`, queue 43) under one of them would name the kind.
- **Aside, the clock:**
  - The Xbox's clock lost 27 s against the PC in 2 h 57 min. The offset was 10 s at 08:02, 19 s at 09:04, 28 s at 10:05 and 37 s at 10:59: 9.2 s an hour, 0.25 %.
  - That is the ratio of 49.875 to 50 MHz, the same with two and with three processors. It matches queue 22 (the firmware's declared time base, 50,000,000 instead of 49,875,000). It is not a sign of kind 3.
- **Left on the Xbox:**
  - It is hung, and needs the owner's power cycle.
  - Nothing was loaded by platform, and the stick is untouched.
  - B's `rec.txt` and `load.txt` (fsynced) and `system.log` can be read after the restart. They show whether the SSD kept a later line than the network did.
- **Next step:**
  - After the owner's restart, read B's `rec.txt` and `load.txt`, and the end of `system.log` from 10:58.
  - Propose the two separating runs to the lead.
  - The host lane goes on.

## 2026-12-09: two processors, part A2: PASS (60 more min, 09:05:11 to 10:05:14; 120 min with two in all); part B, three processors, started 10:06:33 (written 10:06)

- **A2** (the same boot; no processor started; both lock-word readers on; records in `run0912/two-b/`):
  - **P1, no hang: PASS.** 1,768 heartbeats, the longest gap 3 s; 17,371 ping replies, the longest gap 0.2 s; no MISS and no STALL.
  - **P2, no processor stop: PASS.** No decrementer stood still in 3,601 lines.
    - cpu0: 379 decrementers and 106 external interrupts a second.
    - PIR 2: 278 decrementers and 12 external interrupts a second.
  - **P3, the record complete: PASS.** 3,601 lines for 3,601 s (100.0 %), no gap over 2 s.
  - **The load:** 60 cycles; `one=` 2.69 to 3.46 s, `six=` 10.67 to 11.74 s (L1 the slowest).
  - **The rest:**
    - CPU 70.59 to 72.00 °C (the highest at 09:58:10).
    - Free pages 10,278 to 9,884; wired pages 11,412 to 11,457.
    - S1: as at S0 (no `panic.log`, crash logs 16, the same pids). The screen saver ran all the time.
  - **The lock word, the baseline:**
    - `kwread.pl`: 7,185 reads, 2 not 0 (09:45:41.290 and 09:48:16.137, Xbox times), each 1 and each alone.
    - The recorder: 3,601 reads, 1 not 0 (09:40:16, `kw=1`).
    - So 3 of 10,786 reads, 0.03 %, and no run of two. The criterion "not 0 in two or more reads in a row" stays usable.
- **Two processors, the total:** 120 min (A and A2), no hang, no processor stop.
  - By the table in addendum 2, a pass this long had a chance of 45 % if the rate went with the added processors (64 % counting `smp6c`'s pass), and 77 % with the pairs.
  - So it decides nothing alone. For comparison, each of the five runs with six since 12-07 hung within 48 min.
- **Between A2 and B** (`between.sh partA2`, Xbox times):
  - 10:05:02: A2's record kept as `rec-partA2.txt` and `load-partA2.txt`; its recorder and load stopped.
  - 10:05:04 to 10:05:07: the read test, `'Hagfish '`, six reads 0.
  - The heartbeat's gap from A2 to B was 39 s: the last at 10:05:15 PC time, the first of B at 10:05:54.
- **B** (`START_AV=2 CPUS=1 KW=1 STOP_AFTER=1 STOP_LIST="1 2"`, base 30 s, 353 min; records in `run0912/three/`):
  - GO at 10:05:53; the recorder's first line at 10:05:29 Xbox time, `av=2 … kw=0`; `kwread.pl`'s `'Hagfish '` at 10:05:30.992.
  - `xenon-cpu-start 1` (PIR 1) returned `0x0` and `avail=3` at 10:06:31; "3 RUNNING" at 10:06:33.
  - The time is up at about 15:59:33. Then logical 1 and 2 are stopped, S2 is taken, and `xbox-health.sh` runs.
- **Next step:** watch B. At a STOP, nothing is done to the Xbox, and the lead is told at once.

## 2026-12-09: two processors (PIR 0 + PIR 2), part A: PASS, 60 min (08:04:28 to 09:04:31); A2 started 09:05:04 with the lock-word readers (written 09:05)

- **The state:**
  - `rfsen`'s cache boot of 06:55:54, XenosGPU b22 (`gpu`'s), one processor.
  - The screen saver was already running at the start (pid 3621) and ran the whole hour (`ss=1` in all 3,721 lines, the same pid).
  - Platform's claim was quiet from 08:01.
  - The owner's words: 07:26, "yes" (the desk's owner note).
- **The run:**
  - 120 s on one processor from 08:02:14.
  - `xenon-cpu-start 2` returned `0x0`, and `avail=2` at 08:04:26.
  - "2 RUNNING" at 08:04:28; "TIME UP" at 09:04:31.
  - Records: scratchpad `run0912/two/`, and on the G5 under `records/2026-12-09/run0912/two/`.
- **P1, no hang: PASS.** 1,827 heartbeats, the longest gap 3 s; 17,961 ping replies, the longest gap 0.2 s; no MISS and no STALL.
- **P2, no processor stop: PASS.** In 3,597 lines neither started processor's decrementer stood still.
  - cpu0: 356 decrementers and 97 external interrupts a second.
  - PIR 2: 303 decrementers and 9 external interrupts a second.
  - No line with another `av` than 2.
- **P3, the record complete: PASS.** 3,597 lines for 3,597 s (100.0 %), no gap over 2 s.
- **The load:**
  - 60 cycles finished after the start.
  - `one=` from 2.64 to 4.88 s, `six=` from 10.74 to 11.39 s (cycle L3, the first after the start, is the slowest).
- **The rest:**
  - **Temperatures:** CPU 68.11 to 71.39 °C (the highest at 09:01:30), GPU at most 67.05 °C; the fan at 27, ten times 28.
  - **Memory:** free pages 9,213 at 08:02:20 and 10,755 at 09:04:10; wired pages 11,300 and 11,376.
  - **Snapshot S1:** no `panic.log`; crash logs 16 with 2,214,232 bytes, as at S0; loginwindow, WindowServer, Dock, SystemUIServer, Finder and ScreenSaverEngine with the same pids as at S0.
- **The snapshot's `kexts:` line garbled** in S0, S6 and S1 (`awk` under Tiger's shell). The kexts are in the raw lines; fixed for A2 on.
- **Between A and A2** (`between.sh partA`, Xbox times):
  - 09:04:32: A's record kept as `rec-partA.txt` and `load-partA.txt`; A's recorder (pid 4264) and load (pid 4266) stopped.
  - 09:04:35 to 09:04:38: the read test. `SIG` read `'Hagfish '` at 0x5000, so the kernel maps low memory one to one and the word at 0x5180 is the right one. Six reads, all 0.
  - The heartbeat's gap from A to A2 was 32 s: the last at 09:04:33 PC time, the first of A2 at 09:05:05. No ping ran during it either: A's stopped at 09:04:34, and A2's started at 09:05:05.
- **A2** (`CPUS=none START_AV=2 KW=1`, 60 min):
  - GO at 09:05:04; the recorder's first line at 09:04:49 Xbox time, ending in `kw=0`.
  - `kwread.pl`'s first line 09:04:50.559, `'Hagfish '`; "2 RUNNING" at 09:05:11.
  - The added processor (PIR 2) stays running into A2 and B. It is stopped only at the end, as the criteria say.
- **Next step:** A2 until about 10:05; at a pass, `between.sh partA2`, then B (three processors until 16:00).

## 2026-12-09: two, then three processors on the running default: criteria (written 07:46 to 07:52, before any run; the lead's message after 07:11, point 4)

**Not without the owner's own words** for this run (more than one processor), quoted with their time by the lead.

**A hang today cannot be undone until the owner is back.** Nobody is at the console, so the Xbox would stay hung, and console work ends for every thread for the rest of the day. I propose it as the day's last console work, after `network`'s `nw5c` steps and anything `gpu` still needs there. The order is the lead's to set.

**The state:**
- The running default `rfsen`: the cache boot of 06:55:54 (64,679 free pages).
- XenosGPU loaded by hand: b22, by the lead's release at 07:33.
- One processor; nothing loaded by me.
- A test for the record names this state.
- d15 is not on it (no stick change and no start today). So a hang leaves no record on the screen. What is left is the recorder's file on the SSD, its lines over the network, the pings and the heartbeat.

**The processors:**
- How they are numbered:
  - [read] Under `rfsen`'s thread mask (all six), a processor's logical number is its PIR's rank in the mask (`XenonSMPLogicalForPIR`), so logical n is PIR n.
  - `~/xenon-cpu-start n` (MD5 `d085ca0b…`) sets `IOCPUState` on the processor with IOCPUNumber n.
- **Two:** PIR 0 (cpu0, core 0) and **PIR 2** (core 1, thread 0): another core, and no thread sharing a core.
- **Three:** on the same boot, after two pass. Add **PIR 1**: core 0's second thread, cpu0's sibling.
- [guess] Why this order:
  - The leading kinds have a form across cores. Every core takes part in `tlbie` and `tlbsync` under the TLB-invalidate lock. The time base and the IPIs also cross cores.
  - In `hw14` cpu0's own sibling stopped too, so the pattern is not "everything outside core 0".
  - Two cores with one thread each test the cross-core paths alone. The third adds the sibling on cpu0's core.

**How long:** 60 min with two, then 60 min with three; about 2 h 10 min in all, with the 2 min base and the checks.
- [measured] Six processors hung after 28.5, 35.3, 25.3, 47.9 and 12.4 min (12-07 to 12-08).
- [measured] `smp6c` once passed 121 min with six (11-25).
- 60 min is longer than every one of those hangs. With fewer processors the rate is not known.

**The recorder** (`tools/host/smp6r/`, as in `hw14`'s Part 2; today's changes are in the commit of this entry):
- On the PC, for two: `CPUS=2 smp6r-run.sh OUT2 120 60`.
- On the PC, for three: `START_AV=2 CPUS=1 STOP_AFTER=1 STOP_LIST="1 2" smp6r-run.sh OUT3 0 60`.
- The PC side: a heartbeat every 2 s over SSH, a ping every 0.2 s, and the recorder's lines over the network.
- On the Xbox, `smp6r-rec.pl` runs as root and writes one line a second, fsynced. Each line has the time, `hw.availcpu`, each processor's external and decrementer counts, and the screen saver's pids.
- Every 10 s it adds the `VM` line (new: `free=` and `wired=`, the pages free and wired down) and the `TEMP` line.
- `smp6r-load.sh`: every 60 s one perl loop alone, then six at once.
- New: snapshot S0 also keeps `kextstat`'s lines that are not Apple's.
- **The screen saver is left alone.** It starts about 20 min into each run whatever its setting, and every hang came with it running.
- Each OUT folder goes to the G5 (`~/osx360-build/platform/records/2026-12-09/`): at the end, or at once at a STOP.

**Pass, for each part:**
- **P1:** no STOP. The heartbeat never misses 30 s, over the full 60 min.
- **P2:** every recorder line after the start has `av` 2 (then 3).
- **P2:** each started processor's decrementer count advances in every line (`smp6r-check.py OUT N`, T3: 0 lines without an advance).
- **P2:** the line rate stays at 99 % or more (T2).
- **P3:** no `panic.log`.
- **P3:** WindowServer, loginwindow, Finder and Dock keep their pids from S0 to S1.
- **P4, after three:**
  - the two extra processors stop: `avail=2`, then `avail=1`;
  - `xbox-health.sh --no-gpu-suite` passes: SSH, WindowServer, Finder, Dock, loginwindow, crash and panic logs, the Ethernet round trip and audio (`say`).
- **Reported, with no criterion:**
  - the ping gaps;
  - the loops' times;
  - the temperatures;
  - the screen saver's start and relaunches;
  - the `VM` numbers, with free and wired pages.

**A hang (STOP):**
- Nothing is done to the Xbox.
- The lead is told at once, by a message and a note.
- The run's files go to the G5, and the desk is released as hung.
- The entry then names:
  - the second of the last recorder line;
  - whether the pings outlived the heartbeat;
  - the last `VM` and `TEMP` lines;
  - whether one processor's decrementer count stopped before the recorder did.

**What each outcome says:**
1. **Two hang:**
   - The stop needs neither six processors nor a sibling thread: two threads on two cores are enough.
   - The next record (d15, with the owner) can then be taken with two, cooler and simpler.
   - No third processor is started.
2. **Two pass, three hang:**
   - The third thread, or the sibling on cpu0's core, is needed.
   - This run cannot tell the count from the sibling. A later run on PIR 0, 2 and 4 (three cores, no siblings) would.
3. **Both pass:** no hang with up to three processors in 2 × 60 min.
   - [guess] This is weak evidence. If the rate falls with the number of processors, a hang may need far longer than 60 min.
   - It says the hang is rarer with fewer processors, not that it is gone.
   - Next: d15 with six (or four), with the owner present.
4. **A panic screen instead:** it waits for the owner's photo, and the entry says when it came.

**At the end, if both pass:**
- The two extra processors are stopped (`xenon-cpu-start 1 stop`, then `2 stop`), so the other threads find one processor.
- [measured, 11-25] The stop path passed three rounds. Its one known bug sets a processor's time base back only when it is started again, and this run does not start it again.
- The base state still needs a fresh boot (the eject).

**Addendum, written 07:58, before the run (the lead's messages after 07:56):**

- **The owner's words:**
  - At the desk, `coordination/xbox/log.md`: "2026-12-09 07:26 | note | owner | 07:26 in the lead's thread: "yes"".
  - It answers the lead's question "May platform run two, then three processors on the running default today?", asked with: if it hangs, the Xbox stays hung until the owner is home; the short jobs go first.
  - It covers two, then three, on this boot, today. It does not cover four or more, another profile, a restart, a shutdown or the stick.
- **Order:**
  - My short jobs are done (07:42 to 07:55).
  - The second processor starts only when the desk log shows `network`'s release after `nw5c`'s Tiger checks, or when the lead says they are dropped.
- **The second processor, what each choice would tell:**
  - **PIR 1 (cpu0's sibling on core 0):** the two threads share one core's pipeline and caches.
    - A hang would point at something inside one core.
    - In `hw14`, PIR 1 stopped while cpu0 went on, so such a cause would have to spare thread 0.
    - A pass would leave every path between cores untried.
  - **PIR 2 (core 1):** two cores, no shared core.
    - It tries what crosses cores: `tlbie` and `tlbsync` reaching the other core under the TLB-invalidate lock (kind 1), IPIs between cores, and the time base of a second core (kind 3, if it is per core).
    - A hang would say that no sibling is needed.
  - **I pick PIR 2 first.** The two leading kinds need a second core to show. PIR 1 then comes third, alone against the hour before, so the sibling is the only change.
- **The recorder's lines** (`smp6r-rec.pl`, one a second, fsynced on the SSD and sent over the network):
  - `HH:MM:SS av=N c0=E/D … c5=E/D ss=N [ssp=pid<ppid:stat]`: E is a processor's external interrupts (per_proc `+0x814`), D its decrementers (`+0x824`).
  - Every 10 s: `VM … zerofill=… free=… wired=…` and `TEMP cpu=… gpu=… fan=…`.
  - The load's own lines: `L<n> begin` and `L<n> one=… six=…`, a minute apart.
- **What counts as a hang:**
  - **STOP:** no heartbeat for 30 s. The run script exits 3, and nothing more is done to the Xbox.
  - **A processor stop:** a started processor's D does not advance in 3 or more lines in a row while the heartbeat goes on.
    - P2 fails, the run goes on to its end, and nothing is done.
    - The record then shows whether cpu0 and user space survive it.
- **What each outcome says about the three kinds** (this boot has no watch, so a full hang cannot name its kind; only the recorder's last lines speak):
  - **A processor stop with user space alive:**
    - Its E racing in the same lines (hundreds of thousands a second): kind 2, a storm.
    - E flat too: interrupts off for good on that processor, from a spin with EE off (kind 1 on that processor alone) or a stopped time base (kind 3). The recorder cannot tell these two apart. d15 can.
  - **Everything stops between two lines** (the `hw14` picture): only that two (or three) are enough, and whether the pings outlive the heartbeat (the kernel still taking interrupts on some processor, as in `hw14` and at 04:58). The kind waits for d15.
  - **No hang:** nothing about the kinds; only that the hang is rarer with these processors (weak, see above).
- **The state, named:**
  - `rfsen`'s cache boot of 06:55:54 (`BootXCacheHits` `0xc2`, 64,679 free pages);
  - XenosGPU b22 loaded by hand by `gpu`;
  - one processor, nothing loaded by me;
  - the screen saver left alone. It may already be running, since no one has used the Xbox since the owner left; the recorder's `ss=` shows it from the first line.
- **At the end, if both parts pass:** the added processors are stopped, as written above.
  - [read] `rfsen`'s XenonPlatform (`bdee019`) has the path: `XenonCPU::haltCPU` → `processor_exit`, then `quiesceCPU` parks the thread.
  - If a stop fails (`avail` does not drop), the processor stays running, and the release says so.

**Addendum 2, written 08:08 to 08:14, during part A's hour and before anything it changes (the lead's two messages after 08:02):**

- **The lengths (the lead's suggestion, taken):**
  - **Two processors for 120 min, not 60:**
    - Part A's hour runs as started (08:04:28 to about 09:04:30).
    - Then part A2 on the same boot, starting no processor: `CPUS=none START_AV=2 KW=1 smp6r-run.sh …/two-b 0 60`.
    - P1 to P3 hold for A2 as for A, on A2's own record.
    - Between A and A2, `between.sh partA` (scratchpad `run0912/`):
      - it keeps A's Xbox-side record as `rec-partA.txt`, and stops A's recorder and load;
      - it puts the new recorder and `kwread.pl` in place, and makes the 3-s read test.
    - The gap with no heartbeat, about 1 to 2 min, is written with its times.
  - **Three processors from about 10:06 until 16:00:**
    - `START_AV=2 CPUS=1 KW=1 STOP_AFTER=1 STOP_LIST="1 2" smp6r-run.sh …/three 30 MIN`, where MIN is the minutes to 16:00.
    - Then logical 1 and 2 are stopped, the snapshot S2 is taken, and `xbox-health.sh --no-gpu-suite` runs.
    - So the console is back on one processor, and checked, before the owner is home.
    - B runs only if A and A2 pass P1 to P3.
  - The owner's words cover these lengths: two, then three, on this boot, today.
- **What the lengths can tell** (a constant rate assumed; the screen saver runs in every phase, as in the six-processor runs):
  - **The six-processor hangs since 12-07:** 28.5, 35.3, 25.3, 47.9 and 12.4 min, a mean of 29.9 min. Counting `smp6c`'s 121-min pass of 11-25 too: 5 hangs in 270 min, a mean of 54 min (in brackets below).
  - **If the rate goes with the added processors** (something each does by itself):
    - the mean time to a hang is 150 (270) min with two and 75 (135) min with three;
    - two pass 120 min by chance in 45 % (64 %), three pass 354 min in 0.9 % (7 %).
  - **If it goes with the pairs of running processors** (six have 15, two 1, three 3):
    - 450 (810) min with two, 150 (270) min with three;
    - passes by chance: 77 % (86 %) and 9 % (27 %).
  - **If it needs three at once** (triples: six have 20, three 1):
    - never with two, 600 (1080) min with three;
    - passes by chance: three, 55 % (72 %).
  - **Reading:**
    - **A hang with two (A or A2):** one added processor on another core is enough. That points at something each added processor does by itself (kind 3, a per-core time base; or a path between cores), not at a pile-up that needs many.
    - **A hang with three before 16:00:** expected under the first two rules. Its time is set against the means above.
    - **Three passing until 16:00:**
      - It rejects "with the count" (0.9 %; 7 % with the older pass) and makes "with the pairs" unlikely (9 %).
      - So the rate falls faster than the processor count. That points at contention that needs more than three processors at once, such as a pile-up behind a lock (kind 1).
- **The lock-word readers (the lead's second message):**
  - **Safe, [read] in Tiger's `mach_kernel`:**
    - **The read path:**
      - `/dev/kmem` is `mmrw` minor 1. It refuses offsets of 0xfff and below.
      - Then `kernacc` → `kvtophys64` → `pmap_find_phys(kernel_pmap)`:
        - `mapping_find` calls only `hw_find_map`, `mapping_drop_busy` and `panic`;
        - so it takes the kernel pmap's search lock shared and a mapping's busy count, with interrupts off for the lookup.
      - Then `uiomove64` → `copyout`, with `MapUserMemoryWindow` and `bcopy`: the path of every `read(2)`.
    - **None of it takes the TLB-invalidate lock.** Only `hw_rem_map` (4 places), `handlePF` (2), `hw_protect_gv` (2) and `cacheInit` touch 0x5180. A fault on the way would be an ordinary page fault.
    - **The recorder already reads `/dev/kmem` 12 times a second** (the per_proc counters), in every recorded run since 12-07, today's included. The readers add 3 reads a second of the same kind.
  - **The word:** the holder stores 1 (no owner) around `tlbie`, `eieio`, `tlbsync` and `sync`, then stores 0. A normal hold lasts microseconds.
  - **Two readers, in two processes, both sleeping between reads (no busy loop):**
    - the recorder adds `kw=` at the end of its 1-s line, on the SSD and in the live copy;
    - `kwread.pl` reads every 0.5 s and prints over its own SSH session into `kw.log`, with the PC's times.
    - Each process's timer sits on the processor it last ran on, so two raise the chance that one outlives the first processor to stop.
  - **The check:**
    - `kwread.pl`'s first line reads `lowGlo`'s verification code at 0x5000. It must read `'Hagfish '`, which shows that the kernel maps low memory one to one.
    - If it does not, the readers run on, but their values are not trusted in the result.
  - **From when:**
    - the 3-s test at the A/A2 boundary, and both readers from A2's start, with the times written;
    - A's first hour ran without them.
  - **What counts:**
    - **The baseline:** the share of reads that are not 0, in A2 and in B. Expected below 1 %.
    - **For kind 1:** at a hang, the word not 0 in a reader's last two or more reads in a row (1 s or more for `kwread.pl`, 2 s or more for the recorder), when the baseline has no such run of two.
    - **Against kind 1 as the start:** 0 in each reader's last four reads (2 s and 4 s) while the heartbeat still came.
    - **Neither:** a reader that stopped with the first processor.
    - The heartbeat and the hang definitions are unchanged.
- **The records on the G5:**
  - `g5copy.sh` copies the run folder every 5 min, with `rsync` and no deletion, to the G5's `~/osx360-build/platform/records/2026-12-09/run0912/`. It has run since 08:11.
  - It touches only the PC and the G5.
- **Changes made during part A, none of them in what A runs:**
  - `smp6r-run.sh`: `CPUS=none`, `KW=1`, self-restarting live and KW streams, and the snapshot's `kexts:` line (it garbled under Tiger's shell in A's S0 and S6).
    - The new file was written beside the running one and renamed into place. A's bash still reads the old inode: `/proc/25996/fd/255` shows "(deleted)".
  - `smp6r-rec.pl` gains `kw=`. A's recorder runs the copy it started with.
  - `kwread.pl` is new.

## 2026-12-09: the hang watch d15 and its archive `XHW15.MKE` (host lane 07:31 to 07:54, Tiger's checks at 07:55; the lead's message after 07:11, point 3)

**The code:** XenonPlatform 0.0.5d15, `7c40b98`, `2ce3cf3` and `be517c4` on `platform/hw1-hangwatch`, pushed.
- It is still behind `XenonHangWatch`, off by default.
- With the key off, the setup returns before any of it. The default only gains one load and one branch in `XenonSMPIdle` and in `handleInterrupt`.

**What a d15 record holds:**
- **Each sample:**
  - the process id and the first 8 characters of its name (thread `+0x25c` → task `+0x194` → proc: pid at `+0x24`, `p_comm` at `+0xc3`; read in Tiger);
  - a repeated pc/lr or thread is printed once, with `xN`.
- **Per hardware thread** (the PIR is measured in the hook with SPR 1023, not assumed):
  - `XenonSMPIdle` marks whether the thread is inside its interrupts-off spin, the spins begun and the last time base read;
  - `handleInterrupt` counts external interrupts and IPIs and keeps the last vector.
- **Each check reads:**
  - per processor: per_proc `+0x814` (external interrupts, shown per period), `+0x80` (the message word), `+0x990` and `+0x998` (signals 0 and 2 handled);
  - the TLB-invalidate lock word at physical `0x5180`, and for how many checks in a row it stayed held;
  - `panicstr`, `debugger_cpu` and `debugger_sync`;
  - the first line of a panic text XenonPE unpacked;
  - the age of each processor's last decrementer, in ms.
- **The screen:**
  - The first record with stopped processors stays on the screen.
  - Later records add their first lines (number, stopped processors and heartbeat, the kernel's words, a panic line).
  - After the first record, each check writes one status line on the last row: the check, the lock count, the heartbeat, each processor's idle mark (`I` and the low 16 bits of its last time base, or `o`), external interrupts per period, and the ticks (cut first, to fit the row's 156 characters at 720p).
- **The probe** (key `XenonHangWatchProbe`, off by default; on in `XHW15.MKE`):
  - After the first record with stopped processors, Tiger's own `cpu_signal` sends each of them one AST message, the same message Tiger sends all the time. It is resolved at run time, so there is no new import.
  - Kept: the message word before, the return value, and the target's IPI count then. The record shows them beside the counts now.
  - **[read] Why not a bare IPI:**
    - `cpu_signal_handler` (`0x939d8`) starts with `hw_lock_mbits` on per_proc `+0x80`. It waits about 31 ms (time-base frequency >> 5) for a sender's message and calls `panic` at `0x93a24` if none comes. So a bare IPI makes the target panic.
    - `cpu_signal` (`0x93844`) writes the message (`+0x84` to `+0x8c`, then `+0x80` = the sender's number | `0xc0000400`) before `PE_cpu_signal`.
    - `cpu_signal` returns 5 when the target is the sender itself, is not running (`+0x16c`), is not ready (`+0x2` bit `0x200`), or its message word stays busy for about 0.5 ms.
    - An AST to a target that already has an AST waiting is counted at the sender (`+0x9a4`) and returns 0 with no IPI.
  - **How to read it:**
    - Return 0 and the target's IPI count moving: it takes external interrupts and runs the IPI handler.
    - The count not moving: no external interrupts get through (EE off, or its controller).
    - Return 5, or a waiting message word (top bits `0xc0`): an earlier message was never taken.
- **[read] For the analysis (kind 2):** an IPI with no message panics its target within about 31 ms. So a storm of stray IPIs would end in a panic, not in a quiet stop. A quiet storm would need a vector other than the IPI, and secondaries admit only the IPI.

**What each kind would show in a d15 record:**
- **Kind 1, the TLB-invalidate lock:**
  - `TLB lock 0x5180` not 0, with its count of checks rising;
  - the stopped processors show `idle out` and 0 external interrupts per period.
- **A panic:** `panicstr` not 0, `debugger_cpu` set, and a `Panic text:` line.
- **Kind 2, a storm:** hundreds of thousands of external interrupts per period on a stopped processor; the last vector names the source.
- **Kind 3, a stopped time base:** `idle IN`, and the status line's 16 bits the same as the first record's `tb` (the spin count frozen).
- **The probe:** for each stopped processor, the return value, the message word, and the IPI count then and now.

**Checks:**
- **Host test: XHW TEST PASS, 0 failures**, with case 7 new. Three broken versions fail:
  - repeats not collapsed: 3 failures;
  - a marks line for a processor never watched: 1;
  - a wrong divisor for the age: 1.
- **G5, from clean twice** (`hw15`, `hw15b`; load 0.27): exit 0 and 0 warnings both times.
  - **XenonPlatform `f69ef9384b1ab7749b877923ab0d87c4`** (187,752 bytes) both times.
  - `nm -u`: 502 imports, the same list as d14's, all in `imports-boot-union.txt`.
  - In the changed objects: no `divd`, `divw`, `divwu` or float.
- **The archive `XHW15.MKE`, `70be8a9843314504fa7047d1054817d0` (477,824 bytes):**
  - It is `XRSN.MKE` (`92025222…`) with only XenonPlatform replaced, by `repack_kext.py`; the other 7 entries are byte-identical.
  - The plist is `XHW14.MKE`'s (`rfsen`'s plus `XenonHangWatch`) with one key added, `XenonHangWatchProbe` true. `plistlib` shows 1 key added, none removed or changed.
  - Copy on the G5: `~/osx360-build/platform/hw15-mkext/`, with `MD5SUMS`.
  - Two earlier compositions are kept there marked superseded: `b740e4c1…` (before the status line had the idle marks; Tiger's checks passed at 07:43) and `8a44597f…` (before the hook's PIR store became a compare).
- **Tiger's checks: PASS at 07:55** (my claim, on the running default; see the console entry):
  - `mkextunpack`: exit 0 and 8 kexts for `XHW15.MKE` and for the stick's `XRSN.MKE` (`92025222…`, read in place and copied).
  - The other 7 executables and plists are byte-identical; XenonPlatform is `f69ef938…`.
  - `kextload -n -t -z`: "appears to be valid". The no-load link at `0x1e4bd000`: exit 0, 0 undefined.
  - `/mach_kernel` is `def99c6e…`.
- **Not done:**
  - an ELF that names `XHW15.MKE` (`firmware`, through the lead);
  - staging (a sitting with the owner).

## 2026-12-09: why five processors stopped in `hw14` while cpu0 went on (analysis, host lane, 07:20 to 07:30; the lead's message after 07:11, point 2)

The owner, this morning, in the lead's thread: "Please analyze the cause for the 6 processor hanging and proceed on the grand plan wherever possible." Nothing here ran on the Xbox.

**How each claim is marked:**
- **[read]** comes from our source, d14's binary (`957035880c6d`), or Tiger's `/mach_kernel` (`def99c6e…`, the G5's copy, `otool -tv`; the disassembly stays in my G5 folder and is never committed).
- **[measured]** comes from a run's record.
- **[guess]** is my judgment.

Nothing is ruled out unless a run ruled it out.

### 1. What the record fixes

- **[measured]** All five took their last decrementer between checks 1031 and 1032 (one period of 1.35 s). cpu0 still ticked at check 1050, about 24 s later, idle. The pings were answered until 18:01:58.66; none from 18:04:30.
- **[read]** A sample is where the processor was when it *took* a decrementer: the interrupted pc and lr. It shows where the processor was before it stopped, not where it stopped.
- **cpu1 to cpu3, 8 of 8:**
  - [read] `0x1804c288` is `XenonSMPIdle+0x58`, the instruction after the `mtmsr` at `0xf284` that turns interrupts on.
  - [read] lr `0x340a8` is `idle_thread` right after `bl _machine_idle`.
  - So each of their last 8 decrementers was taken at the end of an idle spin. This is the normal idle picture, and cpu0's is the same.
- **cpu5, one thread (`012cf6c0`):** [read] every sample is an ordinary point where interrupts come back on.
  - `hw_add_map+0x264` is the `isync` after `mtmsrd r17` at `hw_add_map`'s exit.
  - `0x000af274` is the `isync` after `mtmsrd r10` at the exit of Tiger's physical-access helper behind `ml_phys_read`. The helper has no symbol of its own, so `nm` names it `ml_phys_write_double+0x100`. For RAM addresses it does not touch SPR 1012.
  - `ml_set_interrupts_enabled+0x70`, `zfree+0x20` and `_disable_preemption+0x4` are the rest.
  - d14 `0xe12c` (`wrapPmapEnter+0x344`) is the return from `bl _ml_phys_read` at `0xe128`, in the word-by-word scan loop. `0xe258` (`+0x470`) is that loop's test `i <= 1023`.
  - `hw14` has `XenonPmapFastScan` on (its plist). So that loop runs only for an executable user page in which the fast scan found a `dcbz`.
  - **Reading:** in its last ~40 ms, cpu5 ran one user thread through page faults, a Mach message copy-in (`copyinmsg`) and a `dcbz` patch of an executable page. It was busy, and nothing in the samples is stuck.
- **cpu4, one thread (`012d2ac0`), 8 of 8 in user mode:** pc `0x2b9b40`–`0x2bab64` and `0x56fe30`. That is a program's own code or a bundle's, not libSystem. It cannot be named without the program.
- **`u90002d14/90002ca8`:** user code at the bottom of the `0x90000000` region, where Tiger's shared libraries start. The function needs `nm` of the Xbox's `libSystem.B.dylib`: a look in the next console slot.

### 2. Kind 1: interrupts off for good

- **Tiger's simple locks cannot do it quietly** [read, `0xa3cc0`–`0xa3ddc`]:
  - `hw_lock_lock` and `hw_lock_bit` spin with EE off for 128 time-base ticks, then put the caller's MSR back. That is an interrupt window if the caller had EE on.
  - After `LockTimeOut` they call `panic`. `hw_lock_to` returns a failure instead.
  - **So a stuck simple lock gives decrementers in the lock code, or a panic.**
- **A panic draws our panic screen before Tiger stops the others** [read]. Tiger's `Debugger` calls `PESavePanicInfo` (`0x95ac4`, where XenonPE draws the screen), then `lock_debugger`, then `cpu_signal(…, 2)` to each other processor (`0x95b5c`), then `hw_cpu_sync` (`0x95b7c`), then `draw_panic_dialog` (`0x95b88`).
  - [read] On a receiving processor, signal 2 makes `cpu_signal_handler` count at per_proc `+0x998`, add 1 to per_proc `+0x170` and to `debugger_sync`, and execute `tweq`: a trap into the debugger. I did not read where it waits after that.
  - [read] `cpu_signal` gives up silently if the target's message word (per_proc `+0x80`) stays busy for its timeout (time-base frequency >> 11, 0.5 ms), or if the target is not marked running (per_proc `+0x16c`).
  - **For `hw14` this fits:** four processors stop within microseconds, and cpu0 goes on if its signal failed.
  - [measured] In `hw14` a panic screen at about 18:01:30 would have been drawn over by records 2 to 4 (checks 1034, 1042, 1050). In the four earlier hangs nothing drew over it, and no text was seen.
  - [guess] So a panic is possible for `hw14` alone, and unlikely as the common cause.
- **Spins with no time-out exist in Tiger's VM code** [read]:
  - The TLB-invalidate lock is the word at low address `0x5180`. `hw_rem_map` (4 places), `handlePF` (2; the hash-table miss handler), `hw_protect_gv` (2) and `cacheInit` take it with `lwarx`/`stwcx.`.
  - They wait for it with a plain `lwz; bne` loop and nothing else (for example `0xa0400`–`0xa0414`), with interrupts and translation off.
  - The holder keeps it across `tlbie; eieio; tlbsync; ptesync` and then stores 0.
  - [guess] **If one holder never gets past `tlbsync`/`ptesync`, every processor that next needs the lock stops with EE off, one after another.** An idle processor stops once it runs anything that needs the lock. cpu0 stops when it next needs it: here after about 29 s, in K1 and on 12-07 within 2 s (the pings), depending on what it runs.
  - [guess] Why a `tlbsync` would not complete on this chip is not known. Nothing in our code issues `tlbie`; only the start path uses `tlbiel`.
  - [not read yet] The other spins in `hw_vm.s` (the PTEG locks, the pmap search locks).
- **Our code, nothing found** [read]:
  - `XenonSMPIdle`'s EE-off spin ends only on the time base (500 ticks), with no lock.
  - The hook's `lwarx` loop ends at the first reservation.
  - `handleInterrupt` has no wait.
  - The screen copy enables interrupts between bands (`XenonFBRefreshInterrupts` is on in `hw14`).
  - Our `IOSimpleLock`s are Tiger's `hw_lock_lock`: a window or a panic.

### 2b. Added 08:05: the other waits in Tiger's VM code (read during the two-processor run)

How they were found: a scan of `hw_add_map` to `hw_lock_init` (`0x9cf80`–`0xa3c80`) for short backward loops with no `stwcx.`, no time-base read and no call. Each lock below was then read by hand.

- **The physent lock** [read]:
  - It is the top bit of the first word of a physical page's entry. The entry is found through `pmap_mem_regions` (`0x3de300`): each region gives its table's base and first page, and each page has 8 bytes.
  - It is taken by two routines with no symbol of their own:
    - one at `0x9f9e0` (from a page number; 6 callers);
    - one at `0x9fa40` (from a mapping; called by `hw_add_map+0x1b4` and `hw_rem_map+0x238` and `+0x6ec`).
  - Both wait at `0x9fa88` with `lwz; rlwinm.; bne` and no timeout. `hw_protect_gv` has its own such wait at `0xa2fc8`.
  - `hw_rem_map` takes the TLB-invalidate lock while it holds a physent lock. [guess] So a holder stuck at `tlbsync` would also leave that page's physent locked, and everyone next touching that page would wait, interrupts off.
- **The pmap's segment-cache lock**, bit `0x8000` of pmap `+0x24` [read]:
  - `switchSegs` waits for it at every switch into that pmap (`0xa0d68`, `beq++` back to `lwarx` when the bit is clear, else `b` to wait).
  - So do `hw_protect_gv` (`0xa2b08`) and `invalidateSegs` (`0xa0cac`). None of them has a timeout.
- **`invalidateSegs`' wait has the opposite sense** [read]:
  - The word at `0xa0cb4` is `0x40c2ffd4`: `bne` (BO 6, BI 2) back to its `lwarx` at `0xa0c88`, then `b 0xa0cac` to wait again.
  - Apple's public source has the same two lines (xnu-792.24.17, `osfmk/ppc/hw_vm.s`, label `isInv1`: `bne--` to `isInv`, then `b` to `isInv1`), while `switchSegs` uses `beq++`.
  - So a thread that once finds this lock held keeps waiting while the bit is clear. It goes back to `lwarx` only when it reads the bit set, and gets through only if the bit is clear again by the `lwarx`.
  - **Its only caller is `pmap_unnest`** (`0x99828`), which has turned interrupts back on before it (`0x9980c`). [read] So such a thread keeps taking decrementers. It cannot by itself make a processor stop as in `hw14`.
  - [guess] It can hold one thread in `pmap_unnest`, with whatever its callers hold, until another processor takes that pmap's lock again. On a two-processor Mac that needs a narrow race; with six threads there are more chances.
  - d15 would show it as a processor that still ticks, with kernel samples at `0xa0cac`/`0xa0cb0` and the thread's pid and name.
- **`pmap_unnest`'s own wait ends in a panic, not quietly** [read]:
  - For each other processor using the pmap (per_proc `+0x198`), it sets per_proc `+0x1a0` to 1.
  - It sends `cpu_signal(i, 1, 2, 0)`, then waits on per_proc `+0x9c` with `hw_cpu_wcng` and `LockTimeOut`.
  - If the wait fails, it calls `panic` with the string at `0x31080c`.
- **Not identified:** a wait on the low bit of a word at `0xa2e28` (`hw_protect_gv`), and `mapping_drop_busy`'s wait for a busy count of 1 (`0x9fb80`).
- **For d16, if the lead wants it** (cheap reads):
  - each processor's user pmap (per_proc `+0x198`) and its segment-cache word (`+0x24`), at each check;
  - at a record only, a count of locked physents (one pass over the page table entries, about 1 MB of reads).

### 3. Kind 2: external interrupts back to back

- [measured, 11-24] A storm of about 294,000 a second on a secondary starves its decrementer. The hook returns early for anything but the decrementer, so such a storm would look exactly like this record.
- [read] A storm on five at once needs a source asserted toward all five:
  - Secondaries admit only vector 0x78, at priority 0x74 (measured on 11-24). Device vectors are routed to thread 0 only (`enableVector`).
  - Only our code writes a secondary's priority: `initCPUBlock` (0x74), each EOI (back to 0x74) and `parkCPUBlock` (0x7C). No path sets it to 0 after the start.
  - Tiger signals one processor per `cpu_signal`, and our `sendIPI` writes one target bit.
  - So five storms at once need five stuck IPIs, or a fault in the controller. The source has nothing that makes one.
- [measured] The recorder's external counts (per_proc `+0x814`) were normal at 18:01:24, 6 s before the stop.
- Not ruled out by any run.

### 4. Kind 3: the thread not getting anywhere

- [read] `XenonSMPIdle` spins on `mftb` with EE off. **If an idle thread's time base stopped, the spin would never end**, which is exactly cpu1 to cpu3's picture.
- [read, the architecture] The decrementer counts at the time-base rate, so a busy thread with a stopped time base loses its decrementer too.
- [measured] Only one thing is measured: the time bases were "synchronized on all six" at the start (`docs/smp-design.md`). Whether Xenon's time base is per chip, per core or per thread is not established, so cpu0 going on (it shares core 0 with cpu1) rules nothing out.
- [measured] **The low-priority spin alone does not stop a thread.** Every one-processor `rfsen` boot runs thread 0's idle spin at low priority with EE off, beside thread 1 parked at low priority, for hours.
- [read] Nothing of ours writes a thread's run or enable state after the start. I did not search Tiger for it.

### 5. Ranking (my judgment; none shown)

1. **Kind 1 through a spin with no time-out in Tiger's VM code** (the TLB-invalidate lock first).
   - For: stops that cascade within a short time; idle processors stopping when given work; cpu0's survival varying (about 29 s here, also beyond user space at 04:58, under 2 s in K1 and on 12-07); no panic text in four hangs; the three hangs with `VM` lines all ran at the screen saver's 2,500 to 3,000 zero-fills a second, that is, constant page-table work.
   - Against: no known reason for the holder to stick.
2. **A panic on one of the five whose signal to cpu0 failed.** For: four stop within microseconds. Against: no text in the four hangs without the watch.
3. **Kind 3, the time base or decrementer of the five.** For: it fits the idle three exactly. Against: nothing explains five threads at once, and it does not by itself stop user space.
4. **Kind 2, a storm on five.** Against: the source has no shared trigger.

### 6. What the next record must show (this is d15, point 3)

- **The lock word at `0x5180`**, and how many checks in a row it has been held.
- **`panicstr`, `debugger_cpu` and `debugger_sync`.**
- **For each processor:**
  - the external count per period (per_proc `+0x814`) and the last vector our handler took;
  - the idle marker: inside the spin or not, the spin count, the last `mftb` read;
  - per_proc `+0x80` and `+0x998`;
  - the time of its last decrementer in ms.
- **For each sample:** the process id and name (thread `+0x25c` → task `+0x194` → proc `+0x24` and `+0xc3`, offsets read from `get_threadtask`, `get_bsdtask_info`, `proc_pid` and `proc_selfname`).
- **What each kind would show:**
  - Kind 1 by the lock: the lock held for checks on end, every idle marker outside the spin, external counts flat.
  - A panic: `panicstr` set.
  - Kind 2: external counts in the hundreds of thousands per period.
  - Kind 3: idle markers inside the spin with frozen `mftb` values.

## 2026-12-08: `hw14` Part 2: HANG at about 18:01:24, 12.4 min with six, 2.3 min after the screen saver started; pings still answered at the STOP

**The run:** `smp6r-run.sh OUT 120 120`, started 17:46:29 on the `hw14` boot of 17:38:25 (entry below). Six processors ran from 17:48:58, the screen saver left alone, and `xhwbeat` (pid 1299) ran throughout.

**What the PC recorded:**

| Time (PC) | Event |
| --- | --- |
| 17:59:04 | The screen saver starts by itself: one `ScreenSaverEngine`, pid 5639, parent 105 (loginwindow in S0), as in K1. It was never relaunched; `ss=1` in all 141 lines after it. |
| 18:01:24 | The last record line (by the Xbox's clock): `av=6`, every decrementer still advancing (+128 to +262 a second on each processor in each of the last 7 seconds), `ss=1 ssp=5639<105:Rs`. |
| 18:01:28 | The last heartbeat arrives ("HB 18:01:24 av=6"). |
| 18:01:35 | SSH's own timeout on the heartbeat session. |
| 18:01:43 | A new SSH connection: "Connection timed out during banner exchange". |
| 18:01:58 | STOP. **The pings were still answered: 51 in the last 10 s, the longest gap 0.5 s over the whole run (4,480 replies).** The run's ping stopped there. |

- **0 misses and 0 stalls before the hang.** There were 405 heartbeats in all.
- Six ran for 12 min 26 s (17:48:58 to about 18:01:24). The screen saver ran for 2 min 20 s.
- **Zero-fill per 10 s with the screen saver:** about 25,000 to 30,000, as in K1 (25,695).
- **Nothing was done to the Xbox after the hang.** The lead was told at once.

**The temperatures (V3, from `rec-live.txt`; 89 `TEMP` lines, 17:46:40 to 18:01:20):**
- **The poll never stopped.** `replies` rose by 1 in every line, from 49 to 137. `T_end` is the line at 18:01:20.

  | Sensor (°C) | Base (17:46:40) | 10 min before `T_end` | `T_end` | Maximum (time) | Span of the last 10 min | Class |
  | --- | --- | --- | --- | --- | --- | --- |
  | CPU | 66.85 | 67.82 | 69.26 | 69.41 (18:00:50) | 1.62 | in between |
  | GPU | 63.00 | 63.85 | 64.97 | 65.01 (18:01:10) | 1.15 | in between |
  | eDRAM | 58.66 | 59.38 | 60.27 | 60.27 (18:01:20) | 0.86 | in between |
  | Chassis | 38.85 | 39.52 | 40.21 | 40.21 (18:01:10) | 0.66 | in between |

- **Not "still rising":** each rose less than 2.00 °C in the last 10 minutes.
- **Not "flat long before":** each reached its maximum within 30 s of the hang.
- **The fan target** went from 27 to 28.
- **The CPU rose 0.92 °C within 40 s of the screen saver's start** (17:58:40 6826 → 17:59:40 6918), the largest step of the run.
- At the hang, the CPU was 2.4 °C over this boot's base, about 3 °C over V0's one-processor level.
- **Reading:** a hang at 69 °C on the CPU, 12 minutes into six, with no temperature crossing visible in the record.

**What the watch shows** waits for the owner's photo. The light comes first, then the whole screen and a close-up that catches both line ends.
- The record should read "record 2 of 4" or higher. Records 3 and 4 follow 8 checks (about 11 s) apart, as long as checks run.
- All six decrementers advanced until the last line. If they stayed so, the record is case (b): "User heartbeat … STOPPED", processors "none", with the samples of all six.

**After the hang (the lead's word on the ping at 18:04, by the delegation; ICMP only):**
- The last reply was 18:01:58.66, from the run's own ping, which stopped at the STOP.
- The new ping ran once a second from 18:04:30 and then once a minute. It got **no reply from 18:04:30 on** (0 of 61 by 18:06:31).
- So the kernel answered for at least 34 s after the last user-space line (18:01:24), and had stopped by 18:04:30.

**The VM lines (the lead's question 1; what they show, nothing more).**
- The recorder's `VM` line holds faults, copy-on-write, zero-fill, page-ins and page-outs. **It does not record free pages.**
- **This run:** up to the last `VM` line (18:01:20, 4 s before the last record line), each 10 s looks like those before:
  - faults about 35,000 to 44,000;
  - zero-fill about 25,000 to 30,000;
  - copy-on-write about 1,700 to 2,700;
  - page-ins 0, page-outs 0.

  Nothing falls or stops. The one exception is **the 10 s in which the screen saver started (17:59:10): 259 page-ins and 42 page-outs**. These are the only page-outs in any recorded run.
- **K1 (`rec-live.txt`):** the last 4 minutes (to 08:01:00) look like the 30 minutes before, at the screen saver's level. Faults about 35,000, zero-fill about 26,000, page-ins 0, page-outs 0 for the whole run.
- **04:58 (`smp6r-ssoff`):** the same pattern to 05:24:10. Faults about 50,000, copy-on-write about 4,700, zero-fill about 28,000. Page-ins 10 every 10 s throughout, page-outs 0 for the whole run.
- **12-07 20:26:** that recorder had no `VM` lines yet.
- **So none of the three shows a counter that falls or stops before the hang** (at 10 s resolution). Whether user threads waited for free pages cannot be read from these lines.
- **Proposed** (not done): add `Pages free` and `Pages wired down` from `vm_stat`, which the recorder already reads, to the `VM` line.

**The photo lookup (the lead's question 2): ready.**
- **The kernel:** the G5 keeps a copy of Tiger's `/mach_kernel` (`~/osx360-build/kernel/mach_kernel.tiger`, MD5 `def99c6e…`, the Xbox's file). Its `nm -n` is in the scratchpad.
- **XenonPlatform d14:** its `__text` was at **0x1803d000** on this boot.
  - The address comes from W4's sample `k1804c288/000340a8`. `XenonSMPIdle` turns interrupts on at `0xf284`, so a timer interrupt lands at `0xf288`: 0x1804c288 − 0xf288 = 0x1803d000, page-aligned.
  - It is confirmed by W2's six other kext samples: `refreshCopyRows` +0x340/+0x350/+0x3a4 called from `handleFramebufferTimer` +0x1b8 (the screen copy), and `wrapPmapEnter` +0x344/+0x350 calling the kernel's `ml_phys_write_double`.
- **W4's pair:** `XenonSMPIdle+0x58`, returning to `_idle_thread+0x88` (after `bl _machine_idle`). `machine_idle` is routed to `XenonSMPIdle` under `XenonSMPIdleLow`. So cpu0 was in the idle loop, and thread `00f8ccc0` was its idle thread (from the context; not looked up).
- **The other kexts' addresses** on this boot (Apple's and the other 6 of ours) were not recorded. Samples there can only be named as "another kext".
- The tool is `tools/host/hangwatch/xhw-lookup.py` (`a7ccf48`, `platform/hw1-hangwatch`).

**The five hangs with six:**

| Hang | Minutes with six | Minutes after the screen saver started |
| --- | --- | --- |
| 12-07 17:37 | 28.5 | not recorded |
| 12-07 20:26 | 35.3 | 24.6 |
| 12-08 04:58 | 25.3 | 12.7 |
| K1 | 47.9 | 32.5 |
| `hw14` | 12.4 | **2.3** |

- The screen saver times: 04:58's 12.7 min is the recorder's `ss=1` time (see `smp6r-rec.pl`'s header); 20:26's 24.6 is the lead's figure; K1's 32.5 is from the entry below.
- **Every hang came with the screen saver running.** This one came the soonest after its start.
- **The pings outlived user space here and at 04:58.** On 12-07 and in K1 they died within 2 s.

## 2026-12-08: `hw14`: W0, the state, Part 1 and V0 PASS; six processors from 17:48:58 (the owner's 17:31 words, through the lead)

**The owner's words** (in the lead's thread, noted at the desk at 17:31): "Xbox is up and running. I have to go in some minutes. can you restart the new 6 processors test with the newly created file. Perhaps this time we find out what is happening."

**W0: PASS at 17:32:37.** It ran on the `rfsen` boot of 17:29:23, inside the lead's claim. Both archives were read in place.
- `XH14.MKE` is `d71edc6e…` and the stick's `XRSN.MKE` is `92025222…`. `mkextunpack` gives exit 0 and 8 kexts for each.
- The 7 other kexts' executables and plists are byte-identical.
- XenonPlatform's executable is `957035880c6d…` (d14). Its plist differs in key order and in `XenonHangWatch` = true.
- `kextload -n -t -z` reports "appears to be valid". The no-load link at `0x1e4bd000` gives exit 0 with 0 undefined symbols.
- `/mach_kernel` is `def99c6e…`.

**The boot:** the lead's clean shutdown 17:34:37, then the owner's eject press. Kernel 17:38:25, a cache boot, 64,663 free pages. The menu is back to `default=rfsen`.

**State: PASS at 17:41:29** (`step-state.sh hw14`, P1 to P5). Processors 6/1; the 7 drivers with XenonSMC 0.0.5d2; the 8 keys; no XenosController; 7 timing lines; the desktop; no `panic.log`. `Checks` went 141 → 145 in 5 s.

**xhwbeat failed first.** It printed "no XenonPE": the platform expert is `!registered, !matched` in `ioreg`, so `IOServiceGetMatchingService` cannot find it.
- The fix takes `IOService:/Xenon/XenonPE`, with a walk of the service plane as fallback (`a838260`, `platform/hw1-hangwatch`).
- The G5 build is `b53d4d4c…`. It was never run on the Xbox before tonight.

**Part 1 (17:42:37 to 17:43:56): PASS.**
- **W2:** the TEST record: "record 0 of 4, check 191", cpu0 95,496 ticks with 8 samples, cpu1 to cpu5 "ticks 0". `Fires` stayed 0.
- **W3:** `xhwbeat 200` as pid 1299. `Beats` went 13 → 17 in 3 s.
- **W4:**
  - SIGSTOP at 17:43:02. `Fires` went 0 → 1 after about 13 s (polled once a second over SSH), with `LastMask` 0.
  - After SIGCONT, `Beats` rose again (29 → 34 → 60), and `Fires` was still 1 after 30 s.
  - **The owner photographed the screen** (through the lead; the photo stays private on the PC). It reads "XenonPE hang watch (no panic): record 1 of 4, check 218" and "User heartbeat: 23 beats, unchanged for 8 periods: STOPPED". cpu0 shows the same pair `k1804c288/000340a8` 8 times; cpu1 to cpu5 have no samples.
  - The first line wraps at the right edge inside the eighth pair. With six processors' lines, a close-up must catch both line ends.
- **W5:** WindowServer, Finder, Dock and loginwindow running; no `panic.log`.

**V0 (17:44:00 to 17:44:50): PASS.**
- 6 `TEMP` lines, all fields numeric. `replies` went 33 → 38, one per line.
- CPU 66.30 to 66.63 °C, GPU 62.49 to 62.67, eDRAM 58.17 to 58.34, chassis 38.33 to 38.52. Fan target 27.

**The run (`smp6r-run.sh OUT 120 120`).**
- **The first start, at 17:45:23, stopped itself before any processor started** (exit 2, "the recorder wrote no line").
  - Its start check took the last non-`VM` line, and that was a `TEMP` line (17:45:30).
  - The fix skips both kinds (`c1d88d9`).
  - The orphaned recorder (root, pid 1588) and load loop (pid 1590) were killed. `xhwbeat` kept running.
- **The second start, at 17:46:29:**
  - S0 at 17:46:32: loginwindow is pid 105.
  - The base: `av=1`, `ss=0`. The `TEMP` lines reach `rec-live.txt` on the PC (4 by 17:47:10; CPU 67.33 °C).
  - The processors 1 to 5 came up, and **six ran from 17:48:58**. S6 shows cpus 6/6 and no `panic.log`, and every decrementer advances.
- **The screen saver:** nobody was at the console to start it, so this is V2's third case, left alone. The owner's last input was at about 17:44 (the photo).

## 2026-12-08: the owner's variant: six processors, the screen saver started by hand, the temperatures; criteria (written by 10:54, before any run; the lead's message before 10:53)

**The variant.** The owner's words, given in the lead's thread and quoted by the lead: "What about my proposal, you activate all 6 processors, we measure the temperature and I start the screensaver manually in the beginning?"
- The lead proposes it as `hw14`'s Part 2, with the screen saver started by the owner once six are up.
- I agree: at a hang, `hw14` gives the watch's record as well as the temperatures.
- On the default `rfsen` the same criteria hold, minus the watch's items.
- Six processors need the owner's own words for the profile named.
- The order on `hw14`: `step-state.sh`, Part 1 (W1 to W5), then V0 to V4 below.

**V0: the temperature lines, on the run's own boot, before six (one processor, about 80 s).**
- The run: `sudo perl smp6r-rec.pl chk-temp.txt 1`, the recorder the run uses, for 1 minute.
- **Pass:**
  - at least 5 `TEMP` lines;
  - every field a number (no `-`);
  - `replies` never lower from one line to the next, and higher in the last line than in the first;
  - all four temperatures within 20.00 to 95.00 °C. This only checks that the reading is sane; it is not a limit for the console.
- **Fail:** no six; the lead is told.
- This is the `TEMP` code's first test on the Xbox: so far it has run only on made-up `ioreg` output.

**V1: the run.** `smp6r-run.sh OUT 120 120`, as Part 2: the screen saver as set, no kills, `xhwbeat` running. The base, 120 s on one processor, gives about 12 more `TEMP` lines: this boot's one-processor level.

**V2: the start by hand.**
- When the run log says `SIX running`, I tell the owner, announce, and wait 5 s. The owner then starts the screen saver within 60 s.
- After that, the owner touches neither mouse nor keyboard: any input ends the screen saver.
- The owner says which way they started it (a hot corner, System Preferences' "Test", or another). I write it down with the time.
- **Pass, the same screen saver as in the hangs:** within 60 s of the owner's start, a record line shows `ss=1` and `ssp=PID<PPID:…`, and the PPID is loginwindow's PID on this boot (snapshot S0's `pids:` line).
  - That is what K1 had: one `ScreenSaverEngine`, PID 6854, parent loginwindow 79.
  - K1 is the only hang with the parent recorded; `ssp` was added after the 04:58 trial.
- **Another parent, or `ss=2`:** the run goes on.
  - I write down the PID, the PPID and the parent's name (one `ps -p PPID -o command`, a look).
  - The run counts as "a screen saver started another way", not as the hangs' screen saver.
- **`ss=0` 60 s after the start:** no `ScreenSaverEngine` process appeared. A "Test" might run the module inside System Preferences itself; I have not read how Tiger does it.
  - The owner tries the other way once.
  - If `ss=0` still: the run goes on as Part 2 with the screen saver left alone, and is recorded as such.
- I note every later new PID, for example loginwindow's own start after an input.

**V3: the temperatures.**
- **The record:**
  - a `TEMP` line every 10 s, from XenonSMC's poll, which also runs every 10 s;
  - a value can be about 20 s old when written: up to 10 s from the poll's reply, and up to 10 s more to the recorder's read.
- **The 2.00 °C threshold:**
  - no source gives the fraction byte's scale (SC-1), so the values hold to the whole degree only;
  - a change therefore counts at 2.00 °C or more;
  - for comparison: on the idle `rfsen` boot of 12-07 08:14, 10 reads moved at most 0.31 °C from one to the next, and 0.64 °C over all ten.
- **`T_end`:** the last `TEMP` line whose `replies` is higher than the line before it (a fresh value).
- **The classes, for each of CPU, GPU and eDRAM:**
  - **Still rising at the hang:** `T_end` is at least 2.00 °C above the value 10 minutes before it, and within 1.00 °C of the run's maximum.
  - **Flat long before it:** the run's maximum came 10 or more minutes before `T_end`, and the last 10 minutes span less than 2.00 °C.
  - **In between:** anything else, recorded with the numbers.
- **The poll stopped:** `replies` stands still for 2 or more lines before the hang. Then the system controller's replies, or XenonSMC's timer, stopped first. The time is a finding of its own.
- **Also recorded:**
  - the fan target (`fan=`) at the start of six, at its highest, and at the end;
  - the rise from the one-processor base to `T_end`.
- **What a class means:**
  - "Still rising" fits a threshold crossed at the hang. It does not prove one.
  - "Flat long before" speaks against a temperature crossing as this run's trigger. It does not speak against heat as a factor.
- **No temperature limit is used.** I know of none from a source, and none is taken from memory.
- **At a pass:** the same numbers over the 120 min. They become the base for the no-screen-saver run, compared minute by minute.

**V4: a hang.** As in Part 2:
- nothing is done to the Xbox, and the lead is told at once;
- the owner looks at the light first (off means the console switched itself off), then takes the photos after about 1 minute.

**The live copy (the lead's question 2): yes, the `TEMP` lines reach it.**
- `smp6r-run.sh`'s `live()` runs `tail -n 0 -f rec.txt` over SSH. It filters nothing and stamps each line with the PC's time.
- The `TEMP` line is written like the `VM` line, straight after it: one `syswrite`, then an `fsync`. K1's `rec-live.txt` holds 300 `VM` lines, so lines written every 10 s do reach the PC.
- No run has carried a `TEMP` line yet: they came after K1. During the base I check `rec-live.txt` for them before I tell the owner to start.
  - If they are missing there, the SSD's copy still has them, fsynced line by line.
  - I tell the lead, and the run goes on.
- At a hang, the live copy can miss the last 1 to 2 s (`tail -f` reads once a second). The SSD copy, read after the power cycle, can miss the last seconds before the hang.

**Reasons against (the lead's question 4).** None is a reason not to run it.
1. **Three differences from the hangs at once.** On `hw14` the run differs in three ways:
   - the watch's hook on every interrupt;
   - an `ioreg` every 10 s by the recorder (new since K1, and in every run from now on);
   - the screen saver from minute 0.

   A hang still counts as a hang. A 120-minute pass says less, because any of the three may have changed the rate.
2. **The `ioreg` every 10 s** is a new process and a registry read under six processors, which no hang had. It is small, but it is not nothing. Without it there are no temperatures, so it stays.
3. **The owner must leave mouse and keyboard alone for up to 2 hours.** An input ends the screen saver, and loginwindow starts it again only after its own 20 idle minutes (as seen on this console). The record would show a gap without the screen saver.
4. **Nothing in the run stops it on a temperature**, and I set no limit, because none comes from a source. If the owner wants one, it has to come from a source.

## 2026-12-08: the timebase check `tbcheck`: criteria (written 08:24, before any run; the lead's message after 08:22)

**What it is:** `tools/host/tbcheck/tbcheck.c`, a 32-bit Tiger tool. `tbcheck [SECONDS] [64|32]`, default 300 s.
- **Mode 64:** one `mftb` reads all 64 bits into one register. This is the read Linux guards with `CPU_FTR_CELL_TB_BUG`.
- **Mode 32:** the `mftbu`/`mftb`/`mftbu` pair.
- **It reports:** the reads, the carries of the low word, the reads whose low word is 0 (at a carry, same tick, or spurious, i.e. below the read before), every read below its predecessor (at most 20 listed, with both values), and the largest forward step.
- **Exit:** 0 when no read went backward, 1 otherwise.

**The G5 control, today:**
- **G1:** built with the 10.4 SDK, 0 warnings, `cpusubtype ALL`. Mode 64, then mode 32, 300 s each, one after the other, with the load below 0.5 at the start.
- **G2, PASS:** in both modes, 0 backward reads and 0 spurious zero low words.
  - The G5 has two processors, and the loop may move between them. A small backward step with a low word other than 0 would be listed with its size, and counted as that, not as the bug.
- **G3:** the carries match the high word's advance, and about 300 s × `hw.tbfrequency` / 2^32. For a G5 at 33.3 MHz that is 2.3, so 2 or 3 carries.
- Reported, with no criterion: reads per second, and the largest forward step.

**The Xbox, later (one processor, the default boot, placed by the lead):**
- Mode 64 for 300 s, then mode 32 if there is room.
- **X1, PASS:** as G2. At 50 MHz, 300 s holds 3 or 4 carries of the low word.

**What a clean run cannot see:**
- reads by the kernel (supervisor mode: the decrementer, the clock);
- reads on other processors and threads (only the thread it runs on);
- a bad read away from the moment of a carry, unless it reads 0 or goes backward. Each carry is sampled only by the reads next to it, so 3 or 4 carries are 3 or 4 chances; a longer run gives more;
- a wrong value that is neither 0 nor backward (a forward jump shows only as the largest step);
- a rate below about one in the number of reads;
- anything that needs six processors, heat, or a load other than this loop's.

So a clean run closes "this processor returns a bad value at a zero low word" only for user-mode reads on one thread, in that many carries.

**The G5 control: PASS** (08:25:02 to 08:35:02):
- **G1:** built with the line in the file's header, with no warnings: `tbcheck` `a04b485472effc45bf00c06856d2bd33`, `cpusubtype ALL`. Mode 64 compiles to one `mftb` and two `rldicl`. The load was 0.17 at the start.
- **G2:** 0 backward reads and 0 spurious zero low words in both modes.
- **G3:** `hw.tbfrequency` is 33,330,460. Mode 64 saw 2 carries, matching the high word 0x2da → 0x2dc; mode 32 saw 2, matching 0x2dc → 0x2de. Both carries in each mode were also read exactly at a low word of 0. The loop reads faster than the timebase ticks, so every carry is sampled.

| Mode | Reads | Per second | Carries | Zero low (at a carry / spurious) | Backward | Largest step |
| --- | --- | --- | --- | --- | --- | --- |
| 64 | 17,107,517,440 | 57.0 M | 2 | 2 / 0 | 0 | 55,489 ticks (1.66 ms) |
| 32 | 10,505,682,944 | 35.0 M | 2 | 2 / 0 | 0 | 45,264 ticks (1.36 ms) |

- On the Xbox, 300 s at 50 MHz holds 3 or 4 carries. Whether its loop also reads faster than the timebase ticks will show in its reads per second.
- The tool is on the G5 only (`~/osx360-build/platform/tbcheck/`); it goes to the Xbox in the lead's slot.

## 2026-12-08: hw14 tonight: the hang watch, then six processors with the screen saver left alone; criteria (written by 08:22, before any run; the lead's message after 08:17)

**The names:** entry `hw14`, firmware `HW14.ELF` (`RFSEN.ELF` named for the archive, from `firmware`), archive **`XH14.MKE`** = my `XHW14.MKE` `d71edc6e36d45f0d2b3e9b0b80747e68` (the lead checked it with `compare.py`). It is started by eject.

**The order: I agree with the lead** (the watch with the screen saver left alone first, the no-screen-saver run second). One thing to weigh, not against: the hook runs on every interrupt, so a changed hang rate under the watch would show here, against `rfsen`'s 3 of 3 within 36 min.

**W0, before the sitting** (a look and work on the default boot after the power cycle, with the claim): Tiger's `mkextunpack` of `XH14.MKE` (8 entries; the other 7 executables byte-identical with `XRSN.MKE`) and the no-load link check of d14. A failure means no staging.

**State, on the `hw14` boot:** `step-state.sh hw14 OUT`, P1 to P5 PASS:
- P1: a fresh boot, processors 6/1.
- P2: `rfsen`'s 7 drivers, XenonSMC 0.0.5d2.
- P3: `rfsen`'s 7 keys plus `XenonHangWatch` = Yes; no XenosController; timing lines.
- P4: the desktop, and no `panic.log`.
- P5: the watch, with `XenonHangWatchEnabled` and `…Installed` Yes, `…Fires` 0, and `…Checks` up by 2 or more in 5 s.
- Recorded: the pages (a new profile; a cache boot or not is decided by `next-boot.sh`).

**Part 1, one processor (the owner at the console; about 5 min):**
- **W1** = P5.
- **W2:** `sudo ./xhwbeat test`. `XenonHangWatchLastTest` starts "XenonPE hang watch TEST (no hang)", shows cpu0 with ticks > 0 and 8 samples, and cpu1 to cpu5 with "ticks 0". `Fires` stays 0: the test uses none of the 4 records.
- **W3:** `sudo nohup ./xhwbeat 200 &`. After 10 s, `XenonHangWatchBeats` is 5 or more and rising.
- **W4 (announced, then 5 s of waiting):** `sudo kill -STOP` on `xhwbeat`.
  - Within 8 to 20 s, `Fires` goes 0 → 1, and the record appears on the screen: "User heartbeat: … STOPPED", processors "none". **The owner photographs it at once**, before the desktop may draw over it.
  - Then `sudo kill -CONT`: `Beats` rises again, and no further record comes within 30 s (`Fires` stays 1).
- **W5:** the desktop runs, and there is no `panic.log`.
- If any of W1 to W5 fails: no six; tell the lead. **3 of the 4 records are left for the hang.**

**Part 2, six processors, the screen saver left alone, up to 120 min:**
- `smp6r-run.sh OUT 120 120`: the recorder with PIDs and `TEMP` lines, no kills; `xhwbeat` running throughout.
- **Pass (120 min with six):** K-T1 to K-T6 as for K1, `Fires` still 1, and the `TEMP` lines within 20.00 to 95.00 °C. Then the reads, the health check, the verdict and the release. The lead's clean shutdown follows (d14 switches the watch off in `haltRestart`).
- **A hang** (likely: at `rfsen`'s rate, 98 % within 120 min):
  - nothing is done to the Xbox; the lead is told at once;
  - the owner looks at the light first (on: a hang; off: the console switched itself off, perhaps from heat);
  - **after about 1 minute** (the watch reports after 2.7 s or 11 s, and further records come 11 s apart, at most 3), the owner photographs the whole screen, and a close-up of the text so the hex numbers can be read;
  - each record is drawn over the one before, so the photo shows the last one.
- **What the screen means** (the d14 entry):
  - **(a)** "Processors without a decrementer … N": those processors stopped taking timer interrupts while another still took them; their last 8 pc/lr values are shown.
  - **(b)** "User heartbeat … STOPPED" with processors "none": all six still take timer interrupts, but user code no longer runs; the samples show where each processor was.
  - **(c)** The screen unchanged: no processor ran a timer interrupt through the hook after the stop, so all six were without one (interrupts off everywhere, the bus stopped, or the console off). W4 on the same boot rules out "not armed".
- **Records:** at most 4 per boot; W4 uses 1.

**The lead's timebase point:**
- **The fourth phase, from the 17:37 trial's own log:** boot `1796661326`, last heartbeat at Xbox time 18:13:51 (the next one, 10 s later, did not come). The hang fell 2305 to 2315 s after boot, which is **71.6 to 81.6 s** in the 85.899-second cycle.
- With the lead's three (45.1, 24.3 and 74.6 to 76.6 s), none is at the wrap. This rests on the same assumption as the lead's (uptime is the raw timebase; not read).
- **The timebase in the recorder:** perl cannot read it. It needs a small C helper called each second, like `ps`. Not made. The watch's samples keep the timebase's low word but do not print it yet.
- **A user-mode check of the hardware is practical.** A 32-bit Tiger process can read the timebase with `mftbu`/`mftb`/`mftbu` (and, built with `-mpowerpc64`, the full 64 bits with one `mfspr 268`). A loop of a few minutes on one processor flags any read whose low word is 0, or below the one before it while the high word did not change. The G5 is the control. It is a few dozen lines; that it shows the bug the way the Linux workaround guards against is not known.

## 2026-12-08: the hang watch d14, and its first test archive `XHW14.MKE` (host lane, 08:03 to 08:15; the lead's message after 08:02)

**The code** (`c3cb37b` on `platform/hw1-hangwatch`, pushed; still behind `XenonHangWatch`, off by default):
- `XenonPE::haltRestart` switches the watch off, then calls `IODTPlatformExpert`'s. Tiger's shutdown does not stop the other processors, so without this the watch would report a machine going down on purpose. With the key off it is the same call as before.
- `XenonCPU::quiesceCPU`, on the processor going offline with interrupts off, puts its count back to 0 ("not watched"). A restart counts from 1 and is watched again; the check also clears its last seen count, so the first check after a restart is not counted as "still".

**Checks:**
- Host test: **XHW TEST PASS, 0 failures**, with case 6 new. Two broken versions fail: without the seen-count reset, 2 failures; with a park that does nothing, 4.
- **G5, from clean twice** (`hw14`, `hw14b`, load 0.05 and 0.13): exit 0 and 0 warnings both times.
  - **XenonPlatform `957035880c6dc92965d217ed4d2cede7`** (169,672 bytes) both times.
  - `nm -u`: 502 imports, all in `imports-boot-union.txt`. d13 had 503: the inherited `haltRestart` is now called through `IODTPlatformExpert`'s vtable, which is already imported.
  - `xenon_hw.o`, `XenonPE_HangWatch.o` and `XenonCPU.o`: 0 division, 0 float. The kext: 0 `divd`.

**The archive `XHW14.MKE`, `d71edc6e36d45f0d2b3e9b0b80747e68` (471,264 bytes):**
- It is `XRSN.MKE` (`92025222…`) with only XenonPlatform replaced, by `repack_kext.py`; the other 7 entries are byte-identical.
- The plist is `rfsen`'s, with one key added: `XenonHangWatch` true. `XenonHangWatchSinks` is not set, so the sinks stay off.
- Against `rfsen`'s XenonPlatform (`bdee019`), d14 also carries the panic sinks of d6 behind `XenonPanicSinks`, which stays off.
- Copy on the G5: `~/osx360-build/platform/hw14-mkext/`.
- **Not done:**
  - Tiger's `mkextunpack` and no-load link checks (a look, once the Xbox is up);
  - an ELF naming the archive (`firmware`, through the lead);
  - staging (a sitting).

**The first test profile:** `rfsen` with only XenonPlatform changed, by eject (`rfsen`'s firmware, `b0d742c`). I agree with the lead's guess: `rfsen` hung 3 of 3 within 36 min.

**What the screen can show after a hang:**
- **"Processors without a decrementer for 2 periods: N …":** those processors stopped taking decrementer interrupts (interrupts off, or the processor stopped) while another still took them. The record lists their last 8 pc/lr values.
- **"User heartbeat: … STOPPED" with no processor listed:** every processor still takes decrementers, but user code no longer runs. That was 04:58's signature, where ping stayed alive. The samples show where each processor was running or spinning.
- **An empty screen:** no processor ran a decrementer interrupt through the hook after the stop. That means all six without decrementer interrupts: interrupts off everywhere, the bus or memory stopped, or the console switched off (heat). It means this only if the watch was shown to run on that boot (checks rising, one record on the screen with one processor). Otherwise an empty screen can also mean "not armed".
- At most 4 records per boot; the screen test on one processor uses one of them.

## 2026-12-08: K1, `smp6c` with six processors: HANG after 47.9 min, with the CPU copy stopped (07:10:56 to 08:02; the owner's 07:04 "Yes, let's do the smp6c run.", through the lead)

**State, P1 to P4 PASS at 07:10:28** (`k1-state.sh`):
- `smp6c`, started 07:08:16 through Aurora by the owner, with the 11-25 firmware `SMP6C.ELF`.
- A cache boot (64645 pages), with the 8 drivers of `XS6C.MKE` (XenonCoreGraphics 0.0.5d48, XenonSMC 0.0.5d1).
- `XenosRingStartupReady` was Yes and `IOUserClientClass` was `XenosQuadClient`. The boot log has "XenosRingStartup: PASS attempt=1", 0 "retained" lines and 0 stop failures. **The CPU screen copy was stopped.**
- kernel_task was at 0.7 %.

**The run:** `smp6r-run.sh OUT 120 120` from 07:10:56.
- The recorder ran with PIDs and no kills, and the screen saver was left alone.
- Also running: the six loops, a ping every 0.2 s, and a heartbeat every 2 s.
- Processors 1 to 5 came up from 07:13:04 to 07:13:16; six ran from 07:13:18.

**Result: HANG at about 08:01:12, 47.9 min with six. K-T1 FAIL.**
- **The last signs of life:**
  - the last record line at 08:01:05, with `av=6` and all six decrementers advancing;
  - the last heartbeat at 08:01:11 (the Xbox's clock read 08:01:03);
  - the last ping reply at 08:01:13.24.
- From then on there was no ping and no SSH (the connect timed out). The script stopped at 08:01:42. Nobody was at the console, so a panic text was not looked for.
- **Before the hang, all clean:**
  - 0 misses and 0 stalls;
  - longest gaps: 3 s between heartbeats, 2 s in the record, 0.2 s between ping replies;
  - 3004 record lines in 3008 s;
  - `av=6` in every line after the start;
  - every decrementer advanced in all 2865 lines with six.
  - So K-T2 and K-T3 hold up to the hang. K-T4 to K-T6 were not reached.
- **The screen saver:** one engine, pid 6854, started by loginwindow (pid 79) at 07:28:40, 20 min after the last input (about 07:08:38). It ran to the end and was never relaunched: 32.5 min of screen saver before the hang.
- **Zero-fill per 10 s:** 2,371 with six before the screen saver (n=87), 25,695 with it (n=193), so 10.8 times as much. The morning's `rfsen` run: about 3,900, then 26,800.
- **The ping died within 2 s of the last heartbeat.** It died within about 1 s on 12-07; at 04:58 it ran 30 s past it.
- **A side point:** the Xbox's clock falls behind this PC's by 0.24 % (7 s in 49.5 min). The 12-07 20:26 and 12-08 04:58 records show 0.26 % and 0.30 %. One processor is not measured.
- **The SSD's copy (read-only, 17:33, on the `rfsen` boot of 17:29:23, inside the lead's claim):**
  - `rec.txt` is `d386ce9c…`, 374,011 bytes, and ends at **08:01:02** (`av=6`, `ss=1 ssp=6854<79`). That is 3 s before the live copy's last line (08:01:05). On 12-07 at 21:02 the gap was 6 s.
  - `load.txt` is `7a59ac98…`, 3,813 bytes. `rec.err` and `load.err` are empty.
  - `system.log`: the hung boot is lines 9700 to 10466 (`vm_page_bootstrap: 64645` at 07:08:29). Its last line is a `XenosRing` line at 08:01:01; these come every 5 s. The next line is the 17:29:43 boot. No panic text and no other line near the end.
  - The copies are in the scratchpad (`k1-smp6c-2026-12-08/ssd/`), not committed.

**My reading:**
1. **The CPU copy is not needed for the hang.** P3 showed it stopped, and the Xbox hung anyway. So both ends of the halving between `smp6c` and `rfsen` hang. H1 and H2a would test the differences between two profiles that both hang. I withdraw them as the next step; their files stay.
2. **Four hangs with six: 28.5, 35.3, 25.3 and 47.9 min (mean 34.3).**
   - **Common to all four:**
     - six processors on Tiger's SSD as it is in December;
     - the screen saver up for 12.7 to 32.5 min before the hang, starting at 20 min idle;
     - zero-fill at about 26,000 per 10 s while it runs.
   - **Not common:**
     - the CPU copy (stopped in K1);
     - the firmware (the 11-25 file in K1, `b0d742c` under `rfsen`);
     - the `/dev/kmem` recorder and the 0.2 s ping. The 12-07 17:37 trial had neither: a 10 s heartbeat and loops every 5 min.
3. **The 11-25 pass of the same profile** ran 121 min, with the screen saver from minute 20 and a heartbeat each minute. Three things differ from K1:
   - (a) the harness, which was lighter, but 17:37 shows a light harness also hangs;
   - (b) Tiger on the SSD since 11-25. Files outside the mkext changed: those that `smp6c`'s plist names for OpenGL (`IOGLBundleName` = `GLDriverXenosCompositorRetry`, `XenosWinOverlap.plugin`), and so what the screen saver's OpenGL loads. I have not checked their dates; they are `gpu`'s;
   - (c) chance: see answer 2 below. (My first figure of 3 % left the 121-minute survival out; it is withdrawn.)
4. **The screen saver, or what it loads, is a suspect again.** My 05:33 reading ("the time to the hang barely depends on what the screen saver does") holds for the time to the hang. It does not clear the screen saver: no run with six and no screen saver has lasted longer than 12.6 min.

**The lead's five questions (its message after 08:02; answered by 08:15):**
1. **Shared and different.**
   - **All four hangs share:**
     - six processors, all started by the 11-25 `xenon-cpu-start`;
     - Tiger's 10.4.11 kernel, the same hardware, and the SSD as it is in December;
     - the screen saver up before each hang (12.7, 24.6, 32.5 min; at 17:37 its start was not recorded);
     - loops every 1 to 5 minutes.
   - **Not all four:** the `smp6r` harness (the `/dev/kmem` and `ps` recorder each second, the 2 s SSH heartbeat, ping 5 times a second). It ran in three; 17:37 had a 10 s heartbeat and loads every 5 min. Also not shared: the CPU copy, the firmware, and the route.
   - **The one pass (11-25)** differs in the SSD of 11-25, a lighter harness (`uptime6.sh`: a heartbeat each minute, load and Ethernet every 10 min), and an entry that says "Display off, no user activity". I do not know what "Display off" meant that day.
2. **Chance: I agree with the lead.**
   - With a constant rate, 258 min with six and 4 hangs give a mean of 64.5 min. A faulty setup then passes 121 min in 15 % of runs.
   - `smp6c` (168.9 min, 1 hang) and `rfsen` (89.1 min, 3 hangs) do not differ: if both had the same rate, 3 or 4 of the 4 hangs would fall on `rfsen` in 12 % of cases.
   - **So 11-25's pass may have been luck, and six processors may never have been stable beyond about an hour.** A 120-minute run is a weak test either way: luck passes it in 16 %. That includes "K1 with `uptime6.sh`".
   - For 5 %, a run needs 194 min (180 min: 6 %).
3. **Temperatures: none are on record from the three `rfsen` hangs.**
   - The poll keeps its values only in `ioreg` (`SMCTempCPU`, `SMCTempGPU`, …, in hundredths of a °C). Nobody read them during those runs; `system.log` has only the line "Sensor poll every 10 s".
   - Shown: one processor at idle on 12-07 08:14: CPU 62.2, GPU 58.6, EDRAM 53.9, chassis 35.4 °C.
   - Not shown: any value with six processors, or any trend.
   - For tonight, the recorder could take those 4 values every 10 s with its VM line, fsynced. That is a few lines in `smp6r-rec.pl`, not made. Then a slow rise before a hang would be on the SSD.
   - The owner's first look decides K1's kind (light, picture).
4. **TLB invalidation across the cores** (sources saved in a folder of their own, read with `grep` and `python3 -I`; the addresses are in the note to the lead):
   - **xnu-792.24.17 `osfmk/ppc/hw_vm.s`** (https://raw.githubusercontent.com/apple-oss-distributions/xnu/xnu-792.24.17/osfmk/ppc/hw_vm.s):
     - all 8 `tlbie` instructions run under the global `tlbieLock`, followed by `eieio` and `tlbsync`;
     - the 4 on the 64-bit paths (`hrmPtlb64`, `hrmBTLBj`, `hpfTLBIE64`, `mITLBIE64`) take `tlbsync` and `ptesync` unconditionally;
     - the comments say "Invalidate it everywhere" and "Wait for everyone to catch up";
     - there is **no `tlbiel`** (local only) in the file.
     - The Xbox runs the 64-bit paths: the commpage takes the `k64Bit` routines (entry of 12-07 on the commpage).
   - **Linux `arch/powerpc/mm/book3s64/hash_native.c` and `include/asm/mmu.h`** (git.kernel.org, torvalds/linux):
     - a global flush is `tlbie` then `eieio; tlbsync; ptesync`, under `native_tlbie_lock` unless the processor has `MMU_FTR_LOCKLESS_TLBIE`;
     - `tlbiel` is used only for a flush local to one processor.
   - **The Xbox 360 Linux port** (https://raw.githubusercontent.com/Free60Project/linux-kernel-xbox360/master/patch-6.18-xenon0.30.diff):
     - "Xenon" (PVR 0x00710000) gets `MMU_FTRS_DEFAULT_HPTE_ARCH_V2 | MMU_FTR_CI_LARGE_PAGE` and `hpte_init_native()`;
     - `MMU_FTRS_DEFAULT_HPTE_ARCH_V2` is `HPTE_TABLE | TLBIEL | 16M_PAGE`, without `LOCKLESS_TLBIE`;
     - so Linux on the Xenon also flushes across cores with a locked, broadcast `tlbie` plus `tlbsync`, as xnu does;
     - the patch has no TLB code of its own (0 lines with `tlbie`, `tlbiel` or `tlbsync`).
   - **So the sources show a broadcast, done the same way by an SMP port that runs on this processor. The candidate is closed as far as the sources go.**
   - **Unknown:** the Xenon hardware's own documentation (not read; no public text reached), and whether xnu's cropping of the top 16 bits of the VA before a 64-bit `tlbie` matters on the Xenon. Linux crops only for the 970; its comment says architecture 2.02 and earlier require it.
   - **A by-find, not asked:** the same port gives the Xenon `CPU_FTR_CELL_TB_BUG`. With that flag Linux's `mftb()` reads the timebase again whenever its low 32 bits read as 0 (`include/asm/vdso/timebase.h`). Whether Tiger's timebase reads guard against it is not read (correcting my 08:15 note to the lead, which said Tiger does not). What a zero low word would do to Tiger (a time going back by up to 2^32 ticks, 86 s; a timer deadline from it) is not read. It is a candidate for rare trouble on every profile, not a finding.
5. **Proposal for tonight: one start, `rfsen` with only XenonPlatform changed to d14 (`XHW14.MKE`, entry "the hang watch d14"), by eject, the watch on, and `ssidle` from the boot on.**
   - First, on one processor:
     - check that the watch runs (`XenonHangWatchChecks` rising);
     - get one TEST record;
     - get one record on the screen by stopping `xhwbeat` (SIGSTOP). The owner photographs it.
   - Then six processors, with no screen saver, for up to 180 min.
   - **A hang:** the screen saver is cleared, and the watch's record says where each processor was; the owner photographs it.
   - **180 min without a hang:** the screen saver, or what it loads, is the suspect. Luck would give it in 6 % at the pooled mean and in 0.25 % at `rfsen`'s own mean (30 min). The watch then has no hang to show, and the next start is the same with the screen saver on.
   - Caveat: the watch's hook runs on every interrupt. A result with the watch on is a result with the watch on.

**The lead's second message (on N1; answered by 08:17):**
1. **The two chance figures, with what each assumes:**
   - **3 % (mean 34.3 min):** the four hang times alone. That treats the 11-25 survival as belonging to another process.
   - **15 % (mean 64.5 min):** one constant rate for all five runs, the 121 minutes survived included. This is the question "could one process explain all five runs", and the answer is yes.
   - On `rfsen` alone (3 hangs in 89 min, mean 29.7), a 120-minute pass by luck is 1.8 % and a 180-minute one 0.25 %.
2. **N1 on `rfsen`: yes, I agree, and N1 on `smp6c` is withdrawn.**
   - The lead's three reasons hold: power, the eject start, and the temperatures.
   - The temperatures need the recorder: since this entry, `smp6r-rec.pl` writes a `TEMP` line every 10 s, with the four temperatures in hundredths of a °C, the fan byte and the reply count, read from `ioreg`, with `-` where there is no poll. It was tested on mocked `ioreg` output only, and `perl -c` is OK. `smp6r-check.py` skips `TEMP` lines for its "last line".
   - **The owner has two choices, both on `rfsen` by eject:**
     - **(A) the default as it is, with `ssidle`.** No change on the stick, nothing new in the kernel. A hang shows only that the screen saver is cleared.
     - **(B) `rfsen` with d14** (answer 5). It needs `XHW14.MKE` checked on Tiger, an ELF from `firmware`, and staging on the stick. A hang also shows where each processor was.
   - **My choice is (B) if it can be staged and checked before the owner's start; otherwise (A).** The screen-saver question is the same in both.
3. **The `ssidle` condition stands, and the plan keeps it.** On the run's own boot: one processor until minute 25 with `ss=0` in every line (and `HIDIdleTime` reset), then the six. Under (B) the watch's one-processor checks fit inside those 25 minutes.
4. **My look after the owner's power cycle:**
   - With the claim, right after the default's start. One SSH session: `rec.txt`, `load.txt` and the hung boot's part of `system.log`, copied read-only, then the release.
   - **About 2 minutes.** No GUI, no input device touched, so the HID idle time is not reset and `gpu`'s quiet 20 minutes are not disturbed.

## 2026-12-08: H1 and H2a: criteria, the state check, H2a's archive; and the six questions on the hang watch (host lane, 07:15 to 07:30, while K1 runs; the lead's message after 07:13)

### H1 (written before the run; it needs the owner's own words for six processors)

**The profile:** `H1RF1.ELF` + `XRF1.MKE`, started through Aurora.
- `H1RF1.ELF` is `73e816a7…`, made by `firmware`. The lead found it differs from `GPUDEV.ELF` in 3 bytes only, the archive name, so its firmware is `SMP6C.ELF`'s.
- `XRF1.MKE` is `a19b45b8…`.
- **So H1 differs from K1 only in the archive, which is the screen half.**

**The state check:** `tools/host/halving/step-state.sh h1 OUT`, one look after the claim. It must pass before any processor is started:
- P1: a fresh boot, one processor of six.
- P2: exactly XRF1's 7 project drivers: no XenonCoreGraphics, no XenosGPU.
- P3: XenonPE shows the 4 copy keys and the 3 GPU keys as Yes; there is no XenosController; and this boot's log has the copy's timing lines (`handleFramebufferTimer`, one per 16 screens).
- P4: the desktop is up; no `panic.log`.
- Recorded: the pages (64684 expected, `firmware`) and kernel_task's %CPU, which should be high again with the CPU copy running.
- The judging was tested on mocked output only.

**The run and its criteria:** exactly as K1 (`smp6r-run.sh OUT 120 120`, screen saver left alone, PIDs, no kills; K-T1 to K-T6).

**What the owner should expect, and what a result means:**
- **The picture:** the desktop as on `rfsen` (the CPU copy). The screen saver ("Computer Name") comes about 20 min after the last input.
- **No quick panic is expected.** H1 is `gpudev`'s configuration of 12-05 with only the copy changed, from the whole screen with interrupts off to bands with interrupts on. `gpudev` panicked 55 s and 20 s after six. The bands did not panic quickly on `rfsen` in 3 trials.
  - **A panic in the first minutes** would be the 12-05 kind, not the slow hang: the bands would not protect this firmware and route. `XenonPanicScreen` is on, so the panic text is drawn: **the owner photographs it**, then follows the run sheet's stop.
- **A hang at about 25 to 35 min:** the picture freezes and the pointer does not move, with no text. **The owner photographs the screen** and, by the stops, does nothing else. A hang puts the slow hang in the screen half.
- **A pass at 120 min:** the cause is in the firmware, the route or the poll, and H2b comes next.

### After an H1 hang: H2c before H2a (my proposal; no new file)

- **H2c:** H1's files with `ssidle` running from the start, so the screen saver never starts. There are no kills.
  - Each of the three `rfsen` hangs came with the screen saver active: from 10.7 min after six on 12-07 20:26, and from 12.6 min after six on 12-08. Under `smp6c` the saver could draw through XenonCoreGraphics' plug-in and GL bundle (`gpu`'s question 5); under XRF1 it goes through the software path and the CPU copy, with WindowServer's 8 MiB buffer about once a second.
  - **A hang in H2c** puts the cause in the copy or the GPU keys, and H2a comes next. **A pass** means the copy needs the screen saver's drawing to hang, which is `gpu`'s path to split further.
  - `ssidle` (`09e17605`) is shown only by A1. H2c shows it in its first 20 min (`ss=0` past minute 20 of idle, I3).
- **H2a (composed, ready; recomposed 07:28 on `gpu`'s answer to question 2):** `XH2A.MKE` `519b6f0cac009f16c0196d3be89a70c8`, 442,720 bytes. It replaces `afcb478b…` of 07:24, which had the panic screen off; that file is kept as `XH2A-superseded-afcb478b.MKE`.
  - It is `XRF1.MKE` with only XenonPlatform's plist changed: **`XenonGPUHeap` and `XenonGPUInterrupt` set to `<false/>`; `XenonPanicScreen` stays on**, with the four copy keys.
  - **Why the GPU interrupt key may go off** (`gpu`, `coordination/notes/platform.md` 07:24; checked against `bdee019`'s `XenonInterruptController.cpp`):
    - Secondary threads run at priority 0x74, which passes only the IPI vector 0x78.
    - A stray vector on a secondary is acknowledged and dropped before the `switch` whose `panic("Got Xenons here!")` only thread 0 can reach.
    - Vector 0x58 is held toward PIR 2; with priority 0 there it panicked once, at stage 1a on 11-24.
    - `gpu` finds no profile before `de8093b` that took 0x58 on thread 0. That holds for an Aurora start with the 11-25 firmware; for an eject start or the `b0d742c` firmware there is no record, so the key stays on in any profile started that way.
  - **Why the panic screen stays on:** it acts only at a panic (`savePanicInfo`, a record at 0x08100000), so it is the least likely of the three to cause a slow hang. Off, it would leave a panic and a hang looking the same on the screen.
  - **So H2a = the copy in bands alone, against H1 = the copy with the heap and the GPU vector routing.** A hang names the copy (or, much less likely, the passive panic screen). A pass names the heap or the routing, and H3a splits them.
  - XenonPlatform's executable is unchanged (`b8b590fa…`). `repack_kext.py` showed the other 7 entries byte-identical, and `mkextread.py` read the result back (Adler-32 ok, the keys as above).
  - Copies are on the G5 in `~/osx360-build/platform/h2a/` (the archive and the plist `f2d7a7b8…`).
  - Waiting for a sitting: Tiger's `mkextunpack` (the rule). A link check adds nothing for an unchanged executable.
  - State check: `step-state.sh h2a`. Names, the lead's: entry `h2a`, firmware `H2A.ELF` (the 11-25 firmware named for `XH2A`, through Aurora only).

### The six questions on the hang watch (the lead's 05:52, `coordination/notes/platform.md`)

1. **Shutdown and restart: not handled in d13; it needs a d14 before W.**
   - Tiger's shutdown does not stop the other processors: `halt_all_cpus` calls `PEHaltRestart` directly. XenonPE has no `haltRestart` of its own.
   - If processor 0 sits in the halt with interrupts off for more than 2.7 s before power-off, the other processors' hooks see it stopped and draw "Mac OS X stopped". A processor stopped with `xenon-cpu-start n stop` would look stopped as well.
   - **d14:** a `XenonPE::haltRestart` override sets `xhw.enabled = 0` first, then calls `super`. `XenonCPU::haltCPU` and `quiesceCPU` zero that processor's ring count, so the check skips it, as it skips a processor never started.
   - The beat path is already safe: `xhwbeat` sets 0 on SIGTERM, which is what shutdown sends.
2. **The photo:**
   - `drawPanicScreen` writes the text into both buffers (`de8093b`), the linear one the copy reads and the scanout. So the banded copy carries the text over rather than erasing it.
   - Only WindowServer drawing over the linear buffer could erase it. At the three hangs the picture was frozen.
   - **Not shown on hardware.** Question 6's test fires with WindowServer alive, the worst case for overwriting, so it answers this one.
3. **A false alarm:** in 2,294 seconds with six processors (12-08 04:58 on `rfsen`, 1,518 lines; K1 so far, 776), **no processor went a single recorded second without a decrementer**.
   - The threshold of 2 periods is 2.7 s.
   - The sensor poll waits at most about 10 ms for the FIFO.
   - In a panic the hooks do not run on the panicking processor (interrupts off), and the others are stopped, so the watch stays silent.
4. **The sinks:** I propose W with `XenonHangWatchSinks` off. The RAM record and the screen are enough for the first run, so the network sink's behaviour at interrupt time with the system alive does not arise. If it is wanted later, the `network` thread is the one to ask.
5. **The offsets:**
   - The thread → `per_proc` path and the savearea's SRR0 and SRR1 words are the ones the AltiVec hook uses on this kernel, and that hook passed on the Xbox (G14).
   - LR (savearea 0x198, low word 0x19C) comes from xnu-792.24.17's `savearea.h` only.
   - Question 6's test record will show whether processor 0's LR samples fall in the kernel's or the user's range consistently with SRR0, a plausibility check without new reading.
6. **The one-processor test: agreed, as you wrote.**
   - Arm with `xhwbeat`, `kill -STOP` it, and expect, about 11 to 15 s later, `XenonHangWatchFires` going from 0 to 1 in `ioreg`, the record on the screen, and the system alive.
   - Then `kill -CONT` and SIGTERM, which disarms it.
   - Criteria will be written before it runs. It needs a profile with d13, d14 first (point 1).

## 2026-12-08: K1, `smp6c` with six processors for 120 minutes: criteria (written 07:06 to 07:08, before the start; the owner's "Yes, let's do the smp6c run." of 07:04, through the lead)

**The go:** the owner at 07:04, on the desk: "Yes, let's do the smp6c run.", answering the lead's question "Shall we run smp6c now (menu change, shutdown when you are at the console, six processors for 120 minutes) with a clean shutdown by me after it passes?" Then "Yes, shut down" at 07:05. The lead's run sheet is `session-baseline/2026-12-08-k1-smp6c/RUN-SHEET.md`; I read it, and it matches this plan.
- **The profile:** `SMP6C.ELF` `434e033e…` + `XS6C.MKE` `52b208e6…`, started through Aurora. The lead sets the menu and puts it back after the start.

**Preconditions, before any processor is started** (`tools/host/halving/k1-state.sh`, one read-only look after my claim; exit 0 only if all hold):
- **P1:** a fresh boot (uptime under 60 min); `hw.ncpu` 6 and `hw.availcpu` 1.
- **P2:** the project drivers are exactly `XS6C.MKE`'s 8, with XenonCoreGraphics 0.0.5d48 among them, and nothing else (no XenosGPU).
- **P3, the CPU screen copy is stopped.** From the source (`6fee227`, `XenosController::start()`):
  - If the GPU ring does not come up, `start()` publishes `XenosRingStartupReady` = No and logs "XenosRingStartup: software framebuffer retained". XenonPE's old copy then keeps running: the whole screen with interrupts off, the state in which `gpudev` panicked within 20 to 55 s of six processors (12-05).
  - Only after the ring and the `PlatformStopFB` call succeed does it set `IOUserClientClass` = `XenosQuadClient`.
  - So P3 holds when there is exactly one XenosController with `XenosRingStartupReady` = Yes and `IOUserClientClass` = `XenosQuadClient`, and this boot's log has neither "software framebuffer retained" nor "Failed to stop platform framebuffer".
  - **If P3 fails, no processor is started**, and I tell the lead.
- **P4:** WindowServer, Finder, Dock and loginwindow run; there is no `panic.log`.
- **Recorded:**
  - `vm_page_bootstrap` (64645 is `smp6c`'s cache boot);
  - kernel_task's %CPU over 3 s, against about 37 % on `gdvfix` with the CPU copy (`bdee019`'s message): a low figure supports P3;
  - the screen saver, and the idle time.

**The run:** `smp6r-run.sh OUT 120 120` (`ca76da4`).
- The recorder writes the screen saver's PIDs; there are no kills and no `ssidle`, so the screen saver is left alone.
- The loops run every minute, with ping and the 2 s heartbeat. The record is taken live over SSH.
- Processors 1 to 5 start after 2 min, 2 s apart, with `xenon-cpu-start n`, as `uptime6.sh` did on 11-25 (`XenonSMPDeferStart` is in both archives' XenonPE personality).
- Nothing in the harness depends on `rfsen`: the recorder reads Tiger's kernel (`PerProcTable` 0x365000), not a driver. The copy-timing lines of `rfsen` will be empty here.

**Pass, all of:**
- **K-T1:** no heartbeat gap of 10 s or more, and no ping reply gap over 5 s, in the 120 min with six.
- **K-T2:** the record has a line for at least 99 % of the seconds, with `av=6` in every line after the last start.
- **K-T3:** every processor's decrementer advances in every line.
- **K-T4:** at least 118 loop cycles finish after the start.
- **K-T5, at the end:** no `panic.log`; WindowServer, Finder and Dock running.
- **K-T6, within minutes of the pass, before the lead's shutdown:** `xbox-health.sh --no-gpu-suite` HEALTH PASS.
- **Fail:** any hang (no heartbeat for 30 s), any panic, or a processor that does not come up.
- **A hang:** a message and a note to the lead at once, and nothing done to the Xbox. The owner is away about 12 hours.

**After a pass:** nothing is stopped or changed, except my own processes ending by themselves (the loops at about minute 127, the recorder at about minute 130). I copy the records and this boot's `system.log`, run K-T6, and tell the lead with the verdict line. The lead then shuts the Xbox down cleanly.
- **A halt with six running is not known to be a problem, but it is not in my records either.** Tiger's shutdown does not stop the other processors: `halt_all_cpus` calls `PEHaltRestart` directly (`osx360-drivers/docs/platform-log.md`).
- Once, at a two-processor shutdown (`smpdef3`), the owner saw a display error that mentioned a buffer, which is still unexplained.
- If the halt does not end in power-off, the Xbox stays on; that does no harm.

## 2026-12-08: the halving plan from `smp6c` to `rfsen` (host lane, 06:15 to 06:30; the owner's 06:03 words, the lead's 06:04; nothing composed, nothing staged)

**The owner (06:03, through the lead):** "But to be sure where the problem comes from we should create branches since the last successful run with 6 processors where for each one is missing another big change. Than we would find out which change makes the problem right? Or do you have a better idea?"

### 1. What differs, read from the archives and plists

**Sources:**
- `XS6C.MKE` `52b208e6…` and `XRSN.MKE` `92025222…`: the copies in `gpu-work/mkext-compare/`, equal to the stick's sums (`osx360boot.2026-12-07-default-after-avcold.md5`). `XRF1.MKE` `a19b45b8…` (`gpu-work/refresh/`).
- Unpacked with `tools/host/halving/mkextread.py` (this commit). It checks the archive's Adler-32 and prints each kext's version and MD5.
- Where two executables differ, the differing bytes were located by Mach-O section.

| Kext | `smp6c` | `rfsen` | Difference in code | Switch without a build |
| --- | --- | --- | --- | --- |
| XenonAudio 0.0.5 | `1b5beed2…` | the same | none | – |
| IOGraphicsFamily 1.4.2 | `79b73d0c…` | the same | none | – |
| XenonEthernet 0.0.6d1 | `2b49614d…` | `7b58cbf1…` | **none:** 5 bytes, gcc's build stamp `_kext_apple_cc` (5666 against 5577) and kmod_info's version text (0.0.6d1 against 0.0.5) | – |
| XenonSATA, XenonPCI 0.0.5 | `daac6a1b…`, `88b146ce…` | `34385a84…`, `8fdc57f9…` | **none:** 2 bytes each, the build stamp | – |
| XenonFramebufferTest 0.0.5d3 | `618920f4…` | `4cd97a61…` | **none** in code: the stamp and gcc's anonymous-namespace names. **The plist:** `smp6c` has `IOGLBundleName` = `GLDriverXenosCompositorRetry` and `IOCFPlugInTypes` → `XenosWinOverlap.plugin`; `rfsen` has neither | plist |
| **XenonCoreGraphics 0.0.5d48** | `be6da9f4…` | **absent** | Its XenosController calls `PlatformStopFB` in `start()`: **under `smp6c` XenonPE's CPU screen copy is stopped**, and XenosController's own timer drives the GPU | presence |
| **XenonPlatform** | `91e0c9c` (`ae18c924…`, 128,444 bytes) | `bdee019` (`b8b590fa…`, 146,872 bytes) | Between them: `8fea295` (parking; single-processor boots only), `de8093b` (panic screen, GPU vector 0x58, GPU heap), `bdee019` (the copy's bands). **Every new path is behind a key; with the keys off, the old paths run** (read in the diff: `XenonInterruptController.cpp`, `XenonPE.cpp`, `setupPanicAndHeap()`, `XenonPE_GPU.cpp`). `rfsen` turns 7 keys on: `XenonPanicScreen`, `XenonGPUInterrupt`, `XenonGPUHeap`, `XenonFBRefreshInterrupts`, `XenonFBRefreshBand16`, `XenonFBRefreshFastLoop`, `XenonFBRefreshTiming` | plist (7 keys) |
| **XenonSMC** | 0.0.5d1 `27d3948f…` (`d68dd93`, the lock fix) | 0.0.5d2 `ee7fc9cc…` (`c595497`) | The temperature poll behind `XenonSMCSensorPoll` (on, every 10 s). Always: the interrupt filter copies a 0x07 reply under `_lock` (only temperature replies) | plist (`XRF1.MKE` has the very `27d3948f…`) |
| **Firmware** | `SMP6C.ELF` `434e033e…` | `RFSEN.ELF` `19ec648b…` | `SMP6C.ELF` is the stick's firmware of 11-25, the same file as `GPUDEV.ELF` and `MAIN6.ELF` but for the archive name (`docs/threads/firmware.md`). It is at the normal load address, so the XeLL in the flash refuses it. `RFSEN.ELF` = `RFSH1.ELF` = `GDVFIX.ELF` (`b0d742c`): the low-load copy, and the whole page table cleared before the interrupt controller's entry | file |
| **Route** | Aurora (picture from XenonCoreGraphics) | eject | After an eject start, XenonCoreGraphics has no picture (ring at `rptr=0x410 wptr=0x412`, 12-06) | – |

**Not in the files** (the same for every step below, and what K1 tests):
- **The system volume since 11-25:**
  - `/System/Library/Extensions` (changed 12-07 10:56:32, caches 10:56:33) holds `gpu`'s GL bundles and plug-ins, among them the two that `smp6c`'s plist names, and no Xenon or Xenos kext (looked at 06:21).
  - `XenosGPU` and the test kexts are in `/Library/OSX360Dev` and load only by hand.
- **The harness:**
  - 11-25 used `uptime6.sh`: loops every 10 min, an Ethernet check.
  - 12-07 and 12-08 used `smp6r`: loops every minute, and the recorder each second (`/dev/kmem`, `ps`).
- **The room's warmth:** there are no temperatures from 11-25.
- **Throughput with six is the same:**
  - six loops 3.60 to 3.93 s on `rfsen` (12-08), 3.79 to 3.81 s on `smp6c` (11-25);
  - with the screen saver 4.33 to 4.73 s against 4.23 to 4.59 s.

**What is known with six, along the line:**

| Profile | Result |
| --- | --- |
| `smp6c` | 11-25: 121 min PASS (Aurora, the screen saver from minute 20). 12-05 22:55: start R (`SMP6C.ELF`, Aurora) and start A (`S6CLOW.ELF`, Aurora), six in the short sheet, 0 failures. 12-06 07:47: `S6CTR3.ELF` by eject, six in the short sheet, 0 failures, no picture |
| `main6` | never with six, as far as my logs and the notes show |
| `gpudev` | 12-05: panic 55 s (`GPUDEV.ELF`, the 11-25 firmware) and 20 s (`GDVNEW.ELF`) after six. Both had the whole-screen copy with interrupts off |
| `gdvfix`, `rfsh1` | never with six |
| `rfsen` | hangs at 28.5, 35.3 and 25.3 min (12-07 17:37, 20:26; 12-08 04:58), no panic text |

**What follows from it:**
- Five kexts are the same code; one kext is present only in `smp6c`; everything else is switched by keys or files.
- The halving can use **files that exist and plist changes only, with no new build**.
- `gpudev`'s quick panics came with both firmwares and with the CPU copy running. So the copy is the first suspect, and the screen half goes first.

### 2. Which combinations can boot

Asked of `gpu` (`coordination/notes/gpu.md`, 06:24, six questions). Known now:
- **XenonCoreGraphics:** after an eject start it boots without a picture (12-06); after Aurora it has the picture (11-25).
- **The 11-25 firmware** (`SMP6C.ELF`, `GPUDEV.ELF`) starts only through Aurora.
- **`XGDV.MKE` with the 11-25 firmware through Aurora** boots (12-05); `XRF1.MKE` differs from it only in XenonPlatform (the `bdee019` binary with the 4 copy keys).
- **`smp6c`'s FramebufferTest plist** belongs with XenonCoreGraphics [guess; asked].
- **`XenonGPUInterrupt` off without a GPU driver** may meet the old `panic("Got Xenons here!")` on vector 0x58 [asked].

### 3. The order

Two halves:
- **the screen half:** XenonCoreGraphics with its plist, and the copy stopped; against the CPU copy in bands with the 3 GPU keys and the `bdee019` binary;
- **the base half:** the firmware, the route, and the SMC poll.

**The same for every step:**
- One start, by the boot safety protocol, with the owner at the console. Aurora starts need the owner's hand anyway.
- The 12-08 harness without kills: `smp6r-run.sh OUT 120 60` (the screen saver left alone, as on 11-25 and 12-07 20:26), the recorder with PIDs (`ca76da4`), ping, nobody at the console, the desk claimed `quiet=yes`.
- Six from minute 2. The kind of boot recorded (`vm_page_bootstrap`).
- **Pass:** 120 min with six; no stall of 10 s or more; `av=6` and every decrementer advancing in every line; a loop cycle every minute; no `panic.log`; WindowServer, Finder and Dock at the end; HEALTH PASS.
- **Fail:** any hang or panic, the moment it happens.
- Each step needs the owner's own words for six processors (`CLAUDE.md` section 12 covers every profile with the `gpudev` drivers).

| Step | Firmware + archive, route | Differs from the step before | A hang says | A pass says |
| --- | --- | --- | --- | --- |
| **K1** | `SMP6C.ELF` + `XS6C.MKE`, Aurora (on the stick, in the menu) | nothing in the files (11-25's files and route on today's volume, harness and room) | **not in the files**: the volume, the hardware, warmth or the harness. The halving of files stops; next would be K1 with 11-25's `uptime6.sh` | the cause is among the differences → H1 |
| **H1** | the 11-25 firmware named for `XRF1` (a 3-byte profile copy of `GPUDEV.ELF`, `xbox360-profile-elf.py`, the `firmware` thread's file) + `XRF1.MKE` (on the stick), Aurora | **the screen half only**: XenonCoreGraphics out, the CPU copy in bands, the 3 GPU keys, FramebufferTest's plist, XenonPlatform `bdee019`. XenonSMC is the same `27d3948f…` as K1's | in the screen half → H2a | in the firmware, the route or the poll → H2b |
| H2a | as H1, with XenonPlatform's plist without `XenonPanicScreen` and `XenonGPUHeap` (and `XenonGPUInterrupt` if `gpu`'s answer 2 allows); the binary byte-identical, a new archive name | the GPU keys off | **the CPU copy itself**: the fix belongs in the copy (`gpu`'s file) | one of the keys → H3a splits the heap from the panic screen |
| H2b | `RFSH1.ELF` + `XRF1.MKE`, eject (`rfsh1`, on the stick) | the `b0d742c` firmware and the eject route | the firmware or the route → H3b | **the poll** (`rfsen` is `rfsh1` plus the poll, and hung 3 of 3); one repeat of `rfsh1` before it is named |
| H3b | `RFSH1.ELF` + `XRF1.MKE`, Aurora | the route only | the firmware | the eject route (the state Aurora leaves: the GPU, the page table area) |

**The cost:**
- K1 plus 2 to 3 more steps, each a sitting of about 2.5 hours (start, 2 hours, checks), if there is one cause.
- Leaving one change out of `rfsen` at a time, as the owner proposed, would also work. But with 6 to 7 separable changes it needs up to 6 or 7 runs; halving needs 3 to 4.

**How long a pass must run: 120 minutes** (the lead: "I would not take 60 minutes as proof with three samples").
- The three hangs came at 25.3, 28.5 and 35.3 min (mean 29.7).
- If a hang came at random with that mean, a profile that carries the cause would still pass 60 min in e^-2 = 13.5 % of runs, and 120 min in e^-4 = 1.8 %.
- The narrow spread (25 to 35 min) looks more like a build-up than chance. Then 120 min, 3.4 times the longest hang, is ample.
- 120 min is also `smp6c`'s reference run (121 min).
- The step that names the cause is repeated once before a fix is built.

### 4. Where the hang watch fits

- **Not inside K1 or the H steps.** They use only tested binaries, so each step changes only its half. The watch adds code to every interrupt, which would be a new variable.
- **One run of its own, W:**
  - `rfsen`, the profile that hangs in 25 to 35 min, with only XenonPlatform replaced by 0.0.5d13. d13 is `rfsen`'s XenonPlatform code (`c62c342` = `bdee019`'s `XenonPE_GPU.cpp`), plus d6's panic sinks (off), plus the watch.
  - Keys: `XenonHangWatch` on, and `xhwbeat` running.
  - Composed by the mkext rule, with Tiger's no-load link check. The firmware: `RFSEN.ELF` copied for the new archive name.
- **Before W:**
  - the lead's six questions (`coordination/notes/platform.md`, 05:52) answered in writing;
  - its one-processor test (question 6): arm it, `kill -STOP` the beat, and see the record in RAM and on the screen after about 11 s, with the Xbox alive.
- **When: right after K1 passes, before H1.** One sitting of 60 min at most, as it should hang by about 35 min.
  - Its record (which processor stopped first, the last PCs and LRs) may name the half and save steps. For example, processor 0 in `refreshFramebuffer` while the others wait on a lock would make H1 a confirmation.
  - If it records nothing at a hang (the hook's path stuck as well), the halving goes on unchanged.

### 5. Composed now: nothing

- K1, H2b and H3b use files on the stick.
- H1 needs only a firmware copy (3 bytes), with no driver composition.
- H2a and H3a change a plist and keep the executable byte-identical, so a link check adds nothing. Their archive is composed by the rule when the step comes.
- W's d13 gets Tiger's no-load link check at its one-processor test.

### 6. K1's start route (the lead's 06:04 question, `coordination/notes/platform.md`)

- **K1 = `SMP6C.ELF` + `XS6C.MKE` through Aurora, with the owner starting XeLL by hand:** the clean repeat of 11-25 (the same two files, the same route, the picture from XenonCoreGraphics).
  - `SMP6C.ELF` is the 11-25 firmware at the normal load address. The XeLL in the flash refuses such a file ("Elf is too large", the reason for the low-load firmware, FW-12), so eject is no route for it.
  - It booted through Aurora on 12-05 22:55 (start R) and ran six in the short sheet.
- **Not the fix firmware by eject:**
  - `S6CFIX.ELF` and `S6CHPC.ELF` are not on the stick (not in the 12-07 list).
  - An eject start of `smp6c` has no picture (12-06), which would be a second variable.
- **The firmware for each step:**

  | Step | Firmware |
  | --- | --- |
  | K1 | `SMP6C.ELF` |
  | H1, H2a | the 11-25 firmware, copied for each archive's name |
  | H2b, H3b | `RFSH1.ELF` |
  | W | `RFSEN.ELF`'s firmware, copied for W's archive |

## 2026-12-08: the hang watch built: XenonPlatform 0.0.5d13 (host lane, 05:40 to 05:49; the lead's word after 05:40)

**The source check first** (xnu-792.24.17, read on the web: `osfmk/ppc/interrupt.c`, `savearea.h`, `exception.h`, `trap.h`):
- `interrupt()` calls `perfIntHook(type, ssp, dsisr, dar)` right after `disable_preemption()`, **before** `switch (type)`, so for every type including `T_DECREMENTER`.
  - `KERN_SUCCESS` returns at once, skipping the dispatch and the final `enable_preemption()`.
  - Any other value goes on as without the hook. The hook always returns `KERN_FAILURE` (5).
- `typedef kern_return_t (*perfCallback)(int trapno, struct savearea *ss, unsigned int dsisr, addr64_t dar)` is the AltiVec hook's prototype too. `perfIntHook`, `perfTrapHook` and `perfASTHook` are each a `perfCallback`.
- `T_DECREMENTER` = 0x09 × 4 = **0x24**; `T_INTERRUPT` = 0x14.
- savearea:
  - `save_srr0` at 0x180 (a comment in the source);
  - `save_srr1` 0x188, `save_lr` 0x198 (from the `uint64_t` sizes, consistent with the comment 0x1A0 at `save_ctr`, and with the AltiVec hook's 0x18C and 0x1BC that are proven on the Xbox);
  - the low words 0x184, 0x18C, 0x19C.
- `per_proc`'s `cpu_number` has no offset comment. The hook reads it as the AltiVec hook does (thread from SPRG1, `+0x200` to `per_proc`, the first halfword), which ran on the Xbox.

**The code** (branch `platform/hw1-hangwatch` from `platform/cp6-rfsh1` `119121c`, which is `rfsen`'s screen copy plus the panic sinks; **commit `a4c0823`**, pushed). It is off unless the personality has `XenonHangWatch`:
- **`HangWatch/xenon_hw.c` (C):**
  - **the hook:** on a decrementer it writes SRR0, SRR1, LR, SPRG1 and the timebase into its own processor's ring of 8;
  - **the check:** once a period (timebase >> 26, 1.35 s), claimed with `lwarx`/`stwcx.`. It reports a processor that ticked before and stood still for 2 periods, or the user heartbeat unchanged for 8 periods once armed;
  - **the record text:** built without `snprintf` or division.
- **`XenonPE_HangWatch.cpp`:**
  - installs the hook only if `_perfIntHook` and `_interrupt` resolve, `interrupt()` loads the hook word (the `lis`/`lwz` pair check), and the word is 0;
  - **emit:** the record goes to unused RAM at `0x08104000` (8 KiB after the panic record, magic `XHNG`), then onto the screen with `drawPanicScreen`, then to the panic sinks only with `XenonHangWatchSinks`. At most 4 records, 8 periods apart. **No panic is called.**
  - `setProperties`: `XenonHangWatchBeat` (the user heartbeat; 0 disarms) and `XenonHangWatchTest` (formats a record without the screen and publishes it as `XenonHangWatchLastTest`);
  - the counters (`…Checks`, `…Fires`, `…LastMask`, `…Beats`, `…Ticks`) are published from `serializeProperties`, never at interrupt time.
- **Host test** `XenonPlatform/test/xhw_test.c`: **XHW TEST PASS, 0 failures.** Five broken versions fail:
  - a stall one check late: 3 failures;
  - an unstarted processor watched: 8;
  - refire off by one: 1;
  - the heartbeat ignored: 1;
  - ticks counted twice: 6.
- **G5, from clean twice** (`hw13`, `hw13b`, load 0.05):
  - exit 0 and 0 warnings both times;
  - **XenonPlatform `c8b259f58149b4c2ed7f0ff54b479ef4`** both times (168,784 bytes);
  - `nm -u`: 503 imports, **every one in `imports-boot-union.txt`**. Against d12, two more (`OSDictionary` and `OSNumber`'s `metaClass`), both already in the union;
  - `xenon_hw.o` and `XenonPE_HangWatch.o`: 0 division and 0 float instructions. The kext: 0 `divd`. `xenon_hw.o` has the one `lwarx`/`stwcx.` pair.
- **Not done:**
  - Tiger's no-load link check (a look at the Xbox; with the staging);
  - the user heartbeat tool `xhwbeat`, a few lines that set `XenonHangWatchBeat` once a second;
  - composing a profile. Not composed and not staged: a profile is a sitting and the owner's word.
- **Known limit:** a processor stopped on purpose (`xenon-cpu-start N stop`) would be reported as stopped. In the trials processors are only started.

## 2026-12-08: is the screen saver the variable? Controls for the owner; and a record of where each processor is at a hang (host lane, the lead 05:33; proposals, nothing built)

**1. A correction that changes the question.** On 12-07 I wrote that "the only run with six that passed for long (`smp6c`, 2 hours) had the display quiet". **My own entry of 2026-11-25 says otherwise:**
- "The screensaver started after about 20 minutes (from the third check on, load average about 1.0)". The six loops took 3.79 to 3.81 s without it and 4.23 to 4.59 s with it.
- So **`smp6c` ran six processors with the screen saver up for about 100 of its 121 minutes, and passed** (115 heartbeats, none missed).
- "The screen saver on six processors" is therefore not enough to hang the Xbox. The three `rfsen` hangs came at 28.5, 35.3 and 25.3 min with the screen saver doing three different things: started, running 24.6 min, relaunched every second. This fits the lead's doubt: **the time to the hang barely depends on what the screen saver does.**
- What `rfsen` has and `smp6c` did not (entry "why six processors hung on `rfsen`", item 2):
  - XenonPlatform from `gpu`'s `bdee019`: the banded screen copy with interrupts off between bands, the GPU heap and the panic screen. Under `smp6c` the copy probably did not run: XenosController stopped it; not checked.
  - The sensor poll (XenonSMC 0.0.5d2).
  - The firmware.
  - XenonEthernet 0.0.6d1 and XenonFramebufferTest 0.0.5d3.

**Controls that would decide it** (each needs the owner's words for six processors; a profile change is a sitting):

| | Trial | What it decides |
| --- | --- | --- |
| K1 | **`smp6c` again, six processors, 60 min, the screen saver left alone, the same recorder and loops as 12-08** | A pass reproduces 11-25 today, so the cause is in what `rfsen` adds. A hang means the cause is not in the drivers (the hardware today, its warmth, the recorder): the most informative of the three. |
| K2 | `rfsen` with six, 60 min, the screen saver kept away by `ssidle` (if today's A' holds) | A hang means the screen saver is out. A pass at 60 min against 25 to 35 min before puts it in. |
| K3 | `rfsh1` (no sensor poll) with six, 60 min | The poll in or out (the earlier proposal, point d). |

- **Order: K1 first.** It is a known profile, and it splits the field in two.
- **Criteria for K1, written now:**
  - the recorder and loops as on 12-08 (live record to the PC, ping);
  - six from minute 2 to minute 62;
  - **pass:** no stall of 10 s or more, `av=6` and every decrementer advancing in every line, at least 58 loop cycles, no `panic.log`, WindowServer, Finder and Dock alive at the end;
  - record whether the screen saver ran and when (the recorder's `ss`);
  - **fail:** any hang.
- **How long `smp6c` ever ran with six:** once, 2 h 1 min on 2026-11-25, the screen saver up from about minute 20. I find no other run with six over 30 min on any profile in my log.

**2. A record of where each processor is when the heartbeat stops.**

What there is now:
- `platform/cp6-panic-record` (XenonPlatform 0.0.5d6, key `XenonPanicSinks`): at a **panic**, `savePanicInfo` writes the RAM record and the panic screen, then calls up to four registered sinks (the `network` thread's UDP frames to `panic-listen.py` on the PC).
- None of the three hangs panicked (the owner saw the desktop, no text). So nothing in there fires at a hang.

What this morning's hang shows about what still ran:
- Pings were answered for at least 31 s after user processes stopped. On Tiger an echo reply needs the Ethernet interrupt on processor 0, the driver's work loop thread and the DLIL input thread.
- So **kernel threads on processor 0 still ran.** New TCP connects and user processes did not.
- A watchdog that is a kernel thread, or that runs in processor 0's interrupts, would have run.

**The plan** (XenonPlatform, behind a key `XenonHangWatch`, off by default; a profile of its own; nothing built):
- **W1, samples:** a hook on `perfIntHook`, resolved at runtime with `resolveKernelSymbolExact("_perfIntHook")` as the AltiVec hook resolves `_perfTrapHook` (no new import).
  - On every decrementer interrupt, it writes SRR0, LR, the current thread and the timebase into a ring of 8 entries per processor.
  - That is a few stores, with no lock (each processor writes only its own ring).
  - First check in xnu-792.24.17 `osfmk/ppc/interrupt.c` that `interrupt()` calls `perfIntHook` for `T_DECREMENTER`, and what a return value other than `KERN_SUCCESS` does.
- **W2, the detector:** a kernel thread at a high priority, or a timer on its own work loop, every second:
  - each processor's decrementer count (per_proc + 0x824, as the recorder reads it) and its ring's last time;
  - a user heartbeat: a small user tool sets a XenonPE property once a second (`IORegistryEntrySetCFProperty`; XenonPE's `setProperties` records the time), and the detector reads the time of the last set.
  - **Trigger:** a processor without a decrementer for 2 s (stuck with interrupts off), or no user heartbeat for 10 s while every decrementer advances (a lock or a scheduler hang).
- **W3, the output when triggered**, once, then every 10 s:
  - the text through the panic sinks of `cp6` (UDP to `panic-listen.py`, which runs on the PC during a trial);
  - the same text drawn by the panic screen's code into the framebuffer, as a photo for the owner.
  - The text: per processor, whether its decrementer advances, its last 8 SRR0 and LR samples, its current thread; processor 0's own ring; `hw.availcpu`.
  - No panic is called: with processors stuck, the panic path's stop of the other processors may hang itself.
- **W4, reading:** the PCs are turned into function names offline, with Tiger's kernel symbols and the kexts' load addresses (`kextstat`, saved at the trial's start).
- **W5, tests:**
  - host tests of the ring and the trigger;
  - on one processor, the sink path with a test trigger (property `XenonHangWatchTest`, as `XenonPanicSinkTest`);
  - a real trigger needs two processors and the owner's word.
- **Cost and risk:** W1 adds code to every interrupt, so it is off by default and on only in the trial's profile. A ring that stops filling on one processor while the others fill is already the answer to "which processor stopped first", the question the 12-07 record could not answer.

## 2026-12-08: one processor: the real start traced, the storm for 15 min, then `ssidle` against it (criteria written 05:36, before any run; the owner 05:33, the lead 05:33)

**The owner (05:33, on the desk):** "Do your tests why it failed this time". The lead's reading, which binds me: tests on ONE processor and readings; no processor started.
- **Boot:** 05:29:56, `rfsen`, base state, the cache used. **Claimed quiet at 05:35.**
- **When the screen saver is due:** `HIDIdleTime` was 76.7 s at 05:35:11, so the last input was at about 05:33:54. This morning it came 20 min 9 s after login (04:51:25 to 05:11:34). So it is due at about **05:53:54**.
- **The order changed from the lead's A, B, C to C, B, A, my call.** Running `ssidle` first resets the idle clock, which would push the next real start to about 06:16, past the hour. Running C and B on the real start, then `ssidle` against the storm, gives all three before the release at about 06:15.
  - The price: A is shown as "`ssidle` ends a running storm and holds `ss=0` for 5 minutes", not as "`ss=0` past a natural start". The ready `ssidle-check.sh` (I1 to I6) stays for that later.

**Set-up:** from about 05:38, as this morning:
- `smp6r-rec.pl rec-b.txt 40 ssoff` (1 s lines, fsync, a kill each second the screen saver is seen, `VM` every 10 s);
- `smp6r-load.sh` (the loops every minute);
- on the PC, a live tail of the record and ping every 0.2 s;
- `sse-trace.pl` (new, this commit): from `HIDIdleTime` 1140 s, `fs_usage` filtered to lines naming screensaver or ByHost, plus each new `ScreenSaverEngine`'s parent (the first 5), until 60 s after the first.
- No processor is started.

**Criteria:**
- **C, a reading:** `sse-trace` names the parent of the first `ScreenSaverEngine` processes, and the screensaver and ByHost files opened in the first 60 s (by which process, found or not). PASS when both files have content.
- **B, the storm on one processor:**
  - **B0, the condition:** `ScreenSaverEngine` is relaunched and killed for at least 15 min, with at least 800 kills, every one `exit 0`.
  - **B1, no hang:** the PC's live record never stalls for 10 s or more, and no ping reply gap is over 5 s.
  - **B2:** `av=1` in every line.
  - **Reading:** no hang means the storm alone does not stop one processor in 15 min (on six it hung after 12.7 min). A hang means six are not needed for it; then nothing is done to the Xbox until the owner is back.
- **A', `ssidle` against the storm** (`ssidle 10 ua 30`, started after B's 15 minutes):
  - **A1:** the first round has `rc=0` and 1000 ms or less after the reset.
  - **A2:** no kill later than 5 s after the first reset, and `ss=0` in every line for at least 5 min after it.
  - If A1 holds and A2 fails, the starter does not go by `HIDIdleTime`.
- **End:** recorder, loops and `ssidle` stopped; no `ScreenSaverEngine` running; `xbox-health.sh --no-gpu-suite` PASS; release by about 06:15.

**First results (05:53:56 to 05:55:53):**
- **C:** the screen saver came at **05:53:56**, as predicted, 20 min after the last input (05:33:56).
  - **Its parent is loginwindow** (pid 133, `loginwindow console`), and the process is `ScreenSaverEngine -idleCheck` (pid 3843).
  - The trace has **no preference file read by loginwindow or by `ScreenSaverEngine`**. The only ByHost files in it are sshd's, named by host name (`…/ByHost/.GlobalPreferences.<host>.local.plist`).
  - The recorder's kill came in the same second, while `ScreenSaverEngine` was still loading frameworks (319 lines of it, all library opens), so it never got to its preferences. C is half answered: the starter is loginwindow; the file is not seen.
- **B0 not met:** **one** kill (05:53:56), then `ss=0`. **No relaunch for at least 2 minutes** on one processor.
- **That undoes a claim of mine from this morning.** "Loginwindow relaunched it within a second of every kill (763 times)" is not shown: the recorder logs no PIDs. Its lines say only that each second a `ScreenSaverEngine` was there and `killall` found one (exit 0). **It may have been one process that did not die on SIGTERM, signalled 763 times.** That would also fit the owner's "no screensaver is running, it's just the Mac OS X Desktop".

**B', written at 05:56 before it runs** (it replaces B, whose condition did not arise; one processor):
- The recorder is restarted without kills. A PID logger writes every second the PIDs of all `ScreenSaverEngine` processes.
- **T0:** `ScreenSaverEngine` started by hand as the console user (`open` of `ScreenSaverEngine.app`), so the screen saver runs as on 12-07 evening.
- **B'0:** it runs, with one PID, for at least 8 minutes.
- **B'1:** no hang (the live record never stalls 10 s; ping gaps 5 s or less); `av=1` in every line.
- **B'2, SIGTERM on a running screen saver (T0 + 8 min):** one `killall ScreenSaverEngine`; then one a second for 60 s, as the recorder did this morning. Recorded: whether the PID is gone within 2 s, the PIDs seen during the 60 s, and whether loginwindow starts a new one.
- **Reading:**
  - If the PID outlives SIGTERM, this morning's "storm" was one stuck process.
  - If a new PID comes each second, it was a relaunch storm, as I wrote.
  - If it dies and nothing comes back, the six processors made the difference.
- **Then A':** `ssidle 4 ua 30`, which shows whether a running screen saver stops with the idle reset, and that loginwindow starts none after it. Release by about 06:15.

**Results (05:56 to 06:12), one processor throughout. Records in `/tmp/claude-1000/s/751118246243/scratchpad/onecpu-2026-12-08/` (`xbox/` with MD5s from the Xbox).**
- **B'0 PASS:** pid 5419 (parent 75, the `open`; not loginwindow) ran from 05:57:47 to the kill at 06:05:47, one PID for 8 min.
- **B'1 PASS:** no stall in the live record, `av=1` in every line (`rec-c.txt`, 05:56:48 to 06:11:09).
  - Faults about 30,000 per 10 s with the saver (21,500 in its first 10 s), zero-fill 14,000 to 23,600 per 10 s.
  - **`sc_usage` on WindowServer** (`gpu`'s item b, `scu-run.txt`): a `vm_allocate` and a `vm_deallocate` of an 8 MiB, full-screen buffer about once a second, so about 2,000 zero-fill faults a second come from WindowServer alone.
- **B'2, SIGTERM:** 5419 was gone within 0.4 s (`sigterm.txt`). loginwindow started a new engine at once and after each kill of the next 15 s: 7373, 7405, 7416, 7426, 7434, 7443 (all parent 133), the last at 06:06:01. From 06:06:03 none, to the end of the 60 kills (06:07:04) and after.
  - **Reading:** on one processor, SIGTERM kills the engine. loginwindow relaunches 6 times in about 16 s, then stops. So it was neither one stuck process nor an endless storm here; the six processors made a difference (below).
- **A' (`ssidle 4 ua 30`, from 06:10:17):** on a second engine started by hand (7939, 06:07:24):
  - **A1 PASS:** `rc=0`, `HIDIdleTime` 25,602 → 203 ms and 30,206 → 202 ms (`ssidle-a.txt`).
  - **A2 FAIL as written:** the reset does not end a running screen saver. 7939 ran on until my kill at about 06:10:19.
  - After that kill, loginwindow started one `ScreenSaverEngine -idleCheck` (8702), which slept at 0 % CPU. It was still there at the release.
  - Earlier, outside A': a second call 3 s after a reset did nothing. Rounds 30 s apart work, so `ssidle` keeps INTERVAL 30.
- **`gpu`'s item a, what could grow per start** (`grow.txt`, one line a minute, 05:48 to 06:10):
  - IOFramebufferSharedUserClient stayed 0 and IOFramebufferUserClient 1 throughout. WindowServer kept 2 threads.
  - WindowServer's ports went 115 → 121 → 120, and its RSS 14.3 → 30.6 MB with the saver, 22.7 MB after. loginwindow did not change.
  - `zprint` before the tests and at their end: only `pmap_mappings` changed by more than 200 KB (current size 2,795 → 3,481 KB), which fits WindowServer's larger RSS.
  - No growth per start was seen.
- **End PASS:** everything of mine stopped; `xbox-health.sh --no-gpu-suite` HEALTH PASS at 06:12:09; released at 06:12:18. Left: 8702 (loginwindow's own, sleeping) and my files in `~/osx360-platform/smp6r`.

**What the one-processor record says about this morning's six** (the lead's 06:04 question):
- On six, from 05:11:34 to 05:24:16, the recorder found an engine and killed it with exit 0 every second, 763 times. One processor showed neither:
  - a kill of the early `-idleCheck` engine brought no relaunch;
  - a kill of a running saver brought 6 relaunches, then none.
- So on six, either loginwindow never gave up, or one engine did not die on SIGTERM. The morning's record cannot tell which (no PIDs).
- **Its fault counts** (`rec-live.txt`, per 10 s): zero-fill was about 3,900 until 05:10:50, then about 26,800 from 05:11:50, flat (26,050 to 26,923) until the hang. That is the size of WindowServer's 8 MiB-a-second cycle with a drawing saver on one processor (about 19,000). So WindowServer most likely ran that cycle for the whole 12.7 min, while the owner saw the plain desktop.
- **Either way, something on six differed from one processor from 05:11:34**, 12.7 min before the hang. `smp6c` ran the saver for 100 min without kills and passed.
- The recorder now writes the PIDs (`ss=N ssp=pid<ppid:stat,...`, `ca76da4`), so the next run tells the two apart in its first second of `ss=1`. `ssidle` from the boot on should keep loginwindow under 20 minutes, so that no engine starts and nothing is killed. That is shown here only by A1; `ssidle-check.sh` (I1 to I6) over a natural 20 min stays ready.

## 2026-12-08: does `ssidle` keep the screen saver off? One processor; criteria (written 05:33, before any run; the lead 05:31)

**After the hang** (the owner's restart 05:29:56, `rfsen`, one processor, no `panic.log`, the cache used):
- I copied the SSD's `rec.txt` (`8966abbf…`, 2,543 lines) and `load.txt` (`9a75ff0c…`), plus `system.log` 04:40 to 05:35. Then I released at 05:31:52 in the base state.
- **The SSD's record ends at 05:23:57,** 19 s before the live copy's last line (05:24:16). The file's time is 05:23:57 too.
- `system.log`'s last line before the restart is a copy line at 05:23:42; the copy lines are never more than 30 s apart. Between 05:11 and the restart it has no other line.
- **The owner on the hung screen** (desk, 05:27 and 05:28): "I tried to move the mouse it didn't move at all. On the screen is nothing to see, no error, nothing." and "But no screensaver is running. it's just the Mac OS X Desktop."
- On the new boot `mcxd` logs "Unable to get the ethernet address". Tiger names ByHost files by the Ethernet address; the Xbox's two files are named by host name instead. That may be why the starter's file differs (not shown).

**The check** (`tools/host/smp6r/ssidle-check.sh OUT 30`), on the lead's word after `gpu` releases, on the same boot. **One processor only.**
- It refuses to start unless `hw.availcpu` is 1.
- It copies `ssidle` (`59e7c626…`, checked) and starts:
  - the recorder **without** kills (1 s lines with `ss`);
  - `ssidle 30 ua 30` as the console user.
- One look a minute; at the end it fetches both records and runs `xbox-health.sh --no-gpu-suite`.
- `ssidle`'s first round reads `HIDIdleTime` before its reset: the time since the last other input (`gpu`'s driven use or anything else).

**Criteria:**
- **I1, the reset works over SSH:** the first round has `rc=0` and an idle time of 1000 ms or less after the reset.
  - If `ua` fails it, the script stops it and tries `mouse` once; the same criteria then apply to `mouse`.
- **I2, every round:** `rc=0`, and 1000 ms or less after the reset. Every round after the first finds 32,000 ms or less before its reset, so nothing else holds the idle time up.
- **I3, the condition:** no `ss=1` line in the whole record, and no `ScreenSaverEngine` at the end.
- **I4, long enough:** the last round comes at least 25 min (1,500 s) after the last other input, so at least 5 min past Tiger's 20-minute start.
- **I5:** `av=1` in every line; at least 99 % of the seconds recorded.
- **I6, the regressions:** `xbox-health.sh --no-gpu-suite` PASS at the end (SSH, WindowServer, Finder, Dock, crash logs, an Ethernet round trip, audio).
- **PASS** when all six hold. Then `ssidle` replaces the kills in the next six-processor trial, which needs the owner's new words.
- **I3 failing with I1 and I2 holding** means the starter does not go by `HIDIdleTime`; then the next step is the lead's trace with `fs_usage`.

## 2026-12-08: six processors on `rfsen` with the screen saver "kept off": HANG after 25.3 min; U7 failed (04:56 to 05:25; the owner's "Yes, start it" of 04:55, through the lead)

**The run.** `smp6r-run.sh OUT 120 60 ssoff`, criteria U1 to U7 as written on 2026-12-07 (entry "ready for the next sittings").
- **State:** the owner's start; booted 04:50:56; `rfsen`, the default's drivers, one processor, no `panic.log`, the driver cache used. My look at 04:56:11. Nothing loaded by hand.
- I copied the current recorder (`fe76a58c…`; the Xbox had last night's version) and `smp6r-load.sh` (`526b5b29…`).
- Before the run, the per-host screen saver setting read `idleTime = 0` (Flurry).
- **Times:** GO 04:56:40. Processors 1 to 5 started 04:58:47 to 04:58:59. Six from 04:58:59.
- Times below are the Xbox's; the PC is 5 s ahead.

**What happened:**
- **04:58:59 to 05:11:33: 12.6 min with six and no screen saver.** Every line has `ss=0`.
- **05:11:34: `ScreenSaverEngine` appeared,** about 20 minutes after login (Tiger's default idle time, as on 12-07).
  - The recorder killed it every second (`exit 0` each time). Loginwindow started a new one within the same second: **763 kills from 05:11:34 to 05:24:16.**
  - So U7 failed from 05:11:34: the run stopped being a test of "screen saver off".
- **Page faults, from the 10 s `VM` lines:**

  | Period | Faults per min | Copy-on-write per min |
  | --- | --- | --- |
  | 05:00 to 05:10, six processors, no screen saver | 74,000 | 12,400 |
  | 05:12 to 05:24, a new `ScreenSaverEngine` every second | 306,000 | 29,700 |

  The faults with no screen saver are mostly the recorder's and the heartbeat's `ps`, `sysctl` and `vm_stat`. The relaunch storm quadrupled them.
- **The lead's finding (05:21) and my answer:**
  - 05:22:23, one holder look:
    - The two ByHost files `com.apple.screensaver.<hostname>.plist` and `.localhost.plist` were both written 12-07 06:34:48.
    - The Xbox has no `en0`.
    - `HIDIdleTime` stood at 1847 s.
    - So loginwindow reads neither file and uses the default.
  - I wrote `ssidle.c` (this commit): it resets the idle time with `UpdateSystemActivity(UsrActivity)` every 30 s, or posts a mouse-moved event at the pointer, and prints `HIDIdleTime` before and after each reset. G5 build `59e7c626…`. On the G5 one call took the idle time from 52,977 s to 0.2 s.
  - The scp to the Xbox at 05:25:0x failed (`Connection closed`): **ssidle never reached the Xbox and never ran.**
- **05:24:16: the hang.**
  - The last recorder line and the last heartbeat are from the same second (05:24:16): `av=6`, `ss=1`, all six decrementers advancing, plus a kill that second.
  - The heartbeat session then timed out. New SSH connections timed out at TCP connect.
  - The watcher stopped at 05:24:52, after 31 s without a heartbeat, and the lead had a note and a message at 05:25.
  - **Pings were still answered** when the watcher stopped (8,161 replies, longest gap 0.2 s; 53 in the last 10 s).
  - 25.3 min with six; 12.7 min after the screen saver first appeared.

**What this settles:**
1. **Last night's missing 6 s were the SSD's.** Tonight the PC's live copy has the recorder's lines up to the heartbeat's last second. The recorder was not blocked before the hang; the SSD lost lines that were written but not yet durable (12-07 open point).
2. **Killing the screen saver does not keep it off.** Loginwindow restarts it at once while the HID idle time is over its limit. The way to keep it off is to reset the idle time (`ssidle`), not to kill the process.
3. **Three hangs on six processors, all with the screen saver up:**

   | Trial | Time with six before the hang | Screen saver up before the hang |
   | --- | --- | --- |
   | 12-07 17:37 | 28.5 min | yes, start not recorded |
   | 12-07 20:26 | 35.3 min | 24.6 min, one instance |
   | 12-08 04:58 | 25.3 min | 12.7 min, a new instance every second |

   The 12.6 minutes with six and no screen saver passed, but they are shorter than any hang so far, so they prove nothing.
4. **A new signature:** ping alive for at least 30 s after user processes and TCP connects stopped. That means interrupts and the IP input path on processor 0 still ran, while anything needing a user thread, or a new socket for TCP, did not. On 12-07 the ping died within about 1 s of the heartbeat. A stuck processor holding a VM or zone lock would fit both, and so would the fault-heavy storm bringing the hang sooner. Not shown.

**Verdict:**
- **Not a test of "screen saver off":** U7 FAIL from 05:11:34, so by the criteria the run is not judged on U1.
- **As a record:** a hang after 25.3 min with six (U1 would fail).
- U2 and U3 PASS up to the hang: 1,518 lines; `av=6` and all decrementers advancing every second.
- U4 to U6 are not read; the SSD side waits for the restart.
- Nothing was done to the Xbox after the hang. My claim stays until the owner is back.

**Next:**
1. When the owner is back, the owner tells the lead what the screen showed. Then a power-off and an eject start (the owner's hands). After the restart, copy `rec.txt`, `load.txt` and the screen copy lines, then release.
2. **The trial again, with the screen saver really off:** `ssidle 90 ua 30` started before processor 1, and the recorder's `ssoff` kept only as a check (a kill then counts against U7).
   - First, on one processor, show that `HIDIdleTime` falls back after each reset and that `ScreenSaverEngine` does not appear 20 minutes after login.
   - If `ua` does not reset it over SSH, use `mouse`.
   - Needs the owner's words.

## 2026-12-07: six processors on `rfsen`, a trial (written 17:36, before any run; the lead 17:31 and 17:36)

**What it tests.** The hypothesis of 12-05: six processors under `gpudev` panicked twice, 20 to 55 s after the starts, because the screen copy held processor 0 with interrupts off. Since `rfsh1` the copy runs in bands with interrupts on.
- A pass supports the hypothesis but does not prove it: `rfsen` also differs in firmware and XenonSMC (sensor poll on).
- It needs the owner's own words and a change of CLAUDE.md section 12; the lead passes them on with the time. Only then do I claim and begin.

**State:** a fresh `rfsen` cache boot, nothing loaded by hand. `rfsen` registers 6 processors and runs 1; they are started by hand with `xenon-cpu-start` (in the home folder), as on 12-05 and in `uptime6.sh`.

**Script:** `/tmp/claude-1000/s/751118246243/scratchpad/smp6/smp6-trial.sh`, written to `smp6-trial.log` beside it on this PC, every line with the PC's time. A panic loses nothing read before it.
- `start`/`stop` also write a `logger` line and `sync` on the Xbox before the command.
- Called `R` below.

**Commands, in order (about 45 minutes):**

| Step | Command | What |
| --- | --- | --- |
| 0 | `desk.sh claim platform "six processors on rfsen (the owner's words HH:MM)"` | read the last lines of `coordination/xbox/log.md` |
| 1 | `R snap P0` | the base: processors 6/1, `panic.log`, crash-log bytes, GUI PIDs, `system.log` count |
| 2 | `R hb` (in the background, until step 9) | the heartbeat every 10 s |
| 3 | `R load P0` | the one-processor base: `one` = t1, and six loops on one processor |
| 4 | the lead announces to the owner; wait 5 s; `R start 1` | |
| 5 | 5 minutes; `R snap P1` | the owner: does the menu-bar clock move? |
| 6 | `R start 2` … `R start 5`, 10 s apart; then `R load P6-0` | |
| 7 | `R load P6-5` … `R load P6-30` every 5 minutes; `R snap P6-15` | |
| 8 | `R snap P6-30`; `tools/host/xbox-health.sh` | the owner: the clock still moves? |
| 9 | `R stop 5` … `R stop 1`, 10 s apart; `R snap P-end`; end the heartbeat; `desk.sh release platform "…"` | a criterion of its own, taken after 1 to 8 are safe in the log |

**Criteria (all must hold):**
- **S1:** each `start` prints `0x0` (as on `smp6c`), and `hw.availcpu` rises by 1 each time, to 6.
- **S2:** 0 panics. No 3 missed heartbeats in a row over 5 minutes with 2 processors and 30 minutes with 6.
- **S3:** with 6 running, the slowest of the six loops takes at most 3 × t1 at every load. On one processor they take about 6 × t1; this shows the processors work.
- **S4:** from P0 to P6-30 these stay unchanged: the WindowServer, loginwindow, Dock, Finder and SystemUIServer PIDs; the crash-log bytes; no `panic.log`; the count of `system.log` lines with panic, timeout, spinlock or hung (36 at 17:37). The kernel log is not used for this: it rolls over.
- **S5:** `xbox-health.sh` 0 failures at P6-30 (SSH, the GUI, Ethernet, audio).
- **S6:** the owner sees the menu-bar clock move at 5 and at 30 minutes (the screen copy runs).
- **S7 (separate):** each `stop` prints `0x0` and `hw.availcpu` falls back to 1. The 12-05 panic at 08:15 came during a stop; a fail here is a finding of its own.

**Stops:**
- A `start` that does not print `0x0`: no further start.
- A heartbeat's STOP line (30 s without an answer): the lead gives the owner the line below.
- A changed GUI PID, more crash-log bytes, or a new panic, timeout, spinlock or hung line: `R snap STOP`, no further step, and a shutdown on the owner's go.

**Tried at 17:37 as a look** (the lead's fresh `rfsen` boot, 2 minutes up, the desk the lead's, quiet=no). `hb 3` and `snap TRY2` worked:
- 3 heartbeats 10 s apart;
- processors 6/1; no `panic.log`; 1,934,745 crash-log bytes; the GUI PIDs; 36 `system.log` lines with panic, timeout, spinlock or hung;
- the copy at 548 to 551 ms per screen in 68 bursts, the longest burst 8.2 to 8.8 ms with interrupts on.

The kernel log also says "Panic screen armed" and "No panic record from before this boot": a panic should now show its text on the screen. A power-off loses the record, so the photograph stays the record. `load`, `start` and `stop` are not tried: they need the claim.

**The line for the owner if it panics:** "If the screen shows panic text, or the picture stops and SSH is gone for 30 s: please photograph the whole screen first, so that the text can be read. Then hold the power button until the light goes out, and press eject to start the default `rfsen`. Nothing on the stick needs to change."

**Result: STOPPED at 18:14 (S2 fails).** The run was on the owner's "Yes" of 17:37 (desk note owner 17:37), the lead's `rfsen` boot of 17:35:26 (eject, cache boot 64,679, health PASS 17:36), claimed 17:38. Activity Monitor was open from 17:39:10 (the owner's own use, allowed by the lead). Records: `/tmp/claude-1000/s/751118246243/scratchpad/smp6/smp6-trial.log`.

What ran:
- **Starts:** processor 1 at 17:39:44; 2 to 5 at 17:44:56, 17:45:07, 17:45:18, 17:45:29. Each printed `0x0`, and `hw.availcpu` rose 2, 3, 4, 5, 6. **S1 passes.**
- **Load:**
  - P0 on one processor: one loop t1 = 4.57 s; six loops 31.25 s.
  - With six: one load at 17:45:49, then idle with heartbeats until 17:48:50.
  - From 17:48:52, `uptime6.sh`'s cadence: every 60 s six loops and a 16 MiB Ethernet round trip with MD5. My 17:36 list had a load only every 5 minutes; the 17:32 proposal said `uptime6.sh`'s load. Changed on the lead's 17:48 question, inside the owner's yes.
- **S3 passes for every load (26):** the slowest of six was 4.11 to 4.26 s, against the limit 13.7 s. 25 Ethernet round trips were all OK.
- **S4 held at P1 (17:44:55) and P6-15 (18:01:04):** the same GUI PIDs; 1,934,745 crash-log bytes; 36 `system.log` lines; no `panic.log`.
- **Tiger told user tools six** (17:51): `hostinfo` "Processors active: 0 1 2 3 4 5", `hw.activecpu` 6. Activity Monitor showed one; it was started 34 s before processor 1.

**The stop:**
- The last heartbeat came at 18:13:57 (the Xbox's clock 18:13:51; `hw.availcpu` 6; load 1.05). That is 28.5 minutes after all six were up.
- Cycle 26's single loop ended 18:13:55 (2.69 s). During its six loops SSH timed out at 18:14:09, then "No route to host". 3 heartbeats were missed by 18:14:31 (STOP line).
- **S2 fails.** 214 heartbeats were answered before the stop. S5 to S7 were not reached.
- Panic or hang: the owner's view of the screen (asked through the lead at 18:15).
- **The owner, 18:46** (desk note owner 18:46): "The screensaver was hanging and nothing else was seen." So no panic text was seen, the screen saver's picture stood still, and there is no photograph. The owner switched off and started again; SSH answered at 18:47:35.

**What the new boot kept** (my looks 18:47 to 18:48; boot of 18:46:42, cache boot 64,679, one processor):
- no `panic.log`, and "No panic record from before this boot" (a power-off clears it);
- no new crash log: the newest is still `avtest.crash.log` of 15:14;
- no `system.log` line from 18:01:00 to the hang except the screen copy's own. Nothing about a panic, a timeout or the screen saver.
- **The screen copy with six processors:** 580 to 591 ms per screen, the longest burst 10.4 to 13.1 ms, interrupts on. With one processor it was 548 ms and 8.2 to 8.8 ms.
  - Its last line is 18:13:16; lines came every 28 s (18:12:20, 18:12:48, 18:13:16), so the line due about 18:13:44 is missing, while SSH still answered at 18:13:51 by the Xbox's clock.
  - That the copy stopped first is **not shown**: up to 30 s of log can be lost in a hang before the disk is written.

**Verdict:**

| Criterion | Result |
| --- | --- |
| S1 | PASS |
| S2 | **FAIL**: a silent hang after 28.5 minutes with six, no panic text |
| S3 | PASS (26 loads) |
| S4 | held at 18:01; after the hang nothing new was written |
| S5 | not reached |
| S6 | the clock: no answer came to me; at the end the picture stood still |
| S7 | not reached |

**The trial: FAIL.**

**What it does to the hypothesis of 12-05:**
- Under `gpudev` the panics came 20 to 55 s after the starts, twice, with the whole-screen copy holding processor 0 with interrupts off. Today, with the copy in bands and interrupts on, six processors ran 28.5 minutes, 26 loads and 25 transfers, before anything went wrong. That is 30 times the old window. **The quick panic is gone, which supports the hypothesis** (not proven: firmware and XenonSMC also differ).
- **A different failure came instead: a hang without a panic text.** Its cause is not known. Candidates, none shown:
  1. the SMC sensor poll, which `rfsen` has and `rfsh1` and `smp6c` do not;
  2. the screen saver's drawing together with the banded copy (it was running at the end, start time unknown);
  3. a race in the SMP, Ethernet or copy code that 2 hours on `smp6c` (no screen copy in bands, no poll) did not hit;
  4. a panic whose screen was not drawn.

**Proposal (each run needs the owner's word through the lead; nothing tonight):**
1. **The same trial on `rfsh1`.** It is `rfsen` without the sensor poll and is already on the stick, so the default is not touched; only how it is started is the lead's question. Six processors, the same minute cycle, 60 minutes, the screen saver off in System Preferences.
   - Pass: 0 hangs. Then the poll is the suspect, and `rfsen` follows with the screen saver off to tell candidates 1 and 2 apart.
   - A hang on `rfsh1` points at 2 to 4.
2. **Before any repeat:**
   - a heartbeat that also records the screen-copy count, so that it shows whether the copy stops before the network;
   - a 1 s `sync` loop on the Xbox during the run, so the log keeps the last seconds;
   - the owner photographs the screen even when it shows no text.
3. **Section 12's rule stays as it is.** Today's result does not lift it: six processors on `rfsen` hang within about half an hour.

## 2026-12-07: six processors on `rfsen`, the diagnostic trial: scripts and criteria (written 20:23, before any run; the lead 20:19)

This is the "smallest next trial" of 18:55 (entry "why six processors hung", point 8). It runs on the fresh `rfsen` boot of 20:16:53 (eject, cache boot, 64,679 free pages, one processor, nothing loaded by hand). **It needs the owner's own words for this trial on this boot.** CLAUDE.md section 12 still forbids more than one processor on `rfsen`; the 17:37 yes covered one trial only.

**Conditions:**
- `rfsen` as booted, with no Ethernet transfers and no user activity.
- The screen saver's idle time is 0 and `pmset` has `displaysleep` 0 (read at 20:20).
- Every minute, one perl loop and then six at once.
- 120 s on one processor first, then processors 1 to 5, 2 s apart, then **60 minutes with six**.

**The scripts** (`tools/host/smp6r/`; on the Xbox in `~/osx360-platform/smp6r/`):
- **`smp6r-rec.pl`** (Xbox, root; MD5 `3c624cd2…`):
  - one line a second, `fsync`ed to the SSD;
  - each line holds the time, `hw.availcpu`, each processor's external-interrupt and decrementer counts (per_proc + 0x814 and + 0x824, through `PerProcTable` 0x365000), and `ss=1` while `ScreenSaverEngine` runs.
  - It reads only. Dry run at 20:22:52, one processor: 7 lines in 7 s, processor 0's decrementer advancing about 290 a second.
- **`smp6r-load.sh`** (Xbox, the normal user; MD5 `526b5b29…`): the loops every 60 s, with a synced line before and after each cycle.
- **`smp6r-run.sh`** (PC, one background job):
  - snapshot S0, then a ping every 0.2 s and a 2 s heartbeat over one SSH session, both timestamped;
  - starts the recorder and the loops, waits 120 s, starts processors 1 to 5 (each must raise `hw.availcpu` by one), then snapshot S6;
  - watches for 60 minutes, then snapshot S1, fetches the records and runs the checker.
  - Exit 0: the time ran out. Exit 3: no heartbeat for 30 s. Exit 2: a start step failed, and nothing more is started.
  - A gap of 10 to 29 s is logged as `MISS`, then `STALL recovered`, and the watch goes on.
- **`smp6r-check.py`:** T2 to T6 from the records, tried on a made-up record.

**Pass criteria** (60 minutes from the first `av=6` line):
- **T1, no hang:** no heartbeat gap of 10 s or more; ping: no reply gap over 5 s.
- **T2, the record:** at least 99 % of the seconds have a line; no gap over 5 s.
- **T3, every processor alive:** `av=6` in every line. Each of the 6 decrementer counts advances in every line (one exception allowed per processor, for a line taken across a boundary).
- **T4, the load:** at least 58 cycles finish; the one-loop and six-loop times are recorded.
- **T5, no damage:**
  - no `panic.log`;
  - crash logs unchanged in count and bytes;
  - WindowServer, loginwindow, Dock, Finder and SystemUIServer keep their PIDs;
  - SSH works at the end.
- **T6, the screen copy alive:** `handleFramebufferTimer` lines keep coming (27 to 29 s apart at 20:20 on one processor), with no gap over 60 s.
- **Recorded, not judged:**
  - each second the screen saver runs (`ss=1`), although its idle time is 0;
  - interrupt rates per processor;
  - the loop times.
- **Verdict:** PASS if T1 to T6 all hold. A pass makes tonight's 17:37 extras the suspects (the Ethernet transfers, the screen saver, use), in the order of point 6: (c), then (b). A hang moves on to (d), `rfsh1`.

**What a hang's record must show:**
- **The PC:**
  - the last heartbeat (both clocks);
  - the last ping reply, and whether pings still come in the 10 s after the stop (the kernel still taking interrupts).
- **The SSD**, read after the owner's power-off and eject start:
  - `rec.txt`'s last line and the lines before it, giving the second, `av`, and which processor's decrementer stopped first;
  - `ss` at the end;
  - `load.txt`'s last line, which says whether the loops were running;
  - the last copy line in `system.log`, if it was written.
- **The owner:**
  - a photograph of the screen, even if it is blank;
  - whether the pointer moves;
  - then power off, and an eject start back to the base.

**At the start the owner does nothing.** After a pass, the six processors stay up: back to the base state takes a shutdown and an eject start, which need the owner.

**The run (the owner's "Yes, start it", 20:20, through the lead; my claim 20:24, quiet).**
- 20:24:21 S0: boot 20:16:53, 1 of 6 processors, 15 crash logs (2,186,626 bytes), no `panic.log`.
- The recorder's first line came at 20:24:23. Processors 1 to 5 started from 20:26:27 to 20:26:40, each raising `hw.availcpu` by one; six were up at 20:26:42.
- **The Xbox hung at about 21:02:02 (its clock).** That is 35.3 minutes after the first `av=6` line (20:26:39).
- The owner, 21:26: "Screensaver started and Xbox hung again I guess." The owner restarted it, and SSH answered again at 21:29:39. The owner's photo and the Caps Lock and mouse answers did not come before the restart.
- I copied the records off the SSD at 21:30 (MD5 the same on both sides) and released at 21:31:01 in the base state.

**My watcher's fault.** It took SSH's own error lines for heartbeats, logged 73 "recovered" stalls and did not stop. The lead heard of the hang at 21:27, 25 minutes late.
- Fixed in `c1bdc5b`: only lines starting `HB` count.
- On tonight's file the fix finds 1,109 real heartbeats in 1,525 lines.

**What the record shows** (the PC's clock is 7 s ahead of the Xbox's; times below are the Xbox's):
- **The last line on the SSD is 21:01:55:** `av=6` and all six processors' decrementer counts advancing.
  - Over the last 10 s, external interrupts and decrementers per second: processor 0 85/172; processors 1 to 5 0 to 2 external and 167 to 189 decrementer.
  - Every device interrupt goes to processor 0.
- **After that, still alive:** the PC's heartbeat shell (`date`, `sysctl`) answered at 21:01:57, 21:01:59 and 21:02:01, with `av=6`. The last ping reply came at about 21:02:02.6.
  - So the recorder's line for 21:01:56 never reached the disk, although user processes and the network ran for about 6 s more.
- **The record from 20:26:39 to 21:01:55:** 2,117 lines for 2,117 s, no gap. `av=6` in every line. No processor's decrementer ever stood still for a second.
- **The screen saver** (`ScreenSaverEngine`) ran from **20:37:24** to the end, without a break (1,472 lines), although `idleTime` read 0.
  - 20:37:24 is about 20 minutes after the desktop came up, which is Tiger's default idle time. So the setting I read is not the one that counts.
  - It ran for 24.6 minutes before the hang.
- **The loops:** 38 cycles; the last one finished at 21:01:32, and the next would have begun at 21:02:24. The hang came between two cycles.
  - The six-loop time was 3.6 to 3.9 s before the screen saver and 4.4 to 4.6 s with it. One loop alone took 2.5 to 3.1 s.
- **The screen copy:** 75 lines from 20:26:40 to 21:01:42, never more than 29 s apart, at 588 to 595 ms per screen. The next was due at about 21:02:10. `system.log` has no other line before the hang.

**What the record does not show:**
- Which processor stopped first: all six ran at 21:01:55, and nothing later is on the disk.
- Why the recorder's next line is missing. Either the recorder was blocked (in the disk write and `fsync`, in starting `ps` or `sysctl`, or in a `/dev/kmem` read) while the shell loop went on, or its last lines were written but not made durable on the USB SSD (HFS+ journal, the drive's cache). The record cannot tell these apart.
- Whether there was a panic, and what the screen showed. The owner's photo did not come. XenonPE's "No panic record from before this boot" says nothing after a power-off.

**Verdict: FAIL.**
- **T1 FAIL:** a hang after 35.3 minutes.
- Up to the hang:
  - T2 PASS: 100 % of the seconds.
  - T3 PASS: every processor alive every second.
  - T4: 35 cycles finished with six, short of the 58 only because of the hang; every one ran normally.
  - T5: no `panic.log` after the restart. Crash logs on the new boot are not read yet.
  - T6 PASS: copy gaps of 29 s or less.

**Tonight and 18:14 compared:**

| | 17:37 trial | This trial |
| --- | --- | --- |
| Profile, firmware, drivers | `rfsen` | the same |
| Six processors before the hang | 28.5 min | 35.3 min |
| The loops every minute | yes (every 5 min until 17:48) | yes |
| Ethernet transfers | 25 × 32 MiB | **none** |
| A user, Activity Monitor | open since 17:39 | **none** |
| The 1 s recorder (kmem, `ps`, `fsync`) | no | **yes** |
| The screen saver at the hang | up (start not recorded) | up since 20:37:24 (24.6 min) |
| At the hang | during the six loops | between loops |
| What died | ARP and the picture | heartbeat and ping within about 1 s of each other; ARP gone |

- **Out as the cause:** Ethernet traffic (finding 6, my rank 3). Tonight had no transfers and hung all the same. Out too: a user's activity, and the loop phase.
- **In both:** six processors on `rfsen`, the banded screen copy, the sensor poll, and **the screen saver running for many minutes**.
- The only run with six that passed for long (`smp6c`, 2 hours, 2026-11-25) had the display quiet.

**The next step (my proposal):**
1. **A sharper record before the next run:** the recorder's lines go to the PC as they are written (`tail -f` over the heartbeat's SSH session), so the last second does not depend on the disk. If the PC gets recorder lines up to the last heartbeat, the disk was the artefact. If they stop 6 s early again, the recorder was blocked.
2. **The cause, cheapest first:** the same trial with **the screen saver kept off for the 60 minutes.** That means finding where Tiger keeps the setting (the per-host file `~/Library/Preferences/ByHost/com.apple.screensaver.*.plist` that the screen saver reads), or the recorder stopping `ScreenSaverEngine` whenever it appears.
   - A pass makes the screen saver (a full-screen software OpenGL renderer on six processors) the suspect.
   - The trial after that: the screen saver started by hand at minute 1. A hang about 25 to 35 minutes later would pin it.
   - If the quiet run hangs too: `rfsh1` (no sensor poll), point (d).
3. **Host lane meanwhile:** read what the screen saver does that idle does not:
   - which threads and on which processors;
   - whether it calls into `IOFramebuffer` (`flushRect`, the cursor) and so into XenonPE's copy or `refreshFramebuffer()` with interrupts off (the audit's open GPU section). This is `gpu`'s code; I would ask.

## 2026-12-07: the `avcold` sitting: C1 to C3 PASS (19:48 to 20:11; the owner's "Yes, shut down." of about 19:45, through the lead)

## 2026-12-07: ready for the next sittings: the screen saver kept off, and the AltiVec speed measurements (host lane, 22:18 to 22:28; the lead 22:24)

**A correction first.** At 20:14 I wrote that `HookTicks` is a 32-bit counter that wraps after about 86 s. **That was wrong.**
- The field is `unsigned long long` (`xenon_av_hook.h:65`), read with a 64-bit timebase and published with 64 bits (`XenonPE_Patcher.cpp`, `setProperty(…, sum.ticks, 64)`).
- 3,776,944,886 at 20:11 was simply below 2^32. Nothing needed changing.

**(a) The six-processor trial with the screen saver kept off.** `tools/host/smp6r/`:
- `smp6r-rec.pl … ssoff`: as root, it stops `ScreenSaverEngine` with `killall` in the second it is first seen, and writes `SSKILL hh:mm:ss exit N`.
  - Which per-host file Tiger's screen saver reads could not be settled without the Xbox. `idleTime` 0 from `defaults -currentHost` did not hold tonight, nor did the lead's localhost plist.
  - Every 10 s it writes a `VM` line from `vm_stat`.
- `smp6r-run.sh OUT 120 60 ssoff` passes the mode on. The checker reports the kills.
- **Criteria** (written now, before any run; the same conditions as tonight's run, with the screen saver stopped):
  - **U1, no hang:** no heartbeat gap of 10 s or more for 60 minutes with six; no ping reply gap over 5 s.
  - **U2, the record:** at least 99 % of the seconds on the SSD and in `rec-live.txt` on the PC.
  - **U3:** `av=6` in every line, and every processor's decrementer advancing every second.
  - **U4:** at least 58 loop cycles.
  - **U5:** no `panic.log`; crash logs and GUI PIDs unchanged; SSH works at the end.
  - **U6:** copy lines no more than 60 s apart.
  - **U7, the condition itself:** `ScreenSaverEngine` never seen in two seconds running. Every `SSKILL` has exit 0. `ss=1` lines number no more than the `SSKILL` lines.
  - If U7 fails, the run is not a test of "screen saver off" and is not judged on U1.
- **Reading the result:**
  - A pass with U7 held makes the screen saver the suspect. The next trial then starts it by hand at minute 1.
  - A hang with U7 held moves on to `rfsh1` (no sensor poll).
  - Either way, the PC's live record shows whether the SSD lost the last seconds tonight.

**(b) The AltiVec speed measurements.**
- **XenonPlatform 0.0.5d12** (`99e8d8f`, branch `platform/av7-speed` from `9084ffc`, pushed), behind the key `XenonAltiVecTrapPages`, off by default:
  - **What it counts:** a table of 32 user pages per processor, holding the page of each emulated user word (live and cold). It is written by its own processor with interrupts off in the hook, uses a multiplicative hash, and has no division. The page is taken before the emulation moves SRR0 on.
  - **What it publishes:** `XenonAltiVecTrapPages`, the 24 busiest pages of all processors merged (`other=N 0xPAGE=COUNT …`), plus `XenonAltiVecTrapPagesNotShown` and `…Enabled`.
  - **Host test:** XAV TEST PASS, 0 failures. Mutants fail: note after the emulation 2 (the test word sits at a page's last word), key ignored 4, kernel words noted 2, `other` not counted 1, page 0 taken as empty 4.
  - **G5** (load 0.67): `av7d12` and `av7d12b` from `git archive 99e8d8f`. Both exit 0 with 0 warnings. XenonPlatform **`338f5f255308205e6874a45d8cd75a89`** both times (173,236 bytes). `nm -u`: 501, identical to 0.0.5d9's (`snprintf` and `setProperty(const char *, const char *)` were already imported). The hook object has 0 `divw`/`divd` and 0 float.
  - **Not composed and not staged.**
- **`tools/host/avspeed/`:**
  - **`avcost.c`:** N back-to-back `vmsumshs` (one of the 22) against N `vaddshs` (native) and the empty loop, 3 rounds, with the timebase. It prints ns per word and the difference, the full cost of a trapped word seen from user space.
    - G5 build `3cb7ea83…` (`-maltivec -mcpu=G4`).
    - G5 reference: 0.5 ns per word for both, so a difference of 0.0 to 0.5 ns.
  - **`cgbench.c`:** the same CoreGraphics work in a 1024×768 bitmap context (400 fills, 2,000 antialiased lines, 40 scaled and blended image draws, 300 text lines), in ms per round. It needs no window and no user.
    - G5 build `0ae8069e…`.
    - G5 reference, 3 rounds: fills 35.3/29.2/29.3, strokes 860.6/850.2/844.7, images 259.2/199.6/199.9, text 183.9/9.5/9.1 (the first round loads the font).
  - **`av-speed.sh OUT LABEL [N]`** (PC; needs the desk):
    - takes the binaries from the G5 and records the state and the `XenonAltiVec` counters;
    - runs `avcost`, `cgbench 5`, then TextEdit and Preview (activate and quit 3 times each, through `osascript` in the console session);
    - reads the counters again, with `TrapPages` if the key is on.
- **Criteria** (written before any run):
  - **M1, the cost of a trapped word** (on `avcold`, one processor): `EmulatedUser` rises by at least 3 × N during `avcost`. The three rounds' differences lie within ±10 % of their median. The result is that median.
    - With tonight's rate (31,800 words a second at the desktop), rate × cost gives the share of the processor the 22 take.
  - **M2, which code traps** (a profile with 0.0.5d12 and the key on, 10 minutes of desktop use): the 24 pages shown cover at least 80 % of the rise in `EmulatedUser`. They are named by library from the shared region's addresses. Reported, not judged further.
  - **M3, does the emulation pay:** `av-speed.sh` on `avoff` and on `avcold`, same boot kind, one processor, desktop idle. Compare medians per kind (cgbench rounds 2 to 5, the apps' three times).
    - If `avoff` is as fast or faster (within 10 %) in fills, images and both app launches, the emulation does not pay on the desktop as it is. The choice is then between reporting no AltiVec, or making the hot callers trap less (M2 names them).
    - Otherwise the emulation pays where the record shows it.

## 2026-12-07: the `dcbz` patcher on six processors (host lane, 22:10 to 22:17; the lead 22:13, `gpu`'s point 1)

Read from `rfsen`'s XenonPlatform source (`bdee019`, `XenonPE_Patcher.cpp`). `rfsen` has only `XenonPmapFastScan` on: the flush patch, the statistics (with their interrupts-off spinlock) and the `Emulate64` counter are off.

**What the source shows:**
- **When:** `wrapPmapEnter` (:578-662) rewrites only user pages mapped with `VM_PROT_EXECUTE`, before Tiger's own `pmap_enter`.
- **The fast scan** (`xenonPageHasDcbz`, :62-101) reads 1,024 words with data translation off and `EE` off. It takes no lock and waits for nothing.
- **The rewrite:** one aligned 32-bit `ml_phys_write` per word, to primary opcode 0, then `pmap_sync_page_data_phys` (Tiger's). The rewritten word is emulated by Tiger's `Emulate64`.
- **No torn word:** each change is a single aligned store.
- **Two processors on one page:** the same value is written either way (idempotent).
- **The only window:** a page that is already running elsewhere and has gained new `dcbz` words since its last scan. The other processor may run the old `dcbz` once more, which is a user-level effect.
- **Code made at run time** is not patched at all while the flush patch is off, on one processor as on six.
- **The conclusion:** nothing in the patcher can leave processor 0 unable to take interrupts, which is what the 21:02 hang looks like.

**What it does not show:**
- whether the screen saver's software renderer makes code, or how often it faults executable pages;
- whether Xenon's `icbi` reaches the other cores;
- the cache attribute of real-mode data accesses on Xenon. That matters on one processor as much as on six.

**For the next trial** (`3bb49bf`):
- `smp6r-rec.pl` writes a `VM` line every 10 s with `vm_stat`'s faults, copy-on-write, zero-fill, page-ins and page-outs, so the fault rate around a hang is on record.
- The start check and the checker skip those lines.
- No new kernel key. The screen saver is kept off, as proposed.
- `XenonPmapFastScan` false would remove our only interrupts-off real-mode routine. That is a separate run if wanted.

## 2026-12-07: the `avcold` sitting: C1 to C3 PASS (19:48 to 20:11; the owner's "Yes, shut down." of about 19:45, through the lead)

**The boot.** The lead started it at 19:48:07 by eject.
- A cache boot with 64,663 free pages and one processor (6 registered).
- XenonPlatform 0.0.5d11 with both keys on; `hw.optional.altivec` 1, `hw.vectorunit` 1.
- The lead's HEALTH PASS at 19:49. The stick menu went back to `default=rfsen` at 19:49.
- `XAVC.MKE` `facf6b0a…`, `AVCOLD.ELF` `0967ee15…`, firmware handle `07e69a14`.

**My reads** (`av-read.sh a0`, looks, the desk free each time; scratchpad `av5/av-reads.log`, labels `C3-start` and `C2-end`):

| Counter | 19:50:47 | 20:11:38 |
| --- | ---: | ---: |
| `EmulatedUser` (= `ProgramTraps`) | 1,908,251 | 32,206,646 |
| `EmulatedCold` | 59 | 3,594 |
| `RefusedNoVec` | 0 | 0 |
| every `ColdRefused*` | 0 | 0 |
| `Mismatch`, `RefusedIntsOn`, `CaseB`, `NotMine`, `VM`, `NotPassed` | 0 | 0 |
| `EmulatedKernel` | 0 | 0 |
| `HookTicks` | 239,224,678 | 3,776,944,886 |
| crash logs (files, bytes) | 15, 2,186,626 | 15, 2,186,626 |
| GUI PIDs (WindowServer, loginwindow, Dock, Finder, SystemUIServer) | 61, 77, 148, 151, 150 | the same |
| "Illegal instruction" / `EXC_BAD_INSTRUCTION` lines in `system.log` | 0 | 0 |

**The owner at the desktop, about 19:55 to 20:10** (the lead's reads, 889 s by the Xbox's clock):
- `EmulatedUser` +28,286,229, about 31,800 a second.
- `EmulatedCold` +3,188, about 3.6 a second. `RefusedNoVec` +0.
- `HookTicks` +3,339,070,986, i.e. 66.9 s in the hook: 2.37 µs per word, 7.5 % of the processor.
- The owner's words (desk note 20:10): "It was super slow, explainable, but everything worked out so far. I used the dock, the menubar, textedit opend activity monitor. It was super slow but working. Good Job!"

**`altivec`'s runs** (its claim 20:10 to 20:11:29; `coordination/notes/lead.md` 20:11):
- cold: 61 of 61 lines equal to the G5, 0 SIG;
- yield: 460 of 460 ran, 0 SIG, 0 values differ;
- every refusal +0.
- Its caveat: with the desktop busy, b2b's own cold words cannot be split from the desktop's.

**Verdict:**
- **C1 PASS.**
- **C2 PASS:** 889 s at the desktop against the 600 required; 0 new crash reports; `RefusedNoVec` +0; `Mismatch` and `RefusedIntsOn` 0.
- **C3 PASS:** `EmulatedCold` 3,594.
- **C4:** the `avtold` record of 19:00 stands.
- The comparison: on `avtold` (key off), 365 `NoVec` came in about 14 minutes and three GUI processes crashed. On `avcold`, 0 `NoVec` and 0 crashes came in 23 minutes.

**Found:** `HookTicks` is a 32-bit counter. At 3.78e9 it was about 2.5 minutes of such use away from wrapping (2^32 ticks is about 86 s in the hook). To fix in the next build: a 64-bit sum, or a wrap count beside it.

**The slowness** (`coordination/notes/lead.md` 20:14):
- The hook alone is 7.5 %. The cost of entering and leaving each trap is not measured; at 3 to 12 µs per word, the 22 would take 17 to 46 % of the one processor.
- Proposed:
  1. the full cost of one trapped word, measured from user space;
  2. a by-page census of the trapping addresses behind a key;
  3. the same desktop actions timed on `avoff` and on `avcold`.

## 2026-12-07: the cold gap: the plan, the source and the criteria (written 19:14, before any code; the lead 19:09)

**The change.**
- When a user thread traps on one of the 22 with VEC off (refused as `NoVec` today, so it gets `SIGILL`), the hook emulates the word on the thread's **saved** vector context instead of the unit.
- Behind the new key `XenonAltiVecColdEmulate`, off by default; with it off, 0.0.5d9's behaviour is kept bit for bit.
- Version 0.0.5d10, branch `platform/av6-cold` from `platform/av5-emulate` (`a60c6e1`).

**What Tiger's source says** (xnu-792.25.20). The files were saved from `https://raw.githubusercontent.com/apple-oss-distributions/xnu/xnu-792.25.20/osfmk/ppc/{cswtch.s,lowmem_vectors.s}` into a folder of their own and read with Python `-I`; `savearea.h` and `thread.h` were read through the web-fetch helper. The facts:

| What | Where | Status |
| --- | --- | --- |
| `struct facility_context`: `VMXsave` +0x10, `VMXlevel` +0x14, `VMXcpu` +0x18, `VMXsync` +0x1C | `thread.h` field order, 32-bit pointers | derived; `VMXcpu` +0x18 already works in 0.0.5d9's owner check |
| `savearea_comm`: `SAVprev` low word +0x04, `save_level` +0x18 | `savearea.h` | +0x04 from `SAVprev+4` in `cswtch.s`; +0x18 derived from three `addr64_t` before it |
| `savearea_vec`: `save_vrvalid` +0x7C, `save_vr0` +0x80, 16 bytes each | `savearea.h` comment "offset 0x0080"; `save_060[7]` "Fill 32 bytes" before `save_vrvalid` | +0x80 by comment, +0x7C derived |
| `savearea`: `save_vrsave` +0x1BC, `save_vscr` +0x1C0 | `savearea.h` | +0x1C0 by comment; +0x1BC derived (`save_ctr` 0x1A0, `save_dar`, `save_cr`, `save_dsisr`, `save_exception` before it) |
| Which registers `vec_switch` loads | `cswtch.s:1570-1572`: `savevrvalid` AND the trap savearea's `savevrsave` | verified |
| What it loads for the others | v31 = `0x7FFFDEAD` in all four words (`cswtch.s:1549, 2171`). The preamble's "splatted with 0s" is not what the code does | verified |
| Bit order of `vrvalid` | `vr_load` uses `cntlzw`, so the top bit is v0 (`cswtch.s:2204`) | verified by the code |
| When the context is used | only if the top `VMXsave` savearea's `SAVlevel` equals the current level; otherwise all registers are initialised (`cswtch.s:1554-1559`). The current level is the thread's PCB at the time (`cswtch.s:749` for FP), i.e. the trap savearea's `SAVprev` | read |
| VSCR | not part of the vector context. Every exception saves the unit's VSCR into its savearea (`lowmem_vectors.s:2053-2055`) and every exit restores it (`:3273-3275`). So the running thread's VSCR is in the trap savearea, cold or live | verified |

**The cold path** (all must hold, else `NoVec` as today):
- the key is on;
- user mode; illegal; `misc3` 1; not a virtual machine;
- the word is one of the 22;
- `pfAltivec` (VSCR in the savearea);
- `curctx` ≠ 0, ≠ this processor's `VMX_owner`, and its `VMXcpu` = this processor (so it is not live elsewhere);
- the top of `VMXsave` ≠ 0 and its level = the trap savearea's `SAVprev`.

Operands come from `save_vrN` if their bit is set in `save_vrvalid` AND the trap's VRSAVE, else `0x7FFFDEAD` ×4, as `vec_switch` would load them. The result goes to `save_vr[vD]` with vD's bit set in `save_vrvalid`; VSCR goes to the trap savearea; SRR0 + 4. The unit is not touched.

**Not verified, to check on the running kernel before a sitting** (a look with a kernel memory read, as `uptime6.sh` does):
- `save_level` +0x18 and `save_vrvalid` +0x7C on a live `VMXsave` area;
- that the top area's level equals `SAVprev` for a user trap.

**The alternative (the lead's point 4): let Tiger's vector-unavailable path load the context, then retry. Discarded.**
- `vec_switch` is the 0xF20 handler. It is entered from the vector with the exception registers set up and leaves through `exception_exit` itself, so it cannot be called from `trap()`.
- The only way to reach it is a native vector instruction executed by the thread with VEC off. On Xenon, the 22 trap as illegal even with VEC off (G13), so the retry would need a stub that the thread runs first: a `vor` in a page mapped into every process (the commpage), then a trap back to the original address. That needs:
  - a change to Tiger's commpage (the `pmapfast` commpage change of 2026-11 failed for a reason never found);
  - a per-thread slot for the return address that survives signals and thread exit;
  - a second trap form to recognise;
  - program counters inside the commpage seen by debuggers and crash reports.
- It costs three traps per cold word and more code than the saved-context path. The saved-context path needs the four offsets above, the `vrvalid` rule and the empty value, all now read from the source.

**Criteria, host test** (`test/xav_test.c`, written before the code):
- **H1:** for each of the 22 forms × the 4 input sets (88 cases), the cold path gives the same `vD` and VSCR as the live path given the same inputs. 0 unit touches; SRR0 + 4; vD's `vrvalid` bit set; `EmulatedCold` +1 and `EmulatedUser` +1 each; `RefusedNoVec` 0.
- **H2:** an operand whose bit is clear in `vrvalid`, or clear in VRSAVE, reads as `0x7FFFDEAD` ×4 (checked with a form whose result shows its inputs).
- **H3:** `NoVec` as before, with the saved area and the unit untouched, when:
  - the key is off;
  - kernel mode;
  - `curctx` 0, or `curctx` = `VMX_owner`;
  - `VMXcpu` ≠ this processor;
  - no `VMXsave`, or the wrong level;
  - no `pfAltivec`;
  - a word not among the 22.
- **H4:** every 0.0.5d9 test passes unchanged; the interrupts-on refusal still comes first.
- **H5:** mutants each fail: the bit order reversed; the empty value 0; the level check removed; the `vrvalid` write-back removed.
- **Build:**
  - two clean G5 builds give one MD5;
  - `nm -u` is identical to 0.0.5d9's (no new kernel import);
  - 0 `divd`, 0 float in the hook object;
  - with the key off, the archive differs from `XAVE.MKE` only in XenonPlatform.

**Result, host lane (19:10 to 19:18): the code is `8094c77` on `platform/av6-cold`, XenonPlatform 0.0.5d10, pushed.**
- **Host test: XAV TEST PASS, 0 failures, 0 warnings.** H1 to H4 hold.
  - H1 covers **29 forms × 4 input sets**, not 22: `av_emu` knows the 22 and the 7 "in doubt", and the hook takes any word `av_emu` names.
  - The cold conditions are a pure function (`xav_cold_pick`) so the host can test them; the kernel helper only reads the values.
- **H5:** the mutants fail.

  | Mutant | Failures |
  | --- | ---: |
  | bit order | 12 |
  | empty value 0 | 13 |
  | no level check | 1 |
  | no `vrvalid` write-back | 2 |
- **G5:** load 0.00 at 19:18; `~/osx360-build/platform/av6d10/` and `av6d10b/` from `git archive 8094c77`.
  - Both builds exit 0 with 0 warnings. XenonPlatform **`e31f9e960ce370bc5002b71b9f548739`** both times (167,956 bytes).
  - `nm -u`: 501 imports, **identical** to 0.0.5d9's.
  - `xenon_av_hook.o`: 0 `divd`, 0 float, 2 `mfmsr`; it imports only `_av_emu` and `_av_emu_name`.
- **Not done:** the composition on `XRSN.MKE` and Tiger's no-load checks (a look on the Xbox when the desk is free); the two unverified offsets (`save_level`, `save_vrvalid`) on the running kernel. Both come before any sitting.

**Criteria for a later sitting** (`avtold`, key on; the owner's word):
- **C1:** `altivec`'s cold runs CB1 and CB2 give `RefusedNoVec` +0 and results equal to the G5's.
- **C2:** 30 minutes of the owner's normal use (Finder, TextEdit, Preview), the screen saver off: 0 new crash reports; `RefusedNoVec` +0 over the 30 minutes; `Mismatch`, `RefusedIntsOn` 0.
- **C3:** `EmulatedCold` > 0, which shows the path is used.
- **C4:** with the key off, as tonight.

**0.0.5d11, the reason counters, the composition and the offsets (19:20 to 19:32; the lead about 19:25).**
- **The code:** `9084ffc` on `platform/av6-cold`, pushed.
  - With the key on, a cold word that is still refused is counted under one reason of `xav_cold_pick`, published as `XenonAltiVecColdRefused{NoFeature,NoContext,LiveHere,OtherCPU,NoSave,Level}`. Also published: `XenonAltiVecEmulatedCold` and `XenonAltiVecColdEnabled`.
  - **The limit, written where the key is described** (`xenon_av_hook.h`, `XenonPE_Patcher.cpp`): the cold path changes a saved area without taking the context's `VMXsync` lock, so the key is for one processor only (CLAUDE.md section 12).
- **Host test:** XAV TEST PASS, 0 failures, 0 warnings.
  - H3 is extended: each refusal raises its own reason counter and no other.
  - Mutants: the bit order 12 failures; the empty value 0, 13; no level check, 1; no write-back, 2; level counted as "no save", 1.
- **G5:** `~/osx360-build/platform/av6d11/` and `av6d11b/` from `git archive 9084ffc`.
  - Both builds exit 0 with 0 warnings. XenonPlatform **`c5507545125f49ed1ac2c4f3b0af475a`** both times (169,292 bytes).
  - `nm -u`: 501 imports, identical to 0.0.5d9's. The hook object has 0 `divd` and 0 float.
- **Composition** (the lead's names; scratchpad and G5 `~/osx360-build/platform/av6-out/` with `MD5SUMS`; never in the repository, since the archive holds Apple's IOGraphicsFamily):
  - **`XAVC.MKE`**: `XRSN.MKE` (`92025222…`) with only XenonPlatform replaced, 0.0.5d11, keys `XenonAltiVecEmulate` and `XenonAltiVecColdEmulate` on. 472,512 bytes, MD5 **`facf6b0a0e1fa60f25a03e036db69960`**. `repack_kext.py` reports every other kext byte-identical.
  - **`AVCOLD.ELF`**: `AVTOLD.ELF` naming `XAVC.MKE` instead of `XAVE.MKE`; one byte differs (offset 272929). 722,228 bytes, MD5 **`0967ee15edd562a4a60971e1ba2b452a`**.
- **The offsets, read from the kernel's own instructions** (the G5's copy `~/osx360-build/kernel/mach_kernel.tiger`, 4,352,200 bytes, MD5 `def99c6ef0231ea3c2a627dd26201371`; the instruction words stay in the scratchpad):

  | Field | Instruction in `vec_switch` / `vr_load` | Displacement | The hook's value |
  | --- | --- | ---: | ---: |
  | `SAVlevel` | `stw r31,SAVlevel(r3)`; `lwz r0,SAVlevel(r14)` | 0x18, 0x18 | 0x18 |
  | `savevrvalid` | `lwz r10,savevrvalid(r14)` | 0x7C | 0x7C |
  | `savevrsave` | `lwz r22,savevrsave(r25)`, then `and r10,r10,r22` | 0x1BC | 0x1BC |
  | `VMXsave` | `lwz r14,VMXsave(r29)` | 0x10 | 0x10 |
  | `VMXlevel` | `stw r15,VMXlevel(r29)` | 0x14 | 0x14 |
  | `save_vr0` | `vr_load` (called with r3 = r14): `addi r11,r3,0x80` | 0x80 | 0x80 |

  - The empty value: `_QNaNbarbarian` holds `7fffdead` ×4.
  - All six named fields match.
- **Tiger's checks (19:43:11 to 19:43:30, a look, the desk free).** They ran on `gpu`'s 19:13:25 boot, with b22 loaded and nothing loaded by me. The files are only in `~/osx360-platform/av6`.
  - The Xbox's `/mach_kernel` has MD5 `def99c6ef0231ea3c2a627dd26201371` and 4,352,200 bytes: the same file as the copy the offsets were read from.
  - `mkextunpack`: exit 0 on `XRSN.MKE` and on `XAVC.MKE`, 8 kexts each. The 7 others' executables and plists are byte-identical to `XRSN.MKE`'s.
  - XenonPlatform differs only as intended: executable `c5507545…`, version 0.0.5d11, both AltiVec keys `<true/>`.
  - `kextload -n -t -z` reports the kext valid (exit 0). The link at addresses (no load) gives exit 0 and 0 undefined symbols.
- **To the lead (`coordination/notes/lead.md` 19:44):**
  - **C4:** tonight's `avtold` run stands; with the key off the path is 0.0.5d9's (H4).
  - **C2:** the shortest useful time is **10 minutes** at the desktop. Tonight `avtold` gave 365 `NoVec` in about 14 minutes, 37 of them in the first 2.3 minutes, so 10 minutes should bring about 250 cold words. The criteria are unchanged.

## 2026-12-07: step B on `avtold`: STOP at B1 (19:00; the owner's go 18:52 through the lead)

The boot: 18:57:57 by the owner's eject start, a cache boot (64,663), one processor, XenonPlatform 0.0.5d9 with `XAVE.MKE` and `AVTOLD.ELF`, health PASS 18:59 (the lead). My read `av-read.sh a0 B1` at 19:00:18.

- **B1 and B2 pass on their own:**
  - 64,663 free pages, equal to A1's (same kind);
  - 1 processor running; 7 drivers; no `panic.log`;
  - exactly 1 line `hook installed at 0x003639cc`;
  - `hw.vectorunit` 1, `hw.optional.altivec` 1. The commpage word was not read (that was `altivec`'s line).
- **B's stop is hit before any of `altivec`'s runs.** Two system processes crashed during the start, with `EXC_BAD_INSTRUCTION` in CoreGraphics' vector routines:
  - UserNotificationCenter at 18:58:44, `vecCGSBlendXXXX8888` +556;
  - Finder at 18:59:38, `vecCGSColorMaskCopyARGB8888` +692, via `ripl_BltGlyph`.

  Crash-log bytes 1,934,745 → 2,172,709. Finder had no PID at 19:00:18.
- **The counters since boot (2.3 minutes):**

  | Counter | Value |
  | --- | ---: |
  | `EmulatedUser` | 5,382,515 |
  | `RefusedNoVec` | 37 |
  | `ProgramTraps` | 5,382,552 (= 5,382,515 + 37) |
  | `HookTicks` | 629,814,452 |
  | `RefusedCaseB`, `Mismatch`, `RefusedIntsOn`, `RefusedNotMine`, `RefusedNotPassed`, `RefusedVM` | 0 |

  `HookTicks` gives 2.34 µs per emulated word and about 12.6 s of hook time in the first 2.3 minutes. No `Illegal instruction` line in `system.log`; 55 lines of `dmesg` saved on this PC (`av5/dmesg-avtold-B1-stop.txt`).
- **Reading:**
  - Once told, Tiger's CoreGraphics uses the 22 all the time: 5.4 million in the start alone, all emulated correctly as far as a count can say.
  - The cold gap is not rare: 37 threads came back to one of the 22 without the vector unit, were refused, and got `SIGILL`; two of them killed GUI processes.
  - So **B cannot pass with the hook as it is.** The cold case must be emulated on the thread's saved vector context (the sketch in `lead.md`, 17:38) before `avtold` is tried again.
  - The cost of about 9 % of one processor during the start is worth weighing against CoreGraphics' scalar paths.
- B ends. By B's stops: no runs of `altivec`, and the default goes back on the owner's go (the lead).
- **After the stop:** the lead's counts at 19:11:32, just before the shutdown, were `EmulatedUser` 52,129,600, `RefusedNoVec` 365, `Mismatch` 0 and `HookTicks` 6,082,572,689 (about 2.33 µs per word). The shutdown came on the owner's "Yes shut the xbox down" (19:11), and `rfsen` started by eject at 19:13:25.
- **B7 / A7's second half: PASS.** My read `a0 B7-2` at 19:19:31 on `rfsen`:
  - 64,679 free pages; 0 AltiVec lines; no `XenonAltiVec` keys; `hw.vectorunit` 0; 1 processor;
  - no `panic.log`; 0 `Illegal instruction` lines;
  - 15 crash-log files, 2,186,626 bytes (the `avtold` boot's reports).
- **My error:** the read ran two minutes into `gpu`'s quiet claim of 19:17 (its scene run); I had not read the claim. Reported on the desk and in `notes/gpu.md`.

## 2026-12-07: why six processors hung on `rfsen` (analysis, host only; the owner 18:52, the lead 18:54)

The owner, 18:52: "Please analyze why the Xbox hang using 6 CPU's". The facts are in the entry "six processors on `rfsen`, a trial" below. Nothing here was run on the Xbox.

**1. How it died, and what that excludes.**
- In the few seconds after 18:13:57, SSH timed out and then gave "No route to host": nothing answered ARP any more. The picture stood still, and no panic text was seen.
- Nothing reached `system.log` after 18:01 except the copy's lines. The last is 18:13:16; the one due about 18:13:44 is missing, which may be the unwritten last 30 s.
- Device interrupts, Ethernet's included, are taken on processor 0 (the audit). If processor 0 stops taking interrupts, ARP dies within seconds.
- The copy runs from a timer (`IOTimerEventSource`, every 20 ms between bands). If that timer's queue sits on processor 0, the copy stops too. *Probable, not checked in Tiger's source.*
- So one stuck processor 0 explains both signs. All six stuck is not required.
- **Fits:**
  - processor 0, or all, spinning with interrupts off in a loop without a timeout;
  - a deadlock between two processors, each with interrupts off;
  - a panic whose path waited for the other processors before it drew (Tiger's debugger entry signals the others; one with interrupts off never answers). Whether XenonPE's panic screen draws before that wait is `gpu`'s question.
- **Excluded or unlikely:**
  - a panic that ran to the end with its screen drawn (no text);
  - a crash in user space (the kernel would still answer ARP);
  - a fault in Ethernet alone (the picture would not stop);
  - Tiger's own spinlock timeout, if it fired: that is a panic, so this only fits if the panic path itself hung.

**2. What was different from `smp6c`'s two-hour pass (2026-11-25), ranked:**

| Item | `smp6c` | This trial |
| --- | --- | --- |
| Display | "Display off, no user activity" | XenonPE's copy every 20 ms between bands, WindowServer, the screen saver at the end, Activity Monitor open since 17:39 |
| Load and Ethernet | a check every 10 minutes | every minute: six loops and a 32 MiB round trip, 25 of them |
| Sensor poll | none | `rfsen`'s XenonSMC 0.0.5d2, poll on |
| XenonPlatform | the SMP build | 0.0.5 from `gpu`'s `bdee019`: the banded copy, the GPU heap (126 MiB) and the panic screen |
| Firmware | `SMP6C.ELF` | `rfsen`'s (it starts from the eject button) |
| XenonEthernet | not read | 0.0.6d1 |
| XenonFramebufferTest | not read | 0.0.5d3 |

The versions I did not read are in `SMP6C`'s archive on the stick; a look when the desk allows.

**3. The SMP audit (`docs/smp-driver-audit.md`): which findings concern code that ran.**

| Finding | Status | Relevance |
| --- | --- | --- |
| 1, the interrupt barrier | **fixed** on `main` (`sync` before `interruptActive = 0`) | ran; excluded in its known form |
| 2, the SMC lock | **fixed** (the wait runs unlocked) | the poll ran on this code |
| 3, empty `quiesceCPU`/`haltCPU` | open | not run: no processor was stopped |
| 6, no barriers in Ethernet's send path | **open** | ran hard (25 transfers). It would corrupt or stall sending, not stop the picture |
| 7, `getRTC` late reply | **open** | ran only if the poll asks for the clock (not checked); it would panic |
| GPU section | **open** | `refreshFramebuffer()` copies the whole screen with interrupts off (about 550 ms) and uses that as its lock, called from the console path and from the panic path. Whether the console path ran tonight is not known. If it did, it is exactly the 12-05 condition |

**4. The screen saver.**
- The copy converts every pixel on every screen, so its own cost does not depend on what is drawn.
- With six processors a screen took 580 to 591 ms, against 548 with one, and the longest burst grew from 8.2–8.8 ms to 10.4–13.1 ms. That is memory contention and preemption; interrupts stay on.
- What the screen saver adds: a process that redraws the whole screen in software all the time, so more load, memory traffic and WindowServer work. It holds no lock of ours.
- When it started is not in any log. The 1-minute load average was steady at 1.1 to 1.4 from 17:52 to the end, so it was probably running long before 18:14 and not the trigger at that moment.

**5. The ranking of causes** (my judgment; none shown):
1. **The display path under SMP:** the copy, WindowServer and the screen saver, or `refreshFramebuffer()` with interrupts off if the console path ran.
   - For: the only display-off run passed 2 hours; both display-on runs failed (12-05 within a minute, tonight at 28.5 minutes).
   - Against: the timer copy holds no lock and runs with interrupts on.
2. **A panic that could not draw** (needs a first cause; `gpu`'s answer).
3. **Ethernet under heavy traffic** (finding 6). For: ten times `smp6c`'s traffic. Against: the hang came during the six loops (18:13:55 to 18:14:09), not during a transfer, and it froze the picture.
4. **The sensor poll.** For: new since `smp6c`. Against: finding 2's fix is in its code, and it ran all day on one processor without a fault.
5. **Finding 7** (it would panic) and the firmware (it ran all day on one processor): low.

**6. Separating them, cheapest first:**
- (a) **Did the console path run?** A count of `refreshFramebuffer()` calls (code) or the console's output, read on any boot without starting processors.
- (b) **Display on or off:** the same six-processor trial with the GUI logged out or the screen saver off and no user activity, against tonight's. A pass with display quiet ranks 1 up.
- (c) **Ethernet:** the loops without the transfers.
- (d) **The poll:** `rfsh1` (`rfsen` without the poll, already on the stick).

**7. What the next trial must record, so that a hang is not silent:**
- On the Xbox, a 1 s loop that writes and syncs one line per second to the SSD: the time, `hw.availcpu`, and each processor's interrupt and decrementer counts (per_proc +0x800, as `uptime6.sh` read them). The last line shows which processor stopped first and when.
- From the PC: a ping every 0.2 s and a heartbeat every 2 s.
- The owner: a photograph even without text, and whether the mouse pointer still moves (if it does, the copy is alive).
- Serial (FD-2) does not exist yet (PD-4 open); it would carry a panic's text. Worth deciding if the hang repeats.

**8. The smallest next trial** (needs the owner's word; not tonight unless asked). This replaces my 18:48 order: `smp6c`'s "display off" puts the display first.
- `rfsen` as tonight, six processors, the six loops every minute, **no Ethernet transfers**, the screen saver off and no user activity. 60 minutes, with the 1 s record.
- Criteria:
  - 0 hangs;
  - every processor's counters advance every second;
  - a copy line every 28 s;
  - the pointer moves at 30 and 60 minutes.
- If it passes, tonight's extras (the transfers, the screen saver and use) are the suspects: (c), then (b). If it hangs, the record names the processor and the second, and (d) follows.

## 2026-12-07: the AltiVec sitting, results (from 14:39; lead's run sheet)

**A0 on `avoff`: PASS for my parts** (`av-read.sh a0 A0` at 14:39:34, looks only; the lead's eject start at 14:37:36, `XAVF.MKE` `c4dfc085…`).
- **A0b PASS, a cache boot:** 64,663 free pages, the cache band's centre (64,663 ±1; the lead's `BootXCacheHits` 0xc2 agrees).
- **A0a (my part):** 1 processor running of 6 registered; 7 project drivers, XenonPlatform 0.0.5d9; no `panic.log`. SSH, the GUI and health: the lead's record (`avoff-start.txt`, `health-avoff.txt`).
- **A0c:** 0 lines with "AltiVec" in this boot's kernel log (`dmesg`). Registry: `Emulate = No`, `Enabled = 0`, `Installed = 0`, `HookWord = 0`, `ProgramTraps = 0`, every refusal counter 0, `RefusedIntsOn` 0.
- **A0d (my part):** `hw.vectorunit` 0, no `hw.optional.altivec`. AV-1's `SIGILL` is `altivec`'s A0d run, after this read.
- Baseline for later reads: 12 crash logs. (The lead, 14:49: the 13th, `avtest.crash.log`, was written at 14:41:11 inside `altivec`'s A0d run, after this read. The base for `avemu` is 13.)

**A1 and A2 on `avemu`: PASS** (`av-read.sh a0 A1` at 14:49:05; the lead's eject start at 14:47:02, `XAVE.MKE` `91b8ad4e…`).
- **A1:** 64,663 free pages, equal to A0's (same kind, a cache boot); 1 processor running; 7 project drivers, 0.0.5d9; no `panic.log`; 13 crash logs. SSH, the GUI and health: the lead's record (`avemu-start.txt`, `health-avemu.txt`).
- **A2:** exactly 1 line `XenonPE: AltiVec emulation hook installed at 0x003639cc` (`HookAddress` 3,553,740 = 0x3639CC). `Installed = 1`, `Enabled = 1`, `Emulate = Yes`. `HookWord` = `HookFunction` = 402,898,304; the word before was 0 (A0). `hw.vectorunit` 0, no `hw.optional.altivec`. Every counter 0 before the census.
- **G00 to G13 (my choice, 14:49, option b):** `altivec` takes the registry line itself after each load, with `ioreg -w0 -c XenonPE | grep '"XenonAltiVec'`, into its own records. It stops before the next load if any of these fails:
  - `Mismatch`, `RefusedNotPassed`, `RefusedVM`, `RefusedIntsOn` and `EmulatedUser` are 0;
  - `HookWord` = `HookFunction`;
  - `EmulatedKernel` matches its table: the sum is exactly 132 after G12 and 10,132 after G13.

  I judge A3 to A5 once, from those records and one `av-read.sh count G13-end` of my own.

**STOP at G13 (the lead, 15:00; my read `av-read.sh a0 STOP` at 15:00:18, looks only).**

The read: same boot (14:47:02), 64,663 free pages, 1 processor, 7 drivers, no `panic.log`, 13 crash logs (unchanged), 0 new lines in `dmesg`.

| Counter | Value |
| --- | ---: |
| `EmulatedKernel` | 1,382 |
| `RefusedNoVec` | 8,750 |
| `ProgramTraps` | 10,132 (= 1,382 + 8,750) |
| `HookTicks` | 157,420 |
| `Mismatch`, `RefusedNotPassed`, `RefusedVM`, `RefusedIntsOn`, `EmulatedUser`, `RefusedNotMine`, `RefusedNotIllegal`, `RefusedCaseB` | 0 |
| `HookWord` | = `HookFunction` |

What G13 did: 1,250 windows of 8 `vmsumshs`. Only the first word of each window was emulated (1,250, plus G08's 132 = 1,382). The 7 after it reached the hook with VEC off in SRR1 and were refused (8,750 = 1,250 × 7); the census caught them.

**Verdicts:**
- **A3: FAIL at G13.** 8,750 trap lines, where 0 was the criterion. G00 to G12 pass by `altivec`'s records as the lead read them: 0 trap lines, and the 22 equal to the G5.
- **A4: FAIL.** `EmulatedKernel` is 1,382, not 10,132. The four counters that only our path can raise (`Mismatch`, `RefusedNotPassed`, `RefusedVM`, `RefusedIntsOn`) are all 0, so no refusal was wrong. Every refusal is the `NoVec` rule doing what it should.
- **A5: not judged.** The cost group's figure mixes 1 emulated word with 7 traps caught by the census (longest window 30.2 µs). The hook's own time is recorded: 157,420 ticks / 1,382 = 114 ticks = **2.28 µs per emulated word** at 50 MHz (only emulated calls add ticks, `xenon_av_hook.c:408`).

**The cause.**

Known from my code: the hook never writes SRR1 (`xenon_av_hook.c`). It reads it at `:384` and writes only SRR0 (+4, `:350`) and the emulated registers. The `mtmsr` at `:190`/`:196` sets VEC in the handler's own MSR and puts back the entry value; that is not the resumed context's SRR1.

So VEC is turned off after the hook returns and before `rfi`. That is Tiger's exception exit, or something else in the path.

The candidate, from memory, not checked in the source today: on the way out, Tiger's exit keeps MSR[VEC] in SRR1 only if the per_proc's `VMX_owner` is the resumed context at the savearea's level. The census turns VEC on by `mtmsr` without being the owner, so the first trap's exit takes VEC away.

Not known:
- whether that check is the one;
- how G08's single words got VEC back between windows (the census turns it on by hand, by `altivec`'s account).

**Step B** (`avtold`, user mode): not known.
- If the cause is the owner check, a user thread is made the owner by Tiger's VMX-unavailable path once Tiger is told, so VEC would survive the exit and two of the 22 in a row would work.
- If the cause is elsewhere, they fail as G13 did.
- AV-1's `lvx`/`stvx` around each word would hide it either way. A user test with two of the 22 back to back is needed before B counts.

**A6 on `avemu`: PASS for my parts** (`altivec` ran AV-1 at 15:14 on the owner's 15:13 go; my read `av-read.sh a0 A6` at 15:15:46).

The 33,191 user traps (exit 0, all `SIGILL`, output byte-identical to A0d's) raised:

| Counter | Before | After | Change |
| --- | ---: | ---: | ---: |
| `ProgramTraps` | 10,132 | 43,323 | +33,191 |
| `RefusedNotPassed` | 0 | 32,285 | +32,285 |
| `RefusedNoVec` | 8,750 | 9,656 | +906 |
| `EmulatedUser` | 0 | 0 | 0 |
| `EmulatedKernel` | 1,382 | 1,382 | 0 |

- `Mismatch`, `RefusedVM` and `RefusedIntsOn` stay 0, and `HookWord` = `HookFunction`. Same boot, no `panic.log`.
- Crash logs: 13 files. `avtest.crash.log` grew by one entry (1,922 → 3,846 bytes), the same as A0d's on `avoff`, where there is no hook, so the entry is AV-1's own.
- Health and ping are in the lead's record.

**Correction to 12:01:** `RefusedNotPassed` is not ours alone. A user illegal-instruction trap that does not come through `a64PassAlong` has `misc3` ≠ 1 and counts there. It was 0 through G00 to G13 (kernel only), so the A4 stop values were not affected. Why 906 traps went the `NoVec` way and 32,285 the `NotPassed` way is not known.

**A7: PASS.** The second half is my read `av-read.sh a0 B7` at 15:22:46, on the default `rfsen` after the power-off (eject start 15:21:09):
- 0 "AltiVec" lines and no `XenonAltiVec` keys (XenonPlatform 0.0.5);
- 64,679 free pages, `rfsen`'s cache number (±1);
- 1 processor, 7 drivers, no `panic.log`, 13 crash logs.

The first half, the power-off within 60 s with the hook installed, is in the lead's record. Step B did not run, so B1 to B7 have no results; this read stands for A7. The stick is back to the 21-entry menu with `default=rfsen` (the lead).

## 2026-12-07: AltiVec step A, 0.0.5d9 on `XRSN.MKE`: the interrupts-on refusal; the files for the sitting (11:17 to 11:20; lead 11:17)

**These are the files for queue entry 32.** Every file named in the entry below is set aside under another name.

**Code:** `platform/av5-emulate` **`a60c6e1`** (pushed), XenonPlatform **0.0.5d9**. The hook reads its MSR first. A T_PROGRAM trap with MSR[EE] on is counted as the refusal `XAV_R_INTS_ON` (registry `XenonAltiVecRefusedIntsOn`) and returned with failure before the timebase, the savearea or the vector unit is touched. Every other trap still returns at once, untouched and uncounted.
- Host test: **XAV TEST PASS, 0 failures**, with the new case:
  - EE on refuses and counts `program` 1 and `IntsOn` 1, and leaves the unit, VSCR, the savearea and the MSR unchanged;
  - other traps with EE on stay uncounted;
  - the same trap with EE off is emulated.
  - Without the check the test gives 10 failures.
- **G5** (load 0.01 at 11:18; `~/osx360-build/platform/av5d9/` and `av5d9b/` from `git archive a60c6e1`; logs `build-av5d9.log`, `build-av5d9b.log`):
  - exit 0, 0 warnings, 0 errors; XenonPlatform **`60a1607c1172d089cdf2ab10c4ae8e37`** (165,464 bytes) both times;
  - `nm -u` 501, identical to XRF1's;
  - `av_emu.o` byte-identical to 0.0.5d8's (`1dad088f…`): 0 vector, float or `divd` instructions, no imports;
  - `xenon_av_hook.o`: 72 vector words (the stubs), 0 float, 0 `divd`, 2 `mfmsr` (the new entry read and the VEC switch), imports only `_av_emu` and `_av_emu_name`.

**Files for the sitting** (on `XRSN.MKE` `92025222…`, 407,040 bytes, the default `rfsen`'s archive; G5 `~/osx360-build/platform/av5-out/` with `MD5SUMS`; the archives also on the Xbox's disk in `~/osx360-platform/av5d9/`):

| File | Bytes | MD5 | What |
| --- | ---: | --- | --- |
| `XAVF.MKE` | 471,104 | `c4dfc08572a364a25596ca2a49140323` | `XRSN.MKE`, only XenonPlatform replaced: 0.0.5d9, key false |
| `XAVE.MKE` | 471,104 | `91b8ad4ea7d7414a137644d9d5761e0a` | the same with the key true |
| `AVOFF.ELF` | 722,228 | `03592cd90df408a6eb95b7903034be18` | `RFSH1.ELF` with `XRF1` → `XAVF` (3 bytes); the same bytes from `RFSEN.ELF` with `XRSN` → `XAVF` |
| `AVEMU.ELF` | 722,228 | `18a288a40998a2a0d7b91398926f7c29` | `RFSH1.ELF` with `XRF1` → `XAVE` (3 bytes). `firmware`'s `AVTOLD.ELF` `c5523993…` differs from it in exactly 2 bytes (0x2E60C, 0x2E613: the features and capabilities) |

- **On the PC** (`read_archive`): in both archives the 7 other kexts have `XRSN.MKE`'s plist and executable. XenonPlatform is `60a1607c…` with plists `5a4c77e6…` (XAVF) and `3e642106…` (XAVE), which differ in line 66 only. Against XRSN's XenonPlatform plist: the 2 version strings (0.0.5 → 0.0.5d9) and the 2 lines of the key.
- **Tiger** (11:19:56 to 11:20:10, a look on the `rfsen` boot of 11:12:07; desk free, notes before and after):
  - `mkextunpack` exit 0 and 8 kexts each; the 7 others are byte-identical to `XRSN.MKE`'s;
  - `kextload -n -t -z` "appears to be valid" for `xavf` and `xave`;
  - `kextload -n -z -s` at `0x1e4bd000`: exit 0, 0 undefined for `xavf`, `xave` and `xrsn`;
  - `kextstat` afterwards: the same 7 drivers; nothing loaded.
- **A0b, both kinds of boot (written 11:55, before any run; the lead 11:55):**
- **Cache boot: 64,663 ±1.**
- **One by one: 61,801 ±2.**
  - The base is `rfsen`'s 61,817 (11:12:07), minus the same 16 pages: the stick's archive is loaded the same way in either kind.
  - The gap between the kinds was 2,861 under `gdvfix` (64,697 / 61,836) and 2,862 under `rfsen` (64,679 / 61,817). So the one-by-one number follows the archive like the cache number, within 1. That makes ±2: one page for the rounding, one for the gap's spread.
- **What I conclude:**
  - Inside either band, A0b passes, and the number says which kind the boot was. `avemu` (A1) is then compared with `avoff` only if it is of the same kind (±1); otherwise with its own band.
  - Outside both bands, A0b fails and the run sheet's stop holds: no `avemu` start.
  - A number near a band but outside it, by 3 to 20 pages, is a fail too. It would mean memory that the archive's size does not explain.

**A0b, how the number is got:**
  - `rfsen`'s cache boot reads 64,679 free pages (`vm_page_bootstrap`, start 08:03).
  - `XAVF.MKE` is 64,064 bytes larger than `XRSN.MKE`: 15.6 pages, rounded up to 16, as `rfsen`'s 20,000 bytes gave exactly −5 against `rfsh1`.
  - So **64,663 ±1 on a cache boot**. A one-by-one boot gives about 2,860 fewer (`rfsen` 61,817 at 11:12).
  - Check from the other side: `rfsh1`'s 64,684 minus 84,064 bytes over `XRF1.MKE` (21 pages) = 64,663.
  - `avemu`'s archive has the same size, so A1 expects the same number ±1.

**Set aside under other local names, never on the stick, not for staging:**

| Set | Where | Files and MD5 |
| --- | --- | --- |
| 0.0.5d8 on `XRF1.MKE` (11:02) | G5 `~/osx360-build/platform/av5-out-d8-xrf1/`; Xbox `~/osx360-platform/av5-d8-xrf1/`; PC scratch `av5/out-d8-xrf1/` | `XAVF-d8-xrf1.MKE` `755e7899fed7a10d556e41e2974dca91`, `XAVE-d8-xrf1.MKE` `ecf2868014bbb99e5cb0e220dfae2998` |
| 0.0.5d8 on `XRSN.MKE` (11:13) | G5 `~/osx360-build/platform/av5-out-d8-xrsn/`; Xbox `~/osx360-platform/av5-d8-xrsn/`; PC scratch `av5/out-d8-xrsn/` | `XAVF-d8-xrsn.MKE` `94b583f125b3396e0db1dd1037e0d106`, `XAVE-d8-xrsn.MKE` `fe6a6e4d93485f3440b2169eec276a95` |

The G5 and PC folders also hold `AVOFF-d8-*.ELF` and `AVEMU-d8-*.ELF`. Their bytes equal the final `AVOFF.ELF` and `AVEMU.ELF`, since an ELF holds only the archive's name.

## 2026-12-07: AltiVec step A built, composed and checked on Tiger; the commpage read (11:00 to 11:11; lead 11:00)

*(11:20: superseded by 0.0.5d9 on `XRSN.MKE`, entry above. The sums below are of files now set aside under other names.)*

Branch `platform/av5-emulate` **`729faaa`** (pushed): `c001f65` plus the `XenonAltiVec*` properties published once at install, so `altivec`'s chaining census finds `XenonAltiVecHookFunction` without a registry read first (its note of 10:55, point 1). `serializeProperties` still refreshes them.

**Recomposed on `XRSN.MKE` (the lead at 11:06; done 11:12 to 11:13): these are the files for the sitting.** The stick's default has been `rfsen` since 11:03 (the owner at 11:02), so by the mkext rule the active archive is `XRSN.MKE` (`92025222…`, 407,040 bytes). Its XenonPlatform is XRF1's (`b8b590fa…`, plist `61534ef0…`, both the same as in `XRF1.MKE`), so the build and the plists are unchanged.

| File | Bytes | MD5 | What |
| --- | ---: | --- | --- |
| `XAVF.MKE` | 471,008 | `94b583f125b3396e0db1dd1037e0d106` | `XRSN.MKE`, only XenonPlatform replaced: 0.0.5d8, key false |
| `XAVE.MKE` | 471,008 | `fe6a6e4d93485f3440b2169eec276a95` | the same with the key true |
| `AVOFF.ELF` | 722,228 | `03592cd90df408a6eb95b7903034be18` | unchanged: the ELF holds only the archive's name. `RFSEN.ELF` with `XRSN` → `XAVF` gives the same bytes |
| `AVEMU.ELF` | 722,228 | `18a288a40998a2a0d7b91398926f7c29` | unchanged |

- **Compared on the PC** (`read_archive`): in `XAVF` and `XAVE` the 7 other kexts have `XRSN.MKE`'s plist and executable, `rfsen`'s XenonSMC 0.0.5d2 (`ee7fc9cc…`) included. XenonPlatform is `deb602fb…` with plists `572f44e8…` and `cb95f4ed…`, which differ in line 66 only. Against XRSN's XenonPlatform plist: the 2 version strings and the 2 lines of the key.
- **Where:** G5 `~/osx360-build/platform/av5-out/` with `MD5SUMS`. **The `XRF1.MKE` pair below is set aside**, in G5 `~/osx360-build/platform/av5-out-xrf1/`, not for staging.
- **A0b:** +63,968 bytes over `XRSN.MKE` (16 pages), so **64,663 ±1** free pages (`rfsen`'s 64,679 − 16).
- **Tiger's checks, pass** (11:15:26 to 11:15:44, a look on the `rfsen` boot of 11:12:07 after the lead's release at 11:15; desk notes before and after). The files are on the Xbox's disk in `~/osx360-platform/av5r/`.
  - `mkextunpack -d`: exit 0 and 8 kexts for each of `XRSN.MKE`, `XAVF.MKE` and `XAVE.MKE`. In both new archives the 7 other kexts have XRSN's executable and plist; XenonPlatform is `deb602fb…` with plists `572f44e8…` and `cb95f4ed…`.
  - `kextload -n -t -z`: "appears to be valid" for `xavf` and `xave`.
  - `kextload -n -z -s` at `0x1e4bd000`: exit 0, 0 undefined for `xavf`, `xave` and `xrsn`.
  - `kextstat` afterwards: the 7 drivers of the boot (XenonPlatform 0.0.5, XenonSMC 0.0.5d2); nothing loaded or unloaded.

The sections below up to "The commpage" are the first composition on `XRF1.MKE` (11:00 to 11:04), kept as the record.

**Build** (G5, the load checked first; `~/osx360-build/platform/av5/` and `av5b/`, each from `git archive 729faaa`, the command of "Build notes", logs `build-av5.log` and `build-av5b.log`):
- Both: exit 0, 0 warnings, 0 errors. XenonPlatform **`deb602fb9e62db346e6770a837dfdc7c`** both times (165,280 bytes; XRF1's `b8b590fa…` has 146,872).
- `nm -u`: 501 imports, the same list as XRF1's XenonPlatform.
- `otool -tv`: `av_emu.o` has 0 vector, 0 float and 0 `divd` instructions and no imports. `xenon_av_hook.o` has 72 vector words, exactly the stub words (32 + 32 + 4 + 4), 0 float, 0 `divd`, and imports only `_av_emu` and `_av_emu_name`.

**Composition** (section 9's rule: `repack_kext.py` on `XRF1.MKE` `a19b45b8…`, `xbox360-profile-elf.py` on `RFSH1.ELF` `45f8849d…`):

| File | Bytes | MD5 | What |
| --- | ---: | --- | --- |
| `XAVF.MKE` | 451,008 | `755e7899fed7a10d556e41e2974dca91` | `XRF1.MKE`, only XenonPlatform replaced: 0.0.5d8, key false |
| `XAVE.MKE` | 451,008 | `ecf2868014bbb99e5cb0e220dfae2998` | the same with the key true |
| `AVOFF.ELF` | 722,228 | `03592cd90df408a6eb95b7903034be18` | `RFSH1.ELF` with `XRF1` → `XAVF` (3 bytes) |
| `AVEMU.ELF` | 722,228 | `18a288a40998a2a0d7b91398926f7c29` | `RFSH1.ELF` with `XRF1` → `XAVE` (3 bytes) |

- The plists are XRF1's XenonPlatform plist with the two version strings 0.0.5 → 0.0.5d8 and the line `XenonAltiVecEmulate` added. `XAVF` and `XAVE` differ in that one line (plist MD5 `572f44e8…` and `cb95f4ed…`); the compressed archives differ in 258 bytes.
- **Where:** G5 `~/osx360-build/platform/av5-out/` with `MD5SUMS` (checked after the copy). The three archives are also on the Xbox's disk in `~/osx360-platform/av5/`. None is on the stick.

**Tiger's checks** (11:02:29 to 11:02:59, a look; desk notes at 11:02 and 11:04. The desk was free when I started; the lead claimed it at 11:02 with `quiet=no` for the stick's new default. The boot of 09:41 with b21 loaded by hand was left alone):
- `mkextunpack -d`: exit 0 and 8 kexts for each of `XRF1.MKE`, `XAVF.MKE` and `XAVE.MKE`. In both new archives the 7 other kexts have XRF1's executable and plist; XenonPlatform's executable is `deb602fb…` as built.
- `kextload -n -t -z`: exit 0, "appears to be valid", for `xavf` and `xave`.
- `kextload -n -z -s` at `0x1e4bd000`: exit 0, 0 undefined symbols for `xavf`, `xave` and, as the control, `xrf1`.
- `kextstat` afterwards: the same 8 drivers, XenonPlatform 0.0.5. Nothing loaded or unloaded.

**A0b's number:** `XAVF.MKE` is 63,968 bytes larger than `XRF1.MKE`, 16 pages, so **64,668 ±1** free pages (criteria below).

**The commpage under `kHasAltivec` (the lead's item 4; xnu-792.24.17 `osfmk/ppc/commpage/`, read 11:05 to 11:09).** Tiger's capabilities on the Xenon today are `k64Bit|kCache128`. `commpage_stuff_routine` (`commpage.c:546-549`) takes the one routine per address whose `musthave` bits are all set and whose `canthave` bits are all clear. Of the 53 descriptors, 8 name `kHasAltivec`. Step B changes two addresses:
- `_COMM_PAGE_BCOPY`: `bcopy_64` (`k64Bit`, cannot have AltiVec) → **`bcopy_970`** (`k64Bit+kHasAltivec`).
- `_COMM_PAGE_MEMSET_PATTERN`: `memset_64` → **`memset_g5`** (`kCache128+k64Bit+kHasAltivec`).
- `_COMM_PAGE_BIGCOPY`: `bigcopy_970` sits in the commpage on every processor (masks 0 and 0), but only `bcopy_970` jumps to it, for copies of 128 KB and more (`kVeryLong`, `bcopy_970.s:94, 604-617`). Dead code today; live with B.
- `_COMM_PAGE_BZERO`: `bzero_128` (`kCache128+k64Bit`) stays, as today.

**None of the 22.** The three routines use `lvx`, `lvxl`, `stvx`, `stvxl`, `lvsl`, `vperm` and `vor`. The census gives every one of them "works" (rows 4, 12, 5, 16, 10, 111, 63), so the emulator is never entered from the commpage.

**`dcbz`: nothing for our patcher.**
- `bcopy_970` has none. `memset_g5` has 2 `dcbzl` and `bigcopy_970` has 4 `dcbz128`. These are one instruction: assembled on the G5, both are `0x7C2027EC` (L = 1, the 128-byte zero).
- It is the form `bzero_128` already runs on the Xenon today (`bzero_128.s:131`), so the Xenon executes it natively as a 128-byte zero. That matches its 128-byte line and these routines' assumption.
- If a commpage `dcbz` takes an alignment exception (uncached memory), `Emulate64` clears the caller's cr7 and the routine stops using `dcbz` (`Emulate64.s:531-541`, `memset_g5.s:95-104`, `bigcopy_970.s:134`). That is unchanged by us.
- Side fact: our `pmap_enter` patcher's mask (`0xFF0007FF` = `0x7C0007EC`) also matches the L = 1 form in user pages. `Emulate64` honours bit 10 (`a64DcbzDcbz128`, `Emulate64.s:520-530`: 16 × 8 bytes), so a patched `dcbzl` is still a 128-byte zero. Correct, only slower.

**One thing B needs first: VRSAVE (SPR 256).** It is not among the census's 175 words.
- `bcopy_970` (every copy with at least one 128-byte chunk, `bcopy_970.s:271-294`), `memset_g5` and `bigcopy_970` read and write VRSAVE **in user mode** (`mfspr`/`mtspr`, e.g. `bcopy_970.s:299-322`). If the Xenon refuses a user `mfspr` of SPR 256, every process that copies memory under B gets `SIGILL`: the word is primary opcode 31, so our hook refuses it as "not mine".
- With `pfAltivec` the kernel also reads VRSAVE at every exception entry (`lowmem_vectors.s:2052`, under `featAltivec`).
- Today the 64-bit exception exit already writes it unconditionally (`noavec2s: mtspr vrsave,r27`, `lowmem_vectors.s:3465`). That proves only that a supervisor `mtspr` does not trap; an unimplemented SPR may be a no-op there.
- So before `avtold`: a user-mode probe that writes, reads back and restores SPR 256 (`mfspr r3,256` = `0x7C6042A6`, `mtspr 256,r3` = `0x7C6043A6`; assembled on the G5). It runs today without any kernel change, and VRSAVE does not need MSR[VEC]. It is `altivec`'s to run (AV-1's program or a census row): noted to the lead.
- `firmware`'s point of 11:07: the six instructions `start.s` runs on every processor before any driver (`vspltish`, `vspltisw`, `vxor`, `lvx`, `mtvscr`, `vor`) are all "works" in the census (rows 117, 118, 6, 4, 1, 63).

**The default changed at 11:03** (the owner at 11:02, "make rfsen default"; `kboot.conf` `7cc608c9…`). `avoff` and `avemu` are composed on `XRF1.MKE` as ordered, so A0 still compares with `rfsh1`'s numbers. A7's "next start of the default" is now `rfsen` (64,679 free pages, measured 08:03). If the lead wants step A on `rfsen`'s archive instead (`XRSN.MKE` plus XenonPlatform 0.0.5d8), that needs new names and about 10 minutes; its pages would be 64,663 ±1. **11:13: the lead asked for it at 11:06 with the same names; done, see "Recomposed on `XRSN.MKE`" at the top of this entry.**

Saved web sources: `/tmp/claude-1000/s/751118246243/scratchpad/web-xnu-792-commpage/` (with `MD5SUMS`), from `https://raw.githubusercontent.com/apple-oss-distributions/xnu/xnu-792.24.17/osfmk/ppc/commpage/` (19 files: `bcopy_*.s`, `bigcopy_970.s`, `bzero_*.s`, `memset_*.s`, `cacheflush.s`, `commpage_asm.s`, `commpage.h`, `atomic.s`, `spinlocks.s`, `pthread.s`, `gettimeofday.s`, `mach_absolute_time.s`) and `…/osfmk/ppc/asm.h`. Read as text only.

## 2026-12-07: AltiVec step A, the code (10:27 to 10:34; lead 10:25); built on the host only

Branch `platform/av5-emulate`, commit `c001f65` (pushed), XenonPlatform **0.0.5d8**.

- **Base: `bdee019`, not `main`.** `XRF1.MKE`'s XenonPlatform (`b8b590fa`) was built from the `gpu` thread's `bdee019`, so step A starts there. `main` lacks the screen copy in bands and the GPU plan's XenonPlatform files (`de8093b` is not in `main`). A build from `main` would bring the old whole-screen copy back, and A0e's ping would fail. `XenonPE_Patcher.cpp` is the same in both. This is the same base as CP-6's `platform/cp6-rfsh1`.
- **The copy:** `src/PE/AltiVec/av_emu.c` and `av_emu.h`, SHA-1 `2f45d872…` and `e1fffc87…`, equal to `4714e00`'s. The Makefile checks their MD5s before compiling and builds them with `-O2`.
- **The hook:** `src/PE/AltiVec/xenon_av_hook.c` and `.h`.
  - Conditions as in the plan, plus one: a kernel trap needs IR and DR on.
  - Per-processor counters; the stubs are written as `.long` words.
  - It reads the trapping thread through SPRG1 and the features through SPRG2, so it has no import.
- **The install:** `installAltiVecEmulation` in `XenonPE_Patcher.cpp`, called from `initPatcher`.
  - It resolves `_perfTrapHook` and `_trap` at run time, and checks that `trap()` loads the hook from that address and that the hook word is 0.
  - It writes the hook only with the key on, and logs `XenonPE: AltiVec emulation hook installed at 0x…`.
  - **The registry uses flat keys, not a dictionary:** `XenonAltiVecEnabled`, `Installed`, `HookAddress`, `HookWord`, `HookFunction`, `ProgramTraps`, `EmulatedKernel`, `EmulatedUser`, `RefusedNotIllegal`, `RefusedNotPassed`, `RefusedVM`, `RefusedNoVec`, `RefusedCaseB`, `RefusedNotMine`, `Mismatch`, `HookTicks`. The criteria's "`XenonAltiVec` → X" means `XenonAltiVecX`. Plain numbers only: no new object types, so no new import.
- **Plist:** `XenonAltiVecEmulate` `<false/>` in the XenonPE personality.
- **Host test** (`test/xav_test.c`, the hook's file compiled with `XAV_HOST_TEST` against a simulated unit): **XAV TEST PASS, 0 failures.** It checks:
  - every refusal alone: 13 cases;
  - 5 words × user and kernel × `featAltivec` off and on through the whole hook. vD equals `av_emu`'s result; no other register changes; only SRR0 (+4) and, with `featAltivec` on, `save_vscr` change in the savearea; VSCR goes to the unit while the feature is off; the MSR is restored; the unit is touched only with VEC on;
  - all other trap numbers are refused without a change.

Not done yet: the G5 build, Tiger's link check, the import comparison and the composition.

## 2026-12-07: AltiVec in the kernel, a plan (AV-2 and AV-5; the lead 10:02, its note of 09:51; no build)

Written from 10:02 to 10:09, host lane only. Nothing is built, nothing ran on the Xbox.

**Marks:**
- **read (me):** read by me today, with file and line.
- **read (altivec):** from `altivec/emu/KERNEL-DESIGN.md` (`altivec/av5-host` `4714e00`). I did not check it again unless I say so.
- **measured:** the census on the Xbox, 2026-12-07 09:15 to 09:25 (`altivec/census`, `altivec/LOG.md`, "The census on the Xbox").
- **not known:** none of the above. Each such point says what would settle it.

**Sources read today:**
- Tiger's kernel xnu-792.24.17, public source on GitHub, on the owner's terms. Saved in a folder of their own in my scratch space, never run; their addresses are in the note to the lead. The files: `bsd/kern/kern_mib.c`, `bsd/kern/bsd_init.c`, `bsd/dev/ppc/kern_machdep.c`, `osfmk/kern/startup.c`, `osfmk/ppc/start.s`, `osfmk/ppc/cpu.c`, `osfmk/ppc/commpage/commpage.c`. I also read `osfmk/ppc/Emulate64.s` in the `altivec` thread's saved copy.
- Ours: `openbios` `61f72d3` `arch/ppc/xbox360/macosx/xnu.c`; `main`'s `XenonPlatform/src/PE/XenonPE_Patcher.cpp`; commit `3be406d`.

### 1. Telling Tiger (AV-2)

| What says "AltiVec" | Set where and when | Today on the Xbox | Can it change after the kernel has started? |
| --- | --- | --- | --- |
| **The processor table entry** (features `ptFeatures`, default capabilities `ptCPUCap`, reported processor) | `start.s` `processor_types`, matched by PVR on every processor's start (`start.s:141-171`) | **Our firmware rewrites the 970 entry into a Xenon entry** (`xnu.c:211-287`, `patch_cpu_check`): PVR 0x0071, features `pfFloat pfSMPcap pf128Byte pf64Bit pfL2 pfSCOMFixUp` (no `pfAltivec`), capabilities `k64Bit kCache128` (no `kHasAltivec`), subtype 970 | Only before the kernel starts: this is the source of everything below |
| **`pfAvailable` and SPRG2** (`featAltivec`, which exception entry and `chkfac` test) | First processor: `start.s:191`, `:248-258` (`mtsprg 2`). Others: copy `BootProcInfo.pf` when their per_proc is allocated (`cpu.c:227`), then `start.s` `notFirst` | `pfAltivec` off | Possible in a running kernel, but not cleanly (way K below) |
| **The vector registers at start** | `start.s:366` ff.: with `pfAltivec`, the boot loads every VR with `QNaNbarbarian` (`lvx`), sets VRSAVE 0 and VSCR | Skipped | — |
| **`_cpu_capabilities`** (the kernel's variable, for kexts) | `start.s:186-189` from `ptCPUCap`. `commpage_init_cpu_capabilities` only **clears** `kHasAltivec` when `pfAltivec` is off (`commpage.c:284-290`); it never sets it | `k64Bit kCache128` and the counts | Only before `commpage_populate` |
| **The commpage** (the capabilities word for programs, and the choice of `bcopy`/`memset`/`bigcopy`) | `commpage_populate`, `startup.c:217`, after `PE_init_iokit` (`:208`). Routines are picked by `musthave` (`commpage.c:546`). The list includes `bcopy_g4`, `bcopy_970`, `memset_g4`, `memset_g5`, `bigcopy_970` (`:124-186`); which of them need `kHasAltivec` was not read (their `.s` files) | `bcopy_64`, `memset_64`, `bzero_128` expected (not read) | **No:** written once, mapped into every process |
| **`hw.optional.altivec`** | Registered once in `sysctl_mib_init` if `_cpu_capabilities & kHasAltivec` (`kern_mib.c:387-393`), from `bsd_init` (`bsd_init.c:481`), after the commpage (`startup.c:224`) | Absent (census `pre`, P2) | **No** |
| **`hw.vectorunit`** | `ml_cpu_get_info` at each read (`kern_mib.c:168`, `:268`) | 0 (census `pre`) | Follows `pfAvailable` |
| **The loader** (`grade_binary`) | By cpu subtype only, not by features (`kern_machdep.c:53` ff.; subtype 970 from the table) | XenonPlatform's `wrapGradeBinary` (`3be406d`, `main` `XenonPE_Patcher.cpp:669-689`) gives 970, 7450 and 7400 slices grade 0, so fat programs run their 750/ALL slice | Not part of AV-2 (step C) |

**What must change:** only the Xenon entry of the processor table. `pfAltivec` goes into its features and `kHasAltivec` into its capabilities. Everything else follows at boot from these two bits: SPRG2 on every processor, the boot's VR initialisation, `_cpu_capabilities`, the commpage, both sysctls. No other capability bit: data streams, graphics ops and `fsqrt` are not what the census proved.

**Two ways to make that change:**
- **F, firmware (proposed):** two constants in `patch_cpu_check`'s `repl_tiger` (the `firmware` thread's file). Everything is consistent from the first instruction on every processor. The test gets a firmware ELF of its own, as every profile has, so the default ELF and the default boot stay as they are. It **cannot be switched by a key in the mkext**: the firmware patches the kernel before Tiger reads the mkext.
- **K, XenonPlatform at start (fallback):** set `pfAltivec` in `BootProcInfo`, SPRG2 on processor 0, and `kHasAltivec` in `_cpu_capabilities`; load the VRs. That is keyable, but four problems:
  1. It must happen before `commpage_populate`. The base driver's comment says that is so (`XenonPE_Patcher.cpp:311`), and it can be checked at run time: `_commPagePtr32` is still 0. Not read in `PE_init_iokit`.
  2. Threads that entered an exception with `featAltivec` off and leave with it on restore a `save_vscr`/`save_vrsave` that entry never wrote (`lowmem_vectors.s:2045-2064`, `:3262-3275`, `:3444-3465`, read (altivec)).
  3. Processors whose per_proc was allocated before the change keep the old features (`cpu.c:227`). XenonCPU registers them at its start, so the order would matter.
  4. It patches a running kernel's view of itself.

  I propose F. K only if the lead or the owner wants the mkext key to switch AV-2 too.

### 2. Catching the 22 (AV-5)

**The path.**
- The program exception goes through `Emulate` and `Emulate64` to `a64AlignAssistJoin`.
- That code fetches the word itself, with the MSR[DR] of the fault and the segments in place at the fault, and stores it in `save_misc2` (read (me), `Emulate64.s:226-246`). So for a trap in the kernel it reads the kernel's own word: expected, checked in step A (A4).
- Not emulated there, the exception goes on through `a64PassAlong` (`save_misc3` = 1, `save_srr0` unchanged), `thandler` and `trap()`.
- `trap()` calls `perfTrapHook` first, with interrupts off (read (altivec)).
- **Measured:** the 22 arrive with trap number 0x1C (`T_PROGRAM`) and SRR1 0x02081030. That SRR1 is VEC 0x02000000, illegal instruction 0x00080000, ME, IR and DR; it was supervisor mode. The census's own hook saw them at this point, so **the hook point works on the Xenon**.
- **What is on that path today in XenonPlatform:**
  - The trap counter on `Emulate64` + 0x5C (`XenonPE_Patcher.cpp:345-381`, key `XenonPmapStats`, off by default) counts every illegal word before the hook. It does not conflict.
  - User `dcbz` words are rewritten to primary opcode 0 (`:620-634`) and emulated inside `Emulate64`, so they never reach the hook. All 22 have primary opcode 4, so the two paths never meet.

**The hook** (`XenonPE_AltiVec.cpp`, new, mine). It acts only when every one of these holds, and returns `KERN_FAILURE` otherwise, so Tiger goes on as today:
- trap number `T_PROGRAM`;
- SRR1 says illegal instruction (0x00080000);
- `save_misc3` is 1;
- `runningVM` is clear in `spcFlags`;
- **SRR1 has VEC (0x02000000)**: the unit was on, so the registers are live;
- in user mode (PR = 1): this processor's `VMX_owner` is the thread's `curctx` and `VMXcpu` is this processor (case A);
- the word has primary opcode 4 and `av_emu_name(word)` is not 0.

Then it emulates by the design's way 2:
- It turns MSR[VEC] on.
- It stores vA, vB and vC with `stvx` stubs into a 16-byte aligned buffer on the stack: a table of 32 `stvx` and 32 `lvx` stubs, written as `.long` words in a `.s` file, so nothing is compiled with `-maltivec`.
- It runs `av_emu`, loads vD with the `lvx` stub, turns MSR[VEC] off, and adds 4 to `save_srr0`.

**VSCR differs between the steps** (a point the design does not cover, because it assumed AV-2 done):
- With `featAltivec` **on** (step B), exception entry saved VSCR in `save_vscr[3]` and gave the kernel NJ=1. So the hook reads and writes `save_vscr[3]` (read (altivec)).
- With it **off** (step A), nothing saved it, and the unit still holds the trapping code's VSCR. So the hook uses `mfvscr` and `mtvscr` on the unit.
- The hook picks the way from SPRG2's `featAltivec`.

**What it refuses, and what happens then:**
- A user thread that is not the owner (case B): refused and counted; it gets `SIGILL` as today. Way 1 (through the savearea) comes later, if the counter shows that case B happens.
- A word that is not one of the 22: `av_emu` says `NOT_MINE`, the hook refuses, and Tiger acts as today. In user mode that is `EXC_BAD_INSTRUCTION` (`trap.c:509-523`, read (altivec)); in the kernel it is a kernel trap, as today.

**Ownership of the hook word:** installed only if `perfTrapHook` is 0 (CHUD uses it too), and removed only if it is still ours. Counters per kind are kept atomic. `av_emu` has no writable data and a stack frame of at most 192 bytes (read (altivec)), so the hook is safe on several processors.

### 3. Steps that can be tested apart (each off by default)

- **Step A: the emulator, Tiger not told.** Key `XenonAltiVecEmulate` in XenonPlatform's personality, false by default. The firmware is unchanged, so user threads can never have VEC on, and the hook can only act on kernel code that turns VEC on itself, as the census does.
  - **The program that shows it:** the census itself (the `altivec` thread's bundles) run again with the hook on. The 22 then give results instead of traps, to be compared with the G5 twin.
  - AV-7's cost is measured the same way: a loop of one form, against a loop of a form that does not trap.
  - Blast radius: none for programs.
- **Step B: Tiger told.** Way F's firmware ELF plus step A's mkext with the key on. AV-1's user program runs against the G5's reference. The hook's refusal counter answers the design's open item 7 (case B).
- **Step C, later and apart: G4 and G5 slices.** `wrapGradeBinary` would let 7400, 7450 and 970 slices run. That changes the code of every fat program, so it gets its own start and criteria after B.
- **Why not B first:** told without the emulator, any program that checks `hw.optional.altivec` and then uses `vmsum*` or `vmul*` would die with `SIGILL`. B therefore always runs with the hook on.

### 4. The rules of section 12

- **No new kernel import.** `perfTrapHook` and `PerProcTable` are resolved at run time with XenonPE's own `resolveKernelSymbol`, as `_Emulate64`, `_PPCcalls` and `_commPagePtr32` already are (`XenonPE_Patcher.cpp:792`, `:812-813`).
  - `av_emu.o` imports nothing (read (altivec): built with `-mkernel`, no import).
  - The atomic counters use only what XenonPlatform already imports. The build step checks `nm -u` of the new XenonPlatform against the symbols the booting mkext's kexts import, and stops on a new one.
- **No 64-bit division:** none in `av_emu` (read (altivec)), none in the hook. Times are kept as timebase differences and divided on the PC.
- **The default boot is unchanged:** the key is false by default; the mkext and the firmware ELF go only into test profiles; the stick follows the boot safety protocol.
- **One processor:** never more under `rfsh1`, `gdvfix` or `gpudev`. Whether each hardware thread has its own vector registers is not known; a later run on `smp6c` settles it.

### 5. Pass criteria for the sittings (draft; final numbers written into each profile's entry before its run)

**Step A**, one eject start of profile `avemu`: `XRF1.MKE` with only XenonPlatform replaced and the key on. An mkext key needs a start, because XenonPlatform cannot be reloaded.
- **A1 boot:** as block P's 1: SSH within 5 minutes, the desktop, 7 drivers, one processor, no `panic.log`, free pages recorded.
- **A2:** exactly 1 line "AltiVec emulation hook installed" with the hook word 0 before; `hw.vectorunit` 0 and no `hw.optional.altivec` (Tiger not told).
- **A3:** the census again: 175 forms, **0 trap lines**, 172 equal to the G5 twin on all 4 input sets (the 22 bit for bit, VSCR[SAT] included), and exactly the 3 allowed differences of 09:15 with the same values.
- **A4:** the hook's counters: emulated = the number of the 22's executions the census makes (`altivec` gives it before the run); refused 0; for kernel traps, `save_misc2` against the word at SRR0: 0 mismatches.
- **A5, cost:** one emulated instruction (a loop of N, minus a non-trapping form's loop), in µs, recorded. A fail only above 1 ms, which would mean a wrong path. The guess is a few µs (the design's "few µs"; nothing measured).
- **A6 regressions:** `xbox-health.sh` 0 failures; ping 600 of 600, longest ≤ 40 ms; AV-1's user program gets `SIGILL` at its first vector word, as today (user mode unaffected).
- **A7:** the power-off at the end.

**Step B**, profile `avtold`: the firmware with the entry told plus `avemu`'s mkext.
- **B1:** as A1.
- **B2:** `hw.optional.altivec` 1, `hw.vectorunit` 1, and `kHasAltivec` in the commpage's capabilities word.
- **B3:** AV-1's program in user mode (175 forms, 33,119 result lines) against the G5's reference: exactly the 3 allowed differences (`vsl`, `vsr`, `vlogefp`, sets 1 to 3), every other line byte-identical, 0 `SIGILL`.
- **B4:** counters: emulated ≥ the 22's executions in B3; refused for case B recorded (item 7); not-mine 0.
- **B5:** cost in user mode recorded.
- **B6:** health, ping and **0 new crash logs** over the sitting. The commpage now gives every process other `bcopy`/`memset` routines, so the whole desktop is the regression test. That includes the owner's eye: Finder, Dock and an application opened and closed.
- **B7:** the power-off.

### 6. What I need from others

- **`altivec`:** `av_emu.c` and `av_emu.h` from `4714e00`. I would copy them byte-identical into `XenonPlatform/src/PE/AltiVec/`, with their source commit and SHA-1 in my commit message. Changes stay theirs: a fix is made on their branch first and copied again.
  - For the sittings, their tests: the census re-run with its expected count (A3, A4), the cost loop (A5), AV-1's program and the G5 reference (B3).
- **`firmware`:** step B's ELF: `patch_cpu_check`'s Xenon entry with `pfAltivec` and `kHasAltivec`, built from the source of `rfsh1`'s firmware. A profile name of its own.
- **The lead:** whether F (a firmware change in its own ELF, not switchable by an mkext key) is acceptable under section 2.5, or K is wanted.
- **The owner:** two eject starts (A, then B after A passes). They can be in one sitting, about 15 minutes of reads each, and the stick by the protocol.

**Open, and what settles each:**
1. Case B, user mode with VEC off: B4's counter.
2. Vector registers per hardware thread: a later run on `smp6c`.
3. Which commpage routines `kHasAltivec` selects: reading `osfmk/ppc/commpage/*.s` before B (host lane), and the commpage's word read on B's boot.
4. `save_misc2` in kernel traps: A4.
5. Whether the platform expert starts before `commpage_populate`: needed only for K, settled by reading `PE_init_iokit`.

**What I propose to build first:** step A in XenonPlatform:
- the hook, the stub table and the copy of `av_emu`;
- a host test of the hook's decisions (each of the 7 conditions alone refuses) and of the VSCR choice;
- a clean build on the G5, Tiger's link check and the import comparison;
- then `avemu` composed by the mkext rule.

All of this only on the lead's word on this plan.

### Additions on the lead's word (10:11 and 10:25), written 10:26 to 10:27, before any build

The lead accepted the plan and way F (its reading of section 2.5; the owner can overrule it). Step A comes first.

**1. `AVCensus` and the hook share `perfTrapHook`.** Read (me) in `altivec/census` `AVCensus.cpp`:
- At start, the census refuses if the word is not 0 (`:165-166`).
- For each probe, `cs_arm` writes `&cs_hook` with interrupts off (`:80`), and `cs_disarm` writes **0** (`:88`).
- `cs_hook` takes only a trap of its own probe in supervisor mode (`:61`), steps SRR0 by 4 and returns success.

So with step A's key on, today's census would refuse to start. If the census's disarm wrote 0 over the hook, the hook would be gone.

**The re-run therefore needs a census build from `altivec` that chains:**
- **(a) At start:** the word must be 0, as today, or equal to the hook address XenonPlatform publishes (`ioreg`, `XenonAltiVec` → `HookFunction`), and only with the census's own plist key `AVCensusChain` true. Anything else: refuse, as today.
- **(b)** `cs_arm` keeps the word it found (`prev`); `cs_disarm` writes `prev` back, not 0.
- **(c) Who is asked first:** the census's hook is the one `trap()` calls while a probe is armed.
  - For a trap that is not its probe, it returns `prev(...)`, or failure if `prev` is 0, so the census never takes anything else away from the hook.
  - **For its own probe it asks `prev` first.** Success means the hook emulated the word and already stepped SRR0; the census records the word as "emulated". Failure means the census's catch as today: it records "trap" and steps SRR0. **So a word the hook refuses in kernel mode during the census ends in the census's record, never in a panic.**
  - `dar` is `addr64_t` in `trap.c`. The census declares it `unsigned int` today, which is harmless while it is unused. For the forward call, both sides must use the 64-bit type.
- **(d)** The result table gets a third state, "emulated", beside "ran" and "trap".

**Outside the census**, a word the hook refuses goes on in `trap()` exactly as it does today without a hook. In kernel mode that is today's fatal kernel trap: no new path to a panic.
- In step A, the only kernel code with VEC on that runs one of the 22 is the census. Tiger's kernel uses only `mfvscr`, `mtvscr`, `vpkpx` and `dssall`, which do not trap.
- What limits the risk of a bug in the hook itself:
  - the key is off by default;
  - one processor;
  - the host test of every refusal;
  - for kernel traps, the hook compares `save_misc2` with the word at SRR0 and refuses on a mismatch;
  - the hook only installs if `trap()` really loads its hook from the resolved address (the same check the census makes, `:159-163`).

**What I need from `altivec`, exactly** (the lead passes it on):
1. The chaining census build, points (a) to (d), with the same 13 groups and the same words as `cb010c1`.
2. The exact number of executions of each of the 22 in one full census run, so that it can be compared with the hook's counter.
3. A cost group for AV-7, in kernel mode:
   - `vmsumshs` N times through the hook, and `vaddshs` (which does not trap) N times, timed with the timebase;
   - N ≥ 10,000;
   - windows with interrupts off of at most 1 ms each, so the screen copy and the network are not starved.
4. For step B: AV-1's user program with the G5 reference, the number of result lines the three allowed differences touch (sets 1 to 3), and the commpage's capabilities word printed by the program.

**2. The copy of the emulator.** `av_emu.c` and `av_emu.h` from `altivec/av5-host` `4714e00`, copied byte-identical into `XenonPlatform/src/PE/AltiVec/`:

| File | Bytes | SHA-1 | MD5 |
| --- | --- | --- | --- |
| `av_emu.c` | 12,467 | `2f45d8723027f2c321b284615b1b93274c10d3ab` | `fb6642fa4fa281675359a74bed3cf38d` |
| `av_emu.h` | 2,054 | `e1fffc8799721749c1085a8a64149a72b26b0f4f` | `7cadf5acfaabb3cb49d5dac491b3528b` |

- The build checks both checksums and stops if either differs.
- A change of the emulator is the `altivec` thread's: made on its branch, then copied again with the new checksums here.
- It is compiled with the flags `altivec` uses for its kernel object (`-mkernel -O2`, `altivec/emu/Makefile:18`), inside XenonPlatform's build.

**3. Criteria with numbers** (final; replaces the draft above). Two profiles of step A, both `XRF1.MKE` with only XenonPlatform replaced. **(11:13: on `XRSN.MKE`, the default `rfsen`'s archive, since the lead's 11:06; everything said below of `rfsh1` as the base holds of `rfsen`.)** The ELFs are `RFSH1.ELF` with the archive's name changed. They are only for the record of a test, never the default.
- `avoff`: the new XenonPlatform with its plist as built (key false). This is the claim "with the key off, the default boot is unchanged".
- `avemu`: the same with the key true. Only that line differs in the plist.

**A0, `avoff`** (one eject start, about 5 minutes of reads):
- **A0a:** SSH within 5 minutes of the button. WindowServer, loginwindow, Dock and Finder are running; 7 project drivers; one processor; no `panic.log`; a cache boot.
- **A0b, free pages:** equal to `rfsh1`'s 64,684 minus the archive's growth in whole pages. The number is written after the build from the size; `rfsen` gave 20,000 bytes → −5, exact. ~~Written 11:11: `XAVF.MKE` is 63,968 bytes larger than `XRF1.MKE` (16 pages), so 64,668 ±1.~~ **11:13, on `XRSN.MKE`: `rfsen`'s 64,679 minus 16 pages (+63,968 bytes) = 64,663 ±1.**
- **A0c:** 0 lines with "AltiVec" in this boot's `system.log`. `ioreg`: `XenonAltiVec` → `Enabled = No`, `Installed = No`, `HookWord = 0`.
- **A0d:** the user part: AV-1's program ends with `SIGILL` at its first vector word, as on `rfsh1` (and `rfsen`). `hw.vectorunit` is 0 and there is no `hw.optional.altivec`.
- **A0e:** `xbox-health.sh` 0 failures; ping 600 of 600 at 20 ms, longest ≤ 40 ms (`rfsh1` 8.4 ms, `rfsen` 8.3 ms).

**A1 to A7, `avemu`** (one eject start):
- **A1:** as A0a. Free pages equal to A0's, ±1: the plist is 1 byte shorter.
- **A2:**
  - exactly 1 line `XenonPE: AltiVec emulation hook installed at 0x003639cc` (the address is the census's `AVCensusHook`), with the word 0 before;
  - `ioreg`: `Installed = Yes`, `HookWord` = `HookFunction`;
  - `hw.vectorunit` 0, no `hw.optional.altivec`.
- **A3, the census (chaining build):**
  - all 13 groups load, run and unload as on 09:21;
  - **0 trap lines**;
  - **the 22 rows of G08 are "emulated" and equal to the G5 twin on all 4 input sets**, VSCR[SAT] included;
  - every other row of the merged table is byte-identical to the 09:15 sitting's (`census/results/sitting-2026-12-07/merged.txt`), with the 3 allowed differences unchanged.
- **A4, the hook's counters after the census:**
  - `Emulated` = the census's count of executions of the 22 (from `altivec`), all of them `EmulatedKernel`. **Written 11:11 from `altivec`'s note of 10:55: `EmulatedKernel` rises by exactly 132 over G00 to G12 (6 for each of the 22) and by exactly 10,000 in G13**, read after each load;
  - `RefusedNotMine` 0, `RefusedNoVec` 0, `Mismatch` 0, `EmulatedUser` 0; also (11:11) `RefusedNotIllegal`, `RefusedNotPassed`, `RefusedVM` and `RefusedCaseB` 0, and `ProgramTraps` = `EmulatedKernel` + all refusals; **(11:20, 0.0.5d9) `RefusedIntsOn` 0**; **amended 12:01 (the lead's question of 12:00, by reading `Emulate64.s:78-90`): `RefusedNotIllegal`, `RefusedNotMine`, `RefusedNoVec` and `RefusedCaseB` also count other processes' traps. A patched or unpatched `dcbz` raises none of them. So A4 is judged on `EmulatedKernel` exact, on `Mismatch`, `RefusedNotPassed`, `RefusedVM` and `RefusedIntsOn` 0, and on the census's 0 trap lines (every kernel refusal is a trap line). The four system-wide counters are read before and after each load; a rise with no trap line and no ended process is recorded, not a fail.**
  - `HookWord` = `HookFunction` again after the last group.
- **A5, cost (AV-7):** `altivec`'s cost group: (time with `vmsumshs` − time with `vaddshs`) / N per emulated word. Recorded in µs.
  - **Fail above 100 µs.** The G5's whole user-mode signal round trip was 37 to 41 µs; a kernel path above it would mean a wrong path.
  - Also recorded: the hook's own time per call (`HookTicks` / `Emulated`, divided on the PC).
  - Expected a few µs (a guess).
- **A6:**
  - `xbox-health.sh` 0 failures, crash logs unchanged;
  - ping 600 of 600, longest ≤ 40 ms;
  - AV-1's program still ends with `SIGILL` at its first vector word: user mode is not touched while Tiger is not told;
  - `RefusedNoVec` may count that: recorded, not judged.
- **A7:**
  - `sudo shutdown -h now` switches off within 60 s with the hook installed;
  - the next start of the default (`rfsh1`) has 0 "AltiVec" lines and its 64,684 free pages. **11:11: the default is `rfsen` since 11:03, so: 0 "AltiVec" lines and `rfsen`'s 64,679 free pages, ±1.**

**What the sitting shows of what the host test could not (written 11:11, before any run):**
- **The savearea offsets.** `save_misc2` 0x58 (the word), `save_misc3` 0x5C, SRR1 0x18C and `spcFlags` +0x14 are what the hook decides on. If any were wrong, it would refuse (`RefusedNotMine`, `NotPassed`, `NotIllegal`, `NoVec` or `VM` above 0) and the census would print a trap line. SRR0 0x184: if the hook did not step it, the same word would trap again, and `EmulatedKernel` would exceed 132. So **A3's 0 trap lines and 22 rows equal to the twin on all 4 sets, with A4's exact 132 and 10,000 and all refusals 0, show these five offsets.**
  - VSCR goes to the unit in A, since `featAltivec` is off; A3's "VSCR[SAT] included" shows that path.
  - `save_vscr` 0x1CC is used only with `featAltivec` on: B3's saturating rows and `mfvscr` lines against the G5 show it.
  - The owner check (per_proc +0x200, `VMX_owner` +0x34, `curctx` +0x1B0, `VMXcpu` +0x18) is used only for user traps: B4 shows it (`EmulatedUser` ≥ B3's count, `RefusedCaseB` recorded).
- **`trap()` calls the hook with interrupts off: by reading, not by the sitting.**
  - xnu-792.24.17 `hw_exception.s:170-206`: no MSR write between `thandler` and `bl EXT(trap)`. `trap.c:138-139` calls `perfTrapHook` before the first `ml_set_interrupts_enabled(TRUE)` (289, 367, 403). The census's hook calls ours from inside its own, in the same state.
  - In step A nothing else uses the vector unit, so an interrupt inside the hook would leave no mark unless it switched threads. The sitting shows only the indirect part: no panic, and the exact counts above.
  - A direct measure would be one more counter, entries with MSR[EE] = 1, expected 0. It changes the binary and the sums, so only on the lead's word.
  - **11:20: the lead said yes (11:17); it is in 0.0.5d9.** The hook reads its MSR first. A program trap with EE on is refused before the timebase, the savearea or the unit is touched, and counted in `XenonAltiVecRefusedIntsOn`. **Criterion (A2 to A7 and B1 to B7): `RefusedIntsOn` = 0 at every read over the whole sitting.** With that, the sitting shows it directly.

**B0 (written 11:11): before `avtold` is staged, VRSAVE.** A user program writes, reads back and restores SPR 256 on the Xenon, today's kernel being enough: the value read equals the value written, and there is no `SIGILL`. Without this, B is not staged (entry "AltiVec step A built…", the VRSAVE paragraph).

**B1 to B7, `avtold`, final (written 11:55, before any run; the lead 11:55).**
`AVTOLD.ELF` `c5523993…` (2 bytes from `AVEMU.ELF`: features 0x90→0xD0, capabilities 0x12→0x13) with `XAVE.MKE` `91b8ad4e…`. Runs only after A has passed. B0 is answered (`altivec` 11:31: a user value in VRSAVE is kept 4,000 of 4,000 times, no trap); G14, the supervisor check, must have passed before staging. `R` below means `/tmp/claude-1000/s/751118246243/scratchpad/av5/av-read.sh`.
- **B1** (`R a0 B1`): SSH within 5 minutes; one processor running; 7 project drivers; no `panic.log`; 1 line `XenonPE: AltiVec emulation hook installed at 0x…`. Free pages equal to A1's ±1 if the boot is of the same kind (the firmware change does not change the kernel's size); otherwise inside the band of its kind (A0b). No panic in `start.s`'s vector start (its six instructions are all "works").
- **B2** (`R a0 B1`, plus `altivec`'s program's comment line): `hw.vectorunit` 1, `hw.optional.altivec` 1, and the commpage capabilities word has `kHasAltivec` (0x1).
- **B3** (`altivec` runs AV-1's program in user mode): 175 forms, **33,130 compared lines as `altivec`'s AB3 names them** (12:08, the lead; its 33,119 are the result lines among them), 0 `SIGILL` that ends the program, exit 0. Its self test's own caught `SIGILL` on the word 0 is expected: exactly +1 on `RefusedNotMine` + `RefusedNoVec`, read before and after the run. Against the G5 reference, only lines of `vsl`, `vsr` and `vlogefp` may differ, by `altivec`'s count (`vsl` 0 and `vsr` 0 expected; `vlogefp` within its bound).
- **B4** (`R count B4`, read right after B3): `EmulatedUser` ≥ the executions of the 22 in B3 (`altivec`'s number). `RefusedNotMine`, `Mismatch`, `RefusedNoVec` and `RefusedIntsOn` 0. `RefusedCaseB` recorded: it answers the plan's item 7.
- **B5** (`altivec`'s user cost loop if it has one, else `HookTicks` / `EmulatedUser` from B4): cost per emulated user word, recorded; fail above 100 µs.
- **B6** (`xbox-health.sh` by the lead, then `R a0 B6`): health 0 failures; ping 600 of 600, longest ≤ 40 ms. **0 new crash logs over at least 10 minutes**, in which the owner opens and closes a Finder window, TextEdit and Preview: every process now copies through `bcopy_970` and `memset_g5`. No `panic.log`; `RefusedIntsOn` 0.
- **B7:** `sudo shutdown -h now` switches off within 60 s (the owner sees the light go out). The next start of the default `rfsen` has 0 "AltiVec" lines and its band's free pages (`R a0 B7`).
- **Stops:**
  - No SSH 5 minutes after the eject: the owner says what the screen shows and switches off. With the stick in the PC, the lead puts `kboot.conf.before-avemu.bak` back, and a cold boot of the default confirms it.
  - Any of the following: a panic, a crash log of a system process (Finder, Dock, WindowServer, loginwindow, SystemUIServer), `RefusedIntsOn`, `Mismatch` or `RefusedNotMine` above 0, or a `SIGILL` in B3. Then the state is saved first (`R a0 STOP`, `sudo dmesg`), B ends, and the default is put back. No second try without the owner's word.

## 2026-12-07: `rfsen`, a default candidate: `rfsh1` with `main`'s XenonSMC 0.0.5d2 and the poll on (composed and checked; lead 06:56)

The lead, 06:56: compose the proposed archive so that the owner can choose between `smcwr` (ready, not a default candidate) and this one (a default candidate) for today's start.

**Build.** G5 `~/osx360-build/platform/d2on/`: `main` `57f49da` (`Makefile`, `XenonSMC`, `common`, `include`), from clean, 0 warnings. The executable is `ee7fc9cc54d8005adac73ccb8e7d0691` (55,016 bytes), byte-identical to the 0.0.5d2 that passed block P. The plist is `59493415…` (poll `false`). One line changed (`<false/>` → `<true/>` after `XenonSMCSensorPoll`) gives `de241ceda6e4da06ebf04ab78c847e71`: **byte-identical to `smcsen`'s tested plist**. No limits and no logging keys: 0.0.5d2 has none.

**Profile `rfsen`** (G5 `~/osx360-build/platform/rs-out/` with `MD5SUMS`; the same two files on the Xbox's disk in `~/osx360-platform/rs/`):

| File | Size | MD5 | Made from |
| --- | --- | --- | --- |
| `XRSN.MKE` | 407,040 | `92025222f2581801b7bb043fd36d4149` | `XRF1.MKE` (`a19b45b8…`, the same as on the stick) with only XenonSMC replaced (`repack_kext.py`: the other seven byte-identical) |
| `RFSEN.ELF` | 722,228 | `19ec648b2fcb7919ab3e8bcc776dc8c6` | `RFSH1.ELF` (`45f8849d…`, the same as on the stick) with `XRF1.MKE` → `XRSN.MKE` (2 bytes differ; `xbox360-profile-elf.py`) |

Names: `RFSEN.ELF`, `XRSN.MKE`, `kboot.conf.before-rfsen.bak`, entry `rfsen`. None is on the stick (read 06:55, 256 entries) or in `THREADS.md` or the queue.

**Tiger's checks: pass** (06:56:24 to 06:56:43, a look on the eject boot of 06:29:36, desk free, XenosGPU b19 loaded by hand and left alone):
- `mkextunpack`: exit 0 and 8 kexts for both `XRSN.MKE` and `XRF1.MKE`. IOGraphicsFamily, XenonAudio, XenonEthernet, XenonFramebufferTest, XenonPCI, XenonPlatform and XenonSATA have executables and plists identical to `XRF1.MKE`'s. Only XenonSMC differs: executable `ee7fc9cc…`, plist `de241ced…`.
- `kextload -n -t -z`: exit 0, "appears to be valid".
- `kextload -n -z -s` with IOPCIFamily at `0x1925b000` and XenonSMC at `0x1e4bd000`: exit 0, 0 undefined, symbol file 22,640 bytes. `XRF1.MKE`'s XenonSMC as the control: exit 0, 0 undefined, 18,804 bytes.
- `kextstat` afterwards: as booted (XenonSMC 0.0.5d1, XenosGPU loaded by hand). Nothing was loaded.

### Pass criteria for `rfsen` (written 2026-12-07 at 06:57, before any run)

Block P's criteria on `rfsh1`. One start from the eject button, one processor, the television on before the eject button is pressed.

1. **Boot:** SSH within 5 minutes of the eject button; WindowServer, loginwindow, Dock and Finder running. `desk.sh state` shows the seven project drivers with XenonSMC **0.0.5d2**, processors running 1, no `panic.log`. The kind of boot is written down, with this boot's `vm_page_bootstrap` free pages.
2. **Poll on:** this boot's `system.log`, counted without `sudo:` lines, has exactly 1 line `Sensor poll every 10 s (get temperature only)` and 0 lines `Sensor poll not started`. `ioreg` shows `XenonSMCSensorPoll = Yes` and `SMCSensorSeconds = 10`.
3. **Pace and answers:** `smc-sensors.sh -n 2 -i 60`: `SMCSensorRequests` +5 to +7, `SMCSensorReplies` +5 to +7, `SMCSensorWriteFailures` 0 in both, replies ≥ requests − 1 in each.
4. **Values at idle:** `smc-sensors.sh -n 10 -i 10`, at least 10 minutes after the desktop appeared, nothing loaded by hand before it. In every read: all four temperatures, each 20.00 to 95.00 °C, no change above 5.00 °C between two reads, the reply's first byte `07`, `SMCFanTargetRaw` 0 to 100.
5. **Clock:** the Xbox's `date` within 5 s of the PC's, read within 15 minutes of the kernel's start (SC-4: the clock loses about 9 s an hour).
6. **Regressions:** `xbox-health.sh` with 0 failures (SSH, WindowServer, Finder, Dock, an Ethernet transfer, audio).
   - **6b, new for a default candidate:** the lead's ping from the PC, 600 at 20 ms, nothing loaded by hand: 600 of 600 answered, the longest at most 40 ms (the `au6` sheet's figure; `rfsh1` gave 8.4 ms).
7. **Power-off with the poll running:** `sudo shutdown -h now` switches the console off within 60 s; the owner sees the light go out. It counts at the end of this boot, whenever that is. Until then `rfsen` has passed 1 to 6 and 7 is open.
- XenonStats against `ioreg` is the `stats` thread's own check.

**How they differ from `smcwr`'s T1 to T6:**
- 0.0.5d2 instead of 0.0.5d3: criterion 2 has 1 line, not 3, and there are no limit lines.
- Criterion 4 waits 10 minutes after the desktop with nothing loaded by hand; T4 had no wait.
- 6b, the ping, is new.
- 7 is part of the pass, not only written down.
- Nothing of block P is left out. The sync button and the load belong to SC-3, which is not in this archive.

**If it became the default (the owner's decision):**
- **Free pages:** measured only at its first start. My expectation from the size is about 64,679 with the cache, against `rfsh1`'s 64,684. `XRSN.MKE` is 20,000 bytes (about 5 pages) larger than `XRF1.MKE`, and `smcsen` against `gdvfix` gave 64,693 against 64,697.
- **Everything else:** no number exists for this archive until its first start; 6b gives the first. Its only new work is one `0x07` message to the controller every 10 s and one interrupt back. I expect no measurable change in `kernel_task`, the perl loop, ping, audio or network, but that is expected, not measured. The base-state rule makes it a new base all the same.

### Results of the first start (2026-12-07, kernel 08:03:30): criteria 1 to 6 and 6b pass, 7 open

- **Start:** the owner chose route B at 08:00 ("Route B, stage rfsen and shut down"). The lead staged `rfsen` by the protocol (`kboot.conf` `7cc608c9…`, default `rfsen` for this one start), sent `shutdown -h now` at 08:02:01 (no answer from 08:02:07), and the owner pressed the eject button. The kernel started at 08:03:30 and SSH answered at 08:03:59. The lead put the 20-entry menu back (`e3929a85…`, default `rfsh1`) at 08:04.
- **Claim:** `platform` with `quiet` from 08:06:05 to 08:16:27. Looks only: nothing loaded or started, nothing sent to the controller, the stick not touched. The run script is a scratch file (not in the repository); its outputs are copied into this entry.
- **Profile and boot:** `rfsen`, one processor, a cache boot (`BootXCacheHits 0x000000c2`), the eject route (the lead's look: `ack 3 74 14 0`, `grp 3`).

1. **Boot: pass.**
   - SSH answered at 08:03:59, at most 1 min 52 s after the button: the console stopped answering at 08:02:07.
   - Desktop: WindowServer 08:03:49, loginwindow 08:03:52, Dock 08:04:00, Finder 08:04:01.
   - `desk.sh state`: the seven project drivers, `processors running 1` (`hw.ncpu` 6, `hw.availcpu` 1), no `panic.log`.
   - `kextstat`: XenonSMC **0.0.5d2**; XenonPlatform, XenonPCI, XenonSATA, XenonAudio 0.0.5, XenonFramebufferTest 0.0.5d3, XenonEthernet 0.0.6d1 (as in `XRF1.MKE`).
   - **Free pages: 64,679** with the cache (`vm_page_bootstrap`, 08:03:47). The 06:57 expectation was about 64,679; `rfsh1` has 64,684.
2. **Poll on: pass.** This boot's `system.log` (72 lines after `vm_page_bootstrap`, without `sudo:` lines): 1 line `XenonSMC::startSensorPoll(): Sensor poll every 10 s (get temperature only)` (08:03:47), 0 lines `Sensor poll not started`. `ioreg`: `XenonSMCSensorPoll = Yes`, `SMCSensorSeconds = 10`.
3. **Pace and answers: pass.**
   ```
   2026-12-07 08:06:12 cpu 65.52 gpu 61.90 edram 57.08 chassis 39.07 C; fan target raw 27; requests 17 replies 16 write failures 0; every 10 s; reply <078641e73d163913271b000000000000>
   2026-12-07 08:07:13 cpu 65.05 gpu 61.35 edram 56.58 chassis 38.50 C; fan target raw 27; requests 23 replies 22 write failures 0; every 10 s; reply <070d415c3d953881261b000000000000>
   ```
   +6 requests, +6 replies, 0 write failures, replies = requests − 1 in both.
4. **Values at idle: pass.**
   - 10 reads from 08:14:10 to 08:15:46, starting 10 min 9 s after Finder started. Nothing loaded or started by hand on this boot. `ScreenSaverEngine` and XenonStats were not running before or after. Load average 0.30 before, 0.52 after.
   - All temperatures within 20.00 to 95.00 °C. The largest step between two reads was 0.31 °C. Every reply starts with `07`. The fan target raw value was 27. Write failures 0.

     | Sensor | Range (°C) | Block P on `gdvfix` (12-06) |
     | --- | --- | --- |
     | CPU | 61.73 to 62.37 | 64.72 to 65.04 |
     | GPU | 58.14 to 58.79 | 61.01 to 61.17 |
     | eDRAM | 53.44 to 53.86 | 56.51 to 56.65 |
     | Chassis | 34.93 to 35.41 | 37.70 to 37.77 |

   - Each sensor fell during the reads: CPU by 0.42 °C and chassis by 0.48 °C. So the console had not settled 10 minutes after the desktop. From the lead's look at 08:04 (CPU 66.63, chassis 40.19) to 08:15:46, the CPU fell 4.90 °C and the chassis 5.26 °C.
   - The comparison with block P is not like for like. The profile differs (`rfsh1`'s copy in bands against `gdvfix`'s whole-screen copy), and so do the time of day, the room and what ran before each start (before `rfsen`: the b19 boot from 06:29:36, with XenosGPU presenting). It is a record, not a finding.
   - `top` at 08:14:10: CPU 9.1% user, 90.9% sys, 0.0% idle. Recorded, not judged.
5. **Clock: pass.** At 08:06:09.793 by the Xbox, the PC's midpoint was 08:06:09.471: the Xbox was **+0.32 s** ahead of the PC (round trip 1.33 s, so within ±0.67 s of that). Read 160 s after the kernel's start.
6. **Regressions: pass.** `xbox-health.sh --no-gpu-suite --crashes 12`, 08:15:53 to 08:16:06: HEALTH PASS. SSH; WindowServer, Finder, Dock and loginwindow running; 12 crash logs (unchanged), no panic log; Ethernet 8 MiB round trip MD5 `bd1914a136f47d851c49e17c0567643a`; `say` returned 0. The GPU suite was skipped (XenosGPU not loaded).
   - **6b: pass.** `ping -i 0.02 -c 600` from the PC, 08:16:11 to 08:16:23, nothing loaded by hand, `ScreenSaverEngine` and XenonStats not running: **600 of 600, longest 8.3 ms** (min 0.123, mean 1.453, mdev 2.231 ms). `rfsh1` gave 8.4 ms; the limit was 40 ms.
7. **Power-off with the poll running: open.** It counts when this boot ends, on the owner's word.

After 08:16:27 the desk went to the `stats` thread for its T0 to T9 (XenonStats, left running for the owner on the lead's word).

## 2026-12-07: Temperatures today: `smcwr`'s short start, criteria written before any run; no reload on a running boot; a proposal for the default (lead 06:47)

The owner at 06:40 asked whether XenonStats can show the temperatures today. The Xbox ran the eject boot of 06:29:36 of `rfsh1` (XenonSMC 0.0.5d1, no poll) with XenosGPU b19 loaded by hand.

### 1. The route: `smcwr`, one start

`smcwr` (`SMCWR.ELF` `65751540…`, `XSWR.MKE` `02eac81d…`) is the right profile: `XRF1.MKE` with only XenonSMC replaced by 0.0.5d3, whose plist (`a0be9392…`) turns the poll on (every 10 s), the logging of the controller's own messages on, and sets the limits CPU 66, GPU 62, eDRAM 58, chassis 40 °C.

**What the `XenonSMC` node publishes in 0.0.5d3** (read in `platform/sc3-smc-watch` `325d348`):

| Key | Type, unit | When |
| --- | --- | --- |
| `SMCTempCPU`, `SMCTempGPU`, `SMCTempEDRAM`, `SMCTempChassis` | 32-bit number, hundredths of a degree Celsius (6472 = 64.72 °C) | every tick from the second on: the reply to the previous tick's request, so each value is about 10 s old when it appears |
| `SMCFanTargetRaw` | 8-bit number, the controller's fan target as it is (27 in block P) | with the temperatures |
| `SMCTempReply` | 16 bytes, the reply as it came (first byte `07`) | with the temperatures |
| `SMCSensorRequests`, `SMCSensorReplies`, `SMCSensorWriteFailures` | 32-bit counts | every tick |
| `SMCSensorSeconds` | 32-bit, 10 | once, at start |
| `SMCAsyncMessages` (0 at start), `SMCAsyncLast` (16 bytes) | count, last message | after each message of the controller's own (`0x83`) |
| `SMCTempLimitCrossings` (0 at start), `SMCTempOverLimit` (bit 0 CPU, 1 GPU, 2 eDRAM, 3 chassis) | counts, bits | when a limit is crossed |

The timer fires 1 s after `start()` and then every 10 s; the first temperatures appear about 11 s after XenonSMC starts. The names are 0.0.5d2's (in `main`); the seven keys XenonStats reads (`stats` DESIGN.md) are all there.

**The limit lines.** The limits sit just above block P's idle values on `gdvfix`. Any load during the day (the `gpu` thread's work, for example) may write `… reached its limit of … C` into `system.log`. That is logged only; nothing is sent, and it is not a warning of danger.

### Pass criteria for today's short `smcwr` start (written 2026-12-07 at 06:50, before any run)

One start from the eject button, one processor, the television **on** before the eject button is pressed (with it off, XeLL picks PAL50 and the boot of 12-06 16:37:32 showed no picture).

- **T1 Boot:** SSH within 5 minutes of the eject button. `desk.sh state` shows the seven drivers with XenonSMC **0.0.5d3**, processors running 1, no `panic.log`. The kind of boot is written down.
- **T2 Armed:** this boot's `system.log`, counted without `sudo:` lines, has exactly 1 line each of `Logging the system controller's own messages (0x83)`, `Temperature limits: CPU 66, GPU 62, eDRAM 58, chassis 40 C` and `Sensor poll every 10 s`, and 0 lines `Sensor poll not started`. `ioreg` shows `XenonSMCSensorPoll = Yes` and `SMCSensorSeconds = 10`.
- **T3 Pace:** `smc-sensors.sh -n 2 -i 60`: requests +5 to +7, replies +5 to +7, write failures 0 in both, replies ≥ requests − 1 in each.
- **T4 Values:** `smc-sensors.sh -n 10 -i 10`, right after T3 (no 10-minute wait today). In every read: all four temperatures, each 20.00 to 95.00 °C, no change above 5.00 °C between two reads, the reply's first byte `07`, `SMCFanTargetRaw` 0 to 100.
- **T5 Clock:** the Xbox's `date` within 5 s of the PC's, read within 15 minutes of the kernel's start (SC-4: the clock loses about 9 s an hour).
- **T6 Regressions:** `xbox-health.sh` with 0 failures.
- XenonStats against `ioreg` is the `stats` thread's own check.

**Left out today and what that leaves untested:**
- `smcwat` 3, the sync button: the logging of a real `0x83` message (the ring, the line on the work loop, `SMCAsyncMessages`/`SMCAsyncLast`). If the owner is still at the console a few minutes after the start, it takes 10 seconds. Otherwise it waits for a later start.
- `smcwat` 4, 3 minutes of load and the limit crossed both ways (`SMCTempOverLimit`, `SMCTempLimitCrossings`, the two lines). It needs no owner. It can run later on the same boot as work without a restart under my claim, about 15 minutes, on the lead's word.
- `smcwat` 7, the power-off: when this boot ends, whoever shuts it down writes down whether the light goes out within 60 s. 0.0.5d3 does not change `rebootPowerOff` or the hook; 0.0.5d2's power-off passed (block P, 7). If it does not switch off, the owner switches off at the console.
- Block P's idle values after 10 minutes: not repeated. Values on `rfsh1` cannot be compared with block P's on `gdvfix` anyway.

The boot is not the base state: `rfsh1` with only XenonSMC changed. A test on it for the record names `smcwr`.

### 2. A reload on the running boot: no

The question: unload XenonSMC 0.0.5d1 and load 0.0.5d3 by hand, with the key on, without a restart.

- **Never done.** No log of this project (mine, the desk's, the notes) records an unload of XenonSMC. `kextstat`: XenonSMC 0.0.5d1, 0 references from other kexts. `ioreg -s`: retain count 6.
- **0.0.5d1 has no `stop()`.** Its `free()` (`main` before `57f49da`) only releases. It leaves the controller's interrupt enabled (`IntEnabled` set in `start()`, never cleared), leaves the interrupt event source on the work loop (the work loop keeps a reference, so the filter stays registered on the PCI device's interrupt 0), and does not undo `PE_halt_restart` and `PE_read_write_time_of_day`. It sets `_gXenonSMC = NULL` without checking that it is the registered instance.
- **References nobody gives back:** `publishResource("IORTC", this)` (IOResources keeps the object in its properties) and XenonDVDDevice (`retain()` in its `start()`, released only in its own `free()`; the device is in `ioreg`). So after `kextunload` terminates the driver, its object is never freed. The kernel then refuses to unload a module with live instances, and `kextunload` fails. That is xnu's IOKit as I know it, not re-read today. The conclusion does not hinge on it (next points).
- **What a failed unload leaves:**
  - The driver is terminated: detached from its PCI device, the device closed, its personality out of the catalogue.
  - The module stays loaded as a zombie. Its interrupt filter still runs, and the halt, restart and time hooks still go through it. The power-off at shutdown should still work.
  - XenonFramebufferTest's mode change (`waitForService`, 1 s) no longer finds an SMC.
  - Nothing new matches the device until a restart.
- **What a load of 0.0.5d3 would do:** the same bundle identifier while 0.0.5d1 is still loaded, so `kextload` refuses. If a second instance started anyway (0.0.5d1's class with 0.0.5d3's personality), its interrupt would fail (index 0 still held by the zombie). Its `free()` would then set `_gXenonSMC = NULL`, and `PE_halt_restart` returns 1: **no power-off at shutdown**, no time from the RTC. It would also leave the PCI device opened by a freed object.
- **If the unload succeeded anyway:** the filter and both hooks would point into freed code. That means a panic at the next message of the controller (power button, eject, tilt) or at shutdown, and a panic leaves nothing behind.
- **Recommendation: no.** The temperatures need a start of an archive with the poll on. A reloadable XenonSMC would need a `stop()` that undoes all of the above; that is not proposed now.

### 3. Temperatures on every boot: a proposal for the owner's decision

- **The default's XenonSMC: `main`'s 0.0.5d2 with the key on.** It is in `main` (`57f49da`) and passed all seven criteria of block P, the power-off included. 0.0.5d3 is not merged, and its two SC-3 parts are untested.
  - The archive: `XRF1.MKE` with only XenonSMC replaced by `main`'s build (`ee7fc9cc…`), its plist changed in one line (`XenonSMCSensorPoll` true), under names of its own.
  - Later, 0.0.5d3 can replace it once `smcwat` 3 and 4 pass and SC-3 is merged. Its logging (the controller's thermal shutdown message `83 70` among them) is the part worth having on every boot. Its limits stay off (0) in a default until SC-1's second half gives numbers.
- **The test it needs:** one start from the eject button on its own profile, with block P's criteria 1 to 6 on `rfsh1` (0.0.5d2, a poll every 10 s) and 7 (the power-off within 60 s), plus XenonStats checked against `ioreg` by `stats`. Composing it and running Tiger's checks takes about 25 minutes in the host lane, on the lead's word.
- **What it changes:** the base state. A message every 10 s to the controller and one interrupt back should not change any other thread's numbers measurably. The rule still says numbers on `rfsh1` are no base for a new default, and the lead decides how to handle that.
- **Today:** `smcwr`, because it is ready and checked. If the owner wants the default soon, the 0.0.5d2 archive could be today's start instead: one start would then give today's temperatures and test the default. That costs the 25 minutes first.

## 2026-12-06: My test archives composed again on `XRF1.MKE`; the sensor poll's merge into `main` checked (lead 21:49)

The lead at 21:49, after the owner's 21:48: "Can you bring every thread back to live who is currently waiting for something?" Host lane only. Nothing was loaded, staged or restarted.

### What `rfsh1` means for `psink`

`XRF1.MKE` (`a19b45b8…`) is `XGDV.MKE` with only XenonPlatform replaced. Read from the archive at 21:51:
- the executable is `b8b590fa…`, built from `bdee019` (`gpu/xenos-driver`);
- its plist has four keys on that `XGDV.MKE`'s lacks: `XenonFBRefreshInterrupts`, `XenonFBRefreshBand16`, `XenonFBRefreshFastLoop`, `XenonFBRefreshTiming`.

`psink` replaces that same kext. Its XenonPlatform 0.0.5d6 (`98fa8f34…`) was built from `de8093b` plus the panic sinks, so it carries the old copy: the whole screen with interrupts off. Put into `XRF1.MKE` as it is, it would bring `gdvfix`'s slow copy back. The drivers would then be the same as `XPSK.MKE`'s, which is not a test on the default.

So the panic sinks need a new build that also has `rfsh1`'s copy. It is branch `platform/cp6-rfsh1`, from `platform/cp6-panic-record` (`ca82ca1`):
- `c62c342`, a `shared:` commit: `XenonPE_GPU.cpp` byte for byte from `bdee019`. It is the only XenonPlatform file that changes between `de8093b` and `bdee019`. The panic sinks change other files (`XenonPE.cpp`, `XenonPE.hpp`, `XenonPE_Panic.cpp`, the Makefile), so the two changes meet only in the build.
- `119121c`: version 0.0.5d7, so that `kextstat` tells it apart from 0.0.5d6.

**Build** (G5, `~/osx360-build/platform/`, trees from `git archive`, from clean, the command line above):
- **Reference:** `bdee019` gives XenonPlatform `b8b590fae1aa9e36719e1cf762cd703f` (146,872 bytes), byte-identical to the one in `XRF1.MKE`. 0 warnings.
- **The candidate** 0.0.5d7 (`119121c`): `dc24fd670a610ca1dd25cc6a716c047b` (152,764 bytes), the same MD5 on two clean builds. 0 warnings.
- **Kernel imports:** 501. The list is the same as `rfsh1`'s XenonPlatform and as 0.0.5d6's (`diff` empty), and none is outside the boot union.

### The profiles (composed, not staged)

The files are on the G5 in `~/osx360-build/platform/rf-out/`, with `MD5SUMS`.

| Profile | File | MD5 | Made from |
| --- | --- | --- | --- |
| `psinkr` | `XPSR.MKE` (444,832 bytes) | `57b4152cac03eab6ac6f30e5fa3aa467` | `XRF1.MKE` with only XenonPlatform replaced (`repack_kext.py`: the other seven byte-identical) |
| | its XenonPlatform plist | `e4d14d68dbabf8d93ed19386fb117dd5` | `XRF1.MKE`'s plist (`61534ef0…`): version `0.0.5` → `0.0.5d7` (2 lines), `XenonPanicSinks` `true` after `XenonPanicScreen` (2 lines) |
| | `PSINKR.ELF` | `1935d913b4f827fad88ec613bb54aaf6` | `GDVFIX.ELF` (`18949a37…`) with `XGDV.MKE` → `XPSR.MKE` (3 bytes differ); the same file comes from `RFSH1.ELF` (`45f8849d…`) with `XRF1.MKE` → `XPSR.MKE` |
| `smcwr` | `XSWR.MKE` (409,952 bytes) | `02eac81d8fe6361c2cfea98a1409c392` | `XRF1.MKE` with only XenonSMC replaced by `smcwat`'s 0.0.5d3, unchanged (executable `e8f5e94f…`, plist `a0be9392…`); the other seven byte-identical |
| | `SMCWR.ELF` | `6575154002d2ab8ca08644dd6b463215` | `GDVFIX.ELF` with `XGDV.MKE` → `XSWR.MKE` (3 bytes); the same file from `RFSH1.ELF` |

- **Size.** The archives grow because `repack_kext.py` appends the new kext and leaves the old bytes unreferenced. `XRF1.MKE` already carries `XGDV.MKE`'s XenonPlatform that way. `XPSR.MKE` takes 109 pages, as many as `pmappad`'s 444,352 bytes, which booted on 2026-11-24 (with an older firmware). No size limit is known.
- **Not composed again:** `smcsen` (`XSMS.MKE`). It passed in block P, and its next step is the merge, not another run.
- **Withdrawn, never staged:** `XPSK.MKE`/`PSINK.ELF` and `XSMW.MKE`/`SMCWAT.ELF`. They stay on the G5.
- **Names:** `PSINKR.ELF`, `XPSR.MKE`, `kboot.conf.before-psinkr.bak`, `SMCWR.ELF`, `XSWR.MKE`, `kboot.conf.before-smcwr.bak`. None is on the stick (its list after the `au6` start, 343 files) or reserved in `THREADS.md`.
- **Tiger's checks: pass** (22:07:04 to 22:08:13). They ran as a look on the `au6` boot of 21:45:00, with nothing loaded, once `audio` had released at 22:06 and the desk had no claim. The files are in `~/osx360-platform/rf/` on the Xbox.
  - The three archives arrived with the MD5s above (`XRF1.MKE` `a19b45b8…`).
  - `mkextunpack`: exit 0 and 8 kexts for each of `XRF1.MKE`, `XPSR.MKE` and `XSWR.MKE`.
  - `XPSR.MKE`: seven kexts have the executable and plist of `XRF1.MKE`. Only XenonPlatform differs: `dc24fd67…`, plist `e4d14d68…`, both as built.
  - `XSWR.MKE`: seven kexts as in `XRF1.MKE`. Only XenonSMC differs: `e8f5e94f…`, plist `a0be9392…`.
  - XenonPlatform 0.0.5d7:
    - `kextload -n -t -z`: exit 0, "appears to be valid";
    - `kextload -n -z -s` at `0x1e4bd000`: exit 0, 0 undefined, symbol file 86,088 bytes;
    - `XRF1.MKE`'s XenonPlatform as the control: exit 0, 0 undefined, 81,800 bytes.
  - XenonSMC 0.0.5d3:
    - `kextload -n -t -z`: exit 0, valid;
    - linked with IOPCIFamily at `0x1925b000` and XenonSMC at `0x1e4bd000`: exit 0, 0 undefined, 27,224 bytes;
    - `XRF1.MKE`'s XenonSMC as the control: exit 0, 0 undefined, 18,804 bytes.
  - `kextstat` afterwards: the seven drivers as booted (XenonPlatform 0.0.5, XenonSMC 0.0.5d1). Nothing was loaded.

**Criteria, amended before any run:**
- **`psinkr`:** stage 1's criteria (entry "CP-6 candidate" below) hold with three changes:
  - XenonPlatform **0.0.5d7** instead of 0.0.5d6;
  - "as `rfsh1` otherwise" instead of "as `gdvfix` otherwise";
  - a new **3b, the copy in bands runs**: the lead's ping, 600 at 20 ms with nothing loaded, gives 600 of 600 with the longest at most 40 ms (the `au6` sheet's figure; `rfsh1` gave 8.4 ms, `gdvfix` 290 ms).
- **`smcwr`:** `smcwat`'s criteria 1 to 7 hold unchanged. The limits (CPU 66 °C and the others) were set just above block P's idle values. Those were measured on `gdvfix`, where the copy kept the processor about 59% busy. On `rfsh1` the idle temperatures may be lower, so the load may need longer to reach 66 °C. Criterion 4 already covers that: it is then open, not failed.

### The sensor poll's merge into `main` (checked 21:53 to 21:55)

- **Range:** `main` `94e63e8` up to the tip of `platform/sc1-sensors` (the commit that carries this entry). `main` is the merge base, so there is nothing to reconcile.
- **Code:** one commit, `c595497`: XenonSMC 0.0.5d2, in `Info.plist`, `Makefile`, `XenonSMC.cpp`/`.hpp`, `XenonSMCRegs.hpp`, `XenonSMC_Private.cpp` and `tools/smc-sensors.sh`. The other 29 commits, this entry's included, touch only `docs/platform-log.md`.
- **Clean** (`git merge-tree`):
  - `main` with the branch: no conflict, and the result is the branch's own tree.
  - The branch with `bdee019`: no conflict. XenonSMC comes from the branch and XenonPlatform from `bdee019`. Since `main`'s base `9f0c40b`, the `gpu` line up to `bdee019` has touched neither XenonSMC nor this log.
  - The branch with the tip of `gpu/xenos-driver` (`72d99f5`): no conflict.
- **What `main` would build:** the merged tree's XenonSMC, built on the G5 from clean, gives `ee7fc9cc54d8005adac73ccb8e7d0691` (55,016 bytes, 0 warnings). That is byte-identical to the 0.0.5d2 that passed all seven criteria of block P.
- **The poll after the merge: off.** The plist has `XenonSMCSensorPoll` `false` (and `XenonSMCSensorSeconds` 10), and `start()` polls only when the key is the boolean true. So a build of `main` with its own plist sends nothing new to the system controller. Only a test profile's archive turns the poll on.
- **The stick does not change:** `XRF1.MKE`'s XenonSMC stays 0.0.5d1 (`27d3948f…`) until an archive is composed from `main`.
- **Not in it:** SC-3 (0.0.5d3, `platform/sc3-smc-watch`) and CP-6.
- The keys `stats` reads (its note of 18:41) are as in `c595497`.

### The next sitting (for the owner)

Both profiles can go in one sitting, `psinkr` first, then `smcwr`, each a start from the eject button with one processor.

What you do:
- say go for the stick and for each shutdown;
- press eject twice, each time when the light is off, with the television on;
- in the second boot, press the controller sync button once when asked.

It takes about 40 minutes, about 5 of them with your hands.

The risk is low:
- Each profile changes one driver of the default and adds nothing to the kernel's imports.
- `psinkr`'s panic sinks have no sink to call yet (that needs the `network` side).
- `smcwr` reads the temperatures every 10 s as in block P, which passed. It writes log lines, never sends `0x88`, `0x89`, `0x94` or `0x9A`, and its 3 minutes of load warm the processor by a few degrees.
- If a start gives no SSH after 5 minutes, you switch off, and the `.bak` file goes back with the stick in the PC, as in every sitting today.

## 2026-12-06: The screen copy with interrupts off, read against xnu-792; the desktop plan cut down; every place that turns interrupts off (lead 16:44)

Host lane, 16:45 to 16:56. Nothing ran on the Xbox for it. The finding being checked is the lead's: `session-baseline/2026-12-06-threads-sitting/FINDING-framebuffer-refresh.md`.

**Sources.**
- xnu-792.24.17, read on the web on the owner's terms of 12:24 (public source, nothing saved). The functions read:
  - `rtclock_intr`;
  - `ml_init_lock_timeout`;
  - the simple lock's spin and `hw_lock_lock`;
  - `pmap_unnest`;
  - `cpu_signal` and `cpu_signal_handler`;
  - `mapping_free` and `mapping_adjust`;
  - the quantum timer (`processor->quantum_timer`);
  - `clock_delay_until`.
- Not read:
  - `clock_deadline_for_periodic_event`;
  - the quantum timer's callback;
  - the `tlbie` broadcast in `hw_vm.s`;
  - which simple lock variant the release kernel uses;
  - `pmap_switch` (what processor 0's user pmap pointer holds while a kernel thread runs);
  - `IOTimerEventSource`;
  - `IOUSBHIDDriver`.
- Our own sources: `main` `94e63e8`.

### Who runs the copy, and how long (read, then arithmetic)

Read:
- `XenonPE::start()` starts the copy unconditionally (`XenonPE.cpp:36`, the first timer in 20 ms).
- `handleFramebufferTimer()` copies first, then arms the next copy for 500 ms (`XenonPE_GPU.cpp:15-16`). So one cycle is the copy W plus 500 ms.
- Only one caller stops the copy: `XenosController::start()` in XenonCoreGraphics (`XenosController.cpp:312-313`, "Discontinue platform expert framebuffer services"). Its own refresh turns no interrupts off (list (c) below).
- `XGDV.MKE`, the mkext of `gdvfix`, holds 8 kexts (Tiger's `mkextunpack`, 13:34). None of them is XenonCoreGraphics:
  - IOGraphicsFamily, XenonAudio, XenonEthernet, XenonFramebufferTest;
  - XenonPCI, XenonPlatform, XenonSATA, XenonSMC.
- So under `gdvfix` nothing ever stops the copy.
- The copy with interrupts off is in the initial commit (`67d9566`, `git log -S`), so `smp6c` had the same code.

Arithmetic, from the finding's numbers:
- **The copy's share.** The sheet's loop takes 2.41 s under `smp6c`. If the copy takes the share f of the processor, the loop takes 2.41 s / (1 − f):
  - 41% at 720p (4.08 s);
  - 59% at 1080p (5.94 s);
  - 58% on 12-05 (5.72 s).

  For comparison: `kernel_task` showed 59% at 1080p, and the ping's cycle at 720p (0.29 s of about 0.79 s) gives 37%. `top`'s 27% at 720p is lower; I did not read how `top` counts.
- **The copy's length W.** With the cycle W + 500 ms, a share of 59% gives W ≈ 0.72 s at 1080p, and 37% to 41% gives W ≈ 0.29 to 0.35 s at 720p. That is about 0.32 to 0.35 µs per pixel.
- **`smp6c`.** Its loop took 2.42 s with one processor (entry 2026-11-25), so the copy did not take the processor there.

Guessed: the finding's open question ("why the loop is 2.41 s under `smp6c`") has this answer: `smp6c`'s mkext had XenonCoreGraphics, and XenosController stopped the copy when it started. Not checked. A look at `smp6c`'s mkext on the stick, its kext list, would settle it.

### (a) What one window with interrupts off does (W = 0.29 s at 720p, about 0.7 s at 1080p)

| Kernel part | Read | What a window does (guessed from the read, unless marked) |
| --- | --- | --- |
| The time base and the decrementer | The time base counts in hardware. `rtclock_intr` takes "now" at entry, runs what is due, and arms the next deadline from "now". The 100 Hz tick runs once per interrupt; missed ticks are not replayed. | The decrementer's exception waits while EE is off (PowerPC architecture, not read in a Xenon manual; the decrementer would need 2^31 ticks, 43 s, to lose it). One interrupt at the window's end serves everything that came due. **The clock loses nothing:** `mach_absolute_time` and the calendar come from the time base. So the copy does not cause the 0.25% (as the finding says). |
| Timer calls (thread wait deadlines, `thread_call`, `IOTimerEventSource`, the quantum) | Served from the decrementer interrupt of the processor they are queued on | Each one due inside the window runs at its end, late by up to W. A periodic timer that arms the next firing from "now" loses the firings inside the window and does not catch up. Example: the `audio` thread's 200 µs timer got 39% of its ticks at 1080p, where interrupts were on about 41% of the time. **Device interrupts:** all of them go to processor 0 only, also with six processors (`XenonSMP.cpp:279`, read), so every device waits for the window. |
| The quantum (10 ms) | A timer call per processor (`processor->quantum_timer`), armed when a thread takes the processor; its expiry asks for preemption on the way out of the interrupt | It cannot expire inside the window. Nothing preempts the copy, whatever its priority: real-time threads (Core Audio, HID events) included. At the window's end the quantum is overdue, so the copy's thread is preempted at once if anything is runnable. And everything that woke during the window is runnable at that moment, each at the tail of its priority's queue, in the order of its deadline. |
| `IODelay` | As in section 3 of the SC-4 entry: a wait of 8 × `sched_cswtime` or more blocks until a wait deadline; it spins only with preemption or interrupts off. | A blocked `IODelay` whose deadline falls inside a window returns only after the window. |

**Does it fit the 65.7 ms? No, not directly.** Arithmetic and guessed:
- **A window inside the wait makes it at least W long.** With one processor, the thread that calls `IODelay(10000)` is running when its wait starts, so no window is open then. A window can start only during the wait, while the processor is free. Its deadline then lies inside the window, and the timer fires at the window's end. So the call lasts at least W:
  - 0.29 s at 720p;
  - about 0.72 s at 1080p;
  - about 0.1 s even for a 640 × 480 screen, at 0.33 µs per pixel.

  65.7 ms is shorter than all of these.
- **The chance for one `IODelay(10000)`.** A window starts within the 10 ms only if the wait began in the last 10 ms of the 500 ms rest: about 2%. So about 98% of such calls are untouched, and about 2% last W or longer. The copy predicts two groups, never 55.7 ms extra.
- **Section 3's guess stands:** 5 to 6 quanta of other runnable threads at the same priority. The copy can add to it only indirectly: after each window, everything that woke during it is runnable at once, and a wait that ends just after a window queues behind that crowd. Not measured.
- **A test, for the `audio` thread, not mine.** Many `IODelay(10000)` calls in a row, with the copy on. The copy predicts about 2% at W or longer and the rest near 10 ms. A spread over 10 to 70 ms points to the run queue. The same again after the fix.

**With six processors: the window outlasts the kernel's lock time-out (a likely cause of the 12-05 panics).**

Read:
- `LockTimeOut` is 0.25 s (`ml_init_lock_timeout`: `NSEC_PER_SEC >> 2` in absolute time). `MutexSpin` is 10 µs.
- `pmap_unnest()` works through the other processors whose `ppUserPmapVirt` is the pmap being unnested. For each it calls `cpu_signal(i, SIGPcpureq, CPRQsegload, 0)`, then waits with `hw_cpu_wcng(&…ruptStamp[1], tstamp, LockTimeOut)` for that processor's next interrupt. If none comes within 0.25 s: `panic("pmap_unnest: Other processor (%d) did not see interruption request\n", i)`.
- `cpu_signal()`: the sender gives up after about 0.5 ms and returns `KERN_FAILURE`. That is no panic.
- Other panics on a time-out:
  - a simple lock spun on longer than `LockTimeOut` panics with "simple lock (0x…) deadlock detection, pc=0x…";
  - `hw_lock_lock` panics with "timeout on attempt to acquire lock";
  - `mapping_free` and `mapping_adjust` panic on a `hw_lock_to` time-out.

Guessed:
- **The path.** The copy holds no spin lock (`XenonPE_GPU.cpp:59-73` takes none), so the lock time-outs would need another holder. The direct path is `pmap_unnest`:
  - processor 0 takes no interrupt for 0.3 to 0.7 s, so its `ruptStamp` does not move;
  - a second processor that unnests a pmap processor 0 last used waits 0.25 s and panics.

  Not read: whether processor 0's `ppUserPmapVirt` still names a user pmap while a kernel thread runs the copy (`pmap_switch`), and how often `pmap_unnest` runs on a desktop.
- **It fits the record of 12-05,** but it is not proven: no panic text was photographed.
  - Six processors under `gpudev` panicked within 20 to 55 s, twice. The copy was running there: the same 8 kexts without XenonCoreGraphics.
  - `smp6c` ran two hours with six processors, and its copy was not on the processor (loop 2.42 s).
- **Prediction:** the panic text reads "pmap_unnest: Other processor (0) did not see interruption request".
- **A test that would decide it** (a sitting, the lead's and the owner's call; never `gpudev`/`gdvfix` as they stand): six processors on a profile that differs from a passing one only by the copy cut into bands of under 0.1 s each. Until then the rule of section 12 stands.

**Keystrokes** (guessed; `IOUSBHIDDriver` not read):
- A USB keyboard answers the host's polls with its current state. The controller polls in hardware, but the next read is queued only after Tiger has handled the last one.
- So during a window, a key pressed and released after the first completed read is never seen.
- At five keystrokes a second and a window of 0.3 to 0.7 s, most windows hold such a key. That fits the owner's "not even all keystrokes are registered".

### (b) The desktop plan, cut down to what is left once the copy is fixed

**Nothing of stages 1 and 2 runs before the fix.**
- Every CPU-bound number is now inflated by 1 / (1 − f): 1.7 times at 720p, 2.4 times at 1080p.
- The A1 baseline of 2026-12-04 has the copy in it as well.
- The "before" is the lead's record: the loop, `kernel_task` and the ping.

**The precondition** comes from the fix's own test (the `gpu` thread's criteria, not set here). In L0.2 at rest, `kernel_task` must be under 5%. Otherwise suspect 8 stays open and the rest waits.

Dropped or changed:
- **Suspect 8 (background work):** it was mostly the copy. Kept as one check in L0.2 (`kernel_task` and the top three at rest); no run of its own.
- **A1 is no longer the reference.** W4's pass "within 10% of A1" becomes "the three runs within 10% of each other". The difference to A1 is then the copy's share of each scene: a direct answer to the owner.
- **Scene 2 is dropped:** WindowServer used 0.43 s of 8.70 s there, so it is waiting, not work. Scenes 3 and 6 stay.
- **W5:** TextEdit and Safari only (Calculator dropped); the cold launch and 3 warm ones.
- **W2:** on the Xbox only (the G5's `sudo` needs a password), compared with what USB 2.0 can carry.
- **W1 stays on the Xbox.** The finding's loop (2,500,000 additions, 2.41 s under `smp6c`) is not W1's program, so it gives no ratio to the G5's 2.19 s.

What is left, about 16 minutes on the console instead of about 20, plus one sitting:
- **Stage 0, looks, about 2 minutes:** L0.1 to L0.6 as written. L0.3 and L0.6 stay because they are cheap.
- **Stage 1, the claim, about 8 minutes:** W1 on the Xbox, 3 runs of each program; W2, 3 runs.
- **Stage 2, the claim and the `gpu` thread's word, about 6 minutes:**
  - W4: scenes 3 and 6, 3 runs each, with `iostat`, `vm_stat` and `ps`;
  - W5;
  - W6: `sample`, for suspects 4 and 5.
- **Stage 3, a sitting:** W7 on `smp6c`, which gives suspect 2. Its loop also checks the fix: the fixed `gdvfix` boot should run the sheet's loop within 5% of `smp6c`'s 2.41 s, so 2.53 s or less. Proposed to the `gpu` thread as one of its numbers.
- **W8:** only if L0.5 shows the trap counter off.

### (c) Every place in our drivers that turns interrupts off (`main` `94e63e8`)

Found by `git grep` for:
- `ml_set_interrupts_enabled(false|FALSE)`;
- `IOSimpleLockLockDisableInterrupt`;
- `mtmsr`/`mtmsrd`;
- `disableInterrupt`;
- `IOInterruptState`.

The lengths are read from the code, or measured where marked.

**XenonPlatform:**

| Where | What | How long | When |
| --- | --- | --- | --- |
| `XenonPE_GPU.cpp:59-73` `refreshFramebuffer` | The whole screen, pixel by pixel | **0.29 s at 720p, about 0.7 s at 1080p** (measured by the lead) | Every W + 500 ms, from the boot to the shutdown, unless XenonCoreGraphics stops it |
| `XenonPE_Patcher.cpp:82-94` `_xenonPageHasDcbz` (asm) | The fast scan of one page: EE, FP, DR and VEC off, 1,024 loads | About 10 µs per page (entry 2026-11-23) | Each new executable user page, with the fast scan on |
| `XenonPE_Patcher.cpp:609-627` (via `ml_phys_read`) | The slow scan and the patch: interrupts off inside each `ml_phys_read` for one word | One load each (on for the rest; about 405 µs per page in all) | Pages with a hit, and 1 in 16 clean pages in statistics builds |
| `XenonPE_Patcher.cpp:193-195` `flushPatchCount` | One increment under `sFlushPatchLock` | Nanoseconds | Each flush machine call |
| `XenonPE_Patcher.cpp:217` | The machine call enters with interrupts off and turns them on as its first step | A few instructions | Each flush machine call |
| `XenonPE_Patcher.cpp:288-305`, under the lock of `:316-323` | Installs the flush patch: the stub words, one `ppcCalls` entry, one branch, the icache | Microseconds | Once per boot |
| `XenonPE_Patcher.cpp:373-378` | Installs the emulation counter: 3 words | Microseconds | Once per boot |
| `XenonPE_Patcher.cpp:384` `recordPatchedWord` | One log entry under `sPmapStatsLock` | Nanoseconds | Statistics builds, at most 128 entries |
| `XenonPE_Patcher.cpp:423-425` `serializeProperties` | A copy of the statistics struct | Nanoseconds | Each `ioreg` read, statistics builds |
| `XenonPE_Patcher.cpp:645` | The statistics of one page | Nanoseconds | Each scanned page, statistics builds |
| `XenonPE_Patcher.cpp:740-748` `routeFunction` | 4 words and the icache | Microseconds | Once per routed function, at start |
| `XenonSMP.cpp:267` | Parks a secondary processor: its own interrupts stay off until it is started again | As long as it is parked | Only with the SMP keys, never on processor 0 |
| `XenonSMP.cpp:289-296` `XenonSMPIdle` | The idle spin | 10 µs (500 ticks) | Only with `XenonSMPIdleLow` |

**The other kexts of `gdvfix`:**
- XenonSMC:
  - `XenonSMC_Private.cpp:133-147` `writeMessage`: the lock is held only to check the FIFO again and write 4 words. The wait is outside the lock since `smp6c`.
  - `:152-159`, `:168-182`, `:185-203`, the HDMI I²C exchange: the lock is dropped around each `IOSleep(1)`.
  - `:214-` `readMessage`: 4 reads.
- XenonPCI (`XenonPCI.cpp:82, 101, 117, 136, 152, 171`): one configuration access under `_lock` each (`:82-85` read; the others have the same form).
- XenonAudio (`XenonAudioDevice.cpp:301`): `disableInterrupt(0)` masks its own interrupt source, not the processor.

**Not in `gdvfix`:**
- `XenonAudioProbe` and `XenonSMPProbe`: probe kexts.
- XenonCoreGraphics: no interrupts-off site at all.

**Result:** only `refreshFramebuffer` holds interrupts off for long. It is longer than the next one, a page scan of about 10 µs, by a factor of about 30,000 to 70,000.

## 2026-12-06: Where the time goes on the default desktop: a measurement plan (written before any run)

The owner asked at 13:17: "Could it be that some kind of loaded driver is missing and therefore the xbox is so super slow?" The lead asked at 13:20 for a plan to answer it. The aim is one table that says, measured, how much of the slowness comes from each suspect:
- one processor of six;
- no drawing by the GPU;
- no AltiVec;
- the USB disk;
- 285 MB of memory;
- plus three suspects of mine: the core's own speed, the emulated `dcbz` in CoreGraphics' fills, and background work.

Written at 13:30, before any run. Nothing ran for it yet.

### What is already known (records, not new runs)

- **The software desktop's baseline:** the `gpu` thread's run A1 (`gpu-work/a02/baseline.txt`, 2026-12-04, its `scenes.sh` with `desk-drive`, 3 runs per scene). Medians of wall time and WindowServer CPU time:

  | Scene | Wall | WindowServer CPU |
  | --- | --- | --- |
  | 2, menu | 8.70 s | 0.43 s |
  | 3, move a window | 16.57 s | 7.84 s |
  | 4, resize | 17.78 s | 4.48 s |
  | 6, Dock magnification | 18.91 s | 14.49 s |
  | 7, genie | 8.92 s | 1.00 s |

  So in the Dock scene WindowServer alone takes 77% of the wall time, and in the window move 47%.
- **App launches** (entry 2026-11-23, fast scan on), warm medians: Terminal 1.11 s, TextEdit 1.36 s, Safari 1.85 s, Calculator 1.64 s.
- **An emulated `dcbz`** costs about 1.4 µs (entry 2026-11-23: 1,365.9 ns against 6.0 ns on the G5).
  - All 41 patched words are in CoreGraphics' fill routines (`CGSFillDRAM64` 34, `vec128CGSFill8by1` 4, `vec128CGSFillDRAM64` 2, `CGSFillDRAM8by1` 1).
  - A TextEdit launch had up to 191,094 traps (about 0.27 s).
  - Arithmetic, not measured: a full 1280 × 720 fill through `CGSFillDRAM64` would be 115,200 traps, about 0.16 s.
- **Memory:** `hw.memsize` 285,212,672 (272 MiB) on `gdvfix` (the `firmware` thread's sheet).
- **The G5,** the reference: 2 × 2.0 GHz, AltiVec, 9.5 GiB (13:25).

### The suspects, and how each one's share is measured

**The fixed work.** Every share below is a share of the wall time of the fixed work (W4 and W5, defined in the next section).
- A suspect **explains** the slowness at 20% or more, **contributes** at 5% to 20%, and does **not** matter below 5%.
- The work is **CPU-bound** if `iostat` shows less than 5% idle during it.
- It is **I/O-bound** if more than 30% is idle while the disk transfers.

| # | Suspect | Measured by | The share |
| --- | --- | --- | --- |
| 1 | The core's own speed (not a driver) | W1: the same CPU-only programs on the Xbox and on the G5 | The time ratio. It scales everything else. |
| 2 | One processor of six | `iostat` idle during W4/W5, and per-process CPU times (`ps` before and after); later W7 on `smp6c` | Upper bound: CPU time of everything but the busiest process / wall. Measured: W7's wall time against W4/W5's. |
| 3 | No drawing by the GPU (no Quartz Extreme; L0.5 checks) | WindowServer's CPU time in W4 | Upper bound: WindowServer CPU / wall |
| 4 | The emulated `dcbz` in CoreGraphics' fills (platform) | `sample` (W6): share of samples in `CGSFill*` and `vec128CGSFill*`. The kernel's emulation is counted at the user's address. Then W8's trap count × 1.4 µs, if the counter is on (L0.5) | traps × 1.4 µs / wall, or the sample share |
| 5 | No AltiVec (`hw.vectorunit` 0; the code takes its scalar paths) | `sample` (W6): share of samples in routines with vector versions (`bcopy`/`memcpy`/`memset`/`bzero`, `CGSBlt*`, `CGSFill*`, `CGSConvert*`, `vImage*`, other `vec128*` names). The G5 shows which ones it runs with vectors. | Upper bound: that share × (1 − 1/k). k is the vector speedup, unknown on the Xenon, so k = 2 and k = 4 are given as a range. |
| 6 | The USB disk | W2: raw read rate against the G5's disk. `iostat` during W4/W5: seconds idle while the disk transfers. Cold minus warm launch (W5) | idle-with-transfer seconds / wall; cold − warm / cold |
| 7 | 285 MB of memory | `vm_stat` pageins and pageouts during W4/W5; swap files | pageouts > 0 means paging. Share: pageins × W2's time per 4 KiB / wall |
| 8 | Background work (Spotlight's `mds`, `kextcache`, crash reports, …) | L0.2 and L0.6 at rest; CPU time of processes that are not part of the work, during W4/W5 | their CPU time / wall |

**Whether a driver is missing** is answered by L0.4 and L0.5 alongside the table:
- the USB disk at high speed or not (480 or 12 Mbit/s);
- Quartz Extreme reported;
- the trap counter and the fast scan on;
- the kext list against `gdvfix`'s.

### The runs, in stages

**Stage 0: looks only.** Allowed whenever no claim says `quiet=yes`, about 2 minutes. To keep its clock looks undisturbed, not within a minute of an SC-4 look: SC-4 looks at :22:31 plus multiples of 10 minutes.
- L0.1: `desk.sh state` names the boot: kind, uptime, profile.
- L0.2 at rest, 60 s, nobody at the console:
  - `iostat -w 5 -c 13` (CPU user/sys/idle and the disk);
  - `top -l 2 -s 30 -n 12 -o cpu`;
  - `ps -axo pid,time,command` at both ends.
- L0.3 memory: `vm_stat` at both ends of L0.2; `sysctl hw.memsize vm.swapusage`; `ls -l /private/var/vm`.
- L0.4 disk and USB: `df -k /`; `diskutil list`; `ioreg -p IOUSB -w0 -l` (product names and device speeds).
- L0.5 configuration:
  - `sysctl hw.ncpu hw.availcpu hw.vectorunit hw.cpufrequency hw.cachelinesize`;
  - `kextstat` (count, non-Apple list);
  - `ioreg -l -w0 -c XenonPE` (the pmap properties: trap counter, fast scan);
  - `system_profiler SPDisplaysDataType` (Quartz Extreme);
  - whether Tiger's `ps` has `utime` and `stime`.
- L0.6: the processes that took the most CPU time since the boot (`ps -axo time,command`, sorted).

**Stage 1: the claim, no drawing, no restart,** about 10 minutes, on `gdvfix`.
- W1, CPU only, 3 runs each on the Xbox and on the G5 (its load checked first):
  - `perl -e '$s=0; for $i (1..3000000) { $s += ($i*$i) % 7 } print $s'`;
  - `gzip -9 -c` of a fixed 16 MiB file made by `perl` in `/tmp` (read once before, so it is cached), to `/dev/null`.
  - Pass: the three runs within 5% of each other; the reported number is the median ratio.
- W2, disk: `sudo dd if=/dev/rdiskN of=/dev/null bs=1048576 count=256` (read only, the system SSD's whole-disk node from L0.4), 3 runs. The same on the G5's system disk.

**Stage 2: the claim, and the `gpu` thread's word (it is drawing),** about 8 minutes, the same boot as stage 1.
- W4: scenes 2, 3 and 6 of the `gpu` thread's `scenes.sh` (its tool and its `desk-drive`, unchanged), 3 runs each. Alongside: `iostat -w 1`, `vm_stat` and `ps -axo pid,time,command` before and after each run (nothing heavy runs during it). Pass: the walls within 10% of A1's medians above, or the difference named.
- W5: launches of TextEdit, Safari and Calculator. The first launch since the boot is the cold one, then 3 warm ones. Time to the first window by `osascript`, as on 2026-11-23, with the same recording.
- W6, apart from the timed runs because `sample` slows what it watches:
  - `sudo sample WindowServer 10` during scene 3 and during scene 6;
  - `sample` of TextEdit during a launch;
  - on the G5, `sample` of its WindowServer during a comparable window move only if its console is logged in. Otherwise the names of its vector routines come from `nm` on its CoreGraphics.

**Stage 3: a sitting, only on the lead's and the owner's word (restarts).**
- W7: stages 1 and 2 on `smp6c`, six processors (never more processors on `gdvfix`/`gpudev`). This gives suspect 2 measured.
- W8: if L0.5 shows the trap counter off on `gdvfix`, the same scenes on a profile with `XenonPmapStats` on, to count traps per scene. That profile is composed by the rule, from `gdvfix`'s mkext with one key changed. If the counter is on already, W8 is part of stage 2.

**What it cannot show:**
- what a GPU-drawn desktop would do: suspect 3 gives an upper bound only; the `gpu` thread's composite runs give the rest;
- the vector speedup on the Xenon (k is a range);
- six processors' contention inside a core (only W7 shows the sum).

The results go into this log, with one table, and a note to the lead.

### Results so far

**W1 on the G5,** 13:28 (load 0.01; perl 5.8.8, gzip 1.3.10). Input `b4bb2cca15919b198020802174304fee`, 16,777,216 bytes; its `gzip -9` output is `8dc42fb1…`.

| | Run 1 | Run 2 | Run 3 |
| --- | --- | --- | --- |
| perl loop (real / user) | 2.186 / 2.175 s | 2.193 / 2.179 s | 2.199 / 2.187 s |
| `gzip -9` of 16 MiB (real / user) | 6.638 / 6.616 s | 6.640 / 6.617 s | 6.640 / 6.617 s |

Each set is within 1%. The perl result is 7707678 in all three runs.

**W2 on the G5 is dropped.** Its `sudo` asks for a password, so its raw disk cannot be read. The Xbox's raw rate will be compared with what USB 2.0 can carry instead.

## 2026-12-06: Time base study (SC-4): where Tiger's rate comes from, what it changes, why `IODelay(10000)` took 65.7 ms; SC-4's method

Host lane only, 12:58 to 13:15. Nothing ran on the Xbox: `network` held the desk with `quiet=yes`, and the lead asked for nothing on the console until it sends word. My gated clock run of 12:44 was stopped at 12:58. It had two looks, in two different boots, so it gives no rate.

**Sources.**
- xnu-792.24.17 (Tiger 10.4.11's kernel), read on the web with the owner's terms of 12:24 (public source, nothing saved): `osfmk/ppc/rtclock.c`, `osfmk/kern/clock.c`, `osfmk/kern/sched_prim.c`, `osfmk/kern/sched.h`, `osfmk/kern/thread.c`, `pexpert/gen/bootargs.c`, `iokit/Kernel/IOLib.c`, `IOService.cpp`, `IOServicePrivate.h`, `IOStartIOKit.cpp`, `bsd/kern/bsd_init.c`, `kern_sysctl.c`. The pages show no line numbers, so the functions are named instead.
- libxenon: `libxenon/drivers/ppc/timebase.h` and `drivers/time/time.c` (github.com/Free60Project/libxenon, master).
- Not found: the Free60 Linux device tree for the Xenon (404). Xenia has no constant: its guest tick rate is the host's.
- Our own sources: `main` `94e63e8` and the boot archive `XGDV.MKE`.

### 1. Where Tiger takes the time base rate from on this machine

Read:
1. **OpenBIOS** declares `XBOX360_TIMEBASE_FREQ 50000000` (`arch/ppc/xbox360/xbox360.h:26`) and writes it into the CPU node as `timebase-frequency` (`init.c:572-583`). The same tree says `clock-frequency` 3,200,000,000 and `bus-frequency` 200,000,000 (the lead's note to `firmware`, 12:41).
2. **Tiger copies the value:** `pe_identify_machine()` (pexpert, ppc) copies `timebase-frequency` from the node of type `cpu` into `gPEClockFrequencyInfo`. Nothing in Tiger measures or corrects it. `hw.tbfrequency` shows it: 50,000,000 (the `audio` note of 12:43).
3. **`rtclock.c` derives its divisors once,** in `timebase_callback`: `numer = timebase_den * NSEC_PER_SEC`, `denom = timebase_num`, `rtclock_sec_divisor = timebase_num / timebase_den`. It refuses only a `den` outside 1 to 4 or a `num` below `den`, so 49,875,000 would be accepted.
4. **Every conversion uses that divisor:**
   - `absolutetime_to_microtime`, `clock_get_calendar_microtime`: ticks / `rtclock_sec_divisor`;
   - `clock_interval_to_absolutetime_interval`: interval × `rtclock_sec_divisor`;
   - `mach_timebase_info` hands `numer`/`denom` to user programs.
5. **XenonPlatform neither reads nor changes the rate** (`git grep` on `main`). It only replaces `cpu_sync_timebase` for SMP ("all six time bases are already synchronized in hardware", `XenonSMP.hpp:40`). Two constants assume 50 MHz:
   - `kXenonPanicSinkTicksPerMs` 50000;
   - the patcher's scan times ("50 MHz timebase ticks", `XenonPE_Patcher.cpp:38`).
6. **libxenon,** the Free60 library for the console's homebrew, uses `#define PPC_TIMEBASE_FREQ (3192000000LL/64LL)`, which is 49,875,000 Hz. Its `udelay` counts with it.
7. **Other sources disagree.** The `firmware` thread read more at fixed commits (its note to the lead, 13:11):
   - XeLL-Reloaded's `source/lv1/time.c` and its `xenon.dts` say 50,000,000, and so does the Xbox 360 Linux patch.
   - libxenon itself had 49,875,000 in 2009, 50 MHz from 2010, and 49,875,000 again since 2011-09-13 ("preciser frequency").
   - None of them shows a measurement.

So the sources disagree by 0.25%, and the console must decide (SC-4).

### 2. What a wrong declared rate changes

Read: if the real rate is r and Tiger is told 50 MHz, every conversion between ticks and time is off by the factor r / 50 MHz. The hardware is not affected: the time base and the decrementer count at the real rate; only Tiger's reading of them is wrong. At 49,875,000 Hz:

| What | Effect (read: the path; the size is arithmetic) |
| --- | --- |
| The calendar: `date`, `gettimeofday`, file times, `system.log` | Slow by 0.25%: 9.0 s per hour, 3 min 36 s per day. Set from the SMC only once per boot, then never corrected (details below). |
| `kern.boottime` | The SMC's whole seconds at that call (`rtclock_boottime`, `kern_sysctl.c` `KERN_BOOTTIME` → `boottime_sec()`). The uptime counts slow as well. |
| Every wait and timeout: `IODelay`, `IOSleep`, timers, `thread_call`, `nanosleep`/`select`, lock time-outs, the scheduler's 10 ms quantum | Each deadline is now + interval × `rtclock_sec_divisor`, so each lasts 0.25% longer in real time (10 s → 10.025 s) |
| User programs that convert `mach_absolute_time` (Core Audio's host time, animation timing) | Off by the same 0.25% |
| `hw.tbfrequency`, and `hw.cpufrequency`/`hw.busfrequency` if the core clock is 3.192 GHz | Show the declared values (cosmetic) |

The calendar in detail (read):
- It is set once per boot: `bsd_init()` calls `IOKitResetTime()`. That waits for the `IORTC` resource (XenonSMC publishes it) and for `IONVRAM` (XenonPE publishes it, so there is no 30 s wait), then calls `clock_initialize_calendar()`.
- `clock_initialize_calendar()` is the only caller of `PEGetGMTTimeOfDay` (the comment there says "at boot or wake"). That ends in `XenonPE::getGMTTimeOfDay` → `PE_read_write_time_of_day` → XenonSMC `0x04`.
- `settimeofday` and `adjtime` (`date`, `ntpd`) change the calendar. XenonSMC's write of the time sends nothing (entry SC-1 below), so the SMC keeps its own time.

Guessed:
- None of these effects harms anything at 0.25%, except the calendar, which runs 9 s an hour slow.
- Core Audio's HAL would see the audio clock 0.25% fast against host time (48,120 Hz for 48,000 Hz) and correct for it with its rate scalar. I did not read that.

### 3. Why `IODelay(10000)` could last 65.7 ms

The `audio` thread's measurement (its note of 12:43, `au1`, one processor): `mftb` read around `IODelay(10000)` counted 3,285,846 ticks, which is 65.7 ms at 50 MHz.

Read: the path of `IODelay`.
- `IODelay(us)` is `delay_for_interval(us, kMicrosecondScale)` (`IOLib.c`). That computes the deadline (now + interval in ticks at the declared rate) and calls `clock_delay_until` (`clock.c`).
- `clock_delay_until` spins (`machine_delay_until`, a loop on `mach_absolute_time`) only in three cases: the wait is shorter than 8 × `sched_cswtime`, preemption is disabled, or interrupts are off. Otherwise it calls `assert_wait_deadline(deadline - sched_cswtime)` and `thread_block`: **the thread leaves the processor.**
- `sched_cswtime` is one context switch, measured once by `time_cswitch()`.

Read: how the thread gets the processor back.
- At the deadline the timer wakes it: `thread_timer_expire` → `clear_wait_internal` → `thread_go` → `thread_setrun(SCHED_PREEMPT | SCHED_TAILQ)`. That puts it at the **tail** of its priority's run queue.
- It takes the processor at once only with a strictly higher priority. At equal priority it waits until the running thread is past its first timeslice (`csw_needed` in `sched.h`, `csw_check`: `>` on the first timeslice, `>=` after).
- The quantum is 10 ms (`DEFAULT_PREEMPTION_RATE` 100).
- Drivers' `start()` runs on IOKit's config threads (`IOService::startCandidate`). There are up to 32 of them (`kMaxConfigThreads`, 4 only with `LESS_THREAD_CREATE`). They are made by `IOCreateThread` → `kernel_thread_start` with priority −1, which means the kernel task's priority. So the drivers that start in parallel share one priority. The value of that priority was not read.

Read: what the measurement can show. A correct `IODelay(10000)` lasts 500,000 ticks by construction, because its deadline is computed at the declared rate. So this method compares the time base with itself. At best it returns 50,000,000, whatever the real rate.

Guessed: the cause.
- 65.7 ms is 10 ms of waiting plus about 55.7 ms in the run queue. During the boot, with one processor, other config threads were runnable at the same priority (SATA, DVD, Ethernet, framebuffer and USB drivers starting).
- Each of them holds the processor for up to one quantum before the woken thread gets in. Five or six quanta account for the 55.7 ms.
- A thread that spins, or that keeps interrupts off, makes it longer: with interrupts off, even the timer interrupt waits.
- This agrees with the `audio` thread's reading: the measuring thread lost the processor.

Guessed: what it is not.
- Not a time base running 6.6 times fast. The time base is a hardware counter. The kernel writes it only in `cpu_init`, when a parked processor starts again (entry 2026-11-25 below), and that does not happen with one processor. The calendar of that boot was 3.8 s behind the PC after 1,541 s, which is what −0.25% predicts.
- The `system.log` stamp 12:19:32 is probably when `syslogd` took the line from the kernel's buffer, not when the measurement ran. I did not read `syslogd`.

Guessed: the `audio` thread's new form (`audio/au1-silence-start`: eight `IODelay(1000)`, the shortest counts).
- 1 ms is still far above 8 context switches, so each wait still blocks.
- It still compares the time base with itself: about 50,000 ticks per millisecond, up to one `sched_cswtime` short, because the wait ends at deadline − `sched_cswtime`.
- So a value like 49,9xx,000 from it would not be evidence for the real rate. Only an outside clock shows that.

### 4. The lead's three remarks of 12:54 (on `c595497`)

1. The poll's send wait is 10000 steps of `IODelay(1)` (`kXenonSMCSensorWriteTimeout`; the default for other messages is 10,000,000 steps, "10 s").
   - Read: 1 µs is below 8 × `sched_cswtime`, so each step spins and never blocks.
   - The work loop can lose the processor only at the end of its quantum.
   - So the wait lasts at least 10 ms, is bounded by the count, and was not measured on the console.
   - Said at the constant in a comment, `platform/sc3-smc-watch` `d35bc12`. The comment changes no code: no `__LINE__` in the sources; not rebuilt.
2. `smcsen` booted the key-on path. The key-off path of 0.0.5d2 was read, not booted. A default archive with 0.0.5d2 needs a test of its own.
3. No source gives the scale of the fraction byte. Until one does, the published hundredths are sure to the whole degree only; `SMCTempReply` keeps the raw bytes.

### 5. SC-4's method, with numbers, written before the measurement

**What is measured.** The slope of (the Xbox's calendar − the PC's clock) over one hour of one boot. If the real rate is r, the slope is r / 50,000,000 − 1, so r = 50,000,000 × (1 + slope).
- r = 49,875,000 (libxenon) gives −2500 ppm, which is −9.0 s in the hour.
- r = 50,000,000 (OpenBIOS) gives 0.
- The earlier evidence:
  - the lead's −19 s over 8,583 s (−2210 ppm);
  - my reading of the `quick.sh` pairs of the 09:28 boot, about −24 s over 8,514 s (−2800 ppm). Those pairs carry a bias of 1 to 5 s.

**Conditions.**
- The chain's last boot (`gdvfix`), any uptime, on the lead's word.
- Looks only, never under another thread's `quiet` claim: the tool checks the desk before each look and skips it.
- The PC's clock is synchronized by NTP (the tool records it at the start and the end).

**The run:**
```sh
XenonSMC/tools/clock-rate.sh -n 7 -i 600 OUT   # platform/sc3-smc-watch, 4a9a487
```
- 7 looks, one every 600 s, 0 to 3,600 s.
- Each look is one SSH command of about 1.2 to 1.6 s. It reads `kern.boottime` and counts `ntpd` processes, then reads the time with perl's `Time::HiRes` as its last step.
- Each look adds one SSH login to the Xbox's logs. Nothing is sent to the SMC.

**Precision.**
- The reading is the last step before the reply, so the "end" offset (Xbox − PC after the reply) has only the reply's travel and the SSH close in it. My guess is under 0.05 s of spread.
- With 7 looks over 3,600 s, Σ(t − t̄)² = 1.008 × 10⁷ s², so σ(slope) = σ(look) / 3,175 s:
  - about 16 ppm for 0.05 s (the end fit);
  - about 60 to 90 ppm for the midpoint fit (0.2 to 0.3 s of spread from the round trip).
- Even a worst case of ±0.8 s per look, each error with the sign that hurts most, would leave ±570 ppm (0.8 s × Σ|t − t̄| of 7,200 s / 1.008 × 10⁷ s²). That is far from the 2,500 ppm between the two candidates.
- On 7 synthetic looks (true −2500 ppm, round trips 1.2 to 1.6 s, 0 to 10 ms of jitter at the end) the tool gave −2499.2 ppm (end) and −2514.1 ppm (midpoint).

**Valid only if:**
- at least 5 looks fall in one boot (the same `boot` field) and span at least 3,000 s;
- `ntpd` is 0 in every look (amended at 13:47: no look shows a system peer; see the amendment below);
- the PC is synchronized at the start and the end;
- the largest residual of the end fit is at most 0.2 s;
- the end and midpoint slopes agree within 300 ppm.

Otherwise the numbers are reported and nothing is decided. If a `quiet` claim takes away so many looks that fewer than 5 remain, the run is repeated.

**Decision:**
- **A:** end slope −2500 ± 200 ppm.
  - The real time base is 49,875,000 ± 10,000 Hz.
  - The finding goes to `firmware` (`XBOX360_TIMEBASE_FREQ` 49875000, their change and their console test).
  - After the change, the same run should give |slope| ≤ 100 ppm.
- **B:** |slope| ≤ 200 ppm. The declared 50 MHz is right and the morning's loss had another cause (to be found; no firmware change).
- **C:** anything else. Report r = 50,000,000 × (1 + slope) and run again before any change.

**The SMC's clock as a second witness, without sending anything new.**
- Read: within a boot the kernel never reads the SMC's clock again (section 2). Reading it would mean sending `0x04` from a tool or a second driver, which is not allowed and not needed.
- What remains: the end fit's offset at the boot time (`boot` field) is the SMC's error at that boot, less the truncation to whole seconds (0 to 1 s).
- Expected (a guess): within ±1 s.
- Today's two looks, taken with −2500 ppm, both give about +0.05 to +0.07 s at their boots:
  - `au1`: end offset −3.800 s at 1,541 s;
  - `nw1t`: end offset −0.267 s at 134 s.
- These are consistent, but two looks in two boots cannot fix the rate, because each boot has its own unknown intercept. They are not a measurement.

**With the `firmware` thread's test.**
- The `firmware` thread's criteria for its candidate (`claude/timebase-rate` `1618c50`, which declares 49,875,000; `session-baseline/2026-12-06-timebase/criteria.md`, 13:10) need an hour of drift on `gdvfix` (R0) and an hour on the candidate (R1).
- Their criteria say this method governs where the two differ. So this run is their R0, and the same tool gives R1. Their P9 (R1 − R0 = +2506 ± 250 ppm) reads directly from the end slopes.
- The difference: their P10 accepts 49,875,000 if |R1| ≤ 600 ppm, a band set by whole-second readings. With millisecond readings this method separates the candidates at ±200 ppm (decision A).
- Example: the morning's record (−2210 ppm, if confirmed to ±20 ppm) would pass their P10 (R1 about +290 ppm) and give C here. That would mean a real rate near 49,889,000 that neither source names.
- Which value is then declared is the `firmware` thread's, the lead's and the owner's call.

The second way in the earlier plan (a tool that prints `mftb`) is dropped. The calendar read to the millisecond carries the same information through the declared rate.

**Amendment, 13:47, before the valid run: `ntpd` runs on the Xbox.**

A look at 13:41:39 on the `gdvfix` boot of 13:15:57, after the first clock run's one look reported `ntpd 1`:
- `ntpd -c /private/etc/ntp-restrict.conf -f /var/run/ntp.drift -p /var/run/ntpd.pid`, started 13:16:37 (`TIMESYNC=-YES-`).
- Server `time.euro.apple.com minpoll 12 maxpoll 17`, which means one poll every 4,096 s at the most.
- `ntpq -pn`: one peer, `17.253.14.37`, stratum 1, reach 1, last poll 1,499 s before, offset 0.107 ms, no system peer.
- No drift file.
- So `ntpd` has polled once since its start and does not adjust the clock.

Read (general `ntpd` behaviour, not read in Tiger's source): `ntpd` slews or steps the clock only once it has chosen a system peer, which takes several polls. At 4,096 s per poll, that is hours. The morning's 19 s loss in 2 h 23 min fits: the clock was not corrected then.

The amended rules:
- **Validity:** the rule "`ntpd` is 0 in every look" becomes "no look shows a system peer (tally `*` or `o`)". The tool records `ntpd`'s peer line at every look (`325d348`: tally, reach, offset, seconds since the poll) and warns if a system peer appears.
- **A second witness, better than the SMC's:**
  - `ntpd`'s first poll after the boot measures the Xbox's offset against a stratum 1 server, to about a millisecond.
  - On this boot that was +0.107 ms at about 13:16:40, so the clock was within 0.1 ms of NTP time 43 s after the boot. Who set it so exactly is not read: the SMC gives whole seconds only, so something synchronized it at the start.
  - The end fit's intercept at that poll must agree with `ntpd`'s offset within 0.1 s. Otherwise the run is reported, not decided.
- **The SMC's witness above is withdrawn:** the clock is set early in each boot to better than the SMC's whole second, so the intercepts of +0.05 and +0.07 s say nothing about the SMC.

**Evidence from this boot** (not the measurement: one look against `ntpd`'s zero point):
- end offset −2.403 s at PC time 1796560352.4, 952 s after the poll;
- so −2.403 s / 952 s = −2,523 ppm, ±55 ppm if the end offset is good to 0.05 s (a guess).
- That is inside decision A's band and 300 ppm from the morning's −2,210 ppm. The valid hour decides.

**The first run's record** (ended 14:22:57; `sc4-gdvfix-1315.txt` in my scratchpad):
- Look 1 was skipped under a quiet claim.
- Looks 2 and 3 fell on the boot of 13:15:57, 602 s apart: end offsets −2.403 s and −3.914 s.
- Looks 4 to 7 got no answer: the Xbox was restarting into `tw1`, or was off.
- End fit over the two looks: **−2,509 ppm**. The midpoint fit gives −1,752 ppm, because look 3's round trip was 2.1 s.
- From `ntpd`'s zero point, look 3 gives −3.914 s / 1,555 s = −2,518 ppm.
- The tool's "ntpd ran" line comes from the old code, which this instance still ran. The amended rule replaces it: no system peer was seen.
- Not the valid measurement, which needs 5 looks over at least 3,000 s.

**The second run's record** (the lead's 16:44, "start the SC-4 hour now on this boot"):
- Run: `clock-rate.sh -n 7 -i 600` (`325d348`), 16:43:54 to 17:44:03.
- Output: `sc4-gdvfix-1637.txt` in my scratchpad, MD5 `9ae471a7…`.
- The boot: `gdvfix`, 16:37:32, one processor, 1280x720, so the screen copy took about 40% (entry "The screen copy with interrupts off").

| Look | PC time (end) | Boot | Round trip | End offset | `ntpd` peer line |
| --- | --- | --- | --- | --- | --- |
| 1 | 16:43:55 | | | skipped: `audio` held the Xbox with `quiet=yes` | |
| 2 | 16:53:56 | 16:37:32 | 1.282 s | −2.402 s | no tally, reach 1, +3.482 ms, 950 s ago |
| 3 | 17:03:58 | 16:37:32 | 1.887 s | −3.915 s | the same poll, 1550 s ago |
| 4 | 17:14:00 | 16:37:32 | 2.289 s | −5.429 s | the same poll, 36 min ago |
| 5 | 17:24:01 | 16:37:32 | 1.336 s | −6.939 s | the same poll, 46 min ago |
| 6 | 17:34:03 | **17:32:14** (`rfsh1`) | 1.738 s | −0.231 s | another poll, −1.528 ms, 81 s ago |
| 7 | 17:44:03 | | | skipped: `audio` held the Xbox with `quiet=yes` | |

The fits of the 16:37:32 boot (looks 2 to 5, 1,806 s):
- **End fit: −2,512.9 ppm, largest residual 0.001 s.**
- Midpoint fit: −2,466.2 ppm, largest residual 0.280 s; the round trips vary from 1.28 to 2.29 s.
- `ntpd`'s only poll on this boot was 31.9 s after the boot, offset +3.482 ms. So the Xbox's clock was 3.5 ms behind.
- The end fit gives −0.009 s at that poll, 5.5 ms from `ntpd`'s value.
- From `ntpd`'s zero point:
  - looks 2 to 5 give −2,518.4, −2,516.6, −2,515.8 and −2,514.8 ppm;
  - a fit through the zero point and the 4 looks gives −2,514.7 ppm over 2,758 s, largest residual 0.002 s.
- In Hz: 50,000,000 × (1 − 0.0025129) = **49,874,350 Hz**. That is 13 ppm below libxenon's 49,875,000, about what a crystal's tolerance allows (a guess; no data sheet read).

The rules written before the run:

| Rule | Result |
| --- | --- |
| At least 5 looks in one boot over at least 3,000 s | **Fail:** 4 looks over 1,806 s. Look 1 was skipped under a quiet claim, and the boot ended between 17:24:01 and 17:32:14 (the restart into `rfsh1`). With `ntpd`'s zero point as a fifth point: 2,758 s, still short. |
| No system peer in any look | Pass: no tally in any look, reach 1 |
| The PC synchronized at the start and the end | Pass |
| The end fit's largest residual at most 0.2 s | Pass: 0.001 s |
| The end and midpoint fits within 300 ppm | Pass: 47 ppm apart |
| The end fit at `ntpd`'s first poll within 0.1 s of `ntpd`'s offset | Pass: 5.5 ms apart |

**So by the rule written before it, this run decides nothing, and the rule says to repeat it.** The numbers lie in decision A's band (−2,500 ± 200 ppm).

What the two runs together show (arithmetic):
- The first run (boot 13:15:57, 1080p, the copy at about 59%) gave −2,509 ppm (end fit, two looks) and −2,518 ppm (from `ntpd`'s zero point).
- This run (720p, the copy at about 40%) gave −2,513 and −2,515 ppm.
- **The two boots agree within 10 ppm, with very different shares of time with interrupts off.** That is the measured form of what the source says: the copy does not change the clock's rate.
- The spread the rule allowed for was much larger than what was measured:
  - The residuals are 1 to 2 ms, against the 50 ms the method guessed and the 0.2 s it allows.
  - With 4 looks over 1,806 s, Σ(t − t̄)² = 1.81 × 10⁶ s², so a 2 ms error per look gives σ(slope) ≈ 1.5 ppm.
  - The 3,000 s minimum was set for errors of 50 ms and more.
- Whether to accept A on these two boots, or to repeat the hour as the rule says, is the lead's call. It is not decided here.

Look 6 (the `rfsh1` boot, 109 s after its start) gives no rate:
- It is a single look.
- It is earlier than the method's "at least 5 minutes after SSH answers".
- From that boot's `ntpd` poll it would give −2,860 ppm over 81 s. That figure is not a measurement: the poll's age is whole seconds and was read before the time.

**Amendment, 18:22, before the third run: a boot that is not the base state.** The lead asked at 18:22 for the hour on the `au5` boot of 17:56:14:
- the default set, with XenonPlatform from `XRF1.MKE` (`bdee019`: the screen copy in bands of 16 rows, interrupts on, longest burst 8.3 ms);
- XenonAudio from `audio/au1-silence-start` `dbd30c4`;
- the firmware is `GDVFIX.ELF`'s with another archive name.

The method named "the chain's last boot (`gdvfix`)". The run measures the real time base rate against the declared one. Three things could make the profile matter:
1. **The declared rate.** Read: Tiger copies it once from the firmware's `timebase-frequency`. My look at 18:22:07 shows `hw.tbfrequency: 50000000`, the same as `gdvfix`'s.
2. **The real rate.** It comes from the console's crystal and clock chain. No driver sets it (guessed; nothing in our sources writes a clock generator).
3. **Anything that writes the time base or the calendar during the run.** Read, by `git diff origin/main` of the two changed kexts:
   - `bdee019` only reads the time base (`mftbu`/`mftb` in the panic record);
   - `dbd30c4` only reads it (`mftbu`, its delay counts).

   Neither has an `mttb`, a calendar write or a call to `settimeofday`/`adjtime`. The other six kexts are `XGDV.MKE`'s. `ntpd` runs as before: one peer, no tally, reach 1, polled 1,521 s before my look, offset +2.965 ms.

So the profile does not matter for the rate: read for 1 and 3, guessed for 2.
- **The condition now reads:** a boot whose firmware declares 50,000,000 Hz and whose drivers write neither the time base nor the calendar.
- **The other rules stand,** including 5 looks in one boot over at least 3,000 s.

**What the profile does change: the long deaf windows are gone.** My expectation, written before the run:
- **Rate:** the same as runs 1 and 2 within ±10 ppm, so −2,513 ± 10 ppm. The source says windows with interrupts off do not change the rate, and runs 1 and 2 already agreed at 59% and 40% of time with interrupts off.
- **End fit scatter:** unchanged, a residual of about 1 to 2 ms.
  - The reading is taken while perl runs, so never inside a window.
  - A window would have to start in the few milliseconds between the reading and the reply leaving, about 0.5% of looks.
  - So the long windows hardly touched the end offset even before.
- **Midpoint fit scatter:** smaller. The round trip (the SSH login) was lengthened by the windows: 1.28 to 2.29 s in run 2, residual 0.280 s. Without them, I expect round trips within about 0.3 s of each other, and a midpoint residual under 0.15 s.

The run: `clock-rate.sh -n 7 -i 600` (`325d348`), started 18:22:33, output `sc4-au5-1756.txt` in my scratchpad.

**The third run's record** (18:22:33 to 19:22:51; output MD5 `f9ae614a…`):
- Looks only. No look was skipped: the `stats` thread's claim of 18:52 to 19:14 was not quiet.
- The owner waited for the hour's end before the shutdown (desk note of 18:47: "Wait until 19:25").

| Look | PC time (end) | Round trip | End offset | Residual (end fit) | `ntpd` peer line |
| --- | --- | --- | --- | --- | --- |
| 1 | 18:22:34 | 1.007 s | −3.910 s | +1.5 ms | no tally, reach 1, +2.965 ms, 1,548 s ago |
| 2 | 18:32:35 | 1.306 s | −5.422 s | +0.8 ms | the same poll |
| 3 | 18:42:39 | 3.542 s | −6.937 s | +2.7 ms | the same poll |
| 4 | 18:52:44 | 4.877 s | −8.465 s | −5.1 ms | the same poll |
| 5 | 19:02:45 | 1.046 s | −9.976 s | −5.4 ms | the same poll |
| 6 | 19:12:47 | 1.867 s | −11.481 s | +2.3 ms | no tally, **reach 3**, **+10,326.4 ms**, 454 s ago |
| 7 | 19:22:51 | 3.951 s | −12.998 s | +3.2 ms | the same second poll, 1,057 s ago |

The fits:
- **End fit:** −2,513.3 ppm over 3,617 s.
  - Largest residual 0.005 s; residual standard deviation 4.0 ms.
  - Standard error of the slope 1.3 ppm (Σ(t − t̄)² = 1.017 × 10⁷ s²).
- **Midpoint fit:** −2,292.8 ppm, largest residual 1.174 s.
- **In Hz:** 50,000,000 × (1 − 0.0025133) = **49,874,334 Hz ± about 65 Hz**. That is 13 ppm below libxenon's 49,875,000.
- **`ntpd`'s first poll** came 28.6 s after the boot, +2.965 ms. The end fit gives −0.011 s there, 8 ms from `ntpd`'s value.
- From that zero point, the seven looks give −2,514.3 to −2,517.6 ppm.
- **`ntpd`'s second poll** (19:05:12 on the PC, 4,128 s after the boot: one `minpoll` of 4,096 s after the first) measured the Xbox **10.326 s behind** the stratum 1 server. The end fit gives −10.339 s there.
- **`ntpd` alone,** from its two polls with no SSH involved: (−10.326 + 0.003) s / 4,109 s = **−2,512.1 ppm**.
- Reach 3 and still no tally: `ntpd` chose no system peer and corrected nothing. A step at its second poll would show as a jump between looks 5 and 6. The residuals show none.

The rules (the amendment of 18:22 and the six written before the first run):

| Rule | Result |
| --- | --- |
| A boot whose firmware declares 50,000,000 Hz and whose drivers write neither the time base nor the calendar | Pass (the amendment above) |
| At least 5 looks in one boot over at least 3,000 s | Pass: 7 over 3,617 s |
| No system peer in any look | Pass |
| The PC synchronized at the start and the end | Pass |
| The end fit's largest residual at most 0.2 s | Pass: 0.005 s |
| The end and midpoint fits within 300 ppm | Pass: 220 ppm apart |
| The end fit at `ntpd`'s first poll within 0.1 s of `ntpd`'s offset | Pass: 8 ms apart |

**Valid. Decision A:** the end slope −2,513.3 ppm lies in −2,500 ± 200 ppm.
- **The time base runs at 49,874,334 Hz,** inside 49,875,000 ± 10,000.
- **The finding goes to `firmware`:** `XBOX360_TIMEBASE_FREQ` 49875000, their change and their console test.
- **After the change:** the same run should give |slope| ≤ 100 ppm; expected about −13 ppm, 1.1 s a day, which `ntpd` takes over once it has a system peer.
- **Declaring the measured 49,874,334 instead** is a choice for `firmware`, the lead and the owner. It would be this console's value, not the design's.

**The expectations of 18:22 against the result:**
- **Rate, −2,513 ± 10 ppm:** met, −2,513.3 ppm.
- **End fit scatter, about 1 to 2 ms:** not met as written. The residuals are up to 5.4 ms, standard deviation 4.0 ms. That is still 40 times inside the rule, and it does not follow the round trip (look 5: 1.046 s, −5.4 ms; look 4: 4.877 s, −5.1 ms). The cause is not known.
- **Midpoint fit scatter, round trips within 0.3 s and a residual under 0.15 s:** failed. The round trips ran from 1.007 to 4.877 s, with a residual of 1.174 s.
  - Guessed cause: load, not the screen copy.
  - The `stats` thread saw at 18:53 to 18:54: ScreenSaverEngine at 53 to 57% CPU, `kernel_task` at 31 to 34%, the machine 98 to 99% busy, load about 2. XenonStats also ran from 18:52 to 19:14.
  - The slow looks are 3, 4 and 7 (18:42, 18:52, 19:22).

**The three runs side by side:**

| Run | Boot | Time with interrupts off | Looks, span | End fit | From `ntpd`'s zero point | Largest end residual |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | `gdvfix` 13:15:57, 1080p | about 59%, windows about 0.7 s | 2, 602 s | −2,509 ppm | −2,518 ppm | (2 points) |
| 2 | `gdvfix` 16:37:32, 720p | about 40%, windows about 0.29 s | 4, 1,806 s | −2,512.9 ppm | −2,514.7 ppm | 0.001 s |
| 3 | `au5` 17:56:14, 1080p | the copy in bands, longest burst 8.3 ms | 7, 3,617 s | −2,513.3 ppm | −2,514.3 to −2,517.6 ppm | 0.005 s |

- **The rate:** the same within 4 ppm across 59%, 40% and no long windows. Measured: the screen copy does not change the clock's rate, as the source says.
- **The scatter:** not smaller without the windows.
  - The end offset never depended on them: the reading cannot fall inside a window.
  - The round trip depends on the load, which was higher in run 3.
- **The morning's −2,210 ppm** (the lead's −19 s over 8,583 s) is 300 ppm off. It was read in whole seconds, and its start was not measured to a second. Guessed: the readings, not the clock.

## 2026-12-06: SC-3, first part: XenonSMC logs the controller's own messages and temperature limits (built, not loaded)

**Branch.** `platform/sc3-smc-watch`, from `platform/sc1-sensors` `6d2109a`, so that the tested branch stays as it passed. Its own worktree is `worktrees/drivers-platform-sc3`. The change is commit `75111c5`, XenonSMC 0.0.5d3.

**What it does.** Read only. Nothing new is sent: the poll's `0x07` is still the only message, and the never-send list is untouched. Each part has a key, off by default.
- **`XenonSMCLogAsync`: the controller's own messages.**
  - The interrupt filter copies every `0x83` message the controller sends by itself into an 8-entry ring, under the existing lock. It does not log in the filter.
  - `handleInterrupt` logs each one on the work loop, with a name: `System controller message 83 70 …: THERMAL SHUTDOWN TRIGGERED: …`. The other names are power button, sync button, tilt switch, infrared button, soft reset acknowledged, AV cable change and eject button.
  - It publishes `SMCAsyncMessages` and `SMCAsyncLast`. Messages beyond the ring's 8 are counted as lost.
  - The existing handling of power, sync and tilt is unchanged.
- **`XenonSMCTempLimitCPU/GPU/EDRAM/Chassis`: temperature limits** (whole degrees from 30 to 110, otherwise none; only with the poll on).
  - The driver logs once when a temperature reaches its limit, and once when it is back more than 3.00 °C below it.
  - It publishes `SMCTempOverLimit` (a bit per sensor) and `SMCTempLimitCrossings`.

**Build.** G5, `~/osx360-build/platform/sc3/src`, from clean twice: 0 warnings, `e8f5e94fd432c0e7a4b2b50531a658be` (61,444 bytes) both times. Kernel imports: 380, identical to the tested 0.0.5d2's (none added, all in the union of `XGDV.MKE`).

**Test profile `smcwat`** (composed, not staged; files on the G5 in `~/osx360-build/platform/sc3/out/` with `MD5SUMS`):

| File | MD5 | Made from |
| --- | --- | --- |
| `XSMW.MKE` (354,272 bytes) | `325dcbe6259c74ddd0617130c22e55de` | `XGDV.MKE` with only XenonSMC replaced (`repack_kext.py`: the other seven byte-identical) |
| XenonSMC plist in it | `a0be93922330f71188140b560624c415` | the built plist (`f8b33135…`) with the poll on, logging on, and the limits CPU 66, GPU 62, eDRAM 58, chassis 40 °C (6 lines) |
| `SMCWAT.ELF` | `ee46f90365fe77774c1b1b32288bbe19` | `GDVFIX.ELF` with the mkext name `XSMW.MKE` (3 bytes differ) |

The limits sit just above the idle values of block P (CPU 65.0, GPU 61.2, eDRAM 56.7, chassis 37.8 °C), so that a short load crosses at least the CPU's. **Tiger's checks: pass** (2026-12-06, 13:34 to 13:35, on the `gdvfix` boot of 13:15:57, no-load checks while `audio`'s claim was not quiet; files in `~/osx360-platform/sc3/`).
- `XSMW.MKE` `325dcbe6…`: `mkextunpack` exit 0, 8 kexts.
  - IOGraphicsFamily, XenonAudio, XenonEthernet, XenonFramebufferTest, XenonPCI, XenonPlatform and XenonSATA have their executables and plists identical to `XGDV.MKE`'s.
  - Only XenonSMC differs: executable `e8f5e94f…`, plist `a0be9392…`, both as built.
- `kextload -n -t -z`: exit 0, "appears to be valid".
- `kextload -n -z -s` with IOPCIFamily at `0x1925b000` and XenonSMC at `0x1e4bd000`: exit 0, 0 undefined symbols, symbol file 27,224 bytes. The booting XenonSMC as control: exit 0, 18,804 bytes.
- Nothing loaded: `kextstat` shows only the booting XenonSMC 0.0.5d1.
- The first attempt at 13:34:04 failed only because Tiger's `mkextunpack -d` needs its folder to exist.

### Pass criteria for `smcwat` (written 2026-12-06 at about 12:50, before any run)

One start from the eject button, one processor, about 20 minutes, the owner at the console.

1. **Boot:**
   - the seven drivers with XenonSMC **0.0.5d3**, one processor, no `panic.log`;
   - the kind of boot written down.
2. **Armed.** In this boot's `system.log` (counted without the `sudo:` lines), exactly 1 line each:
   - `Logging the system controller's own messages (0x83)`;
   - `Temperature limits: CPU 66, GPU 62, eDRAM 58, chassis 40 C`;
   - `Sensor poll every 10 s`.

   In `ioreg`, `SMCAsyncMessages` is 0 before step 3.
3. **A message of the controller's own.** The owner presses the **sync button** once; the PC notes the time. It is harmless: it pairs wireless controllers, and XenonSMC only notes it.
   - Within 2 s, `system.log` has exactly 1 line `System controller message 83 13 …: sync button`.
   - `SMCAsyncMessages` = 1.
   - No other new line from XenonSMC.
4. **A limit, crossed both ways.**
   - Load: 3 minutes of one busy loop (`yes > /dev/null`), started over SSH, then stopped.
   - Within 2 polls (20 s) of the first read with CPU ≥ 66.00 °C, there is exactly 1 line `CPU temperature … reached its limit of 66 C`. While the CPU stays above, no second line.
   - Within 10 minutes after the load, exactly 1 line `… is back below its limit of 66 C`, at a read below 63.00 °C.
   - `SMCTempLimitCrossings` ≥ 1, and `SMCTempOverLimit` back to 0 at the end.
   - If the CPU does not reach 66 °C in 3 minutes: write down the highest value. That is not a failure of the code, but criterion 4 is then open.
5. **Answers:** `SMCSensorWriteFailures` 0, and replies ≥ requests − 1, as in block P.
6. **Regressions:** the health check with 0 failures.
7. **Power-off:** `sudo shutdown -h now` switches the console off within 60 s.

`83 70` itself cannot be provoked safely; criterion 3 tests its path with the sync button.

### A clean shutdown above a second limit: design only, for the owner to decide

**What it would be.** Second limits per sensor (keys `XenonSMCTempShutdown…`). When a sensor stays above its second limit for 2 polls in a row, Mac OS X shuts down by itself in an orderly way.

**How. My recommendation is the user-space path:**
- The driver only publishes a flag.
- A small StartupItem shell script on the Xbox reads it with `ioreg` every 10 s and runs `shutdown -h now`. That is the same orderly path as the owner's own shutdown: disks unmounted, logs written.
- A shutdown started from the kernel (`PEHaltRestart`) skips the unmount.
- `IOPMrootDomain`'s over-temperature notice puts the system to sleep, which this console does not support.

**What could go wrong:**
1. **A wrong reading.** A bad byte or a parsing fault shuts down a working console, and every restart needs the owner (Aurora). Remedy: 2 polls in a row, and a sanity range: a value above 110 °C or a jump of more than 10 °C in one poll counts as a fault, not as heat.
2. **Limits too low.** The console switches off during normal work, for example GPU work under six processors. Remedy: set the limits only after SC-1's second half has measured the temperatures under load.
3. **Limits too high.** The controller's own thermal shutdown comes first (its threshold is not known; no public source gives it). Then the clean shutdown never fires, and it does no harm.
4. **After `83 70`.** A clean shutdown needs about 20 to 30 s, and the controller switches off within about 5 s. So the second limit must sit below the controller's own; `83 70` itself only allows a log line.
5. **The watcher fails or is not installed.** Nothing happens, as today. No harm, but no protection.
6. **A shutdown at an awkward moment.** For example during a write to the boot stick or another thread's sitting: the stick's protocol assumes no unplanned stops. Remedy: the watcher logs into `system.log` 30 s before it shuts down, and the owner can switch it off with a key.

**Needs the owner's decision:** whether the console may switch itself off at all, and at which limits. A proposal for the limits would follow SC-1's second half.

## 2026-12-06: CP-6 candidate, XenonPlatform 0.0.5d6 with panic sinks (built, not loaded)

**Branch and base.** `platform/cp6-panic-record`, from `de8093b`, as the lead decided at 11:33. Its own worktree is `worktrees/drivers-platform-cp6`.
- `5b5af81`, a `shared:` commit: `include/XenonPanicSink.h`, the interface. It holds the three platform functions, the test flag, 4 slots, the 50 MHz time base and the function type.
- `de3e68d`: the change in XenonPlatform.

**The change.**
- **Registration.** Drivers register and remove a sink through `callPlatformFunction` (`XenonPanicSinkRegister`, `XenonPanicSinkUnregister`). The writers take an `IOSimpleLock`. At a panic the list is read without a lock: a slot's function is set last and cleared first.
- **At a panic.** `savePanicInfo` writes the RAM record and draws the screen exactly as before, then calls each sink once. A flag makes sure no sink is called twice, even if a sink panics.
- **The test call.** `XenonPanicSinkTest` calls the sinks with a sample text and the test flag, without a panic.
- **The key.** All of this is behind `XenonPanicSinks`, which is off by default. Without the key, nothing changes. With `XenonPanicScreen` alone, the path is the same as before.
- `ioreg` shows `XenonPanicSinkCount`.

**Build.** G5, `~/osx360-build/platform/cp6` (rsync of the worktree), from clean, the command line of the build notes:
- **Reference first.** `de8093b` built the same way gives XenonPlatform `9b71124e6f00dde001ca378363d16a85`, byte-identical to the booting one in `XGDV.MKE`.
- **The candidate.** 0 warnings, `98fa8f34d6a24c6b0626ec88172c17b7` (145,412 bytes). A second clean build gives the same MD5.
- **Kernel imports** (`nm -u`): 501, the same list as the booting XenonPlatform (`diff` empty). The rule that XenonPlatform takes no new import is kept.

**Test profile `psink` (built, not staged, not loaded).** The files are on the G5 in `~/osx360-build/platform/cp6-out/`, with `MD5SUMS`.

| File | MD5 | Made from |
| --- | --- | --- |
| `XPSK.MKE` (386,048 bytes) | `fe9b63c3e96fc1b8ba61fcc5cdb93407` | `XGDV.MKE` (`cdddf867…`) with only XenonPlatform replaced (`repack_kext.py`: the other seven byte-identical) |
| XenonPlatform plist in it | `42000ae25d5edf625cd50cd8f160ba4d` | the booting plist (`e5dbfadb…`): version `0.0.5` → `0.0.5d6` (2 lines) and `XenonPanicSinks` `true` added after `XenonPanicScreen` (2 lines) |
| `PSINK.ELF` | `11d4e98392874277ff231bde2f36ce58` | `GDVFIX.ELF` (`18949a37…`) with the mkext name `XGDV.MKE` → `XPSK.MKE` (3 bytes differ) |

**Tiger's checks on the Xbox.** Done at 12:09 to 12:10, a look while the desk was free, under `smcsen`, nothing loaded. The files are in `~/osx360-platform/cp6/`.
- **`mkextunpack` of `XPSK.MKE`:** 8 kexts.
  - Executables and plists of IOGraphicsFamily, XenonAudio, XenonEthernet, XenonFramebufferTest, XenonPCI, XenonSATA and XenonSMC are identical to `XGDV.MKE`'s (unpacked in `~/osx360-platform/sc1/xgdv`).
  - Only XenonPlatform differs: executable `98fa8f34…` against `9b71124e…`, plist `42000ae2…` against `e5dbfadb…`.
- **`kextload -n -t -z`:** exit 0, "appears to be valid".
- **`kextload -n -z -s sym -a fish.goldfish64.osx360.XenonPlatform@0x1e4bd000`:** exit 0, 0 undefined symbols, symbol file 81,700 bytes. The booting XenonPlatform linked the same way as a control: exit 0, 77,400 bytes.
- **`kextstat` afterwards:** the same seven project drivers.

**Test tools for stage 2** (12:20 to 12:24, host only, on `platform/cp6-panic-record`):
- **`XenonPanicTest` 0.0.1d1** (`8c98c34`). A kext in no mkext, loaded by hand only in a sitting. Its key `XenonPanicTestAction` chooses what it does on start:
  - `none` (the default): it only logs;
  - `sinks`: it calls `XenonPanicSinkTest` and shows `XenonPanicTestResult`;
  - `panic`: it provokes a panic, only together with `XenonPanicTestConfirm` = `panic on purpose`.

  Built on the G5 from clean twice: 0 warnings, `9da80b7cdf9baa723734e2df9a24debb` (31,840 bytes), plist `96c7a804…`. Its 356 kernel imports are all in the union of `XGDV.MKE`. The first build imported `OSString::metaClass` (from `OSDynamicCast`), which no booting kext imports; replaced by a comparison through `OSSymbol`. Kept in `~/osx360-build/platform/cp6-out/XenonPanicTest.kext`. Tiger's link check is still to do (the Xbox is in the `audio` block).
- **Build lesson.** `getPlatform()->callPlatformFunction("…", …)` does not compile: `IOPlatformExpert` overrides only the `OSSymbol` form and so hides the C string form. The call goes through an `IOService *`. The header comment is fixed in `2fe1ef1`, a `shared:` commit with a comment only; XenonPlatform rebuilt from clean is still `98fa8f34…`. The network note is corrected.
- **`XenonPanicTest/tools/panic-listen.py`** (`ca82ca1`): the listener for the PC, standard library only. It listens on UDP 6666 and sends nothing, puts the `XPNC` frames of one panic together, writes the text to a file and keeps every datagram in a log. `--selftest` over loopback: a 4,920-byte text in 4 frames, sent out of order with one foreign datagram, came back byte-identical: PASS.

### Pass criteria (written 2026-12-06 at about 12:05, before any run)

**Stage 1: one start of `psink`.** One processor and no panic; a sitting with one start from the eject button.
1. **Boot.**
   - The desktop appears.
   - `desk.sh state` shows the seven project drivers with XenonPlatform **0.0.5d6**, one processor and no `panic.log`.
   - The kind of boot is written down.
2. **Armed.** In this boot's `system.log` (counted in a copy, without the `sudo:` lines):
   - exactly 1 line `Panic sinks on (4 slots)`;
   - the line `Panic screen armed: … record mapped …` and "No panic record from before this boot", as under `gdvfix`.

   In `ioreg`, XenonPE shows `XenonPanicSinkCount = 0`: no sink exists without the network side.
3. **As `gdvfix` otherwise.** The health check with 0 failures: SSH, WindowServer, Finder, Dock, loginwindow, crash logs unchanged, no panic log, an 8 MiB Ethernet round trip, audio.
4. **Power-off.** `sudo shutdown -h now` switches the console off within 60 s.

**Stage 2: with the `network` thread's sink.** This comes later. It needs:
- its branch;
- a small test kext that calls `XenonPanicSinkTest`, and later `panic()`;
- the owner at the console.

Criteria:

5. **Without a panic.**
   - After XenonEthernet starts, `XenonPanicSinkCount` is 1.
   - `XenonPanicSinkTest` gives frames on the PC's listener within 1 s: 1 of 1 for the sample text, which is under 1,400 bytes.
   - The text is byte-identical.
   - SSH works afterwards.
6. **A provoked panic.**
   - The panic screen shows the text as today, and the console hangs without a restart.
   - The listener receives all frames within 2 s of the panic.
   - The reassembled text equals the text on the screen, compared by the first line and the backtrace line.
   - After the restart through Aurora, the next boot passes the health check.

## 2026-12-06: CP-6 study, why a panic leaves nothing and what could survive

This entry is a study. Nothing was built, loaded or changed on the Xbox or the stick.

**Why nothing is left today**

1. **Tiger's kernel.** Sources: xnu-792.24.17, `osfmk/ppc/model_dep.c` `Debugger()`, `iokit/Kernel/IOPlatformExpert.cpp` and `iokit/Kernel/IONVRAM.cpp`. At a panic, `Debugger()` does the following:
   - packs the panic text (`packAsc`);
   - calls `PESavePanicInfo` with at most 2040 bytes;
   - stops the other processors;
   - draws the panic dialog (`draw_panic_dialog`);
   - calls `PEHaltRestart(kPEHangCPU)`.
2. **On a PowerPC Mac.**
   - `IODTNVRAM::savePanicInfo` keeps the text in the NVRAM image.
   - `IODTPlatformExpert::haltRestart` writes NVRAM to flash before it hangs.
   - At the next boot, IODTNVRAM publishes `aapl,panic-info` under `/options`.
   - Tiger's crashreporterd turns that into `/Library/Logs/panic.log`.
3. **Here.**
   - **No NVRAM.** `nvram -p` fails with `0xE00002C7` (unsupported), so the text is stored nowhere and nothing is published at the next boot.
   - **No boot-args.** No `debug=` setting means no debugger and no core dump over the network.
   - **The screen.** It belongs to the framebuffer driver. Under `gdvfix`/`gpudev`, XenonPE's own `savePanicInfo` (`XenonPE_Panic.cpp`, only on `gpu/xenos-driver` `de8093b`, which builds the booting XenonPlatform `9b71124e`) does two things:
     - draws the text with `_iso_font` (the owner saw it twice on 2026-12-05);
     - writes a record to RAM at `0x08100000` (16 KiB, magic `0x58504E43`).
4. **The RAM record does not survive.**
   - Every restart goes through Aurora and XeLL.
   - Every boot since 2026-11-15 logged "No panic record from before this boot". That includes the boots at 08:24:30 and 08:45:14 on 2026-12-05, which came right after the two panics of that morning (`session-baseline/2026-12-05-xell-low-load/RECORD.md`).
   - An eject start comes from power off, so it cannot keep RAM either.

**Ways a record could survive** (needs and risks)

| Way | Needs | Risk | Verdict |
| --- | --- | --- | --- |
| Screen (exists in `gdvfix`) | The owner at the console, a photo | No record a machine can read. Lost at the restart. The draw waits up to 100 ms for the GPU ring | Keep as it is |
| RAM read by the next boot | A start that keeps memory | Disproved for restarts through Aurora (above). Only a warm path in XeLL/OpenBIOS that does not clear `0x08100000` could change that; that is the firmware thread's area, and Aurora is not ours | No work |
| Disk | Polled USB EHCI and mass storage with interrupts off | Tiger has no polled USB storage path. A new one is large and could corrupt the system disk | No |
| Network (FD-5/NW-4) | A sender in XenonEthernet, called by the platform expert through a hook, plus a listener on the owner's PC that writes the file | The ring may be mid-use when the panic hits, so the sender must take no lock and spin with a timebase limit. A stuck ring loses only the record | **First** |
| Serial (FD-2) | A wire soldered to the board's UART (PD-4, the owner's decision) | Low: the SMC UART at `0xEA001000` (`+0x10` out data, `+0x18` status) is polled by nature and is what XeLL uses | Second, if PD-4 says yes |

**Why the network sender is possible.** Read from `XenonEthernet_Regs.hpp`, `XenonEthernet_HW.cpp` and `XenonEthernet_TransmitReceive.cpp`:
- The hardware has one TX ring of 16-byte little-endian descriptors (`TxDescAddr` at `0x04`).
- Each descriptor has an owner flag and an end bit (bit 31 of the length) on the last slot.
- A send is kicked by setting `TxControl | Poll` (bit 4 at `0x00`).

A panic sender could work like this:
1. At start, reserve a physically contiguous buffer and build the Ethernet, IP and UDP headers there.
2. At the panic, copy the text in and fill the descriptor at the hardware's next index.
3. Set the owner flag, kick, and wait for the owner flag to clear, for at most about 100 ms of timebase.
4. Send a UDP broadcast in several frames of about 1400 bytes each, numbered.

The platform expert would get a "panic sink" list that a driver fills. That adds no kernel import. XenonEthernet is the network thread's, so the sink there needs its agreement. The hook in XenonPE is the platform's. The same hook with a UART sink is a few lines once PD-4 allows a wire.

**Open for the lead**
- **Base branch.** A candidate for the default profile must contain `de8093b`'s XenonPlatform, by the composition rule. Its branch should start from `de8093b`, not from `main`. This is a deviation from section 7 of `CLAUDE.md` and is the lead's call.
- **Ownership of the Ethernet sink.**

**Test of a candidate** (draft; it needs a sitting, because a provoked panic needs the owner and a restart):
- A test kext or a key provokes one panic.
- Pass:
  - the listener receives all frames within 2 s of the panic;
  - the reassembled text equals the text on the screen;
  - the next boot under `gdvfix` passes `xbox-health.sh`.

## 2026-12-06: SC-1 and SC-2, what XenonSMC asks and shows; a read-only temperature poll (built, not loaded)

Branch `platform/sc1-sensors` (from `main`, `94e63e8`). Host lane while the owner was away (09:45 to about 11:45): looks on the Xbox and no-load checks only; nothing loaded, the stick not changed.

State of every look below (`desk.sh state`, 09:48): booted 2026-12-06 09:28:15 on `gdvfix` (firmware handle `07e69a14`), `kboot.conf` `4a2b53e8…` with `default=gdvfix`, the seven project drivers with XenonSMC 0.0.5d1, one processor, no `panic.log`, driver cache used. The desk was free.

### What XenonSMC sends to the system controller today

Source: the code on `main` (`94e63e8`), `XenonSMC/src/*.cpp`.

| Message | Bytes | When |
| --- | --- | --- |
| `0x99` ring light | `99 00 00` (override off) | once, in `start` (`startLEDBootAnimation` → `setLEDState(false, 0)`) |
| `0x8C` power light | `8C 01`, then `8C 01 01` | once each, in `start` (same function: "disable power LED overrides", "start animation") |
| `0x04` get RTC | `04` | when the kernel reads the time of day (`peReadWriteTimeDay`, `kPEReadTOD`); the reply is milliseconds since 2001-11-15 (`kXenonSMCRTCBase`). Writing the time (`kPEWriteTOD`) sends nothing (SC-4) |
| `0x82` power | `82 04 31` restart, `82 01` power off | `PE_halt_restart` |
| `0x82` power | `82 04 33` cancel | in the interrupt filter when the power button's message (`83 11`) arrives; the secondary handler then restarts (`rebootPowerOff(true)`) |
| `0x8B` tray | `8B 60` | `XenonDVDDevice` eject (`kXenonFuncSMCEject`) |
| `0x8D` audio | `8D 01` | `muteAudio(false)`, called by `XenonAudioDevice.cpp:406` |
| `0x11` HDMI I2C | `11 …` to devices `0xbd`/`0xf0` only | `callPlatformFunction("XenonSMCTestHDMII2C")`, used by `XenonFramebufferTest` |

**Never sent:** `0x07` get temperature, `0x0A` tray status, `0x0F` AV status, `0x12` version, `0x16` IR address, `0x17` tilt, `0x85` set RTC. No fan message is defined in `XenonSMCRegs.hpp` at all.

The firmware of the default entry, OpenBIOS `b0d742c` (`GDVFIX.ELF`), sends only `0x82` (restart, power off) and `0x11` (HDMI I2C at start) (`arch/ppc/xbox360/init.c`, every use of `XBOX360_SMC_BASE`).

### What it keeps

- `_tempStatus` and `_tempStatusPresent`: the interrupt filter fills them if a `0x07` reply arrives, and nothing reads them (`grep` over the tree). Nothing asks, so they stay empty (code).
- `_rtcValue` for `getRTC`; the power, sync and tilt flags, which only lead to debug lines; the HDMI I2C reply (code).

### What it shows

- **Device registry:** the `XenonSMC` node (under `pci1414,580d@A`) has only its personality: `IOClass`, `IOPCIMatch` `0x580D1414`, `IOProviderClass`, `CFBundleIdentifier`, `IOProbeScore` 1000, `IOMatchCategory`. `IOResources` has `IORTC` = XenonSMC (`publishResource`). Measured 09:49 (`ioreg -w 0 -c XenonSMC`, `-c IOResources`).
- **Logs:** 0 lines with "smc" in `system.log` and in `dmesg` (09:49). `XEDBGLOG` prints only with the boot argument `-xesmcdbg` (`XenonCommon.hpp`, `checkKernelArgument("-xe" a "dbg")`), which this machine cannot pass; `XESYSLOG` is used only for errors in `start` (code).
- **sysctl:** no key with smc, temp, fan or therm (09:49).
- **So no temperature and no fan value can be read today.** `XenonSMC/tools/smc-sensors.sh` against the running driver: no values, exit 1 (09:56:05).

### Who controls the fans while Tiger runs (SC-1, first part)

- None of the project's software sends a fan or thermal message: not XenonSMC, not OpenBIOS `b0d742c` (both above, code). So while Tiger runs, the fans are under the system controller's own control, with whatever XeLL and the stages before it left set.
- There is no XeLL or libxenon source in the repositories or on the owner's PC (searched 2026-12-06). Public pages, read 2026-12-06 about 10:10 after the owner's "Yes to both" (09:49, quoted with the time by the lead in `coordination/xbox/queue.md`: threads may read public documentation and source code on the web). No file was saved. The pages are sources to name, not proof of this console's behaviour:
  - **W1** smc360, "CPU-to-SMC IPC", `https://raw.githubusercontent.com/wurthless-elektroniks/smc360/main/docs/ipc.md` (the page calls itself incomplete and possibly different between SMC program revisions).
  - **W3** libxenon, `https://raw.githubusercontent.com/Free60Project/libxenon/master/libxenon/drivers/xenon_smc/xenon_smc.c` and `.h`.
  - **W4** xell-reloaded, `https://raw.githubusercontent.com/Free60Project/xell-reloaded/master/source/lv2/main.c` and `source/lv1/main.c`.
  (The W numbers are those of `osx360/docs/FD-1-RESTART-STUDY.md`, section 8, which read the same pages.)
- **XeLL:** W4's `lv2/main.c` calls only `xenon_smc_set_led(0, 0)` and `xenon_smc_start_bootanim()` (plus the SMC's interrupt registers); `lv1/main.c` calls none. No fan, thermal-mode or temperature call in either. Not read: XeLL's other files (the loader). The XeLL that Aurora starts here is most likely the older `xell-2f.bin` build (FD-1 study, section 2.5), so W4's master is a close source, not the console's exact code.
- **So the fans follow the target the system controller computes itself:** W1 says the `0x07` reply's byte 9 "will always be the one computed by the SMC" and does not show an override. The project sends no override (`0x89`, `0x94`) and no thermal mode (`0x88`); XeLL's `main.c` none either (W4).
- **Fan messages in W1, none of them sent or ever to be sent from a test without the owner:** `0x88` "set thermal modes" (bit 1 forces thermal protection: fans at full speed for 5 s, then power down with a red ring, error 0030; libxenon's `xenon_smc_set_fan_algorithm` sends `0x88`, W3), `0x89` and `0x94` fan target overrides (`0x94` removed on the Slim, W1), `0x9A` system error (overheat bit). **No message reads the measured fan speed** (W1, W3).
- **Unsolicited:** W1 lists `83 70` "thermal shutdown triggered" (Trinity and later): the SMC has started its thermal shutdown and the CPU goes off within about 5 s. XenonSMC's filter ignores unknown `0x83` messages (code), so Tiger would not log it. For SC-3.
- **The `0x07` reply, checked against W1 and W3:** byte 0 echoes `07`; bytes 1–2, 3–4, 5–6, 7–8 are fraction and whole degrees Celsius of CPU, GPU, eDRAM and chassis (W1); libxenon reads each pair as `byte1 | byte2 << 8` (W3). This is what `XenonSMCTempStatus` says. Byte 9 is "fan target speed (maximum = 100)" (W1), the byte the driver publishes as `SMCFanTargetRaw`. **Not given by either source:** the scale of the fraction byte. The driver takes 1/256 degree (`XenonSMCTempStatus`'s naming and W3's 16-bit reading); if it were 1/100, a shown value would be off by less than one degree. W1 calls `0x07` a get command and names no side effect.

### The change: XenonSMC 0.0.5d2

- **Off by default:** a new personality key `XenonSMCSensorPoll` (`false` in the repository's `Info.plist`). Without it the driver sends exactly what it sent before.
- **With the key:** an `IOTimerEventSource` on the driver's work loop fires 1 s after `start`, then every `XenonSMCSensorSeconds` (default 10, clamped to 2–300). Each tick publishes the reply to the previous request and sends the next `0x07`, **and nothing else**. The write waits at most about 10 ms for the FIFO (as the HDMI exchange does), so the work loop, which also carries the power button's handler, is never held for long. A failed write is counted, not retried.
- **The interrupt filter** now copies a `0x07` reply under `_lock` (it already took the lock to read the FIFO), so the poll on another processor never reads half a reply.
- **Published on the `XenonSMC` node:** `SMCTempCPU`, `SMCTempGPU`, `SMCTempEDRAM`, `SMCTempChassis` in hundredths of a degree Celsius (`(whole × 256 + fraction) × 100 >> 8`, no division), `SMCFanTargetRaw` (the byte as it is), `SMCTempReply` (the 16 bytes), and the counters `SMCSensorRequests`, `SMCSensorReplies`, `SMCSensorWriteFailures`, `SMCSensorSeconds`.
- **Host tool:** `XenonSMC/tools/smc-sensors.sh [-n COUNT] [-i SECONDS]`, one line per read from `ioreg` over SSH (a look; it sends nothing to the system controller). Tested against fake `ioreg` output (values and the "nothing shown" case) and against the running driver (no values, exit 1). Tiger's `ioreg` has no `-r`; the tool uses `-c XenonSMC`.

### Build and checks

- **G5,** `~/osx360-build/platform/src` (rsync of the worktree), `MacPPCKernelSDK` linked from `~/osx360-build/osx360-drivers/`, the command line of the build notes, `make clean` first, with `nice`: 0 warnings. XenonSMC `ee7fc9cc54d8005adac73ccb8e7d0691` (55,016 bytes), the same MD5 on a second clean build.
- **Reference:** `main`'s XenonSMC built the same way (`~/osx360-build/platform/src-main`) gives `27d3948f97e9e7b2ebe6eb9a293b1648` and plist `54c1c4c5…`, byte-identical to the XenonSMC in the booting `XGDV.MKE`. The toolchain reproduces the booting driver.
- **Kernel imports** (`nm -u`): 377 before, 380 after. Added: `IOTimerEventSource::timerEventSource`, `OSNumber::metaClass`, `kOSBooleanTrue`. Each is already imported by XenonAudio and XenonPlatform (and IOGraphicsFamily) in `XGDV.MKE`. None removed; no compiler helper (`___*`).
- **Tiger's link check on the Xbox** (in `~/osx360-platform/sc1`, nothing loaded, 10:00): `kextload -n -t -z` exit 0, "appears to be valid". `kextload -n -z -s` with `IOPCIFamily@0x1925b000` and `XenonSMC@0x1e4bd000` (links and writes symbol files) exit 0, 0 undefined symbols; the same for the booting XenonSMC as control. `kextstat` afterwards: XenonSMC 0.0.5d1 only.

### Test profile `smcsen` (built, not staged)

| File | MD5 | Made from |
| --- | --- | --- |
| `XSMS.MKE` (351,360 bytes) | `efe30f0c81a93933ac55d5c949e8452e` | `XGDV.MKE` (`cdddf867…`, read from the stick) with only XenonSMC replaced (`tools/host/repack_kext.py`) |
| XenonSMC binary in it | `ee7fc9cc54d8005adac73ccb8e7d0691` | the build above |
| XenonSMC plist in it | `de241ceda6e4da06ebf04ab78c847e71` | the built plist with `XenonSMCSensorPoll` `true` (one line differs) |
| `SMCSEN.ELF` | `e7324caea1632e5bbdd486a0a27f980a` | `GDVFIX.ELF` (`18949a37…`, read from the stick) with the mkext name `XGDV.MKE` → `XSMS.MKE` (3 bytes differ; `utils/xbox360-profile-elf.py`, openbios `560f603`) |

- `repack_kext.py`: the other seven kexts byte-identical. **Tiger's `mkextunpack`** of both archives on the Xbox: 8 kexts each; executables and plists of IOGraphicsFamily, XenonAudio, XenonEthernet, XenonFramebufferTest, XenonPCI, XenonPlatform and XenonSATA identical; only XenonSMC differs.
- The files: G5 `~/osx360-build/platform/sc1/` (with `MD5SUMS`), and on the Xbox `~/osx360-platform/sc1/` (`XSMS.MKE`, `SMCSEN.ELF`), ready to copy to the stick in the sitting. Neither name is on the stick yet (checked 09:58).

### Pass criteria for the sitting (written 2026-12-06 before any run)

The sitting: the boot safety protocol (new entry `smcsen="uda0:/SMCSEN.ELF"`, `kboot.conf.before-smcsen.bak`, checksums before and after), default `smcsen`, one restart (Aurora, XeLL by hand), the checks, then the default back to `gdvfix`, `sudo shutdown -h now` and the eject button. One processor throughout. Every criterion must pass.

1. **Boot:** the desktop on `smcsen`; `desk.sh state` shows the seven project drivers with XenonSMC **0.0.5d2**, one processor, no `panic.log`; the kind of boot (cache or one by one) is written down.
2. **Poll on:** this boot's `system.log` has exactly 1 line `XenonSMC: Sensor poll every 10 s (get temperature only)` and 0 lines `Sensor poll not started`; `ioreg` shows `XenonSMCSensorPoll = Yes` and `SMCSensorSeconds = 10`.
3. **Pace and answers:** two reads 60 s apart (`smc-sensors.sh -n 2 -i 60`): `SMCSensorRequests` grows by 5 to 7, `SMCSensorReplies` by 5 to 7, `SMCSensorWriteFailures` is 0 in both, and in each read replies ≥ requests − 1.
4. **Values at idle:** 10 reads 10 s apart (`smc-sensors.sh -n 10 -i 10`), at least 10 minutes after the desktop appeared, nothing else started: each read has all four temperatures; each between 20.00 and 95.00 °C; no temperature changes by more than 5.00 °C between two reads; the reply's first byte is `07`. (A wrong byte order would put a value outside the range.) `SMCFanTargetRaw` is between 0 and 100 in every read (W1: "maximum = 100"; this part added at about 10:15, still before any run).
5. **Clock:** the Xbox's `date` within 5 s of the PC's (the base boot: 2 s, 09:48). The RTC's reply takes the same interrupt path.
6. **Regressions:** the health check as the lead ran it on the base state at 09:30 (0 failures): SSH, WindowServer, Finder, Dock, loginwindow, crash logs unchanged, no panic log, 8 MiB Ethernet round trip, audio.
7. **Power-off with the poll running** (amended 2026-12-06 at about 11:50, before the run, after the lead's run sheet of the sitting; the power-off part stays): the lead stops the `smcsen` boot by `sudo shutdown -h now` on the owner's word, with the poll still running. Pass: the console switches off within 60 s. The owner sees the light go out, and the lead reports the time of the shutdown and the owner's word about the light. The next start from the eject button is the `audio` thread's `au1`, not `gdvfix`. It counts here only as follows: SSH answers within 5 minutes of the eject button, so the power-off left a console that starts from off. Its tests are the `audio` thread's. The lead brings `gdvfix` back at the end of the sitting (block E), and the base state is checked there.

**If 1 fails** (no SSH within 5 minutes of XeLL's start): the owner puts `kboot.conf.before-smcsen.bak` back (stick in the PC) and cold boots `gdvfix`. **If 2 to 5 fail:** write down the values, then the end as in 7. Keep every `smc-sensors.sh` line in this log.

### Result of block P of the sitting, 2026-12-06: all seven criteria pass

**The run.**
- **Profile:** `smcsen`, one processor, a cache boot.
- **Start:** the lead set the default to `smcsen` (the stick's `kboot.conf` `fa452dff…`) and shut down at 11:53:04 on the owner's words "Yes, shut down" (11:52). The owner pressed the eject button. The kernel started at 11:54:37 and SSH answered at 11:55:36. The default went back to `gdvfix` (`35df38e8…`) at 11:56.
- **Claim:** `platform` claimed with `quiet` at 11:57:21 and released at 12:08:16. Nothing was loaded, nothing restarted, the stick was not touched.

1. **Boot: pass.**
   - `desk.sh state`: the seven project drivers, `processors running 1`, no `panic.log`, driver cache used, 64693 free pages.
   - `kextstat`: XenonSMC **0.0.5d2**; the others as under `gdvfix`.
   - Desktop: WindowServer 11:55:11, loginwindow 11:55:17, Dock 11:55:29, Finder 11:55:30.
2. **Poll on: pass.**
   - This boot's `system.log`, counted in a copy without the `sudo:` lines: 1 line `XenonSMC::startSensorPoll(): Sensor poll every 10 s (get temperature only)` (11:55:09), 0 lines `Sensor poll not started`.
   - The criterion's quote lacked the logger's function name. The message is the same.
   - `ioreg`: `XenonSMCSensorPoll = Yes`, `SMCSensorSeconds = 10`.
   - Lesson: a count in `system.log` must leave out `sudo:` lines. `sudo` logs its own command line, and the first count found the search words there.
3. **Pace: pass.** The two reads, 60 s apart:
   ```
   2026-12-06 11:59:05 cpu 64.72 gpu 60.86 edram 56.36 chassis 37.41 C; fan target raw 27; requests 26 replies 25 write failures 0; every 10 s; reply <07b940de3c5d386a251b000000000000>
   2026-12-06 12:00:05 cpu 64.72 gpu 60.93 edram 56.45 chassis 37.50 C; fan target raw 27; requests 32 replies 31 write failures 0; every 10 s; reply <07b940f03c743881251b000000000000>
   ```
   +6 requests, +6 replies, 0 write failures.
4. **Values at idle: pass.**
   - 10 reads from 12:06:04 to 12:07:34, starting 10.5 minutes after the desktop, nothing else started. ScreenSaverEngine was not running at any read (the lead's note: this morning it started 21 minutes after the boot).
   - Results:
     - all temperatures within 20.00 to 95.00 °C;
     - the largest step between two reads is 0.11 °C;
     - every reply starts with `07`, the fan target raw value is 27, write failures 0.
   - Ranges:

     | Sensor | Range (°C) |
     | --- | --- |
     | CPU | 64.72 to 65.04 |
     | GPU | 61.01 to 61.17 |
     | eDRAM | 56.51 to 56.65 |
     | Chassis | 37.70 to 37.77 |

   - The reads:
     ```
     read 1: 2026-12-06 12:06:04 cpu 65.04 gpu 61.17 edram 56.65 chassis 37.76 C; fan target raw 27; requests 66 replies 65 write failures 0; reply <070b412d3da838c4251b000000000000>
     read 2: 2026-12-06 12:06:13 cpu 65.00 gpu 61.15 edram 56.65 chassis 37.77 C; fan target raw 27; requests 67 replies 66 write failures 0; reply <070141283da838c7251b000000000000>
     read 3: 2026-12-06 12:06:24 cpu 64.98 gpu 61.12 edram 56.60 chassis 37.75 C; fan target raw 27; requests 68 replies 67 write failures 0; reply <07fd401f3d9a38c2251b000000000000>
     read 4: 2026-12-06 12:06:32 cpu 64.87 gpu 61.06 edram 56.56 chassis 37.73 C; fan target raw 27; requests 69 replies 68 write failures 0; reply <07e140113d9038bd251b000000000000>
     read 5: 2026-12-06 12:06:44 cpu 64.82 gpu 61.08 edram 56.53 chassis 37.73 C; fan target raw 27; requests 70 replies 69 write failures 0; reply <07d340163d8938bd251b000000000000>
     read 6: 2026-12-06 12:06:53 cpu 64.72 gpu 61.01 edram 56.51 chassis 37.71 C; fan target raw 27; requests 71 replies 70 write failures 0; reply <07b940053d8538b6251b000000000000>
     read 7: 2026-12-06 12:07:03 cpu 64.75 gpu 61.03 edram 56.53 chassis 37.73 C; fan target raw 27; requests 72 replies 71 write failures 0; reply <07c2400a3d8938bb251b000000000000>
     read 8: 2026-12-06 12:07:14 cpu 64.75 gpu 61.05 edram 56.56 chassis 37.72 C; fan target raw 27; requests 73 replies 72 write failures 0; reply <07c2400f3d9038b9251b000000000000>
     read 9: 2026-12-06 12:07:22 cpu 64.82 gpu 61.07 edram 56.56 chassis 37.71 C; fan target raw 27; requests 74 replies 73 write failures 0; reply <07d340133d9038b6251b000000000000>
     read 10: 2026-12-06 12:07:34 cpu 64.88 gpu 61.06 edram 56.56 chassis 37.70 C; fan target raw 27; requests 75 replies 74 write failures 0; reply <07e340113d9038b4251b000000000000>
     ```
5. **Clock: pass.** At 11:57:33 the Xbox showed 11:57:33 and the PC between 11:57:33.2 and 11:57:34.1. The lead found that the clock loses about 8 s per hour while running (19 s behind after 2 h 23 min before this boot): a finding for SC-4, not a criterion today.
6. **Regressions: pass.** `xbox-health.sh --no-gpu-suite --crashes 12` at 12:07:48 to 12:08:06: HEALTH PASS.
   - SSH; WindowServer, Finder, Dock and loginwindow running.
   - 12 crash logs (unchanged), no panic log.
   - Ethernet 8 MiB round trip MD5 `6030fd5c850a7e58928603dafc8599cd`.
   - `say` returned 0.
   - The GPU suite was skipped: XenosGPU is not loaded after the restart.
7. **Power-off with the poll running: pass** (judged at about 12:22 from the lead's report of 12:21).
   - The owner said "Yes, shut down" at 12:16. `sudo shutdown -h now` was sent after a 5 s lead, with the poll on.
   - The Xbox's `system.log` has `shutdown: halt by …` at 12:17:30, and SSH stopped answering at 12:17:48 (18 s later).
   - The owner at 12:20: "Light went out within a minute, desktop is up". So the console switched off within 60 s. The minute is the owner's observation; no second was measured.
   - The next start from the eject button (`au1`): kernel 12:19:02, SSH 12:19:48. The lead gave no time for the button press. The press came after the halt at 12:17:30, so SSH answered at most 2 min 18 s after it, well within 5 minutes.
   - The poll running at shutdown did not keep the console from switching off or from starting again from off.

### Next step

SC-1 and SC-2 passed on the hardware: the first temperatures read under Mac OS X on this console. Next: `xbox-health.sh` prints the temperatures (proposed to the lead; the file is on `gpu/xenos-driver`), then SC-1's second half under six threads and the GPU on a profile that allows six processors (never `gdvfix`/`gpudev`). A merge of `platform/sc1-sensors` into `main` is the lead's and the owner's decision. Open: the scale of the fraction byte.

**SC-4, the clock (the lead's finding of 12:21; a hypothesis, read only on the host).**
- **The finding.** The Xbox's clock was 19 s behind the PC's after 2 h 23 min of running (8,583 s), a rate of 0.22%.
- **The rate the firmware tells Tiger.** OpenBIOS gives exactly 50,000,000 Hz as `timebase-frequency` (`XBOX360_TIMEBASE_FREQ`, `arch/ppc/xbox360/xbox360.h:26`, used in `init.c:572-583`). Tiger counts time from the timebase at that rate, so a real rate below 50 MHz makes the clock run slow. A core clock of 3.192 GHz (timebase = core / 64 = 49.875 MHz) would lose 0.25%, which is 21.5 s over the same time: near the 19 s seen, but not equal.
- **Measurement before any change.** The method, with its numbers and decision rules, is in the entry "2026-12-06: Time base study (SC-4)" above. It replaces the two ways first planned here.
- **A change if it is the rate.** The value belongs to the firmware thread, in `XBOX360_TIMEBASE_FREQ`, and must be the measured rate.

The lead's three remarks of 12:54 on `c595497` are in the time base entry above, section 4.

Also open from the SC-1 work: the scale of the fraction byte (no source gives it), and XeLL's files other than `main.c` (not read). SC-3 is in its own entry above.

## 2026-11-25: SMP two-hour uptime test with six CPUs

Profile `smp6c` (SMC lock fix, `XenonSMPDeferStart`, waiting and idle threads at low priority). Script `tools/host/uptime6.sh`: it starts CPUs 1–5 with `xenon-cpu-start` (all returned `0x0`), then sends a heartbeat every minute and runs a load and Ethernet check every 10 minutes. Display off, no user activity.

**Result: pass, 0 failures.** 2 h 1 min (16:25:58–18:26:45, uptime 2 h at the end).

| Check | Result |
| --- | --- |
| Heartbeats | 115, none missed |
| `hw.availcpu`, WindowServer, Finder, Dock | 6, running at every heartbeat |
| 10 MiB Ethernet up and down, 13 checks | Checksums match every time |
| CPU 1–5 external interrupts | 0–4 per second |
| CPU 1–5 decrementer ticks | 131–532 per second |
| One busy process | 2.49–2.86 s |
| Six busy processes in parallel | 3.79–3.81 s each without the screensaver, 4.23–4.59 s with it |
| Panic log | None |

The screensaver started after about 20 minutes (from the third check on, load average about 1.0) and took CPU time from the six loops. Six loops on six hardware threads take about 1.5 × one loop, because the threads of a core share it.

## 2026-11-25: `smppk2` on hardware; Ethernet with one and two CPUs in the same boot

**Stop/start test on `smppk2`: pass, 0 failures.** Three rounds, as on `smppark`, plus a clock check after each start: 60 `date` processes, which land on both CPUs, differed by 0–1 s (94 s on `smppark` after three restarts). No `mach_absolute_time` warnings from `mDNSResponder` since boot. The owner confirmed mouse and keyboard after the restarts. The time base fix works.

**Ethernet** (same boot, CPU 1 running, stopped with `xenon-cpu-start 1 stop`, then running again; 64 MiB per transfer with `nc`, 3 runs per state, 16 MiB over SSH):

| State | `nc` up / down (MiB/s) | SSH up / down (MiB/s) | Xbox CPU during `nc` upload | CPU 0 external interrupts |
| --- | --- | --- | --- | --- |
| 2 CPUs | 11.21 / 11.13–11.21 | 4.66 / 4.64 | 56% sys, 39% idle | about 9,000/s |
| CPU 1 stopped | 11.20–11.21 / 11.21 | 3.78 / 3.87 | 93% sys, 0% idle | about 9,230/s |
| 2 CPUs again | 11.20–11.21 / 11.13 | 4.65 / 4.78 | 56% sys, 40% idle | about 9,050/s |

- **Unencrypted transfers run at about 11.2 MiB/s in every state**, which is the practical limit of a 100 Mbit/s link. The driver and network stack are not slower with two CPUs.
- **SSH is about 20% faster with two CPUs** than with CPU 1 stopped in the same boot. With one CPU, receiving at line rate already takes 93% of the CPU in the kernel.
- The earlier finding (about 5.4–5.9 MiB/s with two CPUs against 7.3–9.3 with one) compared different boots and builds, with different transfer methods. It is not reproduced here. A same-method run on a single-CPU boot (`pmapdef`) would show whether a kernel booted with one CPU is faster than an SMP kernel with CPU 1 stopped.
- CPU 1 takes 22–35 external interrupts per second during transfers (IPIs).

## 2026-11-25: low-priority parking in the single-CPU boot (`park0`, `park1`)

`XenonParkLowPriority` (XenonPE personality, single-CPU boot only): writes `b 0x60` at `0x07E00064`, then `or 1,1,1` at `0x60`, so the five threads XeLL parks in OpenBIOS's `b .` wait at low thread priority. XenonPlatform `9044523bc11c48eefd17e2dae209cada`, no new kernel imports. Profiles on the `smp6c` mkext, differing only in this key: `park0` (`PARK0.ELF` `1d61b24a570158a3c73825cad87141ad` + `XPK0.MKE` `26513c8169245ec7c0b17ddeceb9c24b`) and `park1` (`PARK1.ELF` `9db4589283a012acf08fdedd6aafb246` + `XPK1.MKE` `cf370e48668b729c032342c1fdc78bae`).

| Profile | One loop (3 runs) | Two loops in parallel | Three `say` runs |
| --- | --- | --- | --- |
| `park0`, threads in `b .` | 2.22–2.23 s | 4.45–4.46 s | 4.18, 3.44, 3.46 s |
| `park1`, threads at low priority | 2.16–2.22 s | 4.27–4.32 s | 4.01, 3.53, 3.51 s |

Both: one CPU, desktop running, Ethernet checksums match, no panic; `park1` logged `waiting threads at low priority (single CPU)`.

**The single-CPU boot was never slow:** a thread spinning on `b .` costs its sibling only 2–4%. The 4.58 s measured on `smp1c`–`audfix` came from the SMP waiting loop, which loads its mailbox word on every turn at normal priority; `XenonSMPIdleLow` removes that, so SMP boots run one loop in 2.38–2.42 s. A single-CPU boot (2.2 s) is still about 8% faster per thread than an SMP boot. The key stays off by default; the gain is small.

## 2026-11-25: SMC lock fix (audit finding 2), `smp6c`

`XenonSMC::writeMessage` waited up to 10 s for the SMC's FIFO with `_lock` held and interrupts off; with several CPUs the SMC interrupt filter and other writers spun on the lock meanwhile. The wait now runs without the lock and with interrupts on; the lock is taken only to check the FIFO again and write the message. XenonSMC `27d3948f97e9e7b2ebe6eb9a293b1648`: no new kernel imports, same exported symbols as the booting XenonSMC (built from the same source otherwise). Profile `smp6c`: `smp6b` with only XenonSMC replaced; `SMP6C.ELF` (MD5 `434e033eed063acef0a7c73ee9d53db0`) + `XS6C.MKE` (MD5 `52b208e68e6ff19ed54c7b1deb6146a2`). The stick defaults to `smp6c` (8 entries); `kboot.conf.before-smp6c.bak` selects `smp6b`.

**Result: pass, 0 failures.** Booted, desktop up, clock equal to the PC's to the second (time from the SMC). `smp6-test.sh`: one loop 2.42 / 2.38 / 2.42 s with 1 / 3 / 6 CPUs, six loops 3.52–3.54 s (16.95 loops per 10 s), every secondary stopped and started again (clocks 0–1 s apart), Ethernet checksums, desktop, three `say` runs 3.79 / 3.19 / 3.19 s, no panic. A busy SMC cannot be provoked from user space, so the changed wait itself was exercised only by normal traffic (boot LED animation, audio unmute, reboot).

## 2026-11-25: `smp6b` on hardware, spinner fixed, six CPUs pass again

**Result: pass, 0 failures.** `smp6b` booted (six CPUs registered, one running).

- **Spinner:** two screenshots 0.3 s apart after login, after each of the five CPU starts, after two restarts, and again after the full test. The area below the screen centre was still and identical, pixel for pixel, to the screenshot without a spinner every time.
- **`smp6-test.sh`:**

| Check | Result |
| --- | --- |
| One loop, 1 / 3 / 6 CPUs | 2.42 / 2.38 / 2.41 s |
| Three loops, 3 / 6 CPUs | 2.39–2.40 s / 2.42, 3.45, 3.45 s |
| Six loops, 6 CPUs | 3.52–3.54 s, also after the restarts |
| Loops per 10 s, 1 / 3 / 6 CPUs | 4.1 / 12.5 / 17.0 |
| CPUs 1–5 running | 773–964 decrementer ticks in 5 s, 0 external interrupts |
| Stop and start each of CPUs 5–1 | `hw.availcpu` 5 and 0 ticks while stopped, 6 and ticks again after start, clocks 0–1 s apart |
| Ethernet, desktop, panic log | Checksums match, WindowServer/Finder/Dock running, none |
| Three `say` runs | 3.90, 3.19, 3.19 s |

- **Listening (owner), six CPUs running:** the `audfix` round (the sentence three times with 1 s gaps, then "Hello." and the sentence twice in one `say`) sounded the same as on `audfix`: clean, no repeated end, only the start after silence cut. The longer cut in the `smp6a` test runs came from their longer gaps (about 7 s between runs), not from SMP.

## 2026-11-25: boot spinner over the desktop after a late CPU start; fix `smp6b` (build)

The owner saw the grey boot spinner turning below the screen centre after the `smp6a` test. Checked in a new `smp6a` boot with screenshots of the Xbox screen (`screencapture`, two frames 0.3 s apart): no spinner after login with one CPU; spinner present from the first CPU started through `IOCPUState` (CPU 2), and with each further start.

Cause: Tiger's `ml_install_interrupt_handler` (`0xADE18`), which `IOCPUInterruptController::enableCPUInterrupt` calls when a CPU starts, ends with `initialize_screen(0, kPEAcquireScreen)` (tail call at `0xADE80`). At boot this does nothing visible. After login it takes the screen back from WindowServer and restarts the boot spinner after a delay. Every start or restart of a secondary after login does this, so the earlier stop/start tests had it too (display off).

Fix: after `processor_start` returns in `XenonCPU::setProperties` (the only late start path), `setConsoleInfo(NULL, kPEReleaseScreen)` hands the screen back before the spinner's first frame. Starts during boot are unchanged. XenonPlatform `ae18c924137bd439f61310685f80f6f2`, no new kernel imports. Profile `smp6b`: as `smp6a` with this XenonPlatform; `SMP6B.ELF` (MD5 `1fb933136ace39663ff2ed8d551d01d3`) + `XS6B.MKE` (MD5 `fe65606e7fc0a9c20232bdc093f5dd2b`).

Pass: no spinner in the screenshots after each CPU start and restart, plus the `smp6-test.sh` checks.

Audio during the `smp6a` test: the owner heard "test after the restart", then "restart" twice. These are the three separate `say` runs at the end of the test, each losing its start (about 1.5 s for runs 2 and 3, more than the 0.5–1 s with `audfix`); the end did not repeat. Not yet explained; a listening round on `smp6b` with the `audfix` sentences will compare.

## 2026-11-25: SMP stage 2 works, six CPUs (`smp6a`)

**Result: pass, 0 failures.** Boot log: `release routine installed, ... waiting threads at low priority`, `idle loop at low thread priority`, `SMP enabled for thread mask 0x3F, start deferred`; `hw.ncpu` 6, `hw.availcpu` 1 after boot. No screensaver during the run.

Same busy loop as in all earlier tests (`perl`, 2.5 million additions):

| Running CPUs | 1 loop | 3 loops in parallel | 6 loops in parallel | Loops per 10 s |
| --- | --- | --- | --- | --- |
| 3 (`audfix`, before: waiting threads and idle at normal priority) | 4.58 s | 4.60–4.62 s | 9.14–9.27 s | 6.5 |
| 1 (`smp6a`, five threads waiting at low priority) | 2.76 s | | | 3.6 |
| 3, one per core (`smp6a`) | 2.38 s | 2.39 s each | | 12.6 |
| 6 (`smp6a`) | 2.43 s | 2.43, 3.45, 3.45 s | 3.52–3.55 s | 16.9 |

- **The waiting threads cost the running ones a lot.** With the other threads waiting at low priority, one loop takes 2.76 s on a single CPU instead of 4.58 s. The threads XeLL and OpenBIOS park spin at normal priority and take about 40% of each core, also in the normal single-CPU boot.
- **Six CPUs add about 35% throughput** over three (16.9 against 12.6 loops per 10 s), and 2.6 times the three-CPU result before this change.
- **Tiger's scheduler does not know which CPUs share a core.** Three loops on six CPUs put two on one core (3.45 s each) instead of one per core (2.39 s).

| Check | Result |
| --- | --- |
| CPUs 1–5 running | 733–1,213 decrementer ticks in 5 s, 0 external interrupts |
| Stop and start each of CPUs 5–1 | `hw.availcpu` 5 and 0 ticks while stopped, 6 and ticks again after start, clocks 0 s apart |
| Six loops after the restarts | 3.52–3.54 s |
| 10 MiB Ethernet up and down | Checksums match, before and after the restarts |
| WindowServer, Finder, Dock | Running throughout |
| Three `say` runs | 3.78, 3.19, 3.19 s |
| Panic log | None |

The test tool's start and stop lines in the log show the last line of its status listing, not the started CPU; `hw.availcpu` and the tick counts confirm each step.

## 2026-11-25: stage 2 profile `smp6a` (build)

All six hardware threads, PIR n as logical CPU n, started deferred (`XenonSMPThread1`..`5`, `XenonSMPDeferStart`), with the new `XenonSMPIdleLow`:

- Waiting threads (parked, or not yet started) run at low thread priority: the parking loop enters through `or 1,1,1` at `0x07E00060` instead of `b .+4`, and a released thread sets medium priority (`or 2,2,2`) before entering XNU. Until now the waiting threads spun at normal priority and could take issue slots from the running thread on the same core.
- `machine_idle` is routed to `XenonSMPIdle`: about 10 µs at low priority with external interrupts off, then medium priority and interrupts on, as Tiger's `machine_idle` does without nap. Low priority never reaches an interrupt handler or another thread; pending interrupts wait up to 10 µs. The four prologue words are checked first; if they differ, the idle loop stays Tiger's.

XenonPlatform `55e43266be5d0fab9f80c73f005d401c`, no new kernel imports against `smp3a`. Profile `smp6a`: `audfix` (XenonAudio fix) with this XenonPlatform; `SMP6A.ELF` (MD5 `4159ec0d3b09965f561521f4b986a570`) + `XS6A.MKE` (MD5 `76b3c9f177cc22dc8bc5a23d71ce54e8`); the other 8 kexts are byte-identical to `audfix`.

Baseline on `audfix` (three CPUs, waiting threads at normal priority, no screensaver): one loop 4.58 s, three in parallel 4.60–4.62 s, six in parallel 9.14–9.27 s.

Test: `tools/host/smp6-test.sh` measures the same loop with 1, 3 and 6 CPUs in one boot, then stops and starts each secondary. Pass: `hw.ncpu` 6 with 1, 3, then 6 running; every running secondary takes decrementer ticks and fewer than 1,000 external interrupts per second; one loop with six CPUs at most 4.70 s; six loops finish in less than twice the three-loop time on three CPUs; each secondary stops (`hw.availcpu` 5, no ticks) and starts again with clocks at most 2 s apart; Ethernet checksums, desktop, three `say` runs at 3.0–5.0 s, no panic.

## 2026-11-25: SMP two-hour uptime test with three CPUs

Three CPUs from boot, display off, no user activity, same script as the two-CPU test (heartbeat every minute, load and Ethernet check every 10 minutes). The Xbox ran profile `audknb`: its XenonPlatform is byte-identical to `smp3a`; XenonAudio was the test build, switched to timer mode, and no audio played during the test.

**Result: pass, 0 failures.** 2 h 1 min (11:15–13:17, uptime 2 h 39 min at the end).

| Check | Result |
| --- | --- |
| Heartbeats | 113, none missed |
| `hw.availcpu`, WindowServer, Finder, Dock | 3, running at every heartbeat |
| 10 MiB Ethernet up and down, 13 checks | Checksums match every time |
| CPU 1 / CPU 2 external interrupts | 0–1 per second |
| CPU 1 / CPU 2 decrementer ticks | 176–504 per second |
| One busy process | 4.60–4.61 s |
| Three busy processes in parallel | 6.62–7.17 s each |
| Panic log | None |

The screensaver ran the whole time (load average about 1.0), so three loops shared the two remaining CPUs: 1.5 × 4.6 s ≈ 6.9 s, as measured.

## 2026-11-25: SMP stage 1b works, three CPUs (`smp3a`)

**Result: pass, 0 failures** (the two-hour uptime test with three CPUs passed later the same day, see above).

| Check | Result |
| --- | --- |
| Boot log | `SMP enabled for thread mask 0x15`, `released PIR 2`, `released PIR 4` |
| `hw.ncpu` / `hw.availcpu` | 3 / 3 |
| CPU 1 / CPU 2 over 5 s | 2,055 / 810 decrementer ticks, 0 external interrupts per second |
| One busy process | 4.58–4.59 s |
| Three busy processes in parallel | 4.63–4.67 s each, after the restarts 4.62–4.64 s |
| Stop CPU 2, then CPU 1 | `hw.availcpu` 2, the stopped CPU takes 0 ticks |
| Start again | `hw.availcpu` 3, ticks resume, clocks 0–1 s apart across 60 processes, Ethernet checksums match |
| WindowServer, Finder, Dock; panic log | Running; none |

## 2026-11-25: stage 1b profile `smp3a` (staged, not booted)

Same XenonPlatform binary as `smppk2` (`25f0e0441e5b606eac7647c976a0bd6f`), with `XenonSMPThread2` and `XenonSMPThread4`: PIR 0, 2 and 4, one thread per core. No code change was needed: CPU count, logical numbers, interrupt controller blocks, IPIs, mailboxes and parking are all per PIR. Profile `smp3a`: `SMP3A.ELF` (MD5 `72f2a4eef4760e465b7fac76cff8da4d`) + `XS3A.MKE` (MD5 `bfda9bdef09b0ed64eb22f2afef93449`). Its `kboot.conf` entry replaces `smppk2`'s (63 entries); `kboot.conf.before-smp3a.bak` boots `smppk2`.

## 2026-11-25: `smppark` on hardware, CPU 1 stops and starts; time base fix `smppk2`

**Boot stick:** the first `smppark` staging did not boot; only XeLL appeared. XeLL-Reloaded stores at most 64 boot entries (`MAX_KERNELS 64` in `source/lv2/kboot/kbootconf.h`) and does not check the count, so later entries overwrite memory after the table. `kboot.conf` already had 66 entries, and `smppark` made 67. With the owner's OK, the test entries `pmaprt2`, `pmapfast`, `pmaptrap` and `smpdef3` were removed from `kboot.conf` (their files stay on the stick), leaving 63. Keep `kboot.conf` at 64 entries or fewer.

**Stop/start test** (three rounds, `IOCPUState` set with `sudo xenon-cpu-start 1 stop` and `sudo xenon-cpu-start 1`): **pass, 0 failures, with one bug.**

| Check | Result |
| --- | --- |
| Stop | `processor_exit returned 0x0`, about 1 s. `hw.availcpu` 1, CPU 1 takes 0 decrementer ticks in 5 s |
| One / two busy processes while stopped | 4.70–4.72 s / 9.37–9.44 s (one CPU) |
| Start | `released PIR 2`, `processor_start returned ... state 3`, about 1 s. `hw.availcpu` 2, CPU 1 about 960–970 ticks in 5 s |
| Two busy processes after start | 4.59–4.67 s |
| Ethernet 10 MiB up and down | Checksums match in every round |
| WindowServer, Finder, Dock; panic log | Running throughout; none |

**Bug: each restart set CPU 1's time base back by the time it was stopped.** A busy loop measured −26.85 s after the first restart (32 s stopped) and −58.39 s after the second. Tiger's `cpu_sleep` saves the time base at `per_proc + 0x1B8`/`0x1BC`, and `cpu_init` (`0x93018`) writes it back on the next start when it is not zero. On Apple hardware the time base stops during sleep; on Xenon it keeps running. About 10 minutes after the test, with CPU 1 94 s behind CPU 0 after three restarts (`date` from different processes differed by 94 s, `mDNSResponder` logged `mach_absolute_time` going backwards), the owner found mouse and keyboard not responding and `system_profiler` hung. WindowServer, Finder and Dock were still running. That the clock skew caused the input failure is an inference, not proven. The system was shut down over SSH. Fix (`smppk2`): clear the saved value before parking. XenonPlatform MD5 `25f0e0441e5b606eac7647c976a0bd6f`, imports identical to `pmapfast`. Profile `smppk2`: `SMPPK2.ELF` (MD5 `0a0ba8982c3a1489abcdfedb5471f7a6`) + `XSP2.MKE` (MD5 `8f64b913723e910b0816d69f58d4e104`). Not yet booted.

## 2026-11-25: `smppark` build, CPU 1 can be stopped again (not booted)

Built on the G5, link-time imports identical to `pmapfast`. XenonPlatform MD5 `6069f8e71250249bcb2c4bc7b0f1e9a7`. Profile `smppark`: `SMPPARK.ELF` (MD5 `96dee5bd8edf9745bdfc61a6a9fff320`) + `XSPK.MKE` (MD5 `18ee08df08b09ea32f05cc2aa780e0b6`), with `XenonSMPThread2` and `XenonPmapFastScan`. All other kexts in the mkext are byte-identical to `XWOV.MKE`.

- Interrupt barrier (audit finding 1): `sync` before `interruptActive = 0`.
- Stopping a secondary CPU (audit finding 3). Tiger's `IOCPU::setProperty` (`0x2E299C`) accepts only lower-case `IOCPUState` values: `"running"` calls `processor_start` on a stopped CPU, `"stopped"` calls `haltCPU` on a running one. `haltCPU` calls `processor_exit` (resolved at runtime). Tiger then runs `processor_offline` → `cpu_sleep`, which tail-calls `quiesceCPU` on the CPU going offline and panics with "zombie processor" if it returns. `quiesceCPU` now blocks the thread's interrupt priority (`0x7C`), sets `SleepState` in its `per_proc` (which `cpu_exit_wait` waits for) and returns to the mailbox loop at `0x07E00064` in real mode with the MSR XeLL left there. A later start goes through the same release path as the first.
- `tools/smp/xenon-cpu-start <n> stop` (MD5 `d085ca0b62ac4f27b9f42983871f23d2`).

Finding while reading Tiger: shutdown and restart do not stop CPUs. `host_reboot` → `halt_all_cpus` → `PEHaltRestart`. The empty `quiesceCPU` therefore did not cause the display error at shutdown.

## 2026-11-25: SMP two-hour uptime test (`smp1c`)

Two CPUs from boot, display off, no user activity. A script on the Linux host checked the Xbox every minute and ran a load and Ethernet check every 10 minutes.

**Result: pass.** 2 h 1 min (06:18–08:19, uptime 2 h 7 min at the end).

| Check | Result |
| --- | --- |
| Heartbeats | 113, none missed |
| `hw.availcpu`, WindowServer, Finder, Dock | 2, running at every heartbeat |
| 10 MiB Ethernet up and down, 13 checks | Checksums match every time |
| CPU 1 external interrupts | 0–6 per second (IPIs only) |
| CPU 1 decrementer ticks | 177–499 per second |
| One busy process | 4.58–4.72 s |
| Two busy processes in parallel | 4.63–4.66 s for the first two checks, then 8.79–9.20 s |
| Panic log | None |

The parallel result changed at about 06:30, when the screensaver started: `ScreenSaverEngine` used about 83% of one CPU (44 minutes of CPU time by 07:22), and the load average stayed near 1.0. With that load on one CPU, two loops sharing the other take twice as long. Total CPU use was about 48%, so both CPUs were scheduled. The screensaver load made this a mixed-load test rather than an idle one.

## 2026-11-24: Ethernet slowdown investigation on two CPUs (`smp1c`)

Read-only measurements on the running two-CPU system, around 50 MiB transfers each way over SSH (5.13 MiB/s up, 5.52 down):

| Measure | Result |
| --- | --- |
| TCP data retransmitted, retransmit timeouts, bad checksums | 0 |
| Completely duplicate packets received | +34 over about 100 MiB |
| External interrupts, CPU 0 (all Ethernet) | +187,533 in about 19 s, about 9,900/s |
| External interrupts, CPU 1 (IPIs) | +1,824, about 96/s |
| `sshd` CPU during an SSH download | 93–99% of one CPU |

**Ruled out:** packet loss, driver errors and an IPI storm. **SSH throughput is limited by `sshd`'s encryption on one thread**, so it falls when that thread runs slower or waits longer. With two CPUs, `sshd` can run on CPU 1 while all Ethernet interrupts and the network stack run on CPU 0. Cross-core data movement or lock handoff in Tiger's network stack would fit that, but it is not measured.

An unencrypted HTTP comparison failed: the Python 2.3 HTTP server did not stay up when started over SSH, so no HTTP number was taken.

## 2026-11-24: SMP stage 1a starts the second CPU during boot

Profile `smp1c`: `SMP1C.ELF` (MD5 `5fdd5ed6513788c6f18ea50db78f9b16`) + `XS1C.MKE` (MD5 `f37da1fb64f499654397eb73c4b4de63`). Same XenonPlatform binary as `smpdef3` (`343a539d3665d6af20677955410a66a1`), with `XenonSMPThread2` and `XenonPmapFastScan` and without `XenonSMPDeferStart`.

**Result: pass.** This is the boot that hung as `smp1b` before the interrupt storm fix.

| Check | Result |
| --- | --- |
| Boot log | `SMP enabled for thread mask 0x5`, `released PIR 2` |
| `hw.ncpu` / `hw.availcpu` | 2 / 2 after boot |
| One busy process | 4.58 s |
| Two busy processes in parallel | 4.65 s and 4.66 s |
| CPU 1 over 3 s | 2 external interrupts, 1,244 decrementer ticks |
| WindowServer, Finder, Dock | Running, no panic log |
| Ethernet 50 MiB | Checksums match, 5.46 MiB/s up, 5.39 MiB/s down (still slow, see open items) |
| Tiger GPU files | Unchanged |

Audio, mouse and keyboard were confirmed by the owner on `smpdef3` with the same binary, not re-checked on this boot.

Open: while shutting down the previous two-CPU session (`smpdef3`), the owner saw an error mentioning a buffer on the desktop. `system.log` has no entry for it. `XenonCPU::quiesceCPU` and `haltCPU` are still empty, so shutdown does not stop CPU 1 cleanly. That is the first suspect.

## 2026-11-24: SMP stage 1a works, two CPUs

Branch `claude/smp`, commit `c6155da`. Profile `smpdef3`: `SMPDEF3.ELF` (MD5 `74abf14e8f848fa66930fd891016b7f4`) + `XSD3.MKE` (MD5 `f42bc9b0c4784482555df2fdb2d3a7a6`). XenonPlatform MD5 `343a539d3665d6af20677955410a66a1`, with `XenonSMPThread2`, `XenonSMPDeferStart` and `XenonPmapFastScan` set and link-time imports identical to `pmapfast`. Tiger's link check passed.

Pass criteria for stage 1a: `hw.ncpu` = 2; both CPUs run work; a stress test finishes; SSH, WindowServer, Finder, Dock, Ethernet, audio, mouse and keyboard keep working. The multi-hour uptime test is still open.

**Result: pass, except the uptime test and an Ethernet slowdown.** The owner confirmed audio, mouse and keyboard.

| Check | Result |
| --- | --- |
| Boot | Single CPU, `hw.ncpu` 2, `hw.availcpu` 1 |
| `sudo ./xenon-cpu-start 1` | `released PIR 2`, `hw.availcpu` 2 |
| One busy process | 4.59 s |
| Two busy processes in parallel | 4.76 s and 4.74 s |
| CPU 1 over 3 s | 779 DSI, 2 external interrupts (IPIs), 1,312 decrementer ticks, 1,431 system calls |
| 4 busy processes + 200 MiB of disk writes | All finished (about 122 s each), file MD5 correct, no panic |
| WindowServer, Finder, Dock | Running throughout |
| Ethernet, 3 runs | Checksums match; 5.52–5.65 MiB/s up, 5.80–5.91 MiB/s down (single CPU: 7.3–7.8 / 8.9–9.3) |

**Open: Ethernet is about 25–35% slower with two CPUs.** The cause is not measured yet.

## 2026-11-24: deferred SMP start, CPU 1 runs but storms on external interrupts

Profiles `smpdefer` (`5d20c9f`) and `smpdef2` (`c645908`): `XenonSMPThread2` + `XenonSMPDeferStart`. Both booted single-CPU with `hw.ncpu` 2 and `hw.availcpu` 1, and PIR 2 registered stopped. Tiger's `IOCPU::setProperties` only handles `IOCPUState` = `Stopped`, so `smpdef2` adds a `XenonCPU::setProperties` override.

On `smpdef2`, `sudo ./xenon-cpu-start 1` over SSH logged `Starting deferred CPU PIR 2`, `released PIR 2` and `processor_start returned … state 3`, and `hw.availcpu` became **2**. The system stayed up. But CPU 1 did no work: one busy process took 4.74 s, and two in parallel took 9.52 s and 9.60 s. The load average stayed at 1.00.

Per-CPU data via `/dev/kmem` (`PerProcTable` at `0x365000`; CPU 1's data at virtual `0x01161000`), diffed over 3 s. Counters from `hwCtr` at offset `0x800`:

| Counter | CPU 0 | CPU 1 |
| --- | --- | --- |
| DSI (`0x80C`) | +1,594 | 0 |
| External interrupts (`0x814`) | +40 | **+883,362** |
| Decrementer (`0x824`) | +394 | 0 |
| System calls (`0x830`) | +2,721 | 0 |

**CPU 1 is stuck in an external interrupt storm.** Likely cause: the secondary handler ended with EOI plus auto-update, which reopened PIR 2's block, and the Xenos vector held toward PIR 2 fired again at once. Fix: secondaries send a plain EOI and restore priority `0x74` themselves.

## 2026-11-24: SMP stage 1a retry hangs, IC priority probe

Profile `smp1b` (commit `37ebfeb`, secondaries at priority `0x74`): **fail.** The owner saw the boot hang before the desktop, and the Xbox did not answer ping or SSH. That boot left no `system.log` entries at all, so it stopped before the logger started. `pmapdef` was restored on this computer and booted normally.

IC priority probe (`XenonSMPProbe` IC mode, real-mode 64-bit access, on the running `pmapdef` system). CPU 0 sent IPIs to the parked PIR 3 and read PIR 3's acknowledge register:

| Priority | Vector `0x78` | Vector `0x70` |
| --- | --- | --- |
| `0x00`, `0x40` | delivered | delivered |
| `0x70` | delivered | latched only |
| `0x74`, `0x77` | delivered | latched only |
| `0x78`, `0x7C` | latched only | latched only |

**A vector is delivered only when it is above the block priority.** So `0x74` passes IPIs, and the `smp1b` hang is not an IPI filter problem. XeLL had already left PIR 3's block at ID 8, priority `0x74`.

Interpretation: in `smp1a`, PIR 2 died in its first interrupt. In `smp1b` it survived startup, and something in early boot then stalled with two CPUs. Next: start the secondary CPU after boot (`XenonSMPDeferStart`) and watch `system.log` live over SSH, so a failure leaves CPU 0 and its logs reachable.

## 2026-11-24: SMP stage 1a, second CPU starts, then panics on a GPU vector

Branch `claude/smp`, commit `70e2a45`. Profile `smp1a`: `SMP1A.ELF` (MD5 `c70dbdc9815a84606360970ea0551072`) + `XS1A.MKE` (MD5 `0b703b4ebd57dcf694927013158b4cfa`). XenonPlatform MD5 `b3164d6416bf4aa22c075bc49ea9e57c`, with `XenonSMPThread2` and `XenonPmapFastScan` set and link-time imports identical to `pmapfast`.

**Result: partial.** The release routine, the trampoline and XNU's start path all worked. The log shows `SMP enabled for thread mask 0x5` and `released PIR 2`, and `sysctl hw.ncpu` and `hw.availcpu` report 2. Tiger reached the desktop with SSH, WindowServer, Finder and Dock running. Right after the release, XNU logged `No debugger configured - dumping debug information`, and the owner saw the panic screen.

Diagnosis without a panic log (no NVRAM): the system kept running on CPU 0, so the panic returned. `/dev/kmem` showed `panicstr` cleared and `panic_caller` = `0x180214C8`. XenonPlatform loads at `0x1801F000` with its text one page in, so the caller is text offset `0x14C8`: the return from `panic("Got Xenons here!")` in `XenonInterruptController::handleInterrupt`. **PIR 2 received the Xenos vector `0x58`** because its interrupt block was opened with priority 0.

Fix: secondary threads use priority `0x74`, which admits only the IPI vector `0x78` (0 accepts all, `0x7C` blocks all, as in libxenon). Any other vector on a secondary is acknowledged and dropped instead of panicking.

## 2026-11-24: SMP thread state and time base probe

`XenonSMPProbe` SPR mode, loaded by hand on the running `pmapdef` system. Each parked thread stored its registers at `0x07E00C00 + PIR * 0x40`, and the area was restored afterwards. The system stayed up.

| Register | PIR 0 (Tiger) | PIR 1–5 (parked) |
| --- | --- | --- |
| `MSR` | `1000000000009030` | `9000000002003000` (64-bit, hypervisor, real mode) |
| `HID0` | `0` | `0` |
| `HID1` | `9c30104000000000` | same |
| `HID4` | `00003f0000000000` | same |
| `HID6` | `0001803800000000` | same |
| `LPCR` | `2` | `2` |
| `HRMOR` | `0` | `0` |

Time base: the five values, read back to back before PIR 0's own read, trailed it by 0x246, 0x1F7, 0x192, 0x93 and 0x33 ticks (pass 1: 0x1A3, 0x142, 0xE5, 0x9B, 0x32). The difference shrinks with read order, so it is read latency, not offset. **All six time bases are synchronized.** XNU's `__start_cpu` and `cpu_sync_timebase` both write the time base, so the design avoids both writes.

## 2026-11-24: SMP probe of the parked secondary threads

Branch `claude/smp`. `XenonSMPProbe` is a diagnostic kext, not part of the package. It was loaded by hand with `kextload` on the running `pmapdef` system and unloaded afterwards. Its results go to `system.log`, because `ioreg` stops at the IODTNVRAM entry before reaching it.

Background: XeLL enters a loaded image with thread 0 at offset `0x0` and the other threads at offset `0x60` (libxenon `startup_from_xell.S`). OpenBIOS is linked at `0x07E00000`, outside XNU's memory, and parks them in `b .` at `0x07E00060`. `/dev/mem` returns zeros for physical memory on this system, so userland cannot read it.

Read-only result: `0x07E00000` holds `480017f4 60000000 5f617267 00000001` (branch to OpenBIOS entry, XeLL argument marker). `0x07E00060` holds `48000000` (`b .`), and `0x64-0xFF` is empty.

Release probe: the probe wrote a counting loop at `0x64-0x80`, pointed `0x60` at it for 200 ms, then restored `b .`. Each thread counted at `0xC0 + PIR * 4`.

| PIR | After 100 ms | After 200 ms | Parked (+10 ms and +110 ms) |
| --- | --- | --- | --- |
| 0 (Tiger) | 0 | 0 | 0 |
| 1 | 0x071141 | 0x0C8178 | 0x0C8548, unchanged |
| 2 | 0x1907BE | 0x34EE1E | 0x34FF88, unchanged |
| 3 | 0x18FD50 | 0x34C25A | 0x34D3AC, unchanged |
| 4 | 0x1A443B | 0x313F4F | 0x316073, unchanged |
| 5 | 0x1A553C | 0x31865E | 0x31A792, unchanged |

**Result: all five secondary threads are alive at physical `0x07E00060` in real mode and can be redirected and parked again.** PIR 1 runs slower because it shares core 0 with Tiger. The system stayed up, with SSH, WindowServer, Finder and Dock running.

## 2026-11-24: default build test before merge

Branch `claude/pmap-patcher`, commit `3867c58`. Profile `pmapdef`: `PMAPDEF.ELF` (MD5 `e3d46967bd32f0f76c14acffe10e8c62`) + `XPDF.MKE` (MD5 `bf1817b9b00034e59634d297c238bb3b`, 437,664 bytes). XenonPlatform MD5 `3ac25cc11f8b0f7d25d01ca62136652e`, built from the repository `Info.plist` with only `XenonPmapFastScan` set. Tiger's link check passed.

Pass criteria, set before the run: Tiger boots; only the fast scan is configured; launches stay at fast-scan times; a 50 MiB Ethernet transfer keeps its checksum; audio is audible; Tiger GPU files unchanged.

**Result: pass.** The owner heard the audio and approved the merge.

| Check | Result |
| --- | --- |
| Boot, SSH, WindowServer, Finder, Dock | Pass, no panic or new crash reports |
| XenonPE settings | `XenonPmapFastScan = Yes` only |
| Warm launch medians | Terminal 1.09 s, TextEdit 1.33 s, Safari 1.71 s, Calculator 1.64 s |
| Ethernet up / down | 7.77 / 9.32 MiB/s, checksums match |
| Tiger GPU files | Unchanged |

Without statistics, scan counters are not published. The launch times match the fast-scan run, against 1.36–2.15 s without it.

## 2026-11-24: app launch times with and without the fast scan

Same XenonPlatform binary (`3ac25cc11f8b0f7d25d01ca62136652e`) in both runs, with the commpage hook and statistics on. Only `XenonPmapFastScan` differs. `pmapslow`: `PMAPSLOW.ELF` (MD5 `eb92668c947ebe2184d1a8ce59142876`) + `XPSL.MKE` (MD5 `3877cb5e870b7cf4b7476009c307d560`), fast scan off. `pmaprt2`: fast scan on.

Method: fresh cold boot for each run, no user activity, 20 s settle. Per app, one cold launch (first after boot) and five warm launches, timed from `tell application to activate` until the app answers Apple events. Scan time is the patcher's own counter during that interval.

Pass criterion from the brief: measurably faster app launch.

**Result: pass.** Warm launches are 10–18% faster, cold launches 8–17%.

| App | Cold off | Cold on | Warm median off | Warm median on | Warm saving | Scan per warm launch off / on |
| --- | --- | --- | --- | --- | --- | --- |
| Terminal | 1.84 s | 1.58 s | 1.36 s | 1.11 s | 0.25 s | 658 / 15.0 ms |
| TextEdit | 1.50 s | 1.38 s | 1.54 s | 1.36 s | 0.18 s | 494 / 12.4 ms |
| Safari | 2.28 s | 1.90 s | 2.15 s | 1.85 s | 0.31 s | 655 / 13.8 ms |
| Calculator | 2.32 s | 2.04 s | 1.82 s | 1.64 s | 0.19 s | 513 / 12.6 ms |

About 1 minute after power-on, scan time was 9.21 s without the fast scan and 0.28 s with it. The launch saving is smaller than the scan saving because some scanning happens after the app first answers. Each configuration was measured in one boot. Finder was not measured.

## 2026-11-24: executable mapping survey

Read-only survey on the running `pmaprt2` system with Terminal, TextEdit and Safari open: `vmmap` of all 47 processes, 1,461 executable regions.

| Executable regions | Result |
| --- | --- |
| File-backed images | 212, all Mach-O (thin or fat), 0 other files |
| Anonymous (`VM_ALLOCATE`) | Present in 2 processes |

**Conclusion: the data-rewrite case has no exposure in normal use.** It needs a non-Mach-O file mapped executable, and none was found. Anonymous executable pages are zero-filled when first mapped, so the map-time scan finds no data in them.

A fix would need the kernel to track which mappings come from Mach-O images, with invalidation when mappings change. A stale entry would leave real dcbz unpatched, which clears 128 bytes instead of 32. That risk outweighs the measured exposure, so this stays a documented limit.

## 2026-11-24: commpage hook stage two passes

Profile `pmaprt2`: `PMAPRT2.ELF` (MD5 `1dcd23a14b0e67eb9656a3ae11868aa0`) + `XPR2.MKE` (MD5 `a1b83b3f61d5dcbdc4d82200afc9065d`, 437,664 bytes). Same XenonPlatform binary as `pmaprt1` (`3ac25cc11f8b0f7d25d01ca62136652e`), with the flush entry branch enabled. Tiger's link check passed.

Pass criteria, set before the run: Tiger boots; status 1; generated `dcbz` through the official flush clears 32 bytes; a clean range stays unchanged; no hook failures; apps launch; a 50 MiB Ethernet transfer keeps its checksum; audio is audible.

**Result: pass.** The owner heard the audio.

| Check | Result |
| --- | --- |
| Boot, SSH, WindowServer, Finder, Dock | Pass, no panic or new crash reports |
| Hook status | 1 |
| Generated `dcbz`, official `sys_icache_invalidate` | 32 bytes (128 before the hook) |
| Generated `dcbzl` | 128 bytes |
| Clean 4 KB range, unaligned and zero-length flushes | 0 changed |
| Terminal, TextEdit and Safari launch and quit | Pass |
| Hook calls from boot and these launches | 0, apart from the test's 2 words, with 0 failures |
| Ethernet up / down | 7.56 / 9.09 MiB/s, checksums match |
| Tiger GPU files | Unchanged |

No Tiger program in this sample generated `dcbz` code at runtime. Code flushed directly with `icbi` is still not covered.

## 2026-11-24: commpage hook stage one passes

Branch `claude/pmap-patcher`, commit `32db185`. Profile `pmaprt1`: `PMAPRT1.ELF` (MD5 `6bcc03c76e3643b68f3bff3265f01c0f`) + `XPR1.MKE` (MD5 `a7344a62a77e2bf2280c03b5908b57a6`, 437,696 bytes). XenonPlatform MD5 `3ac25cc11f8b0f7d25d01ca62136652e`, with link-time imports identical to `pmapfast`. Stage one: stub and machine call installed, flush entry unchanged.

Pass criteria, set before the run: Tiger boots; status 5; flush entry unchanged; the stub called directly makes generated `dcbz` clear 32 bytes and `dcbzl` 128; a clean range stays unchanged.

**Result: pass.** SSH, WindowServer, Finder and Dock run, with 0 fast-scan mismatches and unchanged Tiger GPU files. **The boot failures came from the link-time imports.**

| Check | G5 | Xbox |
| --- | --- | --- |
| Status | n/a | 5 |
| Flush entry `0xFFFF8520` | n/a | `7c842379`, unchanged |
| Generated `dcbz`, stub called directly | 32 bytes | 32 bytes, word patched |
| Generated `dcbzl`, stub called directly | 128 bytes | 128 bytes, word patched |
| Clean 4 KB range, unaligned and zero-length flushes | 0 changed | 0 changed |
| Hook counters | n/a | 2 calls, 2 words, 0 failures |
| Generated `dcbz`, official flush (not hooked yet) | 32 bytes | 128 bytes |

## 2026-11-24: BSD dependency test fails

Profile `pmapbsd`: the same binary as `pmapsym` (MD5 `4ece2e83391510dcfe674b2c3781c8a0`) with `com.apple.kpi.bsd` 8.0.0 added to `OSBundleLibraries`. Not committed. `XPBS.MKE` 435,264 bytes (MD5 `768ca72538c5657f4044030322c95172`), `PMAPBSD.ELF` MD5 `352a20bc7c3d8119151db578103b65de`.

**Result: fail.** The owner reported that the cold boot failed. Declaring the BSD KPI does not make these imports safe for XenonPlatform. Instead of narrowing which symbol is at fault, the hook now resolves `copyin` and `copyout` at runtime by exact name and no longer uses `OSIncrementAtomic`. Its link-time imports must match the booting `pmapfast` build exactly.

## 2026-11-24: symbol test fails

Profile `pmapsym`: the `pmapfast` code plus unused references to `copyin`, `copyout` and `OSIncrementAtomic`. Not committed. XenonPlatform MD5 `4ece2e83391510dcfe674b2c3781c8a0`, `XPSY.MKE` 435,232 bytes (MD5 `d6f35b3564b1e4cbb2babbf764d5730e`), `PMAPSYM.ELF` MD5 `077b2ca881f50c38e55dde1777e65e08`. Tiger's `kextload -n -t -z` accepted it.

**Result: fail.** The owner reported that the cold boot failed. **Importing these symbols is enough to break the boot, even though the code never runs.**

Likely cause: XenonPlatform declares only `com.apple.kernel.iokit`, `libkern` and `mach` 1.1. The GPU kexts that import `copyin` also declare `com.apple.kpi.bsd`. The boot-time linker probably cannot resolve `copyin` and `copyout` for XenonPlatform, so the platform expert does not load. Tiger's offline link check does not catch this. It may also explain earlier unexplained boot failures after a kext gained new imports. Next test: the same build with a `com.apple.kpi.bsd` dependency.

## 2026-11-24: size test boots

Profile `pmappad`: the `pmapfast` code (`68a141c`) plus 8 KB of unused, incompressible data. Not committed, built in `~/osx360-build/pad` on the G5. XenonPlatform 111,472 bytes (MD5 `65582f4198fde1209fd4ed4627043668`). `XPPD.MKE` 444,352 bytes (MD5 `c8efd4bc1def9b620566027562b6427b`), `PMAPPAD.ELF` MD5 `1d43fa5ae63d2006b05a51e7db7ba075`. Tiger's link check was skipped because the Xbox was down. The G5 unpacked the archive, and all other kexts are byte-identical.

**Result: pass.** SSH, WindowServer, Finder and Dock run, with 0 fast-scan mismatches and unchanged Tiger GPU files. **Binary or archive size alone does not cause the failure.**

Compared with this working code, the failing binary imports `_copyin`, `_copyout` and `_OSIncrementAtomic`, and it has a larger `__text` section (0x7F28 against 0x756C). Next test: the `pmapfast` code with unused references to those three symbols.

## 2026-11-24: hook-off boot failure

Profile `pmapnof`: `PMAPNOF.ELF` (MD5 `4e33079bf18b61d0f5470edac541db93`) + `XPNF.MKE` (MD5 `9313aa4a8ca85acf1c5324c48ac9f1ba`, 437,248 bytes). Same XenonPlatform binary as `pmapchk` (MD5 `4d8bef5784d88d0a094295bdb21214b1`), with `XenonPmapFlushPatch` absent, so no hook code runs.

**Result: fail.** The owner reported that the cold boot failed. The crash does not depend on running the hook. It follows the build itself.

XenonPlatform binary sizes: 97,656 (`pmapstat`), 100,724 (`pmaptrap`) and 103,240 bytes (`pmapfast`) boot; 107,612, 108,000, 108,360 and 108,692 bytes fail. Next test: the `pmapfast` code (`68a141c`) with 8 KB of unused padding. If it fails, size is the trigger.

## 2026-11-24: commpage hook check-only boot failure

Branch `claude/pmap-patcher`, commit `874326e`. Profile `pmapchk`: `PMAPCHK.ELF` (MD5 `6b8223bd751c170645c2df9c5cc4ab46`) + `XPCK.MKE` (MD5 `1b1f102d063105b488003f96e5cc5635`, 437,280 bytes). XenonPlatform binary MD5 `4d8bef5784d88d0a094295bdb21214b1`. This build runs the install checks and writes nothing.

**Result: fail.** The owner reported that the cold boot failed. The installer's writes are therefore not required for the failure.

Archive sizes so far: `XPMF.MKE` 435,136 bytes boots; `XPMC.MKE` 436,960, `XPS1.MKE` 437,152 and `XPCK.MKE` 437,280 fail. All occupy 107 pages. The remaining suspects are the read-only install checks and the larger XenonPlatform binary.

## 2026-11-23: commpage hook stage one boot failure

Branch `claude/pmap-patcher`, commit `995ab7a`. Profile `pmapst1`: `PMAPST1.ELF` (MD5 `1a35a0003055066862e8d5889364a60f`) + `XPS1.MKE` (MD5 `a90cae07669798812bb7d482d7b957c5`). XenonPlatform binary MD5 `91010d34fc4f96b639c87b039d7cb2f7`. This build installs the stub and machine call and leaves the commpage flush routine unchanged.

**Result: fail.** The owner reported that the cold boot crashed. Tiger's logs have no entry for it, and there is no `panic.log` or new crash report, so it died before the logger started.

Recovery on 2026-11-24: `kboot.conf` was restored from `kboot.conf.before-pmapst1.bak` on this computer, then `pmapfast` cold booted with SSH, WindowServer, Finder and Dock running, 0 fast-scan mismatches and unchanged Tiger GPU files.

The owner sees a brief memory-like pattern just before the desktop appears. It coincides with WindowServer opening the framebuffer. The owner has seen it before these patcher builds, so it is not caused by them. Before the boot, all original `OSX360BOOT` files except the intentionally changed `kboot.conf` matched the session baseline, and the Tiger GPU files were unchanged.

## 2026-11-23: commpage flush hook boot failure

Branch `claude/pmap-patcher`, commit `b1848dc`. Profile `pmapflush`: `PMAPFLSH.ELF` (MD5 `c53fa6433bca45008c5c6f7d191f710e`) + `XPMC.MKE` (MD5 `8a556ce5f21bc77b7f59287a6be999ee`). XenonPlatform binary MD5 `4892fb515ac703006724ee5c7a794328`.

**Result: fail.** Two cold boots ended with block corruption on the display and no ping or SSH. Tiger's `system.log`, `wtmp` and crash logs have no entry for either boot, and there is no `panic.log`. The hook installs before the logger starts, so the missing logs do not clear it.

Recovery: `kboot.conf` was restored from `kboot.conf.before-pmapflush.bak` on this computer, then `pmapfast` cold booted with SSH, WindowServer, Finder and Dock running and 0 fast-scan mismatches.

Checks on the running `pmapfast` system: `commPagePtr32` is `0x1A2DA000`, the expected flush words are present there, the stub area is zero, and machine-call slots 14 and 15 are empty. The archive uses 107 pages, the same as the working `XPMF.MKE`. The cause is not identified.

The block pattern may be a general sign of an early hang, because `refreshFramebuffer` converts the console image into the tiled scanout. This is an inference and has not been tested.

## 2026-11-23: text-only patching survey

Read-only survey of `/System`, `/usr`, `/bin`, `/sbin`, `/Applications` and `/Library` on the Xbox: 4,454 PowerPC Mach-O slices. Home folders were not scanned.

| Location of words matching the patch mask | Words | Meaning |
| --- | --- | --- |
| `__TEXT,__text` | 680 | Code section |
| `__TEXT,__textcoal_nt` (libGLImage) | 24 | Code section, flagged as instructions |
| `__TEXT,__const` (GLEngine) | 39 | Inside named code routines such as `gleBlockClear` |
| `rw-` segments and `__LINKEDIT` | 55 | Not mapped executable in normal use |

**Conclusion: a `__TEXT,__text`-only patcher would be unsafe.** It would miss the 63 real or code-like matches in the other two sections, and each missed `dcbz` would clear 128 bytes instead of 32.

Exposure test on the running `pmapfast` profile, with the G5 as reference:

| Case | G5 | Xbox |
| --- | --- | --- |
| Word in `rw-` `__DATA` | Unchanged | Unchanged |
| Word in `rw-` anonymous memory | Unchanged | Unchanged |
| Data word in a file mapped `r-x` | Unchanged | **Rewritten** |
| Same word through `read()` while cached | Unchanged | **Rewritten** |
| `dcbz` generated in an already-mapped `rwx` page | Clears 32 bytes | **Clears 128 bytes** |

Both Xbox failures also apply to the original patcher logic. Whether a rewritten file-backed page can reach the disk was not tested.

No-execute probe: private pages mapped `rw-`, `r--`, `r-x` and `rwx` all executed on both the Xbox and the G5. The patcher only scans mappings entered with execute permission, so code run from a `rw-` or `r--` page is not patched either.

Hardware controls, from the Cell Broadband Engine Programming Handbook v1.11 (sections 6.1.6.4 and the alignment interrupt section). This documents the related Cell PPE, not Xenon itself:

- `dcbz` always operates on the 128-byte cache line. No 32-byte mode is documented, and `HID5` does not appear.
- `dcbz` raises an alignment interrupt only on caching-inhibited storage or with the L1 data cache disabled (`HID4[en_dcway] = 0000`). Neither is practical system-wide.
- `HID4[force_ai]` covers misaligned load/store cases and does not list `dcbz`.

## 2026-11-23: dcbz trap cost

User-space benchmark on the running `pmapfast` profile, 1,000,000 iterations, best of 3 runs. The G5 is the behaviour reference.

Pass criteria, set before the run: `dcbz` clears exactly 32 bytes and `dcbzl` exactly 128, matching the G5; each emulated instruction causes one trap.

**Result: pass.** Both machines cleared 32 and 128 bytes with 0 wrong bytes. Each 3-run set took exactly 3,000,000 traps, and the plain-store runs took 0.

| Operation | G5 | Xbox |
| --- | --- | --- |
| `dcbz` (32 bytes) | 6.0 ns | 1,365.9 ns, emulated |
| `dcbzl` (128 bytes) | 10.0 ns | 1,405.5 ns, emulated |
| 8 word stores (32 bytes) | 12.8 ns | 34.2 ns |
| 32 word stores (128 bytes) | 55.3 ns | 95.1 ns |

On the Xbox, an emulated `dcbz` costs about 40x the equivalent stores, and `dcbzl` about 15x. At about 1.4 µs per trap, the 1,291,720 traps in the first 2 minutes cost about 1.8 s. This is an estimate from a tight loop and an upper bound on the trap count. The benchmark added 2 patched words to the running system's counter.

## 2026-11-23: fast dcbz page pre-scan

Branch `claude/pmap-patcher`, commit `68a141c`. Profile `pmapfast`: `PMAPFAST.ELF` (MD5 `013d06693230d7d62c91d245c62e1987`) + `XPMF.MKE` (MD5 `ade8d960f1474cc310620d2c9d9957e9`). XenonPlatform binary MD5 `459481437fec38789a366cdce9b52184`. All other kexts are byte-identical to `XWOV.MKE`.

Pass criteria, set before the run: Tiger boots; SSH, WindowServer, Finder and Dock run; 0 mismatches on sampled clean pages; the same 41 words are patched; clean-page scan cost is under 80 µs; a 50 MiB Ethernet transfer keeps its checksum; audio is audible.

**Result: pass.**

| Measure | `pmaptrap` | `pmapfast` |
| --- | --- | --- |
| Pages scanned, about 2 minutes after power-on | 29,853 | 29,926 |
| Scan time | 12.11 s | 0.30 s |
| Average per page | 405 µs | 10 µs |
| Terminal launch scan time | 0.38 s | 0.010 s |
| TextEdit launch scan time | 0.30 s | 0.008 s |
| Words patched | 41 | 41, same addresses and values |
| Sampled clean pages rechecked | n/a | 1,871, 0 mismatches |
| Ethernet up / down | 7.27 / 8.92 MiB/s | 7.84 / 9.17 MiB/s |

The fast-scan time excludes the sampled rechecks, which exist only in statistics builds. Real app launch time was not measured.

## 2026-11-23: dcbz trap counter and word classification

Branch `claude/pmap-patcher`, commit `187302c`. Profile `pmaptrap`: `PMAPTRAP.ELF` + `XPMT.MKE` (MD5 `173591843f35f806152e4f352d93f748`). XenonPlatform binary MD5 `f98b5bc99754af99a13a9a74fc8c4a40`. All other kexts are byte-identical to `XWOV.MKE`.

Pass criteria, set before the run: Tiger boots; SSH, WindowServer, Finder and Dock run; the trap counter is present and app launches still work; the log holds one entry per patched word; a 50 MiB Ethernet transfer keeps its checksum; audio is audible.

**Result: pass.** Ethernet ran at 7.27 MiB/s up and 8.92 MiB/s down with matching checksums. The owner heard the audio.

| Measure | Value |
| --- | --- |
| Emulator traps about 2 minutes after power-on | 1,234,696 (upper bound on dcbz traps) |
| Terminal launch | up to 83,936 traps |
| TextEdit launch | up to 191,094 traps |
| Patched words | 41: 35 `dcbz`, 6 `dcbzl` |
| Location | All in CoreGraphics `__TEXT,__text` |
| Functions | `CGSFillDRAM64` 34, `vec128CGSFill8by1` 4, `vec128CGSFillDRAM64` 2, `CGSFillDRAM8by1` 1 |

No false positives occurred in this sample. Emulate64 clears 32 bytes for `dcbz` and 128 bytes for `dcbzl`, matching G5 behaviour.

File reads return the patched words while the page is cached, so a checksum of a patched library can differ from its on-disk bytes. The patcher logged unpatched originals after each cold boot, so these runs show no sign of patches reaching the disk.

## 2026-11-23: dcbz patcher counters

| Item | Value |
| --- | --- |
| Branch and commit | `claude/pmap-patcher`, `50964c4` |
| Profile | `pmapstat`: `PMAPSTAT.ELF` + `XPMS.MKE`, derived from `gpuwinoverlap` |
| Changed kext | XenonPlatform 0.0.5, binary MD5 `20299c5dcbc08060a54f34efaf7c4a83` |
| Other kexts | Byte-identical to `XWOV.MKE`, including XenonCoreGraphics 0.0.5d48 |
| `XPMS.MKE` MD5 | `26be692a767be2bd77c086b86fa4f2aa` |
| `PMAPSTAT.ELF` MD5 | `e4712d89231fbeed89725fc9daacea6a` |

Pass criteria, set before the run: Tiger boots; SSH, WindowServer, Finder and Dock run; all four counters appear and rise on app launch; a 50 MiB Ethernet transfer keeps its checksum; audio is audible.

**Result: pass.**

| Check | Result |
| --- | --- |
| Cold boot, SSH, WindowServer, Finder, Dock | Pass, no panic log |
| Counters | Pass, all four rise on app launch |
| Ethernet, 50 MiB each way | Checksums match, 7.18 MiB/s up, 8.96 MiB/s down |
| Audio | Pass, speech heard by the owner |

Patcher cost in the first 2 minutes after power-on:

| Measure | Value |
| --- | --- |
| Pages scanned | 36,885 |
| Pages changed | 4 |
| Words patched | 41 |
| Scan time | 14.75 s (737,686,672 ticks at 50 MHz), about 400 µs per page |
| Scan time at 46 s uptime | 9.47 s (22,877 pages) |
| Terminal launch | 2,157 pages, 0.83 s |
| TextEdit launch | 807 pages, 0.30 s |

Open points:

- The counters do not show whether the 41 patched words are real instructions or data.
- `ioreg -l` stops with "can't obtain properties" at the `options` (IODTNVRAM) entry. The original `gpuwinoverlap` profile does the same, so this test did not cause it.

Session end: `gpuwinoverlap` restored and cold booted. SSH, WindowServer, Finder and Dock run, and the counters are absent. All original `OSX360BOOT` files and Tiger GPU files match their session-start checksums. `XPMS.MKE`, `PMAPSTAT.ELF` and `kboot.conf.before-pmapstat.bak` remain on the USB as additions.
