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

// Returns how many slices a micro tile of this tile mode spans (1 for the thin
// modes).
uint32_t thickness(uint32_t tile_mode) {
  switch (tile_mode) {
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

// Returns the index of element (x, y, slice z) inside its 8x8 micro tile: the
// coordinate bits interleaved in the order addrlib uses for `bpp`.
uint32_t pixel_index_in_microtile(uint32_t x, uint32_t y, uint32_t z,
                                  uint32_t bpp, uint32_t tile_mode) {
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
  const uint32_t th = thickness(tile_mode);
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

// These return the pipe and the bank of element (x, y) before swizzle and
// rotation are applied.
uint32_t pipe_wo_rotation(uint32_t x, uint32_t y) {
  return bit(y, 3) ^ bit(x, 3);
}

uint32_t bank_wo_rotation(uint32_t x, uint32_t y) {
  const uint32_t ty = y / kPipes;
  const uint32_t b0 = bit(ty, 4) ^ bit(x, 3);
  const uint32_t b1 = bit(ty, 3) ^ bit(x, 4);
  return b0 | b1 << 1;
}

// True for the bank-swapped macro tile modes.
bool is_bank_swapped(uint32_t tile_mode) {
  return tile_mode == 8 || tile_mode == 9 || tile_mode == 10 ||
         tile_mode == 11 || tile_mode == 14 || tile_mode == 15;
}

// Returns the per-slice pipe/bank rotation of a tile mode (addr_macro_tiled
// reads slice 0 only, where it adds nothing).
uint32_t rotation(uint32_t tile_mode) {
  switch (tile_mode) {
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

// Returns the width in elements after which a bank-swapped mode swaps banks;
// 0 for the other modes.
uint32_t bank_swapped_width(uint32_t tile_mode, uint32_t bpp, uint32_t pitch) {
  if (!is_bank_swapped(tile_mode)) {
    return 0;
  }
  constexpr uint32_t kSwapSize = 256, kRowSize = 2048, kSplitSize = 2048;
  const uint32_t bytes_per_sample = 8 * bpp;
  const uint32_t samples_per_tile = kSplitSize / bytes_per_sample;
  const uint32_t slices_per_tile =
      std::max<uint32_t>(1, 1 / (samples_per_tile ? samples_per_tile : 1));
  const uint32_t th = thickness(tile_mode);
  const uint32_t bytes_per_tile_slice = bytes_per_sample / slices_per_tile;
  uint32_t factor = (tile_mode == 9 || tile_mode == 14) ? 2
                    : (tile_mode == 10)                 ? 4
                                                        : 1;
  (void)th;
  const uint32_t swap_tiles = std::max<uint32_t>(1, (kSwapSize >> 1) / bpp);
  const uint32_t swap_width = swap_tiles * 8 * kBanks;
  // unused detail
  const uint32_t height_bytes =
      bytes_per_tile_slice * (kPipes * 8 / factor) * kBanks * factor;
  (void)height_bytes;
  const uint32_t swap_max = kPipes * kBanks * kRowSize /
                            (bytes_per_tile_slice ? bytes_per_tile_slice : 1);
  const uint32_t swap_min =
      kPipes * kSwapSize / (bytes_per_tile_slice ? bytes_per_tile_slice : 1);
  uint32_t w = std::min(swap_width, swap_max);
  w = std::max(w, swap_min);
  while (w >= 2 * pitch && w > 1) {
    w >>= 1;
  }
  return w;
}

// Returns the byte offset of element (x, y) of slice 0 in a macro-tiled
// surface. `height` is not used.
uint64_t addr_macro_tiled(uint32_t x, uint32_t y, uint32_t bpp, uint32_t pitch,
                          uint32_t height, uint32_t tile_mode,
                          uint32_t pipe_swizzle, uint32_t bank_swizzle) {
  const uint32_t th = thickness(tile_mode);
  const uint32_t micro_tile_bits = bpp * th * 64;
  const uint32_t micro_tile_bytes = micro_tile_bits >> 3;
  (void)micro_tile_bytes;
  const uint32_t pixel_index =
      pixel_index_in_microtile(x, y, 0, bpp, tile_mode);
  const uint64_t elem_offset = (static_cast<uint64_t>(bpp) * pixel_index) >> 3;

  uint32_t pipe = pipe_wo_rotation(x, y);
  uint32_t bank = bank_wo_rotation(x, y);
  uint32_t bank_pipe = pipe + kPipes * bank;
  const uint32_t swizzle = pipe_swizzle + kPipes * bank_swizzle;
  bank_pipe ^= (swizzle + 0 * rotation(tile_mode));
  bank_pipe %= kPipes * kBanks;
  pipe = bank_pipe % kPipes;
  bank = bank_pipe / kPipes;

  uint32_t macro_tile_pitch = 8 * kBanks;
  uint32_t macro_tile_height = 8 * kPipes;
  if (tile_mode == 5 || tile_mode == 9) {
    macro_tile_pitch >>= 1;
    macro_tile_height <<= 1;
  } else if (tile_mode == 6 || tile_mode == 10) {
    macro_tile_pitch >>= 2;
    macro_tile_height <<= 2;
  }
  const uint32_t macro_tiles_per_row = pitch / macro_tile_pitch;
  const uint64_t macro_tile_bytes =
      (static_cast<uint64_t>(th) * bpp * macro_tile_height * macro_tile_pitch +
       7) /
      8;
  const uint32_t mtx = x / macro_tile_pitch, mty = y / macro_tile_height;
  const uint64_t macro_tile_offset =
      (static_cast<uint64_t>(mtx) +
       static_cast<uint64_t>(macro_tiles_per_row) * mty) *
      macro_tile_bytes;
  (void)height;

  if (is_bank_swapped(tile_mode)) {
    static const uint32_t kOrder[] = {0, 1, 3, 2, 6, 7, 5, 4, 0, 0};
    const uint32_t swap_width = bank_swapped_width(tile_mode, bpp, pitch);
    const uint32_t swap_index =
        swap_width ? macro_tile_pitch * mtx / swap_width : 0;
    bank ^= kOrder[swap_index & (kBanks - 1)];
  }

  const uint64_t group_mask = (1u << kGroupBits) - 1;
  const uint32_t swizzle_bits = kBankBits + kPipeBits;
  const uint64_t total = elem_offset + (macro_tile_offset >> swizzle_bits);
  const uint64_t high = (total & ~group_mask) << swizzle_bits;
  const uint64_t low = total & group_mask;
  return static_cast<uint64_t>(bank) << (kPipeBits + kGroupBits) |
         static_cast<uint64_t>(pipe) << kGroupBits | low | high;
}

// Returns the byte offset of element (x, y) of slice 0 in a micro-tiled
// surface.
uint64_t addr_micro_tiled(uint32_t x, uint32_t y, uint32_t bpp, uint32_t pitch,
                          uint32_t tile_mode) {
  const uint32_t th = thickness(tile_mode);
  const uint64_t micro_tile_bytes = (64ull * th * bpp + 7) / 8;
  const uint64_t micro_tile_offset =
      micro_tile_bytes *
      ((x >> 3) + static_cast<uint64_t>(y >> 3) * (pitch >> 3));
  const uint32_t pixel_index =
      pixel_index_in_microtile(x, y, 0, bpp, tile_mode);
  return micro_tile_offset + ((static_cast<uint64_t>(bpp) * pixel_index) >> 3);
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
  const uint32_t pipe_swizzle = (s.swizzle >> 8) & 1;
  const uint32_t bank_swizzle = (s.swizzle >> 9) & 3;
  const uint32_t tile_mode = s.tile_mode;
  Bytes out(static_cast<size_t>(w) * h * bytes);
  for (uint32_t y = 0; y < h; ++y) {
    for (uint32_t x = 0; x < w; ++x) {
      uint64_t a;
      switch (tile_mode) {
        case 0:
        case 1: a = (static_cast<uint64_t>(y) * s.pitch + x) * bytes; break;
        case 2:
        case 3: a = addr_micro_tiled(x, y, bpp, s.pitch, tile_mode); break;
        default:
          a = addr_macro_tiled(x, y, bpp, s.pitch, h, tile_mode, pipe_swizzle,
                               bank_swizzle);
          break;
      }
      if (a + bytes > s.image_size) {
        throw FormatError("GX2 untile: address past image end");
      }
      std::memcpy(&out[(static_cast<size_t>(y) * w + x) * bytes], s.image + a,
                  bytes);
    }
  }
  return out;
}

namespace {

// Expands an RGB565 colour into o[0..2]; o[3] is left alone.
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

// Decodes one BC1 colour block (8 bytes) into 16 RGBA texels. With
// `allow_alpha` false (the colour half of BC2 / BC3) it always uses the
// four-colour mode.
void decode_bc1_color(const uint8_t* b, uint8_t out[16][4], bool allow_alpha) {
  uint16_t c0 = le16(b), c1 = le16(b + 2);
  uint8_t pal[4][4];
  rgb565(c0, pal[0]);
  rgb565(c1, pal[1]);
  pal[0][3] = pal[1][3] = 255;
  if (c0 > c1 || !allow_alpha) {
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

// Decodes one BC4 block (8 bytes) into 16 values of one channel.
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
  const uint32_t block_bytes = (base == 0x31 || base == 0x34) ? 8 : 16;
  if (blocks.size() < static_cast<size_t>(bw) * bh * block_bytes) {
    throw FormatError("BCn data too small");
  }
  Bytes out(static_cast<size_t>(w) * h * 4);
  uint8_t px[16][4];
  for (uint32_t by = 0; by < bh; ++by) {
    for (uint32_t bx = 0; bx < bw; ++bx) {
      const uint8_t* b =
          &blocks[(static_cast<size_t>(by) * bw + bx) * block_bytes];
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
