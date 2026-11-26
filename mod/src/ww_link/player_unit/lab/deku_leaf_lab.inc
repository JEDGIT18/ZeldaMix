// Deku Leaf lab helpers (WWITEMS 2026-10-30; the gust's TP side is
// ww_link/ww_items/deku_leaf.cc).
//
// Live tuning file line LEAFDROP=x,y,z,yawDeg: when the line changes, WW Link
// is put there (in the air for glide tests: the drop starts after the lab is
// up, unlike ZM_DEV_POS which moves him once at frame 30). LEAFDROP=up,N: N
// units straight up from where he stands.
//
// Included in player_unit.cc at file scope, after namespace ww is closed; it
// opens namespace zm itself.
namespace zm {
// Reads the tuning file (ZM_DEV_LANTERN_FILE) on every 15th call and applies a
// new LEAFDROP line to both WW Link and `alink`. With ZM_DEV_GLIDETRACE set it
// also traces his held item's model while he glides.
void LeafLab(::daAlink_c* alink) {
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  static int s_n = 0;
  static std::string s_last;
  if (!s_file || !g_body || s_n++ % 15 != 0) {
    return;
  }
  if (std::getenv("ZM_DEV_GLIDETRACE") &&
      g_body->mCurProc == ww::daPy_lk_c::daPyProc_FAN_GLIDE_e) {
    J3DModel* m = g_body->mpEquipItemModel;
    ::zm::Dev(
        "glide: equip {:#x} model {} joints {} base ({:.0f}, {:.0f}, {:.0f}) j0 ({:.0f}, {:.0f}, {:.0f}) scale {:.2f}",
        static_cast<int>(g_body->mEquipItem), reinterpret_cast<void*>(m),
        m ? static_cast<int>(m->getModelData()->getJointNum()) : -1,
        m ? m->getBaseTRMtx()[0][3] : 0.0f, m ? m->getBaseTRMtx()[1][3] : 0.0f,
        m ? m->getBaseTRMtx()[2][3] : 0.0f, m ? m->getAnmMtx(0)[0][3] : 0.0f,
        m ? m->getAnmMtx(0)[1][3] : 0.0f, m ? m->getAnmMtx(0)[2][3] : 0.0f,
        m ? m->getAnmMtx(0)[0][0] : 0.0f);
  }
  std::FILE* f = std::fopen(s_file, "r");
  if (!f) {
    return;
  }
  char line[200];
  while (std::fgets(line, sizeof(line), f)) {
    if (std::strncmp(line, "LEAFDROP=", 9) != 0) {
      continue;
    }
    if (s_last == line) {
      break;
    }
    s_last = line;
    cXyz p = g_body->current.pos;
    f32 yaw = -1.0f, up = 0.0f;
    if (std::sscanf(line + 9, "up,%f", &up) == 1) {
      p.y += up;
    } else if (std::sscanf(line + 9, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) <
               3) {
      break;
    }
    g_body->current.pos = g_body->old.pos = p;
    alink->current.pos = alink->old.pos = p;
    g_body->mAcch.m_gnd.ClearPi();
    g_body->mAcch.ClrGroundHit();
    g_body->mAcch.m_ground_h = -G_CM3D_F_INF;
    g_body->speed.y = 0.0f;
    if (yaw >= 0.0f) {
      g_body->shape_angle.y = g_body->current.angle.y =
          static_cast<s16>(yaw * 182.044f);
    }
    ::zm::Dev("lab: leaf drop at ({:.0f}, {:.0f}, {:.0f})", p.x, p.y, p.z);
    break;
  }
  std::fclose(f);
}
}  // namespace zm
