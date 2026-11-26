// Byte helpers for Nintendo's big-endian file formats (read and write). No game
// dependencies: shared by the mod and tools/convert_cli.
#ifndef ZELDAMIX_WWHD_CONVERTER_BIG_ENDIAN_BYTES_H_
#define ZELDAMIX_WWHD_CONVERTER_BIG_ENDIAN_BYTES_H_

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace hd {

// A whole file, or a part of one, in memory.
using Bytes = std::vector<uint8_t>;

// Thrown by every reader and writer here when the data is malformed or of a
// kind they do not handle; what() says what was wrong.
struct FormatError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

// Big-endian reads at `p`, which need not be aligned. No bounds check: View's
// accessors do that.
inline uint16_t Be16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0] << 8 | p[1]);
}
inline uint32_t Be32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) << 24 | static_cast<uint32_t>(p[1]) << 16 |
         static_cast<uint32_t>(p[2]) << 8 | p[3];
}
inline int32_t Bes32(const uint8_t* p) { return static_cast<int32_t>(Be32(p)); }
inline int16_t Bes16(const uint8_t* p) { return static_cast<int16_t>(Be16(p)); }
inline float Bef32(const uint8_t* p) {
  uint32_t u = Be32(p);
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
  // Returns a pointer to the `n` bytes at `off`. Throws FormatError when they
  // are not all inside the data.
  const uint8_t* at(size_t off, size_t n = 1) const {
    if (off + n > size_ || off + n < off) {
      throw FormatError("read past end of data at 0x" + Hex(off));
    }
    return data_ + off;
  }
  // Big-endian values at `off`; they throw as at() does.
  uint8_t U8(size_t off) const { return *at(off); }
  uint16_t U16(size_t off) const { return Be16(at(off, 2)); }
  int16_t S16(size_t off) const { return Bes16(at(off, 2)); }
  uint32_t U32(size_t off) const { return Be32(at(off, 4)); }
  int32_t S32(size_t off) const { return Bes32(at(off, 4)); }
  float F32(size_t off) const { return Bef32(at(off, 4)); }
  // True when the bytes at `off` are the characters of `m` (without its NUL);
  // false, not an exception, when they run past the end.
  bool Magic(size_t off, const char* m) const {
    size_t n = std::strlen(m);
    return off + n <= size_ && std::memcmp(data_ + off, m, n) == 0;
  }
  // FRES-style self-relative offset stored at `off`; returns 0 for null.
  size_t Rel(size_t off) const {
    int32_t v = S32(off);
    return v == 0 ? 0 : static_cast<size_t>(static_cast<int64_t>(off) + v);
  }
  // Returns the NUL-terminated string at `off`, cut short at the end of the
  // data.
  std::string Cstr(size_t off) const {
    std::string s;
    while (off < size_ && data_[off] != 0) {
      s.push_back(static_cast<char>(data_[off++]));
    }
    return s;
  }
  // Returns a view of the `n` bytes at `off` (offsets in it start at 0).
  View Sub(size_t off, size_t n) const { return View(at(off, n), n); }

  // Returns `v` in upper-case hex digits, without a prefix (for messages).
  static std::string Hex(size_t v) {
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
  // Everything written so far; callers read it or move it out when done.
  Bytes buf_;

  // Returns the offset the next value is written at.
  size_t pos() const { return buf_.size(); }
  // These append one big-endian value.
  void U8(uint8_t v) { buf_.push_back(v); }
  void U16(uint16_t v) {
    buf_.push_back(static_cast<uint8_t>(v >> 8));
    buf_.push_back(static_cast<uint8_t>(v));
  }
  void S16(int16_t v) { U16(static_cast<uint16_t>(v)); }
  void U32(uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) {
      buf_.push_back(static_cast<uint8_t>(v >> s));
    }
  }
  void S32(int32_t v) { U32(static_cast<uint32_t>(v)); }
  void F32(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    U32(u);
  }
  // Appends `n` raw bytes from `p`.
  void bytes(const void* p, size_t n) {
    auto* b = static_cast<const uint8_t*>(p);
    buf_.insert(buf_.end(), b, b + n);
  }
  // Appends the characters of `s` without its NUL.
  void Str(const char* s) { bytes(s, std::strlen(s)); }
  void Zeros(size_t n) { buf_.insert(buf_.end(), n, 0); }
  // Appends `fill` bytes until the size is a multiple of `a`.
  void Align(size_t a, uint8_t fill = 0) {
    while (buf_.size() % a) {
      buf_.push_back(fill);
    }
  }
  // J3D pads sections with the string "This is padding data to align".
  void AlignJ3D(size_t a) {
    static const char kPadText[] = "This is padding data to align";
    size_t i = 0;
    while (buf_.size() % a) {
      buf_.push_back(
          static_cast<uint8_t>(kPadText[i++ % (sizeof(kPadText) - 1)]));
    }
  }
  // These overwrite a big-endian value already written at offset `at` (to fill
  // in an offset or size once it is known).
  void Put16(size_t at, uint16_t v) {
    buf_[at] = static_cast<uint8_t>(v >> 8);
    buf_[at + 1] = static_cast<uint8_t>(v);
  }
  void Put32(size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i) {
      buf_[at + i] = static_cast<uint8_t>(v >> (24 - 8 * i));
    }
  }
};

}  // namespace hd

#endif  // ZELDAMIX_WWHD_CONVERTER_BIG_ENDIAN_BYTES_H_
