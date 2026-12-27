# gpu-dxt: compressed textures (DXT1, DXT3, DXT5) on the GPU path

The log of the helper session `gpu-dxt` (branch `gpu/dxt`, from
`gpu/xenos-driver` at 8b1a4f0). Host and G5 only; nothing on the Xbox.
The brief: `coordination/notes/lead.md`, "gpu: briefs for parallel sessions",
Brief 1. The way: decode each compressed level on the CPU into the 32-bit
texel words the GPU path already uploads.

## Next step

(2026-12-27 18:23) Started. In this order: (1) a reference decoder for DXT1, DXT3 and
DXT5 in `XenosGLD/test/texture-ref.h`, written from the public
EXT_texture_compression_s3tc specification, with its test cases; (2) the
conversion in `XenosGLD/src/xenos_texture.c`; (3) test-texture and
test-raster on the host; (4) the G5 (`~/osx360-build/dxt/`) if its load is
at most 1.5.

## Entries
