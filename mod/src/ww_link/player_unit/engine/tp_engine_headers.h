// Engine headers for the Wind Waker player code, included at global scope from
// Dusklight (TP) before namespace ww opens, so tww's code binds to TP's engine.
// Standard headers come first: the game headers redefine NULL.
#ifndef ZELDAMIX_WW_LINK_PLAYER_UNIT_ENGINE_TP_ENGINE_HEADERS_H_
#define ZELDAMIX_WW_LINK_PLAYER_UNIT_ENGINE_TP_ENGINE_HEADERS_H_

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#include "JSystem/J3DGraphBase/J3DDrawBuffer.h"
#include "JSystem/J3DGraphLoader/J3DAnmLoader.h"
#include "JSystem/JKernel/JKRHeap.h"
#include "JSystem/JKernel/JKRSolidHeap.h"
#include "JSystem/JUtility/JUTAssert.h"
#include "SSystem/SComponent/c_counter.h"
#include "SSystem/SComponent/c_math.h"
#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_arrow.h"
#include "d/actor/d_a_boomerang.h"
#include "d/actor/d_a_demo_item.h"
#include "d/actor/d_a_itembase.h"
#include "d/actor/d_a_obj_movebox.h"
#include "d/actor/d_a_obj_swhang.h"
#include "d/d_attention.h"
#include "d/d_bg_s_acch.h"
#include "d/d_bg_s_lin_chk.h"
#include "d/d_bg_w.h"
#include "d/d_camera.h"
#include "d/d_cc_d.h"
#include "d/d_com_inf_game.h"
#include "d/d_demo.h"
#include "d/d_drawlist.h"
#include "d/d_gameover.h"
#include "d/d_item.h"
#include "d/d_item_data.h"
#include "d/d_kankyo.h"
#include "d/d_kankyo_wether.h"
#include "d/d_particle.h"
#include "d/d_path.h"
#include "d/d_s_play.h"
#include "d/d_scope.h"
#include "f_op/f_op_actor.h"
#include "f_op/f_op_actor_mng.h"
#include "f_op/f_op_camera.h"
#include "f_op/f_op_camera_mng.h"
#include "f_op/f_op_kankyo_mng.h"
#include "f_op/f_op_overlap_mng.h"
#include "m_Do/m_Do_audio.h"
#include "m_Do/m_Do_controller_pad.h"
#include "m_Do/m_Do_graphic.h"
#include "m_Do/m_Do_lib.h"
#include "m_Do/m_Do_mtx.h"
// Wind Waker's own particle runtime (JParticle JPA1, vendored) needs these too
#include "JSystem/JMath/JMATrigonometric.h"
#include "JSystem/JMath/JMath.h"
#include "JSystem/JMath/random.h"
#include "JSystem/JSupport/JSUList.h"
#include "JSystem/JUtility/JUTTexture.h"
#include "JSystem/JUtility/TColor.h"
#include "SSystem/SComponent/c_node.h"
#include "ww_link/player_unit/engine/ww_jgeometry.h"
// the WW item ring: its TP item numbers (sheets/items.json) and X / Y value
#include "ww_link/ww_items/item_ring.h"
// the Hero's Shade lessons: his gift shown (heros_shade_demos.inc)
#include "ww_link/cutscenes/heros_shade_lessons.h"

#endif  // ZELDAMIX_WW_LINK_PLAYER_UNIT_ENGINE_TP_ENGINE_HEADERS_H_
