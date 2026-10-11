// First-launch conversion of HD Link from the player's Wind Waker HD dump into J3D files that
// Twilight Princess's engine loads (see sheets/assets.json).
#pragma once

#include <functional>
#include <string>

namespace hd {

struct ConvertReport {
    bool ok = false;
    std::string error;
};

using Progress = std::function<void(const std::string& message, float fraction)>;

// game_dir: the WWHD folder with code/, content/, meta/. out_dir: the mod's data folder.
ConvertReport convert_all(const std::string& game_dir, const std::string& out_dir, const Progress& progress);

}  // namespace hd
