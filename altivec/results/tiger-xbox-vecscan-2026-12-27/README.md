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
| X4 | **Open.** The 3,298 equal files were read on the G5. The 3 that differ were counted from the G5's version. Whether their code sections equal the Xbox's is not read (see below), and the 2,921 candidates are not checked. |

## The result in short

- **46 files hold 18,967 words of the 22:**
  - Tiger's system: 33 files, 12,512 words.
  - Apple's applications and `/Library`: 9 files, 4,258 words (iDVD, iMovie HD, GarageBand, Flash Player, the
    Intermediate Codec).
  - Other makers': 4 files, 2,197 words (Aquafox).
- **No file has a G4 or G5 slice** (subtype 10, 11 or 100), so Tiger's dyld has no G4 slice to choose.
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

## Open

- **The 3 files that differ** (CoreGraphics, libGLImage, GLEngine). Two checks on the next free desk, both looks:
  - their code sections' MD5 on the Xbox against the G5's;
  - if they differ, a copy into the G5 folder for a scan of its own.
  Until then their counts are the G5's version's. Why they differ is not known. No note of another thread names a
  change to them.
- **The 2,921 candidates:** the magic check, then any Mach-O among them scanned the same way.
