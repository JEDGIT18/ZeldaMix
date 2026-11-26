// WW Link's resource files (ww_link/resources.cc): the converted WW archives,
// loaded into their own heap, and the resource lookups WW's code makes.
#ifndef ZELDAMIX_WW_LINK_RESOURCES_H_
#define ZELDAMIX_WW_LINK_RESOURCES_H_

#include <string>

#include "dolphin/types.h"

class JKRArchive;
class JKRHeap;

namespace zm {

// Returns resource `idx` of WW's "Link" archive from the HD
// conversion (loaded once; null when missing); "Always" gives a white texture
// (or the Grappling Hook's rope).
void* WwResGet(const char* arc, int idx);
// Returns a token for WW's "LkAnm" archive: reads by index from it go to
// WwReadIdx.
JKRArchive* WwAnmArchive();
// Reads his LkAnm resource `idx` into `buf`; returns the bytes read, 0 when
// it is missing or larger than `buf_size`.
u32 WwReadIdx(void* buf, u32 buf_size, u32 idx);
void WwAnimPreload();
// A converted texture by name (bti/<name>.bti), ResTIMG
void* WwResBti(const char* name);
// A converted file (path under the HD cache) read into his resource heap;
// the WW demo animations (ww_demo_anims.inc) load this way.
u8* WwResLoad(const std::string& rel);
// The WW resources' heap (null until HD Link is loaded)
JKRHeap* WwResHeap();
int WwResLkanmBck(const char* name);  // dev: LkAnm bck index by name
// Frees WW Link's resources.
void WwResUnload();

}  // namespace zm

#endif  // ZELDAMIX_WW_LINK_RESOURCES_H_
