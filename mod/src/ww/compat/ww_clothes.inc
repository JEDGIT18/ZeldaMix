// WW Link's Zora Armor (user 2026-10-17): while TP's Zora Armor is worn, his body texture is the one from
// rs9f's "Blue Tunic" for Wind Waker HD (https://gamebanana.com/mods/523301, CC BY-NC-ND 4.0, texture
// change by rs9f). Never bundled: the user's own download, converted from <mod data>/packs/Blue Tunic
// (hd/convert.cpp blue_tunic_pack) to bti/linktex_zora.bti; without it he keeps his green tunic.
// WW swaps his casual clothes the same way: the linktexS3TC header in cl's texture table. (WW's own
// mpCurrLinktex stays null here: it skips the first of the two linktexS3TC headers GameCube's cl has, and
// the converted HD cl has one.)

namespace {
ResTIMG s_heroLinktex;                 // the header the blue one replaced
ResTIMG* s_heroSlot = nullptr;         // the table slot it came from

const u8* timg_image(const ResTIMG* t) { return reinterpret_cast<const u8*>(t) + t->imageOffset; }

// cl's linktexS3TC slot (the last one, as WW takes)
int linktex_slot(J3DModelData* md) {
    J3DTexture* tex = md->getTexture();
    JUTNameTab* names = md->getTextureName();
    if (!tex || !names) return -1;
    int slot = -1;
    for (u16 i = 0; i < tex->getNum(); i++) {
        if (std::strcmp(names->getName(i), "linktexS3TC") == 0) slot = i;
    }
    return slot;
}
}  // namespace

void zm_zora_tunic(daPy_lk_c* b) {
    if (!b || !b->mpCLModelData) return;
    static ResTIMG* s_blue = static_cast<ResTIMG*>(::zm::ww_res_bti("linktex_zora"));
    if (!s_blue) return;
    J3DTexture* tex = b->mpCLModelData->getTexture();
    const int no = linktex_slot(b->mpCLModelData);
    if (no < 0) return;
    ResTIMG* slot = tex->getResTIMG(u16(no));
    const bool blue = timg_image(slot) == timg_image(s_blue);
    const bool want = ::dComIfGs_getSelectEquipClothes() == ::dItemNo_WEAR_ZORA_e &&
                      !b->checkNoResetFlg1(daPy_lk_c::daPyFlg1_CASUAL_CLOTHES);
    if (want && !blue) {
        s_heroLinktex = *slot;
        s_heroSlot = slot;
        tex->setResTIMG(u16(no), *s_blue);
    } else if (!want && blue && s_heroSlot == slot) {
        *slot = s_heroLinktex;
        s_heroSlot = nullptr;
    }
}
