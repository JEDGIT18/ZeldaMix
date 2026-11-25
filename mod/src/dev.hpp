// The dev and lab tools (devpad.cpp, devstick.cpp, devstall.cpp,
// debug_dump.cpp, devdemodump.cpp): pad scripts, the keyboard stick, the stall
// watcher and the dumps. Each acts only when its ZM_DEV_* switch is set,
// except dump_tp_link_materials, which hooks.cpp calls once a session.
#ifndef ZELDAMIX_DEV_H_
#define ZELDAMIX_DEV_H_

#include "dolphin/types.h"

class daAlink_c;

namespace zm {

// Lab (ww_boss_lab.inc STEER): a main stick wanted this frame, written into the
// pad after the pad read for the next g_lab_stick_frames reads; and buttons
// at the pad read: g_lab_press pressed for one frame, g_lab_hold held while
// set.
extern float g_lab_stick_x, g_lab_stick_y;
extern int g_lab_stick_frames;
extern u32 g_lab_press, g_lab_hold;
// Lab (ZM_DEV_PADSCRIPT): plays the pad script; called after TP's pad read.
void dev_pad_script();

// Lab (ZM_DEV_KEYSTICK=1): the WASD stick in x / y. False: off, or no key held.
bool dev_key_stick(float* x, float* y);

// Lab (ZM_DEV_STALLDUMP=<directory>): around a call to watch (WW Link's
// execute); a call that runs past 400 ms writes a minidump.
void dev_stall_begin();
void dev_stall_end();

// TP Link's first materials to the game log, once a session.
void dump_tp_link_materials(daAlink_c* link);

// Lab (ZM_DEV_DEMODUMP=<dir>): copies TP object + stage archives off the disc.
void dev_demo_dump();

}  // namespace zm

#endif  // ZELDAMIX_DEV_H_
