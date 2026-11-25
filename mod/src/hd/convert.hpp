// First-launch conversion of HD Link from the player's Wind Waker HD dump into
// J3D files that Twilight Princess's engine loads (see sheets/assets.json).
#ifndef ZELDAMIX_HD_CONVERT_H_
#define ZELDAMIX_HD_CONVERT_H_

#include "hd/bytes.hpp"

#include <functional>
#include <string>

namespace hd {

struct ConvertReport {
  bool ok = false;
  std::string error;
};

using Progress =
    std::function<void(const std::string& message, float fraction)>;

// game_dir: the WWHD folder with code/, content/, meta/. out_dir: the mod's
// data folder.
ConvertReport convert_all(const std::string& game_dir,
                          const std::string& out_dir, const Progress& progress);

// True when out_dir holds a conversion made by this converter version.
bool cache_is_current(const std::string& out_dir);

// Single-asset conversions (sheets/assets.json parser column).
Bytes conv_fmdl_to_bdl(const std::string& game_dir, const std::string& model);
Bytes conv_ftex_to_bti(const std::string& game_dir, const std::string& texture);
Bytes conv_fska_to_bck(const std::string& game_dir, const std::string& anim);
Bytes conv_ftxp_to_btp(const std::string& game_dir, const std::string& anim);

}  // namespace hd

#endif  // ZELDAMIX_HD_CONVERT_H_
