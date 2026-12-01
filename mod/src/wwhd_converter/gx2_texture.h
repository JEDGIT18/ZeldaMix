// Wii U GX2 textures: untiling (R600-family address library math) and BCn
// decoding.
#ifndef ZELDAMIX_WWHD_CONVERTER_GX2_TEXTURE_H_
#define ZELDAMIX_WWHD_CONVERTER_GX2_TEXTURE_H_

#include "wwhd_converter/big_endian_bytes.h"

namespace hd {

// The GX2 surface formats the converter names (base formats, without the sRGB
// and signed bits).
enum Gx2Format : uint32_t {
  GX2_FMT_BC1 = 0x31,
  GX2_FMT_BC2 = 0x32,
  GX2_FMT_BC3 = 0x33,
  GX2_FMT_BC4 = 0x34,
  GX2_FMT_BC5 = 0x35,
  GX2_FMT_RGBA8 = 0x1A,
};

// A GX2 texture surface as stored in a BFRES (FTEX) or BFLIM: what Gx2Untile
// needs to read mip 0.
struct Gx2Surface {
  uint32_t width = 0, height = 0;
  uint32_t format = 0;  // raw GX2SurfaceFormat (0x400 = sRGB, 0x200 = signed)
  // GX2TileMode: 0-1 linear, 2-3 micro-tiled, 4 and up macro-tiled
  uint32_t tile_mode = 0;
  // Bit 8: pipe swizzle; bits 9-10: bank swizzle.
  uint32_t swizzle = 0;
  uint32_t pitch = 0;      // in elements (blocks for BCn)
  uint32_t alignment = 0;  // as stored; Gx2Untile does not use it
  uint32_t image_size = 0;
  // The tiled image, not owned: it points into the file the surface was read
  // from.
  const uint8_t* image = nullptr;
};

// Returns the format without its sRGB / signed bits.
inline uint32_t Gx2BaseFormat(uint32_t fmt) { return fmt & 0x3F; }
// True for BC1 to BC5.
inline bool Gx2IsBcn(uint32_t fmt) {
  uint32_t b = Gx2BaseFormat(fmt);
  return b >= 0x31 && b <= 0x35;
}
// Bits per element (block for BCn). Throws FormatError for a format it does
// not know.
uint32_t Gx2Bpp(uint32_t fmt);

// Untiles mip 0 into a linear array of elements (blocks for BCn), row-major,
// width_in_elements * height_in_elements * bpp/8 bytes. Throws FormatError
// when an element's address falls past image_size.
Bytes Gx2Untile(const Gx2Surface& s);

// Decodes a linear BCn image (block rows) into RGBA8 (w*h*4). BC4 gives grey
// with alpha 255, BC5 R and G with blue 0 and alpha 255. Throws FormatError
// for a format that is not BCn or data too small for w x h.
Bytes BcnDecodeRgba8(const Bytes& blocks, uint32_t fmt, uint32_t w, uint32_t h);

}  // namespace hd

#endif  // ZELDAMIX_WWHD_CONVERTER_GX2_TEXTURE_H_
