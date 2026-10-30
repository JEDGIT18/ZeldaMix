// Wind Waker HD item icons for the WW item ring (see item_icons.cpp).
#pragma once

#include <string>

namespace hd {

struct ItemIcon {
    const char* name;  // written as icons/<name>.bti (48x48 CI8)
    const char* szs;   // archive in permanent_2d_<lang>.pack
    const char* tex;   // its timg/*.bflim
};
extern const ItemIcon kItemIcons[];
extern const int kItemIconCount;

// Writes icons/<name>.bti for every kItemIcons entry plus icons/ww_bow_<fire|ice|light>.bti (the bow combined
// with that arrow). Throws FormatError when the dump has no 2D pack.
void convert_item_icons(const std::string& gameDir, const std::string& outDir);

}  // namespace hd
