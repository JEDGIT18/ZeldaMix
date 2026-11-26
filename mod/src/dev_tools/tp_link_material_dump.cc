// Dev aid: logs how TP's own Link model sets up its materials (TEV stages,
// light channels), so HD Link's materials can match TP's lighting. Runs once
// per session.

#include "mod.h"

#include "JSystem/J3DGraphAnimator/J3DModel.h"
#include "JSystem/J3DGraphBase/J3DMaterial.h"
#include "d/actor/d_a_alink.h"
#include "dev_tools/dev_tools.h"

namespace zm {

void DumpTpLinkMaterials(daAlink_c* link) {
  static bool done = false;
  if (done || !link->mpLinkModel) {
    return;
  }
  done = true;
  J3DModelData* md = link->mpLinkModel->getModelData();
  for (u16 i = 0; i < md->getMaterialNum() && i < 6; ++i) {
    J3DMaterial* m = md->getMaterialNodePointer(i);
    J3DColorBlock* cb = m->getColorBlock();
    J3DTevBlock* tb = m->getTevBlock();
    const u8 chans = cb->getColorChanNum();
    // <string> comes from mod.h: no standard-header block (exception 1).
    // NOLINTNEXTLINE(build/include_what_you_use)
    std::string line =
        fmt::format("TP mat {} '{}' chans {} :", static_cast<int>(i),
                    md->getMaterialName()->getName(i), static_cast<int>(chans));
    for (u32 c = 0; c < 4; ++c) {
      J3DColorChan* ch = cb->getColorChan(c);
      if (!ch) {
        continue;
      }
      line += fmt::format(" ch{}[en{} mat{} amb{} mask{:02X} df{}]", c,
                          static_cast<int>(ch->getEnable()),
                          static_cast<int>(ch->getMatSrc()),
                          static_cast<int>(ch->getAmbSrc()),
                          static_cast<int>(ch->getLightMask()),
                          static_cast<int>(ch->getDiffuseFn()));
    }
    const J3DGXColor* mc = cb->getMatColor(0);
    line += fmt::format(" matcol({},{},{})", static_cast<int>(mc->r),
                        static_cast<int>(mc->g), static_cast<int>(mc->b));
    line += fmt::format(" stages {}:", static_cast<int>(tb->getTevStageNum()));
    for (u32 s = 0; s < tb->getTevStageNum(); ++s) {
      J3DTevStage* st = tb->getTevStage(s);
      J3DTevOrder* o = tb->getTevOrder(s);
      const J3DTevOrderInfo& oi = o->getTevOrderInfo();
      line += fmt::format(
          " [ord {}/{}/{} cAB {:02X} cCD {:02X} cOp {:02X} k{:02X}]",
          static_cast<int>(oi.mTexCoord), static_cast<int>(oi.mTexMap),
          static_cast<int>(oi.mColorChan), static_cast<int>(st->mTevColorAB),
          static_cast<int>(st->mTevColorCD), static_cast<int>(st->mTevColorOp),
          static_cast<int>(tb->getTevKColorSel(s)));
    }
    mods::log::info("{}", line);
  }
}

}  // namespace zm
