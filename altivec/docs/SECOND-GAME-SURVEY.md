# The second game on the Xbox: the static survey

Thread `altivec`, 2026-12-26 from 22:29 to 22:54 by `date` (a restart of this computer at 22:42 between), on the
lead's order of 22:27. Host lane, G5 only:

- The game was not started, nothing in its folder was changed, and nothing of it left the G5.
- Its data files were not opened. Only the application bundle was read.
- The disassembly, the string dump and the scan's raw output stay in a folder of their own under `~/osx360-build/altivec/` on the G5
  and are not committed.
- This page has counts, names of public interfaces (Gestalt selectors, sysctl names, OpenGL, AGL and extension
  names) and conclusions, not the game's text or code.

Each statement carries its source:
- **read**: seen in the file today;
- **records**: this thread's earlier measurements;
- **inferred**: follows from what was read, not run;
- **guess**: a guess.

## In short

1. **The processor is no obstacle.**
   - The game's own code holds none of the 22 forms that trap on the Xenon.
   - Its only vector code is a save and restore in the C++ runtime, which runs only if `sysctl hw.vectorunit`
     answers non-zero. The default answers 0 (records).
   - Tiger's libraries take their scalar paths too. On the default nothing would trap and the emulator is not
     involved (inferred).
2. **Programmable shading is used, not demanded.**
   - The renderer uses ARB vertex programs and the vendors' fragment paths when they are present: NVIDIA's
     register combiners and ATI's text fragment shader.
   - It has named paths without shaders. No launcher check tests the graphics card (read; the fallback's effects
     are inferred from names).
3. **The game's papers are not installed.** There is no ReadMe or manual, so the requirements below are the ones
   coded in the launcher (read):
   - system 10.2.0 or later;
   - QuickTime 4.0 and Sound Manager 3.4 or later;
   - a 500 MHz processor test that, in this file, never fails.
4. **Memory is the open risk.** The game sets no RAM minimum and never asks for the video memory size. Tiger has
   272 MiB on the console (records). The disk needs 4.3 GB.

## 1. What the program is

**The bundle (read):**
- the game's application bundle, 7.1 MB, inside a folder of 4.3 GB.
- `Info.plist`: version 1.03, identifier `com.aspyr.<short name>`, `LSRequiresCarbon` true.
- No `LSMinimumSystemVersion` and no memory keys.
- Whether this executable is byte-identical to the publisher's 1.03 was not checked.

| File | Kind (read) | Size |
|---|---|---:|
| `Contents/MacOS/<the game>` | Mach-O executable, `ppc` only (cputype 18, subtype 0: any PowerPC) | 5,507,392 |
| `Contents/MacOS/libBinkMachO.dylib` | Mach-O library, `ppc` (Bink video) | 257,636 |
| `Resources/Miles Carbon Library` | PEF (CFM) code fragment, Miles Sound System | 493,468 |
| `Resources/Miles 3D Software.m3d` | PEF code fragment | 23,521 |
| `Resources/Miles DSP.flt` | PEF code fragment | 55,354 |
| `Resources/Miles MP3 Decoder.asi` | PEF code fragment | 71,405 |

**The executable (read):**
- It is not stripped: 10,348 text symbols and 633 imports.
- Its segments are about 4.1 MB of code, 1.2 MB of data and 0.9 MB of link information (6.1 MB in all).
- Its C++ runtime is CodeWarrior's (inferred from the runtime's names, for example `__throw_vec`).

**What it links (`otool -L`, read):** Carbon, libSystem, AGL, DrawSprocket, OpenGL, ApplicationServices, QuickTime
and IOKit, plus the bundle's Bink library. The Bink library links libSystem and Carbon.
- Each of these exists on the G5's Tiger 10.4.11 volume (read).
- DrawSprocket is linked, but none of its functions is imported (read).

**The requirements the game states.** No ReadMe, manual or requirements file is installed, only the publisher's
licence text in three languages (read, by file names in the whole folder). So the lead's "about a 1 GHz G4 and a
graphics card with programmable shading" cannot be confirmed from the game's papers.

The launcher's message table (`ASLCore.strings`) has failure messages for these checks (read, paraphrased):
- processor type, processor speed in MHz, free disk space and system version;
- CarbonLib, Sound Manager and QuickTime versions;
- memory running low;
- a display check that refers to the ReadMe.

The values come from the code, `ASL::CheckConfig` (read from the disassembly):

| Check | How it asks | Minimum in the code | In this file |
|---|---|---|---|
| Processor type | Gestalt `'cput'` | compared with 0x103 | the result is not used: an unconditional branch follows, so it never fails |
| Processor speed | Gestalt `'mclk'` (MHz); if that fails, `'pclk'` (Hz, divided to MHz) | 500 MHz | the test is jumped over by an unconditional branch, so it never fails |
| System version | Gestalt `'sysv'` | 0x1020: Mac OS X 10.2.0 | active |
| Physical and logical RAM | Gestalt `'ram '`, `'lram'` | none: read and stored | no test |
| Sound Manager | `SndSoundManagerVersion` | 3.4 | active |
| QuickTime | Gestalt `'qtim'` | 4.0 | active |
| QuickTime parts | `FindNextComponent` | a sound decompressor (`'sdec'`, subtype beginning ".m", likely MP3) and a graphics importer (`'grip'`, subtype beginning "JP", likely JPEG) | active |
| Free disk space | `PBHGetVInfoSync` | compared with 0x100000 (the unit is not decoded) | active |

- A compare followed by an unconditional branch looks like a patched branch. If so, the original's processor
  minimum is 500 MHz (inferred).
- The Xbox passes either way: Tiger reports 3,200 MHz (`hw.cpufrequency`, records 2026-12-14). Its answer to
  `'cput'` was not measured.
- No check reads the graphics card: no video-memory query, no renderer test (sections 3 and 4).
- So "1 GHz G4" is not in the program. "Programmable shading" is used where present, but no check demands it.

## 2. Processor instructions

**Method:** `q3scan` (`altivec/q3-bench` `16d4e81`, binary `c13fa3eb`, table `0b967859`; checked against
`vecscan.py` on 191 Tiger files on 2026-12-14).
- It read the bundle and followed the system libraries on the G5's Tiger 10.4.11 volume, so the closure is
  Tiger's, not Leopard's: 3.4 s, 86 files, 0 errors.
- Functions and guards come from `otool -tV` on the G5 and the symbol table.

| Code file | Code words | AltiVec words | Of the 22 | Which | Run-time check |
|---|---:|---:|---:|---|---|
| Executable | 996,137 | 28, plus 6 VRSAVE moves | 0 | `lvx` 12, `stvx` 12, `mfvscr`, `mtvscr`, `lvewx`, `stvewx` | `sysctl` {CTL_HW, HW_VECTORUNIT} |
| libBinkMachO | 50,581 | 0 | 0 | - | - |
| Miles Carbon Library | 99,609 | 1 (data, below) | 0 | - | Gestalt `'ppcf'` |
| Miles 3D, DSP, MP3 | 4,176, 10,797, 10,917 | 0 | 0 | - | Gestalt `'ppcf'` each |

**The executable.** All 28 words and the 6 VRSAVE moves are in two runtime routines (read):
- `__throw_vec` saves v20 to v31 as far as VRSAVE marks them live, then VSCR.
- A helper right after it restores them.

Every C++ `throw` in the program (8 call sites) goes through `___throw` (read):
- On its first call it asks `sysctl` for {6, 13}. In the 10.4u SDK's `sys/sysctl.h` that is CTL_HW and
  HW_VECTORUNIT, i.e. `hw.vectorunit`.
- Only if that call succeeds and answers non-zero does it set a flag and call `__throw_vec`. Otherwise it calls
  `__throw_normal`.
- The restore helper skips its vector part unless the vector state was saved.

The executable has no other AltiVec word, no Gestalt `'ppcf'` or `'cpuf'`, and no read of the comm page's
capability word (read). Its forms are among the 150 that work on the Xenon (records: the census, 22 trap, 150 work,
3 differ within the manual).

**Miles.** The Carbon Library has three primary-opcode-4 words: one decodes as an AltiVec form (`vmaddfp`), two
match no form. All three are data inside the code section (read, from the words around them): a rising series of
16-bit values, and a byte series 04 05 06 … 1f. The other three modules have none. All four build Gestalt's
`'ppcf'` selector, but there is no vector code for it to choose (inferred).

**Tiger's libraries the game loads** (the closure):
- 80 libraries: 10,580,163 code words, 128,418 AltiVec words, 2,361 of the 22.
- The 22 are in vImage 857, libRaw 485, CoreGraphics 465, libJPEG 154, libvMisc 151, QuickTime 124, ColorSync 48,
  ATS 43 and libvDSP 34.
- OpenGL, AGL and the rest have none.
- 78 of the 80 equal the census of 2026-12-12 in every column. AGL and DrawSprocket are not in that census and
  have 0 AltiVec words.
- Apple's vector paths are chosen at run time: the census's classes, from a read of the comm page, Gestalt's
  `'ppcf'` or a vector variant by name (records).

**What Tiger on the Xbox answers (records):**
- On the default: `hw.vectorunit` 0, and no `hw.optional.altivec` name at all (the census's P2, and the I lines of
  row 143 on `l3s`, 2026-12-14; `l3t` has `l3s`'s drivers).
- Gestalt's `'ppcf'` vector bit was not measured. It is inferred off: it follows the kernel's capability, and under
  `avtold`, where Tiger was told, `hw.optional.altivec` read 1.

**What follows:**
- **On the default** (inferred, not run):
  - The executable's throw takes the normal path; Bink and Miles have no vector code.
  - Tiger's libraries take their scalar paths.
  - So the game should start and run with no SIGILL and no trap. The emulator, off on the default, is not needed.
- **With AltiVec made visible**, a profile like `avtold` with the emulator:
  - The throw would save the vector registers with forms the Xenon runs.
  - The 22 are only in Apple's image and 2D libraries.
  - A guess: during play the hot path is OpenGL and the game's code, with none of the 22. The traps would come
    from QuickTime, image decoding and the desktop, far below the hook's cost per frame.
  - Nothing in the game itself is a reason to switch AltiVec on.

## 3. OpenGL as the program's text shows it

**AGL:** 20 imports (read).
- `aglChoosePixelFormat`, `aglCreateContext`, `aglDestroyContext`, `aglDestroyPixelFormat`, `aglSetCurrentContext`,
  `aglGetCurrentContext`, `aglSetDrawable`, `aglGetDrawable`, `aglSetFullScreen`, `aglUpdateContext`,
  `aglSwapBuffers`, `aglSetInteger`, `aglGetInteger`, `aglGetVirtualScreen`, `aglDisable`, `aglGetError`
- pbuffers: `aglCreatePBuffer`, `aglSetPBuffer`, `aglTexImagePBuffer`, `aglDestroyPBuffer`
- CGL: none.

**gl:** 121 imports (read).
- **Core:** `glAlphaFunc` `glBegin` `glBindTexture` `glBitmap` `glBlendFunc` `glCallLists` `glClear`
  `glClearColor` `glClearStencil` `glColor3f` `glColor4f` `glColor4fv` `glColor4ubv` `glColorMask`
  `glColorMaterial` `glColorPointer` `glCopyTexImage2D` `glCopyTexSubImage2D` `glDeleteLists` `glDeleteTextures`
  `glDepthFunc` `glDepthMask` `glDisable` `glDisableClientState` `glDrawArrays` `glDrawBuffer` `glDrawElements`
  `glEnable` `glEnableClientState` `glEnd` `glEndList` `glFinish` `glFlush` `glFogf` `glFogfv` `glFogi`
  `glFrontFace` `glGenLists` `glGenTextures` `glGetError` `glGetFloatv` `glGetIntegerv` `glGetPointerv`
  `glGetString` `glIsEnabled` `glIsTexture` `glLightModelfv` `glLightfv` `glLineWidth` `glListBase`
  `glLoadIdentity` `glMaterialfv` `glMatrixMode` `glMultMatrixf` `glNewList` `glNormal3f` `glNormal3fv`
  `glNormalPointer` `glOrtho` `glPixelStorei` `glPointSize` `glPolygonMode` `glPopAttrib` `glPopClientAttrib`
  `glPopMatrix` `glPushAttrib` `glPushClientAttrib` `glPushMatrix` `glRasterPos2f` `glReadBuffer` `glReadPixels`
  `glRotatef` `glScalef` `glStencilFunc` `glStencilMask` `glStencilOp` `glTexCoord2f` `glTexCoord3f`
  `glTexCoordPointer` `glTexEnvi` `glTexGeni` `glTexImage1D` `glTexImage2D` `glTexParameterf` `glTexParameteri`
  `glTexSubImage2D` `glTranslatef` `glVertex2f` `glVertex3f` `glVertex3fv` `glVertex4f` `glVertexPointer`
  `glViewport`
- **ARB multitexture:** `glActiveTextureARB` `glClientActiveTextureARB` `glMultiTexCoord2fARB`
- **ARB vertex program:** `glGenProgramsARB` `glBindProgramARB` `glProgramStringARB` `glProgramEnvParameter4fARB`
  `glProgramEnvParameter4fvARB` `glDeleteProgramsARB` `glIsProgramARB` `glVertexAttribPointerARB`
  `glEnableVertexAttribArrayARB` `glDisableVertexAttribArrayARB`
- **NV register combiners (1 and 2):** `glCombinerParameteriNV` `glCombinerParameterfvNV` `glCombinerInputNV`
  `glCombinerOutputNV` `glFinalCombinerInputNV` `glCombinerStageParameterfvNV`
- **APPLE vertex array range and fence:** `glVertexArrayRangeAPPLE` `glFlushVertexArrayRangeAPPLE`
  `glVertexArrayParameteriAPPLE` `glGenFencesAPPLE` `glSetFenceAPPLE` `glFinishFenceAPPLE` `glDeleteFencesAPPLE`
- **Others:** `glActiveStencilFaceEXT` (two-sided stencil), `glCompressedTexImage2DARB`
- **Looked up at run time by name** (strings, with `CFBundleGetFunctionPointerForName` imported): the 11 functions
  of ARB vertex buffer objects: `glGenBuffersARB` `glBindBufferARB` `glBufferDataARB` `glBufferSubDataARB`
  `glMapBufferARB` `glUnmapBufferARB` `glDeleteBuffersARB` `glIsBufferARB` `glGetBufferParameterivARB`
  `glGetBufferPointervARB` `glGetBufferSubDataARB`.
- No other gl function with a vendor suffix is named, and no other lookup (`aglGetProcAddress`, `dlsym`,
  `NSLookupAndBindSymbol`) occurs.

**Extension names among the strings**, 26, each once (read): `GL_APPLE_fence` `GL_APPLE_vertex_array_object`
`GL_APPLE_vertex_array_range` `GL_ARB_depth_texture` `GL_ARB_multisample` `GL_ARB_multitexture`
`GL_ARB_texture_compression` `GL_ARB_texture_cube_map` `GL_ARB_texture_env_combine` `GL_ARB_vertex_buffer_object`
`GL_ARB_vertex_program` `GL_ATI_pn_triangles` `GL_ATI_text_fragment_shader` `GL_EXT_bgra`
`GL_EXT_compiled_vertex_array` `GL_EXT_fog_coord` `GL_EXT_secondary_color` `GL_EXT_stencil_two_side`
`GL_EXT_texture_compression_s3tc` `GL_EXT_texture_filter_anisotropic` `GL_EXT_texture_rectangle`
`GL_NV_register_combiners` `GL_NV_register_combiners2` `GL_NV_texture_shader` `GL_NV_vertex_program`
`GL_SGIS_generate_mipmap`

**Program texts in the executable** (counted by their headers, read):

| Kind | Texts |
|---|---:|
| ARB vertex program (`!!ARBvp1.0`) | 18 |
| NV vertex program header (`!!VP1.0`) | 17 |
| ATI text fragment shader (`!!ATIfs1.0`) | 1 (5 sample and 5 pass-coordinate instructions, a preliminary and an output pass) |
| ARB or NV fragment program, NV register-combiner or texture-shader text | 0 |
| GLSL | 0 |

No NV vertex-program entry point (`glLoadProgramNV`, `glBindProgramNV`, `glTrackMatrixNV`) is imported or named.
So the 17 NV texts can only go through `glProgramStringARB`, or they are unused (inferred; not traced).

| Feature | In the text |
|---|---|
| Vertex programs | ARB: 18 texts and their functions; NV: 17 texts, no NV entry points |
| Fragment stage | NV register combiners (functions); NV texture shader (the name only); ATI text fragment shader (1 text); no ATI_fragment_shader functions |
| Compressed textures | `glCompressedTexImage2DARB`, `GL_ARB_texture_compression`, `GL_EXT_texture_compression_s3tc`; whether the texture packs hold S3TC data was not looked at (data files) |
| Cube maps | `GL_ARB_texture_cube_map`; 14 symbol names with "cube" |
| Stencil | `glStencilFunc`, `glStencilOp`, `glStencilMask`, `glClearStencil`, two-sided stencil; 97 symbol names with "shadow" (stencil shadows inferred) |
| pbuffers | the four AGL pbuffer functions, render-to-texture by `aglTexImagePBuffer`; 8 symbol names |
| Copy to texture, read-back | `glCopyTexImage2D`, `glCopyTexSubImage2D`, `glReadPixels` |
| Others | multisample, anisotropic filtering, PN triangles (ATI), rectangle textures, generated mipmaps, depth textures, compiled vertex arrays, fog coordinate, secondary colour, BGRA, `texture_env_combine`, APPLE vertex array range and fence; vertex buffer objects by name |

**Code paths, by the symbol table's names (read; their meaning inferred):**
- availability tests for ARB vertex programs, NV vertex programs and ATI fragment shaders;
- the set-up of ATI fragment shaders and of frame-buffer-effect fragment shaders;
- functions that switch on register combiners or fragment shaders;
- paths without shaders: a bump-map fallback, and light-mapped drawing with no shaders.

So the renderer uses programmable stages where the driver offers them, and has a path without them, at the cost of
effects (inferred). Which effects that is was not traced. The program also has a DirectInput shim with a Mac
joystick, keyboard and mouse device (by name), which is worth a look for `input`.

## 4. Memory and disk

- **Disk (read): 4.3 GB** in all:

  | Part | Size |
  |---|---:|
  | movies (Bink) | 1.5 GB |
  | data | 1.2 GB |
  | TexturePacks | 641 MB: four packs of 400, 116 and 45 MB, and 112 MB for the interface |
  | streamwaves | 549 MB |
  | streammusic | 191 MB |
  | streamsounds | 114 MB |
  | modules | 70 MB |
  | rims | 37 MB |
  | Patch.erf | 6.9 MB |
  | lips | 5.7 MB |
  | dialog.tlk | 5.1 MB |
  | the bundle | 7.1 MB |

- **RAM:**
  - The bundle sets no minimum (read).
  - The launcher reads physical and logical RAM (Gestalt `'ram '`, `'lram'`) and stores them without a test (read).
  - A Win32 shim, `GlobalMemoryStatus`, gives the same two values to the game's own code (read). What it sizes by
    them was not traced.
  - A texture-memory check routine exists by name (inferred: a texture budget).
- **Video memory:** not asked for anywhere in the text (read). There is no IOKit framebuffer property name and no AGL
  renderer-information call. IOKit is used to look up devices by BSD name. Texture detail is presumably the texture
  pack setting; the packs differ about ninefold (inferred).
- **The console (records):**
  - Tiger has **272 MiB** (`hw.memsize` 285,212,672: row 143 on 2026-12-14, and the lead on 2026-12-26 22:37 on
    `l3t`), not 512.
  - At the idle desktop on 2026-12-14 (`l3s`, three processors) free and inactive pages were 43,047 (168 MiB), and
    wired 10,216 (40 MiB).
  - The executable's image is 6.1 MB. What the game needs at run time is not in its files: the publisher's RAM
    figure is in no file here.
  - That figure is the first thing to measure when the game runs, best on the G5 first with the smallest texture
    pack (`gpu`'s running part).

## How it was done (on the G5, in a folder of their own under `~/osx360-build/altivec/`)

```bash
q3scan instructions.tsv --tree "<the bundle>" --root "/Volumes/<the Tiger volume>" > scan.tsv
otool -tV "<the executable>" > exe.dis        # 940,611 lines, not committed
nm -u "<the executable>" > imports.txt; strings -a "<the executable>" > exe.strings
awk -f gestalt-calls.awk exe.dis | sort | uniq -c | c++filt   # Gestalt selectors and sysctl sites per function
```

`altivec/tools/gestalt-calls.awk` is the last step's script. The constants were checked in the 10.4u SDK's headers
(`sys/sysctl.h`: CTL_HW 6, HW_VECTORUNIT 13; PEF headers by `PEFBinaryFormat.h`). The census used for the closure is
`altivec/results/leopard-vecscan-2026-12-12/files-tiger.tsv` on `altivec/leopard-scan`.
