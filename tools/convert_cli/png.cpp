// Minimal PNG writer (stored deflate blocks, no compression) for debug dumps.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

// CRC-32 lookup table, built by the first crc32 call (crc_init says it is).
uint32_t crc_table[256];
bool crc_init = false;

// Runs CRC-32 over `n` bytes from state `c`; callers xor the result with
// 0xFFFFFFFF to finish it.
uint32_t crc32(const uint8_t* d, size_t n, uint32_t c = 0xFFFFFFFFu) {
  if (!crc_init) {
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t v = i;
      for (int k = 0; k < 8; ++k) {
        v = (v & 1) ? 0xEDB88320u ^ (v >> 1) : v >> 1;
      }
      crc_table[i] = v;
    }
    crc_init = true;
  }
  for (size_t i = 0; i < n; ++i) {
    c = crc_table[(c ^ d[i]) & 0xFF] ^ (c >> 8);
  }
  return c;
}

// Appends `v` big-endian.
void be32(std::vector<uint8_t>& o, uint32_t v) {
  for (int s = 24; s >= 0; s -= 8) {
    o.push_back(static_cast<uint8_t>(v >> s));
  }
}

// Appends a PNG chunk: length, type, data, CRC of type and data.
void chunk(std::vector<uint8_t>& out, const char* type,
           const std::vector<uint8_t>& data) {
  be32(out, static_cast<uint32_t>(data.size()));
  std::vector<uint8_t> td(type, type + 4);
  td.insert(td.end(), data.begin(), data.end());
  out.insert(out.end(), td.begin(), td.end());
  be32(out, crc32(td.data(), td.size()) ^ 0xFFFFFFFFu);
}

}  // namespace

// Writes `rgba` (w x h pixels, 4 bytes each, row-major) to `path` as an 8-bit
// RGBA PNG. Returns false when the file cannot be opened.
bool write_png_rgba(const std::string& path, const uint8_t* rgba, uint32_t w,
                    uint32_t h) {
  std::vector<uint8_t> raw;
  raw.reserve(static_cast<size_t>(h) * (w * 4 + 1));
  for (uint32_t y = 0; y < h; ++y) {
    raw.push_back(0);
    raw.insert(raw.end(), rgba + static_cast<size_t>(y) * w * 4,
               rgba + static_cast<size_t>(y + 1) * w * 4);
  }
  std::vector<uint8_t> z{0x78, 0x01};
  size_t pos = 0;
  while (pos < raw.size() || pos == 0) {
    size_t n = std::min<size_t>(65535, raw.size() - pos);
    bool last = pos + n >= raw.size();
    z.push_back(last ? 1 : 0);
    z.push_back(static_cast<uint8_t>(n));
    z.push_back(static_cast<uint8_t>(n >> 8));
    z.push_back(static_cast<uint8_t>(~n));
    z.push_back(static_cast<uint8_t>(~n >> 8));
    z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
    pos += n;
    if (last) {
      break;
    }
  }
  uint32_t a = 1, b = 0;
  for (uint8_t c : raw) {
    a = (a + c) % 65521;
    b = (b + a) % 65521;
  }
  be32(z, b << 16 | a);

  std::vector<uint8_t> out{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  std::vector<uint8_t> ihdr;
  be32(ihdr, w);
  be32(ihdr, h);
  ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
  chunk(out, "IHDR", ihdr);
  chunk(out, "IDAT", z);
  chunk(out, "IEND", {});
  std::FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) {
    return false;
  }
  std::fwrite(out.data(), 1, out.size(), f);
  std::fclose(f);
  return true;
}
