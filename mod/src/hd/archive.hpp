// Yaz0 decompression and SARC archives (how Wind Waker HD stores its files).
#ifndef ZELDAMIX_HD_ARCHIVE_H_
#define ZELDAMIX_HD_ARCHIVE_H_

#include "hd/bytes.hpp"

#include <string>
#include <vector>

namespace hd {

Bytes yaz0_decompress(const uint8_t* data, size_t size);
// Returns data unchanged unless it starts with "Yaz0".
Bytes maybe_yaz0(Bytes data);

struct SarcEntry {
  std::string name;
  size_t offset;  // into the archive bytes
  size_t size;
};

// Lists the files of a SARC archive (big- or little-endian).
std::vector<SarcEntry> sarc_list(const Bytes& sarc);
// Returns the named file from a SARC archive, Yaz0-decompressed when it is
// compressed.
Bytes sarc_get(const Bytes& sarc, const std::string& name);

Bytes read_file(const std::string& path);
void write_file(const std::string& path, const Bytes& data);

}  // namespace hd

#endif  // ZELDAMIX_HD_ARCHIVE_H_
