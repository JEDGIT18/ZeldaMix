// Wind Waker HD's own item icons for the WW item ring
// (ww_link/ww_items/item_ring.cc), converted from the player's dump.
//
// TP's item icons are 48x48 textures read into 0xC00-byte buffers
// (d_meter2_info.cpp readItemTexture: the ring, the X/Y HUD, the explanation
// window all allocate 0xC00 per layer), so each WW icon is written as a 48x48
// GameCube CI8 texture with a 256-colour RGB5A3 palette (0x20 header + 0x200
// palette + 0x900 texels = 0x920 bytes) - a ResTIMG TP's J2DPicture draws as it
// is.
//
// Sources (permanent_2d_<lang>.pack): BtnItemIcon_00 Icon128_NN (128x128, the
// Item menu's icons) for the items, BtnCollectIconMask_00 CollectIconMask_00
// (the Collection screen's Hero's Charm, worn: blue eyes; _01 = not worn) for
// the Hero's Charm (Icon128_28 is the Joy Pendant), Arrow_00
// Fire/Ice/LightArrow_00 (WWHD's arrow-type tiles shown while aiming the bow)
// for the magic arrows, and the Hero's Bow icon with that arrow tile in its
// corner for the bow combined with a magic arrow.
#include "wwhd_converter/item_icons.h"

#include "wwhd_converter/yaz0_sarc.h"
#include "wwhd_converter/bflim_texture.h"
#include "wwhd_converter/j3d_writer.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>  // NOLINT(build/c++17): STYLE.md exception 7
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace hd {
namespace {

// An image being prepared for an icon, in float colour.
struct Img {
  int w = 0, h = 0;
  std::vector<float> px;  // premultiplied RGBA 0..1
  float* at(int x, int y) { return &px[(static_cast<size_t>(y) * w + x) * 4]; }
  const float* at(int x, int y) const {
    return &px[(static_cast<size_t>(y) * w + x) * 4];
  }
};

// Converts a decoded BFLIM to a premultiplied Img.
Img FromRgba(const BflimImage& b) {
  Img i;
  i.w = static_cast<int>(b.width);
  i.h = static_cast<int>(b.height);
  i.px.resize(static_cast<size_t>(i.w) * i.h * 4);
  for (size_t p = 0; p < static_cast<size_t>(i.w) * i.h; ++p) {
    const float a = b.rgba[p * 4 + 3] / 255.0f;
    for (int c = 0; c < 3; ++c) {
      i.px[p * 4 + c] = b.rgba[p * 4 + c] / 255.0f * a;
    }
    i.px[p * 4 + 3] = a;
  }
  return i;
}

// area-average resample of a source rectangle into a dw x dh image
// (premultiplied: no dark fringes)
Img Resample(const Img& s, float sx0, float sy0, float sw, float sh, int dw,
             int dh) {
  Img d;
  d.w = dw;
  d.h = dh;
  d.px.assign(static_cast<size_t>(dw) * dh * 4, 0.0f);
  const float fx = sw / dw, fy = sh / dh;
  for (int y = 0; y < dh; ++y) {
    for (int x = 0; x < dw; ++x) {
      const float x0 = sx0 + x * fx, x1 = x0 + fx, y0 = sy0 + y * fy,
                  y1 = y0 + fy;
      float acc[4] = {0, 0, 0, 0}, wsum = 0;
      for (int yy = static_cast<int>(std::floor(y0));
           yy < static_cast<int>(std::ceil(y1)); ++yy) {
        if (yy < 0 || yy >= s.h) {
          continue;
        }
        const float wy = std::min(y1, static_cast<float>(yy + 1)) -
                         std::max(y0, static_cast<float>(yy));
        for (int xx = static_cast<int>(std::floor(x0));
             xx < static_cast<int>(std::ceil(x1)); ++xx) {
          if (xx < 0 || xx >= s.w) {
            continue;
          }
          const float wgt = wy * (std::min(x1, static_cast<float>(xx + 1)) -
                                  std::max(x0, static_cast<float>(xx)));
          const float* p = s.at(xx, yy);
          for (int c = 0; c < 4; ++c) {
            acc[c] += p[c] * wgt;
          }
          wsum += wgt;
        }
      }
      float* q = d.at(x, y);
      // outside the source counts as transparent (a non-square source centred
      // in a square)
      const float area = fx * fy;
      for (int c = 0; c < 4; ++c) {
        q[c] = wsum > 0 ? acc[c] / area : 0.0f;
      }
    }
  }
  return d;
}

// fit a whole image (keeping its aspect) centred in a size x size square
Img Fit(const Img& s, int size) {
  const float side = static_cast<float>(std::max(s.w, s.h));
  return Resample(s, (s.w - side) * 0.5f, (s.h - side) * 0.5f, side, side, size,
                  size);
}

// "over" composite of `top` placed at (ox, oy) on `base` (premultiplied)
void Over(Img& base, const Img& top, int ox, int oy) {
  for (int y = 0; y < top.h; ++y) {
    for (int x = 0; x < top.w; ++x) {
      const int bx = ox + x, by = oy + y;
      if (bx < 0 || by < 0 || bx >= base.w || by >= base.h) {
        continue;
      }
      const float* t = top.at(x, y);
      float* b = base.at(bx, by);
      for (int c = 0; c < 4; ++c) {
        b[c] = t[c] + b[c] * (1.0f - t[3]);
      }
    }
  }
}

// ---- GameCube RGB5A3 + CI8 ----
// Encodes 8-bit RGBA as RGB5A3: 5:5:5 when alpha is 0xF0 or more (opaque),
// else 3:4:4:4.
uint16_t Rgb5A3(int r, int g, int b, int a) {
  if (a >= 0xF0) {
    return static_cast<uint16_t>(0x8000 | ((r >> 3) << 10) | ((g >> 3) << 5) |
                                 (b >> 3));
  }
  return static_cast<uint16_t>(((a >> 5) << 12) | ((r >> 4) << 8) |
                               ((g >> 4) << 4) | (b >> 4));
}
// Decodes RGB5A3 back to 8-bit RGBA.
std::array<int, 4> Rgb5A3Rgba(uint16_t v) {
  if (v & 0x8000) {
    auto e5 = [](int c) { return (c << 3) | (c >> 2); };
    return {e5((v >> 10) & 31), e5((v >> 5) & 31), e5(v & 31), 255};
  }
  auto e4 = [](int c) { return c * 17; };
  const int a = (v >> 12) & 7;
  return {e4((v >> 8) & 15), e4((v >> 4) & 15), e4(v & 15),
          (a << 5) | (a << 2) | (a >> 1)};
}

// One distinct colour (straight RGBA) and how many pixels have it.
struct Px {
  int c[4];
  int n;
};

// median cut over the icon's colours (straight RGBA), 255 boxes + index 0 =
// fully transparent
std::vector<std::array<int, 4>> MedianCut(std::vector<Px> cols, int boxes) {
  struct Box {
    size_t b, e;
  };
  std::vector<Box> bs{{0, cols.size()}};
  auto range = [&](const Box& bx, int ch) {
    int lo = 999, hi = -1;
    for (size_t i = bx.b; i < bx.e; ++i) {
      lo = std::min(lo, cols[i].c[ch]), hi = std::max(hi, cols[i].c[ch]);
    }
    return hi - lo;
  };
  while (static_cast<int>(bs.size()) < boxes) {
    int best = -1, best_ch = 0, best_r = 0;
    for (int i = 0; i < static_cast<int>(bs.size()); ++i) {
      if (bs[i].e - bs[i].b < 2) {
        continue;
      }
      for (int ch = 0; ch < 4; ++ch) {
        // alpha edges matter on the frame
        const int r = range(bs[i], ch) * (ch == 3 ? 2 : 1);
        if (r > best_r) {
          best = i, best_ch = ch, best_r = r;
        }
      }
    }
    if (best < 0) {
      break;
    }
    Box bx = bs[best];
    std::sort(
        cols.begin() + bx.b, cols.begin() + bx.e,
        [&](const Px& a, const Px& b) { return a.c[best_ch] < b.c[best_ch]; });
    size_t total = 0, half = 0, mid = bx.b + 1;
    for (size_t i = bx.b; i < bx.e; ++i) {
      total += cols[i].n;
    }
    for (size_t i = bx.b; i < bx.e - 1; ++i) {
      half += cols[i].n;
      if (half * 2 >= total) {
        mid = i + 1;
        break;
      }
    }
    bs[best] = {bx.b, mid};
    bs.push_back({mid, bx.e});
  }
  std::vector<std::array<int, 4>> pal;
  for (const Box& bx : bs) {
    double s[4] = {0, 0, 0, 0};
    size_t n = 0;
    for (size_t i = bx.b; i < bx.e; ++i) {
      for (int ch = 0; ch < 4; ++ch) {
        s[ch] += static_cast<double>(cols[i].c[ch]) * cols[i].n;
      }
      n += cols[i].n;
    }
    if (n == 0) {
      continue;
    }
    pal.push_back(
        {static_cast<int>(s[0] / n + 0.5), static_cast<int>(s[1] / n + 0.5),
         static_cast<int>(s[2] / n + 0.5), static_cast<int>(s[3] / n + 0.5)});
  }
  return pal;
}

// Returns `img` as a CI8 BTI: a 0x20-byte header, a 256-entry RGB5A3 palette,
// then the texels in 8x4 tiles. Index 0 is transparent (pixels under alpha
// 16); the palette holds the image's own RGB5A3 colours when there are at most
// 255, else a median cut. The width must be a multiple of 8 and the height of
// 4.
Bytes WriteCi8(const Img& img) {
  const int w = img.w, h = img.h;
  std::vector<std::array<int, 4>> straight(static_cast<size_t>(w) * h);
  std::map<uint16_t, int> uniq;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const float* p = img.at(x, y);
      const float a = std::clamp(p[3], 0.0f, 1.0f);
      std::array<int, 4> c{0, 0, 0, 0};
      if (a > 0.0f) {
        for (int k = 0; k < 3; ++k) {
          c[k] = static_cast<int>(std::clamp(p[k] / a, 0.0f, 1.0f) * 255.0f +
                                  0.5f);
        }
        c[3] = static_cast<int>(a * 255.0f + 0.5f);
      }
      straight[static_cast<size_t>(y) * w + x] = c;
      if (c[3] >= 16) {
        ++uniq[Rgb5A3(c[0], c[1], c[2], c[3])];
      }
    }
  }
  std::vector<uint16_t> pal{0x0000};  // index 0: fully transparent
  if (uniq.size() <= 255) {
    for (auto& kv : uniq) {
      pal.push_back(kv.first);
    }
  } else {
    std::vector<Px> cols;
    for (auto& kv : uniq) {
      const auto c = Rgb5A3Rgba(kv.first);
      cols.push_back({{c[0], c[1], c[2], c[3]}, kv.second});
    }
    for (const auto& c : MedianCut(cols, 255)) {
      pal.push_back(Rgb5A3(c[0], c[1], c[2], c[3]));
    }
  }
  pal.resize(256, 0x0000);
  std::vector<std::array<int, 4>> pal_c(256);
  for (int i = 0; i < 256; ++i) {
    pal_c[i] = Rgb5A3Rgba(pal[i]);
  }
  auto nearest = [&](const std::array<int, 4>& c) {
    if (c[3] < 16) {
      return 0;
    }
    int best = 1;
    int32_t best_d = -1;
    for (int i = 1; i < 256; ++i) {
      int32_t d = 0;
      for (int k = 0; k < 4; ++k) {
        const int32_t e = (c[k] - pal_c[i][k]) * (k == 3 ? 2 : 1);
        d += e * e;
      }
      if (best_d < 0 || d < best_d) {
        best = i, best_d = d;
      }
    }
    return best;
  };
  Bytes out(0x20 + 0x200 + static_cast<size_t>(w) * h, 0);
  auto be16 = [&](size_t o, uint16_t v) {
    out[o] = static_cast<uint8_t>(v >> 8);
    out[o + 1] = static_cast<uint8_t>(v);
  };
  auto be32 = [&](size_t o, uint32_t v) {
    for (int k = 0; k < 4; ++k) {
      out[o + k] = static_cast<uint8_t>(v >> (24 - 8 * k));
    }
  };
  out[0x00] = 9;  // GX_TF_C8
  out[0x01] = 2;  // translucent
  be16(0x02, static_cast<uint16_t>(w));
  be16(0x04, static_cast<uint16_t>(h));
  out[0x06] = 0;  // clamp
  out[0x07] = 0;
  out[0x08] = 1;  // index texture
  out[0x09] = 2;  // GX_TL_RGB5A3
  be16(0x0A, 256);
  be32(0x0C, 0x20);  // palette right after the header
  out[0x14] = 1;     // linear min / mag
  out[0x15] = 1;
  out[0x18] = 1;  // mipmap count
  be32(0x1C, 0x220);
  for (int i = 0; i < 256; ++i) {
    be16(0x20 + 2 * static_cast<size_t>(i), pal[i]);
  }
  // C8 texels: 8x4 tiles, row-major tiles, row-major texels inside
  size_t o = 0x220;
  for (int ty = 0; ty < h; ty += 4) {
    for (int tx = 0; tx < w; tx += 8) {
      for (int y = ty; y < ty + 4; ++y) {
        for (int x = tx; x < tx + 8; ++x) {
          out[o++] = static_cast<uint8_t>(
              nearest(straight[static_cast<size_t>(y) * w + x]));
        }
      }
    }
  }
  return out;
}

// Reads the dump's permanent_2d_UsEnglish.pack, else the first other
// permanent_2d_*.pack. Throws FormatError when there is none.
Bytes FindPack(const std::string& game_dir) {
  const fs::path dir = fs::path(game_dir) / "content" / "Common" / "Pack";
  const fs::path en = dir / "permanent_2d_UsEnglish.pack";
  if (fs::exists(en)) {
    return ReadWholeFile(en.string());
  }
  std::error_code ec;
  for (const auto& e : fs::directory_iterator(dir, ec)) {
    const std::string n = e.path().filename().string();
    if (n.rfind("permanent_2d_", 0) == 0 && e.path().extension() == ".pack") {
      return ReadWholeFile(e.path().string());
    }
  }
  throw FormatError("no permanent_2d pack in " + dir.string());
}

// an image cropped to what it draws (1 px kept around it): WWHD's icons have a
// wide empty margin, so fitted into TP's 48 x 48 they came out smaller than
// TP's own icons (critic r1)
Img Crop(const Img& img) {
  int x0 = img.w, y0 = img.h, x1 = -1, y1 = -1;
  for (int y = 0; y < img.h; ++y) {
    for (int x = 0; x < img.w; ++x) {
      if (img.at(x, y)[3] > 0.05f) {
        x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x),
        y1 = std::max(y1, y);
      }
    }
  }
  if (x1 < x0) {
    return img;
  }
  const int w = x1 - x0 + 3, h = y1 - y0 + 3;
  return Resample(img, static_cast<float>(x0 - 1), static_cast<float>(y0 - 1),
                  static_cast<float>(w), static_cast<float>(h), w, h);
}

// Decodes BFLIM `inner` of archive `szs` in the 2D pack, cropped.
Img BflimFrom(const Bytes& pack, const std::string& szs,
              const std::string& inner) {
  return Crop(FromRgba(BflimDecode(SarcGet(SarcGet(pack, szs), inner))));
}

// WWHD's arrow tiles (Arrow_00) are the arrowhead on a translucent lavender
// tile with a light frame; on the ring the arrow sits alone like the other
// icons (user pick 2026-10-30): the tile (alpha < 240) goes, and opaque pixels
// are faded by how much of the tile's lavender they hold (blue above red and
// green), then the arrow is cropped to its own bounds.
Img ArrowFrom(const Bytes& pack, const std::string& inner) {
  BflimImage b = BflimDecode(SarcGet(SarcGet(pack, "Arrow_00.szs"), inner));
  // WWHD's Fire Arrow head is dark grey (its flames are an effect): on TP's bow
  // it read as nothing, so its grey parts take a fire ramp by their brightness,
  // dark red to orange (user pick 2026-10-30); the gold tail stays
  const bool fire = inner.find("FireArrow") != std::string::npos;
  for (size_t p = 0; p + 3 < b.rgba.size(); p += 4) {
    const int r = b.rgba[p], g = b.rgba[p + 1], bl = b.rgba[p + 2],
              a = b.rgba[p + 3];
    if (a < 240) {
      b.rgba[p + 3] = 0;
      continue;
    }
    const float t = std::clamp((bl - std::max(r, g) - 12) / 25.0f, 0.0f, 1.0f);
    b.rgba[p + 3] = static_cast<uint8_t>(a * (1.0f - t));
    const int mx = std::max(r, std::max(g, bl)),
              mn = std::min(r, std::min(g, bl));
    // grey (the head and its outline), not the gold tail
    if (fire && mx - mn < 40) {
      const float l = mx / 255.0f;
      // keep the black outline dark
      const float k = std::clamp((l - 0.08f) / 0.75f, 0.0f, 1.0f);
      b.rgba[p] = static_cast<uint8_t>(std::min(255.0f, 110.0f + k * 145.0f));
      b.rgba[p + 1] =
          static_cast<uint8_t>(std::min(255.0f, 15.0f + k * k * 140.0f));
      b.rgba[p + 2] =
          static_cast<uint8_t>(std::min(255.0f, 5.0f + k * k * 50.0f));
    }
  }
  return Crop(FromRgba(b));
}

// ---- WWHD's own item text (message*.msbt, UTF-16 + control tags): the
// item-get message's descriptive sentences, without the "You got..." line and
// any sentence that shows a button (tag group 3) or talks about the GamePad /
// Items screen, rewrapped for TP's info window, in TP's single-byte (Latin-1)
// font encoding ----
//
// A message file (MSBT): its labels and its TXT2 block. The constructor throws
// FormatError when the header is not MsgStdBn.
struct Msbt {
  Bytes d;
  bool be = true;  // byte order, from the header's byte-order mark
  std::map<std::string, uint32_t> labels;  // label -> message index
  size_t txt = 0;      // offset of the TXT2 block's data; 0 when there is none
  uint32_t count = 0;  // messages in TXT2
  // These read a value at `o` in the file's byte order.
  uint32_t U32(size_t o) const {
    return be ? (static_cast<uint32_t>(d[o]) << 24 |
                 static_cast<uint32_t>(d[o + 1]) << 16 |
                 static_cast<uint32_t>(d[o + 2]) << 8 | d[o + 3])
              : (static_cast<uint32_t>(d[o + 3]) << 24 |
                 static_cast<uint32_t>(d[o + 2]) << 16 |
                 static_cast<uint32_t>(d[o + 1]) << 8 | d[o]);
  }
  uint16_t U16(size_t o) const {
    return be ? static_cast<uint16_t>(d[o] << 8 | d[o + 1])
              : static_cast<uint16_t>(d[o + 1] << 8 | d[o]);
  }
  explicit Msbt(Bytes b) : d(std::move(b)) {
    if (d.size() < 0x20 || std::memcmp(d.data(), "MsgStdBn", 8) != 0) {
      throw FormatError("msbt: bad header");
    }
    be = d[8] == 0xFE;
    const int n = U16(0x0E);
    size_t off = 0x20;
    for (int i = 0; i < n && off + 0x10 <= d.size(); ++i) {
      const uint32_t sz = U32(off + 4);
      const size_t body = off + 0x10;
      if (std::memcmp(&d[off], "LBL1", 4) == 0) {
        const uint32_t slots = U32(body);
        for (uint32_t k = 0; k < slots; ++k) {
          const uint32_t nl = U32(body + 4 + 8 * k), lo = U32(body + 8 + 8 * k);
          size_t p = body + lo;
          for (uint32_t m = 0; m < nl; ++m) {
            const int len = d[p];
            labels[std::string(reinterpret_cast<const char*>(&d[p + 1]), len)] =
                U32(p + 1 + len);
            p += 5 + len;
          }
        }
      } else if (std::memcmp(&d[off], "TXT2", 4) == 0) {
        txt = body;
        count = U32(body);
      }
      off = (body + sz + 15) & ~static_cast<size_t>(15);
    }
  }
  // the message as text: a button tag (group 3) -> 1, other control tags
  // dropped
  std::u16string get(const std::string& label) const {
    auto it = labels.find(label);
    if (it == labels.end() || txt == 0 || it->second >= count) {
      return {};
    }
    size_t p = txt + U32(txt + 4 + 4 * it->second);
    std::u16string out;
    while (p + 1 < d.size()) {
      const uint16_t c = U16(p);
      if (c == 0) {
        break;
      }
      if (c == 0x0E) {
        const uint16_t grp = U16(p + 2), len = U16(p + 6);
        if (grp == 3) {
          out.push_back(static_cast<char16_t>(1));
        }
        p += 8 + len;
        continue;
      }
      if (c == 0x0F) {
        p += 6;
        continue;
      }
      out.push_back(static_cast<char16_t>(c));
      p += 2;
    }
    return out;
  }
};

// Returns message `m` as the info window's text (see the section comment
// above Msbt): Latin-1, only the sentences that pass the filter, lines wrapped
// at 34 characters.
std::string CleanText(const std::u16string& m) {
  std::string s;  // one line
  for (char16_t c : m) {
    if (c == u'\n') {
      c = u' ';
    }
    if (c == 0x2019 || c == 0x2018) {
      c = u'\'';
    }
    if (c == 0x201C || c == 0x201D) {
      c = u'"';
    }
    if (c == 0x2026) {
      s += "...";
      continue;
    }
    // (1 = a button; Latin-1 = TP's Western font)
    if (c < 0x100) {
      s += static_cast<char>(static_cast<uint8_t>(c));
    }
  }
  std::vector<std::string> keep;  // sentences
  size_t st = 0;
  for (size_t i = 0; i <= s.size(); ++i) {
    const bool end =
        i == s.size() || ((s[i] == '.' || s[i] == '!' || s[i] == '?') &&
                          (i + 1 == s.size() || s[i + 1] == ' '));
    if (!end) {
      continue;
    }
    std::string sent = s.substr(st, i - st + (i < s.size() ? 1 : 0));
    st = i + 1;
    while (!sent.empty() && sent.front() == ' ') {
      sent.erase(sent.begin());
    }
    for (size_t k; (k = sent.find("  ")) != std::string::npos;) {
      sent.replace(k, 2, " ");
    }
    if (sent.size() < 3) {
      continue;
    }
    bool drop = sent.find(static_cast<char>(1)) != std::string::npos;
    for (const char* bad :
         {"You got", "You received", "GamePad", "Items screen", "Touch",
          "Do it now", "Set it to"}) {
      drop = drop || sent.find(bad) != std::string::npos;
    }
    if (!drop) {
      keep.push_back(sent);
    }
  }
  std::string out, line;  // wrapped at 34 characters (TP's item explanations)
  for (const std::string& sent : keep) {
    size_t a = 0;
    while (a < sent.size()) {
      size_t b = sent.find(' ', a);
      if (b == std::string::npos) {
        b = sent.size();
      }
      const std::string w = sent.substr(a, b - a);
      if (!line.empty() && line.size() + 1 + w.size() > 34) {
        out += line + "\n";
        line.clear();
      }
      if (!w.empty()) {
        line += (line.empty() ? "" : " ") + w;
      }
      a = b + 1;
    }
  }
  if (!line.empty()) {
    out += line;
  }
  return out;
}

}  // namespace

const ItemIcon kItemIcons[] = {
    // name (icons/<name>.bti), archive, texture (the WW item ring's item order:
    // ww_link/ww_items/item_ring.h), and the
    // text: the item-get message (message.msbt) or, for Fire / Ice Arrows,
    // message4 12005
    {"ww_deku_leaf", "BtnItemIcon_00.szs", "timg/Icon128_22^l.bflim", 1,
     "00153"},
    {"ww_skull_hammer", "BtnItemIcon_00.szs", "timg/Icon128_20^l.bflim", 1,
     "00152"},
    {"ww_fire_arrow", "Arrow_00.szs", "timg/FireArrow_00^l.bflim", 4, "12005"},
    {"ww_ice_arrow", "Arrow_00.szs", "timg/IceArrow_00^l.bflim", 4, "12005"},
    {"ww_light_arrow", "Arrow_00.szs", "timg/LightArrow_00^l.bflim", 1,
     "00155"},
    {"ww_telescope", "BtnItemIcon_00.szs", "timg/Icon128_10^l.bflim", 1,
     "00133"},
    {"ww_grappling_hook", "BtnItemIcon_00.szs", "timg/Icon128_11^l.bflim", 1,
     "00138"},
    {"ww_heros_charm", "BtnCollectIconMask_00.szs",
     "timg/CollectIconMask_00^l.bflim", 1, "00168"},
};
const int kItemIconCount =
    static_cast<int>(sizeof(kItemIcons) / sizeof(kItemIcons[0]));

void ConvertItemIcons(const std::string& game_dir, const std::string& out_dir) {
  const Bytes pack = FindPack(game_dir);
  const fs::path out = fs::path(out_dir) / "icons";
  constexpr int kSize = 48;
  for (const ItemIcon& ic : kItemIcons) {
    const bool arrow = std::strcmp(ic.szs, "Arrow_00.szs") == 0;
    const Img src =
        arrow ? ArrowFrom(pack, ic.tex) : BflimFrom(pack, ic.szs, ic.tex);
    WriteWholeFile((out / (std::string(ic.name) + ".bti")).string(),
                   WriteCi8(Fit(src, kSize)));
  }
  // the info window's text (ww_link/ww_items/item_ring.cc writes its own short
  // lines when a file is missing)
  try {
    const Msbt m1(SarcGet(SarcGet(pack, "message_msbt.szs"), "message.msbt"));
    const Msbt m4(SarcGet(SarcGet(pack, "message4_msbt.szs"), "message4.msbt"));
    for (const ItemIcon& ic : kItemIcons) {
      const std::string t = CleanText((ic.msg_file == 4 ? m4 : m1).get(ic.msg));
      if (t.empty()) {
        continue;
      }
      WriteWholeFile((out / (std::string(ic.name) + ".txt")).string(),
                     Bytes(t.begin(), t.end()));
    }
  } catch (const std::exception&) {
  }
  // the bow combined with a magic arrow on X / Y: TP's own bow icon with the
  // arrow as a second layer, as TP draws its Bomb Arrows (bow + bomb, user pick
  // 2026-10-30): a 48 x 48 layer, the arrow in its lower middle (clear of the X
  // / Y letter at the left and the arrow count at the lower right)
  for (const char* a : {"fire", "ice", "light"}) {
    std::string tex = std::string("timg/") +
                      static_cast<char>(std::toupper(a[0])) + (a + 1) +
                      "Arrow_00^l.bflim";
    Img layer;
    layer.w = layer.h = kSize;
    layer.px.assign(static_cast<size_t>(kSize) * kSize * 4, 0.0f);
    Over(layer, Fit(ArrowFrom(pack, tex), 24), 14, 20);
    WriteWholeFile((out / ("ww_bow_" + std::string(a) + ".bti")).string(),
                   WriteCi8(layer));
  }
  // the Hero's Charm not worn (user pick 2026-11-02: the button shows the gold
  // mask worn, the black-eyed one off): the Collection screen's own "off" face,
  // CollectIconMask_01
  WriteWholeFile((out / "ww_heros_charm_off.bti").string(),
                 WriteCi8(Fit(BflimFrom(pack, "BtnCollectIconMask_00.szs",
                                        "timg/CollectIconMask_01^l.bflim"),
                              kSize)));
}

// Wind Waker HD's boss bar skull (permanent_2d LoopBossIcon_00.szs, the part
// L_LoopBossIcon_00 of BossHP_00): its skull, jaw and eye glow as RGBA8
// textures for ww_link/ww_items/heros_charm.cc (charm/*.bti; the bars
// themselves are plain colours)
void ConvertCharmHud(const std::string& game_dir, const std::string& out_dir) {
  const Bytes pack = FindPack(game_dir);
  const Bytes szs = SarcGet(pack, "LoopBossIcon_00.szs");
  const fs::path out = fs::path(out_dir) / "charm";
  const struct {
    const char* name;
    const char* tex;
  } kTex[] = {{"skull", "timg/MapBossIcon_00^q.bflim"},
              {"jaw", "timg/MapBossIcon_01^q.bflim"},
              {"eye", "timg/MapBossEye_00^t.bflim"}};
  for (const auto& t : kTex) {
    const BflimImage b = BflimDecode(SarcGet(szs, t.tex));
    j3d::Texture tx;
    tx.name = t.name;
    tx.format = j3d::GX_TF_RGBA8;
    tx.width = static_cast<uint16_t>(b.width);
    tx.height = static_cast<uint16_t>(b.height);
    tx.wrap_s = tx.wrap_t = 0;
    tx.alpha = true;
    tx.data = j3d::EncodeRgba8(b.rgba, b.width, b.height);
    WriteWholeFile((out / (std::string(t.name) + ".bti")).string(),
                   j3d::WriteBti(tx));
  }
}

// Wind Waker HD's telescope view (permanent_2d Telescope_00.szs, the d_scope
// screen): the wooden zoom arc, its pointer and a quarter of the round black
// mask, as RGBA8 textures for ww_link/ww_items/telescope.cc (tele/*.bti). The
// mask is a luminance texture the layout's window material maps white -> opaque
// black: written black with alpha = luminance.
void ConvertTelescopeHud(const std::string& game_dir,
                         const std::string& out_dir) {
  const Bytes pack = FindPack(game_dir);
  const Bytes szs = SarcGet(pack, "Telescope_00.szs");
  const fs::path out = fs::path(out_dir) / "tele";
  const struct {
    const char* name;
    const char* tex;
    bool mask;
  } kTex[] = {{"bar", "timg/TelescopeBar_00^q.bflim", false},
              {"pointer", "timg/ZoomScale_00^q.bflim", false},
              {"circle", "timg/ZoomCircle_00^s.bflim", true}};
  for (const auto& t : kTex) {
    BflimImage b = BflimDecode(SarcGet(szs, t.tex));
    if (t.mask) {
      for (size_t p = 0; p + 3 < b.rgba.size(); p += 4) {
        b.rgba[p + 3] = b.rgba[p];
        b.rgba[p] = b.rgba[p + 1] = b.rgba[p + 2] = 0;
      }
    }
    j3d::Texture tx;
    tx.name = t.name;
    tx.format = j3d::GX_TF_RGBA8;
    tx.width = static_cast<uint16_t>(b.width);
    tx.height = static_cast<uint16_t>(b.height);
    tx.wrap_s = tx.wrap_t = 0;
    tx.alpha = true;
    tx.data = j3d::EncodeRgba8(b.rgba, b.width, b.height);
    WriteWholeFile((out / (std::string(t.name) + ".bti")).string(),
                   j3d::WriteBti(tx));
  }
}

}  // namespace hd
