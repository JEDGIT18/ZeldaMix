// His bombs (inside namespace ww, after tww's player and grab code). User choice (2026-10-15): TP's
// own bomb actor (daNbomb_c) runs the bomb - TP's fuse, physics, Water Bombs, Bomblings, riding the
// Gale Boomerang / Clawshot, the explosion's damage and reach - so TP's walls, boulders and enemies
// react natively; WW gives Link's handling (pull it out over his head, carry, throw, put down: tww's
// grab procs) and the look (WW HD bomb, WW explosion, WW sounds).
// tww's bomb item (d_a_player_main.cpp setItemModel: dItemNo_BOMB_BAG_e) created WW's bomb actor and
// put it in his hands; port rules create TP's player bomb there instead, as TP Link does
// (d_a_alink.cpp: createNormalBombPlayer / createWaterBombPlayer at his hands, then his grab).

// The bombs of the item on that button (TP keeps a count per selected item: its bomb bag)
int zm_bomb_num(int btn) { return ::dComIfGp_getSelectItemNum(btn); }
void zm_bomb_use(int btn) { ::dComIfGp_addSelectItemNum(btn, -1); }
// His bombs alive: TP Link's count (TP's bomb takes itself off it when it goes: decrementBombCnt), at
// most 3 at once as both games have it
int zm_bombs_active() { return ::daAlink_getAlinkActorClass()->mActiveBombNum; }

fopAc_ac_c* zm_tp_bomb_create(daPy_lk_c* link, int btn) {
    MtxP l = link->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
    MtxP r = link->mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
    cXyz pos(0.5f * (l[0][3] + r[0][3]), 0.5f * (l[1][3] + r[1][3]), 0.5f * (l[2][3] + r[2][3]));  // TP: his hands
    const u8 tpItem = ::dComIfGp_getSelectItem(btn);
    fopAc_ac_c* bomb = tpItem == ::dItemNo_WATER_BOMB_e ? ::dBomb_c::createWaterBombPlayer(&pos)
                                                        : ::dBomb_c::createNormalBombPlayer(&pos);
    if (bomb != NULL) ::daAlink_getAlinkActorClass()->mActiveBombNum++;  // TP: mActiveBombNum++
    ::zm::dev("bomb: TP {} bomb (item {:#x}) for button {} -> {}", tpItem == ::dItemNo_WATER_BOMB_e ? "water" : "normal",
        int(tpItem), btn, bomb != NULL ? int(fopAcM_GetID(bomb)) : -1);
    return bomb;
}
