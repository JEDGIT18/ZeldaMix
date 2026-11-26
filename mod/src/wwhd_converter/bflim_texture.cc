// BFLIM (Wii U layout texture) decoding: see bflim_texture.h.
#include "wwhd_converter/bflim_texture.h"

#include "wwhd_converter/gx2_texture.h"

namespace hd {
namespace {
// BFLIM format byte -> GX2 surface format (only what the HUD textures use so
// far)
uint32_t Gx2FormatOf(uint8_t f) {
  switch (f) {
    // 20 = RGBA8 sRGB (item icons): same bytes, kept as stored
    case 9:
    case 20: return GX2_FMT_RGBA8;
    case 12:
    case 21: return GX2_FMT_BC1;
    case 13:
    case 22: return GX2_FMT_BC2;
    case 14:
    case 23: return GX2_FMT_BC3;
    case 15:
    case 16: return GX2_FMT_BC4;
    case 17: return GX2_FMT_BC5;
    default:
      throw FormatError("BFLIM: unsupported format " + std::to_string(f));
  }
}
}  // namespace

BflimImage BflimDecode(const Bytes& file, uint32_t pitch_override) {
  if (file.size() < 0x28) {
    throw FormatError("BFLIM: too small");
  }
  const uint8_t* foot = file.data() + file.size() - 0x28;
  if (std::memcmp(foot, "FLIM", 4) != 0 ||
      std::memcmp(foot + 0x14, "imag", 4) != 0) {
    throw FormatError("BFLIM: no FLIM/imag footer");
  }
  const uint8_t* im = foot + 0x14;
  Gx2Surface s;
  s.width = Be16(im + 0x08);
  s.height = Be16(im + 0x0A);
  s.alignment = Be16(im + 0x0C);
  const uint8_t fmt = im[0x0E];
  const uint8_t tile_swizzle = im[0x0F];
  s.image_size = Be32(im + 0x10);
  s.format = Gx2FormatOf(fmt);
  s.tile_mode = tile_swizzle & 0x1F;
  s.swizzle = static_cast<uint32_t>(tile_swizzle >> 5) << 8;
  if (s.image_size > file.size()) {
    throw FormatError("BFLIM: image size past file");
  }
  s.image = file.data();
  const bool bc = Gx2IsBcn(s.format);
  const uint32_t w_e = bc ? (s.width + 3) / 4 : s.width;
  const uint32_t h_e = bc ? (s.height + 3) / 4 : s.height;
  const uint32_t bytes = Gx2Bpp(s.format) / 8;
  if (pitch_override) {
    s.pitch = pitch_override;
  } else {
    // rows padded to the tile height (micro tile 8, 2D macro tile 16 rows),
    // pitch from the image size
    const uint32_t tile_h = s.tile_mode >= 4 ? 16 : (s.tile_mode >= 2 ? 8 : 1);
    const uint32_t h_a = (h_e + tile_h - 1) / tile_h * tile_h;
    s.pitch = s.image_size / (bytes * h_a);
    if (s.pitch < w_e) {
      s.pitch = w_e;
    }
  }
  const Bytes lin = Gx2Untile(s);
  BflimImage out;
  out.width = s.width;
  out.height = s.height;
  if (bc) {
    out.rgba = BcnDecodeRgba8(lin, s.format, s.width, s.height);
    if (Gx2BaseFormat(s.format) == GX2_FMT_BC5) {
      for (size_t i = 0; i + 3 < out.rgba.size(); i += 4) {
        const uint8_t l = out.rgba[i], a = out.rgba[i + 1];
        out.rgba[i] = out.rgba[i + 1] = out.rgba[i + 2] = l;
        out.rgba[i + 3] = a;
      }
    }
  } else {
    out.rgba.assign(static_cast<size_t>(s.width) * s.height * 4, 0);
    for (uint32_t y = 0; y < s.height; ++y) {
      std::memcpy(&out.rgba[static_cast<size_t>(y) * s.width * 4],
                  &lin[static_cast<size_t>(y) * w_e * 4], s.width * 4);
    }
  }
  return out;
}

}  // namespace hd
