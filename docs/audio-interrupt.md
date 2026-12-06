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

**State.** Profile `au1`: a new XeLL entry with `XAU1.MKE` and a profile ELF that is `GDVFIX.ELF` pointed at `XAU1.MKE` (made at staging), by the boot safety protocol. One processor (never more on this profile). The boot kind (cache or one by one) is named from `desk.sh state`. The rear connector is the AV port's analog audio (the AV cable's red and white plugs); if another output is used, the record names it.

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

### Next step

1. Done 10:18 to 10:20: the timeline (above). Round E's premise holds as far as 1.2 s sampling can show; the run found the sound skipping under the screen saver's load (K12).
2. The sitting (an entry in the queue, kept by the lead): stage profile `au1` (`XAU1.MKE` from `~/osx360-build/audio/mkext/` and `GDVFIX.ELF` pointed at it) by the boot safety protocol, boot it with one processor, run the listening test above, set the switches back to 0, restore the default `gdvfix`.
3. After it: the passing setting becomes a personality key of a test profile without test switches, tested on its own before anything goes to `main`. The AU-3 findings (volume range, muted path) wait for AU-3.
4. K12 (skips on a busy processor) is a lead for AU-5 and for the screen saver's cost on this machine (`kernel_task` 58%): not studied here.
