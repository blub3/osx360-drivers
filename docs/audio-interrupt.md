# Xenon audio interrupt

Goal (brief backlog): replace XenonAudio's 200 µs polling timer with interrupt-driven position updates. Nothing public documents how the audio block acknowledges its interrupt: libxenon polls, and the Free60 Linux kernel only routes the line (PCI bridge IRQ 12, CPU vector `0x44`). Everything below was measured on the Xbox 360 Slim with Tiger 10.4.11 and `XenonAudioProbe` (hand-loaded, not in the package) on 2026-11-25, running `smp3a` (three CPUs).

## Cost of the polling timer

| State | Decrementer ticks/s (CPU 0 / 1 / 2) | CPU idle |
| --- | --- | --- |
| Idle | 461 / 194 / 196 | 94% |
| `say` playing | 2,057–2,086 / 2,218–2,303 / 2,334–2,499 | 84–86% |

About 5,000 extra timer interrupts per second while the engine runs, spread over all CPUs.

## Registers (audio BAR0 at physical `0xEA001600`, length `0x40`)

Two DMA channels with the same layout, 16 bytes each. XenonAudio and libxenon use channel 0 only.

| Offset | Channel 0 | Channel 1 |
| --- | --- | --- |
| `+0x00` / `+0x10` | Descriptor list address | `0x01ED1100`, inside Tiger's RAM (left by firmware) |
| `+0x04` / `+0x14` | State: bits 0–4 read pointer, bits 8–12 write pointer ("last valid"), bit 15 status, bits 16–31 bytes left in the current descriptor | `0x00009F1F`: read = write pointer, nothing left |
| `+0x08` / `+0x18` | Control: bit 24 Run; bits 2–4 written as `0x1C` at init; low bits read back as status | `0x1D08001C`: Run set |
| `+0x0C` / `+0x1C` | Format, `0x1C` | `0x02008406` |
| `+0x20`–`+0x34` | Values changing about 375 times per second (two changing 24-bit values with counters), probably output monitors | |

Each descriptor covers `0x800` bytes (512 frames, 10.7 ms at 48 kHz). The bytes-left field counts down in steps of `0x40` every ~0.33 ms.

Bridge register for IRQ 12 (`0xEA000040`): `0x00400000` while masked. With the line routed, it reads `0x01C00891`; bit 24 is set while the line is active.

## The interrupt

Method: the probe routed IRQ 12 to parked thread PIR 3 (external interrupts off, never takes them) and read PIR 3's acknowledge register every ~116 µs.

1. **The line was active in every sample**, while playing and while idle (15,000 of 15,000 samples). This is the "storm" in XenonAudio's TODO.
2. **Channel 1 holds it.** Clearing channel 1's Run bit released the line (1 of 200 samples pending). Channel 1 had stalled at its end with Run set.
3. **Channel 0, while playing, holds it too** until acknowledged. Writing `0x00`, `0x04` or `0x10` into the low Control byte (Run kept) did not change that.
4. **Control bit 3 is the per-descriptor completion status, cleared by writing 1.** Writing `0x08` into the low byte each time the line was active gave one short assertion per descriptor: gaps of 87–96 samples (10.7 ms), each at the start of a new descriptor (bytes left `0x0800`, read pointer +1).
5. When the read pointer reached the write pointer (starved), the line stayed active and `0x08` did not clear it; writing `0x1C` did.

Side effect: restoring channel 1's original Control value (Run set) started channel 1 reading descriptors from Tiger's RAM. It stopped by itself; the probe then cleared its Run bit.

## Panic during the probe session

During the probe session CPU 1 (PIR 2) stopped: 0 decrementer ticks and 0 interrupts, while CPUs 0 and 2 kept running, so SSH still worked. The owner saw the grey "You need to restart your computer" screen. The audio timer ran on CPU 1, so audio stalled and `say` processes hung in the kernel. Tiger recorded nothing: `panicstr`, `panic_caller`, `debug_buf_ptr` were 0, `debugger_cpu` was −1, and CPU 1's machine-check and reset counters were 0. No NVRAM, so no `panic.log`. **Cause unknown.** Main suspect: the probe's real-mode interrupt controller access (data translation off), tested before only with one CPU, now possibly running on CPU 1. The probe must not run again until this is understood. After a cold boot, three CPUs and audio worked normally.

## Design for the driver

- Behind a personality flag, timer remains the default and the fallback.
- At start: clear channel 1's Run bit, so it no longer holds the line.
- Keep the write pointer one descriptor behind the read pointer, so channel 0 never starves.
- Interrupt: on vector `0x44`, write channel 0's Control low byte with `0x1C` (Run kept) to acknowledge, then do what the timer does (time stamp on wrap, write pointer).
- Storm guard: if the interrupt rate goes far above one per descriptor, disable it and fall back to the timer.
- Fix `getAudioPosition`, which reads Control instead of State.

## First hardware test: profile `audirq` (2026-11-25)

`smp3a` (three CPUs) with XenonAudio `ce363791e581ae0b81259206442ace42` and `XenonAudioInterrupt`. Profile `audirq`: `AUDIRQ.ELF` (MD5 `3bd89f2ba26d15c457ec3a1670a1238b`) + `XAIQ.MKE` (MD5 `cd103198239fabd37244035d54c7eaa2`).

**Result: fail.** No storm, hang or panic, but **the owner heard crackles, dropouts and gaps.**

| Check | Result | Criterion |
| --- | --- | --- |
| Boot log | Interrupt mode enabled, channel 1 control `1D08001C` → `1C000003` | Pass |
| CPU 0 external interrupts, playing minus idle | +121 per second | 50–250: pass |
| Decrementer ticks, all CPUs, playing | 1,652/s against 819/s idle | At most twice idle (1,638): fail by 14/s |
| Five `say` runs ("Audio test after the restart.", 1.81 s of audio) | 3.29–3.30 s each (3.99 s with the timer build) | 3.0–5.0 s: pass |
| After playback | 90 external interrupts per second on CPU 0 | No storm: pass |
| Listening (owner) | Crackles, dropouts and gaps | **Fail** |

Compared with the timer build on the same system, playback added 833 decrementer ticks per second instead of about 5,750.

Suspects: the `0x1C` acknowledge written every descriptor (only bit 3 is known to be the descriptor status), and the position fix, which lets Tiger's engine erase behind the real position. Next: profile `audknb` with test switches (`XenonAudioTestKnobs`, `tools/audio/xenon-audio-set`) to compare acknowledge `0x08`/`0x1C`, position fix on/off and timer/interrupt mode in one boot.

## Listening rounds with `audknb` (2026-11-25)

Profile `audknb`: XenonAudio `e6f57823f78f913716225317f073f392` with `XenonAudioInterrupt` and `XenonAudioTestKnobs`, `AUDKNB.ELF` (MD5 `b5302bec0a8837924d82900b2e174827`) + `XAKB.MKE` (MD5 `c2f786cb855a914f4f5db5f4e673a5b0`). Sentence: "The quick brown fox jumps over the lazy dog, while the Xbox plays this sentence for the listening test.", three times.

| Round | Mode | Result |
| --- | --- | --- |
| A | Timer, original position code (the old driver's behaviour) | Clean, but the owner heard "fox jumps over the lazy dog, while the Xbox plays this sentence for the listening test test test": **the start is missing and the end repeats** |
| B | Interrupt, acknowledge `0x08`, original position code | **Kernel panic** (grey screen) as soon as playback started; the Xbox went off the network |

**Round A explains the glitches.** Tiger's IOAudioEngine assumes playback starts at frame 0, but XenonAudio never restarts the DMA channel: it continues at whatever descriptor it stopped on, so the start of a sound lands behind the play head. After the end, the original code reports a wrong position (control instead of state register), so the engine never erases the played part and the 341 ms buffer keeps looping ("test test test"). With the position fix, the engine erases behind the real position, which is not where it expects it, which fits the dropouts and gaps of the first interrupt test.

**Round B, second panic.** Acknowledging only bit 3 probably left another status (starved) set, so the level line stayed active and CPU 0 took the same interrupt continuously. The storm guard (`disableInterrupt` from the filter) did not stop it. No panic text: the Xbox was off the network and has no NVRAM. After a power cycle, the running driver was switched to timer mode and the stick's default set back to `smp3a` (`kboot.conf.before-revert-smp3a.bak` keeps the previous file).

Interrupt mode stays off until both panics are understood and the storm guard masks the line in the bridge itself.

## Restart the channel at every engine start (`audrst`)

XenonAudio `fbb13929625d5840146a16fee695f41b`: with `XenonAudioResetOnStart`, `startAudio` re-runs `setupSampleDescriptors` (clear the buffer, rewrite the descriptors, restart at descriptor 0) and resets the wrap detection. Profile `audrst`: timer mode only (no `XenonAudioInterrupt`), with the switches; `AUDRST.ELF` (MD5 `47d9255901ee5b14e2a08c0e3607a259`) + `XARS.MKE` (MD5 `7b1a05d5fde12b8450b8ab9975d83764`). Listening plan (before the test): reset on with the original position code, then reset on with the position fix; both should play the whole sentence once, without the repeated end.

### Listening rounds with `audrst` (2026-11-25)

Booted with `audrst` (three CPUs, desktop running, no panic; `XenonAudioTestKnobs` and `XenonAudioResetOnStart` present), all rounds in timer mode with reset on start. `xenon-audio-set` `7e13ad9c025d0824a9313109f25a3d42` installed on the Xbox (the old build is kept as `xenon-audio-set.noreset`). Pass: the whole sentence heard once each time, no missing start, no repeated end, no crackles.

| Round | Change | What the owner heard | Decrementer ticks/s, all CPUs, playing |
| --- | --- | --- | --- |
| C | Original position code | Still glitchy | 6,148 |
| D | Position fix | Clean, no repeated end, but "The quick" missing at the start | 4,852 |
| E | As D, 2 s of silence (`[[slnc 2000]]`) before each sentence | "The quick" still missing | |
| F | As D, one `say`: "Hello." and the sentence twice | "Hello" and the first "The quick" missing; **the second sentence clear, clean and complete** | |

**Reset on start plus the position fix fixes the buffer bugs:** the repeated end is gone, and continuous speech plays cleanly. Round C fails as expected: with the original code the reported position comes from the control register, which hardly changes, so the engine never erases behind the play head.

**The start of a sound is still lost, about 0.5–1 s,** but only the first sound after silence. Round E rules out the engine start: the engine and the DMA had been playing zeros for 2 s, and the start was still lost. Round F shows that once sound is playing, everything after it is complete. This fits an HDMI sink (TV or receiver) that mutes on digital silence and unmutes late; not confirmed. Checks: whether other sources on the same TV input lose their start, and whether a tiny non-zero signal (±1 LSB dither) in silence keeps the sound.

## Reset on start and position fix by default (`audfix`)

XenonAudio `1b5beed26cd550f414b1e2cb61ea1d32`: reset on start and the position fix are always on, timer mode, with the repository's `Info.plist` (no `XenonAudioInterrupt`, no `XenonAudioTestKnobs`). No new kernel imports against `audrst`. Profile `audfix`: `smp3a` (three CPUs) with this XenonAudio; `AUDFIX.ELF` (MD5 `9797c14a4ea9182ef782126e760eec88`) + `XAFX.MKE` (MD5 `4dbdaedd95f2bf26b7b201879b166b49`); the other 8 kexts are byte-identical to `smp3a`.

Pass criteria: the regression checks (SSH, WindowServer/Finder/Dock, Ethernet checksums, no panic); five timed `say` runs of "Audio test after the restart." at 3.0–5.0 s each; the owner hears continuous speech clean and complete, with no repeated end. The lost start after silence is a known open issue and does not fail this test.

### Hardware test (2026-11-25)

**Result: pass, 0 failures.**

| Check | Result |
| --- | --- |
| Boot | Rebooted over SSH into `audfix`, desktop up after about 2 minutes; `hw.availcpu` 3; WindowServer, Finder, Dock running; no test-switch or interrupt keys in the registry |
| 10 MiB Ethernet up and down | Checksums match |
| Five `say` runs | 4.01, 3.29, 3.29, 3.29, 3.29 s |
| Listening (owner): the sentence three times, then "Hello." and the sentence twice in one `say` | Clean, no repeated end; only the start after silence is cut (known issue) |
| Panic log | None, before and after |

Open: the start lost after silence (suspected HDMI sink muting on digital silence; checks above), and interrupt mode.

## AU-1: the lost start after silence (2026-12-06, host lane)

Grand plan task AU-1: "Ten `say` runs after ten seconds of silence each are heard from the first sound, on HDMI and on the rear connector." Branch `audio/au1-silence-start` (from `main`, `94e63e8`). Done while the owner was away (09:45 to about 11:45): nothing was loaded, unloaded or played on the Xbox, the stick was not changed, one processor, base state of 09:28 on `gdvfix`.

### What is known, with its source

| # | Fact | Source |
| --- | --- | --- |
| K1 | The first 0.5 to 1 s of the first sound after silence is not heard; once sound plays, everything after it is complete. The output used in rounds D to F is not written down (most likely HDMI to the TV) | Rounds D, E, F (the owner's ears, 2026-11-25), this log |
| K2 | Between sounds the engine is stopped: `IOAudioEngineState` 0, `IOAudioEngineNumActiveUserClients` 0, two engine user clients attached; volume control at 99 (its maximum), mute 0 | `ioreg`, 2026-12-06 09:55 and 10:00, base state |
| K3 | When the engine stops, the driver clears the channel's Run bit, so the DMA stands still between sounds. What the HDMI transmitter and the analog output send while it stands still is not known | `stopAudio` (code) |
| K4 | The engine stops about one buffer (341 ms) plus at most one erase period (85 ms) after its last client: `decrementActiveUserClients` sets a stop position one loop ahead, `performFlush` stops the engine once the position passes it. So in AU-1's test the channel stands still for about 9.6 of the 10 s | IOAudioFamily-155.2.2 source (`IOAudioEngine.cpp`), the closest public release to Tiger's 1.5.5b2; not proven to be the same build |
| K5 | At every engine start the driver restarts the channel: clears the buffer, rewrites the descriptors, writes control `0`, `0x2000000`, the descriptor address, `0x1C08001C`, format `0x1C`, then sets Run | `startAudio`, `setupSampleDescriptors` (code; `XenonAudioResetOnStart` since `audfix`) |
| K6 | The running driver is the `audfix` build: XenonAudio in `XGDV.MKE` (the default profile's mkext, `cdddf867bda5b42c39323edec16f4363` on the stick and on the G5) is `1b5beed26cd550f414b1e2cb61ea1d32`, and a clean build of `94e63e8` reproduces it byte for byte | Build and `mkextunpack`, 2026-12-06 10:05 |
| K7 | Silence is exact digital zero. `[[slnc 2000]]` renders as 2.000 s of zero samples before the first sound (first non-zero sample at 2005 ms); the pause after "Hello." is 503 ms of zeros, the comma of the test sentence 249 ms; the voice's own lead-in is 5 ms | `say -v Victoria -o` on the G5 (Leopard's synthesizer, not Tiger's), analysed sample by sample |
| K8 | The output is quiet: at volume 99 the driver's gain is 0.0031622776 (−50 dB), so full scale comes out as ±103 LSB; the test sentences peak at ±88 to ±103 LSB. The conversion truncates toward zero, so everything quieter than about −40 dBFS in the source becomes exact zero: 18 to 28% of the samples between the first and last sound of the rendered sentences | Volume table (`createVolumeLogTable`, code), K2, the renders of K7 times the driver's gain |
| K9 | The lost span is not a fixed time after the engine start: in round D about "The quick" (about 0.5 s), in round F "Hello." (0.59 s), the 0.50 s pause of zeros and "The quick" (more than 1.1 s); in round E it came 2 s after the start of the sound | This log and the render durations of K7 |
| K10 | After each of the last three boots, while the health check played sentences, `system.log` has 1 or 2 lines `IOAudioStream::clipIfNecessary() - Error: attempting to clip to a position more than one buffer ahead of last clip position` (08:32:33, 08:32:36, 09:05:18, 09:30:22). It means the mixed position was more than one buffer (341 ms) ahead of the last clipped one; the family fixes the loop count and goes on, so samples are skipped. Not known whether it happens in AU-1's runs | `system.log` (look); IOAudioFamily-155.2.2 `IOAudioStream.cpp` |

Two smaller findings for AU-3, not changed here: the volume control announces −39.5 to 0 dB, but the table applies −120 to −50 dB (amplitude), so the console is about 50 dB quieter than a Mac at full volume; and the muted path of `clipOutputSamples` clears from one sample before its range (the pointer is already decremented).

### What is only suspected, and what would show or refute it

| # | Suspicion | For | Against | Shown by | Refuted by |
| --- | --- | --- | --- | --- | --- |
| S1 | The HDMI sink (TV or receiver) mutes on digital silence and unmutes late (this log's suspicion) | K7, K8: the output is exact zero in every pause and in quiet speech; round E lost the start after 2 s of zeros; round F's loss runs across a 0.5 s pause of zeros (K9) | Nothing measured | The rear connector plays the whole start in the baseline; candidate B (with A) passes on HDMI | The rear connector loses the start too; A+B changes nothing on HDMI |
| S2 | The transmitter or the sink loses the audio stream while the channel stands still (K3, K4) and needs time to lock after the restart | The channel does stand still between sounds | Round E, if the engine ran during the 2 s of zeros; K9 | Candidate A alone passes | A alone changes nothing |
| S3 | Something in the console mutes on silence (the video/audio chip's output stage, or a converter with zero detection) | none | none | The rear connector loses the start too, and A+B fixes it there as well | The rear connector plays the whole start |
| S4 | Timing at the start: the first samples go where the hardware does not play them | K10 (samples are skipped at times) | K9: the loss is not a fixed time after the start; F's second sentence was complete | The timeline shows the engine starting with the speech, not with `[[slnc]]`; clip errors in the runs that lost their start | The engine runs from the start of each `say`, and no clip errors in failed runs |

Round E's argument against S2 and S4 rests on one premise: that the engine runs during `[[slnc 2000]]`. The render (K7) shows the synthesizer produces the zeros as samples, and the timeline below shows the engine running without a break from shortly after `say` starts until it ends; under the load of that run the support is weaker than it looks (below).

### Timeline on the base state (claim 10:18 to 10:20, by the lead's console order of 10:18)

State: boot of 09:28:15 on `gdvfix`, driver cache used, one processor, nothing loaded, no switch set (`desk.sh state`; `audio-au1.sh check`: no AU-1 keys, engine stopped, volume 99). `audio-au1.sh timeline` played three sentences, nobody listening, while a loop on the Xbox read `IOAudioEngineState` from `ioreg` (32 samples, 1.0 to 2.1 s apart; each `ioreg` took about 1.2 s).

| Sentence | Rendered length | `say` took | Engine | Clip errors (time after `say` started, loop count) |
| --- | --- | --- | --- | --- |
| E: `[[slnc 2000]] The quick brown fox jumps over the lazy dog.` | 4.79 s | 24.18 s | stopped at +3.36 s, running from +4.59 s to +24.20 s without a break seen, stopped at +24.56 s (0.38 s after `say` ended) | 2: +12 s (loop 9), +21 s (loop 16) |
| D: `The quick brown fox jumps over the lazy dog.` | 2.79 s | 8.95 s | sampler ended 1.1 s after the start | 3: +5.2, +6.2, +8.2 s (loops 3, 5, 8) |
| F: `Hello. The quick brown fox jumps over the lazy dog.` | 3.88 s | 9.25 s | not sampled | 3: +5.7, +6.7, +8.7 s (loops 3, 5, 8) |

Right after, a look found the **screen saver running**: `ScreenSaverEngine` 30.7% CPU, `kernel_task` 58.4%, load averages 1.85 1.58 1.09 (10:20; the owner was away, so the screen saver had started). With the sampler on top, the one processor was saturated.

- K11 (measured): the engine stops 0.38 s after `say` ends, as K4 says (one buffer plus at most one erase period). In E it ran from 4.6 s after `say` started to its end without a stop seen, so `[[slnc 2000]]`'s zeros were played on a running engine. The sampling (about 1.2 s) could miss a stop shorter than that; under this load the start of output came 4.6 s late.
- K12 (measured): on a busy processor the sound skips. Each sentence got 2 or 3 clip errors, about 1, 1.7 and 2.7 s after its engine start (loops 3, 5 and 8 in both D and F); each one skips more than a buffer (341 ms). `say` took 2 to 5 times the sentence's length. This is a cause of lost sound of its own, separate from AU-1's symptom (the rounds of 2026-11-25 ran on three processors with the owner at the console, so no screen saver), and it supports S4 under load. The `runs` step now records the load, whether the screen saver runs, and the clip errors of each run.

### Measured by looks on 2026-12-06 (no claim, nothing loaded or played)

`kextstat` (XenonAudio 0.0.5 at index 39, IOAudioFamily 1.5.5b2, AudioIPCDriver 1.0.3), `ioreg` of the engine, its controls and the device (K2), `system.log` (K10), MD5 of `XGDV.MKE` on the stick (read only), Tiger's `mkextunpack` and `kextload -n -t -z -s` in `/tmp/osx360-audio-au1` (below). `kextstat` unchanged after each. Entries in `coordination/xbox/log.md` at 10:11.

Public pages read (the owner's "Yes to both", 09:49), no file saved: `https://raw.githubusercontent.com/apple-oss-distributions/IOAudioFamily/IOAudioFamily-155.2.2/` `IOAudioEngine.cpp`, `IOAudioEngine.h`, `IOAudioDevice.cpp`, `IOAudioStream.cpp`, `IOAudioTypes.h`, `IOAudioDefines.h`, and the tag list of that repository.

### The two candidates (commits `919f579`, `cc6c197`)

Both are off unless their key is set, so the default behaves as before: without the keys the old code paths run, the clipped samples are bit for bit the old ones (`+ 0.0f`), and the new `eraseOutputSamples` is the family's own code. With `XenonAudioTestKnobs`, `xenon-audio-set keep|idle` switches them at run time, so both are told apart in one boot.

| Candidate | Key | What it does | Assumes |
| --- | --- | --- | --- |
| A | `XenonAudioKeepRunning` 0, 1, 2 | When the engine stops, the channel keeps running on a silent buffer; a 50 ms idle timer keeps 31 of the 32 descriptors valid (330 ms of runway). Mode 1 restarts the channel at descriptor 0 at the next start, as today (a few microseconds of stop). Mode 2 never restarts it: the engine's first time stamp is moved back to the moment the hardware was at frame 0 (state register and time base, 16-frame steps), and the erase head starts at the hardware frame | S2: the output stream must never stop. Mode 1 against mode 2 also tells whether the short restart at the start matters |
| B | `XenonAudioIdleSignal` 0 to 256 | Adds +N and −N LSB to alternate frames (a 24 kHz square wave, above hearing) in the clipped samples, the erased frames and the idle buffer, so the output never carries exact digital zero | S1 or S3: something mutes on digital silence. N = 1 covers a sink that looks for exact zero; a larger N one that uses a level threshold. B alone covers only the time the engine runs (round E's 2 s of zeros); for AU-1's gaps it needs A |

Build (G5, from clean, `~/osx360-build/audio/`): base `1b5beed26cd550f414b1e2cb61ea1d32` (= `audfix`), candidate `4d1628fcb99fb4f3ca8c77b91a27ecba`; both import the same 562 symbols, none new. Tiger's no-load link check (`kextload -n -t -z -s` with the loaded addresses of IOAudioFamily, IOPCIFamily and IOUSBFamily) passed for both: "appears to be valid", symbol file written, no undefined symbol.

Test mkext `XAU1.MKE` (`847270437d932e966b2578c4434596e7`, 364,640 bytes): `XGDV.MKE` with only XenonAudio replaced (`tools/host/repack_kext.py`); its plist is the one of `XGDV.MKE` plus `XenonAudioIdleSignal` 0, `XenonAudioKeepRunning` 0, `XenonAudioTestKnobs` true (`5ce1beef46b6d94f43fe1d0ff77ee8b3`). Tiger's `mkextunpack` on the Xbox: the other seven executables and plists byte-identical to `XGDV.MKE`. Kept on the G5 in `~/osx360-build/audio/mkext/`. `xenon-audio-set` with `keep` and `idle` (`5675de9feedf6af95bf0bda6034d5b0a`, built on the G5 with the 10.4u SDK) is in `~/osx360-audio/` on the Xbox; it does nothing on the default boot (no test switches there). `XAU1.MKE` is not on the stick (the name is free there).

### Listening test for the sitting (written before the run)

**State.** Profile `au1`: a new XeLL entry with `XAU1.MKE` and a profile ELF that is `GDVFIX.ELF` pointed at `XAU1.MKE`, by the boot safety protocol. Staged by the lead at 11:39: `XAU1.MKE` (`847270437d932e966b2578c4434596e7`) and `AU1.ELF` (`93647062f1d5b17afcbd941fa9484d2f`, the lead's rebuild of `GDVFIX.ELF` with the archive name `XAU1.MKE`, 3 bytes changed). One processor (never more on this profile). The boot kind (cache or one by one) is named from `desk.sh state`. The rear connector is the AV port's analog audio (the AV cable's red and white plugs); if another output is used, the record names it.

**How the candidate is told from the running driver.** XenonAudio's version string is unchanged (0.0.5), so `kextstat` cannot tell them apart. The candidate's boot line can: with `XAU1.MKE` (`XenonAudioTestKnobs` in its plist) `system.log` has `AU-1 candidates: keep running 0, idle signal 0 LSB, time base T ticks/s` after the boot, and `ioreg -w0 -c XenonAudioDevice` shows the keys `XenonAudioKeepRunning`, `XenonAudioIdleSignal` and `XenonAudioTestKnobs`; the `gdvfix` driver has neither. `audio-au1.sh check` reads both.

**Commands** (on the PC, from `worktrees/drivers-audio`; each `runs` takes about 2.5 minutes):

    tools/host/audio-au1.sh check                 # keys 0/0/Yes, the boot line, time base
    tools/host/audio-au1.sh timeline              # no ears needed: round E's premise, clip errors
    tools/host/audio-au1.sh runs R0-hdmi          # baseline, HDMI
    tools/host/audio-au1.sh runs R0-rear          # baseline, rear connector (TV muted)
    tools/host/audio-au1.sh set 2 0; tools/host/audio-au1.sh runs R1-hdmi     # A, mode 2
    tools/host/audio-au1.sh set 2 1; tools/host/audio-au1.sh runs R2-hdmi     # A + B (1 LSB)
    tools/host/audio-au1.sh set 2 16; tools/host/audio-au1.sh runs R3-hdmi    # A + B (16 LSB), only if R2 fails
    tools/host/audio-au1.sh set 1 <B of the passing round>; tools/host/audio-au1.sh runs R4-hdmi   # mode 1, only if R1 or R2 passed
    tools/host/audio-au1.sh set <A> <B> of the passing round; tools/host/audio-au1.sh runs R5-rear  # the same on the rear connector
    tools/host/audio-au1.sh set 0 0               # back to today's behaviour

Each sentence is "The quick brown fox jumps over the lazy dog, run *n*." The listener writes down, for each run number, whether "The quick" was heard from its first sound, and anything else heard (a repeated end, crackles, a hum or whine in the gaps).

**Pass criteria.**

- P0 (every round): no panic; SSH answers; `xbox-health.sh` passes before the first and after the last round (SSH, WindowServer, Finder and Dock, a 10 MiB Ethernet round trip with matching checksums, audio playback); `check` shows the three keys and the boot line `AU-1 candidates: keep running 0, idle signal 0 LSB, time base T ticks/s` with T between 1,000,000 and 200,000,000. Before each `runs`: the screen saver not running and the one-minute load average below 0.5 (K12); a run with a clip error is recorded but does not count, and is repeated at the end of its round.
- AU-1 passes for a setting when **10 of 10** runs are heard from "The quick" **on HDMI** and **10 of 10 on the rear connector**, with nothing else heard: no repeated end, no crackle, nothing audible in the 10 s gaps. 9 of 10 or less fails that setting.
- The baseline R0 is expected to fail on HDMI (at least 5 of 10 runs lose the start). If it loses no start, AU-1 did not reproduce in this sitting: the rounds are still run and recorded, and nothing is called fixed.

**What each outcome means.**

| Outcome | Meaning | Next |
| --- | --- | --- |
| R0-rear 10/10 while R0-hdmi fails | The loss is in the HDMI path (S1 or S2); S3 refuted | Rounds R1 to R3 on HDMI |
| R0-rear fails too | The console's side (S3 or S4); S1 alone refuted | R1 and R2 on the rear connector as well; read `timeline` and the clip errors |
| R1 passes | S2: the stopped channel was the cause; A is the fix. R4 tells whether mode 1 (simpler, proven start) is enough | The passing mode becomes the next default candidate |
| R1 fails, R2 passes | S1: exact digital silence; A and B together are the fix | R2' (`set 0 1`) shows whether B is needed only while the engine runs |
| R2 fails, R3 passes | S1 with a level threshold; the amplitude matters | Look for the smallest N that passes |
| R1 to R3 fail | Neither candidate's assumption holds; S4 or something unknown | `timeline` and the clip errors decide the next study; no candidate is kept |

About 35 minutes in one boot, plus the restart into `au1` and the way back to `gdvfix` (the stick's default is not changed for good).

### Sitting of 2026-12-06, block A (profile `au1`)

State (the lead, 12:21): `au1` up by the eject button, kernel 12:19:02, SSH 12:19:48, the seven project drivers, one processor, driver cache used, 64689 free pages, no `panic.log`; the stick's default back to `gdvfix`.

**Before the first round (12:22): the time base reads 0.** `system.log` at 12:19:32: `measureTimeBase(): Time base 328584600 ticks/s out of range, not used`, then the boot line `AU-1 candidates: keep running 0, idle signal 0 LSB, time base 0 ticks/s`. The kernel's `hw.tbfrequency` is 50,000,000, so the measurement's `IODelay(10000)` lasted about 65.7 ms instead of 10 ms at that point of the boot (6.6 times too long); the range check (1,000,000 to 200,000,000) caught it and set 0, as written. P0's criterion for the boot line is not met; what it means, from the code (`b97b1be`, the same as `XAU1.MKE`'s `cc6c197` here):

- The time base is used only in `alignToHardware` (`stamp.ticks -= (frame * (_ticksPerSecond / 1000)) / 48`: divided by constants, never by the time base), and its only caller in `startAudio` is guarded by `(_keepRunning == 2) && (_ticksPerSecond != 0)`. With 0, mode 2 is never aligned: it takes mode 1's path (restart at descriptor 0). Nothing divides by the time base; the multiplication is not reached.
- Mode 1 and candidate B do not read the time base at all. The interrupt mode's storm guard compares with it, but interrupt mode is off and sets its own value when switched on (not used here).

**Decision.** Candidate A is run in **mode 1** (`set 1 …`); mode 2 cannot be told from mode 1 in this boot and is not run (R1 becomes mode 1, R4 falls away). Candidate B as written. The baseline R0 first, on HDMI and on the rear connector. Mode 2 waits for a time base taken from the kernel or measured later than `initHardware` (a fix after the sitting).

**Health before** (12:22:49, `xbox-health.sh --no-gpu-suite`): PASS (WindowServer, Finder, Dock, loginwindow; 12 crash logs; no panic log; 8 MiB Ethernet round trip; `say` returned 0). `check` 12:22: keys 0/0/Yes, volume 99, engine stopped, tool `5675de9f…`.

**R0-hdmi** (the owner's go in this session 12:30, "Go, R0 HDMI"; 12:30:44 to 12:35:02): load 0.09 0.16 0.10, screen saver not running. `say` took 10.1, 7.8, 6.6, 6.6, 7.8, 10.1, 9.0, 12.9, 8.1, 11.5 s (the sentence renders to about 3 s); clip errors per run 2, 2, 1, 1, 2, 2, 2, 2, 1, 5 (21). From `system.log` (1 s resolution) the first error of each run came 1 to 2 s after `say` started, the second 2 to 4 s later. **The owner** (to the lead at 12:39, relayed 12:40): "Due to the slow UI, I guess because of the missing graphics driver. the sound is not playing at all. When I play from itunes it is not really hearable, only soundbites".

So on this boot the sound does not play as sound: no sentence was heard, and iTunes gives fragments. AU-1's question (is the start lost) cannot be judged while that holds; no further listening round until it is understood. With the keys at 0 the candidate runs the old code paths (the clip adds `0.0f`, the erase is the family's code), so the first question is whether the system (one processor, the test framebuffer, the UI slow) or the candidate causes it. Clip errors at low load contradict K12's explanation (the screen saver's load) as the only cause. Two further facts that bear on "not hearable": the output peaks at −50 dBFS (K8, AU-3), so at an ordinary TV volume speech is barely audible even when it plays; and every clip error skips more than a buffer (341 ms), which leaves fragments.

**Measured by program after R0** (no listener; the lead's questions of 12:40):

- The synthesizer alone (`say -o` to a file, no sound) needs 2.22 and 3.13 s for the sentence, which is 3.9 s long (174,080 bytes at 22,050 Hz). `say` to the device took 6.6 to 12.9 s in R0 and 6.93 s at 12:41:34: the time goes to waiting for the device, not to the synthesis.
- One sentence (12:41:34.16 to 12:41:41.09) with `top -l 16 -s 1` alongside: the processor was 59 to 77% idle in every sample except the two at `say`'s start (0% and 8% idle, `say` 28.9%); `coreaudiod` 0.0 to 0.1%, WindowServer 0.0%. `kernel_task` shows 51 to 69% before, during and after the sentence, also while the engine was stopped, together with 58 to 77% idle, so on this machine it most likely contains the idle time (not a load; not checked further). Two clip errors in the sentence, at 12:41:37 and 12:41:41.
- So the skips happen with the processor idle: not starvation by user processes, as K12 assumed. This morning's timeline on the old driver (`gdvfix`, under the screen saver) showed the same pattern (`say` 3 times the sound's length, 2 or 3 clip errors per sentence). What remains: the driver's position and time stamps (the 200 µs timer, the wrap detection), or kernel latency on one processor. The rounds of 2026-11-25, in which the owner heard the sentences, ran on three processors (`smp3a`).

**Decision (12:43).** No further listening round and no switch on `au1`: the switches stayed at 0 throughout (`ioreg` 12:43: `XenonAudioKeepRunning` 0, `XenonAudioIdleSignal` 0). Health after (12:42:49): PASS, 12 crash logs as before, no panic log, the seven drivers loaded. Next: the lead's control on the fresh `gdvfix` boot (the old XenonAudio): first by program (clip errors and `say` time at low load, no listener), then the owner hears three sentences. If the old driver skips the same way, it is the system on one processor, and AU-1 waits until sound plays; if it plays, the candidate's differences at keys 0 (the `eraseOutputSamples` override, the `+ 0.0f`) are suspect.

### Block E, part 1: the control on the old driver (`gdvfix`, 2026-12-06 13:26 to 13:31)

State: `gdvfix` (the old XenonAudio `1b5beed2…`, no keys), kernel 13:15:57, cache boot, one processor, health PASS 13:18 (the lead). Desk claimed 13:26 with `quiet`. No listener.

- `XAU4.MKE` first (the lead stages only after it): Tiger's `mkextunpack` of `XGDV.MKE` and `XAU4.MKE` in `/tmp/osx360-audio-tw1`, the other seven executables and plists the same, only XenonAudio differs (`10e159e0…`, plist `5ce1beef…`); `kextload -n -t -z -s` with IOAudioFamily `0x1e44b000`, IOPCIFamily `0x1925b000`, IOUSBFamily `0x1e0c4000`: "appears to be valid"; `kextstat` unchanged. `xenon-audio-set-tw1` (`4b4935e8…`) copied to `~/osx360-audio/`.
- `check` (13:27): no keys, engine stopped, volume 99; `hw.tbfrequency` 50,000,000. (The "boot line" it showed is the `au1` boot's: `system.log` keeps earlier boots, and `check` takes the last such line; on `gdvfix` the driver writes none.)
- `timer` (13:27:23, load 0.63 0.79 0.42, screen saver off): CPU 0 decrementer ticks **118 per second idle** (1,212 in 10.28 s) and **2,045 per second while playing** (20,940 in 10.24 s): **+1,927 per second**, about 40% of the +5,000 the 200 µs timer would give (on 2026-11-25, three processors: +5,750). 6 clip errors in the long sentence (three repetitions). On average the timer ticks about every 0.5 ms, far inside 10.67 ms: if gaps cause the skips, they are occasional, not the average.
- `runs C0 5` (13:28:37, load 0.68 0.78 0.44, screen saver off): `say` 10.1, 7.7, 6.6, 6.6, 7.8 s; clip errors 2, 2, 1, 1, 2 (8), at 13:28:58, 13:29:01, 13:29:21, 13:29:25, 13:29:45, 13:30:04, 13:30:26, 13:30:29.

**Reading.** The old driver skips exactly like the candidate on `au1`: R0's first five runs had `say` 10.1, 7.8, 6.6, 6.6, 7.8 s and clip errors 2, 2, 1, 1, 2. So the skips are not the AU-1 candidate's doing; they are the system's or the old driver's (both run the same timer path). The two boots give the same sequence run for run, and the 10:18 timeline had its errors at the same loops (3, 5, 8) in two sentences: the effect is **regular**, which fits a systematic cause (the stamps' spacing, the hardware's real rate against 48,000 Hz, how the HAL settles on a rate) better than random scheduling gaps. The `tw1` test measures both: the longest gap, and wraps against time (criterion V: a loop of 341.3 ms means 48,000 Hz).

### Next step

1. Done 10:18 to 10:20: the timeline (above). Round E's premise holds as far as 1.2 s sampling can show; the run found the sound skipping under the screen saver's load (K12).
2. The sitting of 2026-12-06 (queue entry 13, block A, the second boot of the lead's run sheet): the lead staged `XAU1.MKE` and `AU1.ELF` at 11:39, boots `au1` and sets the default back to `gdvfix` right after. When `au1` is up and the lead says so: claim with `quiet`, `check`, the listening test above with the owner, the switches back to 0, release, a note to the lead.
3. After it: the passing setting becomes a personality key of a test profile without test switches, tested on its own before anything goes to `main`. The volume finding is AU-3 (below); the muted path waits.
4. K12 (skips on a busy processor) is a lead for AU-5 and for the screen saver's cost on this machine (`kernel_task` 58%): not studied here.

## Skips with an idle processor: the timer's position path (2026-12-06, host lane)

After block A (the lead's questions of 12:47). What is read and what is measured, kept apart.

### What the code does (read, `XenonAudioDevice.cpp`, the same in `gdvfix`'s driver and in `XAU1.MKE`)

| # | Fact |
| --- | --- |
| T1 | The engine's loop count rises only with a time stamp from the driver (`takeTimeStamp()`); `performAudioEngineStart` takes the first. Core Audio (the HAL) places every client's writes by these stamps |
| T2 | In timer mode (the default) the driver stamps a wrap only when a tick sees descriptor 0 after another: `if (readPtr == 0 && _lastReadPtr != 0)`. A descriptor is 0x800 bytes, 512 frames, **10.67 ms**. A tick gap longer than that across descriptor 0 loses the wrap: no stamp for that loop |
| T3 | The timer keeps the hardware supplied only when a tick sees a descriptor that is a multiple of 4: it then sets the last valid descriptor 4 ahead. The runway is at most 5 descriptors (53 ms), renewed in 42.7 ms steps; a tick gap of about 43 ms or more at the wrong moment lets the hardware run out and stop until the next tick |
| T4 | Interrupt mode's `updatePosition(true)` does both robustly (a wrap is any `readPtr < _lastReadPtr`; every descriptor but one valid, 330 ms of runway), but interrupt mode panicked twice on 2026-11-25 and stays off |
| T5 | The timer is 200 µs; on 2026-11-25 (three processors) playback added about 5,750 decrementer ticks per second, so it ran at about its rate there. Nothing is measured about its gaps, and nothing at all on one processor |

### What the family does with it (read, IOAudioFamily-155.2.2 `IOAudioStream.cpp`, `clipIfNecessary`)

The error `attempting to clip to a position more than one buffer ahead of last clip position` comes when a client's mixed position (loop count, frame) is more than one loop past the last clipped position. The family then moves the clipped position to the client's loop and goes on, so everything between is never clipped: more than one buffer (341 ms) of sound is skipped. Loop counts come from T1, so a lost stamp (T2) puts the HAL's model a whole loop out until the next stamp, and a hardware that ran dry (T3) plays later than the stamps say. Either fits what block A measured: skips of more than a buffer in every sentence, with the processor 59 to 77% idle, and `say` waiting 2.7 to 9 s longer than the sentence.

### The two leads of 12:47, weighed

1. **`IODelay(10000)` lasted 65.7 ms at `initHardware`.** If the driver's timer were 6.6 times too long while playing, it would tick every 1.3 ms: still far inside T2's 10.67 ms and T3's 43 ms, so that alone would not skip. The kernel's timeouts and its clock use the same conversion of time base ticks, and the clock is off by 0.22% (the `platform` thread), not by a factor of 6.6; so the conversion is not 6.6 times off. More likely the measuring thread lost the processor during the 10 ms spin, at a busy point of the boot (inference, not measured). What matters for T2 and T3 is the **longest** gap between ticks, not their average: one gap of 11 ms at the wrong moment per loop is enough.
2. **The time base 0.25% off its declared 50 MHz.** The driver's stamps and the HAL's clock count the same time base, so they agree with each other; only the conversion to seconds is off. The HAL then sees the hardware's 48,000 Hz as about 48,120 Hz and follows it like any device's drift; per buffer that is 0.85 ms, far from a skip of 341 ms. Not a cause of these errors (read and computed; whether Tiger's HAL limits the rate it follows is not known: its source is not public).

**Hypothesis (not proven):** on one processor the timer's ticks come with gaps of 10 ms or more, so wraps are lost (T2) and the hardware runs dry (T3). It explains skips with an idle processor, why the first error comes 1 to 2 s after the start, and `say`'s waiting; it does not explain why one processor would delay the timer.

**What would show or refute it:** the longest gap between ticks and the number of lost wraps while a sentence plays (the candidate below counts them), and the decrementer ticks per second while playing against idle on one processor (block E, by program, with `audio-measure.sh`'s method on CPU 0): about +5,000 per second means the timer keeps its rate on average.

### The candidate (commits `89de3bf`, and the time base without new imports after it)

Key `XenonAudioTimerWrap` (absent or 0 = the old code). With 1 the timer does what interrupt mode does: any read pointer below the last one is a wrap, stamped at the moment of frame 0 (the tick's time minus the frames played since, from the state register in 16-frame steps), and every descriptor but one stays valid (330 ms of runway). With `XenonAudioTestKnobs`, `xenon-audio-set timer 0|1` switches it at the next tick, and every engine stop logs one line: `Timer: N ticks in T ms, longest gap G time base ticks (U us), wraps stamped W, lost L, wrap mode M` (L counts, in mode 0, wraps that no tick saw at descriptor 0).

The time base is measured as eight `IODelay(1000)`, of which the shortest counts: losing the processor during the spin only makes one longer, which is what most likely gave the 6.6-fold value at the `au1` boot. This also gives AU-1's mode 2 its time base. A first build (`89de3bf`, `f67c3142…`, in the withdrawn `XAU3.MKE`) took it from the kernel's `clock_get_uptime` and `clock_interval_to_deadline`. IOGraphicsFamily in the booting mkext imports both, but through `com.apple.kpi.mach`, while XenonAudio declares only `com.apple.kernel.iokit` and `libkern`. That is the situation of the `pmapbsd` boot failure (`platform-log.md`: XenonPlatform did not boot with `copyin` even with `com.apple.kpi.bsd` declared, and Tiger's offline link check did not catch it). So no new import: the driver imports the base's 562 symbols exactly.

Built from clean on the G5 (`~/osx360-build/audio/tw1/`): `10e159e07bc3732387dc667410537f0a`, 562 imports identical to the base. Test mkext `XAU4.MKE` (`0cba2f35dc930c86115e99f24dc3ebf4`, 367,168 bytes, `~/osx360-build/audio/mkext/` with `tw2.kext`; `XAU3.MKE` renamed `XAU3.MKE.withdrawn` there, never checked or staged): `XGDV.MKE` with only XenonAudio replaced (the other seven byte-identical, `repack_kext.py`), plist as `XAU1.MKE`'s (`5ce1beef…`: AU-1 keys 0, test switches on; no AU-3 or timer key). It holds every candidate of the branch (AU-1, AU-3, the mute fix, the timer study), all off. Tool `xenon-audio-set-tw1` (`4b4935e82309f6a66f5552cd7da6e1a4`, G5 `~/osx360-build/audio/tool/`). Not yet: Tiger's link check and `mkextunpack` on the Xbox (the desk was held), staging.

### Test on profile `tw1` (`XAU4.MKE`), written before the run (2026-12-06)

**State.** Profile `tw1`: `XAU4.MKE` (`0cba2f35…`) and `TW1.ELF`, which is `GDVFIX.ELF` with the archive name `XAU4.MKE` (made by the lead, as `AU1.ELF`), by the boot safety protocol; one processor; the default back to `gdvfix` right after the boot. Before staging: Tiger's no-load link check and `mkextunpack` of `XAU4.MKE` on the Xbox (about 3 minutes with the desk, no sound). On the Xbox: `~/osx360-audio/xenon-audio-set-tw1` (`4b4935e8…`). The AU-3 gain stays off (today's level); AU-1's switches stay 0.

**Steps** (from the PC, `tools/host/audio-au1.sh`; claim with `quiet`):

| Step | Command | Listener |
| --- | --- | --- |
| W0 | `xbox-health.sh --no-gpu-suite`; `check` | no |
| W1 | `timer` (wrap mode 0, the old code: decrementer ticks idle and playing, one `Timer:` line) | no |
| W2 | `runs M0 5` (5 sentences, 10 s gaps; `Timer:` line per run) | no |
| W3 | `wrap 1`; `timer`; `runs M1 5` | no |
| W4 | on the owner's go: `runs M1-hdmi 3` (mode 1), and if the owner wants a comparison `wrap 0`; `runs M0-hdmi 3` | yes |
| W5 | `wrap 0`; `xbox-health.sh --no-gpu-suite` | no |

About 15 minutes after the boot.

**Pass criteria** (per run: the `Timer:` line's longest gap and lost wraps, the clip errors, `say`'s time; a loop is 341.3 ms):

- P0: no panic; health PASS at W0 and W5; screen saver off and load below 0.5 before each `runs`. `check`: the AU-1 line's time base between 49,000,000 and 51,000,000 (`hw.tbfrequency` is 50,000,000; a value outside means the measurement failed, and mode 1 then stamps without the correction); keys 0/0/Yes.
- V (the counters are sound): in every run, wraps stamped plus lost equals the run's milliseconds divided by 341.3, give or take 1.
- **The hypothesis holds** when all three hold: H1, in mode 0 at least 3 of 5 runs have a longest gap over 10,670 µs **and** at least 3 of 5 runs have 1 or more lost wraps; H2, in mode 0 the clip errors fall only in runs with a lost wrap or a gap over 10,670 µs (one run excepted at most); H3, in mode 1 at least 4 of 5 runs have no clip error (1 in all at most) and the median `say` time is at least 25% below mode 0's.
- **The hypothesis is refuted** when in mode 0 all 5 runs have a longest gap of at most 10,670 µs and no lost wrap, while at least 3 runs have clip errors: the skips then come from elsewhere (the HAL's side, the stamps' spacing, the clock).
- **In between** (H1 holds, H3 fails): the gaps are real but mode 1 does not cure them; the longest gap says why (over 330 ms the runway of mode 1 runs dry too). Next is why the timer is late on one processor (the `platform` thread's area).
- The decrementer ticks while playing minus idle (W1): 4,000 per second or more means the timer keeps its rate on average and the gaps are occasional; under 1,000 means it runs far below its rate.
- W4, the owner: mode 1 passes by ear when 3 of 3 sentences are heard whole (from "The quick" to the run number). Only then does mode 1 become the fix candidate: a profile of its own with the key set and no test switches, tested on its own before anything goes to `main`.

**A hand load instead of a start** (the lead's question of 12:56): it would need `kextunload` of the running XenonAudio first (the same bundle identifier), while `coreaudiod` holds two user clients on its engine. XenonAudio has never been unloaded on this machine; its termination path (stop the DMA, remove the timer, free the buffers the DMA reads) is untested, and the hand-loaded audio probe of 2026-11-25 ended in a stopped processor. A panic there ends the sitting and leaves no record; a hang of `coreaudiod` leaves no sound until a restart. The start uses the path that booted `au1` cleanly at 12:19. The driver has no new import, and the link check comes first. **Recommendation: the start, not the hand load.**

## AU-3: the volume scale (2026-12-06, host lane)

Grand plan task AU-3, the volume finding of AU-1 (K8). Branch `audio/au1-silence-start`, commit `edadc20`. Nothing loaded or played for it; the stick not changed.

### Where the gain comes from

| # | Fact | Source |
| --- | --- | --- |
| V1 | The volume control is `IOAudioLevelControl::createVolumeControl(99, 0, 99, (-40 << 16) + 32768, 0, …)`: values 0 to 99, announced to Core Audio as −39.5 dB at 0 and 0 dB at 99 (16.16 fixed point; `(-40 << 16) + 32768` is −39.5, not −40) | `XenonAudioEngine.cpp`, `createAudioControls` |
| V2 | The gain applied is `_logTable[volume]`, multiplied into every float sample in `clipOutputSamples` before the conversion to 16 bits. The table runs from 1.0E-6 at 0 to 0.0031622776 at 99: as an amplitude factor −120 dB to −50 dB. Its comment says "−60 dB … −25 dB", which is the same numbers read as power (10·log10); the samples are amplitudes, so 20·log10 applies. Entry 98 is 0.002801046 (−51.05 dB), a step of 1.05 dB where the others are about 0.71 dB | `XenonAudioEngine.cpp`, `createVolumeLogTable`; `XenonAudioEngine_Clip.cpp` |
| V3 | So at full volume full scale comes out as ±103 LSB, −50 dBFS: 50 dB below what the control announces (0 dB). At volume 0 the output is 120 dB down, where the control announces −39.5 dB. The control's range (39.5 dB) and the table's (70 dB) do not match either | V1, V2 |
| V4 | IOAudioFamily: `minDB` and `maxDB` are the dB values of `minValue` and `maxValue`; the family states no formula between them and does not apply the volume itself: a driver without hardware volume applies it in its own clip routine | IOAudioFamily-155.2.2 `IOAudioLevelControl.h`, `IOAudioLevelControl.cpp` |
| V5 | Apple's two example drivers use `createVolumeControl(65535, 0, 65535, (-22 << 16) + 32768, 0, …)` (−21.5 dB to 0 dB; SamplePCI's comment says −22.5) and apply **no** software gain: their clip routines clamp the float mix to −1.0 … +1.0 and multiply by 32767 (positive) or 32768 (negative), PhantomAudio's PowerPC blitter by 2^31 with rounding and a shift by 16 (32768 per unit). The mix's range is −1.0 to 1.0 (Phantom's comment). So for the family and Core Audio a float of 1.0 is the converter's full scale, and 0 dB on the volume control means gain 1.0 | IOAudioFamily-155.2.2 `Examples/PhantomAudioDriver/` (`PhantomAudioDevice.cpp`, `PhantomAudioEngine.cpp`, `PhantomAudioClip.cpp`, `PCMBlitterLibPPC.c`, `PCMBlitterLibPPC.h`), `Examples/Templates/SamplePCIAudioDriver/` (`SamplePCIAudioDevice.cpp`, `SamplePCIAudioEngine.cpp`, `SampleAudioClip.cpp`) |

**The correct full scale.** At volume 99 (0 dB announced) the gain is 1.0, so a full-scale sample of the mix becomes ±32767; in between, the gain is the dB the control announces for the value: 10^(dB(v)/20) with dB(v) = −39.5 + 39.5·v/99 (equal dB steps, the plain reading of V1 and V4; the HAL's own mapping between the ends was not read). At 0 that is 0.0106 (−39.5 dB), not 1.0E-6.

**What it means for AU-1.** The renders of K7 multiplied by the driver's gain, with the clip's truncation toward zero (share of samples between the first and last sound that come out as exact zero; peak of the result):

| Gain | d (D's sentence) | e (E, after `[[slnc 2000]]`) | f (F, with "Hello.") | t (health check) | Peak |
| --- | --- | --- | --- | --- | --- |
| old table at 99 (−50 dB) | 21.7% | 18.4% | 28.4% | 18.1% | 88 to 103 LSB, −51 to −50 dBFS |
| −40 dB | 12.1% | 8.8% | 20.2% | 8.5% | 280 to 327 LSB |
| −30 dB | 6.9% | 3.3% | 15.6% | 2.8% | 885 to 1036 LSB |
| −20 dB | 4.8% | 0.9% | 13.8% | 0.9% | 2800 to 3276 LSB |
| −10 dB | 4.2% | 0.3% | 13.3% | 0.3% | 8856 to 10361 LSB |
| 0 dB (correct at 99) | 4.0% | 0.1% | 13.1% | 0.0% | 28007 to 32767 LSB, −1.4 to 0 dBFS |

At the correct scale the zeros left are the synthesizer's own pauses (F's 0.5 s after "Hello.", the commas); at today's scale a fifth to a quarter of the speech itself is exact digital silence, and the rest peaks 50 dB below full scale. For S1 this matters: a sink that mutes on silence by a level threshold sees today's speech near or below such a threshold, so AU-1's results on the old scale may not carry over to the corrected one, and the corrected scale alone may change what is heard. AU-1's sitting runs on the old scale as planned; the AU-3 sitting repeats AU-1's baseline on the corrected scale (G5 below).

Computed on the PC from the renders of K7 (`~/osx360-build/audio/render/`, copied to the session's scratch folder; the script reads the AIFF sound chunk and applies the gain and the truncation). Simplification as in K8: the HAL's rate conversion to 48 kHz is left out.

Public pages read (the owner's "Yes to both", 09:49), no file saved: the IOAudioFamily-155.2.2 files named in V4 and V5, at `https://raw.githubusercontent.com/apple-oss-distributions/IOAudioFamily/IOAudioFamily-155.2.2/`, and the folder lists `https://github.com/apple-oss-distributions/IOAudioFamily/tree/IOAudioFamily-155.2.2/Examples` (with `PhantomAudioDriver`, `Templates` and `Templates/SamplePCIAudioDriver`).

### The candidate (commit `edadc20`)

Personality key `XenonAudioGainTop` = T, from 0 to 60: the gain becomes 10^(dB(v)/20) · 10^(−T/20), the correct curve lowered by T dB. T = 0 is the correct full scale. T = 50 gives at volume 99 exactly the old gain (the same float, 0.0031622776, so bit for bit the old samples), and at every other volume it is at most as loud as the old table at 99: T = 50 never plays louder than today's loudest. The key absent, above 60, or not a number: the old table, so the default behaves as before. The tables are two constant arrays (100 and 61 floats); no new call.

With `XenonAudioTestKnobs`, `xenon-audio-set-au3 gain T` switches it at run time (255 = back to the old table). For the listener's ears and speakers the driver **refuses a step more than 10 dB louder** than the setting in force (the old table counts as 50): `gain 30` after `gain 50` is refused with `Test switches: gain top 30 refused, more than 10 dB louder than 50` in `system.log`, and the tool fails. Lower is always allowed.

Built from clean on the G5 (`~/osx360-build/audio/au3/`): XenonAudio `feba53c89903fca52654ba24bdf601e1`, the same 562 imports as the base, none new; the one compiler warning (`unused variable 'control'`) is the base's. Tiger's no-load link check on the Xbox (11:50, no claim, desk free; `kextload -n -t -z -s` with the loaded addresses of IOAudioFamily, IOPCIFamily and IOUSBFamily, in `/tmp/osx360-audio-au3`): "appears to be valid", symbol files written; `kextstat` unchanged.

Test mkext `XAU2.MKE` (`f251eb3f0bb7cae8d8403de076a6a8ec`, 366,048 bytes, in `~/osx360-build/audio/mkext/` with `au3.kext`): `XGDV.MKE` with only XenonAudio replaced (`tools/host/repack_kext.py`), its plist the one of `XAU1.MKE` (`5ce1beef46b6d94f43fe1d0ff77ee8b3`: AU-1 keys at 0, `XenonAudioTestKnobs`, **no** `XenonAudioGainTop`). Tiger's `mkextunpack` on the Xbox: the other seven executables and plists byte-identical to `XGDV.MKE`. The AU-1 and AU-3 keys are independent and all off, so `XAU2.MKE` also serves a later AU-1 round; it is not on the stick (not staged today). The tool with `gain` is `~/osx360-audio/xenon-audio-set-au3` (`8722230ed584aa17f5e4fe5027e7b574`), beside the unchanged `xenon-audio-set` of AU-1's sitting.

How it is told from the running driver: the AU-1 boot line (as with `XAU1.MKE`), and `xenon-audio-set-au3 gain 255` (harmless: the old table) logs `Test switches: … gain top 255` with `XAU2.MKE`, while the `XAU1.MKE` driver refuses the unknown key.

### Listening test for its own sitting (written before the run)

**State.** Profile `au3`: `XAU2.MKE` and an ELF that is `GDVFIX.ELF` with the archive name `XAU2.MKE` (made like `AU1.ELF`), by the boot safety protocol; one processor; default back to `gdvfix` after the boot. Screen saver off and one-minute load below 0.5 before each step (K12).

**For the ears and the speakers.** The first corrected sound can be up to 50 dB louder than anything played so far. Before G2: the owner turns the TV (and any amplifier on the rear connector) down to the lowest setting at which today's sound was still heard, and keeps a hand on the remote. Each step is at most 10 dB louder (the driver enforces it), one short sentence per step, and the owner says "stop" at the first step that is loud enough; the steps after it are not played. The Mac volume stays at 99 (`check`), so the steps are the only change. System alerts get the same gain while T is set.

**Steps** (on the Xbox over `ssh xbox`; `gain T` = `sudo ~/osx360-audio/xenon-audio-set-au3 gain T`; `S` = `say "The quick brown fox jumps over the lazy dog."`; `audio-au1.sh` runs on the PC):

| Step | Command | Expected |
| --- | --- | --- |
| G0 | `audio-au1.sh check`; `xenon-audio-set-au3 gain 255` | AU-1 boot line, keys 0/0/Yes, volume 99; `system.log` `gain top 255` (proves the AU-3 driver runs) |
| G1 | `gain 30`, then `gain 0` (no sound) | both refused: tool fails, two `refused` lines in `system.log` |
| G2 | `gain 50`; S | as loud as today (bit for bit the old samples) |
| G3 | `gain 40`; S | louder by 10 dB |
| G4 | `gain 30`; S | louder by 10 dB |
| G5 | `gain 20`; S | louder by 10 dB |
| G6 | `gain 10`; S | louder by 10 dB |
| G7 | `gain 0`; S | correct full scale (peak −1.4 dBFS for this sentence) |
| G8 | at the owner's T: `audio-au1.sh runs R6-hdmi` (10 runs, 10 s gaps, switches A and B at 0) | AU-1's baseline on the corrected scale |
| G9 | `gain 255`; S | back to today's level |

**Pass criteria.**

- I0: P0 of AU-1 (no panic, `xbox-health.sh` before G0 and after G9, screen saver off, load below 0.5).
- I1: G1 refuses 2 of 2, and the next sound (G2) is at today's level.
- I2: every step played is louder than the one before it and none crackles, buzzes or distorts (the owner's ears); no clip-position error in `system.log` during G2 to G7. A step not played because the owner said "stop" counts as passed; the owner's T is recorded.
- I3: G9 is at today's level again.
- AU-3's candidate passes with I0 to I3. Then a test profile with `XenonAudioGainTop` = 0 (or the owner's T) as a plain key, tested on its own, before anything goes to `main`; the curve's own shape (equal dB steps) is judged by ear on the Mac's volume slider at that sitting.
- G8 is a measurement, not a criterion: if R6 loses fewer starts than AU-1's R0-hdmi on the old scale (counts of 10), the lost start depends on the level (S1 with a threshold).

About 15 minutes in one boot plus the restart. Queue entry: in the note to the lead of 2026-12-06 11:53 (`coordination/notes/lead.md`).

### AU-3: formats and controls, from the code (2026-12-06, host lane)

| # | Finding | Kind | Source |
| --- | --- | --- | --- |
| C1 | The engine offers one format: 48,000 Hz, 16-bit signed integer, 2 channels, mixable, 16,384 frames per buffer, sample offset 64, latency 32. Clients at other rates (a CD track at 44.1 kHz in iTunes or QuickTime) need Core Audio's rate conversion above the driver | Known (code); that the conversion happens and the speed is right is **suspected**, shown by the sitting's G10 | `XenonAudioEngine::initHardware` |
| C2 | The format says little-endian, but the clip writes native (big-endian) samples, and the hardware plays them right (speech is heard correctly). It matters only to a client that writes integers itself instead of the float mix; none is known on this machine | Known (code, ears) | `initHardware`, `clipOutputSamples` |
| C3 | Mute is a toggle on the master channel; muted, the clip writes zeros. Bug: it cleared from one sample before its range to one short of its end, so at frame 0 it wrote 2 bytes before the 64 KiB sample buffer (a page-aligned allocation), every buffer loop while muted and playing. **Fixed in `b797d23`** (clears exactly the range; muted path only); clean build `cc4bb260ff0cda11ecbbaad837f5069f`, 562 imports as the base. Not in `XAU1.MKE` or `XAU2.MKE`. Tiger's link check not run (the sitting held the Xbox) | Known (code) | `clipOutputSamples` |
| C4 | Volume (C1's control, V1) and mute are created on the master channel (`kIOAudioControlChannelIDAll`) and added as default controls, which is what the menu bar's volume and the keyboard's volume keys act on. Whether the console's USB keyboard sends volume keys is not known | Known (code); the keys **unknown** | `createAudioControls` |
| C5 | The alert sound goes to the device chosen in System Preferences, Sound ("Play alerts and sound effects through"); there is one device, so it gets the same gain: with the corrected scale it is loud too | Known (code: one device) | `XenonAudioDevice::initHardware` |

Added to the AU-3 sitting (after G9, at the owner's T): **G10** a 44.1 kHz track in QuickTime Player plays at the same pitch and length as on the G5 (the length measured with a stop watch over 60 s, within 1 s); **G11** mute and unmute from the menu bar while it plays: silence while muted, sound back after, no click heard; **G12** the keyboard's volume keys, if it has them, move the menu bar's volume. For G11 the sitting's mkext must contain `b797d23`: it is recomposed from the branch head when the sitting is queued (a new 8.3 name, link check and `mkextunpack` as for `XAU2.MKE`); `XAU2.MKE` stays the checked state of `edadc20`.

### Next step (AU-3)

1. The AU-3 sitting (its own, later; the lead orders the queue): stage `au3`, run the steps above with the owner.
2. Today, after AU-1's block: nothing for AU-3 on the Xbox, except Tiger's no-load link check of `b797d23` when the desk is free.
3. When the AU-3 sitting is queued: compose its mkext from the branch head (C3), check it, and give the lead the ELF to make.

## 2026-12-06 13:46: stopped at the usage limit

The lead's 13:44 request (runs C0 5 and three HDMI sentences with XenosGPU
loaded, then the timer step) is not run: my usage limit was reached before
the claim. Answers to the lead's two questions are in
`coordination/notes/lead.md` (13:46): at -50 dB the sentences come out at about
-64 dBFS RMS, about 40 dB under normal TV dialog, so "nothing heard" is
expected at a normal TV setting; and kernel_task's 59% at rest does not come
from XenonAudio, whose timer stops with the engine.

**Next step:** claim, check load and XenosGPU in kextstat (b11 hung at
13:44:26), `audio-au1.sh runs C0 5`, announce + 5 s, `runs C0-hdmi 3`
with the owner, `audio-au1.sh timer` (external interrupts at rest), release,
note with the numbers beside 13:28 and 13:39. tw1 (queue entry 23) stays on
hold.

## 2026-12-06 16:43: the skips beside the screen copy's deaf windows

The lead's finding of 16:40 (`session-baseline/2026-12-06-threads-sitting/FINDING-framebuffer-refresh.md`):
the platform's screen copy (`XenonPE::refreshFramebuffer`, the `gpu`
thread's file) converts the whole screen with interrupts off, then rests
500 ms. A ping every 20 ms showed the Xbox deaf for about 290 ms in every
0.8 s on the 720p boot of 16:37:32; at 1080p the copy is about 0.7 s of
every 1.2 s.

### Measured (claim 16:43 to 16:46, nobody listened)

State: the `gdvfix` profile (`XGDV.MKE`, XenonAudio 0.0.5, the old driver),
boot of 16:37:32, which came up at **1280x720** (XenonFramebufferTest:
"probe rejected (mode=mismatch, base=ok)"); XenosGPU not loaded; driver cache
used (`vm_page_bootstrap: 64697 free pages`); one processor; volume 99; load
0.33 to 0.43, screen saver off. `kernel_task` 41.6% in one 3 s `top` sample
(the lead: 26.6% at 16:39). Branch `audio/au1-silence-start` at `456730c`,
`audio-au1.sh` at `1a19766`. A measurement, not a test with criteria.

| | 1920x1080 (boot 13:15:57, 13:27 to 13:30) | 1280x720 (boot 16:37:32, 16:43 to 16:46) |
| --- | --- | --- |
| Decrementer ticks/s of CPU 0, idle | 117.9 (1,212 in 10.28 s) | 178.3 (1,831 in 10.27 s) |
| The same, a long sentence playing | 2,044.9 (20,940 in 10.24 s) | 3,135.0 (32,604 in 10.40 s) |
| Added by the driver's 200 µs timer | +1,927/s (39% of 5,000) | **+2,957/s** (59% of 5,000) |
| External interrupts/s of CPU 0, idle / playing | not counted | 44 / 77 |
| Clip errors, timer step (the long sentence 3 times) | 6 | **0** |
| `runs` 5, clip errors per run | C0: 2, 2, 1, 1, 2 (8) | C0-720p: 0, 0, 0, 0, 0 (**0**) |
| `say`'s time per run, mean | 10.1, 7.7, 6.6, 6.6, 7.8 s (7.76 s) | 7.8, 5.6, 7.0, 5.6, 6.8 s (6.56 s) |

### What the numbers say

- **The tick rate follows the deaf window.** The share of time with
  interrupts on is 1 − 0.7/1.2 = 0.42 at 1080p (from the copy's length,
  derived from `kernel_task`'s 59%) and 1 − 0.29/0.8 = 0.64 at 720p (from
  the ping, measured independently). The timer's added ticks divided by that
  share: 4,625/s and 4,638/s; the idle ticks: 283/s and 280/s. Both pairs
  agree within 1% [computed]. So the timer runs at one rate (about 4,630/s,
  93% of its nominal 5,000) whenever interrupts are on, and loses exactly
  the copy's windows. Backwards, the 1080p ticks give a copy of 0.70 s.
- **No interrupt storm.** 44 external interrupts per second at rest, 77
  while playing (720p). `kernel_task`'s share is the copy.
- **The clip errors follow the window by a threshold, not in proportion.**
  The family logs the error when a client's next write lands more than one
  buffer (341.3 ms) past its last clipped position. During a window nothing
  runs on the one processor, the HAL's thread included, so its next write
  comes a whole window later: 700 ms > 341 ms at 1080p (14 errors in 6
  `say` plays), 290 ms < 341 ms at 720p (none in 6). [inference from the
  family's code and the two counts]
- **0 clip errors does not mean whole sound.** The hardware has at most
  53 ms of runway (T3), and the HAL writes only 64 frames (the sample
  offset, C1) plus one IO buffer ahead of the hardware. A window of 290 ms
  stops the writer and runs the hardware dry after 53 ms: about 240 ms of
  silence in every 0.8 s while sound plays, at 720p too. Not heard (nobody
  listened); the owner's "only soundbites" from iTunes (12:39, 1080p) fits it.

### T1 to T5 and the hypothesis, against this

| | Before | Now |
| --- | --- | --- |
| T1 | Loop count only by the driver's stamps | Unchanged (read) |
| T2 | A tick gap over 10.67 ms across descriptor 0 loses a wrap | Its condition is met in every copy cycle (gaps of 290 to 700 ms). Whether wraps were lost is not counted on `gdvfix` |
| T3 | The runway is 53 ms; a gap of 43 ms or more runs the hardware dry | **Confirmed in its condition**: every cycle's gap is 5 to 13 times the runway |
| T4 | Interrupt mode's 330 ms runway is robust | **Refined**: 330 ms of runway keeps the hardware's position on time through a 290 ms window, but no sound is in it: the writer is stopped as well and only 64 frames plus one IO buffer ahead are written. It would play zeros or a loop-old sound instead of stopping. The same holds for wrap mode 1 (also one descriptor short of the whole ring) |
| T5 | The timer's rate on one processor not measured | **Measured**: about 4,630/s while interrupts are on, 39% and 59% of 5,000 overall at 1080p and 720p |
| Hypothesis | "Gaps of 10 ms or more on one processor; does not explain why" | The gaps are the copy's windows, 30 to 65 times longer than 10.67 ms; the "why" is the finding |

The leads of 12:47 are not needed for the skips: the copy explains them
(`IODelay(10000)` taking 65.7 ms at `initHardware` may be the end of a window
that fell into the spin, not shown; the time base's 0.25% is not explained by the copy, the
finding says so).

### What of the candidates still matters once the copy no longer blocks

1. **AU-3's gain** (and the mute fix `b797d23`): first. Without it the speech
   comes out at about −64 dBFS and nothing is heard at a normal television
   setting (13:46).
2. **AU-1** (keep running, idle signal; they assume a sink that mutes on
   silence): the lost start of 0.5 to 1 s after silence (round E, 11-25) has
   the length of a 1080p window, and the copy is the base driver's code. It
   is retested on the old driver after the copy's fix, at the owner's gain,
   before either AU-1 candidate is used: if the starts are heard, AU-1 closes
   without a candidate.
3. **The timer study (`XAU4.MKE`)**: its counters become the audio side's
   check of the fix. Expected after it: about +4,600 ticks/s while playing,
   longest gap under 10,670 µs, no lost wrap, no clip error. Wrap mode 1 is
   then only a robustness candidate for gaps between 10.67 and 330 ms, worth
   a test only if such gaps remain.
4. **Interrupt mode (AU-2)**: not needed for this; stays off.

### The next listening: AU-3's gain on, starting low

- **Archive:** `XAU4.MKE` with `TW1.ELF`, the profile `tw1` the lead has
  prepared and checked. It holds AU-3's gain and the mute fix (G11 needs it;
  `XAU2.MKE` does not have it), all keys absent or 0, so it boots as today's
  driver; the timer key stays 0 for the listening.
- **Switch at run time:** `sudo ~/osx360-audio/xenon-audio-set-tw1 gain T`
  (key `XenonAudioGainTop`), the steps of G0 to G9 with this tool instead of
  `xenon-audio-set-au3`. The driver refuses a first value below 50 and any
  step of more than 10 dB (G1 shows it): 50 (today, bit for bit), 40, 30, 20,
  10, 0, one short sentence each; the owner says "stop".
- **The television first, replacing G's "lowest setting at which today's
  sound was still heard"** (today's sound was not heard at all): the owner's
  normal setting for television programmes, set before G2 and left alone; not
  turned up to find today's sound. At that setting, expected: T 50 and 40
  nothing or barely; T 30 faint (speech about −44 dBFS RMS); T 20 quiet; T 10
  about the level of broadcast speech (about −24 dBFS); T 0 about 10 dB
  louder than broadcast speech (−14 dBFS RMS, peaks −1.4 dBFS). The danger is
  only a television turned up for today's level: T 0 is then 50 dB above it.
- **While the copy blocks,** every sentence comes in pieces (about 0.3 s
  missing in every 0.8 s at 720p, 0.7 s in every 1.2 s at 1080p): the owner
  can judge the loudness, and I2's "no crackle or distortion" only between
  the gaps. G8 (AU-1's baseline at the corrected scale) waits for the fix.
- **tw1's hold:** I see it partly differently. The `tw1` start can carry the
  AU-3 steps (G0 to G7, G9 to G12) as soon as the owner wants to hear
  something, because with the keys off it is today's driver. The timer study
  (W1 to W4) and G8 wait for the copy's fix: while the copy blocks, H1 holds
  by default (gaps of 290,000 to 700,000 µs) and tells nothing new.

### Next step

Nothing on the Xbox until the copy's fix or the owner's wish to hear the
gain. Then, on the lead's word: (a) after the fix, `audio-au1.sh timer` and
`runs C0 5` on the fixed profile with the expectations of point 3 above
(+4,000 ticks/s or more, no clip error); (b) the AU-3 listening on `tw1` as
above; (c) AU-1's baseline at the owner's gain after the fix.

## 2026-12-06 17:00: the screen copy's candidate from the audio side, and the archive for the first audible listening

The `gpu` thread's candidate for the screen copy: `XRF1.MKE`
(`a19b45b8b67320bc16ec1e0145db928e`; only XenonPlatform differs from
`XGDV.MKE`, binary `b8b590fa…`, keys `XenonFBRefreshInterrupts`, `Band16`,
`FastLoop`, `Timing` on) with `RFSH1.ELF`; the control `XRF0.MKE`
(`e92723eb…`, same binary, fix keys off). Not staged; the start is the owner's.

### A. The audio part on a boot of `XRF1.MKE`, written before the run

The default sound driver (`XGDV.MKE`'s XenonAudio 0.0.5), nobody listens.
About 5 minutes with the desk, claim with `quiet`, after the `gpu` thread's
own steps:

```
tools/host/audio-au1.sh check
tools/host/audio-au1.sh timer
tools/host/audio-au1.sh runs C0-rfsh1 5
```

Record the screen size of the boot (720p or 1080p: `system.log`'s
`xbox360-inherited-scanout` and XenonFramebufferTest's probe line) and compare
only with the base of the same size (16:43 section):

| | Base 1080p (`gdvfix`, 13:27 to 13:30) | Base 720p (`gdvfix`, 16:43 to 16:46) | Pass on `rfsh1` |
| --- | --- | --- | --- |
| R1, the timer's added ticks/s while playing | +1,927 | +2,957 | **4,000 or more** (4,630 is its rate with interrupts always on) |
| R2, clip errors: timer step / `runs` 5 | 6 / 8 | 0 / 0 | **0 / 0** |
| R3, `say`'s median in `runs` 5 | 7.7 s | 6.8 s | **at most the base's median of the same size** |
| R4, external interrupts/s, idle / playing | not counted | 44 / 77 | **at most 100 / 150** (more means a storm with the copy's interrupts on) |
| R0 | | | no panic, `kextstat` unchanged by these steps, screen saver off, load recorded |

At 720p R2 tests nothing (the base already has 0) and R1 carries the
result; at 1080p both do.

What the outcomes mean:

- **R1 to R4 pass:** from the audio side the copy no longer starves the
  driver's timer. Next is the listening in B.
- **R2 and R4 pass, R1 between 1,000 and 4,000:** interrupts come in, but the
  driver's handler still waits. The driver's timer is an
  `IOTimerEventSource` (`XenonAudioDevice.cpp:112`), so its handler runs as a
  thread call, like the copy's own timer (the `gpu` thread's reading of
  xnu-792.24.17: callout threads at priority 94). Whether it gets the
  processor between two bands decides R1. The gaps may then be near one
  scheduler quantum (10 ms), close to T2's 10.67 ms: B's listening is still
  worth it, and its `timer` and `runs` tell more.
- **R1 below the base of the same size, or R2 fails at 1080p:** the copy
  still starves the audio path. No listening on B's archive; a note to the
  `gpu` thread with the numbers.

### B. The archive for the first listening the owner can hear: `XAU5.MKE`

Composed by decision 4 (`coordination/decisions.md`, 2026-12-06 12:41), from
the active archive, one `repack_kext.py` step per driver:

1. `XGDV.MKE` (`cdddf867bda5b42c39323edec16f4363`) + XRF1's XenonPlatform
   (taken from the `gpu` thread's Tiger `mkextunpack` of `XRF1.MKE` on the
   Xbox, `~/osx360-gpu/refresh/u-rf1`; binary
   `b8b590fae1aa9e36719e1cf762cd703f`, plist
   `61534ef018e41cc581f14c1e7a2ad5ba`): the result is **byte for byte
   `XRF1.MKE`** (`a19b45b8…`).
2. That + `XAU2.MKE`'s XenonAudio (`au3.kext`: binary
   `feba53c89903fca52654ba24bdf601e1`, plist
   `5ce1beef46b6d94f43fe1d0ff77ee8b3`) = **`XAU5.MKE`
   `4abcbd4eb2a90133e5d5eb285867759c`, 421,728 bytes**.

Checks (17:01 to 17:02, looks and no-load checks, desk free, nothing loaded,
desk note written): Tiger's `mkextunpack -d` of `XAU5.MKE` on the Xbox: six
executables and plists byte-identical to `XRF1.MKE` and `XGDV.MKE`
(IOGraphicsFamily, XenonEthernet, XenonFramebufferTest, XenonPCI, XenonSATA,
XenonSMC); XenonPlatform and its plist identical to `XRF1.MKE`'s; XenonAudio
`feba53c8…` with plist `5ce1beef…`. Tiger's no-load link check:
XenonAudio "appears to be valid", symbols written with the loaded
IOAudioFamily `0x1e590000`, IOPCIFamily `0x1925b000`, IOUSBFamily
`0x1e0c0000`; XenonPlatform "appears to be valid", symbols written (its
libraries are only the kernel's). `kextstat` 49 lines before and after.
Files: `~/osx360-audio/xau5/XAU5.MKE` on the Xbox (with `u-xau5`, `symA`,
`symP`), `~/osx360-build/audio/mkext/XAU5.MKE` on the G5, both
`4abcbd4e…`. Not on the stick.

**Why XAU2's XenonAudio and not XAU4's** (the lead asked for XAU4's):
decision 4, term 3 asks that each driver differ from a version that has
passed its own sitting only by the one feature. `XAU2.MKE`'s XenonAudio is
`XAU1.MKE`'s (booted as `au1` on 2026-12-06 12:19, health PASS before and
after, no panic) plus AU-3's gain behind `XenonAudioGainTop`, nothing else
(`edadc20`). `XAU4.MKE`'s carries three more things, two of them always on:
the mute fix (`b797d23`, the muted clip path), the timer counters in the
timer's path (`89de3bf`), the time base change (`125b612`); and it has not
booted. If XAU4's is wanted, `tw1` (XAU4 alone) has to pass first; then it
is one repack step. What XAU5 lacks: G11 (mute and unmute; the mute path is
today's) and the counters (longest gap, lost wraps).

**Profile.** An ELF that is `GDVFIX.ELF` with the archive name `XAU5.MKE`
(3 bytes, as `AU1.ELF` and `RFSH1.ELF`), a XeLL entry of its own, by the
boot safety protocol; the default stays `gdvfix`. New stick names for my
row of `THREADS.md`, section 6: `XAU5.MKE` and the ELF (the lead names it).
Only after `rfsh1` has passed on its own.

### C. The listening on `XAU5.MKE`, written before the run

From the PC, claim with `quiet`; the owner at the console; before each sound
it is announced and 5 s pass. `S` is
`say "The quick brown fox jumps over the lazy dog."`. Tool:
`~/osx360-audio/xenon-audio-set-au3` (`8722230e…`, already on the Xbox).

**The television first.** The owner's normal setting for television
programmes, set before L2 and left alone, a hand on the remote. Not turned
up to find today's sound: at that setting today's level is not heard at all
(13:46), and step 0 is 50 dB above it.

| Step | Command | Listener | Expected |
| --- | --- | --- | --- |
| L0 | `xbox-health.sh --no-gpu-suite`; `audio-au1.sh check` | no | health PASS; AU-1 keys 0/0/Yes, volume 99; the refresh keys on in XenonPlatform's `ioreg` |
| L1 | `audio-au1.sh timer`; `runs C0-xau5 5` | no | R1 to R4 as on `rfsh1` |
| L2 | `xenon-audio-set-au3 gain 255` | no | `system.log` `gain top 255` (the AU-3 driver runs) |
| L3 | `gain 30`, then `gain 0` (no sound) | no | both refused |
| L4 | `gain 50`; S | yes | as today: nothing or barely |
| L5 | `gain 40`; S | yes | 10 dB louder; likely still nothing |
| L6 | `gain 30`; S | yes | faint (speech about −44 dBFS RMS) |
| L7 | `gain 20`; S | yes | quiet |
| L8 | `gain 10`; S | yes | about broadcast speech (−24 dBFS RMS) |
| L9 | `gain 0`; S | yes | about 10 dB above broadcast speech (peaks −1.4 dBFS) |
| L10 | at the owner's T: S three times, 10 s apart | yes | each heard whole |
| L11 | at the owner's T: `audio-au1.sh runs R6-hdmi 10` | yes | AU-1's baseline: the owner notes which runs lost the start |
| L12 | `gain 255`; S; health | yes | today's level again: nothing at this setting |

The owner says "stop" at the first step of L4 to L9 that is loud enough;
the steps after it are not played and that T is the owner's T.

**Pass criteria:**

- I0: no panic; health PASS at L0 and L12; screen saver off and load below
  0.5 before each `runs`.
- I1: L3 refuses 2 of 2; L4 is at today's level.
- I2: every step played is louder than the one before it; none crackles,
  buzzes or distorts; no clip error in `system.log` from L4 to L10.
- I3: L10: 3 of 3 sentences heard whole, from "The quick" to "dog" (the
  first sound from the driver that the owner can hear whole; it shows the
  copy's fix by ear).
- I4: L12 back to today's level.
- AU-3's candidate passes with I0 to I4. Then a profile with
  `XenonAudioGainTop` at the owner's T as a plain key, on its own, before
  anything goes to `main`.
- L11 is a measurement for AU-1: 10 of 10 heard from the first sound means
  AU-1 is done on HDMI without a candidate (the rear connector stays); 3 or
  more lost brings the AU-1 candidates back, on a later archive.

### Next step

Wait for `rfsh1`'s start (the owner's). Then A's three commands with the
desk, and the note with R1 to R4. If they pass: the lead stages `XAU5.MKE`
with its ELF on the owner's word, and C.

## 2026-12-06 17:43: R1 to R4 on `rfsh1` (claim 17:43 to 17:46, nobody listened)

State: profile `rfsh1` (`XRF1.MKE` `a19b45b8…`, `RFSH1.ELF`), the owner's
eject start, boot of 17:32:14, **1920x1080** (`XenonFramebufferTest: attached
to inherited 1920x1080 framebuffer`), driver cache used, one processor,
nothing loaded by hand; XenonAudio 0.0.5 from `XGDV.MKE` (the default sound
driver), volume 99, keys absent. XenonPE, by the lead: copy 548 to 550 ms
per screen in 68 bursts 10 ms apart, longest burst 8.3 ms. Load 0.60 to
0.73, screen saver off, `kernel_task` 35.6% (one 3 s `top` sample). Commands
with `LC_ALL=C`. Criteria: section "2026-12-06 17:00", A.

| | Base 1080p (`gdvfix`, 13:27 to 13:30) | `rfsh1` 1080p (17:43 to 17:46) | Criterion | Result |
| --- | --- | --- | --- | --- |
| R1, the timer's added ticks/s while playing | +1,927 | **+3,340** (idle 269.0/s: 2,784 in 10.35 s; playing 3,609.1/s: 37,751 in 10.46 s) | 4,000 or more | **not met** |
| R2, clip errors: timer step / `runs` 5 | 6 / 8 | **0 / 0** (0, 0, 0, 0, 0) | 0 / 0 | pass |
| R3, `say`'s median in `runs` 5 | 7.7 s (6.6 to 10.1) | **6.1 s** (6.1, 6.1, 6.2, 6.4, 6.0) | at most 7.7 s | pass |
| R4, external interrupts/s, idle / playing | not counted | **55 / 78** | at most 100 / 150 | pass |
| R0 | | no panic; `kextstat` the seven drivers before and after; nothing loaded | | pass |

**Reading (the meaning written at 17:00 for this case).** R1 between 1,000
and 4,000 with R2 and R4 passing: interrupts come in, but the driver's
handler still waits part of the time. The kernel's own timers now run at
96% of their full rate (idle 269/s against 280/s), the audio timer's thread
call at 72% (3,340 of 4,630/s): it waits behind the copy's bursts, which run
as a thread call too. The longest wait is bounded by the longest burst,
8.3 ms (the lead's number), under T2's 10.67 ms (a lost wrap) and far under
T3's 43 ms (the hardware running dry). So no wrap should be lost and the
hardware should not run dry [inference; the default driver has no counters
for the longest gap]. What is measured fits it: no clip error in about 40 s
of playing (base: 14), and `say`'s times close together and 1.6 s shorter on
the median. The margin to T2 is about 2.4 ms. R1's threshold was a proxy for
"keeps its rate"; the bound that matters is the longest gap, and the bursts
keep it under 10.67 ms. **The listening on `au5` (C) is worth running as
planned.** If it skips, the next step is a band that yields after each
burst (the `gpu` thread's file), not an audio change.

### Next step

The listening on `au5` (`AU5.ELF` `32ebe811…` with `XAU5.MKE` `4abcbd4e…`,
staged by the lead after `network`'s slot), by C's L0 to L12, when the lead
hands over the claim after the eject start, the owner at the console and the
television at the owner's normal setting for television programmes.

## 2026-12-06 17:58: the listening on `au5`, and the samples' byte order

State: profile `au5` (`AU5.ELF` `32ebe811…`, made and staged by the lead,
with `XAU5.MKE` `4abcbd4e…`), the owner's shutdown 17:55:04 and eject start,
SSH 17:56:45, **1920x1080**, cache boot (64676 free pages), one processor,
nothing loaded by hand. XenonPE: "refresh candidates: interrupts on, band 16
rows (10 ms apart), fast loop on, timing on"; copy 549 ms per screen in 68
bursts, longest 8.3 ms (the lead). XenonAudio is `XAU2.MKE`'s (`feba53c8…`,
AU-1 + AU-3, keys off). Its boot line: `measureTimeBase(): Time base
247822600 ticks/s out of range, not used` (the one `IODelay(10000)` took
about 49.6 ms at boot; the time base is used only by the AU-1 switches,
which stayed 0; `XAU4.MKE`'s shortest-of-eight measurement is the cure).
Claim 17:58 to 18:19 (`quiet`). Criteria: section "2026-12-06 17:00", C.

**Without the owner (L0 to L3).** Health PASS (17:58; WindowServer, Finder,
Dock, loginwindow; 12 crash logs; no panic log; 8 MiB Ethernet; `say` 0).
`check`: keys 0/0/Yes, volume 99, tool `8722230e…`. `timer`: idle 265/s
(2,783 in 10.50 s), playing 3,607/s (38,020 in 10.54 s), **+3,342/s**,
external interrupts 56/s idle and 72/s playing, **0 clip errors**.
`runs C0-xau5 5`: **0 clip errors**, `say` 6.3, 6.2, 6.2, 6.3, 6.2 s (load
0.64 at the start: above I0's 0.5; my wait loop failed on Tiger's missing
`seq`). `gain 255`: `gain top 255` in `system.log`. `gain 30` and `gain 0`:
**refused 2 of 2** ("more than 10 dB louder than 50").

**With the owner** (the owner's words in the audio session; desk notes):

| Time | Step | The owner |
| --- | --- | --- |
| 18:03:01 | gain 50 (L4, today's level, bit for bit) | "I heard it very well, but play 40 to see if it gets louder" |
| 18:04:10 | gain 40 (L5) | "Stop it, it is in the same volume but the sound is broken, like it is too loud. you can play it again at 40 and I record it." |
| 18:07:16 | gain 40 again, recorded | "Same broken" (recording 1, 3.2 s) |
| 18:14:51, 18:15:02 | TV turned down; gain 50, then gain 40 | (asked to play again) |
| 18:15:45, 18:15:55 | gain 50, then gain 40, recorded | recording 2, 13.4 s |

No clip error in any of them. Gain back to 255 at 18:05, 18:07, 18:16.
Health after (18:19): PASS, 12 crash logs, no panic log.

**The recordings** (phone, AAC 48 kHz mono; analysed with `ffmpeg` and
Python, no file run; the reference is Tiger's own `say -o` of the sentence,
rendered on the Xbox without playing):

- Recording 2: the gain 50 sentence at RMS −23.1 dBFS, the gain 40 sentence
  at **−25.7 dBFS**: 2.6 dB quieter, although the driver sends it 10 dB
  louder.
- Recording 1 (gain 40): a broadband haze up to 8 kHz over the whole
  sentence, which the reference has only at the fricatives; the sentence
  lasts about 2.2 s against the reference's 2.9 s and starts abruptly after
  0.6 s of room noise: about 0.6 s is missing, most likely the start (AU-1's
  lost start, still there with the copy fixed) [inference: the phone's level
  control flattens the envelope, so the pieces cannot be aligned word by
  word].

**The cause, from the code.** `XenonAudioEngine::initHardware` declares the
stream `kIOAudioStreamByteOrderLittleEndian` (`XenonAudioEngine.cpp:49`,
since the first commit `f78a3f3`), and the descriptors are written with
`OSSwapHostToLittleInt32` (`XenonAudioDevice.cpp:786`): the hardware reads
little-endian. But `clipOutputSamples` stores each sample with
`ConvertFloatToSInt16` in the processor's own big-endian order. A sample
written big-endian and read little-endian:

| Written (LSB) | Read | |
| --- | --- | --- |
| 50, 87, 100, 127 | 12,800, 22,272, 25,600, 32,512 | ×256 exactly, **+48.2 dB, clean** |
| −50, −87, −128 | −12,545, −22,017, −32,513 | ×256 within 1 LSB |
| 128, 200, 277 | −32,768, −14,336, 5,377 | **wrapped: broken** |

So the old table's "−50 dB at full volume" plays at about −2 dB: a normal,
clean level as long as no sample passes ±127 (the sentence's peaks at gain
50 are about ±87). That is why the driver was set to −50 dB, why gain 50
was "heard very well" on a television at its normal setting, and why gain
40 (peaks about ±277) is "broken" and no louder. It also corrects my answer
of 13:46: today's level is not 40 dB under television speech; "nothing" at
13:39 was the copy's windows. [The hardware's byte order is inferred from
the driver's declaration, the descriptors and the two recordings; it fits
every observation of the day.]

**Against the criteria:** I0 pass except the load before `runs` (0.64); I1
pass (2 of 2 refused; gain 50 as today); **I2 fails** (gain 40 broken, no
louder) for the cause above; I3 and L6 to L11 not reached (the owner said
stop); I4 the gain back to 255 and health PASS. **AU-3's candidate as built
fails**; its tables are right, the samples' byte order is wrong.

### The next candidate (not built yet)

- In `clipOutputSamples` store `OSSwapHostToLittleInt16(...)` of each sample
  (an inline of `libkern/OSByteOrder.h`, as the driver's descriptors already
  use: no new kernel import), and the same for the AU-1 idle signal's
  `XenonAudioFillIdle`. Zeros are the same in both orders.
- Behind a key, off by default: with the swap on and the old table, the
  sound drops by 48 dB (true −50 dB: inaudible), so the default must stay
  as it is until the gain is set with it. A run-time switch only while the
  gain top is 50 or more (or off): turning the swap off at a high gain would
  play the wrapped noise loudly, so the driver refuses it.
- With the swap, today's loudness is about T = 2. The listening steps T 50,
  40, 30, 20, 10, 0 then start inaudible and reach today's loudness at about
  T 0 to 2; the owner's television setting of today is the right one.

### Next step

Build the byte-order candidate on the G5 from clean (new 8.3 archive name,
link check, `mkextunpack`), on top of `XAU2.MKE`'s XenonAudio (one new
thing), with its listening test written before the run; then the lead's
queue. Until then the default driver stays as it is: its level is right by
accident and only samples above ±127 break.

## 2026-12-06 18:22: the byte-order candidate, `XAU6.MKE`

The lead's word of 18:22: yes to the candidate in the host lane, in
`XAU5.MKE`'s composition.

### The change (branch `audio/au3-byteorder`, commit `b0d6248`, on `edadc20`)

- Key `XenonAudioSampleSwap`, 0 (absent) by default: as before. 1: the clip
  loop stores each sample with `OSSwapInt16` (an inline of
  `libkern/OSByteOrder.h`), and `XenonAudioFillIdle` stores the idle signal
  the same way; the idle buffer is refilled when the order changes.
- Guards in the test switches (the order is checked before the gain, against
  the gain in force): the swap changes only while the gain top is 50 or more
  (or the old table), because either way it moves the level by 48 dB; a gain
  top below 50 is refused while the swap is off (those samples wrap: loud
  and broken). The 10 dB step rule stays.
- `xenon-audio-set` gets `swap 0|1`. The boot line "Byte-order candidate:
  samples stored little-endian" appears only when the key is 1.
- One new thing on `XAU2.MKE`'s XenonAudio (decision 4, term 3).

### Built and checked

- G5, from clean (`~/osx360-build/audio/bo/`, sources `git archive b0d6248`):
  XenonAudio **`d1f8c507546cd7132812c35994c84d07`**, 98,072 bytes; the one
  warning is the base's (`unused variable 'control'`); kernel imports 562,
  **identical** to the base and to `au3`; the swap's instructions are there
  (15 against 0 in `au3`). Tool `xenon-audio-set-bo`
  **`0b00d7c46c4c7f6d5eeb7fdf8839a852`** (10.4u SDK).
- **`XAU6.MKE` `8d8ef4bcf4af392c1cb0b30afbc17bca`, 423,232 bytes:** from
  `XGDV.MKE`, step 1 XRF1's XenonPlatform (the result is byte for byte
  `XRF1.MKE`, checked again), step 2 this XenonAudio with `XAU2.MKE`'s plist
  (`5ce1beef…`: AU-1 keys 0, test switches on, no gain or swap key).
- Tiger on the Xbox (18:24 to 18:26, looks and no-load checks, desk free,
  desk note written; the `au5` boot): `mkextunpack`: seven kexts and plists
  identical to `XRF1.MKE`'s, XenonAudio `d1f8c507…` with plist `5ce1beef…`
  (= `XAU5.MKE`'s plist); `kextload -n -t -z -s` with the loaded IOAudioFamily,
  IOPCIFamily and IOUSBFamily: XenonAudio "appears to be valid", symbols
  written; XenonPlatform "appears to be valid"; `kextstat` 49 lines before and
  after.
- Files: Xbox `~/osx360-audio/xau6/XAU6.MKE` (with `u-xau6`, `symA`, `symP`)
  and `~/osx360-audio/xenon-audio-set-bo`; G5
  `~/osx360-build/audio/mkext/XAU6.MKE` and `bo.kext`. Not on the stick.
- Stick names: `XAU6.MKE`, the ELF `AU6.ELF` (`GDVFIX.ELF` with the archive
  name `XAU6.MKE`, 3 bytes; the lead's), the XeLL entry `au6`,
  `kboot.conf.before-au6.bak`.

### Listening test on `au6`, written before the run

From the PC, claim with `quiet`; the tool is
`~/osx360-audio/xenon-audio-set-bo` (`X` below); `S` is
`say "The quick brown fox jumps over the lazy dog."`; every sound announced
in the session, 5 s before (15 s if the owner records). **The television at
the owner's normal setting** (the first one of 18:03, at which today's sound
was "heard very well"): with the swap the steps reach today's loudness only
at gain 0 to 2, so no step is louder than this afternoon's gain 50 by more
than 2 dB.

| Step | Command | Listener | Expected |
| --- | --- | --- | --- |
| B0 | health; `audio-au1.sh check` | no | PASS; keys 0/0/Yes, volume 99 |
| B1 | `timer`; wait for load below 0.5; `runs C0-xau6 5` | no | 0 clip errors (as `au5`) |
| B2 | `X gain 255`; `X gain 40`; `X swap 1`; `X gain 30`; `X swap 0`; `X swap 1`; `X gain 50`; `X gain 40`; `X swap 0`; `X gain 255` (no sound) | no | accepted, **refused** (no swap), accepted, **refused** (more than 10 dB), accepted, accepted, accepted, accepted, **refused** (gain 40), accepted; each in `system.log` |
| L1 | `X swap 1` (gain 255): S | yes | **nothing**: the old table at its true −50 dB, 48 dB below this afternoon |
| L2 | `X gain 50`; `X gain 40`: S | yes | nothing or barely (38 dB below this afternoon) |
| L3 | `X gain 30`: S | yes | faint |
| L4 | `X gain 20`: S | yes | quiet |
| L5 | `X gain 10`: S | yes | clear, 8 dB below this afternoon |
| L6 | `X gain 0`: S | yes | about this afternoon's gain 50, **clean** (peaks −1.4 dBFS, no wrap) |
| L7 | at the owner's T: S three times, 10 s apart | yes | each whole |
| L8 | comparison: `X gain 255`; `X swap 0`: S (today's sound); `X swap 1`; gain 50 down to the owner's T in steps without sound: S | yes | about as loud, the second clean |
| L9 | at the owner's T: `audio-au1.sh runs R6-hdmi 10` | yes | AU-1's baseline: the runs that lost the start |
| L10 | `X gain 255`; `X swap 0`; health | no | the boot's state; PASS |

The owner says "stop" at the first step of L2 to L6 that is loud enough; the
steps after it are not played.

**Pass criteria:** J0 no panic, health PASS at B0 and L10, load below 0.5
before each `runs`. J1 B2 exactly as in the table (3 refused, 7 accepted).
J2 L1 not heard: it shows that the hardware reads little-endian (if L1 is as
loud as this afternoon, the byte-order explanation is wrong: stop, `swap 0`,
`gain 255`). J3 every step played louder than the one before it and none
broken, crackling or buzzing; no clip error. J4 L8: the two about equally
loud, the candidate clean. J5 L7 3 of 3 whole. With J0 to J5 the candidate
passes; next is a profile with `XenonAudioSampleSwap` 1 and
`XenonAudioGainTop` at the owner's T as plain keys, on its own, before
anything goes to `main`. L9 is a measurement for AU-1 (10 of 10 from the
first sound closes AU-1 on HDMI).

### The lead's question: a hand load instead of a start?

Not tried. What the source and the rules say:

- It needs `kextunload` of the running XenonAudio first (same bundle
  identifier and version), while `coreaudiod` holds user clients on its
  engine. XenonAudio has no `stop()` of its own: the family's
  `IOAudioDevice::stop` has to stop the engine (our `stopAudio` stops the
  DMA) before `free()` releases the descriptor and sample buffers;
  `free()` itself stops the channel only in AU-1's idle mode. If the channel
  still runs, the hardware reads freed memory (reads only, so noise rather
  than corruption, but the pages can be reused).
- Whether Tiger's `kextunload` terminates an audio engine with
  `coreaudiod`'s clients open, whether it removes the boot's personality
  from the catalogue (if not, IOKit can match the boot's XenonAudio again at
  once), and how `coreaudiod` takes a device that disappears and comes back:
  not known here (kext_tools and IOKitUser are public source, not read for
  this). XenonAudio has never been unloaded on this machine.
- The hand-loaded audio probe of 2026-11-25 ended in a stopped processor; a
  panic leaves no record; a stuck `coreaudiod` means no sound until a restart.
  Either way the owner's restart is needed after all.
- The rule on kernel imports holds for the new kext (562, identical), but a
  hand load also changes nothing in `/System`, so the driver cache stays.
- **Recommendation: the start (`au6`), as for `tw1`.** It uses the path that
  booted `au1` and `au5` cleanly. The hand load would save one restart and
  risk the sitting.

### The lead's question: the 0.6 s missing at the start, with the copy fixed

Measured in the owner's two recordings (phone, n = 2): the gain 40 sentence
(recording 1) lasts about 2.2 s and the gain 50 sentence (recording 2) about
2.1 s, against 2.9 s for Tiger's own rendering; each starts abruptly after
room noise, so about 0.6 to 0.75 s is missing, most likely at the start.
What that leaves of AU-1's explanations:

- **The screen copy: refuted as the cause of the lost start.** The copy ran
  in bursts of at most 8.3 ms, no clip error, and the start was still lost.
- **The engine start:** ruled out on 2026-11-25 (round E: lost while the
  engine was already playing zeros); unchanged.
- **S1, the television (HDMI sink) mutes on digital silence or on a stopped
  stream and needs about 0.5 to 0.75 s to open:** what is left, now the
  leading explanation. The byte order does not touch it (zero is zero in both
  orders).
- **The AU-1 candidates test S1 directly:** A (keep the stream running
  between sounds) and B (an idle signal of ±N LSB, never exact zero).
  **B must only be tried with the swap on:** with today's byte order ±1 LSB
  plays as ±256 (−42 dBFS), a square wave at 24 kHz that the television may
  not handle quietly. A is unaffected.
- The count that decides it is the owner's ears over 10 runs (L9), not two
  phone recordings.

### Next step

Waiting for the lead's queue and the owner's start of `au6`; then B0 to L10
above. Nothing loaded; `swap` and `gain` are run-time switches only.

## 2026-12-06 21:47: the listening on `au6` (the byte-order candidate)

State: profile `au6` (`AU6.ELF` `de58db0e…`, `XAU6.MKE` `8d8ef4bc…`, staged by the
lead on the owner's "Yes, do it" of 21:42), the owner's eject start 21:45,
1920x1080, cache boot (64675 free pages), one processor, nothing loaded by
hand; no "Byte-order candidate" line at boot (the key absent: swap 0).
XenonAudio `d1f8c507…` (`audio/au3-byteorder` `b0d6248`), XenonPlatform as
`XRF1.MKE` (the copy in bands). Claim 21:47 to 22:07 (`quiet`). Criteria:
section "2026-12-06 18:22".

**Without the owner.** B0 health PASS (12 crash logs, no panic, 8 MiB,
`say` 0); keys 0/0/Yes, volume 99; tool `0b00d7c4…`. B1 `timer`: idle
268.7/s, playing 3,582.7/s, **+3,314/s**, external interrupts 57/83 per s,
**0 clip errors**; `runs C0-xau6 5` after 5 minutes of waiting (the load
stayed at 0.55, not below 0.5): **0 clip errors**, `say` 6.9, 6.2, 6.2,
6.2, 6.2 s. B2: **exactly as written, 3 refused** (gain 40 "without the
sample swap", gain 30 "more than 10 dB louder than 50", swap 0 "at gain top
40 (below 50)") **and 7 accepted**.

**With the owner** (TV at the normal setting; the owner's words in desk
notes; no clip error in any play):

| Time | Step | The owner |
| --- | --- | --- |
| 21:55:34 | L1: swap 1, gain 255 | "It was super super super silent. I heard just something whispering" |
| 21:56:26 | L2: gain 40 | "It was a little bit louder. You can go to 30" |
| 21:57:01 | L3: gain 30 | "Louder again, go to 20" |
| 21:57:29 | L4: gain 20 | "Louder and clean, go to 10" |
| 21:57:52 | L5: gain 10 | "Was louder, but not clean we have to go back to 20" |
| 21:59:03 to 21:59:40 | L7: gain 20, three sentences 10 s apart | "I only heard one and the sound was bad" |
| 22:00:06 | gain 20, one sentence (for a recording) | |
| 22:01:42, :56, 22:02:11 | gain 20, three sentences, recorded | (recording 3, 35.9 s) |
| 22:05 | | "Yes, stop here" |

**Recording 3** (phone, 48 kHz AAC): all three sentences are there, 15 s
apart as played, at the same level; each lasts **2.33, 1.80 and 2.19 s**
against 2.87 s for Tiger's rendering: **0.6 to 1.1 s of each is missing**.
Where in the sentence cannot be told from the phone's envelope (alignment
correlations 0.36 to 0.48, contradictory). The voiced parts show clean
harmonics without the broadband haze of the afternoon's gain 40; short
broadband stripes fall at the same places in each sentence (the consonants),
not at regular intervals (no dropout pattern).

**Against the criteria:** J0 pass except the load before `runs` (0.55);
**J1 pass** (3 refused, 7 accepted); **J2 pass**: the old table with the
swap is a whisper, 48 dB below the afternoon: **the hardware reads the
samples little-endian, the byte-order explanation holds**; J3 **pass for 40,
30, 20** (each louder, 20 "clean"), **fail at 10** ("louder, but not clean");
gain 0 not played; J4 (L8) not run; **J5 fail** (pieces missing: one of
three heard at 21:59, 0.6 to 1.1 s short in the recording); L9 not run (the
owner stopped). End: gain 255, swap 0 as booted, health PASS (22:06).

**What it means.**

- The byte-order fix is right and needed: without it no gain below 50 can
  play clean; with it 40 to 20 are clean and in steps. It does not yet pass
  as a whole (J3 at 10, J5).
- **Gain 10 not clean** (peaks about −11 dBFS, speech about −24 dBFS RMS,
  the level of broadcast speech) is not explained. The afternoon's sound at
  gain 50 without the swap played at about −2 dB and was "heard very well".
  To tell the TV from the Xbox: the same step on the rear connector, or the
  TV 10 dB lower, or a recording of gain 20 against 10.
- **The missing 0.6 to 1.1 s per sentence**, now with the copy fixed and
  the samples right, at a level 18 dB below the afternoon: S1 (the
  television mutes on silence and opens late) fits best; a quieter signal
  may take longer to open it. The AU-1 candidates are in this XenonAudio and
  switch at run time with `xenon-audio-set-bo` (`keep 1|2`, `idle N`); with
  the swap on, the idle signal plays at its true level (±N LSB). **They can be
  tried on this boot without a restart**, with the owner listening.

### Next step

With the lead and the owner: on the `au6` boot, the swap on at gain 20, AU-1
candidate A (`keep 1`) and then B (`idle 4`), each with `runs R7-hdmi 5`
(the owner counts sentences heard whole), against the same without them;
criteria to be written before the run. And the gain 10 question (rear
connector or the TV lower). Until then: the boot as booted (gain 255,
swap 0).

## 2026-12-11 12:20: the lead's merge question (decisions 29 and 30), host lane

The lead's question of 12:17: which `audio` work meets (1) a passed hardware
test with criteria written before and (3) the default boot unchanged.
`origin/main` was `a52188e` at 12:17 (not `27a9fa6`: level 1's record came in
at 12:16); merged into this branch as `0dcccdf`, no conflict, XenonAudio and
the audio files untouched by it.

- **Nothing meets (1).** The nearest is `audio/au3-byteorder` `b0d6248`
  (queue 26, `au6`, 2026-12-06 21:47 to 22:07, criteria of 18:22 above):
  J1 and J2 passed (3 refused and 7 accepted; swap on at gain 255 a whisper:
  the hardware reads little-endian), J3 passed at 40, 30, 20 and **failed at
  10**, **J5 failed** (one sentence of three heard; 0.6 to 1.1 s of each
  missing in the recording), J4 and L9 not run, the load 0.55 before `runs`
  (criterion below 0.5); 0 clip errors and health PASS throughout. By its
  own criteria it goes to `main` only after a profile with the keys set
  passes.
- It would meet (3): main's XenonAudio has not changed since the branch
  point `94e63e8`, the repository's plist is the same as main's (no AU-1,
  gain, swap or test-switch key: all off), and the default `rfsen`'s archive
  is not touched by a merge.
- **Not run, failed or superseded:** AU-1's candidates (queue 13, `au1`, no
  listening result: the copy's deaf windows); the timer study and time base
  (queue 23, `tw1`, never run, superseded by the copy's fix); the gain alone
  (queue 18 superseded; queue 25, `au5`, failed: the byte order).
  `claude/audio` (`f14a0d2`, audfix) is in `main` already.

### Next step

The next console step for `audio`: one eject start of `au6` (or an `au7`
composed on `XRSN.MKE` with the same executable and swap 1, gain top 20 in
the plist), the owner's ears about 20 minutes: three sentences at gain 20
with AU-1 candidate A (`keep 1`), then B (`idle 4`), `runs R7-hdmi 5` each
counted by the owner, and gain 10 on the rear connector; criteria written
before. With that passed, `b0d6248` (keys off) can be proposed for `main`.

## 2026-12-11 12:28: `au7`, the byte-order fix as plain keys (queue 53), written before the run

The lead's word of 12:24: make the next console step ready in the host lane, `au7` on
`XRSN.MKE`, the criteria written before with numbers, a run sheet for the owner's ears, a
dry-run of the script, a queue row. It is the profile `au6`'s criteria asked for before anything
goes to `main` (section "2026-12-06 18:22", the end of the pass criteria).

### The archive

- **`XAU7.MKE` `605ed906d1778e418b7e357657920a19`, 443,264 bytes**, from the default's
  `XRSN.MKE` (`92025222…`) in one step (`tools/host/repack_kext.py`): XenonAudio's executable
  is `au6`'s **`d1f8c507546cd7132812c35994c84d07`** (`audio/au3-byteorder` `b0d6248`), its
  plist `88224927ffb2a75156dd3dc6ad109c2a` is `au6`'s (`5ce1beef…`: AU-1 keys 0, test switches
  on) plus `XenonAudioGainTop` 20 and `XenonAudioSampleSwap` 1. Nothing else changes.
- Checks on the PC and the G5 (12:22 to 12:25): the repack tool finds the other seven kexts
  byte-identical; Leopard's `mkextunpack` on the G5 unpacks eight kexts, seven identical
  file for file with `XRSN.MKE`'s, XenonAudio `d1f8c507…` with plist `88224927…`; its 562
  kernel imports are **the same 562** as the default's XenonAudio (`1b5beed2…`), none new.
  **Still to do before staging:** Tiger's `mkextunpack` and the no-load link check on the Xbox,
  at a free desk (the desk was held by `gpu` for b23).
- Files: G5 `~/osx360-build/audio/au7/` (`XAU7.MKE`, `XRSN.MKE`, `au7.kext`, the unpacked
  trees). Stick names (ours, `THREADS.md` section 6, to be added): `XAU7.MKE`, `AU7.ELF`
  (the lead orders it from `firmware`: `RFSEN.ELF` with the archive name `XAU7.MKE`), the
  XeLL entry `au7`, `kboot.conf.before-au7.bak`.
- At boot, `initHardware` reads both keys before the first sound: the swap and the gain are in
  force from the first sample, the same values `au6` reached at run time (gain 20 "louder and
  clean"). The swap changes only at gain 50 or above, so `swap 0` is refused at this boot's
  gain: a wrong plist cannot reach a loud broken sound by the switches.

### The script

`tools/host/audio-au7.sh` (steps `check`, `guard`, `timer`, `say1`, `to new|old|ten`,
`set`, `runs`, `back`, `health`). Every step that plays or switches refuses to run unless the
desk is held by `audio` (tested: exit 4 while `gpu` held it). `DRY=1` answers every Xbox
command from a model of the driver's switch guards (`setProperties` in `b0d6248`). The dry run
of the whole sheet (12:27): 91 lines, 158 Xbox commands, no failure, `swap 0` refused at gain 20
as written, every step of `to old`, `to new` and `to ten` accepted, the end state 20 1 0 0. It
found one fault, fixed before this entry: `back` from gain 10 began with `swap 1`, which the
driver refuses below gain 50; `to new` now keeps the swap when it is already on. From five
start states (10 1, 40 1, 255 0, 50 0, 255 1) `to new` reaches 20 1 without a refusal.

### Criteria (written before the run)

State: `au7` (`AU7.ELF` + `XAU7.MKE`), the owner's eject start, one processor, nothing loaded
by hand; the boot kind (cache or one by one) named from `desk.sh state`. The television on
HDMI at the owner's normal setting (12-06's, at which gain 20 was "louder and clean").
`W(x)` is the number of sentences of a round of five that the owner hears whole, from "The
quick" to the run number.

- **K0** no panic; health PASS before and after (SSH, WindowServer, Finder and Dock, a 10 MiB
  transfer with matching checksums, sound).
- **K1** the plain keys: `ioreg` shows `XenonAudioGainTop` 20, `XenonAudioSampleSwap` 1,
  keep 0, idle 0, test switches Yes; this boot's `system.log` has "AU-3 candidate: volume
  table with full volume at -20 dB" and "Byte-order candidate: samples stored
  little-endian"; the tool `0b00d7c4…`; `swap 0` refused at gain 20, one log line.
- **K2** `timer`: idle to playing at least +3,000 decrementer ticks per second (`au6`:
  +3,314); **0 clip errors in every step of the run**.
- **K3** the first sentence at the boot's settings: the owner hears it about as loud as
  `au6`'s gain 20 and clean (no crackle, no breaking up).
- **K4** four rounds of five, 10 s of silence before each sentence; before each round the load
  below 0.6 (`au6`'s idle boot stayed at 0.55) and no screen saver (a round waits 5 minutes at
  most, then counts with its load named): `R7-new` (gain 20, swap 1, the boot's), `R7-old`
  (gain 255, swap 0: the default's sound, about 18 dB louder, "heard very well" on 12-06),
  `R7-A` (new + keep 1), `R7-AB` (new + keep 1 + idle 4).
- **K5** gain 10 with the television turned down to where the owner would listen quietly: one
  sentence, clean or not.
- **K6** back to the boot's state (20 1 0 0), health PASS.

**The profile passes** with K0, K1, K2, K3 and **W(new) ≥ W(old) − 1**: the level fix then
plays clean from the boot's keys and does not lose more of the sentences than the default's
sound does. Then `b0d6248` (every key off by default) can be proposed for `main` with this
record. AU-1, the lost part, is older than the fix (`audfix` 2026-11-25, `gdvfix` 12-06 block
E) and stays its own item; K4's other rounds decide its next step.

### What each outcome decides

| Outcome | Meaning | Next |
| --- | --- | --- |
| K1, K2 or K3 fails | the boot's key path does not play like `au6`'s run-time switches | back to 20 1 0 0, health; nothing to `main`; host lane |
| W(new) ≥ W(old) − 1, W(A) = 5 | AU-1 is S2: the channel standing still between sounds | `b0d6248` to `main` (keys off); `au8` = `au7` + `XenonAudioKeepRunning` 1 |
| W(new) ≥ W(old) − 1, W(A) ≤ 4, W(AB) = 5 | S1: something mutes on (near) digital silence | `b0d6248` to `main`; `au8` with keep 1 and idle 4 |
| W(new) ≥ W(old) − 1, W(A) ≤ 4, W(AB) ≤ 4 | neither switch is the fix; the level fix does not cause the loss | `b0d6248` to `main`, AU-1 open; next AU-1 step: the same rounds on the rear connector (S1 against S3/S4) |
| W(new) ≤ W(old) − 2 | the quieter sound loses more: the television opens late on quiet starts (S1 with a level threshold); gain 20 makes AU-1 worse | not to `main` at gain 20; W(AB) = 5: `au8` with keep 1 and idle 4, then the proposal; else a higher gain top, if K5 is clean |
| K5 clean | gain 10's roughness on 12-06 came from the television's loudness | the default's gain top may be 10 |
| K5 not clean | the signal itself is rough at gain 10 | the gain top stays 20; why, host lane |

**One missing part.** A round with one cut sentence has W = 4. A switch counts as the fix only
with 5 of 5, so one cut sentence in `R7-A` or `R7-AB` means that switch is not the fix and
the next row applies. Between `R7-new` and `R7-old` one sentence is within the margin: one
more cut sentence at gain 20 than with the default's sound does not keep the level fix from
`main`; two or more do. So the run decides either way. Expected from `au6`'s recording 3 (all
three sentences at gain 20 short by 0.6 to 1.1 s): W(new) 0 or 1.

### Run sheet for the owner (about 20 minutes of listening)

Before the start: the television on, on the Xbox's HDMI input, at the normal setting; if you
can, the phone ready to record each round (the recording decides where your count and the
sound disagree). Every sound is announced here 5 s before (15 s when you record). Move the
mouse or press Shift before each round: the screen saver starts after 20 minutes without input.

| About | Step | What plays | What you say |
| --- | --- | --- | --- |
| 0:00 | by program: `check`, `guard`, `timer`, `health` (about 6 min; you need not listen) | one long sentence (25 s) and one short one | nothing |
| 0:06 | K3: `say1 K3` | one sentence | as loud as on 12-06 at 20? clean? |
| 0:07 | `R7-new`: `runs R7-new 5` | five sentences, 10 s apart, ending "run 1" to "run 5" | for each number: whole or cut |
| 0:10 | `to old`; `R7-old`: `runs R7-old 5` | the same five, louder (the sound of 12-06 afternoon) | for each number: whole or cut |
| 0:13 | `to new`; `set 1 0`; `runs R7-A 5` | "Warm up.", then five | for each number: whole or cut |
| 0:16 | `set 1 4`; `runs R7-AB 5` | "Warm up.", then five | whole or cut; and anything heard in the pauses (a hum, a whine) |
| 0:19 | `set 0 0`; you turn the television down to where you would listen quietly; `to ten`; `say1 K5` | "Warm up.", then one sentence | clean or not; then the television back to normal |
| 0:21 | `back`; `health` | one short sentence | nothing; you may go |

You may say "stop" at any point: the script then goes `back` and runs `health`.

### Next step

Tiger's `mkextunpack` and the no-load link check of `XAU7.MKE` at the next free desk (looks,
no restart); the lead stages `au7` with `AU7.ELF` and asks the owner for the start. The run is
queue 53.

## 2026-12-11 12:45: the run on `au7` (queue 53)

State: `au7` (`AU7.ELF` `2ab38f2cbb9b2d9384731349ff10e8e5` from `firmware`, `XAU7.MKE`
`605ed906…`, staged by the lead 12:39 after Tiger's checks in its claim at 12:34:
`mkextunpack` eight kexts, only XenonAudio differs, `kextload -n -t -z` valid, the link
made its symbol file), the owner's eject start 12:42:49, cache boot (`vm_page_bootstrap`
64670), one processor, nothing loaded by hand; the lead's health PASS 12:44:07 (K0's
"before"). Claim 12:45 to 12:59 (`quiet`), the owner at the console answering in the lead's
thread. Run on the owner's "Yes, run the sheet" of 12:32 (the lead's sheet until 14:00).

**By program.** K1 pass: `ioreg` GainTop 20, SampleSwap 1, KeepRunning 0, IdleSignal 0,
TestKnobs Yes; this boot's lines "AU-3 candidate: volume table with full volume at -20 dB"
and "Byte-order candidate: samples stored little-endian" (and "AU-1 candidates: … time
base 0 ticks/s", as on `au1`); tool `0b00d7c4…`; `swap 0` refused ("sample swap 0 refused
at gain top 20 (below 50)"). K2 pass: idle 2,833 decrementer ticks in 10.52 s (269/s),
playing 38,646 in 10.65 s (3,629/s), **+3,360/s**; 0 clip errors.

**K3** (12:47:30, one sentence at the boot's settings, 0 clip errors, `say` 5.2 s). The
owner, about 12:50, through the lead: "it was clearly audible, but not complete and a little
crackle." **K3 fails** (written: clean, no crackle). So **`au7` fails; nothing goes to
`main`**; the table's row: host lane.

**Measurements after the failure, not criteria** (announced to the lead 12:49 with times;
R7-A and K5 dropped for time; `LOAD_WAIT` 30 s instead of 300 s so the times held; the load
before rounds 2 and 3 stayed 0.71 and 0.72 after 30 s):

| Round | State (gain swap keep idle) | First sentence | `say` per run | Clip errors |
| --- | --- | --- | --- | --- |
| R7-new | 20 1 0 0 | about 12:51:20 | 6.1, 6.2, 6.3, 6.5, 6.4 s | 0 |
| R7-old | 255 0 0 0 (the default's sound) | about 12:54:17 | 6.2, 6.3, 6.3, 6.3, 6.3 s | 0 |
| R7-AB | 20 1 1 4 | about 12:57:33 | 6.2, 6.2, 6.3, 6.4, 6.3 s | 0 |

Every switch accepted as modelled in the dry run; back to 20 1 0 0 at 12:58:55; health PASS
12:59:03 (8 MiB round trip, `say` 0, 17 crash logs, no panic); desk released 12:59:14.
The owner's words on the three rounds (in the lead's thread, received about 12:59, verbatim):

    12:51:00: 1. missing beginning  2. missing beginning and crackles  3. missing beginning
              4. missing beginning  5. missing beginning and crackles
    12:53:30: 1. louder, missing beginning and crackles  2. louder, missing beginning and more
              crackles  3. louder, missing beginning and less crackles  4. louder, missing
              beginning and less crackles  5. louder, missing beginning and no crackles
    12:56:45: 1. complete and crackles  2. complete and no crackles  3. complete and crackles
              4. complete and crackles  5. complete and no crackles

| Round | Whole W | With crackle |
| --- | --- | --- |
| R7-new (gain 20, swap on) | **0 of 5** | 2 of 5 |
| R7-old (the default's sound, about 18 dB louder) | **0 of 5** | 4 of 5 |
| R7-AB (gain 20, swap on, keep 1, idle 4) | **5 of 5** | 3 of 5 |

**What it shows.**

- **AU-1, the lost beginning:** the default's sound loses it as the new sound does (0 and 0 of
  5): the level fix does not cause it (W(new) ≥ W(old) − 1 holds). With the channel kept
  running and the idle signal of ±4 LSB (−78 dBFS) **all five are complete**, against 0 of 10
  without: candidates A and B together fix AU-1 on HDMI in this run. A alone was not run, so
  whether the idle signal is needed (S1: something mutes on near silence) or the running
  channel alone is enough (S2) is still open; one round of `set 1 0` decides it.
- **The crackle** is in all three rounds, 9 of 15 sentences, the most in the default's louder
  sound (4 of 5, "more crackles" in run 2): it is older than the byte-order fix and A and B do
  not touch it. K3's "clean" failed on a fault the default has too; that does not change K3's
  result.
- **Candidates for the crackle:** (1) timing: the timer's ticks run at 72 % of their rate here
  (K2: +3,360/s against about 4,630/s when interrupts are always on), with gaps as long as the
  screen copy's bands; late time stamps or a late position put the family's erase head or the
  HAL's writes in the wrong place, so zeros or old samples play inside a sentence. 0 clip
  errors does not exclude it: the family reports only a position more than one buffer ahead.
  (2) the HDMI path or the television, level-dependent (louder, more crackle). (3) the clip
  loop: read about 13:00, the range and the wrap are the family's, nothing found.

### Next step

Host lane: a candidate `au8` from `b0d6248` with the timer study of this branch (`89de3bf`,
`125b612`: per engine run the ticks, the longest gap between ticks and the late and lost
wraps, in `system.log`), built from clean on the G5 and composed on `XRSN.MKE`, the keys
`XenonAudioSampleSwap` 1, `XenonAudioGainTop` 20, `XenonAudioKeepRunning` 1,
`XenonAudioIdleSignal` 4 in the plist. Its run: the rounds of `au7` again with the crackle
counted against the default's sound (criteria written before), one round of A alone, and the
timer's counts beside each crackle; the rear connector if the owner can plug it in.

## 2026-12-11 13:04: `au8`, AU-1's fix as plain keys and the timer study (written before the run)

Built in the host lane after `au7` (section "2026-12-11 12:45"), for the next console slot the
lead gives; nothing on the Xbox or the stick.

### The candidate

- **Branch `audio/au8-timer` `a31f9e5`:** `b0d6248` (the byte-order candidate, the binary of
  `au6` and `au7`) with this branch merged in: the timer study (`89de3bf`: key
  `XenonAudioTimerWrap`, 0 by default, and per engine run with the test switches one line
  "Timer: ticks, longest gap, wraps stamped, lost"), the time base from the shortest of eight
  `IODelay(1000)` (`125b612`; on `au7` the old measurement gave 0, so mode 1's stamps had no time
  base), and the exact clear in the muted path (`b797d23`). Conflicts kept both sides; the
  test-switch line ends "gain top G, sample swap S, timer wrap W".
- **Wrap mode 1 is the crackle candidate.** In mode 0 a wrap is stamped only when a tick sees
  descriptor 0, so a late tick makes a late stamp, and a wrap no tick sees at descriptor 0 gets
  none (counted as "lost"); the last valid descriptor moves only at multiples of 4. Mode 1
  stamps any wrap, moved back to the moment of frame 0 by the hardware position, and keeps every
  descriptor but one valid (330 ms of runway). It switches at run time, at the next tick.
- **G5, from clean** (`~/osx360-build/audio/au8/build`, sources `git archive a31f9e5`):
  XenonAudio **`604268fa4cfdb75d82511b0b051cd079`**, 100,664 bytes, the base's one warning;
  562 kernel imports, the same as the default's XenonAudio, none new. Tool
  `xenon-audio-set-a8` **`439e23ffad1526465a450baf942ccfec`** (10.4u SDK; switches `swap` and
  `timer`).
- **`XAU8.MKE` `73b1ae02f6d6471d2c7637df7a055bfa`, 444,288 bytes:** `XRSN.MKE` with only
  XenonAudio replaced; plist `3a8f40f0162ac55cfe0bb637f33b6715` = `au7`'s with
  `XenonAudioKeepRunning` 1 and `XenonAudioIdleSignal` 4 (GainTop 20, SampleSwap 1,
  TestKnobs on, TimerWrap absent = 0). Repack tool and Leopard's `mkextunpack` on the G5: seven
  kexts identical with `XRSN.MKE`, XenonAudio `604268fa…` with plist `3a8f40f0…`. Files: G5
  `~/osx360-build/audio/au8/`. **Still to do before staging:** Tiger's `mkextunpack` and the
  no-load link check; the tool copied to `~/osx360-audio/` on the Xbox (a claim, no restart).
- Stick names (ours, to be added to `THREADS.md` section 6): `XAU8.MKE`, `AU8.ELF`
  (`RFSEN.ELF` with the archive name `XAU8.MKE`), entry `au8`, `kboot.conf.before-au8.bak`.

### The script

`tools/host/audio-au8.sh`, from `audio-au7.sh`: the boot's state is gain 20, swap 1, keep 1,
idle 4, timer 0; new steps `timer 0|1` and `ticks` (the old `timer`); `runs` prints each engine
run's "Timer:" line after the round; `back` returns to the boot's state. Dry run 13:04: 93 lines,
151 Xbox commands, no failure; it found one fault before this entry (the dry model still matched
the `au7` tool's name, so it modelled no switch), fixed.

### Criteria (written before the run)

State: `au8`, the owner's eject start, one processor, nothing loaded by hand, the boot kind named;
the television on HDMI at the normal setting. Per round of five: W = sentences whole (from "The
quick" to the run number), C = sentences with crackle, both in the owner's words.

- **K0** no panic; health PASS before and after.
- **K1** `ioreg`: GainTop 20, SampleSwap 1, KeepRunning 1, IdleSignal 4, TestKnobs Yes, no
  TimerWrap; this boot's lines "AU-3 candidate … -20 dB", "Byte-order candidate …", and "AU-1
  candidates: keep running 1, idle signal 4 LSB, time base T ticks/s" with **T between 45 and
  55 million**; no "out of range" line; the tool `439e23ff…`; `swap 0` refused at gain 20.
- **K2** `ticks`: at least +3,000 decrementer ticks per second while playing; **0 clip errors
  in every step**.
- **K3, AU-1 as plain keys:** `R8-base` (the boot's state) **W = 5 of 5**.
- **K4, the crackle against the default:** C(`R8-base`) ≤ C(`R8-old`) (`R8-old` = gain 255,
  swap 0, keep 0, idle 0, timer 0: the default's sound and behaviour). `au7`'s K3 asked for
  "clean" and failed on a crackle the default has too (4 of 5 in `R7-old`); this criterion,
  written before this run, compares with the default in the same sitting instead.
- **The profile passes** with K0 to K4. Then the branch (every key off by default) can be
  proposed for `main` with this record, and a profile with these four keys can be proposed as the
  default's sound.

### What the other rounds decide

| Round | State | Outcome | Next |
| --- | --- | --- | --- |
| `R8-T1` | the boot's + timer 1 | C = 0 of 5 while C(`R8-base`) ≥ 2 | wrap mode 1 removes the crackle: `au9` with `XenonAudioTimerWrap` 1 as a fifth key |
| `R8-T1` | | C ≥ 1 | mode 1 is not the fix; the "Timer:" lines beside each crackle decide: crackles with a lost wrap or a gap longer than one descriptor (10.7 ms) point at the timer's position; crackles without them point past the driver (rear connector next) |
| `R8-A` | keep 1, idle 0 | W = 5 | the running channel alone fixes AU-1 (S2): idle 0 in the next profile |
| `R8-A` | | W ≤ 4 | the idle signal is needed (S1): idle 4 stays |

**One part missing or one crackle.** W = 4 fails K3 (5 of 5 required) and means the plain keys
do not reproduce `au7`'s 5 of 5: back to the host lane (compare the boot's state with `au7`'s
run-time switches). For the crackle, one crackle more at the new sound than at the default's
fails K4; in `R8-T1` a single crackle means mode 1 is not the fix.

### Run sheet for the owner (about 15 minutes of listening)

Before the start: the television on, on HDMI, at the normal setting; the phone ready if you can
record. Every sound is announced 5 s before (15 s when you record), with its host-clock time.
Move the mouse or press Shift before each round.

| About | Step | What plays | What you say |
| --- | --- | --- | --- |
| 0:00 | by program: `check`, `guard`, `ticks` (about 3 min; health is the lead's) | one long sentence | nothing |
| 0:03 | `runs R8-base 5` | five sentences, 10 s apart, ending "run 1" to "run 5" | for each number: whole or cut, crackle or clean |
| 0:06 | `timer 1`; `runs R8-T1 5` | the same five | the same |
| 0:09 | `timer 0`; `set 1 0`; `runs R8-A 5` | "Warm up.", then five | the same |
| 0:12 | `set 0 0`; `to old`; `runs R8-old 5` | "Warm up.", then five, louder | the same |
| 0:15 | `back`; `health` | one short sentence | nothing; you may go |

If time runs short, the order of importance: `R8-base`, `R8-old` (these two decide `main`),
`R8-T1`, `R8-A`.

### Next step

Tiger's checks of `XAU8.MKE` and the tool's copy at a free desk; the lead stages `au8` and asks
the owner for a start; queue entry to be numbered by the lead.

## 2026-12-11 13:17: the run on `au8` (queue 54)

State: `au8` (`AU8.ELF` `1040d76c…` from `firmware`, `XAU8.MKE` `73b1ae02…`; Tiger's checks
in the lead's claim at 13:13: eight kexts, only XenonAudio differs, `kextload -n -t -z` valid,
the no-load link exit 0), the owner's eject start 13:15:46, cache boot (`vm_page_bootstrap`
64670), one processor, nothing loaded by hand; the lead's health PASS 13:17:06. Run on the
owner's "Yes you can add au8 before the five processor run." of 13:12. Claim 13:17 to 13:29
(`quiet`); the tool `xenon-audio-set-a8` copied to `~/osx360-audio/` (`439e23ff…`). Rounds on
the announced host-clock times, `LOAD_WAIT` 0 (the load named: 0.51, 0.62, 0.58, 0.58).

**By program.** K1: `ioreg` GainTop 20, SampleSwap 1, KeepRunning 1, IdleSignal 4, TestKnobs
Yes, no TimerWrap; the lines "AU-3 candidate … -20 dB", "Byte-order candidate …", "AU-1
candidates: keep running 1, idle signal 4 LSB, time base 0 ticks/s", and **"Time base 625813000
ticks/s out of range, not used"**; the tool as built; `swap 0` refused. **K1 fails on the time
base alone**: the shortest of eight `IODelay(1000)` lasted 625,813 time base ticks, 12.5 ms at
50 MHz (on `au1` one `IODelay(10000)` was 6.6 times too long): during `initHardware` something
holds the processor most of the time. Without it the "Timer:" lines read 0 ms and 0 us, and mode
1 stamps a wrap at the tick, as mode 0 does, without moving it back. K2 pass: idle 3,049 ticks in
10.51 s (290/s), playing 38,682 in 10.64 s (3,636/s), **+3,346/s**; **0 clip errors in every
step** (20 sentences, the warm-ups and `ticks`).

**The owner's words** (in the lead's thread, received about 13:30, verbatim):

    Round 1: 1. whole and with crackles  2. whole and with crackles  3. whole and with less
             crackles  4. whole and with crackles  5. whole and clean
    Round 2: 1. cut and crackles  2. cut and crackles  3. cut and with less crackles  4. cut and
             with crackles  5. cut and with crackles
    Round 3: 1. whole and clean  2. whole and clean  3. whole and clean  4. whole and clean
             5. whole and with crackles
    Round 4: 1. cut and with crackles  2. cut and clean  3. cut and with crackles  4. cut and with
             crackles  5. cut and with crackles

| Round | State (gain swap keep idle timer) | W | C | Longest gap per engine run (time base ticks) | Lost wraps |
| --- | --- | --- | --- | --- | --- |
| R8-base | 20 1 1 4 0 | **5 of 5** | 4 of 5 | 463,499; 458,140; 461,093; 444,404; 458,181 | 0 |
| R8-old (the default's) | 255 0 0 0 0 | 0 of 5 | 5 of 5 | 455,703; 454,852; 437,722; 444,306; 439,838 | 0 |
| R8-T1 (wrap mode 1) | 20 1 1 4 1 | 5 of 5 | **1 of 5** | 442,458; 444,255; 439,223; 442,272; 455,955 | 0 |
| R8-A (keep alone) | 20 1 1 0 0 | **0 of 5** | 4 of 5 | 460,244; 444,260; 438,529; 452,280; 439,516 | 0 |

13 to 15 wraps stamped per engine run, about 14,000 ticks. At the kernel's 50 MHz the longest gaps
are 8.8 to 9.3 ms, the same in every round, shorter than one descriptor (10.7 ms); no wrap was
lost in any of the 20 runs.

**Against the criteria:** K0 pass (health PASS before and at 13:29:47, no panic); K1 **fail**
(the time base; everything else as written); K2 pass; **K3 pass** (5 of 5 whole); **K4 pass**
(crackle 4 of 5 against the default's 5 of 5). So `au8` does not pass as written, on K1.

**What it decides.**

- **AU-1: the idle signal is needed.** Keep running alone: 0 of 5 whole; with the idle signal:
  10 of 10 (rounds 1 and 3; `au7`'s 5 of 5 too). S1 holds: something on the HDMI side mutes on
  exact digital silence and opens late. The fix is keep running 1 and idle signal 4 together.
- **The crackle: wrap mode 1 removes most of it.** 1 of 5 with mode 1 against 13 of 15 with mode
  0 in this boot (rounds 1, 2 and 4). Without a time base, both modes stamp at the same tick
  (lost 0, so every wrap was seen at descriptor 0), so the stamps are not the difference. What
  differs is the runway: mode 0 moves the last valid descriptor 4 ahead only when a tick sees a
  multiple of 4, mode 1 keeps 31 of 32 valid. Most likely mode 0 lets the channel stop briefly
  at the end of its 4-descriptor runway until the next tick (every 43 ms, for up to a tick's
  gap): a click each time. Not measured yet; the time between wraps would show it (stalls make a
  wrap come later than 341.33 ms).

### Next step

`au9` in the host lane: `au8` + `XenonAudioTimerWrap` 1 as a fifth key, and the time base taken
from the audio clock instead of `IODelay` (time base ticks between two stamped wraps, 16,384
frames at 48 kHz; no new import, no 64-bit division), with the time between wraps (shortest,
longest) in the "Timer:" line, which tests the stall explanation. Criteria to be written before:
K3 (5 of 5 whole), the crackle at most 1 of 5 per round and below the default's, the time base 45
to 55 million. A pass is the candidate for `main` (every key off) and, as a separate decision,
for the default's sound.

## 2026-12-11 13:34: `au9`, wrap mode 1 as a key and the time base from the audio clock (written before the run)

The lead's word of 13:32: go on with `au9` in the host lane as proposed; say how the time base
behaves if the first wraps are late; no desk time until `platform`'s run ends (up to 8 hours
from about 13:35); the sitting is base and the default's sound, about 8 minutes of listening.

### The candidate

- **Branch `audio/au9-wrap` `c788f2a`** on `audio/au8-timer` `a31f9e5`: at an engine
  stop in wrap mode 1, while the boot's measurement is 0, `learnTimeBase` takes the time base
  from the audio clock: one wrap is 16,384 frames at 48 kHz (341.333 ms), so ticks per second =
  mean period × 375 / 128, the mean period being (last stamped wrap − first) / (wraps − 1) in
  time base ticks at the ticks that saw them. The "Timer:" line adds the shortest, longest and
  mean wrap period. 32-bit division only.
- **If the first wraps are late** (the lead's question; the screen copy or whatever made
  `IODelay` 12.5 times too long during `initHardware`): a late first or last stamp moves the
  mean by its lateness divided by the number of periods; a run counts only with **9 to 200
  wraps** (8 periods or more: a 21 ms late stamp moves the result by less than 0.8 %; at most 68 s,
  so the 32-bit difference cannot overflow at 50 MHz), only if **no period differs from another by
  more than 1/16 of the mean** (about 21 ms: a starved tick or a missed wrap shows there), and only
  with a result of **45 to 55 million** (the kernel's 50 MHz ± 10 %). **Out of range or rejected:**
  one log line says why ("run N not used, wrap periods A to B ticks" or "run N gave T ticks/s, out
  of range, not used"), the time base stays 0, so wraps are stamped at the tick (as on `au8`,
  where mode 1 already gave 1 crackle in 5), and the next engine run tries again, **8 runs at most
  per boot**. The first sound after the boot usually is the health check's or `ticks`'s long
  sentence (about 70 wraps in one run); the boot's own load (1.2 to 1.5 on `au7` and `au8`)
  has passed by then.
- **G5, from clean** (`~/osx360-build/audio/au9/`): XenonAudio
  **`1aec5507052674d75e8ebf451f6330a3`**, 102,496 bytes, the base's one warning; 562 imports,
  the same as the default's, none new; no `divdu` instruction and no division helper imported.
- **`XAU9.MKE` `91e66ead7b9f8a6dca7807f053b89ab6`, 445,056 bytes:** `XRSN.MKE` with only
  XenonAudio replaced; plist `91ed098f0a5a6e66ec5ffe7a60bcf905` = `au8`'s plus
  `XenonAudioTimerWrap` 1. Repack tool and Leopard's `mkextunpack`: seven kexts identical with
  `XRSN.MKE`, XenonAudio `1aec5507…` with plist `91ed098f…`. The tool stays
  `xenon-audio-set-a8` (on the Xbox since 13:17). **Still to do before staging:** Tiger's
  `mkextunpack` and the no-load link check.
- Stick names (ours, to be added to `THREADS.md`): `XAU9.MKE`, `AU9.ELF` (`RFSEN.ELF` with
  the archive name `XAU9.MKE`), entry `au9`, `kboot.conf.before-au9.bak`.
- Script `tools/host/audio-au9.sh` (from `audio-au8.sh`; the boot's state 20 1 1 4 1; new step
  `tb`). Dry run 13:34: 67 lines, 97 Xbox commands, no failure.

### Criteria (written before the run)

State: `au9`, the owner's eject start, one processor, nothing loaded by hand, the boot kind
named; the television on HDMI at the normal setting.

- **K0** no panic; health PASS before and after.
- **K1** `ioreg`: GainTop 20, SampleSwap 1, KeepRunning 1, IdleSignal 4, TimerWrap 1, TestKnobs
  Yes; the boot lines "AU-3 candidate … -20 dB", "Byte-order candidate …", "Timer study: wrap
  mode 1"; the tool `439e23ff…`; `swap 0` refused at gain 20; and after `ticks`, **"Time base
  from the audio clock: T ticks/s" with T from 45 to 55 million** (the boot's `IODelay` line may
  still say out of range: that one is expected now).
- **K2** `ticks`: at least +3,000 per second while playing; **0 clip errors in every step**.
- **K3** `R9-base` (the boot's state): **W = 5 of 5** whole.
- **K4** the crackle: **C(`R9-base`) ≤ 1 of 5 and C(`R9-base`) < C(`R9-old`)**
  (`R9-old` = gain 255, swap 0, keep 0, idle 0, timer 0: the default's sound and behaviour).
- **The profile passes** with K0 to K4. Then `audio/au9-wrap` (every key off by default) is the
  candidate for `main`, and the five keys as the default's sound are a separate decision for the
  owner.
- **Measured, not a criterion (the stall explanation):** the mean wrap period in mode 1
  (`R9-base`) against mode 0 (`R9-old`), in time base ticks. Stalls in mode 0 make its mean
  longer: more than 0.3 % longer supports it; within 0.1 % refutes it.

**One part missing or one crackle.** W = 4 fails K3. One crackle in `R9-base` passes K4 only if
`R9-old` has at least two. Two or more crackles in `R9-base`: mode 1 with the time base is not
enough; the wrap periods beside each crackle and the rear connector are next.

### Run sheet for the owner (about 8 minutes of listening)

| About | Step | What plays | What you say |
| --- | --- | --- | --- |
| 0:00 | by program: `check`, `guard`, `ticks`, `tb` (about 2 min; health is the lead's) | one long sentence | nothing |
| 0:03 | `runs R9-base 5` | five sentences, 10 s apart, "run 1" to "run 5" | for each: whole or cut, crackle or clean |
| 0:06 | `set 0 0`; `timer 0`; `to old`; `runs R9-old 5` | "Warm up.", then five, louder | the same |
| 0:09 | `back`; `health` | one short sentence | nothing; you may go |

### Next step

Tiger's checks of `XAU9.MKE` at the next free desk (after `platform`'s run); the lead orders
`AU9.ELF` and puts the sitting to the owner.

## 2026-12-11 13:59: the run on `au9` (queue 55)

State: `au9` (`AU9.ELF` `8b1e9557…` from `firmware`, `XAU9.MKE` `91e66ead…`; Tiger's checks in
the lead's claim at 13:52: eight kexts, only XenonAudio differs, `kextload -n -t -z` valid, the
no-load link exit 0), staged 13:54, the owner's eject start 13:56:48 on the owner's words of
13:53 ("Yes run au9 and Perhaps Platform can prepare the next multicore test."), cache boot
(`vm_page_bootstrap` 64670), one processor, nothing loaded by hand; the lead's health PASS
13:58:20. Claim 13:59:12 (`quiet`) to 14:05:45; the tool `xenon-audio-set-a8` copied
(`439e23ff…`). Rounds on the announced host-clock times 14:01:00 and 14:03:40, `LOAD_WAIT` 0
(load 0.80 and 0.84, named).

**By program.** K1: `ioreg` GainTop 20, SampleSwap 1, KeepRunning 1, IdleSignal 4, TimerWrap 1,
TestKnobs Yes; the boot lines "AU-3 candidate … -20 dB", "Byte-order candidate …", "Timer
study: wrap mode 1, time base 50513000 ticks/s"; the tool as built; `swap 0` refused at gain 20.
**But no "Time base from the audio clock" line**: my plan missed that with `XenonAudioTimerWrap`
on at boot, `initHardware` calls `measureTimeBase` a second time (`au8` booted with it off, so
measured once). The first gave "681327000 ticks/s out of range" (logged, not used), the second,
a moment later, **50,513,000** (in range, used). So `learnTimeBase`, which runs only while the
time base is 0, never ran. **K1 as written fails on that line**; in substance the boot's own
range check did its job, the time base was in range for the whole run, and mode 1 moved its
stamps back with it, for the first time. The audio clock fallback is untested on hardware.

The audio clock from the logged wrap periods (mean × 375 / 128) gives the time base the driver
would have learned: **49.85 million** (mode 1 rounds) and **49.88 million** (mode 0 rounds), 49.77
and 49.86 million in the lead's health check and `ticks`; the boot's 50.51 million is 1.3 % high
(a stamp moved back 43 ms at most is then 0.6 ms early).

K2 (`ticks`): idle 3,024 in 10.27 s (294/s), playing 38,115 in 10.46 s (3,644/s), **+3,349/s**;
**0 clip errors in every step**.

| Round | State (gain swap keep idle timer) | Longest tick gap per run (time base ticks) | Wrap period: shortest to longest, mean | Lost |
| --- | --- | --- | --- | --- |
| R9-base | 20 1 1 4 1 | 445,509; 444,960; 444,345; 462,430; 464,823 | 16.59 M to 17.45 M; means 17,023,528; 17,039,015; 17,023,019; 17,000,392; 16,993,524 (17,015,896) | 0 |
| R9-old (the default's) | 255 0 0 0 0 | 461,344; 439,691; 454,398; 441,669; 448,902 | 16.61 M to 17.44 M; means 17,023,930; 17,024,608; 17,023,744; 17,021,203; 17,032,971 (17,025,291) | 0 |

**The stall explanation (measured, not a criterion): refuted by the written threshold.** Mode 0's
mean wrap period is 0.055 % longer than mode 1's (written: more than 0.3 % supports it, within
0.1 % refutes it). The channel does not stop at the end of mode 0's runway; whatever mode 1
changes in the crackle, it is not lost playing time. (The spread of single periods, ±2.5 %, is
the same in both modes: the tick that sees the wrap, not the clock.)

**The owner's words** (in the lead's thread, 14:06, verbatim):

    Round 1: 1. whole and clean  2. whole and clean  3. whole and clean  4. whole and clean
             5. whole and clean
    Round 2: 1. cut and crackles  2. cut and more crackles  3. cut and less crackles  4. cut and
             crackles  5. cut and crackles

| Round | W | C |
| --- | --- | --- |
| R9-base (the five keys as booted) | **5 of 5** | **0 of 5** |
| R9-old (the default's sound) | 0 of 5 | 5 of 5 |

**Against the criteria:** K0 pass (health PASS 13:58:20 and 14:05:35, no panic); **K1 fails as
written** on one line only: no "Time base from the audio clock" (not needed: the boot's second
measurement was in range; the fallback is untested); K2 pass (+3,349/s, 0 clip errors); **K3 pass
(5 of 5 whole)**; **K4 pass (crackle 0 of 5 against the default's 5 of 5)**. The stall
explanation is refuted (0.055 %). So `au9` does not pass as written, on K1's audio clock line.

**What it decides.** With mode 1 and an in-range time base (stamps moved back to frame 0), the
crackle went from 4 of 5 (`au8`, mode 0) and 1 of 5 (`au8`, mode 1 without a time base) to 0 of
5; the default's sound in the same boot crackled 5 of 5. Lost playing time is not the cause
(above). What is left as the likely cause: the time stamps. Without a time base (`au8`'s rounds
1, 2, 4 and the default) each wrap is stamped when a tick sees it, up to about 9 ms late and
varying, so Core Audio's idea of the playing position jumps and its writes land too close to
or behind the hardware: clicks. With the stamp moved back it is steady. Not proven by these
numbers alone; consistent with all four rounds of `au8` and both of `au9`.

**The merge branch (prepared, not a merge; the lead's question (2)).** `audio/main-au9` `fbb797d`
= `main` `9cdabb8` + `audio/au9-wrap` `650ddcb` (a merge, no conflicts): 11 files, XenonAudio's
five source files, `tools/audio`, four run scripts in `tools/host`, this log. XenonAudio,
`common` and `include` are byte-identical to the tested `c788f2a`; a clean G5 build of the tree
(`~/osx360-build/audio/main-au9/`) gives XenonAudio **`1aec5507052674d75e8ebf451f6330a3`**, the
binary that ran (one warning, as before). The source plist holds none of the six keys, so every
candidate is off (gain table as before, no swap, no keep, no idle, wrap mode 0, no test
switches); the default's archive on the stick is not touched by a merge. Names search (decision
32's pattern) on `fbb797d`: 0 hits. Whether K1's missing line stops the merge is the lead's
and the owner's call, not mine.

**The default's sound (question (3), the owner's decision).** It takes a new default archive:
`XRSN.MKE` with only XenonAudio replaced by `1aec5507…` and a plist with GainTop 20,
SampleSwap 1, KeepRunning 1, IdleSignal 4, TimerWrap 1 and **without** TestKnobs (no runtime
switches and no "Timer:" lines in daily use). That plist never booted, so one short sitting
first: a new entry by the boot protocol, one eject start, health and one round of five, then the
owner decides the default. **One run does not show:** other sample rates (44.1 kHz from music
and CDs: the wrap and time base arithmetic assume 48 kHz; whether the driver offers more than 48
kHz is to be checked), long playback (music for an hour: crackle over time; the mean period is
taken only for runs of 200 wraps or fewer), digital silence inside a playing stream (the sink
might mute again), the rear AV connector (no HDMI sink; the idle signal is a 24 kHz tone at
-78 dBFS there), other volume settings and system alert sounds, more than one processor, and
the audio clock fallback itself (a boot whose measurements both fail). Five sentences per round
and one listener: 0 of 5 against 5 of 5 is clear; a rate of one in twenty would not show.

### Next step

The lead's and the owner's decisions: K1's line, the merge of `audio/main-au9`, and whether to
try the five keys as the default's sound (one sitting with the plist without TestKnobs). Host
lane meanwhile: check the sample rates the driver offers; a long-playback script (an hour of
sentences with silences between, crackle counted by ear only at the start and end).

## 2026-12-11 14:13: `au10`, the audio clock as the only source of the time base (written before the run)

The lead's word of about 14:10: no merge of `audio/main-au9`, because the path a boot falls back
on did not run; build `au10`, either (a) a key that skips the delay measurement on the test
profile or (b) the audio clock as the only source, with the delay figures logged.

### The choice: (b)

- **Deterministic.** The delay measurement depends on the load during `initHardware`: out of
  range on the `au8` boot (625 M), out then in on the `au9` boot (681 M, then 50.5 M). With (a)
  the test profile would test the audio clock, but a default boot would still get one of two
  behaviours by chance. With (b) every boot does the same thing, and the test profile tests what
  a default would do.
- **The right quantity.** A stamp moved back needs time base ticks per audio frame, the ratio
  of the two clocks. The audio clock measures exactly that (`au9`: 49.85 M); the delay gives a
  nominal frequency that was 1.3 % off even when in range.
- **The cost:** until the first run that counts (one sound of about 3.1 s or more, 9 wraps), the
  time base is 0, so wraps are stamped at the tick: `au8`'s mode 1, crackle 1 of 5 there. On the
  test profile the lead's health check after the start plays that first sound (on `au9`: 11
  wraps in 3.8 s), before any listening round.

### The candidate

- **Branch `audio/au10-clock` `3dc5603`** on `audio/au9-wrap` `650ddcb`:
  - `measureTimeBase` only logs ("Time base by delay, try N: X ticks/s (logged only)", two tries
    at boot as on `au9`) and keeps the two figures;
  - `learnTimeBase` (at an engine stop in wrap mode 1 while no time base is known) is the only
    place that sets it. **A run counts** with 9 to 200 wraps; **no wrap missed** (no period 1.5
    times the shortest, none lost); **the longest gap between two ticks at most 1 % of the span**
    from the first stamped wrap to the last (each stamp is late by at most that gap, so the
    result is off by 1 % or less: on `au9` the gap was 0.33 % of the shortest span, so there is
    room for a tick three times as late); and a result of **45 to 55 million**;
  - **refused:** the time base stays 0 (stamps at the tick, `au8`'s mode 1), the reason is
    logged for the first 8 refusals of a boot, and every later run of 9 wraps or more tries
    again; once set it holds for the boot;
  - the success line names the boot's delay figures beside it: "Time base from the audio clock:
    T ticks/s (run N, W wraps, mean period P ticks, longest tick gap G); the boot's delay figures
    D1 and D2 ticks/s";
  - the interrupt study's storm guard (key `XenonAudioInterrupt`, off in every profile) keeps its
    own window and no longer writes the time base.
- **G5, from clean** (`~/osx360-build/audio/au10/`): XenonAudio
  **`5b64665b7596173372687b18ecfda1b6`**, 102,984 bytes, the one known warning; 562 imports,
  none new; no `divdu`.
- **`XAU10.MKE` `b2068277928cf125c12af55068f0cf02`, 445,248 bytes:** `XRSN.MKE` with only
  XenonAudio replaced, plist `91ed098f…` (`au9`'s: GainTop 20, SampleSwap 1, KeepRunning 1,
  IdleSignal 4, TimerWrap 1, TestKnobs). Repack tool and Leopard's `mkextunpack`: seven kexts
  identical with `XRSN.MKE`. `XAU10.MKE` and `AU10.ELF` are 8.3 names. The tool stays
  `xenon-audio-set-a8`. **Still to do before staging:** Tiger's `mkextunpack` and the no-load link
  check.
- Script `tools/host/audio-au10.sh` (from `audio-au9.sh`; `tb` lists all "Time base" lines). Dry
  run 14:13: 67 lines, 97 Xbox commands, no failure.

### Criteria (written before the run)

State: `au10`, the owner's eject start, one processor, nothing loaded by hand, the boot kind
named; the television on HDMI at the normal setting.

- **K0** no panic; health PASS before and after.
- **K1** `ioreg` as on `au9` (the five keys and TestKnobs); the boot lines "AU-3 candidate …",
  "Byte-order candidate …", "Timer study: wrap mode 1, time base from the audio clock", and one or
  two "Time base by delay" lines (any value: logged only); the tool `439e23ff…`; `swap 0` refused;
  and **by the end of `ticks`: "Time base from the audio clock: T ticks/s" with T from 45 to 55
  million, with the delay figures in the same line**.
- **K2** `ticks`: at least +3,000 per second while playing; **0 clip errors in every step**.
- **K3** `R10-base` (the boot's state): **W = 5 of 5** whole.
- **K4** **C(`R10-base`) ≤ 1 of 5**, below the default's sound: 14 of 15 crackled in three
  sittings (`au7` 4, `au8` 5, `au9` 5), never fewer than 4. No default's round is needed
  for K4; the run sheet has it as an option.
- **The profile passes** with K0 to K4. Then `audio/main-au10` in `main-au9`'s form (every key
  off), and the five keys as the default's sound as a separate decision for the owner.
- **Measured, not a criterion:** the time base from each `R10-base` run's mean wrap period
  against the learned one (agreement within 0.5 % shows the measurement repeats).
- **Not tested by this run:** the refused path (it needs a starved tick or a missed wrap). It
  leaves the time base 0, the behaviour `au8`'s mode 1 ran; the new code there is the log line.

### Run sheet for the owner (about 4 minutes)

| About | Step | What plays | What you say |
| --- | --- | --- | --- |
| 0:00 | by program: `check`, `guard`, `ticks`, `tb` (about 2 min; health is the lead's) | one long sentence | nothing |
| 0:03 | `runs R10-base 5` | five sentences, 18 s apart, "run 1" to "run 5" | for each: whole or cut, crackle or clean |
| 0:05 | (option) `set 0 0`, `timer 0`, `to old`, `runs R10-old 5` | "Warm up.", then five, louder | the same |
| 0:05 or 0:08 | `back`; `health` | one short sentence | nothing; you may go |

### Next step

Tiger's checks of `XAU10.MKE`; `AU10.ELF` (`RFSEN.ELF` with the archive name `XAU10.MKE`); the
sitting this evening if the owner agrees.

Update 2026-12-12 14:39: the sitting is queue 59, boot 8 of
`session-baseline/2026-12-12-afternoon/RUN-SHEET.md` (part C), moved to the early evening (the
owner away from 13:38). Tiger's checks of `XAU10.MKE` (`b2068277…`) were set for about 15:05 on
the running `hw26` boot; `platform`'s run hung at 14:36 and the Xbox stays untouched until the
owner is back, so they move to tonight's first `rfsen` boot, when the lead says the desk is free.
Nothing on the Xbox before then, not even a look.

Update 2026-12-12 21:18: Tiger's checks of `XAU10.MKE` PASS, on the lead's word of 21:17, on the
`rfsen` boot of 21:07:29 (the owner's eject start, cache boot, one processor, nothing loaded by
hand; `platform` released 21:16:45). Claim 21:17 to the release 21:18:07, checks 21:17:50 to
21:18:01. `XAU10.MKE` `b2068277928cf125c12af55068f0cf02`, the stick's `XRSN.MKE`
`92025222f2581801b7bb043fd36d4149` (only read). `mkextunpack`: exit 0 for both, 8 and 8 kexts, 16
files each; only XenonAudio's two files differ (executable `5b64665b7596173372687b18ecfda1b6`,
`Info.plist` `91ed098f0a5a6e66ec5ffe7a60bcf905`). `kextload -n -t -z`: valid, exit 0. The no-load
link check against the addresses of 33 loaded kexts: exit 0. Nothing loaded, no sound, no
restart; `~/osx360-audio/au10/` on the Xbox holds `XAU10.MKE` and the unpacked folders.

## 2026-12-12 21:57: the run on `au10` (queue 59)

State: `au10` (`AU10.ELF` `2e653804…`, `XAU10.MKE` `b2068277…`, staged by the lead, kboot.conf
`c7dbd926…` default `au10`), shut down 21:45:40, the owner's eject start 21:48:43 (the owner's go
of 21:44 for the sound and Leopard sequence, quoted by the lead), cache boot (`BootXCacheHits
0x000000c2`), one processor, nothing loaded by hand, no `panic.log`; the television on HDMI. The
lead's word 21:49 ("claim and run your sitting now"). Claim 21:49 (`quiet`) to the release
21:54:28; the program part from 21:49:56; the round announced to the lead 21:49 for 21:52:30 host
clock; announced on the desk, then 5 s.

| Step | Result |
| --- | --- |
| `check` | the five keys and TestKnobs as booted; the boot lines "AU-3 candidate …", "Byte-order candidate …", "AU-1 candidates: … time base from the audio clock", "Timer study: wrap mode 1, time base from the audio clock"; the tool `439e23ff…`; load 1.55, screen saver 0 |
| `guard` | `swap 0` refused (0xe00002c2) and the driver's line "sample swap 0 refused at gain top 20" |
| `ticks` 21:50:10 to 21:50:51 | idle 2,915 decrementer ticks in 10.50 s, playing 38,641 in 10.62 s: **+3,361 per second**; clip errors 0; "Timer: 80734 ticks in 26862 ms, longest gap 483056 time base ticks (9858 us), wraps stamped 78, lost 0, wrap mode 1" |
| `tb` 21:50:52 | "Time base by delay, try 1: 286387000 ticks/s (logged only)", "try 2: 387452000 ticks/s (logged only)", **"Time base from the audio clock: 49874250 ticks/s (run 1, 78 wraps, mean period 17023836 ticks, longest tick gap 483056); the boot's delay figures 286387000 and 387452000 ticks/s"** |
| `runs R10-base 5` 21:52:32 to 21:54:04 | five sentences of 6.3 to 6.4 s, clip errors 0 in each; five Timer lines, 13 or 14 wraps each, lost 0 |
| `back`, `tb` | the state 20 1 1 4 1 as booted; the same three lines |
| `health` 21:54:19 | **HEALTH PASS** |

The owner's answer (desk note 21:56, from the lead, word for word): "Round 1: 1. whole and clean
2. whole and clean 3. whole and clean 4. whole and clean 5. whole and clean"

### Verdict

- **K0 PASS after, "before" not run:** no panic; HEALTH PASS at 21:54:19. No health check ran
  between the start and the round (the run sheet left it to the lead; the desk's state line at
  21:49 shows SSH, the seven default drivers, one processor, no `panic.log`). Of K0 as written,
  the half "before" is missing from the record.
- **K1 PASS:** every item; the time base from the audio clock **49,874,250 ticks/s**, learned at
  the end of `ticks` from its first run (78 wraps, none lost, longest tick gap 483,056 = 0.037 % of
  the span), with both delay figures in the line. Both delay figures were far out (286 M and
  387 M against 49.9 M): on `au9`'s design both tries would have been refused and this boot would
  have fallen back to the audio clock; on `au10` the delay is only logged, so nothing hung on it.
- **K2 PASS:** +3,361 per second; 0 clip errors in every step.
- **K3 PASS:** 5 of 5 whole.
- **K4 PASS:** crackle 0 of 5 (the default's sound: 14 of 15 in three sittings).
- **Measured:** each run's mean wrap period gives 49,873,664 to 49,906,813 ticks/s, within
  0.065 % of the learned value (four of five within 0.004 %).
- **Not tested by this run:** the refused path (it needs a starved tick or a missed wrap); a boot
  where the first sound is shorter than 9 wraps (3.1 s) until a longer one plays.

**The profile passes, with the gap in K0 named.** With `au9` (R9-base: 5 of 5 whole, 0 of 5
crackle, the time base from the delay's second try) the five keys have given 10 of 10 whole and
0 of 10 crackle in two sittings, against the default's sound 0 of 5 whole (`au9`) and 14 of 15
crackled.

### Next step (superseded at 00:35 below)

The lead's and the owner's decisions: the merge of `audio/main-au10` (prepared: `main-au9`'s form,
every key off) and, separately, the five keys as the default's sound. Host lane: the sample rates
the driver offers; a long-playback script.

## 2026-12-13 00:35: `au11`, the default's sound as a candidate (written before the run)

The lead's task of 00:3x on 2026-12-13 (host and G5 only; the Xbox runs `platform`'s test until
the morning): prepare the default's sound as a proposal the owner can say yes or no to. Nothing
reached the Xbox.

### The archive

- **`XAU11.MKE` `3b60369a6dea69c9efc782951fbc5325`, 445,216 bytes** = the default's `XRSN.MKE`
  (`92025222…`) with only XenonAudio replaced (`tools/host/repack_kext.py`, which reports the
  seven others byte-identical):
  - executable **`5b64665b7596173372687b18ecfda1b6`**, the binary tested on `au10` (clean G5 build
    of `audio/au10-clock` `3dc5603` and of `audio/main-au10` `2054f34`);
  - `Info.plist` **`1d3b846c802c43a66adc1fbfed57b6e8`** (1,633 bytes) = `au10`'s tested plist
    `91ed098f…` with the two lines of `XenonAudioTestKnobs` removed, nothing else.
- **G5, Leopard's `mkextunpack -d`** (`~/osx360-build/audio/au11/u-xau11` against
  `~/osx360-build/audio/au7/u-xrsn`): exit 0; 8 and 8 kexts, 16 and 16 files; 14 files
  byte-identical (the seven other kexts' executables and plists); only XenonAudio's two differ.
- **Personality keys (decision 34, `tools/gpu/plist-keys.py` from `gpu/xenos-driver`, with
  `--versions`):** against the tested plist `91ed098f…`: **1 difference, `XenonAudioTestKnobs`
  missing**. Against the default's XenonAudio plist `dad0817c…`: **5 differences, the five keys
  extra** (GainTop 20, IdleSignal 4, KeepRunning 1, SampleSwap 1, TimerWrap 1); the bundle's keys
  and versions equal.
- **Names:** `XAU11.MKE` and `AU11.ELF`, both 8.3, entry `au11` (the lead reserves them).
  `AU11.ELF` would be `AU10.ELF` (`2e653804…`, which started `au10` on 2026-12-12) with one name
  byte changed (`XAU10.MKE` to `XAU11.MKE`), as `L2B.ELF` was made from `L2A.ELF` (decision 34).

### What the plist without TestKnobs has not run

The audible path is the one `au10` ran; what differs is what TestKnobs switched, read from the
source of `3dc5603`:

- **`setProperties` refuses every run-time switch** (it passes to IOService's). No tool can
  change gain, byte order, keep running, idle signal or wrap mode on such a boot, and no "Test
  switches" line is written. Not run.
- **No "Timer:" line at an engine stop** (`logTimerDiag` only with TestKnobs). The learning of
  the time base does not depend on it: `learnTimeBase` runs at every stop, the tick and wrap
  counters run in every timer tick, and its own lines are always written. Not run without
  TestKnobs.
- `measureTimeBase` still runs at boot (KeepRunning and IdleSignal are not 0, and TimerWrap is 1),
  so the boot lines are those of `au10`. The binary is the same, so the kernel link is the same.
- **The first run that teaches the time base has never been the round.** On `au9` and `au10`
  a long sound (the health check, the ticks step) taught it before the round. A default boot
  plays whatever comes first: a sound shorter than 3.1 s (9 wraps) teaches nothing, and until a
  longer one ends the wraps are stamped at the tick (`au8`'s mode 1: crackle 1 of 5 there).
  The run sheet below makes the round's run 1 that first run.
- Not shown by any run so far: 44.1 kHz sources, long playback, silence inside one stream, the
  rear AV connector, other volumes and alert sounds, more than one processor, the refused path
  of the time base.

### Criteria (written before the run)

State: `au11`, the owner's eject start, one processor, nothing loaded by hand, the boot kind
named (desk state line); the television on HDMI at the normal setting.

- **T0 (before staging, on any Tiger boot, about 5 min):** Tiger's `mkextunpack` of `XAU11.MKE`
  against the stick's `XRSN.MKE`: 8 and 8 kexts, only XenonAudio's executable `5b64665b…` and
  plist `1d3b846c…` differ; `kextload -n -t -z` valid; the no-load link check exit 0.
- **K0** no panic; health PASS before the round (the lead's, after the start; its sound "Health
  check done." is shorter than 3.1 s) and after.
- **K1** `ioreg`: the five keys with those values and **no `XenonAudioTestKnobs`**; the boot lines
  "AU-3 candidate …", "Byte-order candidate …", "AU-1 candidates: keep running 1, idle signal 4
  LSB, time base from the audio clock", "Timer study: wrap mode 1, time base from the audio
  clock", one or two "Time base by delay" lines; `swap 0` refused (by IOService; no driver line);
  **no "Time base from the audio clock" line before the round, and exactly one after it**, T
  from 45 to 55 million, with the delay figures in the line.
- **K2** 0 clip errors in every step; `ticks` (after the round) at least +3,000 per second while
  playing.
- **K3** `R11-base`: **5 of 5 whole**.
- **K4** **crackle at most 1 of 5** (the default's sound: 14 of 15 in three sittings). Run 1
  plays before the time base is known.
- **Measured, not a criterion:** T against `au10`'s 49,874,250 (within 0.5 % expected); which run
  taught it (run 1 expected: about 18 wraps in 6.3 s).
- **The profile passes** with T0 and K0 to K4. Then the owner decides whether `au11` becomes the
  default (the stick's default and `THREADS.md`, the lead's; the `rfsen` entry stays as the way
  back).

### Run sheet for the owner (about 4 minutes)

| About | Step | What plays | What you say |
| --- | --- | --- | --- |
| 0:00 | the lead's health check | "Health check done." | nothing |
| 0:01 | by program: `check`, `guard`, `tb` (no sound) | nothing | nothing |
| 0:02 | `runs R11-base 5` at a host-clock time sent 45 s ahead | five sentences, 18 s apart, "run 1" to "run 5" | for each: whole or cut, crackle or clean |
| 0:04 | `tb`, `ticks`, `health` | one sentence three times, "Health check done." | nothing; you may go |

- Scripts: `tools/host/audio-au11.sh` (from `audio-au10.sh`: the header, the log
  `audio-au11.log` and the dry model's keys; `to`, `set`, `timer` and `back` do not apply
  without TestKnobs). The sitting's order is a scratch `sched11.sh` (check, guard, tb; the round;
  tb, ticks, health). Dry run 00:34 behind a fake `ssh`: 45 lines, every step, no failure,
  nothing reached the Xbox (the only calls were `ssh -G`, a configuration query). The dry model
  is not order-aware: it shows the audio-clock line before the round too.

### Next step (superseded at 06:48 below)

The lead: reserve `XAU11.MKE`, `AU11.ELF`, entry `au11`; queue 70 (proposed). Then T0 on the next
free Tiger boot, the stick by the lead, and the sitting with the owner. The merge of
`audio/main-au10` waits for the lead's check in the morning and does not depend on `au11`.

### 2026-12-13 06:48: T0 PASS

On the lead's word of 06:47 ("Your word NOW for T0 only"), on the `hw26` boot of 06:42:40 (the
owner's eject after the night's hang; one processor, cache boot, no `panic.log`; the owner asleep:
no stick change, no restart, no sound). Claim 06:47:35 to the release 06:47:49, checks 06:47:35 to
06:47:44, in `~/osx360-audio/au11/`:

- `XAU11.MKE` `3b60369a6dea69c9efc782951fbc5325`; the stick's `XRSN.MKE`
  `92025222f2581801b7bb043fd36d4149` (only read).
- Tiger's `mkextunpack`: exit 0 for both; 8 and 8 kexts, 16 and 16 files, **14 identical**; only
  XenonAudio's executable `5b64665b…` and plist `1d3b846c…` differ (the default's: `1b5beed2…`,
  `dad0817c…`).
- The plist as unpacked by Tiger: GainTop 20, IdleSignal 4, KeepRunning 1, SampleSwap 1,
  TimerWrap 1, **no TestKnobs**; the default's XenonAudio plist has none of the keys.
- `kextload -n -t -z`: "appears to be valid", **exit 0**. The no-load link check against the
  addresses of 33 loaded kexts: **exit 0**, `fish.goldfish64.osx360.XenonAudio.sym` 47,352 bytes.
- Nothing loaded (XenonAudio loaded once, as booted), no sound, nothing in `/System`, nothing
  written to the stick.

**A correction to `au10`'s T0 (2026-12-12 21:18 above):** the two "exit 0" figures there were the
exit of `tail` in a pipe, not of `kextload`. The results stand on kextload's own output: "appears
to be valid", and the symbol file of XenonAudio (47,352 bytes), which the no-load link writes only
when the link succeeds. The `au11` script takes `kextload`'s exit status itself.

### Next step (superseded at 07:11 below)

The start of `au11` (queue 70) with the owner's ears, when the lead stages `AU11.ELF` and
`XAU11.MKE` and gives the word: the lead's health, then `sched11.sh` (check, guard, tb; the round
`R11-base 5` at a host-clock time sent 45 s ahead; tb, ticks, health), release, the verdict by K0
to K4. The merge of `audio/main-au10` is the lead's check, apart from `au11`.

## 2026-12-13 07:11: the run on `au11` (queue 70)

State: `au11` (`AU11.ELF`, `XAU11.MKE` `3b60369a…`, staged by the lead, kboot.conf `d8b4d183…`
default `au11`), the owner's eject start 07:05:13 on the owner's words of 07:00:55 ("I am
completely fine with your proposal. We can start now", quoted by the lead), cache boot, one
processor, nothing loaded by hand. The lead's health PASS 07:06:23 (its "Health check done." the
boot's first sound). The lead's go 07:06. Claim 07:06 (`quiet`) to the release 07:10:37; the round
announced to the lead for 07:08:00 host clock; announced on the desk, then 5 s.

| Step | Result |
| --- | --- |
| `check` 07:06:57 | the five keys (GainTop 20, IdleSignal 4, KeepRunning 1, SampleSwap 1, TimerWrap 1), **no TestKnobs**; the boot lines "AU-3 candidate …", "Byte-order candidate …", "AU-1 candidates: … time base from the audio clock", "Timer study: wrap mode 1, time base from the audio clock"; the tool `439e23ff…`; load 1.37 |
| `guard` 07:07:09 | `swap 0` refused, **0xe00002c7** (IOService's: unsupported). The "driver:" line the script printed is from 2026-12-12 21:54:06 (`au10`'s `back`); this boot has no "Test switches" line (counted after the run) |
| `tb` before the round 07:07:13 | "Time base by delay, try 1: 89706000 …", "try 2: 216203000 … (logged only)", **"Time base from the audio clock: 49800750 ticks/s (run 1, 10 wraps, mean period 16998742 ticks, longest tick gap 442774); the boot's delay figures 89706000 and 216203000 ticks/s"**, written at 07:06:23, during the lead's health check |
| `runs R11-base 5` 07:08:02 to 07:09:35 | load 0.87 at the start (counted with the load named); sentences of 7.3, 6.6, 6.3, 6.2, 6.3 s; clip errors 0 in each |
| `tb` after the round | the same three lines; one audio-clock line in the boot |
| `ticks` 07:09:37 to 07:10:16 | idle 3,047 in 10.29 s, playing 37,879 in 10.47 s: **+3,322 per second**; clip errors 0 |
| `health` 07:10:24 | **HEALTH PASS** |

After the run (one look in the claim): from this boot's first line, 0 "Test switches" lines, 1
"Time base from the audio clock" line (07:06:23), 0 "Timer:" lines.

### Verdict (K3 and K4 wait for the owner's words)

- **K0 PASS:** no panic; HEALTH PASS before (the lead's, 07:06:23) and after (07:10:24).
- **K1 FAIL as written, on one item:** "no audio-clock line before the round". The lead's health
  sound taught the time base: run 1 with 10 wraps. My assumption that "Health check done." is
  shorter than 9 wraps was wrong: the engine runs on after the sound ends until the audio family
  stops it, so a short sound makes a longer run. Every other item of K1 passes: the five keys and
  no TestKnobs, `au10`'s boot lines, both delay figures logged only (89.7 M and 216.2 M), exactly
  one audio-clock line in the boot, **49,800,750 ticks/s** (in range; 0.147 % below `au10`'s
  49,874,250), `swap 0` refused by IOService.
- **K2 PASS:** 0 clip errors in every step; +3,322 per second.
- **K3, K4:** the owner's answer, asked by the lead.
- **What this run shows** about a default boot: the boot's first sound, a short alert, taught the
  time base. **Not shown:** a listening round before the time base is known (`au8`'s mode 1:
  crackle 1 of 5), and a first sound whose run stays below 9 wraps.
- **The script:** the `guard` step's "driver:" line reads the last "Test switches" line of the
  whole `system.log`, not of this boot; without TestKnobs it shows an older boot's line. Harmless
  here (the refusal is the tool's return), but the line should be limited to this boot.

### Next step (superseded at 07:13 below)

The owner's words for K3 and K4, by the lead; then the verdict, queue 70 and the lead's decision
on `au11` as the default. The merge of `audio/main-au10` is the lead's check.

### 2026-12-13 07:13: K3 and K4, the owner's words, and the verdict

The owner's answer (desk note 07:10:41, from the lead, word for word): "Round 1: 1. whole and
clean 2. whole and clean 3. whole and clean 4. whole and clean 5. whole and clean. I really have
the problem that the speech is computer generated. All sentences sound the same where whole and
clean."

- **K0 PASS**, **K2 PASS** (above).
- **K1 FAIL as written, on one item only:** the time base was learned before the round, from
  the lead's health sound (run 1, 10 wraps, 49,800,750 ticks/s, in range); every other item
  passes. The item rested on my wrong assumption about a short sound's run, not on the driver.
- **K3 PASS:** 5 of 5 whole.
- **K4 PASS:** 0 of 5 crackle.
- **The record of the five keys:** 15 of 15 whole and 0 of 15 crackle in three sittings (`au9`,
  `au10`, `au11`), the last without TestKnobs as a default would boot; the default's sound: 0 of
  5 whole (`au9`) and 14 of 15 crackled. The yes or no to `au11` as the default is the owner's,
  asked by the lead.

### A listening sound that shows faults better than speech (a proposal, nothing run)

The owner's remark is right: synthetic speech is a poor test signal, because its own roughness
hides clicks and every sentence sounds alike. Pure tones and silence show faults plainly.

- **On the Tiger disk** there are the alert sounds (`/System/Library/Sounds/*.aiff`, under 2 s
  each): too short to test, and they teach no time base. Tiger has no command-line player
  (`afplay` came with Leopard; to be confirmed with `ls /usr/bin/afplay` at the next look).
- **Proposed: test files made on the host** by a Python script of the standard library (`wave`,
  `math`; no download), 16-bit stereo, at 48 kHz and again at 44.1 kHz (the 44.1 kHz sources are
  on the list of what no run has shown). Each part is a file of its own, announced by `say`
  ("Part three") so the owner knows which one plays:

  | Part | Signal | Length | What the owner listens for |
  | --- | --- | --- | --- |
  | 1 | 1 s of silence, then a 1 kHz tone at -12 dBFS that starts at once | 6 s | the start: a full tone from the first moment, not a late or soft start; any click or crackle in the steady tone |
  | 2 | 440 Hz on the left only, then 660 Hz on the right only | 3 + 3 s | low tone left, high tone right; nothing in the other speaker |
  | 3 | a slow sweep from 100 Hz to 10 kHz | 10 s | a smooth rising whistle; any buzz, roughness or warble is a fault |
  | 4 | 2 s tone, 1 s of exact digital silence, 2 s tone (the same stream) | 5 s | the second tone whole from its start (the HDMI sink's mute on silence was the AU-1 fault) |
  | 5 | a quiet 1 kHz tone at -40 dBFS | 4 s | a clean faint tone, no hiss or crackle around it |
  | 6 | parts 1 and 3 again from the 44.1 kHz file | 16 s | the same pitch as at 48 kHz, equally clean |

  About 50 s of sound, under 2 minutes with the announcements. The owner answers per part:
  "clean" or what was heard (click, crackle, buzz, late start, wrong side, other pitch).
- **The player:** a small tool built on the G5 against the 10.4 SDK (`NSSound`, about 20 lines;
  `/Developer/SDKs/MacOSX10.4u.sdk` is there), copied like the other tools to
  `~/osx360-audio/`. Before any sitting: the files played on the G5 with Leopard's `afplay` as
  the reference (they must sound clean there), the tool's MD5 recorded, and a dry run of the
  script.
- **Kept from speech:** one spoken sentence at the end, because speech is what the owner will
  hear most, and it ties the new test to the 15 runs so far.

### Next step (superseded at 07:38 below)

The owner's yes or no to `au11` as the default (asked by the lead after the Leopard step). On the
lead's word: the test files and the player (host and G5 only), then the tone test in a later
sitting. The merge of `audio/main-au10` is the lead's check.

## 2026-12-13 07:38: the owner's yes to `au11` as the default; `audio/main-au11` prepared, not merged

The owner (desk note 07:37:20, from the lead): "Yes, make the new sound driver the default." The
lead switches the stick's default at the end of today's sitting.

- **For `main`: `audio/main-au11` `8e108b0`** = `audio/main-au10` `2054f34` (the merge of
  `audio/au10-clock` into `main` `9cdabb8`, every key off) plus one commit that puts the five keys
  into `XenonAudio/Info.plist` (GainTop 20, IdleSignal 4, KeepRunning 1, SampleSwap 1, TimerWrap
  1, after IOProviderClass; no TestKnobs). Nothing else changes.
- **G5, from clean** (`~/osx360-build/audio/main-au11/build`): XenonAudio executable
  **`5b64665b7596173372687b18ecfda1b6`** (102,984 bytes, the one known warning) and plist
  **`1d3b846c802c43a66adc1fbfed57b6e8`** (1,633 bytes): both byte-identical with `XAU11.MKE`'s
  tested files. (The build fills the placeholders; without the keys it gives the default's
  `dad0817c…`.)
- Names search of decision 32 over the whole tree of `8e108b0`: 0 hits.
- With this merged, `main`'s source builds the default's sound; `audio/main-au10` (keys off) and
  `audio/main-au9` are not needed beside it.
- **The page count of an `au11` cache boot:** not in my records (my scripts do not read the
  `vm_page_bootstrap` line); the lead reads it at the next `au11` boot.

### Next step (superseded at 23:07 below)

The lead's merge check of `audio/main-au11`. On the lead's word: the tone test's files and player
(host and G5 only).

## 2026-12-13 22:25: XenonAudio against Leopard 10.5.8 (the G5, host only)

The lead's question of 22:21 (Leopard reached the desktop on `lap1`, `XLAP.MKE`; XenonAudio not
loaded: its family is not in Leopard's start set). On the G5 (10.5.8 9L31a), in
`~/osx360-build/audio/lap1/`, nothing committed:

- `XLAP.MKE` (`2d0e31bd…`) carries the **old** default XenonAudio (exec `1b5beed2…`, plist
  `dad0817c…`, keys off). Checked with it: `au11`'s (exec `5b64665b…`, plist `1d3b846c…`).
- Libraries, each asked at 1.1, all in range on 10.5.8: IOAudioFamily 1.6.9fc5 (compatible from
  1.1d25), IOPCIFamily 2.6, `com.apple.kernel.iokit` and `com.apple.kernel.libkern` 7.9.9 (the
  last three compatible from 1.0.0b1).
- Imports by name: 562 (the same list for both binaries); 18 not defined on 10.5.8, all reserved
  vtable slots (IOAudioEngine 1 to 12, IOAudioDevice 3 to 5, IOService 3 and 4, IORegistryEntry 5)
  that the kext linker fills.
- As a normal user: `kextload -n -t -z` "appears to be loadable"; the no-load link with every
  loaded kext's address: exit 0 for both. 10.5's IOAudioFamily depends on
  `com.apple.kext.OSvKernDSPLib`.
- Advice given: load `au11`'s, not `XLAP.MKE`'s; root:wheel; no unload while in use.

## 2026-12-13 23:07: XenonAudio ran on Leopard (the lead's hand-load; the owner's ears asked)

From the lead (not my run): on `lap1`, Leopard 10.5.8 on the Xbox, hand-loaded over SSH at
23:04:43 on the owner's words of 23:03:01.

- The bundle: `au11`'s exec `5b64665b…` with plist `e8fd8d4a…` = `1d3b846c…` plus the lead's two
  changes for Leopard: IOProbeScore 2000 (from 1000) and a marker key `XenonInstalledCopy`, so the
  installed copy wins over the old personality that `XLAP.MKE` leaves in the catalogue.
- kextload exit 0; one XenonAudioDevice and one XenonAudioEngine, an IOAudioStream, three
  controls, two engine user clients; the boot lines of `au11` (AU-1, Timer study, AU-3,
  byte order); the time base by delay 50,435,000 and 50,140,000 (logged only).
- Sound: `say` 23:05:03 to 23:05:19 and `afplay` Glass, both exit 0; then **"Time base from the
  audio clock: 49874625 ticks/s (run 1, 32 wraps, …)"**: 0.0008 % from Tiger's `au10` value
  (49,874,250). Volume 100, not muted, 48,000 Hz. Desktop and network stayed up.
- The same bundle installed in Leopard's `/System/Library/Extensions` (23:05), to load by itself
  at the next Leopard start [inferred, not tried].
- **What the owner heard: no finding.** The owner's first answer (desk 23:08:50): "I heard
  nothing." At 23:29:16, in another context: "I think the sound system is off and I did't hear
  something …". The owner's sound system was probably off during the test at 23:05, so "heard
  nothing" is neither a pass nor a fault of XenonAudio on Leopard (correction from the lead,
  23:29). What stands is what the machine showed: loaded, device and engine, the marked
  personality started, `say` and `afplay` exit 0, the time base learned.

### Next step (superseded at 14:22 on 2026-12-14 below)

**Owed: the listening check on Leopard** at a later Leopard start, with the owner's sound system
confirmed on first (for example a sound under Tiger the same evening, heard by the owner). A queue
row of mine for it: over SSH, the installed copy loaded by itself, the time base line, the round
of five (whole and clean), and the tone test when it exists. The merge check of
`audio/main-au11` is the lead's.

## 2026-12-14 14:22: R-AU, the time base by one sound on the default `l3s` (firmware's row 106)

The lead asked (14:17) why the `l3s` boot of 10:29:33 has no "Time base from the audio clock"
line. The owner listened to sound on that boot from 10:35 to 10:42. My answer came from the source
(`audio/main-au11` = main, exec `5b64665b`):

- `learnTimeBase` runs at every engine stop (`stopAudio`) until a time base is known. It is not
  behind TestKnobs.
- A run counts only with all four of these: 9 to 200 wraps (3.1 to 68.3 s of engine run), no wrap
  missed, the longest timer gap at most 1 % of the span, and a result of 45 to 55 M.
- The first run that counts writes one line, once per boot. A refused run of 9 to 200 wraps
  writes "run N not used" (the first 8 refusals only). A run under 9 or over 200 wraps writes
  nothing.
- So the likely cause on that boot: the movie and iTunes made runs over 200 wraps, and a lone
  alert sound probably makes one under 9 wraps (not measured). It is also possible that the line
  came early and was lost with the boot's first lines (`firmware`'s notes, 14:16).

The lead's yes (after 14:17): one sound as my own test under my own claim when the desk is free.
Nothing loaded, nothing changed, no key, the volume as set (the owner is away; the sound system may
be on). The value goes to the lead and to `firmware`'s notes as R-AU.

**Criteria, written before the run (14:22):**

- **C1, a clean start:** no player process (iTunes, QuickTime Player, DVD Player, afplay, say,
  Front Row), and XenonAudioEngine's `IOAudioEngineState` 0 before the sound; wait up to 20 s for a
  run-on to end, otherwise abort.
- **C2, the run's length:** one `say` (the fox sentence seven times, about 30 s), exit 0. The
  engine stop is seen in `ioreg` 1 to 6 s after `say` ends. The engine run (from `say`'s start to
  the stop) is 20 to 66 s, so 9 to 200 wraps.
- **Result, one of three:**
  - (a) a line "Time base from the audio clock: T ticks/s (run N, W wraps, mean period P …)" with
    W within ±3 of the run's seconds / 0.3413. Then R-AU = P × 375 / 128 (finer than T, which
    steps by 375).
  - (b) a "not used" line: the reason is reported; no R-AU.
  - (c) no line: the time base was learned earlier this boot and its line was lost. No R-AU on
    this boot.
- **C3, nothing broken:** WindowServer, Finder and Dock still run, and SSH answers.

**The property for the next build (the lead: "keep it on a branch"):** `audio/au12-timebase-prop`
`7aca2a4`, from main. When a run counts, it sets two properties on XenonAudioDevice:
`XenonAudioTimeBase` (T) and `XenonAudioTimeBaseWrapPeriod` (P). A look with `ioreg` then reads
them. On the G5 it builds clean: exec `21bf7db3`, 103,232 bytes. Its 562 undefined symbols are
identical to au11's (the setProperty overload was already imported). The plist is unchanged
(`1d3b846c`). No archive and no sitting for it alone.

## 2026-12-14 15:39: R-AU run on `l3s` (the lead's GO of 15:39; the owner away)

The default `l3s`, booted 10:29:33 (from the driver cache; three processors PIR 0, 2, 4;
XenonAudio of `au11`, exec `5b64665b`). Claimed 15:39, released 15:41.

- **First try, 15:39:13, aborted before any sound.** The guard read the engine with
  `ioreg -c XenonAudioEngine -w0 -l`. Tiger's `ioreg` does not take `-c` together with `-l`
  ("can't obtain properties"), so the guard saw no state and aborted as designed. The fixed form
  is `ioreg -w0 -c XenonAudioEngine`. Nothing played.
- **Second try, 15:40:05:**
  - Before the sound: no player process; `IOAudioEngineState` 0 and
    `IOAudioEngineNumActiveUserClients` 0; `system.log` with 0 time-base lines.
  - `say` (the fox sentence seven times) ran 15:40:09 to 15:40:35, 25.59 s, exit 0. The engine
    was seen stopped 0.79 s after `say` ended.
  - The new line (Xbox clock 15:39:48): **"Time base from the audio clock: 49875000 ticks/s
    (run 1, 69 wraps, mean period 17024019 ticks, longest tick gap 28590); the boot's delay
    figures 50306000 and 50358000 ticks/s"**.
  - Afterwards WindowServer, Finder and Dock all ran, and SSH answered.
- **The Xbox clock reads 47.1 s behind the host** (measured 15:40:41 host). So 15:39:48 on the
  Xbox is 15:40:35 on the host: the line came as the `say` ended.

**Verdict against the criteria of 14:22:**

- **C1 PASS.**
- **C2 FAIL as written on one item, PASS in substance.**
  - `say` exit 0 and the stop seen within 0.79 s both pass.
  - The criterion took the engine run from `say`'s start on the host. That predicts about 77
    wraps, and 69 lies outside 77 ± 3. My mistake: the engine starts only after the SSH
    connection and the speech synthesis start (about 2.6 s here).
  - The line is this run's all the same: there were 0 lines before it, it says run 1, and it
    came at the `say`'s end.
- **Result (a): R-AU = 17,024,019 × 375 / 128 = 49,875,056 ticks/s.**
  - Bound: 28,590 / (68 × 17,024,019) = 24.7 ppm, assuming the audio clock is exactly 48 kHz.
  - That is −2,498.9 ppm against the declared 50,000,000.
  - It agrees with `au10`'s mean period (49,874,520, one processor) to 10.8 ppm.
- **C3 PASS.**

**What this says about the morning's missing line:** "run 1" means no run of 9 to 200 wraps
had ended on this boot before mine. No line was lost early. The owner's sounds of 10:35 to 10:42
were all outside the window: the movie and iTunes over 200 wraps, the alert sounds under 9 (an
inference from the source; not measured one by one). With three processors the longest tick
gap was 28,590 ticks (0.57 ms). On one processor it was 442,774 to 483,056 (9 ms).

Sent to the lead (15:41) and into `coordination/notes/firmware.md` (15:41) as R-AU for row 106.
The time base now holds for the rest of this boot. That is the driver's normal state after the
first counting run of any boot.

### Next step (superseded at 20:28 below)

- **Owed: the listening check on Leopard** at a later Leopard start, with the owner's sound
  system confirmed on first (for example a sound under Tiger the same evening, heard by the
  owner). A queue row of mine for it: over SSH, the installed copy loaded by itself, the time
  base line, the round of five (whole and clean), and the tone test when it exists.
- **`audio/au12-timebase-prop` (`7aca2a4`)** waits for my next XenonAudio build (the lead: no
  archive and no sitting for it alone). With it, a look with `ioreg` reads the rate.
- **A small script fix to consider:** the guard step's "driver:" grep should read only this boot.
- **On the lead's word:** the tone test's files (host Python, 48 and 44.1 kHz) and the NSSound
  player built on the G5.

## 2026-12-14 20:28: sound for tonight between `gpu`'s rows, prepared, nothing run

The owner (20:21:37, from the lead): "when possible between the graphics run we can do sound and
Ethernet as well." The Xbox is `gpu`'s tonight. The lead's disk probe runs all night (python on
the Xbox is not to be killed), and the stall of 16:25 is in rule 12 of `CLAUDE.md`. The lead
asked me to prepare and dry-run. Nothing runs before the lead names a slot. `main` `7013d3e` is
merged into this branch (`d627a59`) and into `audio/au12-timebase-prop` (`41cfab1`). That merge
changes nothing in `XenonAudio`, `include` or `common`, so the au12 build stands.

**A. T0 of au12: no sound, about 2 minutes of the Xbox, my claim, the stick mounted (read
only).**

- `XAU12.MKE` `0c3562bba206531c08ce4ba3a632f988` (531,168 bytes) is `XL3S.MKE`
  `e50f827d…` with only XenonAudio replaced by `audio/au12-timebase-prop`'s build. It was made
  with `tools/host/repack_kext.py` and is byte-identical when made again.
- On the G5 with Leopard's `mkextunpack`: 20 files in each archive, 19 identical. The only
  difference is the XenonAudio executable, `5b64665b` → `21bf7db3`. The plist is identical
  (`1d3b846c`, the five keys), so the personality keys are the same (decision 34).
- **Criteria for T0:**
  - `XAU12.MKE` and the stick's `XL3S.MKE` have the checksums above.
  - Tiger's `mkextunpack` gives the same 20 / 19 / one file.
  - `kextload -n -t -z` on the kext exits 0.
  - The no-load link check against the loaded kexts' addresses exits 0 and writes the `.sym`.
  - XenonAudio stays loaded as it was (one entry).
  - Nothing is loaded; only `~/osx360-audio/au12` is written.
- Scripts in the scratchpad (`au12/au12-tiger.sh` with `--dry` and the claim guard, and
  `au12/tiger-check-au12.sh` from au11's). The dry run is done, and the guard refused without my
  claim.

**B. The tone test (the proposal of 2026-12-13): SOUND for the owner's ear, about 3 minutes of
the Xbox, my claim, the owner in the room, the volume as set.**

- **The files:** `tools/host/tone/gen-tones.py` (standard library only) makes them as 16-bit
  stereo WAV:
  - p1: 1 s of silence, then a 1 kHz tone at -12 dBFS that starts at once;
  - p2: 440 Hz on the left only, then 660 Hz on the right only (checked: 0 on the other side);
  - p3: a sweep from 100 Hz to 10 kHz over 10 s;
  - p4: tone, then 1 s of exact digital zero, then tone (checked);
  - p5: 1 kHz at -40 dBFS;
  - p1 and p3 again at 44.1 kHz;
  - z48: 2 s of zeros, for a silent try.
- **The player:** `tools/host/tone/tone-play.c`. Tiger has no command-line player, so it plays
  through CoreAudio's default output unit, the way `say` reaches the device over SSH. It is built
  on the G5 with `gcc-4.0 -arch ppc` against the 10.4u SDK, with no warnings under `-Wall`:
  14,228 bytes, `d0a0351c`. On the G5 it played the silent files at 48 and 44.1 kHz to the end
  (2.000 s files, 2.010 s handed over, exit 0); a missing file gives exit 1.
- **The run:** `tools/host/audio-tone.sh` (`TONE_DIR`, `--dry`, the claim guard) does this:
  - checks the host's copies, then that nothing plays (no player process, engine state 0);
  - copies the files and compares their MD5;
  - runs the silent try on Tiger, and aborts before any audible sound if it fails;
  - says "SOUND IN 5 s" and waits 5 s;
  - plays six parts, each announced by `say "Part N."`, then one sentence;
  - counts the clip errors per part and the new XenonAudio lines;
  - checks WindowServer, Finder and Dock, and prints the owner's seven questions.

  The dry runs are done (the scratchpad copy and this committed one). All three guards refused:
  without `DESK`, without my claim, and when the committed copy found the desk by itself.
- **Criteria for B, written before the run:**
  - the silent try exits 0;
  - every part's `tone-play` exits 0, with the time handed over within 0.1 s of the files'
    length;
  - 0 clip errors in every part;
  - no "not used" line;
  - WindowServer, Finder and Dock up afterwards;
  - **the owner's answer "clean" for parts 1 to 7** (part 2: the low tone left, the high tone
    right).

  A part the owner hears as faulty fails B. The parts tell the fault apart: the start of a sound,
  the sides, the sweep, the tone after silence, the quiet tone, 44.1 kHz.

**C. au12 in a boot of its own (not tonight unless a restart happens anyway).**

- Names to reserve: entry `au12`, `AU12.ELF` (L3S's firmware rebuilt with the archive name
  `XAU12.MKE`, the way `AU1.ELF` was made, by the lead), `XAU12.MKE` (mine, above),
  `kboot.conf.before-au12.bak`.
- In the sitting, after the start:
  - `ioreg` shows no `XenonAudioTimeBase` before the first sound;
  - one `say` of 20 to 60 s;
  - the line, and the two properties equal to it (`XenonAudioTimeBase` = T,
    `XenonAudioTimeBaseWrapPeriod` = P);
  - HEALTH PASS.
- About 5 minutes of my program on the boot. The owner gives the start and judges nothing.

**What the owner's ear still owes (the owner set the Leopard check aside):**

- The tone test (B).
- The rear AV (analog) output was never heard; that needs the cable, if the owner wants it.
- New from R-AU: the owner's listening on `l3s` from 10:35 to 10:42 (alert sounds, a movie,
  iTunes) all came before the boot's time base was known. It was learned only at 15:40, run 1. So
  three processors, 44.1 kHz music through iTunes, several minutes, and "before the time base is
  known" were all heard clean once, informally.

### Next step (superseded at 20:37 below)

- **Waiting for the lead's slot:** A (T0 of au12, no sound) and B (the tone test, sound, the
  owner's ear), each under my claim between `gpu`'s rows. Run from frozen copies.
- au12 in a boot of its own (C): only when a restart happens anyway, or with the next XenonAudio
  change. The names are with the lead.
- A small script fix to consider: the guard step's "driver:" grep should read only this boot.

## 2026-12-14 20:33: the tone test (B) and T0 of au12 (A), run

The owner's words (20:30:12, from the lead): "Yes, I am at the television". That was the go for
B, with A in the same claim and B first. The boot was the default `l3s` of 16:57:51 (three
processors; XenonAudio of `au11`). Claimed 20:33:39, released 20:36:49. The 5 s announcement
went to the lead at 20:33:4x.

**B, the tone test:**

- **First try, 20:33:54, aborted before any sound.** `tone-play` arrived without its execute
  bit: I had fetched it from the G5 with `cat`. The silent try failed, so the script aborted as
  designed. Fix: `audio-tone.sh` now runs `chmod 755` on the player after the copy.
- **Second try, 20:34:10:**
  - Before the sound: no player process (`iTunesHelper` matched the pattern but plays nothing),
    the engine stopped (state 0, no clients), 9 copies matching the host's MD5.
  - The silent try on Tiger: z48 handed over 2.009 s, exit 0.
  - Sound from 20:34:28 to 20:35:57.

| Part | File | In the file | Handed over | Exit | Clip errors |
| --- | --- | --- | --- | --- | --- |
| 1 | p1-48 | 6.000 s | 5.997 s | 0 | 0 |
| 2 | p2-48 | 6.000 s | 5.997 s | 0 | 0 |
| 3 | p3-48 | 10.000 s | 9.984 s | 0 | 0 |
| 4 | p4-48 | 5.000 s | 4.999 s | 0 | 0 |
| 5 | p5-48 | 4.000 s | 4.005 s | 0 | 0 |
| 6 | p1-44, p3-44 | 6.000 s, 10.000 s | 5.997 s, 9.983 s | 0 | 0 |
| 7 | the sentence | | | | 0 in all |

- WindowServer, Finder and Dock were all up afterwards.
- **By program, B's criteria pass**: the silent try exit 0; every part exit 0 and within 0.1 s
  (the most is 0.017 s); 0 clip errors; no "not used" line; the desktop up.
- **The owner's seven answers are still to come** (asked through the lead at 20:36). The verdict
  of B waits for them.
- **The time base on this boot:** "Time base from the audio clock: 49873500 ticks/s (run 1, 19
  wraps, mean period 17023586 ticks, longest tick gap 23872)". The Xbox clock read 20:34:06,
  about 31 s behind the host, so this was the end of part 1.
  - Period × 375 / 128 = 49,873,787 ticks/s, bound 23,872 / (18 × 17,023,586) = 78 ppm. That is
    25 ppm below R-AU, within the bound.
  - So part 1 played before the time base was known, and parts 2 to 7 after.
  - No sound of this boot before mine had made a run that counted, `gpu`'s health sounds
    included. On three processors the engine stops within a second of a sound's end (R-AU: 0.79
    s), so a short sound stays under 9 wraps. That is an inference from two runs.

**A, T0 of au12: PASS** (no sound, 20:36:23 to 20:36:40):

- `XAU12.MKE` `0c3562bb…` and the stick's `XL3S.MKE` `e50f827d…` have the expected checksums.
- Tiger's `mkextunpack`: 20 and 20 files, 19 identical; the only difference is XenonAudio's
  executable (`5b64665b` → `21bf7db3`).
- The plist is identical: the five keys, no TestKnobs.
- `kextload -n -t -z`: "appears to be valid", exit 0.
- The no-load link against the addresses of 35 loaded kexts exits 0
  (`fish.goldfish64.osx360.XenonAudio.sym` 47,536 bytes).
- XenonAudio was still loaded, once.

**Left on the Xbox:** `~/osx360-audio/tone` (`tone-play` and 8 WAV files) and
`~/osx360-audio/au12` (`XAU12.MKE` and the unpacked copies). Nothing was loaded, nothing changed
in `/System` or on the stick, and the lead's two python processes were left alone.

### Next step (superseded at 20:37 below)

- **The owner's seven answers to the tone test**, from the lead. Then the verdict of B goes here
  and to the lead.
- au12 in a boot of its own (C): T0 has passed. It runs only when a restart happens anyway, or
  with the next XenonAudio change. The names are with the lead.
- A small script fix to consider: the guard step's "driver:" grep should read only this boot.

## 2026-12-14 20:37: the owner's answers to the tone test; B PASS

The owner, at 20:36:31 (desk note, from the lead): **"All seven clean and complete"**. So each of
questions 1 to 7 is "clean" by the owner's ear. The run was on the default `l3s`, three
processors, the boot of 16:57:51.

| Part | What the owner heard clean | Clip errors | Time base |
| --- | --- | --- | --- |
| 1 | the 1 kHz tone full from its start, steady | 0 | not yet known (learned at the end of this part) |
| 2 | the low tone left only, the high tone right only | 0 | known |
| 3 | the sweep from 100 Hz to 10 kHz, smooth | 0 | known |
| 4 | the second tone whole after 1 s of digital silence | 0 | known |
| 5 | the faint tone (-40 dBFS), no hiss or crackle | 0 | known |
| 6 | parts 1 and 3 from 44.1 kHz files, the same pitch | 0 | known |
| 7 | the sentence, whole and clean | 0 in all | known |

**B PASS** on every criterion written before the run: the silent try exit 0; every part exit 0
and within 0.1 s (the most is 0.017 s); 0 clip errors; no "not used" line; the desktop up; the
owner's "clean" for 1 to 7.

What this adds to the speech rounds of au9 to au11:

- the start of a sound is whole;
- the channels are on the right sides;
- a steady tone and a sweep have no fault that speech could hide;
- a sound after digital silence starts whole (the AU-1 fault);
- a quiet tone is clean;
- 44.1 kHz sources play at the right pitch;
- all of it on three processors, and part 1 before the boot's time base was known.

**Still open for sound** (none of it blocks anything):

- au12 in a boot of its own: T0 has passed. It runs only with a restart that happens anyway, or
  with the next XenonAudio change.
- The rear AV (analog) output: never heard; it needs the owner's cable, if the owner wants it.
- Long playback by program (an hour or more): not measured. The owner's listening of minutes was
  clean.
- The Leopard listening check: set aside by the owner.

### Next step (superseded at 18:49 on 2026-12-27 below)

Nothing of sound waits on the Xbox. The items above are on the lead's or the owner's word. A
small script fix to consider: the guard step's "driver:" grep should read only this boot.

## 2026-12-27 18:49: the host part of the Next step (the lead's burst message of 18:46)

The owner's words of 16:01 and 18:45 (desk log, from the lead): use the week's tokens for
progress; host and G5 only; stop when the 5-hour window is above 65 % (46 % at 18:47).

### Next step

1. **The guard's "driver:" line reads only this boot** (`tools/host/audio-au11.sh`). It
   greps the whole `system.log` today, so an older boot's "Test switches" line can show. The
   fix takes the boot time from `kern.boottime` and reads only the log lines from that time on.
   It is tested on the host with a made-up log, and `date -r` and `sysctl` are checked on the G5
   (BSD, like Tiger).
2. **`audio/au12-timebase-prop` up to date with `main` `38a5f09`**, and a clean G5 build that
   gives the same executable as the one T0 passed with (`21bf7db3`), for the merge rule.

**Step 1 done (18:5x): the guard's "driver:" line, and `bootline()`, read only this boot.**

- `bootline()` looked for `vm_page_bootstrap`. On `l3s` and `l3t` that line is lost with the
  boot's first kernel lines, so it named an older boot. The "driver:" line read the whole log.
- Now `bootline()` gives the first line of `system.log` stamped at or after `kern.boottime`.
  - It takes the first number of `sysctl -n kern.boottime`: Tiger prints plain seconds (as
    `desk.sh state` uses them), Leopard prints `{ sec = N, usec = 0 }`.
  - It formats that with `date -r`, then BWK `awk` compares month, day and time.
  - A month more than 6 away counts as the other year. If there is no line of this boot yet, it
    gives the line after the last.
- The "driver:" line reads from there (`tail -n +$(bootline)`), as `state()` already did.
- **Tests:**
  - 5 of 5 made-up logs give the expected line: an older boot before this one, the boot's own
    second, a year's turn, a single-digit day, and no line of this boot yet.
  - On the G5 (Leopard's `sysctl`, `date` and `awk`), its own `system.log` gives line 1. That is
    right: that log starts on 12-27 00:01:20, after the G5's boot of 12-26 22:21:08.
  - `DRY=1 audio-au11.sh check`, `guard` and `tb` behind a fake ssh run through. The guard's
    command is now `tail -n +900 … | grep -h 'Test switches'`. No Xbox contact; the only `ssh`
    was `ssh -G` from `xbox-common.sh`, which caught it and which connects nowhere anyway.
- Not run on Tiger: the next run of `audio-au11.sh` on the Xbox is the first.

**Step 2 done (18:5x): `audio/au12-timebase-prop` at `e0fec62`** (`main` `38a5f09` merged in;
`main` changes nothing in `XenonAudio`, `include` or `common`).

- A clean build on the G5 (`~/osx360-build/audio/au12/build2`, the command of 12-14) gives
  XenonAudio `21bf7db381705595eab8d0e1efa5b551` and the plist `1d3b846c…`, with 0 errors.
- These are the bytes T0 passed with on 2026-12-14 (`XAU12.MKE` `0c3562bb`). So the branch
  reproduces the tested binary, as the merge rule wants.
- au12 is still not run on a boot. It waits for a restart that happens anyway, or for the next
  XenonAudio change.

### Next step

Nothing of sound waits on the Xbox. On a later Xbox slot (the lead's word):

- the first real run of `audio-au11.sh check` with the new `bootline()`: one look, no sound;
- au12 in a boot of its own: entry `au12`, `AU12.ELF`, `XAU12.MKE`,
  `kboot.conf.before-au12.bak`. `XAU12.MKE` is built from `XL3S.MKE`, the archive `l3t` also
  boots, so it stays valid on `l3t`; the firmware for `AU12.ELF` would be `L3T.ELF`'s.

## 2026-12-29 08:04: Quake 3's videos without sound, a host-only study (the lead, 07:54)

The owner, at 07:49, quoted by the lead: "the Videos don't have sound in Quake 3". The task:
work out from id's public source how a video's sound is played, against effects and music, and
what XenonAudio does with it. Rules for the study: no Xbox and no build; the game's program is
not changed and not disassembled; no value is taken from its configuration file.

**Sources.**
- id's GPL release on GitHub (`id-Software/Quake-III-Arena`, branch `master`), read only and
  saved in a folder of its own:
  - `code/client/`: `cl_cin.c`, `snd_dma.c`, `snd_mix.c`, `snd_mem.c`, `snd_local.h`,
    `cl_main.c`;
  - `code/macosx/macosx_sndcore.m`, the Core Audio backend (`macosx_snddma.m` is the old Sound
    Manager one, and it prints none of the lines below);
  - `code/game/q_shared.h`.
- The game's console logs that `gpu` keeps beside the repository: 109 starts on the Xbox,
  this morning's play among them. Only their sound lines were read.
- The game names itself `Q3 1.32c MacOSX-ppc May  8 2006`. The public source is 1.32b, so its
  Mac backend may differ from the program that runs. Only what the log prints can be matched.

**The log against the source, line by line.** All 109 starts print the same lines.
- `Chunk size = 2048`, `Buffer size = 16384`, `48000.000000 mSampleRate`, 2 channels, 32
  bits: these come from `SNDDMA_Init` (sndcore.m 153 to 215).
- `Chunk Count = 8` and `2048 submission_chunk`: the chunk is halved only when the device runs
  at exactly 44,100 Hz (line 230). At 48,000 Hz it stays 2048.
- `22050 speed`: `dma.speed = 22050` is fixed (line 243). The device's own rate is commented
  out beside it.
- `sound system is muted` and `No background file.`: `S_Init` sets the mute and prints this
  block at every start (snd_dma.c 174 and 184). `S_BeginRegistration` lifts the mute right
  after (line 371, called from `CL_StartHunkUsers`, cl_main.c 2155). The block says nothing
  about the play.

**The three paths of sound (from the source).**
- **Effects** are mixed into the game's 22,050 Hz buffer channel by channel. Each one is
  resampled from its own rate to 22,050 (snd_mem.c 249). They are pulled: at every update the
  mixer fills from the playback point onward.
- **Music** is a WAV file streamed into the raw-sample ring (`S_UpdateBackgroundTrack`, then
  `S_RawSamples`). The ring is refilled at every update up to 16,384 samples ahead of the
  playback point (snd_dma.c 1550). Music is pulled too.
- **A video's sound** (RoQ) goes into the same ring:
  - Each sound chunk of the file is decoded and handed over as 22,050 Hz 16-bit (cl_cin.c 1218
    and 1228).
  - The video's frames, and with them its sound chunks, come 30 a second by the wall clock
    (cl_cin.c 1443). So the video's sound is pushed: it arrives in real time, whatever the
    mixer's clock does.
  - `S_RawSamples` puts a chunk at the ring's end. When that end has fallen behind the playback
    point, it puts the chunk at the playback point instead (snd_dma.c 964).
  - The mixer copies from the ring only from `s_paintedtime` on (snd_mix.c 583). That is set to
    the playback point plus one chunk (2048) at every update (snd_dma.c 1228).
- The video cannot ask for another format: the rate 22,050 is written into the call. Nothing of
  a video reaches the device except the game's one mixed stream.

**The backend at 48,000 Hz (from the source).**
- The Core Audio callback converts the 16-bit mix to floats. At 44,100 Hz with a speed of
  22,050 it writes every sample twice (sndcore.m 81). For any other rate it copies sample for
  sample (line 107).
- Each call hands over one chunk (1024 stereo frames) and moves the game's playback point by
  1024 frames (lines 115 and 276).
- The game asks the device for a buffer of 2048 × 4 = 8192 bytes, that is 1024 float frames.
  The log has no error line for it.
- So at 48,000 Hz the callback runs 46.9 times a second, and the game's playback point moves
  48,000 frames a second through a mix built for 22,050. Everything the game mixes plays 2.18
  times too fast, 13.5 semitones too high.
- Effects and music still sound, because they are pulled from the playback point. They are too
  fast and too high.
- The video's sound comes at 22,050 samples a second against a clock that takes 48,000. It falls
  behind by 25,950 samples a second. After at most 0.63 s (the ring's 16,384 samples), every
  chunk is put at the playback point, while the mixing starts 2048 samples beyond it.
  - If each chunk carries one frame's 1/30 s, which is 735 samples (a guess about the files),
    none of it is ever mixed and the video is silent.
  - Chunks longer than 2048 samples would sound broken up instead.
- At 44,100 Hz (a G5 in its usual setting) the clock and the video agree.

**A contradiction with the owner's ear.** On 12-27 the owner said "Sound, keys and mouse work
fine". The source predicts effects more than an octave too high. Either the ear did not notice
it (voices sound like a chipmunk), or 1.32c's callback is not 1.32b's. The log shows that the
setup is unchanged (the halving happens at 44,100 Hz only), but it cannot show the callback.

**XenonAudio (from its own source and this log).**
- It offers one format: 48,000 Hz, 2 channels, 16 bits (XenonAudioEngine.cpp 42 to 85, minimum
  = maximum = 48,000). The system presents it to programs as 32-bit floats at 48,000, as the
  game's log shows. No program can choose 44,100 Hz on the Xbox.
- au11's settings, which are `l3t`'s XenonAudio:
  - `KeepRunning` 1 and `IdleSignal` 4 act when the engine stops. The game starts the device
    at its sound start and stops it only at its sound end (sndcore.m 248 and 291). A video stops
    only the game's own sounds (`S_StopAllSounds`). So the engine does not stop around a video.
  - `GainTop` 20 and `SampleSwap` 1 act on all sound alike, effects included.
  - `TimerWrap` 1 sets the clock by which the system calls the game. It measured right on 12-14
    (the tone test).
- The lost start after silence (AU-1, 0.5 to 1 s) could cut a video's first second, not a whole
  video.

**Candidate causes, most likely first.**
1. **The game's backend at 48,000 Hz** (from the source; the log matches every printed line).
   - By ear, two minutes on the Xbox: start a match and listen to the announcer's "Fight!" and
     the map's music. High and fast like a chipmunk means this cause. Normal pitch means 1.32c's
     callback differs, and this cause falls.
   - Then on the G5, with the same video: with the output at 44,100 Hz the video must have
     sound. With the output set to 48,000 Hz in Audio MIDI Setup (Built-in Output, Format; the
     G5 offers both rates), the video must go silent and the effects go high. Then set it back.
     This tells the game from XenonAudio on a real Mac. The G5's setting is a change of
     settings: it needs the lead's or the owner's word.
2. **The video ran while the game's sound was off** (from the source; possible on any Mac).
   `CL_ShutdownAll` mutes until the next `S_BeginRegistration`, and `S_RawSamples` then returns
   at once. It cannot apply to the videos at the game's start, which play after registration.
   Test: the same video on the G5 at 44,100 Hz, and on the Xbox whether menu sounds play right
   after the video.
3. **Music is not a separate cause.** Cause 1 predicts music that is audible but too fast. Music
   at the right speed refutes cause 1. Music silent too points to cause 2 or to the ring itself
   (guess).
4. **XenonAudio's start after silence** cuts at most the first second, not the whole video
   (from its source and AU-1's rounds).
- Ruled out (from the source): the mute line, and a format the video would ask for.

**If cause 1 holds (not asked).** The game's program cannot be changed, and no setting helps:
the speed 22,050 and the doubling at exactly 44,100 Hz are written into the code. The device
would have to run at 44,100 Hz. XenonAudio would have to offer that rate, either by the hardware
(whether it can is not known) or by converting to 48,000 in the driver, behind a key. That is an
AU-3 item.

### 08:07: narrowed to music against video (the lead, from the owner's words)

The owner, in the desk log, answering the lead: "Yes, I heard music in the menu and on the
maps". That was the same session on `fo11`; the effects were heard on 12-27. So only the videos'
sound is missing. Music and video share the raw-sample ring, the mixer and the one stream to the
device. This is what differs between them (from the source):

1. **Supply.**
   - Music is pulled by the game's sound clock. At every update it is refilled to 16,384
     samples ahead of the playback point (snd_dma.c 1550).
   - A video's sound is pushed by the wall clock, 30 frames a second (cl_cin.c 1443). Its lead
     over the playback point is whatever the file gives at the start.
   - Under a sound clock 2.18 times too fast (cause 1), music keeps sounding and the video
     starves. This explains the owner's pair of facts exactly, but only if the music was too
     fast and too high.
2. **The lead a video needs.**
   - The mixer starts one chunk beyond the playback point (snd_dma.c 1228). The chunk is 1024 on
     a 44,100 Hz device and 2048 on any other rate (sndcore.m 230; the log says 2048).
   - So even with a correct clock, a video's sound must lead by more than 93 ms of 22,050 Hz
     samples on the Xbox, against 46 ms on a 44,100 Hz Mac. Music leads by 0.74 s.
   - How far id's video files lead is not known (guess). A lead between 46 and 93 ms would play
     on a usual G5 and be lost at 48,000 Hz.
   - A stall of the main loop does not cut the lead: the video's chunks are placed against the
     playback point of the last update. Only a supply slower than the clock loses it, and a
     video never gets it back after that: each later push ends at the playback point.
3. **The start.** `S_StopAllSounds` before a video also stops the music (snd_dma.c 696). The
   video then sets the ring's end to the playback point (cl_cin.c 1559, and 1224 to 1225 for a
   stereo file). Music has no such reset. This is the same on every Mac.
4. **Not causes.**
   - Format and byte order: the video's decoder computes 16-bit samples in the processor's own
     order, and the music WAV is byte-swapped by `S_ByteSwapRawSamples`. Both are right on
     PowerPC.
   - Volume: the video is handed over at 1.0, the music at its own volume. The video is the
     louder of the two.
   - The mute: it would silence the effects and the music too.
   - For a mono video file the call names 1 channel for stereo data (cl_cin.c 1217 to 1218).
     That garbles the sound on every Mac rather than silencing it.
   - XenonAudio: it receives music and video mixed into one stream, so nothing in it can tell
     the two apart. It enters only through its single rate of 48,000 Hz, which feeds 1 and 2.

**Tests, in this order.**
1. **By ear, one minute.** Were the menu music and the map music at the right tempo and pitch?
   Compare the same menu on the G5, if memory does not tell. More than twice the tempo and over
   an octave high means difference 1.
2. **On the G5 (the lead's or the owner's word: a change of settings).** Play the same video at
   the G5's usual rate, then with Built-in Output at 48,000 Hz in Audio MIDI Setup, then set it
   back.
   - Silent at 48,000 Hz: the game's own handling of 48,000 Hz (1 or 2), not XenonAudio.
   - Sound at 48,000 Hz on the G5: the cause is on the Xbox's side.

### Next step

The study waits for the owner's ear (the music's pitch, the first test) and for the lead's word
on the G5 test. Nothing of sound waits on the Xbox. On a later Xbox slot (the lead's word):

- the first real run of `audio-au11.sh check` with the new `bootline()`: one look, no sound;
- au12 in a boot of its own: entry `au12`, `AU12.ELF`, `XAU12.MKE`,
  `kboot.conf.before-au12.bak`. `XAU12.MKE` is built from `XL3S.MKE`, the archive `l3t` also
  boots, so it stays valid on `l3t`; the firmware for `AU12.ELF` would be `L3T.ELF`'s.
