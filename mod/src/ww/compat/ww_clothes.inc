// WW Link's clothes for TP's (user 2026-10-17): Ordon clothes = WW's casual
// clothes (his Outset outfit: linktexbci4, no hat, his own hair katsura), Zora
// Armor = rs9f's "Blue Tunic", Magic Armor = Fangal_Airbag's "Link with red
// clothes" (Wind Waker HD skin mods, CC BY-NC-ND 4.0, CREDITS.md). The two
// tunics are never bundled: the user's own downloads, converted from <mod
// data>/packs/<zora|magic> (hd/convert.cpp TunicPack) to
// bti/linktex_<armour>.bti; without one he keeps his green tunic in that
// armour. WW swaps his casual clothes the same way: the linktexS3TC entry in
// cl's texture table. (WW's own mpCurrLinktex stays null here: it skips the
// first of the two linktexS3TC headers GameCube's cl has, and the converted HD
// cl has one.) On PC, J3DTexture::setResTIMG keeps the image pointer in its own
// table and rebuilds the GX texture, so every swap goes through it - green too,
// from a copy of his own texture. The casual clothes also hide his hat and belt
// buckle (WW hideHatAndBackle: GC materials "ear(3)" / "ear(8)" = HD cl's
// ear_3_ / ear_8_; WW counts materials, and HD's order differs) and draw his
// hair (katsura, ww_body.inc's draw list) - WW's daPyFlg1_CASUAL_CLOTHES.
// Included in player_tu.cpp inside namespace ww, after the player code.

namespace {
// cl's texture table the state below belongs to
J3DTexture* s_tunic_tex = nullptr;
const ResTIMG* s_tunic_on = nullptr;  // the tunic in it now (nullptr: green)
// his green tunic: header + image, BTI-style (imageOffset 0x20)
std::vector<u8> s_green_tunic;

// cl's linktexS3TC slot (the last one, as WW takes)
int LinktexSlot(J3DModelData* md) {
  J3DTexture* tex = md->getTexture();
  JUTNameTab* names = md->getTextureName();
  if (!tex || !names) {
    return -1;
  }
  int slot = -1;
  for (u16 i = 0; i < tex->getNum(); ++i) {
    if (std::strcmp(names->getName(i), "linktexS3TC") == 0) {
      slot = i;
    }
  }
  return slot;
}

// Copies texture `no` of `tex` (his green tunic, before any swap) into
// s_green_tunic, so it can be put back through setResTIMG later.
void KeepGreen(J3DTexture* tex, u16 no) {
  const ResTIMG* res = tex->getResTIMG(no);
  const u32 size = GXGetTexBufferSize(res->width, res->height, res->format,
                                      res->mipmapCount > 1, res->mipmapCount);
  s_green_tunic.assign(sizeof(ResTIMG) + size, 0);
  ResTIMG* copy = reinterpret_cast<ResTIMG*>(s_green_tunic.data());
  *copy = *res;
  copy->imageOffset = sizeof(ResTIMG);
  copy->paletteOffset = 0;
  std::memcpy(s_green_tunic.data() + sizeof(ResTIMG), tex->getImgDataPtr(no),
              size);
}

// cl's shape drawn with a material, by HD name
void ShowMaterial(J3DModelData* md, const char* name, bool show) {
  JUTNameTab* names = md->getMaterialName();
  if (!names) {
    return;
  }
  for (u16 i = 0; i < md->getMaterialNum(); ++i) {
    if (std::strcmp(names->getName(i), name) != 0) {
      continue;
    }
    J3DShape* shape = md->getMaterialNodePointer(i)->getShape();
    if (!shape) {
      return;
    }
    if (show) {
      shape->show();
    } else {
      shape->hide();
    }
    return;
  }
}
}  // namespace

// ww_sumo.inc: the sumo body in TP's sumo outfit
void ZmSumoLook(daPy_lk_c* b);

// Once a frame while he runs (WwLabSetup), in the Collection screen's
// preview (ww_linkswitch.inc) and while the sumo puppet is drawn (ww_sumo.inc):
// shows the clothes of TP's equipped clothes item on `b` (may be null: nothing
// happens); the tunic texture is swapped only when the wanted one changes.
void ZmArmourTunic(daPy_lk_c* b) {
  if (!b || !b->mpCLModelData) {
    return;
  }
  static ResTIMG* s_casual =
      static_cast<ResTIMG*>(::zm::WwResBti("linktexbci4"));
  static ResTIMG* s_zora =
      static_cast<ResTIMG*>(::zm::WwResBti("linktex_zora"));
  static ResTIMG* s_magic =
      static_cast<ResTIMG*>(::zm::WwResBti("linktex_magic"));
  J3DTexture* tex = b->mpCLModelData->getTexture();
  const int no = LinktexSlot(b->mpCLModelData);
  if (!tex || no < 0) {
    return;
  }
  if (tex != s_tunic_tex) {  // a new body: green, as loaded
    s_tunic_tex = tex;
    s_tunic_on = nullptr;
    s_green_tunic.clear();
  }
  const u8 clothes = ::dComIfGs_getSelectEquipClothes();
  // TP's Ordon clothes: WW's casual clothes (no hat, his hair, the casual
  // texture)
  const bool casual = clothes == ::dItemNo_WEAR_CASUAL_e && s_casual != nullptr;
  if (casual) {
    b->onNoResetFlg1(daPy_lk_c::daPyFlg1_CASUAL_CLOTHES);
  } else {
    b->offNoResetFlg1(daPy_lk_c::daPyFlg1_CASUAL_CLOTHES);
  }
  ShowMaterial(b->mpCLModelData, "ear_3_", !casual);  // his hat
  ShowMaterial(b->mpCLModelData, "ear_8_", !casual);  // his belt buckle
  ZmSumoLook(b);  // TP's sumo outfit: his bare body (ww_sumo.inc)
  const ResTIMG* want = nullptr;
  if (casual) {
    want = s_casual;
  } else if (clothes == ::dItemNo_WEAR_ZORA_e) {
    want = s_zora;
  } else if (clothes == ::dItemNo_ARMOR_e) {
    want = s_magic;
  }
  if (want == s_tunic_on) {
    return;
  }
  if (s_green_tunic.empty()) {
    KeepGreen(tex, static_cast<u16>(no));
  }
  tex->setResTIMG(
      static_cast<u16>(no),
      want ? *want : *reinterpret_cast<const ResTIMG*>(s_green_tunic.data()));
  s_tunic_on = want;
  ::zm::Dev("tunic: {}", want == s_casual  ? "casual (Ordon clothes)"
                         : want == s_zora  ? "blue (Zora Armor)"
                         : want == s_magic ? "red (Magic Armor)"
                                           : "green");
}
