// The Hero's Shade lessons for WW Link
// (ww_link/cutscenes/heros_shade_lessons.cc) - what WW Link's code
// (heros_shade_demos.inc) reads.
#ifndef ZELDAMIX_WW_LINK_CUTSCENES_HEROS_SHADE_LESSONS_H_
#define ZELDAMIX_WW_LINK_CUTSCENES_HEROS_SHADE_LESSONS_H_

#include "dolphin/types.h"
#include "mods/api.h"

namespace zm {

// The Shade's gift being shown: the ring item (WwRingItem) he holds up in WW's
// item-get pose, or -1 none. (The Hurricane Spin is text only: never shown
// here.)
int ShadeGiftShow();
// The WW item of the lesson running (its SKILL_GET demo shows it off):
// WwRingItem, or -1 (lesson 7, or none)
int ShadeLessonItem();

// WW Link has the Shade's lessons now (F_SP200, not Switch Link's TP mode).
bool ShadeWwLessons();
// The button an item is on.
int ShadeItemButton(int item);  // (WwRingItem; 0 X, 1 Y, -1 none)
// TP's bow is in its item slot.
bool ShadeBowOwned();
bool ShadeBowLesson();  // (the lesson running needs the bow: 4-7)
// Installs the Shade's text and lesson hooks (called by
// InstallShadeLabHooks).
ModResult InstallShadeLessonHooks(ModError* error);
// The Deku Leaf's gale reaches actor `name`: the Hero's Shade and his magic
// ball, in his lessons.
bool ShadeGustTarget(s16 name);

}  // namespace zm

#endif  // ZELDAMIX_WW_LINK_CUTSCENES_HEROS_SHADE_LESSONS_H_
