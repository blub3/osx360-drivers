# App GLD r54: `fshold`, the full screen held through a load (decision 114)

Written 2026-12-29 by the `gpu` thread on the lead's decision 114 (row 270). **Status: the SECOND way, host-tested, not integrated
(the lead's decision 115 and its correction, 12-29).** The kernel's existing key `XenosGPUFullScreenWatchdogMS` (read at
each attach, clamped to 500 to 30,000 ms) comes first, with no new code. This branch stays as it is: no GLD integration,
no G5 build, no rows now.

gpusys's answers to the three kernel questions below (coordination/notes/gpu.md, 08:00 on 12-29):
1. A present whose copy is already done is accepted like any frame's.
2. It restarts the watchdog's 3,000 ms.
3. It is counted as an ordinary present and flip; no limit is named.

gpusys's note also says what a hold must do, and this design does it:
- A present takes no buffer and always flips to the one not shown, so a hold must first draw the shown frame into the
  back buffer and present with that submission's fence. This design copies the last presented picture into the back
  buffer and presents with that copy's fence.
- A hold beside the game's own present would be refused as busy or show a half-drawn frame. Here the hold runs only
  under the trylock on the GLD's lock and with `presentBusy` set, so it never overlaps the game's hand-over.

## The fault (row 270, the owner's play)

At each map entry the kernel's watchdog ended the full screen ("no present for 3014 ms", "no present for 3011 ms"), and the
desktop showed for 0.12 s and 0.60 s by the GLD's clock before the next attach. Two causes, one effect: nothing was
presented for 3 s.

- Q3DM0: the load's frames went to Apple's renderer (reasons d and 0), which presents nothing on the full screen.
- Q3DM1: the game made no frame at all for 3.03 s (its CL_InitCGame, 5.82 s).

At the second end one late submission was refused by the kernel (P6's failure).

## The rule

Conf words, both off or default unless set:

- `fshold off|N` (default off; N from 250 to 2500 ms, below the watchdog's 3,000): while attached, when nothing was
  presented for N ms, the presenter shows again the picture it presented last.
- `fsholdmax T` (1 to 60 s, default 20): one hold presents for at most T s from its first present.

The conditions of decision 114, and how each is met:

- **(a) The bound.** A hold presents every N ms for at most T s, then stops until the game presents again. The watchdog then
  ends the attach 3 s after the hold's last present, as before. So a game that hangs while its presenter thread lives on
  loses the full screen at most N + T + 3 s after its last frame.
- **(b) Only the picture on the screen.** The hold copies the GPU picture that the last successful present came from
  (`presentPicture` at that present) into the kernel's back buffer, scaled as every frame is, and presents. It never
  presents a picture being drawn:
  - With `background last` the next GPU frame resolves into the other picture.
  - The hold runs only while the drawing thread is outside the GLD's `lock` (below).
  - The picture is forgotten when the pictures are allocated again (`ready()`), at an attach's end and at the context's end.
- **(c) The stops.**
  - The game presents: the handed frame wakes the presenter, and the hold ends with its line.
  - The attach ends: a present answered "ended", an Apple frame that sees the end, or a detach. The state is no longer 1,
    so the hold ends and the picture is forgotten.
  - The game's end: gldDestroyContext, through a new hook from `xenos_gld_app_forget`, ends the hold and forgets the
    picture. The process's exit ends the thread.
- **(d) One line per hold, at its end:** `app fullscreen hold <presents> <ms since the game's last present> <why>`. The why
  is 1 the game presented, 2 the bound, 3 the attach's end, 4 the context's end.

## The decision logic: `xenos_app_fs.h` (host-tested now)

`XafHold` keeps:
- the game's last present;
- the last present (the game's or a hold's);
- the hold's first present and its presents so far;
- whether the bound was reached;
- whether there is a picture in this attach.

The functions:
- `xenos_app_fs_hold_next` answers NONE, PRESENT or BOUND.
- `xenos_app_fs_hold_did` counts a hold's present.
- `xenos_app_fs_hold_end` ends a hold with its why and gives the line's numbers.
- `xenos_app_fs_hold_game` records the game's present.

Times are microseconds of `nowMicroseconds()`, which wraps every 71 minutes, so only differences are used.

`test-app-fs.c` drives it with a simulated clock across that wrap (decision 114 (f)):
- No hold without a picture, when off, when not attached, when given up, or while the game closes.
- None before N ms. With N 1000 and T 20, the first hold at 1,000 ms, 20 presents every 1,000 ms to 20,000 ms, and the bound
  at 21,000 ms. The line reads 20 presents and 21,000 ms. The watchdog's end would come at 23 s.
- No second hold after the bound until the game presents. The game's present during a hold ends it at once (2 presents,
  2,500 ms).
- The attach's end during a hold ends it, and there is no hold when attached again until the game presents. No hold after
  the context's end.
- The extremes: N 250 with T 1 gives 4 presents and the bound at 1,250 ms. N 2500 with T 60 gives 24 presents and the bound
  at 62.5 s.

`test-app-conf.c` checks the conf words:
- default off and 20;
- `fshold 1000`, `fshold off`, `fsholdmax 5`;
- refused: 249, 2501, `fsholdmax` 0 and 61.

Host results: `test-app-fs` PASS, 4,221 checks. `test-app-conf` PASS.

## The integration in `xenos_gld_app_gpu.c` (written after gpusys's answer)

- **The presenter.** With `fshold` on and `present thread` on, the presenter waits with `pthread_cond_timedwait`, for N/4 ms
  while attached and without a timeout otherwise. At each wake without a handed frame it asks `xenos_app_fs_hold_next`.
- **A hold's present** takes the GLD's `lock` by `pthread_mutex_trylock` only. The rule "the presenter never takes `lock`"
  exists against a deadlock: the drawing thread holds `lock` while it waits in `presentIdle`, and a try never waits. When
  the try fails, the drawing thread is inside the GLD and the hold waits for the next wake.
  - Holding `lock`, it sets `presentBusy`, so `presentIdle` and the hand-over wait for it.
  - It checks `fsState == 1` and the picture, then calls `fullScreenFrame(picture, width, height)`: the same 2D copy and
    Present every frame uses.
  - It counts with `xenos_app_fs_hold_did`, clears `presentBusy`, and lets `lock` go.
- **Only with `present thread`.** Without it there is no thread to present while the game is in a load. `fshold` then logs
  "app fullscreen hold needs present thread" once and stays off.
- **The end of the attach.** `ended()` and `fsRelease()` call `xenos_app_fs_hold_end(..., XAF_HOLD_ENDED_ATTACH, ...)`,
  which writes the line if a hold ran.
- **Everything is off without `fshold`.** No timed wait, no try, no line: the scripts' and the plays' confs behave as r53h's.

## The kernel's part (gpusys's; the GPU thread writes none of it)

A hold is, to the kernel, an ordinary frame: a submission of the same 2D copy from the same GPU picture the last frame's
copy read, into the back buffer the last Present answered, then `kXenosGPUScreenPresent` with that copy's fence. The
questions to gpusys, decision 114 (e):

1. Is such a present accepted like any frame's, with the same source address as the present before it?
2. Does it count for the watchdog's 3 s as any present does?
3. Are there side effects: a count, a log line or a limit per client that repeated presents would reach in 20 s at 1 per
   second?

If the kernel answered no to 1 or 2, `fshold` cannot work without a kernel change, and that change is gpusys's.

## The demo rows (decision 114 (g)), to be written into the queue before their runs

From the records of rows 267 and 272:
- In a twice round the game draws on Apple's path between the demos: the menu while the `wait` runs, then the second demo's
  load (CL_InitCGame 16.4 to 19.2 s).
- Row 267 (`Q3_DEMO_TWICE` 1380, the first demo cut) shows the load alone as 18.6 s of Apple frames. Row 272 (2,900) shows
  66 s.
- The `wait` counts about 1.9 a frame: 1,380 over 727 frames in row 267, and 2,900 over about 1,525 frames in row 272.
- **Round 1, the hold.** fshold 1000, fsholdmax 60, no depthfree, `Q3_DEMO_TWICE` 2650: about 1,395 frames in all, so the
  gap should be 35 to 49 s. A hold covers up to 1 + 60 + 3 = 64 s. Its criteria:
  - 0 watchdog ends between the demos and one kernel attach in all;
  - the second result line;
  - one hold line, ended by the game (why 1);
  - the captures equal to row 272's byte for byte.
  - Void if the first demo's result line is missing.
- **Round 2, the guard.** fshold 1000, fsholdmax 20, `Q3_DEMO_TWICE` 2900, as row 272: a gap of about 66 s, longer than
  N + T + 3. The criteria:
  - one hold line ended by the bound (why 2) with 20 presents;
  - then the kernel's watchdog end, "no present for" about 3,000 ms, about 23 s after the first demo's last frame (the last hold present at about 20 s);
  - the GLD's "end seen on an apple frame", the game's windows back (the desktop comes back);
  - the second attach at the second demo, as in row 272.
- One change per build: r54 is `fshold` alone, on main's r53h.
