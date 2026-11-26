// TP's push/pull blocks (Obj_Movebox: Arbiter's Grounds, Sacred Grove...;
// Obj_IceBlock: Snowpeak courtyard) run on WW's own push/pull procs: R "Grab"
// at the block (TP's button and prompt, ww_sw_turn.inc zm_push_wall_near), then
// push / pull with the stick through TP's dBgS::PushPullCallBack. The blocks
// set TP's push-pull keep flag while they slide; ZmPushpullKeep mirrors it so
// he follows the block like TP Link.
// Included in player_tu.cpp inside namespace ww.

// dev: ZM_DEV_PUSHBLOCK=1 - lab trace: R prompt changes and every TP push block
// near him that moves
// ZM_DEV_MOVEBOX=type: a TP push/pull block (Obj_Movebox; 0 wood 1.5m, 1 stone
// 1.5m, 6 grave; no path or switch) 200 in front of Link, squared to his facing
// Called from WwLabSetup.
void WwLabPushblock(::daAlink_c* alink) {
  static bool s_spawned = false;
  if (const char* v = std::getenv("ZM_DEV_MOVEBOX"); v && !s_spawned) {
    s_spawned = true;
    cXyz pos(alink->current.pos.x + 200.0f * cM_ssin(alink->shape_angle.y),
             alink->current.pos.y,
             alink->current.pos.z + 200.0f * cM_scos(alink->shape_angle.y));
    // angle z = no path (0xFF), no second switch
    csXyz ang(0, alink->shape_angle.y, -1);
    const u32 param =
        0x0000FFFFu | (static_cast<u32>(std::atoi(v) & 0xF) << 24);
    const fpc_ProcID id =
        ::fopAcM_create(::fpcNm_Obj_Movebox_e, param, &pos,
                        fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
    ::zm::Dev(
        "lab: push block spawned (proc id {}, param {:#x}) at ({:.0f}, {:.0f}, {:.0f})",
        static_cast<int>(id), param, pos.x, pos.y, pos.z);
  }
  static const bool kDevPushBlockOn =
      std::getenv("ZM_DEV_PUSHBLOCK") != nullptr;
  if (!kDevPushBlockOn) {
    return;
  }
  static int s_r = -1;
  const int r = ::dComIfGp_getRStatus();
  if (r != s_r) {
    ::zm::Dev("pushblock: R status {:#x} -> {:#x}", s_r, r);
  }
  s_r = r;
  struct Blk {
    fpc_ProcID id;
    cXyz pos;
  };
  static Blk s_blk[8] = {};
  struct Ctx {
    ::daAlink_c* link;
  } ctx{alink};
  ::fopAcIt_Judge(
      [](void* ac, void* data) -> void* {
        ::fopAc_ac_c* a = reinterpret_cast<::fopAc_ac_c*>(ac);
        const s16 name = ::fopAcM_GetName(a);
        if (name != ::fpcNm_Obj_Movebox_e && name != ::fpcNm_Obj_IceBlock_e) {
          return nullptr;
        }
        if (a->current.pos.abs(
                (reinterpret_cast<Ctx*>(data))->link->current.pos) > 800.0f) {
          return nullptr;
        }
        Blk* slot = nullptr;
        for (Blk& b : s_blk) {
          if (b.id == ::fopAcM_GetID(a)) {
            slot = &b;
            break;
          }
        }
        if (slot == nullptr) {
          for (Blk& b : s_blk) {
            if (b.id == 0) {
              slot = &b;
              break;
            }
          }
          if (slot == nullptr) {
            return nullptr;
          }
          *slot = {::fopAcM_GetID(a), a->current.pos};
          ::zm::Dev("pushblock: block {:#x} at ({:.0f}, {:.0f}, {:.0f})",
                    static_cast<int>(name), a->current.pos.x, a->current.pos.y,
                    a->current.pos.z);
          return nullptr;
        }
        if (slot->pos.abs(a->current.pos) >= 10.0f) {
          ::zm::Dev("pushblock: block {:#x} moved to ({:.0f}, {:.0f}, {:.0f})",
                    static_cast<int>(name), a->current.pos.x, a->current.pos.y,
                    a->current.pos.z);
          slot->pos = a->current.pos;
        }
        return nullptr;
      },
      &ctx);
}
