// GX2 surface untiling follows the R600/R700 address library rules the Wii U
// GPU uses (2 pipes, 4 banks, 256-byte pipe interleave), written from the
// public addrlib algorithm.

#include "hd/gx2.hpp"

#include <algorithm>

namespace hd {
namespace {

constexpr uint32_t kPipes = 2, kBanks = 4;
// 256-byte pipe interleave
constexpr uint32_t kPipeBits = 1, kBankBits = 2, kGroupBits = 8;

uint32_t bit(uint32_t v, int b) { return (v >> b) & 1; }

uint32_t thickness(uint32_t tileMode) {
  switch (tileMode) {
    case 3:
    case 7:
    case 11:
    case 13:
    case 15: return 4;
    case 16:
    case 17: return 8;
    default: return 1;
  }
}

uint32_t pixel_index_in_microtile(uint32_t x, uint32_t y, uint32_t z,
                                  uint32_t bpp, uint32_t tileMode) {
  uint32_t b0, b1, b2, b3, b4, b5, b6 = 0, b7 = 0, b8 = 0;
  switch (bpp) {
    case 8:
      b0 = bit(x, 0);
      b1 = bit(x, 1);
      b2 = bit(x, 2);
      b3 = bit(y, 1);
      b4 = bit(y, 0);
      b5 = bit(y, 2);
      break;
    case 16:
      b0 = bit(x, 0);
      b1 = bit(x, 1);
      b2 = bit(x, 2);
      b3 = bit(y, 0);
      b4 = bit(y, 1);
      b5 = bit(y, 2);
      break;
    case 64:
      b0 = bit(x, 0);
      b1 = bit(y, 0);
      b2 = bit(x, 1);
      b3 = bit(x, 2);
      b4 = bit(y, 1);
      b5 = bit(y, 2);
      break;
    case 128:
      b0 = bit(y, 0);
      b1 = bit(x, 0);
      b2 = bit(x, 1);
      b3 = bit(x, 2);
      b4 = bit(y, 1);
      b5 = bit(y, 2);
      break;
    default:  // 32, 96 and others
      b0 = bit(x, 0);
      b1 = bit(x, 1);
      b2 = bit(y, 0);
      b3 = bit(x, 2);
      b4 = bit(y, 1);
      b5 = bit(y, 2);
      break;
  }
  const uint32_t th = thickness(tileMode);
  if (th > 1) {
    b6 = bit(z, 0);
    b7 = bit(z, 1);
  }
  if (th == 8) {
    b8 = bit(z, 2);
  }
  return b8 << 8 | b7 << 7 | b6 << 6 | b5 << 5 | b4 << 4 | b3 << 3 | b2 << 2 |
         b1 << 1 | b0;
}

uint32_t pipe_wo_rotation(uint32_t x, uint32_t y) {
  return bit(y, 3) ^ bit(x, 3);
}

uint32_t bank_wo_rotation(uint32_t x, uint32_t y) {
  const uint32_t ty = y / kPipes;
  const uint32_t b0 = bit(ty, 4) ^ bit(x, 3);
  const uint32_t b1 = bit(ty, 3) ^ bit(x, 4);
  return b0 | b1 << 1;
}

bool is_bank_swapped(uint32_t tileMode) {
  return tileMode == 8 || tileMode == 9 || tileMode == 10 || tileMode == 11 ||
         tileMode == 14 || tileMode == 15;
}

uint32_t rotation(uint32_t tileMode) {
  switch (tileMode) {
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 14:
    case 15: return kPipes * ((kBanks >> 1) - 1);
    case 12:
    case 13: return 1;  // 3D modes (not used for textures here)
    default: return 0;
  }
}

uint32_t bank_swapped_width(uint32_t tileMode, uint32_t bpp, uint32_t pitch) {
  if (!is_bank_swapped(tileMode)) {
    return 0;
  }
  constexpr uint32_t kSwapSize = 256, kRowSize = 2048, kSplitSize = 2048;
  const uint32_t bytesPerSample = 8 * bpp;
  const uint32_t samplesPerTile = kSplitSize / bytesPerSample;
  const uint32_t slicesPerTile =
      std::max<uint32_t>(1, 1 / (samplesPerTile ? samplesPerTile : 1));
  const uint32_t th = thickness(tileMode);
  const uint32_t bytesPerTileSlice = bytesPerSample / slicesPerTile;
  uint32_t factor = (tileMode == 9 || tileMode == 14) ? 2
                    : (tileMode == 10)                ? 4
                                                      : 1;
  (void)th;
  const uint32_t swapTiles = std::max<uint32_t>(1, (kSwapSize >> 1) / bpp);
  const uint32_t swapWidth = swapTiles * 8 * kBanks;
  // unused detail
  const uint32_t heightBytes =
      bytesPerTileSlice * (kPipes * 8 / factor) * kBanks * factor;
  (void)heightBytes;
  const uint32_t swapMax =
      kPipes * kBanks * kRowSize / (bytesPerTileSlice ? bytesPerTileSlice : 1);
  const uint32_t swapMin =
      kPipes * kSwapSize / (bytesPerTileSlice ? bytesPerTileSlice : 1);
  uint32_t w = std::min(swapWidth, swapMax);
  w = std::max(w, swapMin);
  while (w >= 2 * pitch && w > 1) {
    w >>= 1;
  }
  return w;
}

uint64_t addr_macro_tiled(uint32_t x, uint32_t y, uint32_t bpp, uint32_t pitch,
                          uint32_t height, uint32_t tileMode,
                          uint32_t pipeSwizzle, uint32_t bankSwizzle) {
  const uint32_t th = thickness(tileMode);
  const uint32_t microTileBits = bpp * th * 64;
  const uint32_t microTileBytes = microTileBits >> 3;
  (void)microTileBytes;
  const uint32_t pixelIndex = pixel_index_in_microtile(x, y, 0, bpp, tileMode);
  const uint64_t elemOffset = (static_cast<uint64_t>(bpp) * pixelIndex) >> 3;

  uint32_t pipe = pipe_wo_rotation(x, y);
  uint32_t bank = bank_wo_rotation(x, y);
  uint32_t bankPipe = pipe + kPipes * bank;
  const uint32_t swizzle = pipeSwizzle + kPipes * bankSwizzle;
  bankPipe ^= (swizzle + 0 * rotation(tileMode));
  bankPipe %= kPipes * kBanks;
  pipe = bankPipe % kPipes;
  bank = bankPipe / kPipes;

  uint32_t macroTilePitch = 8 * kBanks;
  uint32_t macroTileHeight = 8 * kPipes;
  if (tileMode == 5 || tileMode == 9) {
    macroTilePitch >>= 1;
    macroTileHeight <<= 1;
  } else if (tileMode == 6 || tileMode == 10) {
    macroTilePitch >>= 2;
    macroTileHeight <<= 2;
  }
  const uint32_t macroTilesPerRow = pitch / macroTilePitch;
  const uint64_t macroTileBytes =
      (static_cast<uint64_t>(th) * bpp * macroTileHeight * macroTilePitch + 7) /
      8;
  const uint32_t mtx = x / macroTilePitch, mty = y / macroTileHeight;
  const uint64_t macroTileOffset =
      (static_cast<uint64_t>(mtx) +
       static_cast<uint64_t>(macroTilesPerRow) * mty) *
      macroTileBytes;
  (void)height;

  if (is_bank_swapped(tileMode)) {
    static const uint32_t order[] = {0, 1, 3, 2, 6, 7, 5, 4, 0, 0};
    const uint32_t swapWidth = bank_swapped_width(tileMode, bpp, pitch);
    const uint32_t swapIndex = swapWidth ? macroTilePitch * mtx / swapWidth : 0;
    bank ^= order[swapIndex & (kBanks - 1)];
  }

  const uint64_t groupMask = (1u << kGroupBits) - 1;
  const uint32_t swizzleBits = kBankBits + kPipeBits;
  const uint64_t total = elemOffset + (macroTileOffset >> swizzleBits);
  const uint64_t high = (total & ~groupMask) << swizzleBits;
  const uint64_t low = total & groupMask;
  return static_cast<uint64_t>(bank) << (kPipeBits + kGroupBits) |
         static_cast<uint64_t>(pipe) << kGroupBits | low | high;
}

uint64_t addr_micro_tiled(uint32_t x, uint32_t y, uint32_t bpp, uint32_t pitch,
                          uint32_t tileMode) {
  const uint32_t th = thickness(tileMode);
  const uint64_t microTileBytes = (64ull * th * bpp + 7) / 8;
  const uint64_t microTileOffset =
      microTileBytes *
      ((x >> 3) + static_cast<uint64_t>(y >> 3) * (pitch >> 3));
  const uint32_t pixelIndex = pixel_index_in_microtile(x, y, 0, bpp, tileMode);
  return microTileOffset + ((static_cast<uint64_t>(bpp) * pixelIndex) >> 3);
}

}  // namespace

uint32_t gx2_bpp(uint32_t fmt) {
  switch (gx2_base_format(fmt)) {
    case 0x31:
    case 0x34: return 64;
    case 0x32:
    case 0x33:
    case 0x35: return 128;
    case 0x01: return 8;
    case 0x02:
    case 0x05:
    case 0x07:
    case 0x08:
    case 0x0A:
    case 0x0B:
    case 0x0C: return 16;
    case 0x0D:
    case 0x0E:
    case 0x0F:
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x19:
    case 0x1A:
    case 0x1B:
    case 0x1C: return 32;
    case 0x1D:
    case 0x1E:
    case 0x1F:
    case 0x20: return 64;
    case 0x22:
    case 0x23: return 128;
    default:
      throw FormatError("unsupported GX2 surface format 0x" + View::hex(fmt));
  }
}

Bytes gx2_untile(const Gx2Surface& s) {
  const bool bc = gx2_is_bcn(s.format);
  const uint32_t w = bc ? (s.width + 3) / 4 : s.width;
  const uint32_t h = bc ? (s.height + 3) / 4 : s.height;
  const uint32_t bpp = gx2_bpp(s.format);
  const uint32_t bytes = bpp / 8;
  const uint32_t pipeSwizzle = (s.swizzle >> 8) & 1;
  const uint32_t bankSwizzle = (s.swizzle >> 9) & 3;
  const uint32_t tileMode = s.tileMode;
  Bytes out(static_cast<size_t>(w) * h * bytes);
  for (uint32_t y = 0; y < h; ++y) {
    for (uint32_t x = 0; x < w; ++x) {
      uint64_t a;
      switch (tileMode) {
        case 0:
        case 1: a = (static_cast<uint64_t>(y) * s.pitch + x) * bytes; break;
        case 2:
        case 3: a = addr_micro_tiled(x, y, bpp, s.pitch, tileMode); break;
        default:
          a = addr_macro_tiled(x, y, bpp, s.pitch, h, tileMode, pipeSwizzle,
                               bankSwizzle);
          break;
      }
      if (a + bytes > s.imageSize) {
        throw FormatError("GX2 untile: address past image end");
      }
      std::memcpy(&out[(static_cast<size_t>(y) * w + x) * bytes], s.image + a,
                  bytes);
    }
  }
  return out;
}

namespace {

void rgb565(uint16_t c, uint8_t* o) {
  o[0] = static_cast<uint8_t>(((c >> 11) & 31) * 255 / 31);
  o[1] = static_cast<uint8_t>(((c >> 5) & 63) * 255 / 63);
  o[2] = static_cast<uint8_t>((c & 31) * 255 / 31);
}

// BCn blocks are little-endian.
inline uint16_t le16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0] | p[1] << 8);
}
inline uint32_t le32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0] | p[1] << 8 | p[2] << 16 |
                               static_cast<uint32_t>(p[3]) << 24);
}

void decode_bc1_color(const uint8_t* b, uint8_t out[16][4], bool allowAlpha) {
  uint16_t c0 = le16(b), c1 = le16(b + 2);
  uint8_t pal[4][4];
  rgb565(c0, pal[0]);
  rgb565(c1, pal[1]);
  pal[0][3] = pal[1][3] = 255;
  if (c0 > c1 || !allowAlpha) {
    for (int i = 0; i < 3; ++i) {
      pal[2][i] = static_cast<uint8_t>((2 * pal[0][i] + pal[1][i]) / 3);
      pal[3][i] = static_cast<uint8_t>((pal[0][i] + 2 * pal[1][i]) / 3);
    }
    pal[2][3] = pal[3][3] = 255;
  } else {
    for (int i = 0; i < 3; ++i) {
      pal[2][i] = static_cast<uint8_t>((pal[0][i] + pal[1][i]) / 2);
      pal[3][i] = 0;
    }
    pal[2][3] = 255;
    pal[3][3] = 0;
  }
  uint32_t idx = le32(b + 4);
  for (int i = 0; i < 16; ++i) {
    std::memcpy(out[i], pal[(idx >> (2 * i)) & 3], 4);
  }
}

void decode_bc4_channel(const uint8_t* b, uint8_t out[16]) {
  uint8_t a0 = b[0], a1 = b[1];
  uint8_t pal[8];
  pal[0] = a0;
  pal[1] = a1;
  if (a0 > a1) {
    for (int i = 1; i < 7; ++i) {
      pal[i + 1] = static_cast<uint8_t>(((7 - i) * a0 + i * a1) / 7);
    }
  } else {
    for (int i = 1; i < 5; ++i) {
      pal[i + 1] = static_cast<uint8_t>(((5 - i) * a0 + i * a1) / 5);
    }
    pal[6] = 0;
    pal[7] = 255;
  }
  uint64_t bits = 0;
  for (int i = 0; i < 6; ++i) {
    bits |= static_cast<uint64_t>(b[2 + i]) << (8 * i);
  }
  for (int i = 0; i < 16; ++i) {
    out[i] = pal[(bits >> (3 * i)) & 7];
  }
}

}  // namespace

Bytes bcn_decode_rgba8(const Bytes& blocks, uint32_t fmt, uint32_t w,
                       uint32_t h) {
  const uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4;
  const uint32_t base = gx2_base_format(fmt);
  const uint32_t blockBytes = (base == 0x31 || base == 0x34) ? 8 : 16;
  if (blocks.size() < static_cast<size_t>(bw) * bh * blockBytes) {
    throw FormatError("BCn data too small");
  }
  Bytes out(static_cast<size_t>(w) * h * 4);
  uint8_t px[16][4];
  for (uint32_t by = 0; by < bh; ++by) {
    for (uint32_t bx = 0; bx < bw; ++bx) {
      const uint8_t* b =
          &blocks[(static_cast<size_t>(by) * bw + bx) * blockBytes];
      switch (base) {
        case 0x31: decode_bc1_color(b, px, true); break;
        case 0x32: {
          decode_bc1_color(b + 8, px, false);
          for (int i = 0; i < 16; ++i) {
            uint8_t a4 = (b[i / 2] >> ((i & 1) * 4)) & 15;
            px[i][3] = static_cast<uint8_t>(a4 * 17);
          }
          break;
        }
        case 0x33: {
          uint8_t a[16];
          decode_bc4_channel(b, a);
          decode_bc1_color(b + 8, px, false);
          for (int i = 0; i < 16; ++i) {
            px[i][3] = a[i];
          }
          break;
        }
        case 0x34: {
          uint8_t r[16];
          decode_bc4_channel(b, r);
          for (int i = 0; i < 16; ++i) {
            px[i][0] = px[i][1] = px[i][2] = r[i];
            px[i][3] = 255;
          }
          break;
        }
        case 0x35: {
          uint8_t r[16], g[16];
          decode_bc4_channel(b, r);
          decode_bc4_channel(b + 8, g);
          for (int i = 0; i < 16; ++i) {
            px[i][0] = r[i];
            px[i][1] = g[i];
            px[i][2] = 0;
            px[i][3] = 255;
          }
          break;
        }
        default: throw FormatError("not a BCn format");
      }
      for (int i = 0; i < 16; ++i) {
        const uint32_t x = bx * 4 + (i & 3), y = by * 4 + (i >> 2);
        if (x < w && y < h) {
          std::memcpy(&out[(static_cast<size_t>(y) * w + x) * 4], px[i], 4);
        }
      }
    }
  }
  return out;
}

}  // namespace hd
