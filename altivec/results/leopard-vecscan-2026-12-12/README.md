# AltiVec words in the G5's own Leopard and Tiger (2026-12-12)

The task came from the lead at 13:38 and was done on the host lane, on the G5 only. It is for queue 65, the first
Leopard try with `LEO1.ELF`, which hides AltiVec. The files were read in place on the G5:

- `/`: Mac OS X 10.5.8, 9L31a.
- `/Volumes/Macintosh HD Tiger`: Mac OS X 10.4.11, 8S165.

Nothing was copied off the G5, and no disassembly is stored. The files here hold only counts, file names and symbol names.
The full per-function lists are on the G5, in `~/osx360-build/altivec/vecscan/{leo,tiger}/funcs.tsv`.

`tools/vecscan.py` made the counts, run on the G5 with `python -E`. `tools/vecscan-summary.py` made the tables, on this
PC. The head comments of both scripts give the decoding rules and the classes. Runs, by the G5's clock:

- Leopard: 13:50:56 to about 13:53:46 (170 s).
- Tiger: right after, finished 13:54:47 (54 s).
- Load: about 1.5 to 2 (the `gpu` thread was building); both scans ran at `nice 10`.

## Files

| File | What |
|---|---|
| `list-leopard.tsv`, `list-tiger.tsv` | The files read, and why each is on the list. The list holds the start list of `vecscan.py`, the programs of the launchd jobs in `System/Library/LaunchDaemons` and `LaunchAgents` that start at load, and every library these load, closed over the libraries too. |
| `files-leopard.tsv`, `files-tiger.tsv` | One line per file and slice (`ppc`, `ppc64`). Columns: instruction words; AltiVec words; of the 35 forms of AV-4's emulator; of the 22 forms that trap on the Xenon; stream instructions; VRSAVE moves; capability reads; `hw.optional.altivec`/`hw.vectorunit` strings; moves (`lvx`, `lvxl`, `stvx`, `stvxl`, and `vxor`/`vor` with vA = vB). |
| `funcs-leopard.tsv`, `funcs-tiger.tsv` | Per file: the functions with a capability read, the 40 with the most AltiVec words, and the 40 with the most of the 22 forms. A function is the symbol before the word. A stripped executable shows `(none)`. |
| `summary-leopard.md`, `summary-tiger.md` | One table line per file (ppc slice) with the function classes. The Leopard table has a column for the Tiger count of the same path. |

## Pass criteria

The criteria were written at 13:46, before the counted runs.

| | Result |
|---|---|
| S1 | **Pass.** For `libSystem.B.dylib`, `otool -tv`'s lines whose mnemonic is one of the 175 forms number 290 (ppc) and 406 (ppc64). The scanner counts 290 and 406. For `launchd`, `otool -tv` gives 10 and the scanner gives 10. |
| S2 | **Pass.** The planted object was assembled on the G5 from `tools/vecscan-plant.s` (`as -arch ppc7400`) and gives 50 words. The scanner reports exactly what was put in: 45 AltiVec words, 35 of the set, 22 of the trapping forms, 6 stream words, 2 VRSAVE moves, 1 capability read with its test, and 4 moves. |
| S3 | **Pass.** Every program of the start list was found, except `/usr/libexec/UserEventAgent`, which this system does not have at that path. On Tiger, `/usr/sbin/pboard` is also absent. `ntpd-wrapper` and `security-checksystem` are scripts, not Mach-O files. |

## The disk for the try

All 209 entries of the Leopard list were compared with `/Volumes/xBox Leopard` on the G5 by MD5.

- 207 are byte-identical.
- 2 are absent there: `/usr/libexec/UserEventAgent` (absent on `/` too) and `distcclaunchdconfig` (Xcode's distcc job on
  the G5).

So these counts are also the counts of that disk, except for that one job.
