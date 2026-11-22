// Knock-back speed from a TP hit (FIXES 2026-11-22). WW turns the hit's vector (TgRVec = the attacker's AtVec,
// its collider's move this frame) into speed with no limit: damage |vec| * 0.05 + 12, guard / crouch slips
// likewise. TP enemies that park their attack collider far away while idle and MoveCAt it back when they bite
// (Deku Baba E_DB: hide offset (-30000, 10000, -20000), d_a_e_db.cpp:1969 / :1995) hand over that whole jump as
// the AtVec: |vec xz| ~36000 -> WW knock speed 1815, and procDamage's ease-out held him ~50 s. TP Link gets
// the same vector; TP's own rule (d_a_alink_damage.inc procDamageInit ~908) caps the knock speed at
// daAlinkHIO_move mMaxSpeed (23), and TP's guard slip uses fixed speeds. Same cap here, after each WW
// "speed from the hit's vector" (port rule "knock speed TP cap"); the direction stays the vector's, as TP's.
void zm_knock_cap(daPy_lk_c* b) {
    const f32 cap = ::daAlinkHIO_move_c0::m.mMaxSpeed;
    if (b->mNormalSpeed > cap) {
        ::zm::dev("knock: speed {:.1f} capped at TP's {:.0f} (proc {})", b->mNormalSpeed, cap, int(b->mCurProc));
        b->mNormalSpeed = cap;
    }
}
