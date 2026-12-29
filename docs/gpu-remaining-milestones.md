# The graphics driver: what is missing, and how long (2026-12-29)

Written by `gpu` for the owner's question of about 10:00 on 12-29: "What are the missing milestones until the first
complete graphics driver? And what is the timeframe?" The terms are the grand plan's (section 6.2).

- **Level 2:** the accelerated desktop from the first login, stable, in `main`.
- **Level 3**, by the ladder:
  - G-2: Quake 3 playable, the owner's mark 30 frames a second.
  - G-3: the second game.
  - G-4: vertex and fragment programs translated to the chip's shader code.
  - G-5: a shader game.
- **Level 4:** release quality.

Each estimate is in working days at this project's pace, about five to six a week. **P** marks an estimate measured from
past pace; **J** marks judgment.

| Milestone | What exists today (proof) | What is missing | Depends on | Days |
| --- | --- | --- | --- | --- |
| **Level 2: desktop from the first login** | The desktop GLD r19 is in `main` (85f9a83). Its runs passed: queue 103 (92 min on three processors, 13,017 updates, all on the GPU) and 104, plus the owner's eye on 12-14 ("everything worked"). XenosGPU and XenosAccel have been in the default archive since `l3s`. The GLD is still installed by hand for a session. | (1) Installed at boot (C-05 step H3, then its sitting H5). (2) A day of normal use with the screen saver and logins (C-06). (3) The Dock's genie: on 12-12 the owner saw "most of the animation is missing"; r19's warps since have no Dock verdict. (4) The acceptance row C-08 and the merge. | the owner's sittings; the boot stick | 6 to 10 (J) |
| **G-1: Quake 3 drawn by the GPU** | Done: the timedemo on the GPU since row 159 (12-15). The owner played on 12-27 and 12-29 (rows 201, 270, 278). | nothing | – | 0 |
| **G-2: 30 frames a second in play** | The demo is at 29.0 to 32.1 fps (rows 275, 282). Play: 20.24 (row 270) and 22.33 (row 278) frames made a second; the owner: "actually playable". | About 35 % more in play. The game thread is the limit (row 277: it waits 2 %, the raster threads 30 %). The steps in hand: r55a, the compare (memcmp was 16.7 % of the game thread); row 285, `r_primitives 2`; the native cgame (+6 to 11 %, row 282); the hitch (r54z's diagnosis, row 283's `enter 1`); then the per-call cost (Apple's GL 15 %, our state reads 8.6 %). | the Xbox for each row; the owner's words for a play | 5 to 12 (P: frames shown in play rose from 18.1 (12-27, row 201) to 22.33 (12-29, row 278), the demo from 28.5 to 32.1; J for the rest) |
| **G-3: the second game on the GPU** | A survey (no AltiVec in its code). It starts on the full screen through our GLD (r50m, the owner's eye 12-27). Apple's software renderer shows 0.24 frames a second, then crashes on a DXT texture (row 229). S3TC (`gpu/dxt`) and texture combine (`gpu/combine`) were begun on 12-27 and stopped; neither is merged. | Its GL calls have never reached our path, so its census of refusals does not exist yet. The list from its program (12-27): S3TC textures, texture combine on two units, cube maps (a unit target other than 2D or rectangle), two-sided stencil, the depth range, a third texture unit if it uses one. Memory is a risk (272 MiB). | Quake 3 as the regression test; the owner starts the game | 12 to 20 (J; 10 to 12 for the six known features on 12-27, plus what its census adds) |
| **The fixed-function driver complete** (proposed meaning below) | What the raster takes today (xenos_raster.c, main 90a9960f): triangles, strips, fans, quads, polygons. Depth, stencil (one face), blending with the ten basic factors and all five equations, alpha test except EQUAL and NOTEQUAL, scissor, colour mask, two texture units on 2D (unit 0 also rectangle). The five env modes REPLACE, MODULATE, DECAL, BLEND and ADD. Mipmaps, trilinear filtering, LOD bias, the wrap modes. | **Refused today (from the code's refusal list):** fog; the blend factors SRC_ALPHA_SATURATE and the constant colour (EXT_blend_color, in the extension string); logic operations; polygon mode (lines, points); alpha test EQUAL or NOTEQUAL; two-sided stencil; a third texture unit; any target but 2D (and rectangle on unit 0), so cube maps and 1D/3D; compressed formats (S3TC); GL_COMBINE; the border colour; projective texture coordinates when the level can change across a triangle; a vertex window z outside [0, 1] (the hitch of row 278); a drawing call of more than 1,024 vertices; a frame that does not begin with a clear. **Measured in 60 Quake 3 records of 12-27 to 12-29:** frames refused for no clear first (800 lines at the call, 132 late; menus and loading screens), texture 20 late, depth range 4 late. | G-3 decides the order | 10 to 15 more after G-3 (J) |
| **G-4: vertex and fragment programs** | Nothing on the GPU (G-09 open). GLEngine's extension string names GL_ARB_vertex_program, GL_ARB_shader_objects and GL_ARB_shading_language_100 (the game's console on dc2), so applications may ask for them today. | A translator from ARB programs (and GLSL as GLEngine hands it down) to the chip's shader code; tests against the G5. | the fixed-function driver | 25 to 40 (J) |
| **G-5: a shader game** | – | the owner's decision, after G-4 and the processor benchmark | G-4 | open |
| **Level 4: release quality** | – | Endurance, other consoles, display modes, GPU loss (C-01 to C-03), the documentation | everything above | 20 to 30 (J, the grand plan's own) |

**Proposed meaning of "complete" for the fixed-function driver.** Every GL 1.5 feature that the chip can draw
exactly is drawn on the GPU, and the refused list above is empty except for what the chip cannot do. Every frame of
Quake 3 and the second game, menus included, is on the GPU; "no clear first" is then also gone. Each feature is checked
against the G5's picture.

**So, for the timeframe:**

| Target | Working days | Calendar time |
| --- | --- | --- |
| Level 2 + G-2 | about 11 to 22 | about 2 to 4 weeks |
| The first complete fixed-function driver (adds G-3 and the list) | 33 to 57 in all | about 6 to 11 weeks |
| Programs (G-4) | 25 to 40 more | |

These run one after the other. The host lane can overlap them (the two stopped helper branches show how), and the
console lane cannot.

**The speckle of row 234 (the lead's question): it is not shown to be a fault, and one test decides it.**

- **What was seen.** Quake 3 drew the same triangles as strips at `r_primitives` 1 and as lists at 2. The dynamic
  light's pass (depth test EQUAL over the wall) then differed at single pixels, about half of them brighter on each
  side.
- **What GL promises.** GL's invariance rules (appendix A of the specification, from memory, not reread today) promise
  equal fragments only for the same primitive drawn the same way. Quake 3's light pass builds its own strips from a
  subset of the wall's triangles, so one triangle can reach the rasterizer with its vertices in another order. GL does
  not promise the same depth then.
- **What GPUs and our raster do.** Real GPUs usually set up a triangle independently of its vertex order; that is an
  inference. Our raster hands the chip each triangle's vertices in the order they were sent (xenos_raster.c, the `k[]`
  of each slot). The chip's setup may then round the depth plane differently (an inference too).
- **The test.** The same demo frame with dynamic lights on the G5's GPU, against ours at 1 and at 2.
- **The cheap fix if ours is at fault.** Each triangle enters the plane equation in one canonical order, rotated so its
  winding is kept. That is about 1 to 2 days with its host test and one demo row (J). Not before the lead decides it.
