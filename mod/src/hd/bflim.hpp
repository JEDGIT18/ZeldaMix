// Wii U layout textures (BFLIM, the HUD's timg/*.bflim): footer FLIM + imag,
// GX2-tiled image.
#ifndef ZELDAMIX_HD_BFLIM_H_
#define ZELDAMIX_HD_BFLIM_H_

#include "hd/bytes.hpp"

namespace hd {

// A decoded BFLIM: RGBA8 pixels, row-major.
struct BflimImage {
  uint32_t width = 0, height = 0;
  Bytes rgba;  // width * height * 4
};

// Decodes a BFLIM to RGBA8. BC5 layout textures are luminance (R) + alpha (G):
// rgba = (L, L, L, A). pitch_override (elements; 0 = derived from the image
// size) is for checking the derivation.
BflimImage bflim_decode(const Bytes& file, uint32_t pitch_override = 0);

}  // namespace hd

#endif  // ZELDAMIX_HD_BFLIM_H_
