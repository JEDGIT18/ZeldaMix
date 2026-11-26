// TP takes Link's sword away (FIXES 2026-11-22: Talo's day-3 event,
// d_a_npc_taro.cpp evtCutProc case 11: dMeter2Info_setSword(0xff, 0) - the
// Wooden Sword handed to Talo). WW Link's sword follows TP's equipped sword
// (ww_engine_calls.inc dComIfGs_getSelectEquip), but a sword already in his
// hand stayed there and B still swung it. TP's rule, every frame at its execute
// start (d_a_alink.cpp:17945): no sword equipped (checkSwordGet) and the sword
// in hand -> deleteEquipItem(FALSE, FALSE): it goes from his hand at once, no
// put-away animation or sound.
// Included in player_unit.cc inside namespace ww, after the player code.
void ZmSwordTaken(daPy_lk_c* b) {
  if (b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e ||
      ::daPy_py_c::checkSwordGet()) {
    return;
  }
  b->deleteEquipItem(FALSE);
  ::zm::Dev(
      "sword: TP has no sword equipped - taken from his hand (TP checkSwordGet rule)");
}
