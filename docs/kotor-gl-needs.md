# Knights of the Old Republic: its OpenGL needs against Apple's renderer and the App GLD

Thread `gpu`, 2026-12-26 from 23:45, on the lead's order of the same evening. Host lane only: nothing of the game was read,
copied or started by `gpu`.

Sources:
- **survey**: the game's lists in `altivec`'s static survey (`altivec/kotor-survey` `30f3ad9`, `altivec/docs/KOTOR-SURVEY.md`):
  121 gl and 20 AGL imports, 26 extension names, the program texts by kind.
- **records**: Apple's renderer on this console as Quake 3 printed it, in all twenty recorded Quake runs from 12-14 to
  12-15, the same string each time (md5 of the line `f70cf527`). It says `GL_VENDOR Apple`, `GL_RENDERER Generic`,
  `GL_VERSION 1.1 APPLE-1.1`, 40 extensions, `GL_MAX_TEXTURE_SIZE` 4096 and `GL_MAX_ACTIVE_TEXTURES_ARB` 8. The App GLD
  shows a program the same strings, so the game sees this list on either path.
- **code**: the App GLD r49c (`65b0c78`): what its raster takes and what it refuses (`xenos_raster.c`, `xenos_fragment.c`).
- **inferred** and **guess** are marked.

## 1. The path the game will most likely take on the default

- **Vertex stage: ARB vertex programs are offered** (records: `GL_ARB_vertex_program` in the list). Apple's GLEngine runs
  them on the processor, like all of its transform and lighting. If the game takes its 18 `!!ARBvp1.0` texts, they run on
  the CPU (inferred).
- **Fragment stage: none of the game's three paths is offered.** `GL_NV_register_combiners` (1 and 2),
  `GL_NV_texture_shader` and `GL_ATI_text_fragment_shader` are all missing from the list (records). So the game takes its
  paths without shaders: light-mapped drawing and the bump-map fallback (survey: by the symbols' names; inferred).
  `GL_ARB_texture_env_combine` is offered, and these paths most likely use it (guess).
- Offered, of the game's 26 names (8): `GL_APPLE_fence`, `GL_APPLE_vertex_array_object`, `GL_ARB_multitexture` (8
  units), `GL_ARB_texture_env_combine`, `GL_ARB_vertex_program`, `GL_EXT_bgra`, `GL_EXT_fog_coord` and
  `GL_SGIS_generate_mipmap`.
- Not offered (18): `GL_APPLE_vertex_array_range`, `GL_ARB_depth_texture`, `GL_ARB_multisample`,
  `GL_ARB_texture_compression`, `GL_ARB_texture_cube_map`, `GL_ARB_vertex_buffer_object`, `GL_ATI_pn_triangles`,
  `GL_ATI_text_fragment_shader`, `GL_EXT_compiled_vertex_array`, `GL_EXT_secondary_color`, `GL_EXT_stencil_two_side`,
  `GL_EXT_texture_compression_s3tc`, `GL_EXT_texture_filter_anisotropic`, `GL_EXT_texture_rectangle`,
  `GL_NV_register_combiners`, `GL_NV_register_combiners2`, `GL_NV_texture_shader` and `GL_NV_vertex_program`.
- It is GL 1.1 with extensions. Nothing the game names needs GL 1.2 or later by version (survey: no version string
  test was listed; guess).

## 2. Two things that may stop the start itself (before any drawing question)

1. **A full-screen start.** The game imports `aglSetFullScreen` (survey). On 12-15, Quake 3 stopped exactly there: the
   display offers no 640x480 mode (records: "No suitable display mode available"; the screen runs 1920x1080). Also,
   Apple's software renderer may refuse a full-screen pixel format altogether (inferred from Apple's documentation that
   full-screen contexts need a hardware renderer; not measured here). If the game starts in full screen by default and
   has no windowed setting, it will most likely fail at its first start. Worth knowing before the owner's start: a
   windowed setting in the game's own options, if there is one, is the way in.
2. **Compressed textures.** `GL_EXT_texture_compression_s3tc` and `GL_ARB_texture_compression` are not offered. If the
   texture packs hold S3TC data only and the game has no path to expand them on the processor, its textures will fail to
   load or show white (guess; whether the packs hold S3TC was not looked at, and data files stay unread).

## 3. The game's needs one by one

| Need | Apple's renderer (the default tonight) | App GLD on the GPU (r49c) |
|---|---|---|
| ARB vertex programs | yes, on the CPU in GLEngine | yes in effect: the GLD gets the vertices after GLEngine's vertex stage (code) |
| NV register combiners, ATI text fragment shader | no | missing |
| Texture env combine (`ARB_texture_env_combine`) | yes | falls back: only REPLACE, MODULATE, DECAL, BLEND and ADD are taken (code); a combine drawing is Apple's |
| Fog (`glFog*`, `EXT_fog_coord`) | yes | falls back: any drawing with fog on is refused (code: XR_FOG) |
| Texture units | 8 | falls back above two: units 0 and 1 on 2D textures are taken, unit 2 is refused (code) |
| Cube maps | no | missing |
| Stencil, one-sided | yes (8 bits by the pixel format) | yes (code: S1) |
| Two-sided stencil (`EXT_stencil_two_side`) | no | missing; GL's one-sided stencil with equal front and back is taken |
| S3TC, compressed textures | no | missing |
| pbuffers (`aglCreatePBuffer`, `aglTexImagePBuffer`) | unknown: the AGL calls exist on Tiger; whether the generic renderer gives a pbuffer was not measured | falls back: the GLD composes only into a window's drawable (inferred) |
| Copy to texture, read-back (`glCopyTex*`, `glReadPixels`) | yes | falls back with a write-back of the GPU's picture first (inferred from the write-back on each GPU-to-software switch, about 252 ms each in the shape-history study of 12-11); slow, untested with this game |
| Vertex array range, `APPLE_vertex_array_range` | no | missing (an Apple-level feature) |
| Fences, `APPLE_fence` | yes | yes in effect: fences are GLEngine's, above the GLD (inferred) |
| Vertex buffer objects (by name at run time) | no (GL 1.1) | missing |
| Polygon mode, logic op | yes | falls back (code: XR_POLYGON_MODE, XR_LOGIC_OP) |
| Multisample, anisotropic, PN triangles, rectangle and depth textures | no | missing (rectangle textures on unit 0 are taken, but Apple does not offer the name) |

So on the default the game draws on Apple's software renderer, at software speed, with the effects of its paths
without shaders. Under the App GLD as it is today, a frame of this game would most likely fall back to Apple wherever
it fogs, combines or uses a third unit (inferred). That would be most of its frames, not a few drawings.

## 4. What the App GLD would need first, in order (each an estimate of days of `gpu`'s work)

0. **The census first** (about half a day, estimate): once the game runs windowed on the default, one recorded run with
   the GLD's census (`record`/`census` frames) gives the refusal reasons by count. This decides the order below; the
   order here is a guess from the table.
1. **Fog** (2 to 3 days, estimate): linear, EXP and EXP2 in the fragment program, from GLEngine's per-vertex fog
   coordinate or the depth. Almost every 3D frame of a game like this fogs (guess), and today that alone sends a frame to
   Apple.
2. **`ARB_texture_env_combine` on two units** (4 to 6 days, estimate): the combine functions (REPLACE, MODULATE, ADD,
   ADD_SIGNED, INTERPOLATE, SUBTRACT; and DOT3_RGB(A) of `ARB_texture_env_dot3`, which Apple offers too), with the sources and operands, in the fragment generator. This is what
   the paths without shaders are made of (guess). A shared test against Apple's renderer, the way frames 20, 50 and 80
   are checked byte for byte in Quake, comes with it.
3. **A third and fourth texture unit, then cube maps** (3 to 5 days, estimate), whichever the census shows first. Two-sided
   stencil (1 day, estimate) moves up if the stencil shadows draw two-sided.

After that come the slow fallbacks: copy-to-texture and pbuffers, which cost a write-back each.

Not on this list because the GLD cannot fix them: the full-screen start (the game's own setting, or a display mode for
the game's request, which is `platform`'s), and compressed textures. Apple's renderer would have to offer S3TC first,
and the App GLD shows Apple's extension list.
