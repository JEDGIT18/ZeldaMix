// Yaz0 decompression and SARC archives (how Wind Waker HD stores its files).
#ifndef ZELDAMIX_WWHD_CONVERTER_YAZ0_SARC_H_
#define ZELDAMIX_WWHD_CONVERTER_YAZ0_SARC_H_

#include "wwhd_converter/big_endian_bytes.h"

#include <string>
#include <vector>

namespace hd {

// Decompresses `size` bytes of Yaz0 data. Throws FormatError when the data is
// not Yaz0 or is truncated.
Bytes Yaz0Decompress(const uint8_t* data, size_t size);
// Returns data unchanged unless it starts with "Yaz0".
Bytes MaybeYaz0(Bytes data);

// One file of a SARC archive, as SarcList finds it.
struct SarcEntry {
  std::string name;
  size_t offset;  // into the archive bytes
  size_t size;
};

// Lists the files of a SARC archive (big- or little-endian).
std::vector<SarcEntry> SarcList(const Bytes& sarc);
// Returns the named file from a SARC archive, Yaz0-decompressed when it is
// compressed.
Bytes SarcGet(const Bytes& sarc, const std::string& name);

// Returns the whole file. Throws FormatError when it cannot be opened or read.
Bytes ReadWholeFile(const std::string& path);
// Writes `data` to `path`, creating its folders: first to `path`.tmp, then
// renamed over `path`. Throws FormatError when the write or rename fails.
void WriteWholeFile(const std::string& path, const Bytes& data);

}  // namespace hd

#endif  // ZELDAMIX_WWHD_CONVERTER_YAZ0_SARC_H_
