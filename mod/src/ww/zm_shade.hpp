// The Hero's Shade lessons for WW Link (ww/tp_shade_lessons.cpp) - what WW
// Link's code (ww_cs_shade.inc) reads.
#ifndef ZELDAMIX_WW_ZM_SHADE_H_
#define ZELDAMIX_WW_ZM_SHADE_H_

#include "dolphin/types.h"
#include "mods/api.h"

namespace zm {

// The Shade's gift being shown: the ring item (WwRingItem) he holds up in WW's
// item-get pose, or -1 none. (The Hurricane Spin is text only: never shown
// here.)
int shade_gift_show();
// The WW item of the lesson running (its SKILL_GET demo shows it off):
// WwRingItem, or -1 (lesson 7, or none)
int shade_lesson_item();

// WW Link has the Shade's lessons now (F_SP200, not Switch Link's TP mode).
bool shade_ww_lessons();
// The button an item is on.
int shade_item_button(int item);  // (WwRingItem; 0 X, 1 Y, -1 none)
// TP's bow is in its item slot.
bool shade_bow_owned();
bool shade_bow_lesson();  // (the lesson running needs the bow: 4-7)
// Installs the Shade's text and lesson hooks (called by
// install_shade_lab_hooks).
ModResult install_shade_lesson_hooks(ModError* error);
// The Deku Leaf's gale reaches actor `name`: the Hero's Shade and his magic
// ball, in his lessons.
bool shade_gust_target(s16 name);

}  // namespace zm

#endif  // ZELDAMIX_WW_ZM_SHADE_H_
