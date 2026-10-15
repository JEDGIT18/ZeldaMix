// Wind Waker's battle theme while WW Link fights: TP's own battle logic (Z2SeqMgr: enemies in range,
// startBattleBgm / stopBattleBgm) still decides when a battle starts and ends; while WW Link is the one
// playing, TP's battle sub-music is muted and WW's battle theme (JaiSeq.bdt entry 17, JA_BGM_BATTLE_NORM)
// plays through the native WW sound layer (ww/sound.cpp) instead, at TP's music volume.

#include <algorithm>

#include "mod.hpp"  // before the game headers (fmt)

#include "JSystem/JAudio2/JAISeqMgr.h"
#include "JSystem/JAudio2/JAISound.h"
#include "Z2AudioLib/Z2AudioMgr.h"

namespace zm {

u32 ww_music_start(int index, f32 fadeSeconds);  // ww/sound.cpp
void ww_music_level(u32 handle, f32 level);       // ww/sound.cpp
void ww_music_stop(u32 handle, f32 fadeSeconds);
void ww_music_volume(f32 volume);

namespace {
constexpr int kWwBattleTheme = 17;  // JA_BGM_BATTLE_NORM's sequence (its sound table entry, offsetNo 17)
u32 g_battleMusic = 0;
f32 g_battleLevel = 0.0f;  // WW battle theme's level while it crossfades in
}  // namespace

u32 ww_battle_music_handle() { return g_battleMusic; }

void ww_sound_write_port(u32 handle, int port, u16 value);  // ww/sound.cpp
u16 ww_sound_read_child_port(u32 handle, int child, int port);

// A sword hit landed: the battle theme answers with a phrase in its current section (WW's
// JAIZelBasic::bgmHitSound, not decompiled in tww; behaviour from Wind Waker HD). hitId as tww's
// cc_at_check picks it: 0 normal, 1 combo 3rd hit, 4 combo 4th, 2 jump attack, 3 parry-style cuts.
// The theme's root track plays phrase table [(port 9 - 1) + (port 10 - 1) * 11]: port 9 = the hit's
// phrase slot (random within its group), port 10 = the section its track 1 publishes in its port 10.
void ww_battle_music_hit(int hitId) {
    if (!g_battleMusic) return;
    static u32 s_rand = 0x2A6D365Bu;
    auto rnd = [](u32 n) {
        s_rand = s_rand * 1664525u + 1013904223u;
        return (s_rand >> 16) % n;
    };
    u16 slot;
    switch (hitId) {
    case 1: slot = u16(5 + rnd(2)); break;
    case 2: slot = 9; break;
    case 3: slot = u16(10 + rnd(2)); break;
    case 4: slot = u16(7 + rnd(2)); break;
    default: slot = u16(1 + rnd(4)); break;
    }
    const u16 section = ww_sound_read_child_port(g_battleMusic, 1, 10);
    ww_sound_write_port(g_battleMusic, 10, section);  // section first: the root reads port 9 to start
    ww_sound_write_port(g_battleMusic, 9, slot);
    ::zm::dev("WW battle music hit: id {} slot {} section {}", hitId, slot, section);
}

// Once per frame (daAlink execute hook). wwActive: WW Link ran this frame.
void ww_battle_music_frame(bool wwActive) {
    // TP's audio manager through its exported pointer (JASGlobalInstance singletons aren't shared with mods)
    Z2AudioMgr* audio = Z2AudioMgr::getInterface();
    if (!audio) return;
    Z2SeqMgr* seq = audio;
    ww_music_volume(audio->mSoundMgr.getSeqMgr()->getParams()->params_.mVolume);

    const u32 sub = seq->getSubBgmID();
    const bool tpBattle = sub == Z2BGM_BATTLE_NORMAL || sub == Z2BGM_BATTLE_TWILIGHT;
    const bool ending = seq->mBattleSeqCount != 0;  // stopBattleBgm: TP's battle music is fading out
    if (wwActive && tpBattle && !ending) {
        if (!g_battleMusic) {
            g_battleMusic = ww_music_start(kWwBattleTheme, 0.0f);
            g_battleLevel = 0.0f;
            ::zm::dev("WW battle music: on (TP battle BGM {:#x})", sub);
        }
        // a crossfade, as TP's: WW's theme comes in as the area music goes out (TP fades its main BGM
        // over ~2 s, speed-dependent: Z2SeqMgr::startBattleBgm); before, WW's started at full volume
        // and both played those 2 s (user, Lakebed Temple)
        if (g_battleLevel < 1.0f) {
            g_battleLevel = std::max(g_battleLevel, 1.0f - seq->mMainBgmMaster.intensity_);
            ww_music_level(g_battleMusic, g_battleLevel);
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
    if (g_battleMusic) {  // dev: what TP plays alongside WW's battle theme (user heard both, Lakebed)
        static int s_tick = 0;
        if (++s_tick % 30 == 0) {
            JAISoundHandle* sh = seq->getSubBgmHandle();
            JAISoundHandle* mh = seq->getMainBgmHandle();
            ::zm::dev("battle mix: ww level {:.2f} | sub {:#x} aux {:.2f} fader {:.2f} | main {:#x} aux {:.2f} fader {:.2f} master {:.2f}", g_battleLevel, sub,
                (sh && *sh) ? (*sh)->getAuxiliary().params_.mVolume : -1.0f, (sh && *sh) ? (*sh)->getFader()->value_ : -1.0f,
                seq->getMainBgmID(), (mh && *mh) ? (*mh)->getAuxiliary().params_.mVolume : -1.0f,
                (mh && *mh) ? (*mh)->getFader()->value_ : -1.0f, seq->mMainBgmMaster.intensity_);
        }
    }
}

}  // namespace zm
