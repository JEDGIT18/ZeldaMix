// First-launch conversion of HD Link from the player's Wind Waker HD dump into
// J3D files that Twilight Princess's engine loads (see sheets/assets.json).
#ifndef ZELDAMIX_WWHD_CONVERTER_CONVERT_H_
#define ZELDAMIX_WWHD_CONVERTER_CONVERT_H_

#include "wwhd_converter/big_endian_bytes.h"

#include <functional>
#include <string>

namespace hd {

// The result of convert_all: `error` holds the message when `ok` is false.
struct ConvertReport {
  bool ok = false;
  std::string error;
};

// Called with a step's text and the fraction done (0 to 1).
using Progress =
    std::function<void(const std::string& message, float fraction)>;

// Converts everything into out_dir, reporting through `progress`, and writes
// out_dir/manifest.txt last. Does not throw: a fatal error comes back in the
// report. Some parts (each model, the icons, sounds, particles, a few
// textures) may fail alone: they are skipped, most leaving a note in a
// *failed.txt file.
// game_dir: the WWHD folder with code/, content/, meta/. out_dir: the mod's
// data folder.
ConvertReport convert_all(const std::string& game_dir,
                          const std::string& out_dir, const Progress& progress);

// True when out_dir holds a conversion made by this converter version.
bool CacheIsCurrent(const std::string& out_dir);

// Single-asset conversions (sheets/assets.json parser column).
// Each reads the dump again and throws on failure. conv_fmdl_to_bdl returns a
// BMD file; conv_ftex_to_bti returns the GX image data only, without the BTI
// header.
Bytes conv_fmdl_to_bdl(const std::string& game_dir, const std::string& model);
Bytes conv_ftex_to_bti(const std::string& game_dir, const std::string& texture);
Bytes conv_fska_to_bck(const std::string& game_dir, const std::string& anim);
Bytes conv_ftxp_to_btp(const std::string& game_dir, const std::string& anim);

}  // namespace hd

#endif  // ZELDAMIX_WWHD_CONVERTER_CONVERT_H_
