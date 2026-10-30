// Wind Waker HD's own item icons for the WW item ring (ww/tp_ring.cpp), converted from the player's dump.
//
// TP's item icons are 48x48 textures read into 0xC00-byte buffers (d_meter2_info.cpp readItemTexture: the
// ring, the X/Y HUD, the explanation window all allocate 0xC00 per layer), so each WW icon is written as a
// 48x48 GameCube CI8 texture with a 256-colour RGB5A3 palette (0x20 header + 0x200 palette + 0x900 texels =
// 0x920 bytes) - a ResTIMG TP's J2DPicture draws as it is.
//
// Sources (permanent_2d_<lang>.pack): BtnItemIcon_00 Icon128_NN (128x128, the Item menu's icons) for the items,
// Arrow_00 Fire/Ice/LightArrow_00 (WWHD's arrow-type tiles shown while aiming the bow) for the magic arrows,
// and the Hero's Bow icon with that arrow tile in its corner for the bow combined with a magic arrow.
#include "hd/item_icons.hpp"

#include "hd/archive.hpp"
#include "hd/bflim.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <map>

namespace fs = std::filesystem;

namespace hd {
namespace {

struct Img {
    int w = 0, h = 0;
    std::vector<float> px;  // premultiplied RGBA 0..1
    float* at(int x, int y) { return &px[(size_t(y) * w + x) * 4]; }
    const float* at(int x, int y) const { return &px[(size_t(y) * w + x) * 4]; }
};

Img from_rgba(const BflimImage& b) {
    Img i;
    i.w = int(b.width);
    i.h = int(b.height);
    i.px.resize(size_t(i.w) * i.h * 4);
    for (size_t p = 0; p < size_t(i.w) * i.h; p++) {
        const float a = b.rgba[p * 4 + 3] / 255.0f;
        for (int c = 0; c < 3; c++) i.px[p * 4 + c] = b.rgba[p * 4 + c] / 255.0f * a;
        i.px[p * 4 + 3] = a;
    }
    return i;
}

// area-average resample of a source rectangle into a dw x dh image (premultiplied: no dark fringes)
Img resample(const Img& s, float sx0, float sy0, float sw, float sh, int dw, int dh) {
    Img d;
    d.w = dw;
    d.h = dh;
    d.px.assign(size_t(dw) * dh * 4, 0.0f);
    const float fx = sw / dw, fy = sh / dh;
    for (int y = 0; y < dh; y++) {
        for (int x = 0; x < dw; x++) {
            const float x0 = sx0 + x * fx, x1 = x0 + fx, y0 = sy0 + y * fy, y1 = y0 + fy;
            float acc[4] = {0, 0, 0, 0}, wsum = 0;
            for (int yy = int(std::floor(y0)); yy < int(std::ceil(y1)); yy++) {
                if (yy < 0 || yy >= s.h) continue;
                const float wy = std::min(y1, float(yy + 1)) - std::max(y0, float(yy));
                for (int xx = int(std::floor(x0)); xx < int(std::ceil(x1)); xx++) {
                    if (xx < 0 || xx >= s.w) continue;
                    const float wgt = wy * (std::min(x1, float(xx + 1)) - std::max(x0, float(xx)));
                    const float* p = s.at(xx, yy);
                    for (int c = 0; c < 4; c++) acc[c] += p[c] * wgt;
                    wsum += wgt;
                }
            }
            float* q = d.at(x, y);
            // outside the source counts as transparent (a non-square source centred in a square)
            const float area = fx * fy;
            for (int c = 0; c < 4; c++) q[c] = wsum > 0 ? acc[c] / area : 0.0f;
        }
    }
    return d;
}

// fit a whole image (keeping its aspect) centred in a size x size square
Img fit(const Img& s, int size) {
    const float side = float(std::max(s.w, s.h));
    return resample(s, (s.w - side) * 0.5f, (s.h - side) * 0.5f, side, side, size, size);
}

// "over" composite of `top` placed at (ox, oy) on `base` (premultiplied)
void over(Img& base, const Img& top, int ox, int oy) {
    for (int y = 0; y < top.h; y++) {
        for (int x = 0; x < top.w; x++) {
            const int bx = ox + x, by = oy + y;
            if (bx < 0 || by < 0 || bx >= base.w || by >= base.h) continue;
            const float* t = top.at(x, y);
            float* b = base.at(bx, by);
            for (int c = 0; c < 4; c++) b[c] = t[c] + b[c] * (1.0f - t[3]);
        }
    }
}

// ---- GameCube RGB5A3 + CI8 ----
uint16_t rgb5a3(int r, int g, int b, int a) {
    if (a >= 0xF0) return uint16_t(0x8000 | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
    return uint16_t(((a >> 5) << 12) | ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4));
}
std::array<int, 4> rgb5a3_rgba(uint16_t v) {
    if (v & 0x8000) {
        auto e5 = [](int c) { return (c << 3) | (c >> 2); };
        return {e5((v >> 10) & 31), e5((v >> 5) & 31), e5(v & 31), 255};
    }
    auto e4 = [](int c) { return c * 17; };
    const int a = (v >> 12) & 7;
    return {e4((v >> 8) & 15), e4((v >> 4) & 15), e4(v & 15), (a << 5) | (a << 2) | (a >> 1)};
}

struct Px {
    int c[4];
    int n;
};

// median cut over the icon's colours (straight RGBA), 255 boxes + index 0 = fully transparent
std::vector<std::array<int, 4>> median_cut(std::vector<Px> cols, int boxes) {
    struct Box {
        size_t b, e;
    };
    std::vector<Box> bs{{0, cols.size()}};
    auto range = [&](const Box& bx, int ch) {
        int lo = 999, hi = -1;
        for (size_t i = bx.b; i < bx.e; i++) lo = std::min(lo, cols[i].c[ch]), hi = std::max(hi, cols[i].c[ch]);
        return hi - lo;
    };
    while (int(bs.size()) < boxes) {
        int best = -1, bestCh = 0, bestR = 0;
        for (int i = 0; i < int(bs.size()); i++) {
            if (bs[i].e - bs[i].b < 2) continue;
            for (int ch = 0; ch < 4; ch++) {
                const int r = range(bs[i], ch) * (ch == 3 ? 2 : 1);  // alpha edges matter on the frame
                if (r > bestR) best = i, bestCh = ch, bestR = r;
            }
        }
        if (best < 0) break;
        Box bx = bs[best];
        std::sort(cols.begin() + bx.b, cols.begin() + bx.e, [&](const Px& a, const Px& b) { return a.c[bestCh] < b.c[bestCh]; });
        size_t total = 0, half = 0, mid = bx.b + 1;
        for (size_t i = bx.b; i < bx.e; i++) total += cols[i].n;
        for (size_t i = bx.b; i < bx.e - 1; i++) {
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
        for (size_t i = bx.b; i < bx.e; i++) {
            for (int ch = 0; ch < 4; ch++) s[ch] += double(cols[i].c[ch]) * cols[i].n;
            n += cols[i].n;
        }
        if (n == 0) continue;
        pal.push_back({int(s[0] / n + 0.5), int(s[1] / n + 0.5), int(s[2] / n + 0.5), int(s[3] / n + 0.5)});
    }
    return pal;
}

Bytes write_ci8(const Img& img) {
    const int w = img.w, h = img.h;
    std::vector<std::array<int, 4>> straight(size_t(w) * h);
    std::map<uint16_t, int> uniq;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const float* p = img.at(x, y);
            const float a = std::clamp(p[3], 0.0f, 1.0f);
            std::array<int, 4> c{0, 0, 0, 0};
            if (a > 0.0f) {
                for (int k = 0; k < 3; k++) c[k] = int(std::clamp(p[k] / a, 0.0f, 1.0f) * 255.0f + 0.5f);
                c[3] = int(a * 255.0f + 0.5f);
            }
            straight[size_t(y) * w + x] = c;
            if (c[3] >= 16) uniq[rgb5a3(c[0], c[1], c[2], c[3])]++;
        }
    }
    std::vector<uint16_t> pal{0x0000};  // index 0: fully transparent
    if (uniq.size() <= 255) {
        for (auto& kv : uniq) pal.push_back(kv.first);
    } else {
        std::vector<Px> cols;
        for (auto& kv : uniq) {
            const auto c = rgb5a3_rgba(kv.first);
            cols.push_back({{c[0], c[1], c[2], c[3]}, kv.second});
        }
        for (const auto& c : median_cut(cols, 255)) pal.push_back(rgb5a3(c[0], c[1], c[2], c[3]));
    }
    pal.resize(256, 0x0000);
    std::vector<std::array<int, 4>> palC(256);
    for (int i = 0; i < 256; i++) palC[i] = rgb5a3_rgba(pal[i]);
    auto nearest = [&](const std::array<int, 4>& c) {
        if (c[3] < 16) return 0;
        int best = 1;
        long bestD = -1;
        for (int i = 1; i < 256; i++) {
            long d = 0;
            for (int k = 0; k < 4; k++) {
                const long e = (c[k] - palC[i][k]) * (k == 3 ? 2 : 1);
                d += e * e;
            }
            if (bestD < 0 || d < bestD) best = i, bestD = d;
        }
        return best;
    };
    Bytes out(0x20 + 0x200 + size_t(w) * h, 0);
    auto be16 = [&](size_t o, uint16_t v) {
        out[o] = uint8_t(v >> 8);
        out[o + 1] = uint8_t(v);
    };
    auto be32 = [&](size_t o, uint32_t v) {
        for (int k = 0; k < 4; k++) out[o + k] = uint8_t(v >> (24 - 8 * k));
    };
    out[0x00] = 9;     // GX_TF_C8
    out[0x01] = 2;     // translucent
    be16(0x02, uint16_t(w));
    be16(0x04, uint16_t(h));
    out[0x06] = 0;     // clamp
    out[0x07] = 0;
    out[0x08] = 1;     // index texture
    out[0x09] = 2;     // GX_TL_RGB5A3
    be16(0x0A, 256);
    be32(0x0C, 0x20);  // palette right after the header
    out[0x14] = 1;     // linear min / mag
    out[0x15] = 1;
    out[0x18] = 1;     // mipmap count
    be32(0x1C, 0x220);
    for (int i = 0; i < 256; i++) be16(0x20 + 2 * size_t(i), pal[i]);
    // C8 texels: 8x4 tiles, row-major tiles, row-major texels inside
    size_t o = 0x220;
    for (int ty = 0; ty < h; ty += 4)
        for (int tx = 0; tx < w; tx += 8)
            for (int y = ty; y < ty + 4; y++)
                for (int x = tx; x < tx + 8; x++) out[o++] = uint8_t(nearest(straight[size_t(y) * w + x]));
    return out;
}

Bytes find_pack(const std::string& gameDir) {
    const fs::path dir = fs::path(gameDir) / "content" / "Common" / "Pack";
    const fs::path en = dir / "permanent_2d_UsEnglish.pack";
    if (fs::exists(en)) return read_file(en.string());
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        const std::string n = e.path().filename().string();
        if (n.rfind("permanent_2d_", 0) == 0 && e.path().extension() == ".pack") return read_file(e.path().string());
    }
    throw FormatError("no permanent_2d pack in " + dir.string());
}

Img bflim_from(const Bytes& pack, const std::string& szs, const std::string& inner) {
    return from_rgba(bflim_decode(sarc_get(sarc_get(pack, szs), inner)));
}

}  // namespace

const ItemIcon kItemIcons[] = {
    // name (icons/<name>.bti), archive, texture (the WW item ring's item order: ww/zm_ww_ring.hpp)
    {"ww_deku_leaf", "BtnItemIcon_00.szs", "timg/Icon128_22^l.bflim"},
    {"ww_skull_hammer", "BtnItemIcon_00.szs", "timg/Icon128_20^l.bflim"},
    {"ww_fire_arrow", "Arrow_00.szs", "timg/FireArrow_00^l.bflim"},
    {"ww_ice_arrow", "Arrow_00.szs", "timg/IceArrow_00^l.bflim"},
    {"ww_light_arrow", "Arrow_00.szs", "timg/LightArrow_00^l.bflim"},
    {"ww_telescope", "BtnItemIcon_00.szs", "timg/Icon128_10^l.bflim"},
    {"ww_grappling_hook", "BtnItemIcon_00.szs", "timg/Icon128_11^l.bflim"},
    {"ww_heros_charm", "BtnItemIcon_00.szs", "timg/Icon128_28^l.bflim"},
};
const int kItemIconCount = int(sizeof(kItemIcons) / sizeof(kItemIcons[0]));

void convert_item_icons(const std::string& gameDir, const std::string& outDir) {
    const Bytes pack = find_pack(gameDir);
    const fs::path out = fs::path(outDir) / "icons";
    constexpr int kSize = 48;
    for (const ItemIcon& ic : kItemIcons) {
        write_file((out / (std::string(ic.name) + ".bti")).string(), write_ci8(fit(bflim_from(pack, ic.szs, ic.tex), kSize)));
    }
    // the Hero's Bow (Icon128_18) with a magic arrow's tile in its lower right corner: the bow combined with
    // that arrow on X / Y (TP's Bomb Arrows show the bow with the bomb the same way)
    const Img bow = fit(bflim_from(pack, "BtnItemIcon_00.szs", "timg/Icon128_18^l.bflim"), kSize);
    for (const char* a : {"fire", "ice", "light"}) {
        std::string tex = std::string("timg/") + char(std::toupper(a[0])) + (a + 1) + "Arrow_00^l.bflim";
        Img base = bow;
        over(base, fit(bflim_from(pack, "Arrow_00.szs", tex), 26), kSize - 26, kSize - 26);
        write_file((out / ("ww_bow_" + std::string(a) + ".bti")).string(), write_ci8(base));
    }
}

}  // namespace hd
