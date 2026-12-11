/*
 * xenos_sample.h
 * C2 (GPU plan step 4.3): GL's texel lookup for a stretched copy, clamped to the edge, shared by the 2D path's model
 * (xenos_2d_sample) and XenosGLD's compositor so both say the same thing. Header only, portable C99.
 *
 * (s, t) is the sample position in texels, 0 at the left and top edges of a width x height block of texels (rows of `row`
 * words). Nearest: the texel under (s, t). Linear: GL's bilinear rule, u = s - 0.5, v = t - 0.5, the four texels around
 * (u, v) clamped to the block, weighted by the fractions, each channel rounded to the nearest of 0..255.
 */
#ifndef xenos_sample_h
#define xenos_sample_h
#include <math.h>
#include <stdint.h>

static inline int32_t xenos_sample_index(double v, uint32_t size) {
  const double f = floor(v);
  return f < 0 ? 0 : f > (double)size - 1 ? (int32_t)size - 1 : (int32_t)f;
}

static inline uint32_t xenos_sample(const uint32_t *texels, uint32_t row, uint32_t width, uint32_t height, int linear,
                                    double s, double t) {
  if (!linear) return texels[(uint32_t)xenos_sample_index(t, height) * row + (uint32_t)xenos_sample_index(s, width)];
  {
    const double u = s - 0.5, v = t - 0.5, a = u - floor(u), b = v - floor(v);
    const uint32_t i0 = (uint32_t)xenos_sample_index(u, width), j0 = (uint32_t)xenos_sample_index(v, height);
    const uint32_t i1 = (uint32_t)xenos_sample_index(floor(u) + 1, width), j1 = (uint32_t)xenos_sample_index(floor(v) + 1, height);
    const uint32_t c00 = texels[j0 * row + i0], c10 = texels[j0 * row + i1], c01 = texels[j1 * row + i0], c11 = texels[j1 * row + i1];
    uint32_t out = 0, shift;
    for (shift = 0; shift < 32; shift += 8) {
      const double c = (1 - a) * (1 - b) * (c00 >> shift & 255) + a * (1 - b) * (c10 >> shift & 255) +
                       (1 - a) * b * (c01 >> shift & 255) + a * b * (c11 >> shift & 255);
      out |= (uint32_t)floor(c + 0.5) << shift;
    }
    return out;
  }
}
#endif
