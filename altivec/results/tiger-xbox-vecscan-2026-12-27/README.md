# The 22 trapping forms in Tiger's code on the Xbox (2026-12-27)

The lead's job of 13:26 on 12-27, part 1, came after row 225: V4 failed 4 of 8, and text drawing was 94.5 times
slower with AltiVec visible. The question is which of the 22 forms that trap on the Xenon occur in Tiger's own code,
by library, form and function.

**These are static counts.** They count words in the files, not executions. A function that holds the 22 may never
run, or may run millions of times. `platform`'s per-form counters on the next boot with AltiVec on measure what runs.

## How it was read

The Xbox and the G5 were compared by MD5, so that Apple's binaries did not have to be copied. Clock times are from
`date`.

1. **The G5's Tiger volume** (`/Volumes/Macintosh HD Tiger`, Mac OS X 10.4.11 8S165), indexed 13:28 to 13:36 by
   `tools/machoindex.py`.
   - Folders: `System`, `usr`, `bin`, `sbin`, `Applications` and `Library`.
   - 292,726 files, of which 4,448 are Mach-O.
   - The 1,147 files under `/Library/Printers` were left out. That leaves 3,301 paths.
2. **On the Xbox** (Mac OS X 10.4.11 8S165 as well). Looks, with the desk free and `desk.sh status` run right
   before each.
   - 13:37:01 to 13:39:17: `md5 -r` of the same 3,301 paths. All 3,301 are there.
     - 3,298 have the G5's MD5.
     - 3 differ:

       | Path | G5 | Xbox |
       |---|---|---|
       | `.../ApplicationServices.framework/Versions/A/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics` | `09c8641c…` | `442f843a…` |
       | `.../OpenGL.framework/Versions/A/Libraries/libGLImage.dylib` | `39bbcda4…` | `90162e4f…` |
       | `.../OpenGL.framework/Versions/A/Resources/GLEngine.bundle/GLEngine` | `02f4a285…` | `c194524d…` |
   - 13:39:44 to 13:42:23: `find` of the files newer than `SystemVersion.plist` (2007-10-18) in the same folders,
     except `/Library/Printers`, caches and `/usr/share`.
     - 20,522 files. Of them, 2,921 are not in the G5's Mach-O list and are not data by their name.
     - Their magic check did not run: the lead claimed the desk for `r64` at 13:41, and the Xbox went down at 13:43.
3. **The scan, on the G5**, by `tools/vecscan.py`.
   - The run: `--files` with the 3,301 paths, `--noclosure`, `--code-only`, ppc slices, at `nice 10`. It ran
     14:02:14 to 14:10:06, 472 s.
   - 3,293 of the 3,301 files have a ppc slice. The other 8 are:
     - 2 `libgcc_s_ppc64` (ppc64 only);
     - 6 `mp2decvbin1` to `3` in `AppleAltiVecDVDDriver` and `AppleVADriver` (CPU type 0xff).
   - The tables were made by `tools/forms22-summary.py` on the host.

## Files

| File | What |
|---|---|
| `summary.md` | The tables. 1a to 1c: per file (system, Apple's applications and `/Library`, other makers'), with the forms. 2: per form. 3: the areas the lead named, with each file's top functions. 4: files with a G4 or G5 slice (none). |
| `files.tsv` | One line per file and ppc slice, as `vecscan.py` writes it. The columns are in its head comment. |
| `forms22.tsv` | Per file, slice and function: the words of each of the 22. A function is the symbol before the word; `(none)` is a stripped file. |

Nothing here holds instruction text or a disassembly. The lists are on the G5 in `~/osx360-build/altivec/vecscan/x27/`.

## Criteria (written at 13:44 and 14:00, before the runs; altivec/LOG.md)

| | Result |
|---|---|
| X1 | **PASS.** Without the new options, `vecscan.py` again gives the 12-12 Tiger run (`tiger2`) byte for byte in `files.tsv`, `funcs.tsv`, `mnemonics.tsv`, `list.tsv` and `missing.txt`. |
| X2 | **PASS** on the first scan (13:46 to 13:54): 19,087 words of the 22 in each table, 0 functions and 0 file-form pairs differing. |
| X3 | **FAIL as written, 2 of 3.** XUL and iDVD equal `otool -tv` form by form. QuickTimeComponents had 2,251 against `otool`'s 2,131. The 120 more sat in its `__TEXT,__const`, which has the flag 0x400 (some instructions), after data symbols (`_sJPEGyuvrgbTables`, `_yuvs_y_bias`, zlib's `_lenfix` and others): data, not code. |
| X1c | **PASS.** The scanner without `--code-only` again gives `tiger2` byte for byte. |
| X2c | **PASS** on the corrected scan: 18,967 in each table, 0 differing. |
| X3c | **PASS.** QuickTimeComponents 2,131, XUL 2,183, iDVD 1,200, CoreGraphics 465 and ATS 43 equal `otool`'s lines form by form: `-tv`, plus `-v -s __TEXT __textcoal_nt` where that section exists. |
| X3d | **PASS.** 18,967 = 19,087 - 120. Of the 3,301 files, only QuickTimeComponents changed (359 AltiVec words not counted any more, 120 of them of the 22). |
| X4 | **Done 15:19 to 15:21, looks on the `ram1` boot of 14:15:30** (see "X4" below). The 3 files that differ count the same as the G5's in the 22 forms. 81 of the 2,921 candidates are Mach-O. |

## The result in short

- **46 files hold 18,967 words of the 22:**
  - Tiger's system: 33 files, 12,512 words.
  - Apple's applications and `/Library`: 9 files, 4,258 words (iDVD, iMovie HD, GarageBand, Flash Player, the
    Intermediate Codec).
  - Other makers': 4 files, 2,197 words (Aquafox).
- **No file of the 3,301 has a G4 or G5 slice** (subtype 10, 11 or 100), so Tiger's dyld has no G4 slice to choose.
  Among the files on the Xbox only, one has: Toast Titanium's main program (see "X4").
- **Text and drawing.**
  - CoreGraphics: 465 words in 19 functions. They are `_layer_blit_stack_scanline_altivec` 202 (vmhraddshs 167,
    vmhaddshs 35), `_vecCGSColorMaskCopyARGB8888` 68 (vmuleub, vmuloub), `_vecCGSScanConvolveAndIntegrate` 43
    (vmsumshs 30, vsumsws 12, vmuloub 1), `_vecDownsampleV` 32, and 15 more.
  - ATS and ATSServer each hold the same `vecCGSScanConvolveAndIntegrate`, 43 words, and nothing else of the 22.
    The name suggests the antialiasing of glyphs [i, not read].
  - ImageIO: libJPEG 154, libRaw 485. ColorSync 48.
  - 0 words of the 22: QD (QuickDraw), HIToolbox, HIServices, AppKit, WindowServer, libRIP, libCGATS, libCSync.
- **The Dock and the composite.** The Dock itself 0. QuartzCore 188 (vmulouh only, in 30 sampling functions). Preview,
  TextEdit and QuickTime Player themselves 0.
- **QuickTime.**
  - QuickTimeComponents 2,131 in 209 functions: H.264 (`JVTLib_*`), motion compensation, IDCT, pixel conversions.
  - QuickTime.framework 124 (the `icm_*_vec` colour conversions, vmhraddshs only).
  - The H.264 decoder's AltiVec part 875, Pixlet 964, ProRes 750.
  - The MPEG-4, 3GPP and Importers components 133 each.
  - AppleVADriver and its G5 copy 800 each; AppleAltiVecDVDDriver 142; SoundManagerComponents 73.
- **Accelerate.** vImage 857 in 31 functions (`vConvolve_Planar8` 144, vmsumshm); libvMisc 151; libvDSP 34; libBLAS
  and libLAPACK 0.
- **The forms with the most words** (system and Apple's applications): vmhraddshs 3,890, vmladduhm 2,583, vsum4ubs
  1,487, vsumsws 1,072, vmhaddshs 1,014. The least: vmulesb and vmulosb, 1 each.

## X4 (2026-12-27 15:19:17 to 15:21:20, looks only, the lead's word of 15:16)

**The state:** the test entry `ram1` (the default's drivers `XL3S.MKE` with the firmware `RAM1.ELF`), its boot of
14:15:30. Three processors; `hw.vectorunit` 0, `hw.cpusubtype` 100, `hw.cputype` 18, `hw.memsize` 383,778,816. The
screen saver was running. Nothing was timed.

- **`hw.cpusubtype` is 100**, read with `sysctl`.
- **The 3 files that differ are copied into the G5 folder** and compared with the G5's word by word. Every differing
  word is a `dcbz` or `dcbzl` with its primary opcode set to 0, the form XenonPE's patcher writes:

  | File | Differing words | Where | 22 forms, G5 / Xbox |
  | --- | --- | --- | --- |
  | CoreGraphics | 35 | `__TEXT,__text` | 465 / 465 |
  | libGLImage | 4 | `__TEXT,__textcoal_nt` | 0 / 0 |
  | GLEngine | 10 | `__TEXT,__const` | 0 / 0 |

  - So the counts of section 1 hold for the Xbox's copies too.
  - **They are not on the disk (re-read 15:45 on `r64`, the lead's test):**
    - CoreGraphics' MD5 was `442f843a` at 13:37, `b6e20b03` at 15:19 (35 rewritten words), and `442f843a` again
      at 15:45, with 41 rewritten words: the 35 plus 6.
    - The same MD5 means the same bytes, so the count fell from 41 to 35 across a restart. That cannot happen if the
      rewrites were on the disk. The reads see the running boot's patched pages through the page cache, as
      `platform` reads XenonPE's `wrapPmapEnter` (`ml_phys_write`, no mapping, the page never dirtied).
    - libGLImage and GLEngine read the same at all three times.
    - The control, QuickTimeH264.altivec (13 `dcbz` words, not loaded with `hw.vectorunit` 0), has the G5's MD5.
    - My first reading ("the rewrites reach the disk", told `platform` at 15:25) is withdrawn; `platform`'s notes
      15:46.
- **The 2,921 candidates:** 81 are Mach-O (85.5 MB). All are copied into the G5 folder and counted with `otool`, as
  in X3c:
  - 47 are the project's own (the `Xenos*` plugins and GL bundles in `/System/Library/Extensions`, and the kexts in
    `/Library/OSX360Dev`). They have no vector words.
  - 33 are Toast 8 Titanium (Roxio). `Toast Video Player` has 1,793 words of the 22.
  - 1 is Roxio's `TDIXController.kext`.
  - **Toast Titanium's main program is `i386` and `ppc7400` only** (no `ppc` slice). By section 8 of the AltiVec
    document, XenonPlatform's `wrapGradeBinary` refuses it at exec on this Xbox [i: read in the source, not run].
- **A tool fault, fixed:** `tools/machoindex.py`'s magic constants were bare hex numbers above `sys.maxint`.
  - On Tiger's Python 2.3 these are negative, so no file matched: the first run on the Xbox reported 0 of 2,921.
  - With the `L` suffix the check finds 81. On the G5's Python 2.5 both versions find the same (39 in `/bin`), so
    the G5 index of 13:28 is unaffected.

## Open

- Nothing of X4. A static count is still not an execution count: per-form counters on a boot with AltiVec on
  are `platform`'s.
