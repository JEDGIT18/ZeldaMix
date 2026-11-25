// WW Link's item-get fanfare (user, 2026-10-16: WW holdup + WW fanfare): TP's
// daAlink_c::setGetSubBgm still picks the kind of fanfare for the item (its own
// table: heart, item, small item, rupee jingle...) and starts it - its message
// timing waits on it - but while WW Link is the one shown, TP's fanfare is
// muted and WW's matching one plays through the native WW sound layer (as WW's
// setGetItemSound picks them: JA_BGM_GET_HEART, JA_BGM_ITEM_GET,
// JA_BGM_ITEM_GET_S, the JA_SE_ME_ITEM_GET_S jingle).

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "JSystem/JAudio2/JAISound.h"
#include "Z2AudioLib/Z2AudioMgr.h"

DEFINE_HOOK_SYMBOL("daAlink_c::setGetSubBgm", void(daAlink_c*, int),
                   AlinkSetGetSubBgm);

namespace zm {
bool ww_link_shown();         // hooks.cpp: WW Link drawn this frame or last
u32 ww_bgm_start(u32 ja_id);  // ww/sound.cpp: WW music by its JA_BGM id
// ww/sound.cpp
// Starts WW sound `id`; returns its handle, 0 if none.
u32 ww_se_start(u32 id, const Vec* pos, u32 mapinfo, s8 reverb);
// A sound handle still playing.
bool ww_sound_alive(u32 handle);  // ww/sound.cpp

namespace {
// WW's item-get fanfares (JA_BGM_ITEM_GET, JA_BGM_GET_HEART, JA_BGM_ITEM_GET_S)
// and its rupee jingle (JA_SE_ME_ITEM_GET_S).
constexpr u32 kJaBgmItemGet = 0x80000002, kJaBgmGetHeart = 0x80000024,
              kJaBgmItemGetS = 0x80000025;
constexpr u32 kJaSeMeItemGetS = 0x08F5;
u32 g_fanfare = 0;    // WW's fanfare playing
u32 g_tpFanfare = 0;  // the TP fanfare it stands in for (muted while it plays)
// WW's fanfare played: waiting for TP's (muted) to run out
bool g_waitTpEnd = false;
// frames the area music stays quiet after TP's fanfare ended
int g_gapLeft = 0;

// The item of the last fanfare (dev trace).
int g_pendingItem = 0;
bool start_ww_fanfare(u32 sub);  // below

// After TP's daAlink_c::setGetSubBgm: while WW Link is shown, WW's fanfare for
// the one TP started.
void on_set_get_sub_bgm(ModContext*, void* args, void*, void*) {
  daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
  const int item = mods::arg<int>(args, 1);
  AlinkSetGetSubBgm::g_orig(link, item);
  if (!ww_link_shown()) {
    return;
  }
  // (TP's item fanfares go to its fanfare slot: Z2SeqMgr::subBgmStart sets
  // mFanfareID, its fanfare framework starts mFanfareHandle - not the sub-BGM)
  Z2AudioMgr* audio = Z2AudioMgr::getInterface();
  if (!audio) {
    return;
  }
  Z2SeqMgr* seq = audio;
  g_pendingItem = item;
  start_ww_fanfare(static_cast<u32>(seq->mFanfareID));
}

// TP's fanfare once it has started -> WW's (false: not an item fanfare)
bool start_ww_fanfare(u32 sub) {
  u32 ww = 0;
  bool jingle = false;
  switch (sub) {
    case Z2BGM_HEART_GET: ww = kJaBgmGetHeart; break;
    case Z2BGM_ITEM_GET: ww = kJaBgmItemGet; break;
    case Z2BGM_ITEM_GET_ME:
    case Z2BGM_ITEM_GET_ME_S: jingle = true; break;
    case Z2BGM_ITEM_GET_MINI:
    case Z2BGM_ITEM_GET_INSECT:
    case Z2BGM_ITEM_GET_SMELL:
    case Z2BGM_ITEM_GET_POU: ww = kJaBgmItemGetS; break;
    default: return false;
  }
  g_tpFanfare = sub;
  g_fanfare =
      jingle ? ww_se_start(kJaSeMeItemGetS, nullptr, 0, 0) : ww_bgm_start(ww);
  // (the gap after the music fanfares; the rupee jingle has none)
  g_waitTpEnd = !jingle;
  ::zm::dev("item get fanfare: TP {:#x} -> WW {} {:#x} (item {})", sub,
            jingle ? "jingle" : "music", jingle ? kJaSeMeItemGetS : ww,
            g_pendingItem);
  return true;
}
}  // namespace

// FANGAP=seconds: extra quiet after TP's fanfare before the area music (user:
// larger gap)
f32 g_zmFanfareGap = 1.5f;

// Once per frame: TP's fanfare stays silent while WW's plays
void ww_fanfare_frame() {
  Z2AudioMgr* audio_g = Z2AudioMgr::getInterface();
  if (audio_g && (g_waitTpEnd || g_gapLeft > 0)) {
    Z2SeqMgr* seq = audio_g;
    JAISoundHandle* main = seq->getMainBgmHandle();
    if (g_waitTpEnd && !seq->mFanfareHandle && g_fanfare == 0) {
      g_waitTpEnd = false;
      g_gapLeft = static_cast<int>(g_zmFanfareGap * 30.0f);
      ::zm::dev("item get fanfare: TP's over, area music quiet {:.1f} s more",
                g_zmFanfareGap);
    }
    if (g_gapLeft > 0) {
      if (main && *main) {
        (*main)->getAuxiliary().moveVolume(0.0f, 0);
      }
      if (--g_gapLeft == 0 && main && *main) {
        (*main)->getAuxiliary().moveVolume(1.0f, 30);
      }
    }
  }
  if (!g_fanfare) {
    return;
  }
  if (!ww_sound_alive(g_fanfare)) {
    // WW's is over; TP's (muted) runs out on its own: the quiet before the area
    // music returns stays TP's (user: keep the gap)
    g_fanfare = 0;
    return;
  }
  Z2AudioMgr* audio = Z2AudioMgr::getInterface();
  if (!audio) {
    return;
  }
  Z2SeqMgr* seq = audio;
  // (TP's still runs: its timing)
  if (seq->mFanfareHandle) {
    seq->mFanfareHandle->getAuxiliary().moveVolume(0.0f, 0);
  }
}

ModResult install_fanfare_hooks(ModError* error) {
  if (mods::hook::replace<AlinkSetGetSubBgm>(on_set_get_sub_bgm) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::setGetSubBgm");
  }
  return MOD_OK;
}

}  // namespace zm
