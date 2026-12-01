// Yaz0, SARC and whole-file reading and writing: see yaz0_sarc.h.
#include "wwhd_converter/yaz0_sarc.h"

#include <cstdio>
#include <filesystem>  // NOLINT(build/c++17): STYLE.md exception 7
#include <string>
#include <vector>

namespace hd {

Bytes Yaz0Decompress(const uint8_t* data, size_t size) {
  if (size < 16 || std::memcmp(data, "Yaz0", 4) != 0) {
    throw FormatError("not Yaz0 data");
  }
  const uint32_t out_size = Be32(data + 4);
  Bytes out(out_size);
  size_t src = 16, dst = 0;
  while (dst < out_size) {
    if (src >= size) {
      throw FormatError("truncated Yaz0 data");
    }
    const uint8_t code = data[src++];
    for (int bit = 0; bit < 8 && dst < out_size; ++bit) {
      if (code & (0x80 >> bit)) {
        if (src >= size) {
          throw FormatError("truncated Yaz0 data");
        }
        out[dst++] = data[src++];
      } else {
        if (src + 1 >= size) {
          throw FormatError("truncated Yaz0 data");
        }
        const uint8_t b1 = data[src], b2 = data[src + 1];
        src += 2;
        const size_t dist = ((b1 & 0x0F) << 8 | b2) + 1;
        size_t n = b1 >> 4;
        if (n == 0) {
          if (src >= size) {
            throw FormatError("truncated Yaz0 data");
          }
          n = static_cast<size_t>(data[src++]) + 0x12;
        } else {
          n += 2;
        }
        if (dist > dst) {
          throw FormatError("bad Yaz0 back-reference");
        }
        size_t s = dst - dist;
        for (size_t i = 0; i < n && dst < out_size; ++i) {
          out[dst++] = out[s++];
        }
      }
    }
  }
  return out;
}

Bytes MaybeYaz0(Bytes data) {
  if (data.size() >= 16 && std::memcmp(data.data(), "Yaz0", 4) == 0) {
    return Yaz0Decompress(data.data(), data.size());
  }
  return data;
}

std::vector<SarcEntry> SarcList(const Bytes& sarc) {
  if (sarc.size() < 0x14 || std::memcmp(sarc.data(), "SARC", 4) != 0) {
    throw FormatError("not a SARC archive");
  }
  const bool big = Be16(&sarc[6]) == 0xFEFF;
  auto r16 = [&](size_t o) -> uint16_t {
    if (o + 2 > sarc.size()) {
      throw FormatError("SARC read past end");
    }
    return big ? Be16(&sarc[o])
               : static_cast<uint16_t>(sarc[o] | sarc[o + 1] << 8);
  };
  auto r32 = [&](size_t o) -> uint32_t {
    if (o + 4 > sarc.size()) {
      throw FormatError("SARC read past end");
    }
    return big ? Be32(&sarc[o])
               : static_cast<uint32_t>(
                     sarc[o] | sarc[o + 1] << 8 | sarc[o + 2] << 16 |
                     static_cast<uint32_t>(sarc[o + 3]) << 24);
  };
  const size_t hdr = r16(4);
  const size_t data_off = r32(0x0C);
  const size_t sfat = hdr;
  if (std::memcmp(&sarc[sfat], "SFAT", 4) != 0) {
    throw FormatError("SARC: missing SFAT");
  }
  const size_t count = r16(sfat + 6);
  const size_t nodes = sfat + 0x0C;
  const size_t sfnt = nodes + count * 16;
  if (std::memcmp(&sarc[sfnt], "SFNT", 4) != 0) {
    throw FormatError("SARC: missing SFNT");
  }
  const size_t names = sfnt + 8;

  std::vector<SarcEntry> out;
  for (size_t i = 0; i < count; ++i) {
    const size_t n = nodes + i * 16;
    const uint32_t attr = r32(n + 4);
    const uint32_t start = r32(n + 8), end = r32(n + 12);
    std::string name;
    if (attr >> 24) {
      size_t o = names + (attr & 0xFFFF) * 4;
      while (o < sarc.size() && sarc[o]) {
        name.push_back(static_cast<char>(sarc[o++]));
      }
    }
    if (data_off + end > sarc.size() || end < start) {
      throw FormatError("SARC: bad file range");
    }
    out.push_back({name, data_off + start, static_cast<size_t>(end - start)});
  }
  return out;
}

Bytes SarcGet(const Bytes& sarc, const std::string& name) {
  for (const auto& e : SarcList(sarc)) {
    if (e.name == name) {
      return MaybeYaz0(
          Bytes(sarc.begin() + e.offset, sarc.begin() + e.offset + e.size));
    }
  }
  throw FormatError("'" + name + "' is not in the archive");
}

Bytes ReadWholeFile(const std::string& path) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) {
    throw FormatError("cannot open " + path);
  }
  std::fseek(f, 0, SEEK_END);
  long n = std::ftell(f);  // NOLINT(runtime/int): std::ftell's type
  std::fseek(f, 0, SEEK_SET);
  Bytes b(static_cast<size_t>(n > 0 ? n : 0));
  size_t got = b.empty() ? 0 : std::fread(b.data(), 1, b.size(), f);
  std::fclose(f);
  if (got != b.size()) {
    throw FormatError("short read on " + path);
  }
  return b;
}

void WriteWholeFile(const std::string& path, const Bytes& data) {
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(path).parent_path(),
                                      ec);
  const std::string tmp = path + ".tmp";
  std::FILE* f = std::fopen(tmp.c_str(), "wb");
  if (!f) {
    throw FormatError("cannot write " + path);
  }
  size_t put = data.empty() ? 0 : std::fwrite(data.data(), 1, data.size(), f);
  std::fclose(f);
  if (put != data.size()) {
    throw FormatError("short write on " + path);
  }
  std::filesystem::rename(tmp, path, ec);
  if (ec) {
    std::filesystem::remove(path, ec);
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
      throw FormatError("cannot replace " + path);
    }
  }
}

}  // namespace hd
