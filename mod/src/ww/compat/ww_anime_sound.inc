// Wind Waker's animation sounds (included by ww_only.inc inside namespace ww):
// tww's JAIAnimeSound (JAIAnimation.cpp) and JAIZelAnime (JAIZelAnime.cpp), on
// ZeldaMix's native WW sound layer (ww/sound.cpp) instead of JAudio v1's
// JAISound. The sound table is each animation's .bas data (big-endian, appended
// to its .bck by ww/resources.cpp as WW's own files carry it).

}  // namespace ww
namespace zm {
// ww/sound.cpp, the native WW sound layer. Sound handles are 0 for none.
// Starts WW sound `id` at `pos`; returns its handle, 0 if none.
u32 ww_se_start(u32 id, const Vec* pos, u32 mapinfo, s8 reverb);
void ww_se_stop(u32 handle);
// Returns false once the sound of `handle` is gone or stopped.
bool ww_se_alive(u32 handle);
// Returns the WW sound id of `handle`, 0 if the handle is unknown.
u32 ww_se_id(u32 handle);
// Sets volume (0..1), pitch and pan (0..1) of a playing sound; < 0 keeps one.
void ww_se_set(u32 handle, f32 volume, f32 pitch, f32 pan);
// Returns true when his sword and shield are both on his back (WW's footsteps
// then rattle them).
bool ww_audio_gear_on_back();
// Returns true while he wears the Iron Boots (WW's heavy boots).
bool ww_audio_heavy_boots();
}  // namespace zm
namespace ww {

// Plays the sounds an animation's .bas data lists at their frames, the way
// tww's JAIZelAnime does: the player calls initActorAnimSound when an
// animation with sounds starts, setAnimSound every frame with its frame and
// speed, and stop to end them.
class JAIZelAnime {
 public:
  // tww JAIAnimeSound::initActorAnimSound
  void initActorAnimSound(void* data, u32 direction, f32 loop_end) {
    mpData = static_cast<const u8*>(data);
    u32 i = 0;
    if (mpData) {
      mDataCounter = 0;
      mDataCounterInc = s32(direction);
      for (; i < count(); ++i) {
        if (startFrame(i) >= loop_end) {
          break;
        }
      }
      if (mDataCounterInc == 1) {
        mDataCounter = 0;
        mDataCounterLimit = s32(i);
        mCurrentTime = 0.0f;
        mLoopCount = 0;
      } else {
        mDataCounter = s32(i);
        mDataCounterLimit = 0;
        mCurrentTime = 0.0f;
        mLoopCount = u32(-1);
      }
    }
    for (Slot& s : mSlots) {
      if (s.sound && !::zm::ww_se_alive(s.sound)) {
        s.sound = 0;
      }
      if (s.sound && (flags(s.entry) & 4)) {
        ::zm::ww_se_stop(s.sound);
        s.playing = 0;
      }
      if (!s.sound) {
        s.playing = 0;
      } else if (!(::zm::ww_se_id(s.sound) & 0xC00)) {
        ::zm::ww_se_stop(s.sound);
        s.playing = 0;
      } else {
        s.playing = 2;
      }
    }
  }

  // tww JAIZelAnime::setAnimSound -> JAIAnimeSound::setAnimSoundActor
  void setAnimSound(Vec* pos, f32 current_frame, f32 speed, u32 mtrl_snd_id,
                    s8 reverb) {
    if (speed == 0.0f || !mpData) {
      return;
    }
    if (speed < 0.0f) {
      speed = -speed;
    }
    mPos = pos;
    mMapInfo = mtrl_snd_id & 0x00FFFFFF;
    mReverb = reverb;
    const s32 entries = s32(count());
    for (Slot& s : mSlots) {
      if (s.sound && !::zm::ww_se_alive(s.sound)) {
        s.sound = 0;
      }
    }
    const bool fwd = mDataCounterInc == 1;
    // looped
    if (fwd ? mCurrentTime > current_frame : mCurrentTime < current_frame) {
      while (mDataCounter >= 0 && mDataCounter < entries &&
             (fwd ? startFrame(mDataCounter) <= mCurrentTime + speed
                  : startFrame(mDataCounter) >= mCurrentTime - speed)) {
        play(speed);
      }
      mDataCounter = fwd ? mDataCounterLimit : entries - 1;
      mCurrentTime = current_frame;
      if (mLoopCount < 256 || mLoopCount == u32(-1)) {
        mLoopCount++;
      }
    }
    for (Slot& s : mSlots) {
      if (s.playing != 1) {
        continue;
      }
      const u32 e = s.entry;
      if (!(soundId(e) & 0xC00) && (speed != 0.0f || !(flags(e) & 0x20))) {
        const f32 st = startFrame(e), en = endFrame(e);
        const bool inside =
            fwd ? (st == en ||
                   (st < en && en > current_frame && st <= current_frame) ||
                   (st > en && (en > current_frame || st < current_frame)))
                : (st == en ||
                   (st > en && en < current_frame && st > current_frame) ||
                   (st < en && (en < current_frame || st > current_frame)));
        if (inside) {
          start(soundId(e), s.sound);
        } else {
          s.playing = 0;
          if (s.sound) {
            ::zm::ww_se_stop(s.sound);
          }
        }
      }
      if (s.sound) {
        speedModify(s.sound, e, speed);
        if ((flags(e) & 0x10) && (fwd ? endFrame(e) <= current_frame
                                      : endFrame(e) >= current_frame)) {
          ::zm::ww_se_stop(s.sound);
        }
      }
    }
    while (mDataCounter >= 0 && mDataCounter < entries &&
           (fwd ? startFrame(mDataCounter) <= current_frame
                : startFrame(mDataCounter) >= current_frame)) {
      play(speed);
    }
    mCurrentTime = current_frame;
  }

  // tww JAIZelAnime::setPlayPosition
  void setPlayPosition(f32 position) {
    if (!mpData) {
      return;
    }
    s32 n = 0;
    for (u32 i = 0; i < count(); ++i, ++n) {
      if (startFrame(i) >= position) {
        break;
      }
    }
    mDataCounter = n;
    mCurrentTime = position;
  }

  // Stops every sound the slots still hold.
  void stop() {
    for (Slot& s : mSlots) {
      if (s.sound) {
        ::zm::ww_se_stop(s.sound);
      }
    }
  }

 private:
  // One of the 8 sound slots (tww JAIAnimeSound__Slot).
  struct Slot {
    // 0 free; 1 started from `entry` of the current data; 2 a sound that is
    // not sustained (id with 0xC00 bits) kept from the data before.
    u8 playing = 0;
    u32 sound = 0;  // handle, 0 for none
    u32 entry = 0;  // index of its entry in the .bas data
  };

  // JAIAnimeSoundData / JAIAnimeFrameSoundData, read big-endian
  static u32 be32(const u8* p) {
    return u32(p[0]) << 24 | u32(p[1]) << 16 | u32(p[2]) << 8 | p[3];
  }
  static f32 bef(const u8* p) {
    const u32 b = be32(p);
    f32 f;
    std::memcpy(&f, &b, 4);
    return f;
  }
  u32 count() const { return u32(mpData[0]) << 8 | mpData[1]; }
  const u8* entry(u32 i) const { return mpData + 8 + 0x20 * i; }
  u32 soundId(u32 i) const { return be32(entry(i)); }
  f32 startFrame(u32 i) const { return bef(entry(i) + 4); }
  f32 endFrame(u32 i) const { return bef(entry(i) + 8); }
  f32 pitch(u32 i) const { return bef(entry(i) + 0xC); }
  u32 flags(u32 i) const { return be32(entry(i) + 0x10); }
  u8 volume(u32 i) const { return entry(i)[0x14]; }
  s8 pitchFactor(u32 i) const { return s8(entry(i)[0x15]); }
  u8 loopCount(u32 i) const { return entry(i)[0x16]; }
  u8 panning(u32 i) const { return entry(i)[0x17]; }
  s8 volumeFactor(u32 i) const { return s8(entry(i)[0x18]); }

  // tww JAIZelAnime::startAnimSound (the scene/stream checks have no TP
  // counterpart)
  void start(u32 id, u32& sound) {
    if (::zm::ww_audio_heavy_boots()) {
      if (id == JA_SE_LK_FT_WALK || id == JA_SE_FT_LADDER_CLIMB ||
          id == JA_SE_FT_LADDER_CLIMB_D) {
        id = JA_SE_LK_WALK_HEAVY;
      }
      if (id == JA_SE_LK_FT_JUMP) {
        id = JA_SE_LK_JUMP_HEAVY;
      }
    } else if (id == JA_SE_LK_WALK_HEAVY) {
      id = JA_SE_LK_FT_WALK;
    }
    if (::zm::ww_audio_gear_on_back()) {
      switch (id) {
        case JA_SE_LK_FT_WALK:
        case JA_SE_LK_FT_JUMP:
        case JA_SE_LK_HD_NORMAL:
        case JA_SE_LK_WALK_HEAVY:
        case JA_SE_LK_JUMP_HEAVY:
        case JA_SE_FT_LADDER_CLIMB:
        case JA_SE_FT_LADDER_CLIMB_D:
          ::zm::ww_se_start(JA_SE_LK_FT_SW_SHIELD, mPos, 0, mReverb);
          break;
        default: break;
      }
    }
    // a sustained one is refreshed instead
    if (sound && (id & 0xC00)) {
      ::zm::ww_se_stop(sound);
    }
    sound = ::zm::ww_se_start(id, mPos, mMapInfo, mReverb);
  }

  // tww JAIAnimeSound::playActorAnimSound
  void play(f32 speed) {
    const u32 e = u32(mDataCounter);
    u32 i = 0;
    for (; i < 8; ++i) {
      if (!mSlots[i].playing) {
        break;
      }
      if (mSlots[i].sound && ::zm::ww_se_id(mSlots[i].sound) != soundId(e)) {
        continue;
      }
      if (!(soundId(e) & 0xC00)) {
        mDataCounter += mDataCounterInc;
        return;
      }
      break;
    }
    if (i != 8 && (!(flags(e) & 8) || mLoopCount == loopCount(e)) &&
        ((mDataCounterInc == 1 && !(flags(e) & 2)) ||
         (mDataCounterInc == -1 && !(flags(e) & 1)))) {
      Slot& s = mSlots[i];
      start(soundId(e), s.sound);
      if (s.sound) {
        s.entry = e;
        s.playing = 1;
        ::zm::ww_se_set(s.sound, volume(e) / 127.0f,
                        pitchFactor(e) * (speed - 1.0f) / 32 + pitch(e),
                        panning(e) / 127.0f);
      }
    }
    mDataCounter += mDataCounterInc;
  }

  // tww JAIZelAnime::setSpeedModifySound (pitch follows the animation speed for
  // walk/run sounds)
  void speedModify(u32 sound, u32 e, f32 speed) {
    f32 p = pitch(e);
    if (pitchFactor(e) != 0) {
      p += pitchFactor(e) * (speed - 1.0f) / 32;
    }
    int v = volume(e);
    if (speed == 0.0f) {
      v = 0;
    }
    if (volumeFactor(e) != 0) {
      if (::zm::ww_se_id(sound) == JA_SE_LK_HOFUKU) {
        v = speed < 1.2f ? 0 : int((speed - 1.2f) * 35.0f);
      } else {
        v += int(volumeFactor(e) * 2.0f * (speed - 1.0f));
      }
      v = v > 127 ? 127 : v < 0 ? 0 : v;
    }
    ::zm::ww_se_set(sound, u8(v) / 127.0f, p, -1.0f);
  }

  // tww JAIAnimeSound's slots and play state, named after tww's fields.
  Slot mSlots[8];
  const u8* mpData = nullptr;  // the .bas data, null when none
  s32 mDataCounterInc = 1;
  s32 mDataCounterLimit = 0;
  s32 mDataCounter = 0;
  u32 mLoopCount = 0;
  f32 mCurrentTime = 0.0f;
  Vec* mPos = nullptr;
  u32 mMapInfo = 0;
  s8 mReverb = 0;
};
