// Wind Waker's battle theme while WW Link fights: TP's own battle logic (Z2SeqMgr: enemies in range,
// startBattleBgm / stopBattleBgm) still decides when a battle starts and ends; while WW Link is the one
// playing, TP's battle sub-music is muted and WW's battle theme (JaiSeq.bdt entry 17, JA_BGM_BATTLE_NORM)
// plays through the native WW sound layer (ww/sound.cpp) instead, at TP's music volume.

#include "mod.hpp"  // before the game headers (fmt)

#include "JSystem/JAudio2/JAISeqMgr.h"
#include "JSystem/JAudio2/JAISound.h"
#include "Z2AudioLib/Z2AudioMgr.h"

namespace zm {

u32 ww_music_start(int index, f32 fadeSeconds);  // ww/sound.cpp
void ww_music_stop(u32 handle, f32 fadeSeconds);
void ww_music_volume(f32 volume);

namespace {
constexpr int kWwBattleTheme = 17;  // JA_BGM_BATTLE_NORM's sequence (its sound table entry, offsetNo 17)
u32 g_battleMusic = 0;
}  // namespace

u32 ww_battle_music_handle() { return g_battleMusic; }

// Once per frame (daAlink execute hook). wwActive: WW Link ran this frame.
void ww_battle_music_frame(bool wwActive) {
    // TP's audio manager through its exported pointer (JASGlobalInstance singletons aren't shared with mods)
    Z2AudioMgr* audio = Z2AudioMgr::getInterface();
    if (!audio) return;
    Z2SeqMgr* seq = audio;
    ww_music_volume(audio->mSoundMgr.getSeqMgr()->getParams()->params_.mVolume);

    const u32 sub = seq->getSubBgmID();
    static int s_tick = 0;
    if (s_tick++ % 30 == 0) {  // dev: TP's battle music state
        ::zm::dev("TP music: main {:#x} sub {:#x} battle seq {} dist {} count {} bgm off {} searched {}", seq->getMainBgmID(), sub,
            int(seq->mBattleSeqState), int(seq->mBattleDistState), int(seq->mBattleSeqCount), int(seq->mFlags.mBattleBgmOff),
            int(seq->mFlags.mBattleSearched));
    }
    const bool tpBattle = sub == Z2BGM_BATTLE_NORMAL || sub == Z2BGM_BATTLE_TWILIGHT;
    const bool ending = seq->mBattleSeqCount != 0;  // stopBattleBgm: TP's battle music is fading out
    if (wwActive && tpBattle && !ending) {
        if (!g_battleMusic) {
            g_battleMusic = ww_music_start(kWwBattleTheme, 0.5f);
            ::zm::dev("WW battle music: on (TP battle BGM {:#x})", sub);
        }
    } else if (g_battleMusic) {
        ww_music_stop(g_battleMusic, ending ? f32(seq->mBattleSeqCount) / 30.0f : 1.0f);
        g_battleMusic = 0;
        ::zm::dev("WW battle music: off ({})", ending ? "battle over" : wwActive ? "TP battle music gone" : "TP Link back");
    }
    // TP's battle music stays silent under WW's (TP's own fade-out included) while WW Link plays
    if (wwActive && tpBattle) {
        if (JAISoundHandle* h = seq->getSubBgmHandle(); h && *h) (*h)->getAuxiliary().moveVolume(0.0f, 0);
    }
}

}  // namespace zm
