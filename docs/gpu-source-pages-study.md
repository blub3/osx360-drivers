# E-07 design study: WindowServer's pictures without the hash or the copy

Decision 28 (the lead, 2026-12-11 10:08). This is a host-lane study only: no kernel code yet. Written by the `gpu` thread on
2026-12-11.

Marks: [V] measured on the Xbox; [S] read in a named source; [I] inferred from those; [U] not known.

**About the name.** Decision 27 (b) and the plan log of 08:50 call this "E-06". That was my mistake. The roadmap's E-06 is
"Memory export" (a shader writing linear memory), which is something else. This study is roadmap task **E-07**. By
decision 30 (the lead, 2026-12-11) its first step waits until level 2 passes.

## 1. What it would gain, from the measurements

The source is queue 49's run 2: cap 1.5M, 2026-12-11 08:32 to 08:50, `gpu-work/scenes-part`, display log
`xenos-display.4285.log`.

**An 800 x 600 window move in window-bench** (397 taken updates of 480k to 560k pixels; medians):

| Part | ms |
| --- | --- |
| Staged before the paced wait | 11.7 |
| — of which the hash | 8.7 |
| — of which the write | 0.6 |
| Drawing into the private surface, the paced wait, the submit | 13.0 |
| Drawn after the wait | 2.4 |
| **GPU path, total** | **27.0** |

- The move takes 57.0 ms of wall time. On the software path it took 30.1 ms (run 1, where these sizes were refused).
- WindowServer's CPU per move was 47.0 ms on the GPU path against 28.1 ms on the software path. [V]
- The same table for 1200 x 900: staged 23.7 ms (hash 19.2), wait and rest 18.8, drawn 2.2. [V]

**The scenes and the bench together:** the texlog line gives 115,140 uses of an unchanged source at the same revision,
with 3,726.7 MiB hashed. [V]
- At the Xenon's measured 6.40 ms per MiB (`hash-speed`, queue 36) that is 23.9 s. [I]
- The run's whole hash time was 24.5 s of 55.5 s staging. [V]
- **So almost all of the hash time goes to proving that a source did not change.** At the 300k cap (run 1) it was
  1,913.0 MiB, about 12.2 s of 33.6 s staging. [V, I]

**What this means for level 1.**
- Without the hash, the 800 x 600 move would cost about 57.0 − 8.7 + (the cost of the new check, item 7.3) ≈ 49 ms. [I]
- With no staging at all (route B, section 3) it would be about 57.0 − 11.7 + (the cost of the pieces) ≈ 46 ms. [I]
- **Neither reaches level 1's 33 ms.** WindowServer's own work and the rest of the GPU path stay. The 13.0 ms holds three parts, and only their sum is logged per update: the GPU's drawing into the private surface (about 4.6 ms at the measured 8.8 ns per pixel), the paced wait (about 6.5 ms on average for rows 354 to 990, if the beam's position is uniform over 1,125 lines), and the submit (about 2 ms, the remainder) [I]. The run's average wait over all updates was 8.4 ms [V].
- So the cap (queue 51) remains the answer for level 1's window move. This study is about CPU time and the share beyond
  the cap. It does not replace the cap.

## 2. What is known already about the sources

- **The texture's revision is no change signal.** GLEngine's level-0 revision does not move when WindowServer changes a
  client-storage picture: 42,765 of 224,260 uses changed at the same revision (run 2, texlog). [V] So the 12-07 idea of
  following `gldModifyTexture` is closed.
- **Source addresses are not page aligned.** The texlog lines name pictures at `0x01062600` (run 2) and `0xb0e0fc00`
  (run 1). [V]
- **What the GPU accepts as a linear source.** The base must be 4 KiB aligned and a row a multiple of 256 bytes
  (`libxenos/xenos_2d.h`, lines 29 to 32, measured on the hardware in step 2.5). So no WindowServer picture can be
  used as one texture in place. [S, I]
- **Where GLEngine keeps the address and row of each level.** The level record at `+0xd4 + 0x18 k`: client storage bit,
  row in pixels with padding, picture address (`docs/gpu-tiger-gl-stack.md`, run g05r). [V]

## 3. Two routes

- **Route A: know that a source is unchanged without hashing it.**
  - The kernel watches the physical pages under each cached source through their change ("C") bits.
  - The GLD asks per use whether any page changed since the source's last staging. If none did, the hash is skipped and
    the cached copy is used as today.
  - The copy into GPU memory stays.
  - It removes the 23.9 s above. Most of what route B would gain in moves comes from this too: the hash is 8.7 of the
    11.7 ms staged.
- **Route B: the GPU reads the pages in place.**
  - The kernel wires the source's pages. The GLD draws each row of the source as one or two pieces, each from a texture
    whose base is the page's start.
  - No hash and no copy.
  - It needs the command checker to accept reads from those wired pages. That is a loosening the owner must decide.

Route A is the smaller, safer step and comes first. Route B is described so that its unknowns can be measured along the
way.

## 4. What Tiger's kernel offers [S]

The source is xnu-792.24.17, Tiger 10.4.11's kernel: `github.com/apple-oss-distributions/xnu`, tag `xnu-792.24.17`. The
local copy is in `gpu-work/web/xnu-792.24.17`, read only and never run.

| Need | Interface | Where |
| --- | --- | --- |
| Describe a range of the calling task | `IOMemoryDescriptor::withAddress(vm_address_t, IOByteCount, IODirection, task_t)` | `iokit/Kernel/IOMemoryDescriptor.cpp` 325 to 340 |
| Wire it | `prepare()` → `wireVirtual()` → `memory_object_iopl_request` with `UPL_SET_IO_WIRE` | same file, 1651 to 1667 and 1438 to 1540 |
| Unwire it | `complete()`; prepare and complete must come in pairs | same file, 1677 on |
| Physical pages | `getPhysicalSegment(offset, &length)` | same file, 1041 on |
| Test a page's change bit (all its mappings) | `pmap_is_modified(ppnum_t)` → `mapping_tst_mod` → `hw_walk_phys(..., hwpMergePTE)` | `osfmk/ppc/pmap.c` 1493; `osfmk/ppc/mappings.c` 626 to 639 |
| Clear it | `pmap_clear_modify(ppnum_t)` → `mapping_clr_mod` → `hw_walk_phys(..., hwpPurgePTE)` | `pmap.c` 1480; `mappings.c` 534 to 547 |
| Set it again | `mapping_set_mod(ppnum_t)`; `pmap_modify_pages(pmap, s, e)` for a range | `mappings.c` 556 on; `pmap.c` 1428 on |
| Physical page of a virtual address | `pmap_find_phys(pmap, va)` | `pmap.c` 1235 |

Points from the source:
- **`getPhysicalSegment` panics** ("IOGMD: not wired for getPhysicalSegment()") on a virtual descriptor that is not
  prepared (line 1086). Prepare always comes first.
- **A descriptor for reading by a device** (`kIODirectionOut`) wires with `UPL_COPYOUT_FROM` (line 1471). [I] If a page
  is copy-on-write, the task's next write gets a new page, and the wired page goes stale. So a source must be wired with
  `kIODirectionInOut`, which resolves copy-on-write first, and checked against `pmap_find_phys` while watched.
- **The test and the clear cover every mapping of the physical page** (`hw_walk_phys` over the physent's mapping list).
  So an application's write through its own mapping of a shared backing store counts as well. [S, I]
- **Clearing purges the page's hash-table entries** (`hwpPurgePTE`), so the next access by any task refaults. [S] The
  test merges without a purge (`hwpMergePTE`). [S] So the GLD must clear only pages whose bit was set. Otherwise every
  watched page costs a fault on its next touch.

**Imports.**
- None of `withAddress(…, task_t)`, `pmap_is_modified`, `pmap_clear_modify`, `mapping_set_mod` or `pmap_find_phys` is
  in the boot set (`tools/gpu/main6-boot-imports.txt`, 1,419 symbols). The set has `_current_task`, `_kernel_pmap`,
  `_pmap_extract` and `IOMemoryMap::getPhysicalAddress`. [S]
- So under the kernel rule a kext in the boot mkext must resolve them at runtime.
- XenonPlatform can resolve symbols only before the kernel linker's jettison (`XenonPE_Patcher.cpp` 540 to 575, as for
  `_copyin` and `_copyout`).
- So level 2 needs XenonPlatform to resolve them at boot and hand them on. That is a change to a file outside my folders.
- A kext loaded by hand from a folder (not the mkext) for a test is a different case: whether Tiger's `kextload` links
  it against these symbols is [U] (section 7.1).

## 5. The work

**Route A, kernel** (later inside XenosGPU; first as a test kext of its own, section 6):
- One user-client method per action:
  - **watch:** take a range of the calling task, at most 64 MiB in all per client. Wire it with `kIODirectionInOut`,
    record its physical pages, and give each page a generation counter.
  - **poll:** for each page of a range, test its bit. If set: clear it and add 1 to the page's generation. Return the
    generations.
  - **unwatch:** before `complete()`, set the change bit again on every page this client ever cleared
    (`mapping_set_mod`), so Tiger's pageout never takes a written page for clean (section 8, risk 1).
- `clientDied` and `stop` do the same as unwatch.
- Generations per page, not per source: two sources can share a page, and one source's clear must not hide a change
  from the other. A source is unchanged when every page under it has the generation it had at its last staging.
- Order on a use: poll (which clears) first, then stage. A write after the clear sets the bit again and is seen next time.

**Route A, GLD:**
- A limits word (`pages`), off by default.
- The texture cache registers each client-storage source's range on its first staging, and unregisters on eviction,
  `gldDeleteTexture` and the end of the client.
- Per use, a poll replaces the hash when every page's generation is unchanged. Otherwise the hash runs as today, so
  "part" bands and the write work as now.
- **A check mode** (`pages check`) runs both and counts:
  - "hash changed, pages unchanged": must be 0;
  - "hash unchanged, pages changed": cost only.

**Route B, in addition:**
- Each row of a source is cut at page boundaries into at most two pieces. Each piece is drawn from a 1-row texture of
  1,024 texels whose base is the page start, with the texture coordinates offset. That gives about 600 to 1,100 pieces
  for an 800 x 600 window.
- Only one-to-one copies; stretched or filtered uses stay staged.
- The command checker must accept texture fetches from pages the same client has watched (the owner's decision).
- The CPU's cache:
  - if the GPU does not see data still in the CPU's L2 [U], WindowServer flushes the source lines (`dcbst`) before the
    submit, which is about 15,000 lines for an 800 x 600 picture;
  - the pages must stay wired while any submitted batch reads them.

## 6. First step: one console run, no restart, no stick change

**What runs.**
- A test kext `XenosPageWatch` with only route A's three methods. It is loaded by hand from the `gpu` folder on the
  Xbox and refuses to start unless its Info.plist key `XenosPageWatchOn` is true.
- A test program `page-watch-test`:
  - It takes 16 MiB of shared anonymous memory (`mmap` `MAP_SHARED | MAP_ANON`), forks, and so has two mappings of the
    same pages: the child plays the application and the parent plays WindowServer.
  - Over 2,000 rounds it writes random words into a random set of 0 to 64 pages, through either mapping. It then
    polls, and compares the pages reported changed with the pages written.
  - It times a poll of 470 pages (an 800 x 600 window) with none and with all changed, and the first write to a page
    after its clear against a second write.
  - Then it unwatches. A second pass is killed with `kill -9` while watching.
- XenosGPU is not loaded. Nothing goes into `/System/Library/Extensions`.

**Criteria** (written before any build; to be copied into the plan log's entry for the run):

1. **No missed change:** over all 2,000 rounds and both mappings, every written page is reported changed: 0 missed.
   Any miss closes route A as built.
2. **Seen through the other mapping:** writes by the child alone are reported, with 0 missed (part of 1, counted apart).
3. **Cost:**
   - a poll of 470 unchanged pages, median at most 1.0 ms (the hash of the same picture is 8.7 ms);
   - with all 470 changed, at most 3.0 ms;
   - the first write after a clear, median at most 10 us more than a second write.
4. **Memory back:**
   - "Pages wired down" (`vm_stat`) after unwatch within 4 pages of the value before the watch;
   - the same after the `kill -9` pass (`clientDied`);
   - the kext unloads (`kextunload` exit 0).
5. **Paging safety:** after unwatch, the kext reads every page it had cleared as modified again. The count equals the
   number cleared.
6. **The machine:** one processor, no panic.log, no hang, `xbox-health.sh --no-gpu-suite` PASS after the run.
7. **Rules, before the load:**
   - G5 build from clean, 0 new warnings;
   - no 64-bit division (no `__udivdi3`, `__divdi3`, `__umoddi3` or `__moddi3` in the binary);
   - Tiger's no-load link check (`kextload -n -t -z`, then `-n -z -s` with an address) passes and lists 0 undefined
     symbols;
   - the program's own host test of the generation logic passes.

**The slot.** About 10 minutes. It needs a claim and no restart, and nobody needs to watch. It could be the last thing
on queue 51's boot, after the scene run and its health check, or a slot of its own. The lead decides. If criterion 7's
link check fails, the run does not happen, and section 7.1 decides the way on.

**After a pass (step 2, later):** the GLD word `pages check` in one scene run with b22 and the hand-loaded kext.
- Criterion: 0 "hash changed, pages unchanged" over the whole run.
- Recorded: what it would have saved, from the hash time of the uses where pages and hash agree on "unchanged".
- Only then `pages` without check, and the move of the methods into XenosGPU.

## 7. What I do not know, and how to find out

1. **Whether `kextload` links a hand-loaded kext against kernel symbols outside the boot set.** Tiger's no-load link
   check answers it, as for XFS1.MKE on 12-07. If not, the first step needs XenonPlatform's resolver, which means a new
   mkext and a sitting.
2. **Whether the Xenon sets the change bit in hardware.** The PowerPC architecture lets an implementation update the
   reference and change bits in hardware or leave them to software; Tiger's pmap relies on hardware updates. Criterion 1
   tests it directly. A wrong answer would also mean Tiger's own paging is at risk on this machine. That is a finding
   for `platform`.
3. **Who else clears change bits in Tiger's VM.** Of the saved files only `vm_fault.c` 1485 calls
   `pmap_clear_modify`, inside `#if 0`. To read at the same tag: `osfmk/vm/vm_pageout.c`, `vm_object.c`,
   `vm_resident.c`, `osfmk/ppc/hw_vm.s` (what `hwpMergePTE` does), and `bsd/vm/vm_unix.c`. This is public source,
   reading only. Wired pages are not on the paging queues, so the pageout daemon should not touch them [I]; the reading
   confirms or refutes that.
   **First reading, 2026-12-11 10:19.** The four files `vm_pageout.c`, `vm_object.c`, `vm_resident.c` and
   `bsd/vm/vm_unix.c` were fetched at the tag, nothing saved, and read only in their first 40 KB each. The rest is open.
   - What the read text shows:
     - `pmap_clear_modify` is called only on pages being cleaned or copied for pageout: `vm_pageout_setup`,
       `vm_pageclean_setup`, `vm_pageclean_copy`, `vm_pageout_initialize_page` and `vm_pageout_object_terminate`.
       In `vm_pageout_setup` and `vm_pageout_initialize_page` the page is wired right after the call.
     - `vm_pageout_cluster` asserts that its page has `wire_count == 0`.
     - The pageout scan learns "dirty" from `pmap_get_refmod` and `pmap_disconnect`.
     - `vm_unix.c` clears nothing.
   - Still unread:
     - the rest of `vm_pageout_scan`;
     - `vm_object_page_clean` and `vm_object_deactivate_pages`;
     - **the UPL commit path (`upl_commit`, `upl_commit_range` with `UPL_CLEAR_DIRTY`)**. This is the path
       `IOGeneralMemoryDescriptor::complete()` takes, so it decides whether unwiring clears the change bit itself.
   - Until then, the set-again rule of section 5 stays as the safety.
4. **Whether WindowServer's sources are the applications' shared backing stores or WindowServer's own copies.** It does
   not change route A's correctness (the check mode measures that), but it decides how often pages are written. Step 2
   records the pages per source and how often they change.
5. **The row bytes and alignment of the real sources.** These decide the piece count in route B. A GLD log word that
   records each client-storage source's address modulo 4 KiB and its row length, in step 2's run, answers it.
6. **Whether the GPU sees data still in the CPU's L2** (route B only). This needs a GPU read of a watched page right
   after a CPU write without a flush, with the checker allowing it. That is the owner's decision; not before route A
   has passed.
7. **The cost of a poll and of the refault on the Xenon.** Criterion 3 measures it. The G5 can run the same program as
   a reference for the logic, not for the numbers.

## 8. Risks

1. **Paging data loss (high harm, prevented by design).** Clearing a change bit hides a write from Tiger's pageout: a
   page it then takes for clean could be dropped without being written to swap.
   - While watched, the page is wired, so pageout does not take it [I, section 7.3].
   - On unwatch, every page we cleared gets its change bit set again before `complete()`.
   - Criterion 5 checks this.
2. **A missed change shows a stale window (correctness).** Possible causes:
   - copy-on-write behind our wired page (avoided by `kIODirectionInOut` and the `pmap_find_phys` check);
   - another clearer in the VM (7.3);
   - a Xenon without hardware C updates (7.2).
   Criterion 1 and step 2's check mode measure it before any use without the hash.
3. **The lock around `tlbie`.** Clearing purges page-table entries under the lock at physical 0x5180, the lock that
   `platform` found held by PIR 0 in the three-processor hang (CLAUDE.md, section 12). With one processor this is only
   cost. With more than one it adds traffic on that lock, so route A stays one-processor until `platform`'s finding is
   closed.
4. **Wired memory.** Watching wires WindowServer's sources on top of the 48 MiB cache. A cap of 64 MiB per client keeps
   it bounded; past the cap the hash is used. Tiger has 272 MiB. Step 2 records the wired total.
5. **A client that never unwatches.** Wired pages would stay wired, and `vm_map_delete` on a wired range waits. So:
   `clientDied` releases everything (criterion 4's `kill -9` pass); the GLD unwatches on `gldDeleteTexture`; and the
   kext refuses watches beyond the cap.
6. **New kernel symbols at boot (level 2).** They must be resolved by XenonPlatform at boot (section 4). That is a
   change in a file of another owner (`shared:` commit) and a new mkext.
7. **Route B only: the checker.** Reads from user pages widen what the GPU may read. Each piece must be inside a
   watched, wired page of the same client. The owner decides.

## 9. Proposal

1. Build the first step (section 6): the test kext and the program, a host test of the generation logic, a G5 build.
   About half a day of host work, and no change to XenosGPU, the GLD or the stick.
2. Then one console run as in section 6, inside a claim.
3. Read the five files of section 7.3 before the run, and add what they show to this study.
4. Route B waits for route A's step 2 and the owner's decision on the checker.
