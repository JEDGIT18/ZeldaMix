// Byte helpers for Nintendo's big-endian file formats (read and write). No game
// dependencies: shared by the mod and tools/convert_cli.
#ifndef ZELDAMIX_HD_BYTES_H_
#define ZELDAMIX_HD_BYTES_H_

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace hd {

using Bytes = std::vector<uint8_t>;

struct FormatError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

inline uint16_t be16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0] << 8 | p[1]);
}
inline uint32_t be32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) << 24 | static_cast<uint32_t>(p[1]) << 16 |
         static_cast<uint32_t>(p[2]) << 8 | p[3];
}
inline int32_t bes32(const uint8_t* p) { return static_cast<int32_t>(be32(p)); }
inline int16_t bes16(const uint8_t* p) { return static_cast<int16_t>(be16(p)); }
inline float bef32(const uint8_t* p) {
  uint32_t u = be32(p);
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}

// Read-only view over a whole file, with bounds-checked big-endian accessors.
class View {
 public:
  View() = default;
  View(const uint8_t* data, size_t size) : data_(data), size_(size) {}
  explicit View(const Bytes& b) : data_(b.data()), size_(b.size()) {}

  size_t size() const { return size_; }
  const uint8_t* data() const { return data_; }
  const uint8_t* at(size_t off, size_t n = 1) const {
    if (off + n > size_ || off + n < off) {
      throw FormatError("read past end of data at 0x" + hex(off));
    }
    return data_ + off;
  }
  uint8_t u8(size_t off) const { return *at(off); }
  uint16_t u16(size_t off) const { return be16(at(off, 2)); }
  int16_t s16(size_t off) const { return bes16(at(off, 2)); }
  uint32_t u32(size_t off) const { return be32(at(off, 4)); }
  int32_t s32(size_t off) const { return bes32(at(off, 4)); }
  float f32(size_t off) const { return bef32(at(off, 4)); }
  bool magic(size_t off, const char* m) const {
    size_t n = std::strlen(m);
    return off + n <= size_ && std::memcmp(data_ + off, m, n) == 0;
  }
  // FRES-style self-relative offset stored at `off`; returns 0 for null.
  size_t rel(size_t off) const {
    int32_t v = s32(off);
    return v == 0 ? 0 : static_cast<size_t>(static_cast<int64_t>(off) + v);
  }
  std::string cstr(size_t off) const {
    std::string s;
    while (off < size_ && data_[off] != 0) {
      s.push_back(static_cast<char>(data_[off++]));
    }
    return s;
  }
  View sub(size_t off, size_t n) const { return View(at(off, n), n); }

  static std::string hex(size_t v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%zX", v);
    return buf;
  }

 private:
  const uint8_t* data_ = nullptr;
  size_t size_ = 0;
};

// Append-only big-endian writer with patchable offsets.
class Writer {
 public:
  Bytes buf_;

  size_t pos() const { return buf_.size(); }
  void u8(uint8_t v) { buf_.push_back(v); }
  void u16(uint16_t v) {
    buf_.push_back(static_cast<uint8_t>(v >> 8));
    buf_.push_back(static_cast<uint8_t>(v));
  }
  void s16(int16_t v) { u16(static_cast<uint16_t>(v)); }
  void u32(uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) {
      buf_.push_back(static_cast<uint8_t>(v >> s));
    }
  }
  void s32(int32_t v) { u32(static_cast<uint32_t>(v)); }
  void f32(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    u32(u);
  }
  void bytes(const void* p, size_t n) {
    auto* b = static_cast<const uint8_t*>(p);
    buf_.insert(buf_.end(), b, b + n);
  }
  void str(const char* s) { bytes(s, std::strlen(s)); }
  void zeros(size_t n) { buf_.insert(buf_.end(), n, 0); }
  void align(size_t a, uint8_t fill = 0) {
    while (buf_.size() % a) {
      buf_.push_back(fill);
    }
  }
  // J3D pads sections with the string "This is padding data to align".
  void align_j3d(size_t a) {
    static const char pad[] = "This is padding data to align";
    size_t i = 0;
    while (buf_.size() % a) {
      buf_.push_back(static_cast<uint8_t>(pad[i++ % (sizeof(pad) - 1)]));
    }
  }
  void put16(size_t at, uint16_t v) {
    buf_[at] = static_cast<uint8_t>(v >> 8);
    buf_[at + 1] = static_cast<uint8_t>(v);
  }
  void put32(size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i) {
      buf_[at + i] = static_cast<uint8_t>(v >> (24 - 8 * i));
    }
  }
};

}  // namespace hd

#endif  // ZELDAMIX_HD_BYTES_H_
