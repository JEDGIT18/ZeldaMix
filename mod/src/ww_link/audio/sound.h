// Wind Waker Link's sounds (ww_link/audio/sound.cc): WW's sound effects, voices
// and music played through TP's audio engine from Wind Waker HD's own sound
// data. What the rest of the mod calls; see ww_link/audio/sound.cc for how it
// works. Sound handles are 0 for none.
#ifndef ZELDAMIX_WW_LINK_AUDIO_SOUND_H_
#define ZELDAMIX_WW_LINK_AUDIO_SOUND_H_

#include "dolphin/types.h"

struct Vec;

namespace zm {

void WwSoundPreload();
// Starts WW sound `id` at `pos`; returns its handle, 0 if none.
u32 WwSeStart(u32 id, const Vec* pos, u32 mapinfo, s8 reverb);
// WW music by its JaiSeq.bdt sequence; returns its handle (0: not started).
u32 WwMusicStart(int index, f32 fade_seconds);
u32 WwBgmStart(u32 ja_id);  // WW music by its JA_BGM id
// A sound handle still playing.
bool WwSoundAlive(u32 handle);
void WwMusicStop(u32 handle, f32 fade_seconds);
// The volume all WW music plays at (here TP's music volume).
void WwMusicVolume(f32 volume);
// A music's fade level (0..1), set directly.
void WwMusicLevel(u32 handle, f32 level);
// The volume of one of a music's layers (a child track).
void WwMusicLayer(u32 handle, int child, f32 volume, f32 fade_seconds);
// Writes a port of a sound's root track, as the game does.
void WwSoundWritePort(u32 handle, int port, u16 value);
// Reads a port of one of the root track's children (0: absent).
u16 WwSoundReadChildPort(u32 handle, int child, int port);
void WwSeStop(u32 handle);
// Stops every playing WW sound with that ID, or tied to that position.
void WwSeStopId(u32 id);
void WwSeStopPos(const Vec* pos);
// Returns false once the sound of `handle` is gone or stopped.
bool WwSeAlive(u32 handle);
// Returns the WW sound id of `handle`, 0 if the handle is unknown.
u32 WwSeId(u32 handle);
// Sets volume (0..1), pitch and pan (0..1) of a playing sound; < 0 keeps one.
void WwSeSet(u32 handle, f32 volume, f32 pitch, f32 pan);
// Starts a WW sound effect at pos (WW's mDoAud_seStart).
void WwSound(u32 ww_se, const Vec* pos, u32 param, s8 reverb);
// The handle of his last voice line (0: none yet).
u32 WwVoiceHandle();
// Plays one of WW's lines for his voice type `ww_voice_id`
// (sheets/ww_voices.json) as daPy_lk_c::voiceStart does; a new line cuts the
// one playing.
void WwVoice(u32 ww_voice_id, const Vec* pos, s8 reverb);
// Keeps his sword, shield and boots types (and their states)
// for WW's sounds (mDoAud_setLink*Type).
void WwAudioLinkSword(s32 type, s32 state);
void WwAudioLinkShield(s32 type, s32 state);
void WwAudioLinkBoots(s32 type);
// Returns true when his sword and shield are both on his back (WW's footsteps
// then rattle them).
bool WwAudioGearOnBack();
// Returns true while he wears the Iron Boots (WW's heavy boots).
bool WwAudioHeavyBoots();

}  // namespace zm

#endif  // ZELDAMIX_WW_LINK_AUDIO_SOUND_H_
