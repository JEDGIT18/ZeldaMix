// Dev aid: logs how TP's own Link model sets up its materials (TEV stages,
// light channels), so HD Link's materials can match TP's lighting. Runs once
// per session.

#include "mod.hpp"

#include "JSystem/J3DGraphAnimator/J3DModel.h"
#include "JSystem/J3DGraphBase/J3DMaterial.h"
#include "d/actor/d_a_alink.h"

namespace zm {

void dump_tp_link_materials(daAlink_c* link) {
  static bool done = false;
  if (done || !link->mpLinkModel) {
    return;
  }
  done = true;
  J3DModelData* md = link->mpLinkModel->getModelData();
  for (u16 i = 0; i < md->getMaterialNum() && i < 6; i++) {
    J3DMaterial* m = md->getMaterialNodePointer(i);
    J3DColorBlock* cb = m->getColorBlock();
    J3DTevBlock* tb = m->getTevBlock();
    const u8 chans = cb->getColorChanNum();
    std::string line =
        fmt::format("TP mat {} '{}' chans {} :", int(i),
                    md->getMaterialName()->getName(i), int(chans));
    for (u32 c = 0; c < 4; c++) {
      J3DColorChan* ch = cb->getColorChan(c);
      if (!ch) {
        continue;
      }
      line += fmt::format(" ch{}[en{} mat{} amb{} mask{:02X} df{}]", c,
                          int(ch->getEnable()), int(ch->getMatSrc()),
                          int(ch->getAmbSrc()), int(ch->getLightMask()),
                          int(ch->getDiffuseFn()));
    }
    const J3DGXColor* mc = cb->getMatColor(0);
    line +=
        fmt::format(" matcol({},{},{})", int(mc->r), int(mc->g), int(mc->b));
    line += fmt::format(" stages {}:", int(tb->getTevStageNum()));
    for (u32 s = 0; s < tb->getTevStageNum(); s++) {
      J3DTevStage* st = tb->getTevStage(s);
      J3DTevOrder* o = tb->getTevOrder(s);
      const J3DTevOrderInfo& oi = o->getTevOrderInfo();
      line += fmt::format(
          " [ord {}/{}/{} cAB {:02X} cCD {:02X} cOp {:02X} k{:02X}]",
          int(oi.mTexCoord), int(oi.mTexMap), int(oi.mColorChan),
          int(st->mTevColorAB), int(st->mTevColorCD), int(st->mTevColorOp),
          int(tb->getTevKColorSel(s)));
    }
    mods::log::info("{}", line);
  }
}

}  // namespace zm
