// The Hero's Shade lessons for WW Link (ww/tp_shade_lessons.cpp) - what WW
// Link's code (ww_cs_shade.inc) reads.
#ifndef ZELDAMIX_WW_ZM_SHADE_H_
#define ZELDAMIX_WW_ZM_SHADE_H_

namespace zm {

// The Shade's gift being shown: the ring item (WwRingItem) he holds up in WW's
// item-get pose, or -1 none. (The Hurricane Spin is text only: never shown
// here.)
int shade_gift_show();
// The WW item of the lesson running (its SKILL_GET demo shows it off):
// WwRingItem, or -1 (lesson 7, or none)
int shade_lesson_item();

}  // namespace zm

#endif  // ZELDAMIX_WW_ZM_SHADE_H_
