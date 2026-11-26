// Wind Waker HD item icons for the WW item ring (see item_icons.cc).
#ifndef ZELDAMIX_WWHD_CONVERTER_ITEM_ICONS_H_
#define ZELDAMIX_WWHD_CONVERTER_ITEM_ICONS_H_

#include <string>

namespace hd {

// One WW item ring icon: where its picture and its text come from in the dump.
struct ItemIcon {
  const char* name;  // written as icons/<name>.bti (48x48 CI8)
  const char* szs;   // archive in permanent_2d_<lang>.pack
  const char* tex;   // its timg/*.bflim
  int msg_file;      // 1 message.msbt, 4 message4.msbt (permanent_2d pack)
  // the message label whose text goes to icons/<name>.txt (the ring's info
  // window)
  const char* msg;
};
// The ring's icons in the WW item ring's item order
// (ww_link/ww_items/item_ring.h), and how many there are.
extern const ItemIcon kItemIcons[];
extern const int kItemIconCount;

// Writes icons/<name>.bti for every kItemIcons entry plus
// icons/ww_bow_<fire|ice|light>.bti (the bow combined with that arrow),
// icons/ww_heros_charm_off.bti (the Hero's Charm not worn), and
// icons/<name>.txt (WWHD item text, cleaned). Throws FormatError when the dump
// has no 2D pack.
void ConvertItemIcons(const std::string& game_dir, const std::string& out_dir);
// tele/bar.bti, pointer.bti, circle.bti: WWHD's telescope view
// (ww_link/ww_items/telescope.cc)
void ConvertTelescopeHud(const std::string& game_dir,
                         const std::string& out_dir);
// charm/skull.bti, jaw.bti, eye.bti: WWHD's boss bar skull
// (ww_link/ww_items/heros_charm.cc, the Hero's Charm boss bar)
void ConvertCharmHud(const std::string& game_dir, const std::string& out_dir);

}  // namespace hd

#endif  // ZELDAMIX_WWHD_CONVERTER_ITEM_ICONS_H_
