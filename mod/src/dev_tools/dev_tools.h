// The dev and lab tools (dev_tools/pad_script.cc, dev_tools/keyboard_stick.cc,
// dev_tools/stall_watchdog.cc, dev_tools/tp_link_material_dump.cc,
// dev_tools/demo_dump.cc): pad scripts, the keyboard stick, the stall watcher
// and the dumps. Each acts only when its ZM_DEV_* switch is set, except
// DumpTpLinkMaterials, which tp_player_hooks.cc calls once a session.
#ifndef ZELDAMIX_DEV_TOOLS_DEV_TOOLS_H_
#define ZELDAMIX_DEV_TOOLS_DEV_TOOLS_H_

#include "dolphin/types.h"

class daAlink_c;

namespace zm {

// Lab (boss_lab.inc STEER): a main stick wanted this frame, written into the
// pad after the pad read for the next g_lab_stick_frames reads; and buttons
// at the pad read: g_lab_press pressed for one frame, g_lab_hold held while
// set.
extern float g_lab_stick_x, g_lab_stick_y;
extern int g_lab_stick_frames;
extern u32 g_lab_press, g_lab_hold;
// Lab (ZM_DEV_PADSCRIPT): plays the pad script; called after TP's pad read.
void DevPadScript();

// Lab (ZM_DEV_KEYSTICK=1): the WASD stick in x / y. False: off, or no key held.
bool DevKeyStick(float* x, float* y);

// Lab (ZM_DEV_STALLDUMP=<directory>): around a call to watch (WW Link's
// execute); a call that runs past 400 ms writes a minidump.
void DevStallBegin();
void DevStallEnd();

// TP Link's first materials to the game log, once a session.
void DumpTpLinkMaterials(daAlink_c* link);

// Lab (ZM_DEV_DEMODUMP=<dir>): copies TP object + stage archives off the disc.
void DevDemoDump();

}  // namespace zm

#endif  // ZELDAMIX_DEV_TOOLS_DEV_TOOLS_H_
