// WW Link's resource files (ww/resources.cpp): the converted WW archives,
// loaded into their own heap, and the resource lookups WW's code makes.
#ifndef ZELDAMIX_WW_RESOURCES_H_
#define ZELDAMIX_WW_RESOURCES_H_

#include <string>

#include "dolphin/types.h"

class JKRArchive;
class JKRHeap;

namespace zm {

// Returns resource `idx` of WW's "Link" archive from the HD
// conversion (loaded once; null when missing); "Always" gives a white texture
// (or the Grappling Hook's rope).
void* ww_res_get(const char* arc, int idx);
// Returns a token for WW's "LkAnm" archive: reads by index from it go to
// ww_read_idx.
JKRArchive* ww_anm_archive();
// Reads his LkAnm resource `idx` into `buf`; returns the bytes read, 0 when
// it is missing or larger than `buf_size`.
u32 ww_read_idx(void* buf, u32 buf_size, u32 idx);
void ww_anim_preload();
// A converted texture by name (bti/<name>.bti), ResTIMG
void* ww_res_bti(const char* name);
// A converted file (path under the HD cache) read into his resource heap;
// the WW demo animations (ww_lkd.inc) load this way.
u8* ww_res_load(const std::string& rel);
// The WW resources' heap (null until HD Link is loaded)
JKRHeap* ww_res_heap();
int ww_res_lkanm_bck(const char* name);  // dev: LkAnm bck index by name
// Frees WW Link's resources.
void ww_res_unload();

}  // namespace zm

#endif  // ZELDAMIX_WW_RESOURCES_H_
