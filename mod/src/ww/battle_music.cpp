// Wind Waker's battle theme while WW Link fights: TP's own battle logic
// (Z2SeqMgr: enemies in range, startBattleBgm / stopBattleBgm) still decides
// when a battle starts and ends; while WW Link is the one playing, TP's battle
// sub-music is muted and WW's battle theme (JaiSeq.bdt entry 17,
// JA_BGM_BATTLE_NORM) plays through the native WW sound layer (ww/sound.cpp)
// instead, at TP's music volume. Miniboss fights (user, 2026-11-24): WW's
// miniboss theme (JA_BGM_MBOSS) instead of TP's miniboss music, the same way:
// TP's own calls start and end it. TP's MAIN boss music stays TP's (user), and
// so do the minibosses' short intro / end cues (their _D01 / _D02 tracks, timed
// to the scenes).

#include <algorithm>
#include <cstdlib>

#include "mod.hpp"  // before the game headers (fmt)

#include "JSystem/JAudio2/JAISeqMgr.h"
#include "JSystem/JAudio2/JAISeq.h"
#include "JSystem/JAudio2/JAISound.h"
#include "Z2AudioLib/Z2AudioMgr.h"
#include "d/d_attention.h"
#include "d/d_com_inf_game.h"

namespace zm {

// WW music by its JaiSeq.bdt sequence; returns its handle (0: not started).
u32 ww_music_start(int index, f32 fade_seconds);  // ww/sound.cpp
u32 ww_bgm_start(u32 ja_id);  // ww/sound.cpp: WW music by its JA_BGM id
bool link_tp_mode();          // TP Link chosen (Switch Link)
// A music's fade level (0..1), set directly.
void ww_music_level(u32 handle, f32 level);  // ww/sound.cpp
void ww_music_stop(u32 handle, f32 fade_seconds);
// ww/sound.cpp
// The volume of one of a music's layers (a child track).
void ww_music_layer(u32 handle, int child, f32 volume, f32 fade_seconds);
// The volume all WW music plays at (here TP's music volume).
void ww_music_volume(f32 volume);

namespace {
// JA_BGM_BATTLE_NORM's sequence (its sound table entry, offsetNo 17)
constexpr int kWwBattleTheme = 17;
// JA_BGM_MBOSS (its sequence: the sound table's entry, 53)
constexpr u32 kWwMbossTheme = 0x80000019;
// The handles of the WW themes playing now (0: none).
u32 g_battleMusic = 0;      // WW's battle theme
u32 g_mbossMusic = 0;       // WW's miniboss theme
bool g_swordUsing = false;  // his sword is out (tww bgmSetSwordUsing)
// frames left of his spin attack's layer (tww bgmNowKaitengiri)
int g_spin = 0;
f32 g_battleLevel = 0.0f;  // WW battle theme's level while it crossfades in
// TP's miniboss fights (their sub-music; the actors start it: d_a_b_gg / b_tn /
// e_th / e_dt / e_gob / e_mk / e_vt / e_rdb)
bool mboss_bgm(u32 id) {
  switch (id) {
    case Z2BGM_BOOMERAMG_MONKEY:  // Ook
    case Z2BGM_MAGNE_GORON:       // Dangoro
    case Z2BGM_DEKUTOAD:          // Deku Toad
    case Z2BGM_IB_MBOSS:          // Darkhammer
    case Z2BGM_GG_MBOSS:          // Aeralfos
    case Z2BGM_TN_MBOSS:          // Darknut
    case Z2BGM_TN_MBOSS_LV9:      // ... in Hyrule Castle
    case Z2BGM_VARIANT:           // Death Sword
    case Z2BGM_FACE_OFF_BATTLE3:  // King Bulblin on foot
    case Z2BGM_P_ZANT:            // Phantom Zant
      return true;
    default: return false;
  }
}
}  // namespace

namespace {
// The miniboss theme's layers, as WW fades them (JAIZelBasic:
// mbossBgmNearByProcess, bgmNowKaitengiri, bgmSetSwordUsing; JAIZelParam's
// tracks and times, in game frames): an enemy within 300 units, a spin attack,
// his sword out.
constexpr int kNearTrack = 9, kSpinTrack = 15, kSwordTrack = 2;
// Fades each layer in or out when its cause changes, once a frame while the
// theme plays; `start`: all three set at once, with no fade.
void mboss_layers(bool start) {
  static bool s_near, s_spin, s_sword;
  constexpr f32 kFrame = 1.0f / 30.0f;
  bool nearby = false;
  if (dAttention_c* att = dComIfGp_getAttention()) {
    nearby = fopAcM_SearchByID(att->mEnemyActorID) != nullptr &&
             att->mEnemyDist * 0.1f <= 30.0f;
  }
  const bool spin = g_spin > 0;
  if (g_spin > 0) {
    --g_spin;
  }
  if (start || nearby != s_near) {
    ww_music_layer(g_mbossMusic, kNearTrack, nearby ? 1.0f : 0.0f,
                   start ? 0.0f : (nearby ? 10 : 30) * kFrame);
  }
  if (start || spin != s_spin) {
    ww_music_layer(g_mbossMusic, kSpinTrack, spin ? 1.0f : 0.0f,
                   start ? 0.0f : (spin ? 2 : 15) * kFrame);
  }
  if (start || g_swordUsing != s_sword) {
    ww_music_layer(g_mbossMusic, kSwordTrack, g_swordUsing ? 1.0f : 0.0f,
                   start ? 0.0f : 5 * kFrame);
  }
  if (start || nearby != s_near || spin != s_spin || g_swordUsing != s_sword) {
    ::zm::dev("WW miniboss music: layers near {} spin {} sword {}", nearby,
              spin, g_swordUsing);
  }
  s_near = nearby, s_spin = spin, s_sword = g_swordUsing;
}
}  // namespace

namespace {
// One of TP's tracks silenced: its own mute flag (its notes stop, it runs on).
// Not its volume: TP's music manager sets that again every frame after the
// actors (Z2SeqMgr::processBgmFramework), so a volume of 0 set here was never
// heard - TP's battle and miniboss music played under WW's (user, 2026-11-24).
void tp_music_mute(JAISoundHandle* h, bool mute) {
  if (h && *h) {
    (*h)->status_.field_0x0.flags.mute = mute ? 1 : 0;
  }
}
// dev: the channels sounding on track `t` and on its children, down to three
// levels.
int tp_track_notes(JASTrack* t, int depth = 0) {
  int n = 0;
  for (u32 i = 0; i < t->mChannelMgrCount && i < 4; ++i) {
    if (!t->mChannelMgrs[i]) {
      continue;
    }
    for (JASChannel* c : t->mChannelMgrs[i]->mChannels) {
      n += c != nullptr;
    }
  }
  for (u32 i = 0; depth < 3 && i < 16; ++i) {
    if (JASTrack* c = t->mChildren[i]) {
      n += tp_track_notes(c, depth + 1);
    }
  }
  return n;
}
// dev: the channels sounding in the sequence `h` plays; -1 when it plays none.
int tp_music_notes(JAISoundHandle* h) {
  JAISeq* q = h && *h ? (*h)->asSeq() : nullptr;
  return q ? tp_track_notes(&q->inner_.outputTrack) : -1;
}
// dev (ZM_DEV_MUSICMIX=1): what is heard, twice a second: the volumes as TP's
// manager left them, and the notes sounding
void music_mix_trace(Z2SeqMgr* seq) {
  static const bool on = std::getenv("ZM_DEV_MUSICMIX") != nullptr;
  static int tick = 0;
  if (!on || ++tick % 15 != 0) {
    return;
  }
  JAISoundHandle* sh = seq->getSubBgmHandle();
  JAISoundHandle* mh = seq->getMainBgmHandle();
  ::zm::dev(
      "music mix: ww battle {} mboss {} | TP sub {:#x} vol {:.2f} mute {} notes {} | TP main {:#x} vol {:.2f} notes {} | TP stream {:#x}",
      g_battleMusic, g_mbossMusic, seq->getSubBgmID(),
      *sh ? (*sh)->getAuxiliary().params_.mVolume : -1.0f,
      *sh ? static_cast<int>((*sh)->status_.isMute()) : -1, tp_music_notes(sh),
      seq->getMainBgmID(), *mh ? (*mh)->getAuxiliary().params_.mVolume : -1.0f,
      tp_music_notes(mh), seq->getStreamBgmID());
}
}  // namespace

// WW's own calls (mDoAud_bgmSetSwordUsing, mDoAud_bgmNowKaitengiri): his sword
// out or not, and a spin attack (g_spin).
void ww_bgm_sword_using(bool on) { g_swordUsing = on; }
void ww_bgm_spin() { g_spin = 2; }

// Returns the WW battle theme's handle (0: not playing).
u32 ww_battle_music_handle() { return g_battleMusic; }

// Writes a port of a sound's root track, as the game does.
void ww_sound_write_port(u32 handle, int port, u16 value);  // ww/sound.cpp
// Reads a port of one of the root track's children (0: absent).
u16 ww_sound_read_child_port(u32 handle, int child, int port);

// A sword hit landed: the battle theme answers with a phrase in its current
// section (WW's JAIZelBasic::bgmHitSound, not decompiled in tww; behaviour from
// Wind Waker HD). hit_id as tww's cc_at_check picks it: 0 normal, 1 combo 3rd
// hit, 4 combo 4th, 2 jump attack, 3 parry-style cuts. The theme's root track
// plays phrase table [(port 9 - 1) + (port 10 - 1) * 11]: port 9 = the hit's
// phrase slot (random within its group), port 10 = the section its track 1
// publishes in its port 10.
void ww_battle_music_hit(int hit_id) {
  // (the miniboss theme's phrase table works the same way)
  const u32 music = g_mbossMusic ? g_mbossMusic : g_battleMusic;
  if (!music) {
    return;
  }
  static u32 s_rand = 0x2A6D365Bu;
  auto rnd = [](u32 n) {
    s_rand = s_rand * 1664525u + 1013904223u;
    return (s_rand >> 16) % n;
  };
  u16 slot;
  switch (hit_id) {
    case 1: slot = static_cast<u16>(5 + rnd(2)); break;
    case 2: slot = 9; break;
    case 3: slot = static_cast<u16>(10 + rnd(2)); break;
    case 4: slot = static_cast<u16>(7 + rnd(2)); break;
    default: slot = static_cast<u16>(1 + rnd(4)); break;
  }
  const u16 section = ww_sound_read_child_port(music, 1, 10);
  // section first: the root reads port 9 to start
  ww_sound_write_port(music, 10, section);
  ww_sound_write_port(music, 9, slot);
  ::zm::dev("WW battle music hit: id {} slot {} section {}", hit_id, slot,
            section);
}

// Once per frame (daAlink execute hook). ww_active: WW Link ran this frame.
void ww_battle_music_frame(bool ww_active) {
  // TP's audio manager through its exported pointer (JASGlobalInstance
  // singletons aren't shared with mods)
  Z2AudioMgr* audio = Z2AudioMgr::getInterface();
  if (!audio) {
    return;
  }
  Z2SeqMgr* seq = audio;
  ww_music_volume(audio->mSoundMgr.getSeqMgr()->getParams()->params_.mVolume);

  music_mix_trace(seq);
  const u32 sub = seq->getSubBgmID();
  static u32 s_sub = 0xFFFFFFFF, s_main = 0xFFFFFFFF;
  if (const u32 main_id = seq->getMainBgmID();
      sub != s_sub || main_id != s_main) {
    ::zm::dev("TP music: main {:#x} sub {:#x}", main_id, sub);
    s_sub = sub, s_main = main_id;
  }
  // a miniboss fight: WW's theme for the whole of it (TP's scenes and the wolf
  // in it included), TP's track silent under it
  const bool mboss = mboss_bgm(sub) && !link_tp_mode();
  if (mboss && !g_mbossMusic) {
    g_mbossMusic = ww_bgm_start(kWwMbossTheme);
    if (g_mbossMusic) {  // (0: the sound data still loads)
      ::zm::dev("WW miniboss music: on (TP {:#x}, handle {})", sub,
                g_mbossMusic);
      mboss_layers(true);
    }
  } else if (!mboss && g_mbossMusic) {
    ww_music_stop(g_mbossMusic, 1.5f);
    g_mbossMusic = 0;
    ::zm::dev("WW miniboss music: off (TP sub music {:#x})", sub);
    // Switch Link in the fight: TP's own track is heard again
    if (mboss_bgm(sub)) {
      tp_music_mute(seq->getSubBgmHandle(), false);
    }
  }
  if (mboss && g_mbossMusic) {
    mboss_layers(false);
    tp_music_mute(seq->getSubBgmHandle(), true);
  }
  const bool tp_battle =
      sub == Z2BGM_BATTLE_NORMAL || sub == Z2BGM_BATTLE_TWILIGHT;
  // stopBattleBgm: TP's battle music is fading out
  const bool ending = seq->mBattleSeqCount != 0;
  if (ww_active && tp_battle && !ending) {
    if (!g_battleMusic) {
      g_battleMusic = ww_music_start(kWwBattleTheme, 0.0f);
      g_battleLevel = 0.0f;
      ::zm::dev("WW battle music: on (TP battle BGM {:#x})", sub);
    }
    // a crossfade, as TP's: WW's theme comes in as the area music goes out (TP
    // fades its main BGM over ~2 s, speed-dependent: Z2SeqMgr::startBattleBgm);
    // before, WW's started at full volume and both played those 2 s (user,
    // Lakebed Temple)
    if (g_battleLevel < 1.0f) {
      g_battleLevel =
          std::max(g_battleLevel, 1.0f - seq->mMainBgmMaster.intensity_);
      ww_music_level(g_battleMusic, g_battleLevel);
    }
  } else if (g_battleMusic) {
    ww_music_stop(
        g_battleMusic,
        ending ? static_cast<f32>(seq->mBattleSeqCount) / 30.0f : 1.0f);
    g_battleMusic = 0;
    ::zm::dev("WW battle music: off ({})", ending      ? "battle over"
                                           : ww_active ? "TP battle music gone"
                                                       : "TP Link back");
  }
  // TP's battle music stays silent under WW's (TP's own fade-out included)
  // while WW Link plays
  if (tp_battle) {
    tp_music_mute(seq->getSubBgmHandle(),
                  ww_active && (g_battleMusic || ending));
  }
}

}  // namespace zm
