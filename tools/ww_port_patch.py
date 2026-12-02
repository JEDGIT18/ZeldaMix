#!/usr/bin/env python3
"""Patches the vendored Wind Waker player code for TP's engine.

Source-level adaptations of the vendored tww player code (mod/third_party/tww)
to Dusklight's (TP's) engine, where a compat definition in
mod/src/ww_link/player_unit can't do it (member names of TP classes, forward
declarations that would hide TP classes). Each rule is a regex with the
reason; the script is idempotent and the result is committed, so
`git log -p -- mod/ww/tww mod/third_party/tww` shows every change (the tree
was mod/ww/tww before the folder rename).

Each entry of RULES is a tuple (pattern, replacement, reason) or (pattern,
replacement, reason, file name); a rule with a file name applies to that file
only. The rules run in table order with re.M over every .cpp, .inc and .h file
directly in mod/third_party/tww/src and mod/third_party/tww/include, except
d_particle.*. Many rules match text that other rules wrote, some only on a
later run: the order of the table matters, and a rebuild from the verbatim
sources needs several runs.

Usage:

  python -I tools/ww_port_patch.py

Arguments are ignored (`--check` too): every run writes the files it changes
and prints "patched N files".
"""

from __future__ import annotations

import os
import re

ROOT = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
    "mod",
    "third_party",
    "tww",
)

# Each rule's literals stay on one line: pyink cannot split them (pyguide 3.2,
# line 1282), and re-wrapping a rule's text by hand could change what it does.
# pylint: disable=line-too-long
RULES: list[tuple[str, str, str] | tuple[str, str, str, str]] = [
    # TP's cucco glide (cucco_glide.inc): his ledge jump with a cucco in hand
    # leaves with TP's cucco speeds and glides by TP's rules instead of WW's
    # speed ahead
    (
        r"(    mProcVar0\.m34D0 = -1;\r?\n    mProcVar1\.m34D2 = 3;)(\r?\n)(    return true;)",
        r"\1\2    ZmCuccoJumpInit(this); // [zeldamix] TP's cucco jump\2\3",
        "cucco jump",
        "d_a_player_main.cpp",
    ),
    (
        r"(BOOL daPy_lk_c::procAutoJump\(\) \{\r?\n)    if \(mProcVar0\.m34D0 == 0\) \{",
        r"\1    if (ZmCuccoGlideFrame(this)) { // [zeldamix] TP's cucco glide: its own speed ahead" + "\n" + r"    } else if (mProcVar0.m34D0 == 0) {",
        "cucco glide",
        "d_a_player_main.cpp",
    ),
    # ... and the cucco stays in his hands: WW lets a load drift up off his
    # hands while he falls
    (
        r"            \} else if \(checkModeFlg\(ModeFlg_MIDAIR\) && speed\.y < 0\.0f\) \{",
        r"            } else if (checkModeFlg(ModeFlg_MIDAIR) && speed.y < 0.0f && !ZmCuccoInHand(this)) { // [zeldamix] he hangs from a cucco",
        "cucco stays in his hands",
        "d_a_player_grab.inc",
    ),
    # TP's crawl holes: an invisible wall (wall code 6) closes every hole's
    # mouth; it marks the hole for TP Link's "Enter" and is no wall to a
    # crawler (d_a_alink_crawl.inc getCrawlMoveVec, changeCrawlAutoMoveProc).
    # WW's crawl, the same code without that, stopped at it (user 2026-12-01)
    (
        r"(int daPy_lk_c::getCrawlMoveVec\(cXyz\* param_0, cXyz\* param_1, cXyz\* param_2\) \{\r?\n    mLinkLinChk\.Set\(param_0, param_1, this\);\r?\n    if \(dComIfG_Bgsp\(\)->LineCross\(&mLinkLinChk\))\) \{",
        r"\1 && dComIfG_Bgsp()->GetWallCode(mLinkLinChk) != 6) { // [zeldamix] TP's crawl-hole mouth is no wall to a crawler",
        "crawl through TP's hole mouths",
        "d_a_player_crawl.inc",
    ),
    (
        r"(    mLinkLinChk\.Set\(param_1, &sp70, this\);\r?\n    if \(!dComIfG_Bgsp\(\)->LineCross\(&mLinkLinChk\))\) \{",
        r"\1 || dComIfG_Bgsp()->GetWallCode(mLinkLinChk) == 6) { // [zeldamix] TP's crawl-hole mouth is no wall to a crawler",
        "crawl turns past TP's hole mouths",
        "d_a_player_crawl.inc",
    ),
    # TP's crawl tunnels are wider than WW's: TP takes two facing walls 70 to
    # 95 apart for a tunnel (WW 60 to 75), probes 95 ahead and 55 to the side
    # at a bend (WW 75 and 50) and steps 1.5 * 95 round one (WW 75); with WW's
    # sizes he saw no tunnel and stopped at the first bend
    (
        r"m370C\.([xz]) ([+-])= 75\.0f \*",
        r"m370C.\1 \2= 1.5f * 95.0f /* [zeldamix] TP's tunnel size (WW 75) */ *",
        "crawl bend step of TP's tunnels",
        "d_a_player_crawl.inc",
    ),
    (
        r"\(75\.0f \* temp_f(\d+)\)",
        r"(95.0f /* [zeldamix] TP's tunnel size (WW 75) */ * temp_f\1)",
        "crawl probes of TP's tunnels",
        "d_a_player_crawl.inc",
    ),
    (
        r"\(50\.0f \* temp_f(\d+)\)",
        r"(55.0f /* [zeldamix] TP's tunnel size (WW 50) */ * temp_f\1)",
        "crawl side probes of TP's tunnels",
        "d_a_player_crawl.inc",
    ),
    (
        r"\(\*plane->GetNP\(\) \* 75\.0f\);",
        r"(*plane->GetNP() * 95.0f /* [zeldamix] TP's tunnel size (WW 75) */);",
        "crawl far wall probe of TP's tunnels",
        "d_a_player_crawl.inc",
    ),
    (
        r"temp_f31 < SQUARE\(75\.0f\) && temp_f31 > SQUARE\(60\.0f\)\) \{",
        r"temp_f31 < SQUARE(95.0f) && temp_f31 > SQUARE(70.0f)) { // [zeldamix] TP's tunnel widths (WW 60 to 75)",
        "crawl tunnel widths of TP",
        "d_a_player_crawl.inc",
    ),
    # TP items whose poses borrow the Grappling Hook's throw animations (Fishing
    # Rod cast, Ball and Chain): WW's "rope ready" check then runs with no hook
    # actor and read its parameter through a null pointer (crash when a cast
    # ended mid-swing, 2026-12-01)
    (
        r"(    himo2_class\* rope = \(himo2_class\*\)mActorKeepEquip\.getActor\(\);\n)(    u32 uVar2 = fopAcM_GetParam\(rope\);)",
        r"\1    if (rope == NULL) return FALSE; // [zeldamix] a TP item's pose, no Grappling Hook out\n\2",
        "rope ready check without a hook actor",
        "d_a_player_rope.inc",
    ),
    # TP's push/pull walls (turning switches, blocks; switch_turn.inc): TP
    # offers "Grab" within 51 of one even when he isn't walking into it; WW's
    # front-wall check gave up without a wall hit
    (
        r"    if \(!mAcch\.ChkWallHit\(\) && !checkModeFlg\(ModeFlg_HOOKSHOT \| ModeFlg_PUSHPULL\)\) \{",
        r"    if (!mAcch.ChkWallHit() && !checkModeFlg(ModeFlg_HOOKSHOT | ModeFlg_PUSHPULL) && !ZmPushWallNear(this)) { // [zeldamix] TP push walls",
        "push wall grab within reach",
    ),
    # TP's turning switches (switch_turn.inc): WW's front-wall check takes the
    # TOPMOST of its three wall lines that hits; at a TP turn-switch handle (a
    # short block) that line can hit a sloped/top polygon as the handle wobbles
    # while charging, and the push dropped (or no Grab showed). While
    # pushing/pulling or at a TP push wall, a non-wall hit lets the lower lines
    # look instead (TP's setFrontWallType checks from the lowest line up)
    (
        r"(    for \(i = 2; i >= 0; i--\) \{\r?\n        start\.set\(current\.pos\.x, current\.pos\.y \+ mAcchCir\[i\]\.GetWallH\(\), current\.pos\.z\);\r?\n        end\.set\(start\.x \+ \(sin \* \(25\.0f \+ radius\)\), start\.y, start\.z \+ \(cos \* \(25\.0f \+ radius\)\)\);\r?\n        mLinkLinChk\.Set\(&start, &end, this\);\r?\n)        if \(dComIfG_Bgsp\(\)->LineCross\(&mLinkLinChk\)\) \{",
        r"\1        if (dComIfG_Bgsp()->LineCross(&mLinkLinChk) && !((checkModeFlg(ModeFlg_PUSHPULL) || ZmPushWallNear(this)) && std::abs(dComIfG_Bgsp()->GetTriPla(mLinkLinChk)->GetNP()->y) > 0.05f)) { // [zeldamix] TP turn switches",
        "push wall lines skip non-walls",
    ),
    # TP stands 50 from the block's face while pushing/pulling
    # (procCoPushPullWaitInit); WW's 40 put him over the hole a pushed Kakariko
    # grave leaves, and he dropped in and let go
    (
        r"m370C\.(x|z) = m3724\.\1 \+ 40\.0f \* cM_s(sin|cos)\(m352C\);",
        r"m370C.\1 = m3724.\1 + 50.0f * cM_s\2(m352C); // [zeldamix] TP's 50",
        "push stance distance TP",
    ),
    # Ledges: WW climbs up to 170, TP Link up to 250 (TP's levels need it). User
    # 2026-10-17: WW's climbs up to 170, and 170-250 a hop and climb: WW's
    # jump-and-hang (type 9) with a real hop for the extra height
    # (high_ledge_climb.inc). setFrontWallType looks up to ZmLedgeMax (250 on
    # foot) ...
    (
        r"m_HIO->mWallCatch\.m\.field_0x18",
        "ZmLedgeMax(this)",
        "ledges up to TP's 250",
    ),
    # ... and the step (small jump) limit: WW's 75 empty-handed, TP's step rule
    # while carrying (TP Link steps up to 100 with a load: the Snowpeak cannon's
    # 76 loading step for "Insert"; high_ledge_climb.inc ZmStepMax)
    (
        r"m_HIO->mWallCatch\.m\.field_0xC\b",
        "ZmStepMax(this)",
        "carry step TP",
    ),
    # Knock-back from a TP hit: WW's speed = |hit vector| * rate + base,
    # uncapped; a TP Deku Baba's bite hands over its hidden collider's jump
    # (~36000) -> speed 1815, 50 s stuck. TP caps at its max run speed
    # (procDamageInit; knock_back.inc)
    (
        r"(mNormalSpeed =\s*\(m_HIO->mDam\.mDamage\.m\.field_0x[0-9A-Fa-f]+ \* damage_vec->absXZ\(\)\) \+\s*m_HIO->mDam\.mDamage\.m\.field_0x[0-9A-Fa-f]+;)(?! ZmKnockCap)",
        r"\1 ZmKnockCap(this); // [zeldamix] TP's knock speed cap",
        "knock speed TP cap",
    ),
    # ... but the guard slips (critic r1, D59) follow TP's guard-slip rule
    # instead: TP's speed per attack class and TP's slow-down (knock_back.inc
    # ZmGuardSlipTp), after WW's own values are set (its poses stay)
    (
        r"( ZmKnockCap\(this\); // \[zeldamix\] TP's knock speed cap)(?=\r?\n\s+mProcVar0\.m34D0 = m_HIO->m(?:Nockback|Guard)\.m\.field_0x2;)",
        r"",
        "guard slip: no knock cap",
    ),
    (
        r"(        m35AC = m_HIO->m(?:Nockback\.m\.field_0x28|Guard\.m\.field_0x24);[^\r\n]*)(\r?\n)(?!        ZmGuardSlipTp)",
        r"\1\2        ZmGuardSlipTp(this); // [zeldamix] TP's guard slip: speed by attack class, TP's slow-down\2",
        "guard slip TP speeds",
    ),
    # The A label for his jump attack (locked on, sword out): WW shows its
    # "Jump" (end of daPy_lk_c::execute: UNK43 -> JUMP_e); TP shows "Attack" for
    # it (d_a_alink.cpp:18811, UNK_134 -> BUTTON_STATUS_ATTACK at the end of its
    # frame). TP's label; the jump attack itself still reads UNK43 earlier in
    # the frame (checkNextAction)
    (
        r"(        if \(dComIfGp_getDoStatus\(\) == dActStts_UNK43 && !ZmPedestalStrike\(\)\) \{\r?\n)            (?:dComIfGp_setDoStatus\(dActStts_JUMP_e\);|::dComIfGp_setDoStatus\(::BUTTON_STATUS_ATTACK, 0\);)[^\r\n]*",
        r"\1            ::dComIfGp_setDoStatus(::BUTTON_STATUS_ATTACK, 0); // [zeldamix] TP's label (Attack) for the jump attack",
        "jump attack label TP",
    ),
    # ... and the vertical jump rises the rest before he catches the ledge
    (
        r"(    mNormalSpeed = 0\.0f;\r?\n    speed\.y = 0\.0f;\r?\n)(    return true;\r?\n\}\r?\n\r?\n/\* 80116FEC-80117088)",
        r"\1    ZmVjumpInit(this); // [zeldamix] a hop for ledges above WW's reach\n\2",
        "high ledge hop init",
    ),
    (
        r"(BOOL daPy_lk_c::procVerticalJump\(\) \{\r?\n    int iVar1;\r?\n\r?\n)(?!    ZmVjumpRise)",
        r"\1    ZmVjumpRise(this); // [zeldamix] the hop up to a ledge above WW's reach\n",
        "high ledge hop",
    ),
    (
        r"if \((?:zm_vjump_hopping\(this\) \|\| )?!changeAutoJumpProc\(\)\) \{[^\r\n]*",
        "if (ZmNoAutoFall(this) || !changeAutoJumpProc()) { // [zeldamix] no fall mid-hop or mid-push",
        "no fall mid hop",
    ),
    # The Zora Armor under water (user 2026-10-17: swim freely like TP Link,
    # TP's logic; zora_armor_swim.inc): under the surface TP's pitch / speed /
    # buoyancy / surfacing instead of WW's buoyancy ...
    (
        r"(BOOL daPy_lk_c::changeSwimUpProc\(\) \{\r?\n)(?!    if \(const int zr)",
        r"\1    if (const int zr = ZmZoraSwimUp(this); zr >= 0) return zr; // [zeldamix] TP's Zora Armor swim\n",
        "zora swim under water",
    ),
    # ... falling into the water TP's entry speed (a fast fall otherwise sank
    # him to the bottom: he hovers deep down) ...
    (
        r"(            else if \(speed\.y > 0\.0f\) \{\r?\n                speed\.y = 0\.0f;\r?\n            \}\r?\n)(?!            ZmZoraWaterEntry)(\r?\n            f32 oldSpeedY)",
        r"\1            ZmZoraWaterEntry(this); // [zeldamix] TP's Zora Armor: TP's entry speed\n\2",
        "zora water entry",
    ),
    # ... and at the surface A = Dive
    (
        r"(current\.pos\.y = mWaterY;\r?\n(?:        setSwimTail\(\);\r?\n)?    \}\r?\n\r?\n)(?!    if \(checkNoResetFlg0\(daPyFlg0_UNK100\)\) ZmZoraDive)(    if \(checkNextModeSwim\(\)\) \{)",
        r"\1    if (checkNoResetFlg0(daPyFlg0_UNK100)) ZmZoraDive(this); // [zeldamix] TP's Zora Armor: A = Dive\n\2",
        "zora dive at the surface",
    ),
    # TP's dKy_tevstr_c names the same fields differently (d_kankyo_tev_str.h).
    # WW's actor toon colours (lit K0, shade C0) tint his particles (grass,
    # water, fan wind); TP lights actors with GX lights and has none (its
    # TevColor/TevKColor are TEV add registers, ~0, which drew them black):
    # ww_engine_calls.inc ZmActorK0/c0, the daylight pair the toon smoke uses.
    (
        r"tevStr\.mColorK0\b",
        "ZmActorK0()",
        "WW actor toon colour K0: TP has none (ZmActorK0)",
    ),
    (
        r"tevStr\.mColorC0\b",
        "ZmActorC0()",
        "WW actor toon colour C0: TP has none (ZmActorC0)",
    ),
    (
        r"tevStr\.mFogColor\b",
        "tevStr.FogCol",
        "dKy_tevstr_c: WW mFogColor = TP FogCol",
    ),
    (
        r"tevStr\.mRoomNo\b",
        "tevStr.room_no",
        "dKy_tevstr_c: WW mRoomNo = TP room_no",
    ),
    (
        r"tevStr\.mEnvrIdxOverride\b",
        "tevStr.YukaCol",
        "dKy_tevstr_c: WW mEnvrIdxOverride = TP YukaCol (floor poly color)",
    ),
    # 64-bit: tww passes Link's `this` through 32-bit integers (GameCube
    # pointers are 32-bit).
    (
        r"\(u32 i_userArea",
        "(uintptr_t i_userArea",
        "joint callbacks carry a pointer: uintptr_t on PC",
    ),
    (
        r"daPy_jointAfterCallback\(u32 userArea",
        "daPy_jointAfterCallback(uintptr_t userArea",
        "joint callbacks carry a pointer: uintptr_t on PC",
    ),
    (
        r"u32 buffer_start = reinterpret_cast<u32>\(",
        "uintptr_t buffer_start = reinterpret_cast<uintptr_t>(",
        "heap pointer arithmetic: uintptr_t on PC",
    ),
    (
        r"buffer_start = reinterpret_cast<u32>\(",
        "buffer_start = reinterpret_cast<uintptr_t>(",
        "heap pointer arithmetic: uintptr_t on PC",
    ),
    (
        r"reinterpret_cast<void\*>\(reinterpret_cast<u32>\(tmp_img\)",
        "reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(tmp_img)",
        "texture pointer arithmetic: uintptr_t on PC",
    ),
    # J3D texture-pattern / SRT animation API changed between WW's and TP's
    # JSystem. These drive the face (eyes, brows, mouth: converter btps from
    # HD's texture patterns, btks for the eye scroll). TP's
    # J3DTexNoAnm/J3DTexMtxAnm take (index, animation) in their constructor and
    # J3DMaterialAnm keeps copies of them (WW kept pointers).
    (
        r"m_texNoAnms\[i\]\.setAnmTexPattern\(btp\);",
        "m_texNoAnms[i] = J3DTexNoAnm(i, btp); // [zeldamix] TP J3DTexNoAnm API",
        "TP J3DTexNoAnm API",
    ),
    (
        r"m_texMtxAnm\[i\]\.setAnmTransform\(btk\);",
        "m_texMtxAnm[i] = J3DTexMtxAnm(i, btk); // [zeldamix] TP J3DTexMtxAnm API",
        "TP J3DTexMtxAnm API",
    ),
    (
        r"m_texNoAnms\[i\]\.setAnmIndex\(i\);",
        "m_texNoAnms[i] = J3DTexNoAnm(i, btp); // [zeldamix] TP J3DTexNoAnm API",
        "TP J3DTexNoAnm API",
    ),
    (
        r"m_texMtxAnm\[no\]\.setAnmIndex\(no\);",
        "// [zeldamix] index: TP's J3DTexMtxAnm constructor above",
        "TP J3DTexMtxAnm API",
    ),
    (
        r"btk->getSRTCenter\(no\)\.(x|y|z)\b",
        r"btk->getSRTCenter(no)->\1",
        "TP returns a pointer",
    ),
    (
        r"mpCLModelData->setTexMtxAnimator\(mpTexScrollResData, m_texMtxAnm, NULL\);",
        "::ww::WwSetTexMtxAnimator(mpCLModelData, mpTexScrollResData, m_texMtxAnm); // [zeldamix] TP J3DModelData API",
        "TP J3DModelData API",
    ),
    (
        r"if \(mTexMtxAnm\[i\]\) \{",
        "if (getTexMtxAnm(i).getAnmFlag()) { // [zeldamix] TP J3DMaterialAnm keeps copies",
        "TP J3DMaterialAnm API",
    ),
    (
        r"JKRReadIdResource\(m_tex_anm_heap\.m_buffer, 0x1000, btpIdx, dComIfGp_getLkDemoAnmArchive\(\)\);",
        "// [zeldamix] demo face BTP: planned",
        "WW demo archive",
    ),
    (
        r"\bJ3DNode\* node\b",
        "J3DJoint* node",
        "TP joint callbacks take J3DJoint",
    ),
    (
        r"sp10\.mColor\.(r|g|b|a)\b",
        r"sp10.\1",
        "TP J3DGXColorS10 is a GXColorS10",
    ),
    (
        r"mpAttention = &dComIfGp_getAttention\(\);",
        "mpAttention = dComIfGp_getAttention();",
        "TP returns a pointer",
    ),
    (
        r"mpAttention->getActionBtn(X|Y|Z)\(\)",
        "(dAttList_c*)NULL /* [zeldamix] WW X/Y/Z talk: none in TP */",
        "WW-only attention buttons",
    ),
    (
        r"boomerang->onCancelFlg\(\);",
        "(void)boomerang; // [zeldamix] items stage",
        "TP boomerang differs",
    ),
    (
        r"movebox->set_rollCrash\(\);",
        "(void)movebox; // [zeldamix] TP movebox has no roll crash",
        "TP movebox",
    ),
    (
        r"daDitem_c::FLAG_UNK01 \| daDitem_c::FLAG_UNK04",
        "0 /* [zeldamix] WW get-item demo flags */",
        "WW demo item flags",
    ),
    (r"msg_p->mStatus\b", "::zm::WwMsgStatus(msg_p)", "TP msg_class differs"),
    (r"msg_p->mSelectNum\b", "0", "TP msg_class differs"),
    (
        r"daNpc_Sarace_c::ship_race_result = 3;",
        "// [zeldamix] no boat race in TP",
        "absent",
    ),
    (
        r"mLightInfluence\.mPos\b",
        "mLightInfluence.mPosition",
        "TP LIGHT_INFLUENCE",
    ),
    (
        r"mLightInfluence\.mPower\b",
        "mLightInfluence.mPow",
        "TP LIGHT_INFLUENCE",
    ),
    (
        r"new\(0x20\) u8\[0x1000\]",
        "new u8[0x1000]",
        "JKR aligned new: plain new on PC",
    ),
    (
        r"ret\ =\ mSwgripmsabBckAnim\.init\(mpSwgripmsModel\->getModelData\(\),\ bck,\ false,\ J3DFrameCtrl::EMode_LOOP\);",
        "ret = bck ? mSwgripmsabBckAnim.init(bck, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init",
        "TP mDoExt_bckAnm init",
    ),
    (
        r"ret\ =\ TRUE;\ \(void\)bck;\ //\ \[zeldamix\]\ sword\ stage(?=\r?$)",
        "ret = bck ? mSwgripmsabBckAnim.init(bck, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init",
        "TP mDoExt_bckAnm init",
    ),
    (
        r"ret\ =\ mYaura00rBrk\.init\(tmp_modelData,\ brk,\ false,\ J3DFrameCtrl::EMode_LOOP\);",
        "ret = brk ? mYaura00rBrk.init(tmp_modelData, brk, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1) : TRUE; // [zeldamix] TP mDoExt_brkAnm::init",
        "TP mDoExt_brkAnm init",
    ),
    (
        r"ret\ =\ TRUE;\ \(void\)brk;\ //\ \[zeldamix\]\ magic\ armor\ aura:\ not\ in\ TP(?=\r?$)",
        "ret = brk ? mYaura00rBrk.init(tmp_modelData, brk, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1) : TRUE; // [zeldamix] TP mDoExt_brkAnm::init",
        "TP mDoExt_brkAnm init",
    ),
    (
        r"mtl->getBlend\(\)->getType\(\)",
        "mtl->getBlend()->getBlendMode()",
        "TP J3DBlend naming",
    ),
    (
        r"pos_p = demo_actor_p->getTrans\(\);",
        "{ static cXyz s_demoTrans; s_demoTrans = demo_actor_p->getTrans(); pos_p = &s_demoTrans; }",
        "TP dDemo_actor_c returns by value",
    ),
    (
        r"demo_actor_p->getRatate\(\)->y",
        "demo_actor_p->getRatate().y",
        "TP dDemo_actor_c returns by value",
    ),
    (
        r"^static actor_method_class2 l_daPy_Method = \{\s*$",
        "#if 0 // [zeldamix] WW Link isn't registered as a process; TP's daAlink_c stays the player\nstatic actor_method_class2 l_daPy_Method = { // [zeldamix]",
        "no WW process profile",
    ),
    (
        r"/\* field_0x30   \*/ 2,\r?\n\};\s*\Z",
        "/* field_0x30   */ 2,\n};\n#endif // [zeldamix]\n",
        "no WW process profile",
    ),
    (
        r"JKRReadIdResource\(m_tex_scroll_heap\.m_buffer, 0x800, btkIdx, dComIfGp_getLkDemoAnmArchive\(\)\);",
        "// [zeldamix] demo face BTK: planned",
        "WW demo archive",
    ),
    (
        r"::zm::WwMsgStatus\(msg_p\) = (\w+);",
        r"// [zeldamix] TP msg_class differs (message status \1)",
        "TP msg_class",
    ),
    (
        r"new\(0x20\) u8\[(0x[0-9A-Fa-f]+)\]",
        r"new u8[\1]",
        "JKR aligned new: plain new on PC",
    ),
    (
        r"ret\ =\ mYuchw00Bck\.init\(tmp_modelData,\ bck,\ 1,\ J3DFrameCtrl::EMode_LOOP\);",
        "ret = bck ? mYuchw00Bck.init(bck, 1, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init",
        "TP mDoExt_bckAnm init",
    ),
    (
        r"ret\ =\ TRUE;\ \(void\)bck;\ //\ \[zeldamix\]\ Deku\ Leaf:\ items\ stage(?=\r?$)",
        "ret = bck ? mYuchw00Bck.init(bck, 1, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init",
        "TP mDoExt_bckAnm init",
    ),
    (
        r"m_texMtxAnm\[no\]\.setAnmTransform\(btk\);",
        "m_texMtxAnm[no] = J3DTexMtxAnm(no, btk); // [zeldamix] TP J3DTexMtxAnm API",
        "TP J3DTexMtxAnm API",
    ),
    (
        r"ret\ =\ mAtngshaBck\.init\(mpShaModel\->getModelData\(\),\ bck,\ false,\ J3DFrameCtrl::EMode_NONE\);",
        "ret = bck ? mAtngshaBck.init(bck, false, J3DFrameCtrl::EMode_NONE, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init",
        "TP mDoExt_bckAnm init",
    ),
    (
        r"ret\ =\ TRUE;\ \(void\)bck;\ //\ \[zeldamix\]\ shield\ stage(?=\r?$)",
        "ret = bck ? mAtngshaBck.init(bck, false, J3DFrameCtrl::EMode_NONE, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init",
        "TP mDoExt_bckAnm init",
    ),
    (
        r"ret\ =\ mYmgcs00Brk\.init\(tmp_modelData,\ brk,\ false,\ J3DFrameCtrl::EMode_LOOP\);",
        "ret = brk ? mYmgcs00Brk.init(tmp_modelData, brk, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1) : TRUE; // [zeldamix] TP mDoExt_brkAnm::init",
        "TP mDoExt_brkAnm init",
    ),
    (
        r"ret\ =\ TRUE;\ \(void\)brk;\ //\ \[zeldamix\]\ sword\ stage\ \(glow\)(?=\r?$)",
        "ret = brk ? mYmgcs00Brk.init(tmp_modelData, brk, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1) : TRUE; // [zeldamix] TP mDoExt_brkAnm::init",
        "TP mDoExt_brkAnm init",
    ),
    (r"dBgW::PPLABEL_UNK4\b", "dBgW::PPLABEL_4", "TP name"),
    # Animation buffers x4: HD animations converted from FSKA are larger than
    # the GameCube BCKs the slots were sized for (largest converted: 35 KB;
    # slots become 36 KB).
    (
        r"m_anm_heap_under\[UNDER_MOVE0_e\]\.m_buffer = new u8\[0xB400\];",
        "m_anm_heap_under[UNDER_MOVE0_e].m_buffer = new u8[0x2D000]; // [zeldamix] x4",
        "HD anim size",
    ),
    (
        r"m_buffer\) \+ 0x2400;",
        "m_buffer) + 0x9000; // [zeldamix] x4",
        "HD anim size",
    ),
    (
        r"m_buffer\) \+ 0x4800;",
        "m_buffer) + 0x12000; // [zeldamix] x4",
        "HD anim size",
    ),
    (
        r"m_buffer\) \+ i\*0x2400;",
        "m_buffer) + i*0x9000; // [zeldamix] x4",
        "HD anim size",
    ),
    (
        r"if \(i_bufSize == 0xB400\) \{",
        "if (i_bufSize == 0x2D000) { // [zeldamix] x4",
        "HD anim size",
    ),
    (
        r"i_bufSize = 0x4800;",
        "i_bufSize = 0x12000; // [zeldamix] x4",
        "HD anim size",
    ),
    (
        r"(getUnderUpperAnime\([^;]*), 0x2400\);",
        r"\1, 0x9000); // [zeldamix] x4",
        "HD anim size",
    ),
    (
        r"(getUnderUpperAnime\([^;]*), 0xB400\);",
        r"\1, 0x2D000); // [zeldamix] x4",
        "HD anim size",
    ),
    (
        r"getAnimeResource\(&m_anm_heap_upper\[i_upperIdx\], i_resIdx, 0x2400\);",
        "getAnimeResource(&m_anm_heap_upper[i_upperIdx], i_resIdx, 0x9000); // [zeldamix] x4",
        "HD anim size",
    ),
    # Face texture animation runs (converter v35 writes the face btps). Undo the
    # earlier stubs of the vendored tree (these match only the stubbed text;
    # verbatim tww is unaffected).
    (
        r"(daPy_lk_c::\w+\([^)]*\) \{) return(?: NULL)?; // \[zeldamix\] face anims planned",
        r"\1",
        "face anims run",
    ),
    (
        r"(void daPy_lk_c::initTextureScroll\(\) \{) m_tex_eye_scroll\[0\] = new daPy_matAnm_c\(\); m_tex_eye_scroll\[1\] = new daPy_matAnm_c\(\); return; // \[zeldamix\] face anims planned",
        r"\1",
        "face anims run",
    ),
    (
        r"\(void\)btk; // \[zeldamix\] face BTK: planned(\r?\n[ \t]*)// \[zeldamix\] face BTK: planned(?=\r?$)",
        r"m_texMtxAnm[no] = J3DTexMtxAnm(no, btk); // [zeldamix] TP J3DTexMtxAnm API\1// [zeldamix] index: TP's J3DTexMtxAnm constructor above",
        "TP J3DTexMtxAnm API",
    ),
    (
        r"\(void\)btk; // \[zeldamix\] face BTK: planned",
        "m_texMtxAnm[i] = J3DTexMtxAnm(i, btk); // [zeldamix] TP J3DTexMtxAnm API",
        "TP J3DTexMtxAnm API",
    ),
    (
        r"\(void\)btp; // \[zeldamix\] face BTP: planned",
        "m_texNoAnms[i] = J3DTexNoAnm(i, btp); // [zeldamix] TP J3DTexNoAnm API",
        "TP J3DTexNoAnm API",
    ),
    (
        r"^([ \t]*)// \[zeldamix\] face BTP: planned(?=\r?$)",
        r"\1m_texNoAnms[i] = J3DTexNoAnm(i, btp); // [zeldamix] TP J3DTexNoAnm API",
        "TP J3DTexNoAnm API",
    ),
    (
        r"^([ \t]*)// \[zeldamix\] face BTK: planned(?=\r?$)",
        r"\1::ww::WwSetTexMtxAnimator(mpCLModelData, mpTexScrollResData, m_texMtxAnm); // [zeldamix] TP J3DModelData API",
        "TP J3DModelData API",
    ),
    (
        r"if \(false\) \{ // \[zeldamix\] face BTK: planned \(TP J3DMaterialAnm keeps this private\)",
        "if (getTexMtxAnm(i).getAnmFlag()) { // [zeldamix] TP J3DMaterialAnm keeps copies",
        "TP J3DMaterialAnm API",
    ),
    # Model instances for the HD body (more materials/shapes than GameCube's
    # cl.bdl) need more heap.
    (
        r"u32 heapSize = 0xB0000;",
        "u32 heapSize = 0x2C0000; // [zeldamix] x4 for HD models",
        "HD model size",
    ),
    # The bridge (mod/src/ww_link/player_unit/moves/body.inc) reads the body's
    # model and state fields.
    (
        r"^private:(\r?)$",
        r"public: // [zeldamix] bridge reads fields (was private)\1",
        "bridge access",
    ),
    # The HD eyes/brows are depth-tested (TP has no EFB alpha), so playerInit's
    # split of their shapes into ZOn/ZOffNone/ZOffBlend no longer comes out
    # 4/4/4: keep the writes inside the arrays.
    (
        r"^(\s*)(mpZ(?:OffBlend|OffNone|On)Shape)\[(\w+)\+\+\] = mtl->getShape\(\);",
        r"\1if (\3 < 4) \2[\3++] = mtl->getShape(); // [zeldamix] bounded",
        "HD eye shapes",
    ),
    # Slopes: TP's maps expect TP's slide rule (steep untagged ground slides),
    # see tp_bridge.cc.
    (
        r"if \(iVar2 != NULL && dComIfG_Bgsp\(\)->GetGroundCode\(mAcch\.m_gnd\) != 8 && iVar3 == 1\) \{",
        "if (iVar2 != NULL && ::zm::WwTpSlideGround(iVar2->GetNP()->y, dComIfG_Bgsp()->GetGroundCode(mAcch.m_gnd), iVar3)) { // [zeldamix] TP's slide rule",
        "TP slopes",
    ),
    # Sword stage. JKR's aligned array new for the sword's buffers: plain new on
    # PC (current heap).
    (
        r"new \(0x20\) (u8|Vec)\[",
        r"new \1[",
        "JKR aligned new: plain new on PC",
    ),
    # The sword's material animations are read from LkAnm into raw buffers; the
    # converter doesn't write btk/brk/bpk yet, so an unfilled buffer gets an
    # empty animation instead of a parse.
    (
        r"static_cast<(J3DAnm\w+)\*>\(J3DAnmLoaderDataBase::load\(buffer\)\)",
        r"::ww::WwAnmLoadOrEmpty<\1>(buffer)",
        "unconverted material anims",
    ),
    (
        r"BOOL ret = mSwordAnim\.init\(modelData, bck, false, J3DFrameCtrl::EMode_LOOP\);",
        "BOOL ret = bck ? mSwordAnim.init(bck, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init",
        "TP mDoExt_bckAnm init",
    ),
    # TP's J3DAnmColor / material color animators work on the material table.
    (
        r"mpCutfBpk->searchUpdateMaterialID\(modelData\);",
        "mpCutfBpk->searchUpdateMaterialID(&modelData->getMaterialTable());",
        "TP J3D material table",
    ),
    (
        r"modelData->entryMatColorAnimator\(",
        "modelData->getMaterialTable().entryMatColorAnimator(",
        "TP J3D material table",
    ),
    # Parry: WW enemies publish attack windows (fopEn_enemy_c::setBtAttackData);
    # TP's enemies don't.
    (
        r"\b(\w+)->getBt(AttackType|StartFrame|NowFrame|EndFrame|MaxDis|Height|BodyR)\(\)",
        r"::ww::ww_enemy_bt_\2(\1)",
        "TP enemies have no parry data",
    ),
    # WW's screen shakes on TP's camera: WW passes "every flag" (-0x21,
    # -0x31...), and TP's dCamera_c::shakeCamera reads bit 0x40 as TEN TIMES the
    # shake (WW has no such bit) - each hit he took or dealt bounced the view
    # +-50 up and down on alternate frames for ~6 frames (user 2026-11-21: the
    # lock-on camera shakes; PARRY2 camtrace j2.log). Without it: WW's own 1x
    # shake (bits 2 / 4 / 8 / 0x10 / 0x20 mean the same in both).
    (
        r"(\.StartShock\((?:DEMO_SELECT\([^)]*\)|[^,()]+), )(DEMO_SELECT\([^)]*\)|-0x[0-9a-fA-F]+)(,)",
        r"\1(\2) & ~0x40 /* [zeldamix] TP: 0x40 = 10x shake */\3",
        "WW shakes: no TP 10x bit",
    ),
    # Sword blur texture: GameCube's is 16x4 I4 and WW hardcodes that; the HD
    # one is 64x16 RGBA8.
    (
        r"u16 texWidth = 16;",
        "u16 texWidth = mpTex->width; // [zeldamix] HD blur texture",
        "HD blur texture",
    ),
    (
        r"u16 texHeight = 4;",
        "u16 texHeight = mpTex->height; // [zeldamix] HD blur texture",
        "HD blur texture",
    ),
    (
        r"GXTexFmt texFormat = GX_TF_I4;",
        "GXTexFmt texFormat = (GXTexFmt)mpTex->format; // [zeldamix] HD blur texture",
        "HD blur texture",
    ),
    # His aiming dot's size: sheets/items.json aim_dot_scale (Wind Waker HD's is
    # smaller than the GameCube's 10)
    (
        r"mDoMtx_stack_c::scaleM\(10\.0f, 10\.0f, 10\.0f\);",
        "mDoMtx_stack_c::scaleM(f32(::ww::zm::sheets::kItems_boomerang.aim_dot_scale), f32(::ww::zm::sheets::kItems_boomerang.aim_dot_scale), 1.0f); // [zeldamix] HD dot size",
        "aim dot size",
    ),
    # His aiming dot / lock mark: the sight display list (extracted from the
    # game binary by tww) as GX calls
    (
        r"GXCallDisplayList\(&l_sightDL, sizeof\(l_sightDL\) - 0x09\);",
        "ZmSightMaterial(); ZmSightQuad(); // [zeldamix] display list as GX calls",
        "aim sight",
    ),
    (
        r"// \[zeldamix\] WW lock-on sight: TP draws its own",
        "ZmSightMaterial(); ZmSightQuad(); // [zeldamix] display list as GX calls",
        "aim sight",
    ),
    (
        r"GXInitTexObj\(&texObj, mpSightTex, 0x80, 0x80, GX_TF_I4, GX_CLAMP, GX_CLAMP, GX_FALSE\);",
        "ZmSightBallTexobj(&texObj); // [zeldamix] his aiming dot's ball texture",
        "aim sight",
    ),
    (
        r"fopKyM_create\(fpcNm_WATER_MARK_e,[^;]*\);",
        "// [zeldamix] WW water mark: not in TP",
        "WW-only kankyo",
    ),
    (
        r"(\.init\([^;]*J3DFrameCtrl::EMode_NONE, 1\.0f, 0, -1), true, 0\);",
        r"\1); // [zeldamix] TP mDoExt_brkAnm::init",
        "TP mDoExt_brkAnm init",
    ),
    # The Mirror Shield's 4-weight skin: our converted shms model draws through
    # GPU envelopes (as the body does); WW's CPU J3DSkinDeform expects the
    # GameCube vertex layout and folds it.
    (
        r"if \(mpShmsModel->setSkinDeform\(shmsSkinDeform, 1\) != J3DErrType_Success \) \{",
        "if (false) { /* [zeldamix] HD shms skins through envelopes, not J3DSkinDeform */",
        "HD shield skinning",
    ),
    # Spin swirl colors: Wind Waker HD shows the Hero's Sword colors
    # (yellow-green) for every sword, including the full-power Master Sword
    # (recorded 2026-10-12); the GameCube table differs.
    (
        r"^( {28})(prm0|prm1|env) = &(?:fm|nm)_turn_(prm0|prm1|env);(?=\r?$)",
        r"\1\2 = &n_turn_\3; // [zeldamix] WWHD: one swirl color",
        "WWHD swirl colors",
    ),
    # TP defines mDoExt_MtxCalcOldFrame; a forward declaration inside namespace
    # ww would hide it.
    (
        r"^class mDoExt_MtxCalcOldFrame;\s*$",
        "// [zeldamix] uses TP's mDoExt_MtxCalcOldFrame",
        "TP has this class",
    ),
    # Bow (items stage). TP's dComIfGp_getAttention returns a pointer; WW's a
    # reference.
    (
        r"dAttention_c& attention = dComIfGp_getAttention\(\);",
        "dAttention_c& attention = *dComIfGp_getAttention(); // [zeldamix] TP returns a pointer",
        "TP attention pointer",
    ),
    # WW's archery minigame NPC (daNpc_So_c, the bow game's rest-arrow count)
    # isn't in TP.
    (
        r"\(\(daNpc_So_c\*\)dComIfGp_event_getPt1\(\)\)->getMiniGameRestArrow\(\) > 0",
        "false /* [zeldamix] WW archery minigame NPC: not in TP */",
        "WW minigame NPC",
    ),
    (
        r"int ret = mSwordAnim\.init\(tmp_modelData, bck, false, J3DFrameCtrl::EMode_LOOP\);",
        "int ret = mSwordAnim.init(bck, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false); // [zeldamix] TP mDoExt_bckAnm::init",
        "TP mDoExt_bckAnm init",
    ),
    # The arrow header forward-declares J3D classes; inside namespace ww they
    # would hide TP's.
    (
        r"^class (J3DAnmTextureSRTKey|J3DMaterial);[ \t]*(?=\r?$)",
        r"// [zeldamix] uses TP's \1",
        "TP has this class",
    ),
    # Face animations. HD's cl orders its materials differently (seven "ear"
    # materials first): WW's GameCube material numbers for eyeL/eyeR (1, 4) and
    # mouth (0xE) become name checks.
    (
        r"if \(matID != 1 && matID != 4\) \{",
        'if (!::ww::WwClMatIs(mpCLModelData, matID, "eye")) { // [zeldamix] HD cl material order',
        "HD cl materials",
    ),
    (
        r"if \(matID != 0xE\) \{",
        'if (!::ww::WwClMatIs(mpCLModelData, matID, "mouth")) { // [zeldamix] HD cl material order',
        "HD cl materials",
    ),
    # Converted eye-scroll btks bake every frame (largest 18 KB; GameCube's fit
    # 2 KB).
    (
        r"m_tex_scroll_heap\.m_buffer = new u8\[0x800\];",
        "m_tex_scroll_heap.m_buffer = new u8[0x8000]; // [zeldamix] HD btk size",
        "HD btk size",
    ),
    (
        r"JKRReadIdxResource\(m_tex_scroll_heap\.m_buffer, 0x800,",
        "JKRReadIdxResource(m_tex_scroll_heap.m_buffer, 0x8000 /* [zeldamix] HD btk size */,",
        "HD btk size",
    ),
    # The animation heaps hold one J3D animation object each, sized for 32-bit
    # GameCube classes.
    (
        r"\*pHeap = mDoExt_createSolidHeapFromGameToCurrent\(heapSize, 0x20\);",
        "*pHeap = mDoExt_createSolidHeapFromGameToCurrent(heapSize * 4, 0x20); // [zeldamix] 64-bit J3D animation classes",
        "64-bit sizes",
    ),
    # A face animation the read didn't fill gets an empty one instead of a parse
    # of garbage.
    (
        r"static_cast<(J3DAnmTexPattern|J3DAnmTextureSRTKey)\*>\(J3DAnmLoaderDataBase::load\((m_tex_anm_heap|m_tex_scroll_heap)\.m_buffer\)\)",
        r"::ww::WwAnmLoadOrEmpty<\1>(\2.m_buffer)",
        "unconverted face anims",
    ),
    # WW hands control back to Link (changePlayer(this)) when he takes damage.
    # TP's player and camera target must stay TP's daAlink_c: given the WW body,
    # TP code calls daAlink virtuals on it (crash in the next NPC's execute,
    # e.g. daNpc_Aru_c::setParam -> checkHorseRide).
    (
        r"^(void daPy_py_c::changePlayer\(fopAc_ac_c\* newPlayer\) \{(\r?\n))(?!    newPlayer = )",
        r"\1    newPlayer = ::zm::WwTpActor(newPlayer); // [zeldamix] TP's player is daAlink_c, not the WW body\2",
        "TP player identity",
    ),
    # Sword damage: TP Link's attack power per swing class and TP's light-sword
    # material (user chose "match TP per sword", sheets/equipment.json). WW's
    # values are WW's scale (Hero's Sword 1).
    (
        r"^( +)cps->SetAtAtp\(atp\);(\r?\n)",
        r"\1cps->SetAtAtp(type == AT_TYPE_SWORD ? ::ww::ZmTpSwordAtp(atp, int(spl)) : atp); // [zeldamix] TP Link's power\2"
        r"\1if (type == AT_TYPE_SWORD) cps->SetAtMtrl(::zm::WwTpSwordMtrl()); // [zeldamix] TP's light sword rule\2",
        "TP sword damage",
    ),
    # Every other attack (Deku Leaf swing, Skull Hammer...) carries no material:
    # a Light Sword swing's LIGHT stayed on the colliders and TP's light
    # switches (d_a_obj_swLight.cpp checkHit) took his leaf swing for Sols'
    # light
    (
        r"if \(type == AT_TYPE_SWORD\) cps->SetAtMtrl\(::zm::WwTpSwordMtrl\(\)\);",
        "cps->SetAtMtrl(type == AT_TYPE_SWORD ? ::zm::WwTpSwordMtrl() : u8(::dCcD_MTRL_NONE));",
        "no material for non-sword attacks",
    ),
    # His attacks' hit-sound type in TP's numbering (sheets/hit_sounds.json read
    # WW -> TP): WW's wood 4 is TP's wolf bite, WW's metal 5 TP's wood
    (
        r"^( +)cps->SetAtSe\(se\);(\r?\n)",
        r"\1cps->SetAtSe(::zm::WwHitSeToTp(se)); // [zeldamix] TP hit sound type\2",
        "his hit sound types in TP's numbering",
    ),
    (r"dKy_getEnvlight\(\)\.", "dKy_getEnvlight()->", "TP returns a pointer"),
    # Hosted actors (ww_link/player_unit/ww_items/hosted_item_actors.inc): WW
    # code deletes and finds actors through ww:: versions; TP's same-signature
    # ones would also be found by argument lookup, so qualify.
    (
        r"(?<![:\w])fopAcM_(delete|SearchByID)\(",
        r"::ww::fopAcM_\1(",
        "hosted WW actors",
    ),
    # His boomerang's HD model is lit like his body (HD Link's toon lighting).
    (
        r"^( +)(dKy_getEnvlight\(\)->(settingTevStruct\(TEV_TYPE_ACTOR, &current\.pos, &tevStr\)|setLightTevColorType\(mpModel, &tevStr\));)",
        r"\1// \2 // [zeldamix] lit as his body (WwDrawHdItem)",
        "HD item model",
    ),
    (
        r"mpModel = mDoExt_J3DModel__create\(modelData, 0x80000, 0x37220202\);",
        "mpModel = mDoExt_J3DModel__create(modelData, 0x80000, 0x37221222); // [zeldamix] HD model: his body's update flags",
        "HD item model",
    ),
    (
        r"(?<!// )mDoExt_modelUpdateDL\(mpModel\);",
        "::zm::WwDrawHdItem(mpModel); // [zeldamix] HD model, toon lit",
        "HD item model",
    ),
    # His arrows: HD model lit like his body, as the boomerang
    (
        r"^( +)(g_env_light\.(settingTevStruct\(TEV_TYPE_ACTOR, &current\.pos, &tevStr\)|setLightTevColorType\(mpModel, &tevStr\));)",
        r"\1// \2 // [zeldamix] lit as his body (WwDrawHdItem)",
        "HD item model",
    ),
    (
        r"mpModel = mDoExt_J3DModel__create\(modelData, 0x00080000, 0x11000022\);",
        "mpModel = mDoExt_J3DModel__create(modelData, 0x00080000, 0x37221222); // [zeldamix] HD model: his body's update flags",
        "HD item model",
    ),
    # His arrows rebound off hard ground as WW's do (stone, metal, ice, damage,
    # freeze), but the ground is TP's, whose attribute 0 numbers surfaces
    # differently (only grass 4 and lava 6 match WW): the surfaces TP's own
    # arrow rebounds from (d_a_arrow.cpp procMove: attribute 2, 8, 10, 0xE).
    (
        r"attribCode == dBgS_Attr_STONE_e \|\|(\s+)attribCode == dBgS_Attr_METAL_e \|\|\s+attribCode == dBgS_Attr_ICE_e \|\|\s+attribCode == dBgS_Attr_DAMAGE_e \|\|\s+attribCode == dBgS_Attr_FREEZE_e",
        r"/* [zeldamix] TP's hard surfaces (TP d_a_arrow.cpp procMove) */ attribCode == 2 ||\1attribCode == 8 ||\1attribCode == 10 ||\1attribCode == 0xE",
        "arrow rebound: TP's surface codes",
    ),
    # Picking a stuck arrow back up shows WW's 10-arrow item flying to him: TP's
    # item numbers differ (WW's 0x10 is TP's 30 arrows), so TP's 10-arrow item
    # (TP's own arrow shows its 1-arrow item there).
    (
        r"fopAcM_createItemForSimpleDemo\(&current\.pos, dItemNo_ARROW_10_e,",
        "fopAcM_createItemForSimpleDemo(&current.pos, ::dItemNo_ARROW_10_e /* [zeldamix] TP's item number */,",
        "arrow pickup: TP item number",
    ),
    # His attacks' target groups in TP's numbering: WW's 'vs other' is 0x08,
    # TP's other objects (signs and the like) are group 0x10 (TP's own sword and
    # arrow attacks set 0x1B: 0x2 | 0x8 | 0x10), so with WW's bits his sword,
    # arrows and boomerang never hit them (user: the sign took no sword or arrow
    # hits, 2026-10-14). ww_engine_calls.inc kZmTpAtVsOther / kZmTpAtGrpAll.
    (
        r"(?<![:\w])cCcD_AtSPrm_VsOther_e\b",
        "kZmTpAtVsOther",
        "TP attack group: other objects",
    ),
    (
        r"(?<![:\w])cCcD_AtSPrm_GrpAll_e\b",
        "kZmTpAtGrpAll",
        "TP attack group: all",
    ),
    # First-person bow (Wind Waker HD look): his arms are bent and stretched for
    # the camera (body.inc ZmFpArmPose), after WW's own joint adjustments.
    (
        r"(\n    \}\n)(    return true;\n\}\n\n/\* 80103A88-80103AAC)",
        r"\1    ZmFpArmPose(this, i_jointNo, i_transInfo, i_quat);  // [zeldamix] first-person bow arms\n\2",
        "first-person bow arm pose",
    ),
    # His hookshot's chain: tww draws it from geometry, texture and a material
    # display list it extracts from the game binary; the link draw is rebuilt in
    # item_actor_gx.inc (ZmHookshotChainDraw) with HD's chain texture
    # (converter: ProgramTexture chainS3TC).
    (
        r"^(l_matDL__d_hookshot\(l_chainS3TCTEX\);)",
        r"// \1 [zeldamix] rebuilt: ZmHookshotChainDraw",
        "hookshot chain material",
    ),
    (
        r"(void daHookshot_shape::draw\(\) \{\r?\n)(?:.*\n)*?(\}\r?\n\r?\n/\* 800F12C8)",
        r"\1    ZmHookshotChainDraw(reinterpret_cast<daHookshot_c*>(getUserArea()));  // [zeldamix] rebuilt chain draw\n\2",
        "hookshot chain draw",
    ),
    # His hookshot hits as TP's Clawshot: TP's hookshot attack type (WW 1 << 15,
    # TP 1 << 14); its colliders belong to TP Link (no TP process for it), so
    # its hit callback finds it another way.
    (
        r"(/\* SrcObjAt  Type    \*/ )AT_TYPE_HOOKSHOT,",
        r"\1::AT_TYPE_HOOKSHOT /* [zeldamix] TP's Clawshot type */,",
        "TP hookshot attack type",
    ),
    (
        r"daHookshot_c\* i_this = \(daHookshot_c\*\)hookshot_actor;",
        "daHookshot_c* i_this = (daHookshot_c*)ZmHookshotOfOwner(hookshot_actor); // [zeldamix] owner is TP Link\n    if (!i_this) return;",
        "hookshot hit owner",
    ),
    # what a shot of his takes hold of, by TP's rule
    # (d_a_alink_hook.inc:249-271): the nearest hit, none on a shielded part (it
    # bounces back) or a part TP's Clawshot goes through: hookshot_on_actors.inc
    (
        r"mSightCps\.SetAtHitCallback\(NULL\);",
        "mSightCps.SetAtHitCallback(ZmHookshotShotHit); // [zeldamix] TP's hit rule (hookshot_on_actors.inc)",
        "hookshot shot callback",
    ),
    (
        r"if \(mSightCps\.ChkAtHit\(\)\) \{(\r?\n\s+)fopAc_ac_c\* hit_ac = mSightCps\.GetAtHitAc\(\);",
        r"if (mSightCps.ChkAtHit() && ZmHookshotHit(this)) { // [zeldamix] TP's hit rule\1fopAc_ac_c* hit_ac = ZmHookshotHitAc();",
        "hookshot shot hit",
    ),
    (
        r"current\.pos = \*mSightCps\.GetAtHitPosP\(\);(\r?\n\s+mCarryOffset = current\.pos - hit_ac->current\.pos;)",
        r"current.pos = ZmHookshotHitPos();\1",
        "hookshot shot hit pos",
    ),
    (
        r"(void ZmHookActorHit\(daHookshot_c\*, fopAc_ac_c\*\);)(?! bool ZmHookshotHit)",
        r"\1 bool ZmHookshotHit(daHookshot_c*); fopAc_ac_c* ZmHookshotHitAc(); const cXyz& ZmHookshotHitPos(); void ZmHookshotShotHit(fopAc_ac_c*, dCcD_GObjInf*, fopAc_ac_c*, dCcD_GObjInf*);",
        "hookshot shot hit decls",
    ),
    # TP's Clawshot turns after a locked target in flight (checkChaseHookshot,
    # d_a_alink_hook.inc:363, 1080-1087): hookshot_on_actors.inc
    (
        r"(?<!ZmHookshotChaseStart\(\); )mSightCps\.SetAtHitCallback\(ZmHookshotShotHit\);",
        "ZmHookshotChaseStart(); mSightCps.SetAtHitCallback(ZmHookshotShotHit);",
        "hookshot chase start",
    ),
    (
        r"(?<!ZmHookshotChase\(this\); )cXyz sp8C = current\.pos \+ \(mMoveVec \* ZmHookshotShotUnits\(\)\);",
        "ZmHookshotChase(this); cXyz sp8C = current.pos + (mMoveVec * ZmHookshotShotUnits());",
        "hookshot chase",
    ),
    (
        r"(void ZmHookActorArrive\(daHookshot_c\*\);)(?! void ZmHookshotChase)",
        r"\1 void ZmHookshotChaseStart(); void ZmHookshotChase(daHookshot_c*);",
        "hookshot chase decls",
    ),
    # (procHookshotMove, hook:1526: his body's pitch follows the target
    # meanwhile)
    (
        r"(        if \(hookshot->checkWait\(\)\) \{\r?\n            setBlendAtnMoveAnime\(fVar1\);\r?\n            setBodyAngleXReadyAnime\(\);\r?\n        \})(\r?\n    \}\r?\n    return true;)",
        r"\1 else if (ZmHookshotChasing()) { setBodyAngleXReadyAnime(); } // [zeldamix] TP: the Clawshot turns after its target\2",
        "hookshot chase body",
    ),
    # and with TP's Clawshot power: 0 (d_a_alink_hook.inc SetAtAtp(0)): it
    # stuns; TP's enemies that die to it do so by their own rule (Keese: health
    # 1, minus 1 per clawshot hit). User: match TP.
    (
        r"(TP's Clawshot type \*/,\r?\n\s*/\* SrcObjAt  Atp     \*/ )0x01,",
        r"\g<1>0 /* [zeldamix] TP's Clawshot power */,",
        "TP hookshot power",
    ),
    # His hookshot hang (TP's Clawshot puzzles: hang on a wall target, aim, fire
    # at the next; WW's hookshot drops him on arrival): a proc added to WW's
    # table (ww_link/player_unit/ww_items/hookshot_hang.inc), entered where WW's
    # hookshot flight would drop him.
    (
        r"(        daPyProc_DEMO_ICE_SLIP_e = 0xDA,)(\r?\n)(?!\s+daPyProc_ZM_HOOKSHOT_WALL_e)",
        r"\1\2        daPyProc_ZM_HOOKSHOT_WALL_e = 0xDB, // [zeldamix] hookshot wall hang\2        daPyProc_ZM_SWITCH_HANG_e = 0xDC, // [zeldamix] TP hang switch\2",
        "hookshot hang proc id",
    ),
    (
        r"(    /\* 0xDA \*/ \{&daPy_lk_c::dProcIceSlip,\s+ModeFlg_00000001 \| ModeFlg_00000400\},)(\r?\n)(?!\s+/\* 0xDB)",
        r"\1\2    /* 0xDB */ {&daPy_lk_c::procZmHookshotWall,       ModeFlg_MIDAIR | ModeFlg_HOOKSHOT}, // [zeldamix] hookshot wall hang\2    /* 0xDC */ {&daPy_lk_c::procZmSwitchHang,         ModeFlg_MIDAIR}, // [zeldamix] TP hang switch\2",
        "hookshot hang proc entry",
    ),
    (
        r"(    BOOL procHookshotFly\(\);)(\r?\n)(?!\s+BOOL procZmHookshotWall_init)",
        r"\1\2    BOOL procZmHookshotWall_init(); // [zeldamix] hookshot wall hang (hookshot_hang.inc)\2    BOOL procZmHookshotWall();\2    BOOL procZmSwitchHang_init(fopAc_ac_c*); // [zeldamix] TP hang switch (hookshot_hang.inc)\2    BOOL procZmSwitchHang();\2",
        "hookshot hang decls",
    ),
    (
        r"(        if \(mAcch\.ChkGroundHit\(\)\) \{\r?\n            checkNextMode\(0\);\r?\n        \} else \{\r?\n            )procFall_init\(1, 0\.0f\);(\r?\n        \}\r?\n        voiceStart\(10\);)",
        r"\1if (!procZmHookshotWall_init()) procFall_init(1, 0.0f); // [zeldamix] hang on TP's hookshot spots\2",
        "hookshot hang entry",
    ),
    # His hookshot ceiling hang (TP's Clawshot roof targets: hang below, turn,
    # fire at the next; user: WW's rope poses): a third added proc
    # (hookshot_hang.inc procZmHookshotRoof).
    (
        r"(        daPyProc_ZM_SWITCH_HANG_e = 0xDC, // \[zeldamix\] TP hang switch)(\r?\n)(?!\s+daPyProc_ZM_HOOKSHOT_ROOF_e)",
        r"\1\2        daPyProc_ZM_HOOKSHOT_ROOF_e = 0xDD, // [zeldamix] hookshot ceiling hang\2",
        "hookshot roof proc id",
    ),
    (
        r"(    /\* 0xDC \*/ \{&daPy_lk_c::procZmSwitchHang,\s+ModeFlg_MIDAIR\}, // \[zeldamix\] TP hang switch)(\r?\n)(?!\s+/\* 0xDD)",
        r"\1\2    /* 0xDD */ {&daPy_lk_c::procZmHookshotRoof,       ModeFlg_MIDAIR | ModeFlg_HOOKSHOT}, // [zeldamix] hookshot ceiling hang\2",
        "hookshot roof proc entry",
    ),
    (
        r"(    BOOL procZmSwitchHang\(\);)(\r?\n)(?!\s+BOOL procZmHookshotRoof_init)",
        r"\1\2    BOOL procZmHookshotRoof_init(); // [zeldamix] hookshot ceiling hang (hookshot_hang.inc)\2    BOOL procZmHookshotRoof();\2",
        "hookshot roof decls",
    ),
    # TP's monkey bars (vine ceilings, GetMonkeyBarsCode: TP's roof hang procs
    # 0x86-0x8A): user chose climbing them with WW's poses (hookshot_hang.inc
    # procZmRoofHang).
    (
        r"(        daPyProc_ZM_HOOKSHOT_ROOF_e = 0xDD, // \[zeldamix\] hookshot ceiling hang)(\r?\n)(?!\s+daPyProc_ZM_ROOF_HANG_e)",
        r"\1\2        daPyProc_ZM_ROOF_HANG_e = 0xDE, // [zeldamix] TP monkey bars\2",
        "monkey bars proc id",
    ),
    (
        r"(    /\* 0xDD \*/ \{&daPy_lk_c::procZmHookshotRoof,\s+ModeFlg_MIDAIR \| ModeFlg_HOOKSHOT\}, // \[zeldamix\] hookshot ceiling hang)(\r?\n)(?!\s+/\* 0xDE)",
        r"\1\2    /* 0xDE */ {&daPy_lk_c::procZmRoofHang,           ModeFlg_MIDAIR}, // [zeldamix] TP monkey bars\2",
        "monkey bars proc entry",
    ),
    (
        r"(    BOOL procZmHookshotRoof\(\);)(\r?\n)(?!\s+BOOL procZmRoofHang_init)",
        r"\1\2    BOOL procZmRoofHang_init(const cXyz&); // [zeldamix] TP monkey bars (hookshot_hang.inc)\2    BOOL procZmRoofHang();\2",
        "monkey bars decls",
    ),
    # Up a vine wall into TP's monkey bars (TP changeClimbMoveProc: forward with
    # monkey bars just above -> procClimbToRoof -> roof hang): checked before
    # WW's climb up (hookshot_hang.inc).
    (
        r"(    if \(mStickDistance > 0\.05f\) \{\r?\n        mDirection = getClimbDirectionFromAngle\(\);\r?\n        )if \(mDirection == DIR_FORWARD \|\| mDirection == DIR_BACKWARD\) \{",
        r"\1if (mDirection == DIR_FORWARD && ZmClimbToMonkeyBars(this)) {\n            // [zeldamix] onto TP's monkey bars\n        } else if (mDirection == DIR_FORWARD || mDirection == DIR_BACKWARD) {",
        "climb onto monkey bars",
    ),
    # His bombs are TP's bomb actor (bombs.inc; user: TP logic, WW handling
    # and look): created where WW created its own, counted from the TP item on
    # that button, and known by TP's name in his grab.
    (
        r"\(fopAc_ac_c\*\)fopAcM_fastCreate\(fpcNm_BOMB_e, daBomb_c::prm_make\(daBomb_c::STATE_3, false, false\), &current\.pos\)",
        "ZmTpBombCreate(this, mReadyItemBtn) /* [zeldamix] TP's bomb */",
        "bomb is TP's",
    ),
    (
        r"            dComIfGp_setItemBombNumCount\(-1\);",
        "            ZmBombUse(mReadyItemBtn); // [zeldamix] TP's count for that button",
        "bomb count use",
    ),
    (
        r"\(mActivePlayerBombs >= 3 \|\| dComIfGs_getBombNum\(\) == 0\)",
        "(zm_bombs_active() >= 3 || ZmBombNum(i_itemBtn) == 0 /* [zeldamix] TP's counts */)",
        "bomb count check",
    ),
    (
        r"\(mActivePlayerBombs >= 3 \|\| ZmBombNum\(i_itemBtn\) == 0 /\* \[zeldamix\] \*/\)",
        "(zm_bombs_active() >= 3 || ZmBombNum(i_itemBtn) == 0 /* [zeldamix] TP's counts */)",
        "bomb count check (TP live bombs)",
    ),
    (
        r"\(zm_bombs_active\(\) >= 3 \|\| ZmBombNum\(i_itemBtn\) == 0 /\* \[zeldamix\] TP's counts \*/\)",
        "(ZmBombsFull(i_itemBtn) || ZmBombNum(i_itemBtn) == 0 /* [zeldamix] TP's counts (bomblings: 2) */)",
        "bomb count check (bomblings)",
    ),
    (
        r"fopAcM_GetName\(grab_actor\) == fpcNm_BOMB_e\b",
        "fopAcM_GetName(grab_actor) == ::fpcNm_NBOMB_e /* [zeldamix] TP's bomb */",
        "grab bomb is TP's",
    ),
    # Setting a TP bombling down (user: WW's put-down animation; bombs.inc
    # procZmBombPut).
    (
        r"(        daPyProc_ZM_ROOF_HANG_e = 0xDE, // \[zeldamix\] TP monkey bars)(\r?\n)(?!\s+daPyProc_ZM_BOMB_PUT_e)",
        r"\1\2        daPyProc_ZM_BOMB_PUT_e = 0xDF, // [zeldamix] sets a TP bombling down\2",
        "bombling put proc id",
    ),
    (
        r"(    /\* 0xDE \*/ \{&daPy_lk_c::procZmRoofHang,\s+ModeFlg_MIDAIR\}, // \[zeldamix\] TP monkey bars)(\r?\n)(?!\s+/\* 0xDF)",
        r"\1\2    /* 0xDF */ {&daPy_lk_c::procZmBombPut,            ModeFlg_00000001 | ModeFlg_00000400}, // [zeldamix] sets a TP bombling down\2",
        "bombling put proc entry",
    ),
    (
        r"(    BOOL procZmRoofHang\(\);)(\r?\n)(?!\s+BOOL procZmBombPut_init)",
        r"\1\2    BOOL procZmBombPut_init(int btn); // [zeldamix] sets a TP bombling down (bombs.inc)\2    BOOL procZmBombPut();\2",
        "bombling put decls",
    ),
    # TP's Lantern swing (user: WW's bottle side swing; lantern.inc
    # procZmLanternSwing).
    (
        r"(        daPyProc_ZM_BOMB_PUT_e = 0xDF, // \[zeldamix\] sets a TP bombling down)(\r?\n)(?!\s+daPyProc_ZM_LANTERN_SWING_e)",
        r"\1\2        daPyProc_ZM_LANTERN_SWING_e = 0xE0, // [zeldamix] TP lantern swing\2",
        "lantern swing proc id",
    ),
    (
        r"(    /\* 0xDF \*/ \{&daPy_lk_c::procZmBombPut,[^\r\n]*)(\r?\n)(?!\s+/\* 0xE0)",
        r"\1\2    /* 0xE0 */ {&daPy_lk_c::procZmLanternSwing,       ModeFlg_00000001 | ModeFlg_00000400}, // [zeldamix] TP lantern swing\2",
        "lantern swing proc entry",
    ),
    (
        r"(    BOOL procZmBombPut\(\);)(\r?\n)(?!\s+BOOL procZmLanternSwing_init)",
        r"\1\2    BOOL procZmLanternSwing_init(); // [zeldamix] TP lantern swing (lantern.inc)\2    BOOL procZmLanternSwing();\2",
        "lantern swing decls",
    ),
    # TP's Lantern on X/Y (no WW item): taken out / swung (lantern.inc
    # ZmLanternButton)
    (
        r"(BOOL daPy_lk_c::checkNewItemChange\(u8 i_itemBtn\) \{)(\r?\n)(?!\s+if \(int zl)",
        r"\1\2    if (int zl = ZmLanternButton(this, i_itemBtn); zl >= 0) return zl; // [zeldamix] TP's Lantern\2",
        "lantern button",
    ),
    # A "Put away": TP puts the lantern out first (lantern.inc
    # ZmLanternPutAway)
    (
        r"(if \(dComIfGp_getDoStatus\(\) == dActStts_PUT_AWAY_e\) \{\r?\n\s+)setAnimeUnequip\(\);",
        r"\1ZmLanternPutAway(this); // [zeldamix] TP's Lantern first",
        "lantern put away",
    ),
    # ... offered while the lantern is in his hand (no WW item: WW offers it
    # only with one)
    (
        r"(checkNoUpperAnime\(\) && )mEquipItem != daPyItem_NONE_e( &&\r?\n\s+checkModeFlg\(ModeFlg_00000004\) && mStickDistance <= fVar1\))",
        r"\1(mEquipItem != daPyItem_NONE_e || ZmLanternInHand(this) /* [zeldamix] TP's Lantern */)\2",
        "lantern put away status",
    ),
    # Iron Boots: HD's hboots orders its pieces A (cuff: leg), B (foot), C
    # (toe); GameCube's B was the toe, C the foot - on HD's model WW's placement
    # scattered the pieces (user: clipping, shards)
    (
        r"bootModel->setAnmMtx\(bootsJointIdx, mpCLModel->getAnmMtx\(CL_JNT_([RL])TOE_JNT_e\)\);",
        r"bootModel->setAnmMtx(bootsJointIdx, mpCLModel->getAnmMtx(CL_JNT_\g<1>FOOT_JNT_e)); // [zeldamix] HD piece order",
        "HD boots piece order (B)",
    ),
    (
        r"bootModel->setAnmMtx\(bootsJointIdx\+1, mpCLModel->getAnmMtx\(CL_JNT_([RL])FOOT_JNT_e\)\);",
        r"bootModel->setAnmMtx(bootsJointIdx+1, mpCLModel->getAnmMtx(CL_JNT_\g<1>TOE_JNT_e)); // [zeldamix] HD piece order",
        "HD boots piece order (C)",
    ),
    # TP's Iron Boots under water (iron_boots_underwater.inc): with them on he
    # walks the bottom instead of swimming (WW took them off), and only TP's
    # water items work there
    (
        r"(BOOL daPy_lk_c::changeSwimProc\(\) \{\r?\n    BOOL res;\r?\n    cXyz local_18;\r?\n)(?!\s+if \(ZmBootsNoSwim)",
        r"\1    if (ZmBootsNoSwim(this)) return FALSE; // [zeldamix] TP's Iron Boots: he walks the bottom\n",
        "boots: no swim",
    ),
    (
        r"(    if \(int zb = ZmBottleButton\(this, i_itemBtn\); zb >= 0\) return zb; // \[zeldamix\] TP's bottles)(\r?\n)(?!\s+if \(!ZmBootsWaterItemOk)",
        r"\1\2    if (!ZmBootsWaterItemOk(this, i_itemBtn)) return FALSE; // [zeldamix] TP: only water items under water\2",
        "boots: water items",
    ),
    # TP's Iron Boots on magnets (iron_boots_magnets.inc): held by a magnet, his
    # step goes onto the surface instead of his flat ground check; his model
    # turns with it; the magnet takes hold on the ground
    (
        r"(mAcch\.ClrGroundHit\(\);\r?\n    )(if \(mCurProc != daPyProc_ZM_HOOKSHOT_ROOF_e && mCurProc != daPyProc_ZM_ROOF_HANG_e\) mAcch\.CrrPos)",
        r"\1if (ZmMagneMove(this, sp14)) {} else // [zeldamix] TP's magnets\n    \2",
        "magnet: move",
    ),
    (
        r"(    autoGroundHit\(\);\r?\n)(    checkLavaFace\(&oldPos, dBgS_Attr_NORMAL_e\);)",
        r"\1    ZmMagneCheck(this); // [zeldamix] TP's magnets\n\2",
        "magnet: take hold",
    ),
    (
        r"(    \} else \{\r?\n)(        mDoMtx_stack_c::ZXYrotM\(shape_angle\.x, shape_angle\.y \+ m34EC, shape_angle\.z\);)",
        r"\1        ZmMagneConcat(this); // [zeldamix] TP's magnets: his model on the surface\n\2",
        "magnet: model",
    ),
    (
        r"(        daPyProc_ZM_BOTTLE_GET_e = 0xE4, // \[zeldamix\] TP bottle get)(\r?\n)(?!\s+daPyProc_ZM_MAGNE_FLY_e)",
        r"\1\2        daPyProc_ZM_MAGNE_FLY_e = 0xE5, // [zeldamix] pulled up to a TP electromagnet\2",
        "magnet fly proc id",
    ),
    (
        r"(    /\* 0xE4 \*/ \{&daPy_lk_c::procZmBottleGet,[^\r\n]*)(\r?\n)(?!\s+/\* 0xE5)",
        r"\1\2    /* 0xE5 */ {&daPy_lk_c::procZmMagneFly,           ModeFlg_MIDAIR}, // [zeldamix] pulled up to a TP electromagnet\2",
        "magnet fly proc entry",
    ),
    (
        r"(    BOOL procZmBottleGet\(\);)(\r?\n)(?!\s+BOOL procZmMagneFly_init)",
        r"\1\2    BOOL procZmMagneFly_init(); // [zeldamix] TP electromagnets (iron_boots_magnets.inc)\2    BOOL procZmMagneFly();\2",
        "magnet fly decls",
    ),
    # on a magnet (or pulled to one) his flat ground check doesn't run: its 'no
    # ground' read as a pit (checkFallCode: void out, user 'crash'), its ground
    # codes the lava below
    (
        r"(    int roomNo;\r?\n    )(if \(mAcch\.GetGroundH\(\) != -G_CM3D_F_INF\) \{)",
        r"\1if (ZmMagneHold(this)) { roomNo = fopAcM_GetRoomNo(this); } else // [zeldamix] TP's magnets: the magnet is his ground\n    \2",
        "magnet: no flat ground codes",
    ),
    # on a magnetic wall or ceiling his head looks straight ahead (WW's look
    # aims by world directions: upside down it spun, user)
    (
        r"(\r?\n    setNeckAngle\(\);)(\r?\n)(?!\s+ZmMagneNeck)",
        r"\1\2    ZmMagneNeck(this); // [zeldamix] TP's magnets\2",
        "magnet: neck",
    ),
    # X on a magnetic wall or ceiling (!cBgW_CheckBGround): TP takes Iron Boots
    # off immediately and falls
    (
        r"(if \(itemNo == dItemNo_IRON_BOOTS_e \|\| itemNo == dItemNo_WATER_BOOTS_e\) \{\r?\n)(?!                if \(ZmMagneBootsButton)(                procBootsEquip_init\(itemNo\);)",
        r"\1                if (ZmMagneBootsButton(this, itemNo)) return TRUE; // [zeldamix] TP: wall/ceiling X drops immediately\n\2",
        "magnet: wall/ceiling X boots off",
    ),
    # TP's bottles (user: TP contents and rules, WW animations and look;
    # bottles.inc)
    (
        r"(        daPyProc_ZM_LANTERN_SWING_e = 0xE0, // \[zeldamix\] TP lantern swing)(\r?\n)(?!\s+daPyProc_ZM_BOTTLE_DRINK_e)",
        r"\1\2        daPyProc_ZM_BOTTLE_DRINK_e = 0xE1, // [zeldamix] TP bottle drink\2        daPyProc_ZM_BOTTLE_OPEN_e = 0xE2, // [zeldamix] TP bottle open\2",
        "bottle proc ids",
    ),
    (
        r"(    /\* 0xE0 \*/ \{&daPy_lk_c::procZmLanternSwing,[^\r\n]*)(\r?\n)(?!\s+/\* 0xE1)",
        r"\1\2    /* 0xE1 */ {&daPy_lk_c::procZmBottleDrink,        ModeFlg_00000001 | ModeFlg_00000400}, // [zeldamix] TP bottle drink\2"
        r"    /* 0xE2 */ {&daPy_lk_c::procZmBottleOpen,         ModeFlg_00000001 | ModeFlg_00000400}, // [zeldamix] TP bottle open\2",
        "bottle proc entries",
    ),
    (
        r"(    BOOL procZmLanternSwing\(\);)(\r?\n)(?!\s+BOOL procZmBottleDrink_init)",
        r"\1\2    BOOL procZmBottleDrink_init(int btn); // [zeldamix] TP bottles (bottles.inc)\2    BOOL procZmBottleDrink();\2"
        r"    BOOL procZmBottleOpen_init(int btn);\2    BOOL procZmBottleOpen();\2",
        "bottle decls",
    ),
    (
        r"(        daPyProc_ZM_BOTTLE_OPEN_e = 0xE2, // \[zeldamix\] TP bottle open)(\r?\n)(?!\s+daPyProc_ZM_BOTTLE_SWING_e)",
        r"\1\2        daPyProc_ZM_BOTTLE_SWING_e = 0xE3, // [zeldamix] TP empty bottle swing\2        daPyProc_ZM_BOTTLE_GET_e = 0xE4, // [zeldamix] TP bottle get\2",
        "bottle swing proc ids",
    ),
    (
        r"(    /\* 0xE2 \*/ \{&daPy_lk_c::procZmBottleOpen,[^\r\n]*)(\r?\n)(?!\s+/\* 0xE3)",
        r"\1\2    /* 0xE3 */ {&daPy_lk_c::procZmBottleSwing,        ModeFlg_00000001 | ModeFlg_00000400}, // [zeldamix] TP empty bottle swing\2"
        r"    /* 0xE4 */ {&daPy_lk_c::procZmBottleGet,          ModeFlg_00000001 | ModeFlg_00000400}, // [zeldamix] TP bottle get\2",
        "bottle swing proc entries",
    ),
    (
        r"(    BOOL procZmBottleOpen\(\);)(\r?\n)(?!\s+BOOL procZmBottleSwing_init)",
        r"\1\2    BOOL procZmBottleSwing_init(int btn);\2    BOOL procZmBottleSwing();\2    BOOL procZmBottleGet_init();\2    BOOL procZmBottleGet();\2",
        "bottle swing decls",
    ),
    (
        r"(    if \(int zl = ZmLanternButton\(this, i_itemBtn\); zl >= 0\) return zl; // \[zeldamix\] TP's Lantern)(\r?\n)(?!\s+if \(int zb)",
        r"\1\2    if (int zb = ZmBottleButton(this, i_itemBtn); zb >= 0) return zb; // [zeldamix] TP's bottles\2",
        "bottle button",
    ),
    # TP's boomerang flies on through where its current target was when the gale
    # caught it (hosted_item_actors.inc ZmBoomerangHoldAim; TP d_a_boomerang.cpp
    # moveLineCallback: 10 frames to its eyePos).
    (
        r"(    \} else \{\r?\n)(        for \(int i = mCurLockIdx; i < mLockCnt; i\+\+\) \{\r?\n            if \(mLockActors\[i\] != NULL\) \{\r?\n                mTargetPos = mLockActors\[i\]->eyePos;)",
        r"\1        if (ZmBoomerangHoldAim(this, &mTargetPos)) return; // [zeldamix] through a wind-caught target, as TP\n\2",
        "boomerang hold aim",
    ),
    # While TP's gale carries something, TP's boomerang lingers 10 frames at
    # each target it reaches (at speed 40) and only heads home after the last
    # one's (d_a_boomerang.cpp procMove field_0x957): a carried bomb meets the
    # enemy then. WW's reach and return checks wait for that hold
    # (hosted_item_actors.inc).
    (
        r"if \(dist < speedF \|\| \(mCps\.ChkAtHit\(\) && mCps\.GetAtHitAc\(\) == mLockActors\[mCurLockIdx\]\)\) \{",
        "if (!ZmBoomerangHolding(this) && (dist < speedF || (mCps.ChkAtHit() && mCps.GetAtHitAc() == mLockActors[mCurLockIdx]))) { // [zeldamix] TP's hold",
        "boomerang reach waits for hold",
    ),
    (
        r"(                mCurLockIdx\+\+;\r?\n                mFreeFlyOut = false;)(\r?\n)(?!\s+ZmBoomerangReached)",
        r"\1\2                ZmBoomerangReached(this, mTargetPos); // [zeldamix] TP's hold there while the gale carries something\2",
        "boomerang reached hold",
    ),
    (
        r"\(!mFreeFlyOut && mLockCnt <= mCurLockIdx\) \|\|",
        "(!mFreeFlyOut && mLockCnt <= mCurLockIdx && !ZmBoomerangHolding(this)) ||",
        "boomerang return waits for hold",
    ),
    # TP's R lock while aiming the boomerang (user: both WW's auto-lock and TP's
    # R): R locks the spot the aim dot is on when it is on the ground or a wall
    # (TP d_a_boomerang.cpp: m_lockActorsPositions); spot locks are flown to and
    # marked like WW's actor locks (hosted_item_actors.inc).
    (
        r"(                )checkSightLine\(boomerang->getFlyMax\(\), &sight\);(\r?\n)(                mSightPacket\.setPos\(&sight\);)(\r?\n)",
        r"\1const BOOL sightBg = checkSightLine(boomerang->getFlyMax(), &sight); // [zeldamix]\2\3\4\1ZmBoomerangRLock(boomerang, sight, sightBg); // [zeldamix] TP's R lock\4",
        "boomerang R lock",
    ),
    (
        r"mSightPacket\.setSight\(NULL, i\);",
        "mSightPacket.setSight(ZmBoomerangSpot(this, i), i); // [zeldamix] TP's spot locks",
        "boomerang spot lock marks",
    ),
    # A spot lock lies on the BG: TP's boomerang meeting the BG within 50 of the
    # spot it is heading for goes on to its next lock instead of bouncing back
    # (TP checkBgHit: field_0x718, abs2 < 2500).
    (
        r"(    mLinChk\.Set\(pi_start, pi_end, this\);\r?\n    if \(dComIfG_Bgsp\(\)->LineCross\(&mLinChk\)\) \{\r?\n)(?!\s+if \(ZmBoomerangSpotBg)",
        r"\1        if (ZmBoomerangSpotBg(this, mLinChk.GetCross())) return; // [zeldamix] TP: on past a spot lock\n",
        "boomerang spot lock BG",
    ),
    # R-locked spots' marks drawn red (user), WW's yellow for its own locks.
    (
        r"(        if \(mSightOnFlg & \(1 << i\)\) \{\r?\n)(            color0\.a = mScaleArr\[i\];)",
        r"\1            color0.g = color1.g = ZmBoomerangMarkRed(i) ? 0x28 : 0xFF; // [zeldamix] R spot locks red\n            color0.b = color1.b = ZmBoomerangMarkRed(i) ? 0x28 : 0x32;\n\2",
        "boomerang spot marks red",
    ),
    # TP's Double Clawshot: shots alternate hands (hookshot_hang.inc). The chain
    # leaves the firing hand.
    (
        r"cMtx_multVec\(mpCLModel->getAnmMtx\(CL_JNT_CL_LHANDA_e\), &hookshot_root, &mHookshotRootPos\);",
        "cMtx_multVec(mpCLModel->getAnmMtx(ZmHookHandJnt()), &hookshot_root, &mHookshotRootPos); // [zeldamix] Double Clawshot: the firing hand",
        "hookshot root hand",
    ),
    (
        r"MtxP leftHandtx = link->getModelJointMtx\(0x08\); // cl_LhandA joint",
        "MtxP leftHandtx = link->getModelJointMtx(ZmHookHandJnt()); // cl_LhandA joint [zeldamix] or the Double Clawshot's right hand",
        "hookshot hand joint",
    ),
    (
        r"(    if \(checkPlayerGuard\(\)\) \{\r?\n        rHand_JntNo = HANDS_JNT_CL_RHANDC_e;\r?\n    \}\r?\n)(?!\s+ZmDoubleHands)",
        r"\1    ZmDoubleHands(this, &lHand_JntNo, &rHand_JntNo); // [zeldamix] Double Clawshot: both hands grip\n",
        "double clawshot hands",
    ),
    # WW's execute restores his position from its own copy saved at the end of
    # the last execute (l_debug_keep_pos; only WW's setPlayerPosAndAngle updates
    # it), undoing every outside write: the mod's TP->WW follow after a handoff,
    # hang holds, lab teleports (he snapped back toward where he stood, stopped
    # by the first wall on the way). The mod is the outside writer: no restore.
    (
        r"\n    current\.pos = l_debug_keep_pos;\r?\n    shape_angle = l_debug_shape_angle;\r?\n    current\.angle = l_debug_current_angle;\r?\n",
        "\n    // [zeldamix] no restore from l_debug_keep_pos: the mod moves him from outside execute\n",
        "no debug keep pos restore",
    ),
    # No collision correction while he hangs from a ceiling (the hang places
    # him, as TP's Clawshot roof hang does): pressed to a thin ceiling, the
    # ground check took the floor on top of it and put him there (user:
    # teleported through the ceiling).
    (
        r"(    mAcch\.ClrGroundHit\(\);\r?\n)    mAcch\.CrrPos\(\*dComIfG_Bgsp\(\)\);(\r?\n    setWaterY\(\);\r?\n    autoGroundHit\(\);)",
        r"\1    if (mCurProc != daPyProc_ZM_HOOKSHOT_ROOF_e) mAcch.CrrPos(*dComIfG_Bgsp()); // [zeldamix] not while hanging from a ceiling\2",
        "no acch in roof hang",
    ),
    (
        r"if \(mCurProc != daPyProc_ZM_HOOKSHOT_ROOF_e\) mAcch\.CrrPos",
        "if (mCurProc != daPyProc_ZM_HOOKSHOT_ROOF_e && mCurProc != daPyProc_ZM_ROOF_HANG_e) mAcch.CrrPos",
        "no acch on monkey bars",
    ),
    # His hookshot's reach: TP's Clawshot's (daAlinkHIO_hookshot mMaxLength
    # 2000; WW's hookshot 1500). TP's Clawshot spots are spaced for it
    # (Lakebed's ceiling handle ~1870 above the floor: out of reach).
    (
        r"\* 1500\.0f \* cM_scos\(link->getBodyAngleX\(\)\)",
        "* ZM_HOOKSHOT_RANGE * cM_scos(link->getBodyAngleX())",
        "hookshot range",
    ),
    (
        r"- cM_ssin\(link->getBodyAngleX\(\)\) \* 1500\.0f",
        "- cM_ssin(link->getBodyAngleX()) * ZM_HOOKSHOT_RANGE",
        "hookshot range",
    ),
    # (Argorok's arena: TP's faster shot, ZmHookshotShotUnits)
    (
        r"cXyz sp8C = current\.pos \+ \(mMoveVec \* 15\.0f\);",
        "cXyz sp8C = current.pos + (mMoveVec * ZmHookshotShotUnits()); // [zeldamix] Argorok's arena: TP's speed",
        "hookshot shot speed",
    ),
    (
        r"if \(mChainCnt <= 9\) \{(\r?\n\s+if \(carry_actor\))",
        r"if (mChainCnt <= ZmHookshotReturnUnits(carry_actor != NULL)) { // [zeldamix] (Argorok's arena)\1",
        "hookshot return near",
    ),
    (
        r"if \(\(int\)\(f1 / 7\.0f\) <= 9\) \{",
        "if ((int)(f1 / 7.0f) <= ZmHookshotReturnUnits(carry_actor != NULL)) {",
        "hookshot return near 2",
    ),
    (
        r"mChainCnt -= 9;(\r?\n\s+)current\.pos -= sp4C \* \(63\.0f / f1\);",
        r"mChainCnt -= ZmHookshotReturnUnits(carry_actor != NULL);\1current.pos -= sp4C * (7.0f * ZmHookshotReturnUnits(carry_actor != NULL) / f1); // [zeldamix] (Argorok's arena)",
        "hookshot return speed",
    ),
    (
        r"getHookshotRootPos\(\)\) >= 1500\.0f",
        "getHookshotRootPos()) >= ZM_HOOKSHOT_RANGE",
        "hookshot range",
    ),
    (
        r"sp38 = mHookshotRootPos \+ sp50 \* 1500\.0f;",
        "sp38 = mHookshotRootPos + sp50 * ZM_HOOKSHOT_RANGE;",
        "hookshot sight range",
    ),
    # His water check as TP Link's (d_a_alink.cpp: offset 10000, mode 2 = up to
    # the underwater roof): WW's 500 above the ground missed TP's deep water
    # (Lakebed: bottom 660, surface far above), so he walked on the bottom and
    # never swam (user 2026-10-14).
    (
        r"mAcch\.SetWaterCheckOffset\(500\.0f\);",
        "mAcch.SetWaterCheckOffset(10000.0f); mAcch.SetWtrChkMode(2); // [zeldamix] TP Link's water check",
        "TP water check",
    ),
    # His arrows hit as TP's arrows: TP's arrow attack type (WW's normal arrow
    # is 1 << 14, TP's 1 << 13)
    (
        r"(?<![:\w])AT_TYPE_NORMAL_ARROW\b",
        "::AT_TYPE_ARROW /* [zeldamix] TP's arrow type */",
        "TP arrow attack type",
    ),
    # TP's collision passes the collider's owner to hit callbacks: TP's arrow
    # process his arrow runs in
    (
        r"static_cast<daArrow_c\*>\(i_this\)->_atHit\(",
        "static_cast<daArrow_c*>(ZmActorOfOwner(i_this))->_atHit( /* [zeldamix] owner is TP's arrow */",
        "arrow hit owner",
    ),
    # Item aiming: the GameCube camera's stick turn (ww_engine_calls.inc
    # ZmCalcSubjectAngle); TP's camera follows Link.
    (
        r"bVar1 = dCam_getBody\(\)->CalcSubjectAngle\(&local_16, &local_18\);",
        "bVar1 = ZmCalcSubjectAngle(this, &local_16, &local_18); // [zeldamix] WW camera's aim turn",
        "item aiming",
    ),
    # Boomerang attack type: WW's AT_TYPE_BOOMERANG is 1 << 6, TP's 1 << 16 (TP
    # reads 1 << 6 as an unused type, so its actors' hurtboxes and boomerang
    # reactions ignored it; lock-on rides the same collider).
    (
        r"/\* SrcObjAt  Type    \*/ AT_TYPE_BOOMERANG,",
        "/* SrcObjAt  Type    */ ::AT_TYPE_BOOMERANG, // [zeldamix] TP's boomerang type",
        "boomerang attack type",
    ),
    # Boomerang lock-on: WW locks targets while its camera is in boomerang-aim
    # mode (11); TP's camera has no such mode, so WW's own rule for entering it
    # stands in (tww d_camera.cpp: BOOMERANG_AIM status and no L lock-on). The
    # status stays on through the throw animation, so locks reach the throw.
    (
        r"if \((?:dCam_getBody\(\)->Mode\(\) != 0xB\) \{|[^\r\n]*// \[zeldamix\] WW camera mode 11 \(boomerang aim\))[^\r\n]*",
        "if (!(dComIfGp_checkPlayerStatus0(0, daPyStts0_BOOMERANG_AIM_e) && !dComIfGp_getAttention()->Lockon())) { // [zeldamix] WW camera mode 11 (boomerang aim)",
        "boomerang lock-on",
    ),
    # Boomerang lock-on callback: TP's collision passes the collider's owner,
    # which is TP's Gale Boomerang process his boomerang runs in
    # (hosted_item_actors.inc), not WW's boomerang itself.
    (
        r"\(\(daBoomerang_c\*\)i_actor\)->rockLineCallback\(i_hit\);",
        "((daBoomerang_c*)ZmActorOfOwner(i_actor))->rockLineCallback(i_hit); // [zeldamix] owner is TP's boomerang",
        "boomerang lock-on owner",
    ),
    # Boomerang trail and lock-on sight: their material/geometry display lists
    # are extracted from the game binary by tww (not in the source); rebuilt as
    # GX calls (ww_link/player_unit/engine/item_actor_gx.inc).
    (
        r"GXCallDisplayList\(l_matDL, 0x80\);",
        "ZmBoomerangBlurMaterial(); // [zeldamix] display list as GX calls",
        "boomerang trail material",
    ),
    (
        r"GXCallDisplayList\(l_sightMatDL, 0x60\);",
        "ZmBoomerangSightMaterial(); // [zeldamix] display list as GX calls",
        "boomerang sight material",
    ),
    # His aiming dot's locked sight (hookshot on a surface it sticks to) is
    # sized from its texture too: HD's is 4x the GameCube one (it drew 4x too
    # big, user)
    (
        r"mDoMtx_stack_c::scaleM\(temp_f3 \* mpImg->width, temp_f3 \* mpImg->height, temp_f3\);",
        "mDoMtx_stack_c::scaleM(temp_f3 * (mpImg->width / 4), temp_f3 * (mpImg->height / 4), temp_f3); // [zeldamix] GameCube texture size (HD's is 4x)",
        "locked sight size",
    ),
    # Lock marks are sized from their texture (scale x width); HD's rock_mark is
    # 128x128, 4x the GameCube's (as the trail: HD 64x16, GC 16x4), so the
    # GameCube size keeps WWHD's on-screen size.
    (
        r"f32 scale([XY]) = scale \* mImage->(width|height);[^\r\n]*",
        r"f32 scale\1 = scale * (mImage->\2 / 4); // [zeldamix] GameCube texture size (HD's is 4x)",
        "boomerang lock mark size",
    ),
    (
        r"GXCallDisplayList\(l_sightDL, 0x20\);",
        "ZmBoomerangSightQuad(); // [zeldamix] display list as GX calls",
        "boomerang sight quad",
    ),
    (
        r"GXInitTexObj\(&texObj, imageData, 16, 4, GX_TF_I4, GX_CLAMP, GX_CLAMP, FALSE\);",
        "ZmBoomerangBlurTexobj(&texObj, imageData); // [zeldamix] HD blur texture",
        "HD blur texture",
    ),
    # Attack classes: a TP attack's spl is TP's numbering
    # (sheets/attack_classes.json).
    (
        r"(?<!ZmTpAtSpl\()(\b\w+(?:->|\.))GetAtSpl\(\)",
        r"::ww::ZmTpAtSpl(\1GetAtSpl()) /* [zeldamix] TP attack class */",
        "TP attack classes",
    ),
    # Guard clang: the attacker's hit-sound type is TP's numbering
    # (sheets/hit_sounds.json).
    (
        r"u8 hitSe = mCyl\.GetTgHitObjSe\(\);",
        "u8 hitSe = ::zm::WwHitSeFromTp(mCyl.GetTgHitObjSe()); // [zeldamix] TP hit sound type",
        "TP hit sound types",
    ),
    (
        r"mAtCyl\.SetAtAtp\(([248])\);",
        r"mAtCyl.SetAtAtp(::ww::ZmTpSwordAtp(\1, 1)); mAtCyl.SetAtMtrl(::zm::WwTpSwordMtrl()); // [zeldamix] TP Link's power",
        "TP sword damage",
    ),
    # Grab / carry (d_a_player_grab.inc): WW's barrels (daObjBarrel, slanting
    # while carried) don't exist in TP; what he holds is a plain TP actor
    # (Helmasaur helmets, hookshot catch).
    (
        r"daObjBarrel::Act_c\* barrel = \(daObjBarrel::Act_c\*\)grab_actor;[^\r\n]*",
        "fopAc_ac_c* barrel = grab_actor; // [zeldamix] no WW barrels (daObjBarrel) in TP",
        "no WW barrels",
    ),
    (
        r"s16 curr_slant_angle = barrel->get_slant_angle\(\);[^\r\n]*",
        "s16 curr_slant_angle = 0; (void)barrel; // [zeldamix] no WW barrel slant",
        "no WW barrels",
    ),
    (
        r"(?<!// )barrel->set_slant_angle\(curr_slant_angle\);",
        "// barrel->set_slant_angle(curr_slant_angle); [zeldamix] no WW barrel slant",
        "no WW barrels",
    ),
    (
        r"daObjBarrel::Act_c\* barrel = static_cast<daObjBarrel::Act_c\*>\(mActorKeepGrab\.getActor\(\)\);[^\r\n]*",
        "fopAc_ac_c* barrel = mActorKeepGrab.getActor(); // [zeldamix] no WW barrels (daObjBarrel) in TP",
        "no WW barrels",
    ),
    (
        r"(?<!// )barrel->m61C = 0;",
        "// barrel->m61C = 0; [zeldamix] no WW barrels",
        "no WW barrels",
    ),
    # TP's camera locks on by actor (dCamera_c::ForceLockOn(fopAc_ac_c*)), WW's
    # by process id
    (
        r"mCamera\.ForceLockOn\(mActorKeepGrab\.getID\(\)\);",
        "mCamera.ForceLockOn(mActorKeepGrab.getActor()); // [zeldamix] TP's camera takes the actor",
        "throw lock-on",
    ),
    # ...but TP's forced lock is its lock-on view (black bars, as L-targeting)
    # for half a second after every throw (user 2026-12-01). TP Link's own
    # throw never asks for it: TP's camera frames a throw by his throw flag,
    # which the mirror sets (grab_and_lift.inc ZmTpGrabThrow)
    (
        r"^(\s*)dComIfGp_getCamera\(mCameraInfoIdx\)->mCamera\.ForceLockOn\(mActorKeepGrab\.getActor\(\)\); // \[zeldamix\] TP's camera takes the actor$",
        r"\1// [zeldamix] no forced camera lock on the thrown actor (TP's lock-on view; TP Link's throw has none)",
        "no throw lock-on",
    ),
    # Lift (A at an actor offering carrying): TP Link's rule for "Lift"
    # (grab_and_lift.inc ZmWwLiftable: what TP Link lifts; no prompt for TP's
    # goat catch, pick-ups, insects, call grass, cats)
    (
        r"if \(!fopAcM_CheckStatus\(mpAttnActorA, fopAcStts_CARRY_e\)(?: && ZmWwLiftable\((?:this, )?mpAttnActorA\))?\) \{[^\r\n]*",
        "if (!fopAcM_CheckStatus(mpAttnActorA, fopAcStts_CARRY_e) && ZmWwLiftable(this, mpAttnActorA)) { // [zeldamix] TP Link's lift rule",
        "lift: TP Link's lift rule",
    ),
    # His grab reads TP's carry classes, not WW's status bits (grab_and_lift.inc
    # ZmGrabStts: heavy = TP HEAVY, strain + rebound = TP's recoil set); TP
    # Link needs no Power Bracelets
    (
        r"fopAcM_CheckStatus\((grab_actor|mpAttnActorA|mActorKeepGrab\.getActor\(\)), (fopAcStts_UNK10000_e \| fopAcStts_UNK8000000_e|fopAcStts_UNK10000_e|fopAcStts_UNK8000000_e)\)",
        r"ZmGrabStts(\1, \2)",
        "grab: TP carry classes",
    ),
    (
        r"if \(\(checkPowerGloveEquip\(\) \|\|(?! ZmGrabNoGlove)",
        "if ((checkPowerGloveEquip() || ZmGrabNoGlove(mpAttnActorA) ||",
        "grab: no gloves for TP's heavy loads",
    ),
    # ... TP's heavy loads in WW's heavy carry pose (GRABWAITB), without WW's
    # heavy state (checkHeavyStateOn)
    (
        r"(?<!BOOL )(?<!daPy_lk_c::)(?<!getHeavyStateAndBoots\(\) \|\| )checkGrabSpecialHeavyState\(\)",
        "ZmGrabSpecialHeavy(this)",
        "grab: TP heavy carry pose",
    ),
    # TP's carry controls (user 2026-10-29): A = Place standing still, Throw
    # moving or Z-targeting, R nothing
    (
        r"(BOOL daPy_lk_c::checkNextActionGrab\(\) \{\r?\n    fopAc_ac_c\* grab_actor = mActorKeepGrab\.getActor\(\);\r?\n"
        r"    if \(grab_actor == NULL\) \{\r?\n        return false;\r?\n    \}(\r?\n))(?!    return ZmCarryNextAction)",
        r"\1    return ZmCarryNextAction(this); // [zeldamix] TP's carry controls (grab_and_lift.inc)\2",
        "grab: TP carry controls",
    ),
    # TP's throw: TP's speeds, the load set off ahead and pitched at the Z
    # target (grab_and_lift.inc ZmTpGrabThrow)
    (
        r"(        grab_actor->speed\.y = m_HIO->mGrab\.m\.field_0x88;(\r?\n))(?!        ZmTpGrabThrow)",
        r"\1        ZmTpGrabThrow(this, grab_actor); // [zeldamix] TP's throw (grab_and_lift.inc)\2",
        "grab: TP throw",
    ),
    # TP's slow walk with big pots, barrels and heavy loads (grab_and_lift.inc
    # ZmCarrySpeed)
    (
        r"(        dVar10 = mStickDistance \* \(mMaxNormalSpeed \* mStickDistance\);(\r?\n)    \}\r?\n)(?!    dVar10 = ZmCarrySpeed)",
        r"\1    dVar10 = ZmCarrySpeed(this, dVar10); // [zeldamix] TP's slow carry\2",
        "grab: TP slow carry",
    ),
    # A bomb taken out goes down as far ahead as TP Link's (d_a_alink.cpp:14296:
    # 38 past his hands - TP 82, WW's 17 put it at 65, inside the 80 where "Pick
    # up" is offered again at once, d_att_dist.cpp:13)
    (
        r"(\s+)m35C8 = 17\.0f;",
        r"\1m35C8 = 38.0f; // [zeldamix] TP's bomb put reach (d_a_alink.cpp:14296)",
        "grab: TP bomb put reach",
    ),
    # TP's Iron Boots on a magnetic strip (iron_boots_magnets.inc): stopped at
    # its edge on a wall / ceiling, his speed toward it is capped as TP's
    # setNormalSpeedF (FLG1_UNK_20000000)
    (
        r"(    dVar10 = ZmCarrySpeed\(this, dVar10\); // \[zeldamix\] TP's slow carry)(\r?\n)(?!    dVar10 = ZmMagneEdgeSpeed)",
        r"\1\2    dVar10 = ZmMagneEdgeSpeed(this, dVar10); // [zeldamix] TP's magnet strip edge\2",
        "magnet: edge speed",
    ),
    # ... and his stick on a magnet goes through TP's turn into the surface
    # frame (a ceiling mirrors it; TP setStickData)
    (
        r"(            m34E8 = m34DC \+ dCam_getControledAngleY\(dComIfGp_getCamera\(mCameraInfoIdx\)\);)(\r?\n)(?=            u8 bVar2)",
        r"\1\2            m34E8 = ZmMagneStickAngle(this, m34E8); // [zeldamix] TP's magnets: stick in the surface frame\2",
        "magnet: stick",
    ),
    # A bomb's blast on him: TP's amount (2, 1 in the Palace of Twilight;
    # bombs.inc ZmTpBombDamage), not WW's 1
    (
        r"(mCyl\.GetTgHitGObj\(\)->GetAtType\(\) == AT_TYPE_BOMB\) \{\r?\n            damage = )1;",
        r"\1int(ZmTpBombDamage()); // [zeldamix] TP's bomb damage",
        "bomb: TP damage",
    ),
    # Iron Boots under water: TP's posMove doesn't multiply gravity / max fall
    # for heavy there (d_a_alink.cpp:13156 !FLG0_WATER_IN_MOVE;
    # iron_boots_underwater.inc ZmBootsWater) - procs with their own gravity
    # (large damage) got x2.25
    (
        r"(    f32 f1 = speed\.y;\r?\n    if \(checkHeavyStateOn\(\))\) \{",
        r"\1 && !ZmBootsWater(this)) { // [zeldamix] TP: not under water",
        "boots: no heavy gravity under water",
    ),
    # TP's call grass (Obj_Yobikusa, call_grass.inc): "Pick" by it, A picks a
    # reed (TP's whistle procs run)
    (
        r"(            if \(spActionTrigger\(\) && dComIfGp_getRStatus\(\) == dActStts_GRAB_e\) \{\r?\n"
        r"                return procPushPullWait_init\(1\);\r?\n            \})(\r?\n)(?!\s+if \(ZmWhistleCheck)",
        r"\1\2            if (ZmWhistleCheck(this)) return true; // [zeldamix] TP's call grass: A picks a reed (call_grass.inc)\2",
        "call grass pick",
    ),
    # TP's X / Y item show (TP orderTalk; item_handoff.inc): a TP trade item on
    # X / Y pressed by one who takes it starts TP's DEFAULT_TALK_XY (WW's own X
    # / Y talk lists stay empty: none in TP)
    (
        r"(        fopAcM_orderTalkEvent\(this, mpAttnActorA\);\r?\n        return true;\r?\n    \})(\r?\n)(?!\s+if \(ZmTradeTalk)",
        r"\1\2    if (ZmTradeTalk(this)) return true; // [zeldamix] TP's X / Y trade item shown (item_handoff.inc)\2",
        "trade item show",
    ),
    # TP's Z: Midna call (TP orderTalk -> orderZTalk after the trade items;
    # midna_call.inc)
    (
        r"(    if \(ZmTradeTalk\(this\)\) return true;[^\r\n]*)(\r?\n)(?!\s+if \(ZmMidnaZtalk)",
        r"\1\2    if (ZmMidnaZtalk(this)) return true; // [zeldamix] TP's Z: Midna call (midna_call.inc)\2",
        "midna z talk",
    ),
    # TP's Slingshot as his bow (user 2026-10-16: TP's model toon-lit, WW's bow
    # moves, TP's seed and rules; slingshot.inc). The model and its band
    # animations replace the bow's ...
    (
        r"(void daPy_lk_c::setBowModel\(\) \{)(\r?\n)(?!    if \(ZmSlingSetModel)",
        r"\1\2    if (ZmSlingSetModel(this)) return; // [zeldamix] TP's slingshot model\2",
        "slingshot model",
    ),
    (
        r"mSwordAnim\.changeBckOnly\(getItemAnimeResource\((dRes_INDEX_LKANM_BCK_(?:ARROWSHOOTA|ARROWRELORDA|BOWWAITA)_e)\)\)",
        r"mSwordAnim.changeBckOnly(ZmBowItemAnime(this, \1))",
        "slingshot band animations",
    ),
    (
        r"mSwordAnim\.entry\(mpEquipItemModel->getModelData\(\), m35EC\)",
        "mSwordAnim.entry(mpEquipItemModel->getModelData(), ZmItemAnimFrame(this, m35EC))",
        "slingshot band animation frame",
    ),
    # An item animation with fewer joints than the model (HD's cutfms animates
    # the thrust effect's one bone, not the sword) read the sword's other joints
    # past its tracks: NaN blade after a thrust (user). The model keeps its bind
    # pose instead (slingshot.inc ZmItemAnimEntry).
    (
        r"mSwordAnim\.entry\((mpEquipItemModel|mpSwordModel1)->getModelData\(\), ",
        r"ZmItemAnimEntry(mSwordAnim, \1->getModelData(), ",
        "item animation joint count",
    ),
    (
        r"(\} else if \(checkBowItem\(mEquipItem\)\) \{\r?\n\s+)mpEquipItemModel->setBaseTRMtx\(rHandA_jnt_mtx\);",
        r"\1ZmBowModelMtx(this, rHandA_jnt_mtx); // [zeldamix] TP's slingshot sits on the hand its own way",
        "slingshot in his hand",
    ),
    # ... no WW arrow: a seed while TP has seeds, TP's seed on release, TP's
    # sounds
    (
        r"(void daPy_lk_c::makeArrow\(\) \{)(\r?\n)(?!    if \(ZmSlingMake)",
        r"\1\2    if (ZmSlingMake(this)) { m355C = 0; return; } // [zeldamix] TP's slingshot: a seed, no WW arrow\2",
        "slingshot seed",
    ),
    (
        r"(\} else if \(bowButton\(\) == NULL\) \{(\r?\n)(\s+))if \(arrow != NULL\) \{",
        r"\1if (ZmSlingShoot(this)) { // [zeldamix] TP's slingshot: TP's seed\2\3} else if (arrow != NULL) {",
        "slingshot shot",
    ),
    (
        r"if \(mActorKeepEquip\.getActor\(\) == NULL\) \{(\r?\n\s+seStartSystem\(JA_SE_ITEM_TARGET_OUT\))",
        r"if (mActorKeepEquip.getActor() == NULL && !ZmSlingLoaded(this)) {\1",
        "slingshot: loaded is not empty",
    ),
    (
        r"(?<!// )seStartOnlyReverb\(JA_SE_LK_DRAW_BOW\);",
        "ZmBowDrawSe(this); // [zeldamix] TP's slingshot sound for it",
        "slingshot draw sound",
    ),
    # TP's fishing cast and wait (fishing_rod.inc procZmFishCast; TP
    # procFishingCast)
    (
        r"(        daPyProc_ZM_MAGNE_FLY_e = 0xE5, // \[zeldamix\] pulled up to a TP electromagnet)(\r?\n)(?!\s+daPyProc_ZM_FISH_CAST_e)",
        r"\1\2        daPyProc_ZM_FISH_CAST_e = 0xE6, // [zeldamix] TP fishing cast and wait\2",
        "fish cast proc id",
    ),
    (
        r"(    /\* 0xE5 \*/ \{&daPy_lk_c::procZmMagneFly,[^\r\n]*)(\r?\n)(?!\s+/\* 0xE6)",
        r"\1\2    /* 0xE6 */ {&daPy_lk_c::procZmFishCast,           ModeFlg_00000001 | ModeFlg_00000400}, // [zeldamix] TP fishing cast and wait\2",
        "fish cast proc entry",
    ),
    (
        r"(    BOOL procZmMagneFly\(\);)(\r?\n)(?!\s+BOOL procZmFishCast_init)",
        r"\1\2    BOOL procZmFishCast_init(); // [zeldamix] TP fishing cast (fishing_rod.inc)\2    BOOL procZmFishCast();\2",
        "fish cast decls",
    ),
    # dev: holds one full-body animation (pose comparisons, ZM_DEV_ANIMFULL;
    # body.inc)
    (
        r"(        daPyProc_ZM_FISH_CAST_e = 0xE6, // \[zeldamix\] TP fishing cast and wait)(\r?\n)(?!\s+daPyProc_ZM_DEV_POSE_e)",
        r"\1\2        daPyProc_ZM_DEV_POSE_e = 0xE7, // [zeldamix] dev: hold a pose\2",
        "dev pose proc id",
    ),
    (
        r"(    /\* 0xE6 \*/ \{&daPy_lk_c::procZmFishCast,[^\r\n]*)(\r?\n)(?!\s+/\* 0xE7)",
        r"\1\2    /* 0xE7 */ {&daPy_lk_c::procZmDevPose,            ModeFlg_00000001}, // [zeldamix] dev: hold a pose\2",
        "dev pose proc entry",
    ),
    (
        r"(    BOOL procZmFishCast\(\);)(\r?\n)(?!\s+BOOL procZmDevPose_init)",
        r"\1\2    BOOL procZmDevPose_init(int anm); // [zeldamix] dev: hold a pose (fishing_rod.inc)\2    BOOL procZmDevPose();\2",
        "dev pose decls",
    ),
    # TP's Spinner ridden (spinner.inc procZmSpinner; TP
    # procSpinnerReady/Wait)
    (
        r"(        daPyProc_ZM_DEV_POSE_e = 0xE7, // \[zeldamix\] dev: hold a pose)(\r?\n)(?!\s+daPyProc_ZM_SPINNER_e)",
        r"\1\2        daPyProc_ZM_SPINNER_e = 0xE8, // [zeldamix] TP Spinner ride\2",
        "spinner proc id",
    ),
    (
        r"(    /\* 0xE7 \*/ \{&daPy_lk_c::procZmDevPose,[^\r\n]*)(\r?\n)(?!\s+/\* 0xE8)",
        r"\1\2    /* 0xE8 */ {&daPy_lk_c::procZmSpinner,            ModeFlg_MIDAIR}, // [zeldamix] TP Spinner ride\2",
        "spinner proc entry",
    ),
    (
        r"(    BOOL procZmDevPose\(\);)(\r?\n)(?!\s+BOOL procZmSpinner_init)",
        r"\1\2    BOOL procZmSpinner_init(); // [zeldamix] TP Spinner (spinner.inc)\2    BOOL procZmSpinner();\2",
        "spinner decls",
    ),
    (
        r"(    if \(int zr = ZmRodButton\(this, i_itemBtn\); zr >= 0\) return zr; // \[zeldamix\] TP's Fishing Rod)(\r?\n)(?!\s+if \(int zs)",
        r"\1\2    if (int zs = ZmSpinnerButton(this, i_itemBtn); zs >= 0) return zs; // [zeldamix] TP's Spinner\2",
        "spinner button",
    ),
    # riding TP's Spinner: WW's focused battle face (user; checkNormalFace's
    # TMABAC, as when locked on)
    (
        r"(u16 daPy_lk_c::checkNormalFace\(\) \{)(\r?\n)(?!\s+if \(mCurProc == daPyProc_ZM_SPINNER_e)",
        r"\1\2    if (mCurProc == daPyProc_ZM_SPINNER_e) return daPyFace_TMABAC; // [zeldamix] TP's Spinner: focused\2",
        "spinner face",
    ),
    # TP's Ball and Chain swing / throw / pull-back (ball_and_chain.inc
    # procZmIronBall)
    (
        r"(        daPyProc_ZM_SPINNER_e = 0xE8, // \[zeldamix\] TP Spinner ride)(\r?\n)(?!\s+daPyProc_ZM_IRONBALL_e)",
        r"\1\2        daPyProc_ZM_IRONBALL_e = 0xE9, // [zeldamix] TP Ball and Chain swing / throw\2",
        "ironball proc id",
    ),
    (
        r"(    /\* 0xE8 \*/ \{&daPy_lk_c::procZmSpinner,[^\r\n]*)(\r?\n)(?!\s+/\* 0xE9)",
        r"\1\2    /* 0xE9 */ {&daPy_lk_c::procZmIronBall,           ModeFlg_00000001 | ModeFlg_00000400}, // [zeldamix] TP Ball and Chain\2",
        "ironball proc entry",
    ),
    (
        r"(    BOOL procZmSpinner\(\);)(\r?\n)(?!\s+BOOL procZmIronBall_init)",
        r"\1\2    BOOL procZmIronBall_init(); // [zeldamix] TP Ball and Chain (ball_and_chain.inc)\2    BOOL procZmIronBall();\2",
        "ironball decls",
    ),
    # TP's Dominion Rod aim (dominion_rod.inc): WW boomerang aim procs without
    # the boomerang
    (
        r"(        daPyProc_ZM_IRONBALL_e = 0xE9, // \[zeldamix\] TP Ball and Chain swing / throw)(\r?\n)(?!\s+daPyProc_ZM_CROD_SUBJECT_e)",
        r"\1\2        daPyProc_ZM_CROD_SUBJECT_e = 0xEA, // [zeldamix] TP Dominion Rod aim\2        daPyProc_ZM_CROD_MOVE_e = 0xEB, // [zeldamix] TP Dominion Rod aim, Z-locked\2",
        "crod proc ids",
    ),
    (
        r"(    /\* 0xE9 \*/ \{&daPy_lk_c::procZmIronBall,[^\r\n]*)(\r?\n)(?!\s+/\* 0xEA)",
        r"\1\2    /* 0xEA */ {&daPy_lk_c::procZmCrodSubject,        ModeFlg_00000001 | ModeFlg_00000004 | ModeFlg_00000100 | ModeFlg_00001000 | ModeFlg_00020000 | ModeFlg_SUBJECT}, // [zeldamix] TP Dominion Rod (as 0x80)\2"
        r"    /* 0xEB */ {&daPy_lk_c::procZmCrodMove,           ModeFlg_00000004 | ModeFlg_00000100 | ModeFlg_00001000 | ModeFlg_00020000 | ModeFlg_SUBJECT}, // [zeldamix] (as 0x81)\2",
        "crod proc entries",
    ),
    (
        r"(    BOOL procZmIronBall\(\);)(\r?\n)(?!\s+BOOL procZmCrodSubject_init)",
        r"\1\2    BOOL procZmCrodSubject_init(); // [zeldamix] TP Dominion Rod (dominion_rod.inc)\2    BOOL procZmCrodSubject();\2    BOOL procZmCrodMove_init();\2    BOOL procZmCrodMove();\2",
        "crod decls",
    ),
    # TP's Dominion Rod swing while it controls a statue (dominion_rod.inc)
    (
        r"(        daPyProc_ZM_CROD_MOVE_e = 0xEB, // \[zeldamix\] TP Dominion Rod aim, Z-locked)(\r?\n)(?!\s+daPyProc_ZM_CROD_SWING_e)",
        r"\1\2        daPyProc_ZM_CROD_SWING_e = 0xEC, // [zeldamix] TP Dominion Rod swing (statue strikes)\2",
        "crod swing id",
    ),
    (
        r"(    /\* 0xEB \*/ \{&daPy_lk_c::procZmCrodMove,[^\r\n]*)(\r?\n)(?!\s+/\* 0xEC)",
        r"\1\2    /* 0xEC */ {&daPy_lk_c::procZmCrodSwing,          ModeFlg_00000001 | ModeFlg_00000004 | ModeFlg_00000400}, // [zeldamix] TP Dominion Rod swing\2",
        "crod swing entry",
    ),
    (
        r"(    BOOL procZmCrodMove\(\);)(\r?\n)(?!\s+BOOL procZmCrodSwing_init)",
        r"\1\2    BOOL procZmCrodSwing_init(); // [zeldamix] TP Dominion Rod swing\2    BOOL procZmCrodSwing();\2",
        "crod swing decls",
    ),
    # WW Link drawn in TP's events (event_puppet.inc)
    (
        r"(        daPyProc_ZM_CROD_SWING_e = 0xEC, [^\r\n]*)(\r?\n)(?!\s+daPyProc_ZM_PUPPET_e)",
        r"\1\2        daPyProc_ZM_PUPPET_e = 0xED, // [zeldamix] WW Link drawn in TP's events\2",
        "puppet id",
    ),
    (
        r"(    /\* 0xEC \*/ \{&daPy_lk_c::procZmCrodSwing,[^\r\n]*)(\r?\n)(?!\s+/\* 0xED)",
        r"\1\2    /* 0xED */ {&daPy_lk_c::procZmPuppet,             ModeFlg_00000001}, // [zeldamix] WW Link in TP's events\2",
        "puppet entry",
    ),
    (
        r"(    BOOL procZmCrodSwing\(\);)(\r?\n)(?!\s+BOOL procZmPuppet_init)",
        r"\1\2    BOOL procZmPuppet_init(); // [zeldamix] WW Link in TP's events (event_puppet.inc)\2    BOOL procZmPuppet();\2",
        "puppet decls",
    ),
    # As TP's event's stand-in (event_puppet.inc) none of his own demo / dead /
    # damage / swim changes run: TP runs the event (WW's changeDemoProc read WW
    # event data TP doesn't have and crashed)
    (
        r"(\r?\n    )if \(!checkSpecialDemoMode\(\)\) \{(\r?\n        if \(!changeDemoProc\(\))",
        r"\1if (!checkSpecialDemoMode() && mCurProc != daPyProc_ZM_PUPPET_e) { // [zeldamix] TP's event runs\2",
        "puppet no demo procs",
    ),
    # ... nor while WW's last blow (dProcLastCombo) plays for TP's finish on
    # Ganondorf (duel_demos.inc)
    (
        r"if \(!checkSpecialDemoMode\(\) && mCurProc != daPyProc_ZM_PUPPET_e\) \{ // \[zeldamix\] TP's event runs",
        "if (!checkSpecialDemoMode() && mCurProc != daPyProc_ZM_PUPPET_e && mCurProc != daPyProc_DEMO_LAST_COMBO_e) { // [zeldamix] TP's event runs",
        "puppet last blow",
    ),
    # Damage floors and walls: TP's rule (polygon argument bits 0x60,
    # ww_engine_calls.inc ZmTpDamagePoly), not WW's surface codes (TP's
    # numbering made Link's house floor hurt him)
    (
        r"mAcch\.ChkGroundHit\(\) && \(\s*mCurrAttributeCode == dBgS_Attr_DAMAGE_e \|\|\s*mCurrAttributeCode == dBgS_Attr_ELECTRICITY_e\s*\)\)",
        "mAcch.ChkGroundHit() && ZmTpDamagePoly(mAcch.m_gnd) /* [zeldamix] TP's damage floors */)",
        "tp damage floor",
    ),
    (
        r"(ZmTpDamagePoly\(mAcch\.m_gnd\) /\* \[zeldamix\] TP's damage floors \*/\) \{\r?\n\s+)attribCode = mCurrAttributeCode;",
        r"\1attribCode = dBgS_Attr_DAMAGE_e; // [zeldamix] (TP's surface code can be anything)",
        "tp damage floor code",
    ),
    (
        r"if \(\(attrib_code == dBgS_Attr_DAMAGE_e \|\| attrib_code == dBgS_Attr_ELECTRICITY_e\)\) \{\s*return attrib_code;",
        "if (ZmTpDamagePoly(*param_1)) { /* [zeldamix] TP's damage walls */\n            return dBgS_Attr_DAMAGE_e;",
        "tp damage wall",
    ),
    # Lava and void floors: TP's rule (ww_engine_calls.inc ZmTpLavaVoidCode:
    # void = polygon argument 0x80, lava = attribute 6); TP's attribute 8 is
    # ice, which WW read as void (Snowpeak's frozen floors)
    (
        r"attributeCode = dComIfG_Bgsp\(\)->GetAttributeCode\(mLavaGndChk\);",
        "attributeCode = ZmTpLavaVoidCode(mLavaGndChk); // [zeldamix] TP's lava / void",
        "tp lava void face",
    ),
    (
        r"\(mCurrAttributeCode == dBgS_Attr_LAVA_e \|\| mCurrAttributeCode == dBgS_Attr_VOID_e\)\) \{(\r?\n\s+)checkLavaFace\(NULL, mCurrAttributeCode\);",
        r"ZmTpLavaVoidCode(mAcch.m_gnd) != dBgS_Attr_NORMAL_e) { // [zeldamix] TP's lava / void\1checkLavaFace(NULL, ZmTpLavaVoidCode(mAcch.m_gnd));",
        "tp lava void floor",
    ),
    # As TP's event's stand-in his animation's root motion doesn't move him (TP
    # Link's does, event_puppet.inc)
    (
        r"    if \(m34C2 == 1 \|\| m34C2 == 8 \|\| m34C2 == 9 \|\| m34C2 == 5\) \{",
        "    if ((m34C2 == 1 || m34C2 == 8 || m34C2 == 9 || m34C2 == 5) && mCurProc != daPyProc_ZM_PUPPET_e) { // [zeldamix] TP moves him",
        "puppet no root motion move",
    ),
    # His head and eyes look where TP's event wants him to (event_puppet.inc
    # ZmPuppetLook: the item he gets)
    (
        r"(\r?\n    )if \(dComIfGp_checkPlayerStatus1\(0, daPyStts1_WIND_WAKER_CONDUCT_e\)\) \{(\r?\n        mDoMtx_multVec\(mpCLModel->getAnmMtx\(CL_JNT_CL_LHANDA_e\), &l_tact_top, &spA0\);)",
        r"\1if (ZmPuppetLook(this, &spA0)) { // [zeldamix] TP's event: what he looks at\1    sp18 = &spA0;\1    r28 = true;\1} else if (dComIfGp_checkPlayerStatus1(0, daPyStts1_WIND_WAKER_CONDUCT_e)) {\2",
        "puppet look",
    ),
    # ... with TP's sideways head limit while he looks at his talk partner
    # (head_turn.inc)
    (
        r"(?<!ZmNeckMaxH\(this, )m_HIO->mShip\.m\.field_0x0\b",
        "ZmNeckMaxH(this, m_HIO->mShip.m.field_0x0)",
        "talk neck limit TP",
    ),
    # WW's boomerang ready pose with TP's Dominion Rod out: its aim procs, not
    # the boomerang's
    (
        r"return procBoomerangMove_init\(\);(?! // \[zeldamix\])",
        "return ZmCrodOut() ? procZmCrodMove_init() : procBoomerangMove_init(); // [zeldamix] TP's Dominion Rod",
        "crod aim move",
    ),
    (
        r"return procBoomerangSubject_init\(\);(?! // \[zeldamix\])",
        "return ZmCrodOut() ? procZmCrodSubject_init() : procBoomerangSubject_init(); // [zeldamix] TP's Dominion Rod",
        "crod aim subject",
    ),
    # WW's boomerang throw frame throws TP's Dominion Rod ball while the rod is
    # out
    (
        r"(\r?\n\s+)throwBoomerang\(\);(?! // \[zeldamix\])",
        r"\1if (!ZmCrodThrow(this)) throwBoomerang(); // [zeldamix] TP's Dominion Rod",
        "crod throw frame",
    ),
    # WW Link drawn for TP Link (puppet: TP's Epona bow / boomerang moves on his
    # upper body): WW's throw frame never throws
    (
        r"if \(!ZmCrodThrow\(this\)\) throwBoomerang\(\);",
        "if (!ZmCrodThrow(this) && !ZmPuppetOn(this)) throwBoomerang();",
        "puppet no boomerang throw",
    ),
    # TP's Ball and Chain held in WW's heavy-carry pose (user): not a carried
    # actor for WW's grab procs
    (
        r"BOOL checkGrabAnimeHeavy\(\) const \{ return checkUpperAnime\(dRes_INDEX_LKANM_BCK_GRABWAITB_e\); \};",
        "BOOL checkGrabAnimeHeavy() const { return checkUpperAnime(dRes_INDEX_LKANM_BCK_GRABWAITB_e) && !ZmIronballOut(); }; // [zeldamix] TP's Ball and Chain hold",
        "ironball hold is no grab",
    ),
    # TP's Ball and Chain out: heavy, as TP's checkHeavyStateOn
    # (checkIronBallWaitAnime / checkIronBallAnime)
    # - WW's own heavy walk, the one his Iron Boots use
    (
        r"\(getHeavyStateAndBoots\(\) \|\| checkGrabSpecialHeavyState\(\)\)(?! \|\| ZmIronballOut)",
        "(getHeavyStateAndBoots() || checkGrabSpecialHeavyState() || ZmIronballOut()) /* [zeldamix] TP's Ball and Chain */",
        "ironball heavy",
    ),
    # TP's Magic Armor out of rupees: heavy too (TP checkHeavyStateOn:
    # checkMagicArmorHeavy; magic_armor.inc)
    (
        r"\|\| ZmIronballOut\(\)\) /\* \[zeldamix\] TP's Ball and Chain \*/",
        "|| ZmIronballOut() || ZmMagicArmorHeavy()) /* [zeldamix] TP's Ball and Chain, Magic Armor */",
        "magic armor heavy",
    ),
    # His damage through TP Link's setDamagePoint: TP's damage settings and the
    # Magic Armor's rupees
    (
        r"(if \(!checkNoDamageMode\(\)\) \{\r?\n        )dComIfGp_setItemLifeCount\(amount\);",
        r"\1ZmDamagePoint(this, amount); // [zeldamix] TP's setDamagePoint (Magic Armor, Zora weakness, damage settings)",
        "damage through TP",
    ),
    (
        r"ZmDamagePoint\(amount\); // \[zeldamix\] TP's setDamagePoint \(Magic Armor, damage settings\)",
        "ZmDamagePoint(this, amount); // [zeldamix] TP's setDamagePoint (Magic Armor, Zora weakness, damage settings)",
        "damage through TP with him",
    ),
    # WW HD's Magic Armor glow on TP's Magic Armor (user; magic_armor.inc
    # ZmMagicArmorGlow): setAuraEffect shows WW's magic armour (red aura,
    # shell) for it, without WW's magic drain
    (
        r"(    if \()checkNoDamageMode\(\)(\) \{\r?\n        J3DAnmTevRegKey\* pYaura00Brk;)",
        r"\1checkNoDamageMode() || ZmMagicArmorGlow()\2 // [zeldamix] TP's Magic Armor",
        "armor glow brk",
    ),
    (
        r"        if \(checkEquipDragonShield\(\)\) \{(\r?\n)            if \(!dComIfGp_event_runCheck\(\)\) \{(\r?\n                m3548 -= 1;\r?\n            \}\r?\n\r?\n)            if \(m3548 == 0\) \{",
        r"        if (checkEquipDragonShield() || ZmMagicArmorGlow()) { // [zeldamix] TP's Magic Armor: its look\1            if (checkEquipDragonShield() && !dComIfGp_event_runCheck()) {\2            if (checkEquipDragonShield() && m3548 == 0) {",
        "armor glow no magic drain",
    ),
    (
        r"    if \(checkNoDamageMode\(\) && \(!dComIfGp_event_runCheck\(\)",
        "    if ((checkNoDamageMode() || ZmMagicArmorGlow()) && (!dComIfGp_event_runCheck()",
        "armor glow on",
    ),
    (
        r"    if \(checkNoDamageMode\(\) \|\| mYmgcs00Brk\.getBrkAnm\(\)->getFrame\(\) > 0\.0f\) \{",
        "    if (checkNoDamageMode() || ZmMagicArmorGlow() || mYmgcs00Brk.getBrkAnm()->getFrame() > 0.0f) {",
        "armor glow shell",
    ),
    # TP's Ball and Chain out: A is always "Put away" on the ground, never roll
    # / jump / back flip / side hop (TP decideDoStatus: checkIronBallWaitAnime
    # turns the roll and jump statuses into PUT_AWAY for item 0x42)
    (
        r"(void daPy_lk_c::setDoStatusBasic\(\) \{\r?\n    f32 fVar1;\r?\n\r?\n    if \(dComIfGp_getDoStatus\(\) == dActStts_BLANK_e\) \{)(\r?\n)(?!\s+if \(ZmIronballOut)",
        r"\1\2        if (ZmIronballOut() && checkModeFlg(ModeFlg_00000004)) { dComIfGp_setDoStatus(dActStts_PUT_AWAY_e); return; } // [zeldamix] TP's Ball and Chain\2",
        "ironball put away status",
    ),
    # TP's Ball and Chain in hand: no shield (TP checkGuardActionChange: not
    # with checkIronBallWaitAnime; its swing procs lack the guard's mode flag),
    # his guard is never up (TP's setShieldGuard sets no guard with it, not in
    # the slip either), the held ball itself takes blows from the front (TP
    # setCollision: OnTgShield while it is held; procGuardSlipInit)
    (
        r"(BOOL daPy_lk_c::checkPlayerGuard\(\) const \{)(\r?\n)(?!    if \(ZmIronballOut)",
        r"\1\2    if (ZmIronballOut()) return FALSE; // [zeldamix] TP's Ball and Chain: no shield\2",
        "ironball no guard",
    ),
    (
        r"(    if \(checkModeFlg\(ModeFlg_00000040\) && !checkBowAnime\(\))\) \{",
        r"\1 && !ZmIronballOut()) { // [zeldamix] TP's Ball and Chain: no shield",
        "ironball no guard accept",
    ),
    (
        r"    if \(checkPlayerGuard\(\)\) \{(\r?\n        mCyl\.OnTgShield\(\);)",
        r"    if (checkPlayerGuard() || ZmIronballBlocks(this)) { // [zeldamix] TP's held ball blocks\1",
        "ironball blocks",
    ),
    (
        r"(                (\r?\n))(                if \(mCurProc == daPyProc_CROUCH_DEFENSE_e\) \{\r?\n                    return procCrouchDefenseSlip_init\(\);)",
        r"\1                if (ZmIronballOut()) return ZmIronballGuard(this); // [zeldamix] TP's held ball took it\2\3",
        "ironball guard slip",
    ),
    # ... nor WW's crouch on R (TP: R does nothing with it; crouching put it
    # away)
    (
        r"                if \(checkModeFlg\(ModeFlg_00000001\)\) \{(\r?\n                    dComIfGp_setRStatus\(dActStts_CROUCH_e\);\r?\n                    if \(spActionButton\(\)\))",
        r"                if (checkModeFlg(ModeFlg_00000001) && !ZmIronballOut()) { // [zeldamix] TP's Ball and Chain: R nothing\1",
        "ironball no crouch",
    ),
    # TP's Dominion Rod on X/Y (dominion_rod.inc ZmCrodButton), after the Ball
    # and Chain
    (
        r"(    if \(int zi = ZmIronballButton\(this, i_itemBtn\); zi >= 0\) return zi; // \[zeldamix\] TP's Ball and Chain)(\r?\n)(?!\s+if \(int zc)",
        r"\1\2    if (int zc = ZmCrodButton(this, i_itemBtn); zc >= 0) return zc; // [zeldamix] TP's Dominion Rod\2",
        "crod button",
    ),
    # TP: the bow's other forms (Bomb Arrows, slingshot, the ring's magic
    # arrows) on the other button are other items: pressed, also while aiming,
    # he changes to it and aims again (slingshot.inc ZmBowButton; WW numbers
    # all its bow)
    (
        r"(    if \(int zc = ZmCrodButton\(this, i_itemBtn\); zc >= 0\) return zc; // \[zeldamix\] TP's Dominion Rod)(\r?\n)(?!\s+if \(int zw)",
        r"\1\2    if (int zw = ZmBowButton(this, i_itemBtn); zw >= 0) return zw; // [zeldamix] TP: another bow combo = another item\2",
        "bow combo button",
    ),
    # his conductor's grip on the baton while TP's Dominion Rod is out (WW's
    # Wind Waker hand)
    (
        r"\} else if \(mEquipItem == dItemNo_WIND_WAKER_e\) \{(\r?\n        lHand_JntNo = HANDS_JNT_CL_LHANDF_e;)",
        r"} else if (mEquipItem == dItemNo_WIND_WAKER_e || ZmCrodOut() /* [zeldamix] TP's Dominion Rod */) {\1",
        "crod baton grip",
    ),
    # TP's Dominion Rod controlling a statue: A is "Quit" (dominion_rod.inc
    # ZmCrodDoStatus)
    (
        r"(        if \(ZmIronballOut\(\) && checkModeFlg\(ModeFlg_00000004\)\) \{ dComIfGp_setDoStatus\(dActStts_PUT_AWAY_e\); return; \} // \[zeldamix\] TP's Ball and Chain)(\r?\n)(?!\s+if \(ZmCrodDoStatus)",
        r"\1\2        if (ZmCrodDoStatus(this)) return; // [zeldamix] TP's Dominion Rod\2",
        "crod quit status",
    ),
    # WW's hard-coded door type (5) against TP's attention list: the enumerator
    # (TP's value, ww_enums.py)
    (
        r"if \(mpAttnEntryA->mType == 5\) \{",
        "if (mpAttnEntryA->mType == fopAc_Attn_TYPE_DOOR_e) { // [zeldamix] TP's door type",
        "door attention type",
    ),
    # Exit floors: TP's checkSceneChange runs them from his frame (body.inc);
    # WW's own exit check ordered an event and handed Link to TP mid-exit (stuck
    # at the exit)
    (
        r"(?<!checkSceneChange \(body\.inc\)\n)(?<!checkSceneChange \(body\.inc\)\r\n)(    if \(iVar1 == 0x3f\) \{)",
        r"    if (iVar1 != 0x3f) return; // [zeldamix] exits: TP's checkSceneChange (body.inc)\n\1",
        "exit floors via TP",
    ),
    # TP's Ball and Chain on X/Y (ball_and_chain.inc ZmIronballButton)
    (
        r"(    if \(int zs = ZmSpinnerButton\(this, i_itemBtn\); zs >= 0\) return zs; // \[zeldamix\] TP's Spinner)(\r?\n)(?!\s+if \(int zi)",
        r"\1\2    if (int zi = ZmIronballButton(this, i_itemBtn); zi >= 0) return zi; // [zeldamix] TP's Ball and Chain\2",
        "ironball button",
    ),
    # TP's Fishing Rod on X/Y (no WW item): taken out / cast (fishing_rod.inc
    # ZmRodButton); after the Iron Boots' water check (the rod is no water
    # item)
    (
        r"(    if \(!ZmBootsWaterItemOk\(this, i_itemBtn\)\) return FALSE; // \[zeldamix\] TP: only water items under water)(\r?\n)(?!\s+if \(int zr)",
        r"\1\2    if (int zr = ZmRodButton(this, i_itemBtn); zr >= 0) return zr; // [zeldamix] TP's Fishing Rod\2",
        "rod button",
    ),
    # "Put away" with TP's rod in his hand too - his hold pose is an upper
    # animation (WW offers it only without one)
    (
        r"checkNoUpperAnime\(\) && \(mEquipItem != daPyItem_NONE_e \|\| ZmLanternInHand\(this\) /\* \[zeldamix\] TP's Lantern \*/\)",
        "(checkNoUpperAnime() || ZmRodOut()) && (mEquipItem != daPyItem_NONE_e || ZmTpItemInHand(this) /* [zeldamix] TP's Lantern, rod */)",
        "rod put away status",
    ),
    # TP's chain switches (Obj_SwChain): R grabs a chain's end, his own hold
    # proc does TP Link's part (switch_chain.inc)
    (
        r"(        daPyProc_ZM_PUPPET_e = 0xED, [^\r\n]*)(\r?\n)(?!\s+daPyProc_ZM_CHAIN_e)",
        r"\1\2        daPyProc_ZM_CHAIN_e = 0xEE, // [zeldamix] TP chain switch hold\2",
        "chain hold id",
    ),
    (
        r"(    /\* 0xED \*/ \{&daPy_lk_c::procZmPuppet,[^\r\n]*)(\r?\n)(?!\s+/\* 0xEE)",
        r"\1\2    /* 0xEE */ {&daPy_lk_c::procZmChain,              ModeFlg_00000400}, // [zeldamix] TP chain switch hold\2",
        "chain hold entry",
    ),
    (
        r"(    BOOL procZmPuppet\(\);)(\r?\n)(?!\s+BOOL procZmChain_init)",
        r"\1\2    BOOL procZmChain_init(int, bool); // [zeldamix] TP chain switch hold (switch_chain.inc)\2    BOOL procZmChain();\2",
        "chain hold decls",
    ),
    (
        r"(            setDoStatus\(\);)(\r?\n)(?!\s+if \(ZmSwchainCheck)",
        r"\1\2            if (ZmSwchainCheck(this)) return true; // [zeldamix] TP's chain switches: R takes the chain\2",
        "chain grab",
    ),
    # TP's ice leaf (Obj_IceLeaf, snowboard.inc): "Get on" by it, A gets on
    # (TP's board procs ride it)
    (
        r"(            if \(ZmSwchainCheck\(this\)\) return true;[^\r\n]*)(\r?\n)(?!\s+if \(ZmBoardCheck)",
        r"\1\2            if (ZmBoardCheck(this)) return true; // [zeldamix] TP's ice leaf: A gets on\2",
        "ice leaf get on",
    ),
    # TP's Goron / goat catch (goron_catch.inc): a Goron's side move / Bo's
    # goat game takes him as TP's checkNextAction does; TP's "Grab" on Dangoro /
    # a cow, A catches (TP's procs run it)
    (
        r"(            if \(ZmBoardCheck\(this\)\) return true;[^\r\n]*)(\r?\n)(?!\s+if \(ZmGoroncatchCheck)",
        r"\1\2            if (ZmGoroncatchCheck(this)) return true; // [zeldamix] TP's Goron / goat catch\2",
        "goron catch",
    ),
    # TP's Epona (epona.inc): "Get on" by her, A gets on (TP's horse procs
    # ride her)
    (
        r"(            if \(ZmGoroncatchCheck\(this\)\) return true;[^\r\n]*)(\r?\n)(?!\s+if \(ZmHorseCheck)",
        r"\1\2            if (ZmHorseCheck(this)) return true; // [zeldamix] TP's Epona: A gets on\2",
        "epona get on",
    ),
    # TP's crawl holes (crawl_holes.inc): "Enter" at a hole's mouth, A starts
    # WW's crawl into it; until he is inside, that crawl goes on as with R held
    # and the stick ahead (TP's forced first steps, procCrawlMoveInit)
    (
        r"(            if \(ZmHorseCheck\(this\)\) return true;[^\r\n]*)(\r?\n)(?!\s+if \(ZmCrawlHoleCheck)",
        r"\1\2            if (ZmCrawlHoleCheck(this)) return true; // [zeldamix] TP's crawl holes: A enters\2",
        "crawl hole enter",
    ),
    (
        r"    if \(!spActionButton\(\) \|\| checkCrawlWaterIn\(\)\) \{",
        r"    if ((!spActionButton() && !ZmCrawlEntering()) || checkCrawlWaterIn()) { // [zeldamix] TP's Enter",
        "crawl hole enter: start without R",
        "d_a_player_crawl.inc",
    ),
    (
        r"    \} else if \(mStickDistance > 0\.05f &&(\r?\n               \(\(mFrameCtrlUnder\[UNDER_MOVE0_e\]\.getRate\(\) < 0\.01f\) \|\|)",
        r"    } else if ((mStickDistance > 0.05f || ZmCrawlEntering()) && // [zeldamix] TP's Enter\1",
        "crawl hole enter: start moving without the stick",
        "d_a_player_crawl.inc",
    ),
    (
        r"    if \(\(bVar5 != false && !spActionButton\(\)\) \|\|",
        r"    if ((bVar5 != false && !spActionButton() && !ZmCrawlEntering() /* [zeldamix] TP's Enter */) ||",
        "crawl hole enter: move without R",
        "d_a_player_crawl.inc",
    ),
    (
        r"            if \(mStickDistance > 0\.05f\) \{(\r?\n)                if \(getDirectionFromShapeAngle\(\) != 1\) \{",
        r"            if (mStickDistance > 0.05f || ZmCrawlEntering()) { // [zeldamix] TP's Enter\1                if (ZmCrawlEntering() || getDirectionFromShapeAngle() != 1) {",
        "crawl hole enter: move without the stick",
        "d_a_player_crawl.inc",
    ),
    # TP's freezing (freeze_and_burn.inc): its own frozen proc, TP's freezing
    # ice checked before WW's damage, TP's ice blows freeze him; TP's fire blows
    # (dCcD_MTRL_FIRE) light WW's flames on him TP's Epona (epona.inc): while TP
    # rides her he is drawn there; only TP Link's colliders take hits (his WW
    # body cylinder took the enemies' swings at its own place and timing: TP's
    # hit / hang sequence went off)
    (
        r"(void daPy_lk_c::setCollision\(\) \{)(\r?\n)(?!\s+if \(ZmHorseNoCollision)",
        r"\1\2    if (ZmHorseNoCollision(this)) { mCyl.ClrTgHit(); mCyl.ClrCoHit(); return; } // [zeldamix] TP rides Epona: TP's colliders only\2",
        "epona no ww collider",
    ),
    # WW's void-out drop = TP's (checkRestartRoom: 1000 in a King Bulblin joust,
    # 3000 Snowpeak, else 2000): knocked off a joust bridge he fell 3.2 s before
    # the restart, TP Link 1.0 s (EPONA2)
    (
        r"(checkModeFlg\(ModeFlg_MIDAIR\) && !checkModeFlg\(ModeFlg_HOOKSHOT\) && m35F4 - current\.pos\.y > )100\.0f \* m_HIO->mFall\.m\.field_0x14",
        r"\1ZmTpVoidDrop() /* [zeldamix] TP's drop */",
        "tp void drop",
    ),
    # His hookshot equipped with no WW hookshot actor (TP's Clawshot pulled him
    # off Epona: epona.inc puts it away at the hand-back; any other stray
    # equip): no hookshot action instead of a null actor (crash, critic
    # 2026-10-29)
    (
        r"(BOOL daPy_lk_c::checkNextActionHookshotReady\(\) \{(?:\r?\n[^\r\n]*){3}\r?\n    daHookshot_c\* hookshot = \(daHookshot_c\*\)mActorKeepEquip\.getActor\(\);)(\r?\n)(?!\s+if \(hookshot == NULL\))",
        r"\1\2    if (hookshot == NULL) return false; // [zeldamix] no hookshot actor: no hookshot action\2",
        "hookshot ready null actor",
    ),
    # TP's Master Sword pedestal (master_sword_pedestal.inc): "Strike" by the
    # pedestal tag, A stabs the sword in
    (
        r"(            if \(ZmWhistleCheck\(this\)\) return true;[^\r\n]*)(\r?\n)(?!\s+if \(ZmPedestalCheck)",
        r"\1\2            if (ZmPedestalCheck(this)) return true; // [zeldamix] TP's pedestal: A strikes the Master Sword in\2",
        "pedestal strike",
    ),
    # TP's onShieldBackBone (master_sword_pedestal.inc): his shield stays on his
    # back with his sword in his hand
    (
        r"\} else if \(\(mCurProc != daPyProc_DEMO_TOOL_e && mEquipItem == daPyItem_SWORD_e\)( && !ZmShieldBack\(this\))? \|\|",
        "} else if ((mCurProc != daPyProc_DEMO_TOOL_e && mEquipItem == daPyItem_SWORD_e && !ZmShieldBack(this)) ||",
        "shield on his back",
    ),
    # TP's "Strike" (master_sword_pedestal.inc) reads back as WW's
    # dActStts_UNK43, which execute's end turns into "Jump"
    (
        r"if \(dComIfGp_getDoStatus\(\) == dActStts_UNK43\)( && !ZmPedestalStrike\(\))? \{",
        "if (dComIfGp_getDoStatus() == dActStts_UNK43 && !ZmPedestalStrike()) {",
        "pedestal strike label",
    ),
    (
        r"(        daPyProc_ZM_CHAIN_e = 0xEE, [^\r\n]*)(\r?\n)(?!\s+daPyProc_ZM_FREEZE_e)",
        r"\1\2        daPyProc_ZM_FREEZE_e = 0xEF, // [zeldamix] frozen (TP's freeze)\2",
        "freeze id",
    ),
    (
        r"(    /\* 0xEE \*/ \{&daPy_lk_c::procZmChain,[^\r\n]*)(\r?\n)(?!\s+/\* 0xEF)",
        r"\1\2    /* 0xEF */ {&daPy_lk_c::procZmFreeze,             ModeFlg_DAMAGE | ModeFlg_00000400}, // [zeldamix] frozen (TP's freeze)\2",
        "freeze entry",
    ),
    (
        r"(    BOOL procZmChain\(\);)(\r?\n)(?!\s+BOOL procZmFreeze_init)",
        r"\1\2    BOOL procZmFreeze_init(s16); // [zeldamix] frozen (freeze_and_burn.inc)\2    BOOL procZmFreeze();\2",
        "freeze decls",
    ),
    (
        r"(        offNoResetFlg0\(daPyFlg0_SHIP_DROP\);\r?\n        return FALSE;\r?\n    \}\r?\n[ \t]*\r?\n)(    BOOL r30;)",
        r"\1    if (ZmFreezeCheck(this)) return TRUE; // [zeldamix] TP's freezing ice (freeze_and_burn.inc)\n\2",
        "freeze ice check",
    ),
    (
        r"(                    return procLargeDamage_init\(-4, 1, 0, 0\);\r?\n                \}\r?\n)(                if \(spl == 7 )",
        r"\1                if (ZmTpIceHit(mCyl.GetTgHitGObj()) && ZmFreezeHit(this, spl)) return TRUE; // [zeldamix] TP's ice blows\n\2",
        "freeze ice blow",
    ),
    # His body takes TP Link's attack types (daAlink l_cylSrc TG 0xD8FFFDFF):
    # WW's mask left out WW's water (1 << 8), which in TP is AT_TYPE_100 -
    # Freezards, Blizzeta, ice / fire bubbles, Dodongo fire, fire columns,
    # Beamos, geysers never hit him
    (
        r"(/\* SrcObjTg  Type    \*/ )~\(AT_TYPE_WATER \| AT_TYPE_UNK20000 \| AT_TYPE_WIND \| AT_TYPE_UNK400000 \| AT_TYPE_LIGHT\),(\r?\n        /\* SrcObjTg  SPrm    \*/ cCcD_TgSPrm_Set_e \| cCcD_TgSPrm_IsPlayer_e,)",
        r"\g<1>0xD8FFFDFF /* [zeldamix] TP Link's (TP's attacks) */,\2",
        "tp body tg types",
    ),
    (
        r"\} else if \(tgHitGObj->ChkAtType\(AT_TYPE_FIRE\)\) \{",
        "} else if (tgHitGObj->ChkAtType(AT_TYPE_FIRE) || ZmTpFireHit(tgHitGObj)) { // [zeldamix] TP's fire blows",
        "tp fire blow",
    ),
    # Void outs: TP's restart (switch_monkey_chain.inc ZmTpVoidOut -> daAlink
    # startRestartRoom(5, 0xC9, 4)) takes TP's damage (1 heart,
    # setLastSceneDamage, applied at the room's start); WW's own quarter heart
    # here came on top of it (5 quarters a fall, TP Link loses 4)
    (
        r"setDamagePoint\(param_3\);",
        "(void)param_3; // [zeldamix] TP's restart takes TP's damage (ZmTpVoidOut)",
        "restart damage tp",
    ),
    # setBlendMoveAnime's turn-in-place wait (shape_angle != m34DE, no lock-on)
    # never sets in_f27, the WAITS rate: on the GameCube the register kept the
    # caller's value, under MSVC it is garbage (rates ~1e12 -> "BAD ANIM RATE",
    # he froze after cutscenes with a light stick). The plain wait speed, as the
    # next branch.
    (
        r"f32 in_f27; // Bug\?[^\r\n]*",
        "f32 in_f27 = m_HIO->mMove.m.field_0x38; // [zeldamix] was uninitialized in the turn-in-place path (garbage rate under MSVC)",
        "turn wait rate",
    ),
    # TP's Goron launch (setRollJump): WW's launched spin on TP's speeds
    # (cannons.inc procZmRollJump)
    (
        r"(        daPyProc_ZM_CUT_DOWN_e = 0xF0, [^\r\n]*)(\r?\n)(?!\s+daPyProc_ZM_ROLL_JUMP_e)",
        r"\1\2        daPyProc_ZM_ROLL_JUMP_e = 0xF1, // [zeldamix] TP's Goron launch\2",
        "roll jump id",
    ),
    (
        r"(    /\* 0xF0 \*/ \{&daPy_lk_c::procZmCutDown,[^\r\n]*)(\r?\n)(?!\s+/\* 0xF1)",
        r"\1\2    /* 0xF1 */ {&daPy_lk_c::procZmRollJump,           ModeFlg_MIDAIR}, // [zeldamix] TP's Goron launch\2",
        "roll jump entry",
    ),
    (
        r"(    BOOL procZmCutDown\(\);)(\r?\n)(?!\s+BOOL procZmRollJump_init)",
        r"\1\2    BOOL procZmRollJump_init(); // [zeldamix] TP's Goron launch (cannons.inc)\2    BOOL procZmRollJump();\2",
        "roll jump decls",
    ),
    # TP's stone Goron ride (procGoronRideWait): standing on a curled-up Goron
    # he only turns (cannons.inc)
    (
        r"(        daPyProc_ZM_ROLL_JUMP_e = 0xF1, [^\r\n]*)(\r?\n)(?!\s+daPyProc_ZM_GORON_RIDE_e)",
        r"\1\2        daPyProc_ZM_GORON_RIDE_e = 0xF2, // [zeldamix] TP's stone Goron ride\2",
        "goron ride id",
    ),
    (
        r"(    /\* 0xF1 \*/ \{&daPy_lk_c::procZmRollJump,[^\r\n]*)(\r?\n)(?!\s+/\* 0xF2)",
        r"\1\2    /* 0xF2 */ {&daPy_lk_c::procZmGoronRide,          0}, // [zeldamix] TP's stone Goron ride\2",
        "goron ride entry",
    ),
    (
        r"(    BOOL procZmRollJump\(\);)(\r?\n)(?!\s+BOOL procZmGoronRide_init)",
        r"\1\2    BOOL procZmGoronRide_init(); // [zeldamix] TP's stone Goron ride (cannons.inc)\2    BOOL procZmGoronRide();\2",
        "goron ride decls",
    ),
    # the Iron Boots' sink ends in his plain landing (TP checkSwimUpAction:
    # procLandInit, never land damage): iron_boots_underwater.inc
    (
        r"(BOOL daPy_lk_c::changeLandProc\(f32 i_anmSpeed\) \{\r?\n)(?!    if \(ZmBootsSinkLand)",
        r"\1    if (ZmBootsSinkLand(this)) return procLand_init(i_anmSpeed, FALSE); // [zeldamix] TP: a sink under water\n",
        "boots sink land",
    ),
    # TP's Clawshot while swimming (procSwimHookshotSubject / Move):
    # hookshot_swimming.inc
    (
        r"(        daPyProc_ZM_GORON_RIDE_e = 0xF2, [^\r\n]*)(\r?\n)(?!\s+daPyProc_ZM_SWIM_HOOK_e)",
        r"\1\2        daPyProc_ZM_SWIM_HOOK_e = 0xF3, // [zeldamix] TP's Clawshot while swimming\2",
        "swim hook id",
    ),
    (
        r"(    /\* 0xF2 \*/ \{&daPy_lk_c::procZmGoronRide,[^\r\n]*)(\r?\n)(?!\s+/\* 0xF3)",
        r"\1\2    /* 0xF3 */ {&daPy_lk_c::procZmSwimHook,           ModeFlg_00000001 | ModeFlg_00000080 | ModeFlg_00000100 | ModeFlg_HOOKSHOT | ModeFlg_00001000 | ModeFlg_SWIM | ModeFlg_04000000 | ModeFlg_SUBJECT}, // [zeldamix] TP's Clawshot while swimming\2",
        "swim hook entry",
    ),
    (
        r"(    BOOL procZmGoronRide\(\);)(\r?\n)(?!\s+BOOL procZmSwimHook_init)",
        r"\1\2    BOOL procZmSwimHook_init(); // [zeldamix] TP's Clawshot while swimming (hookshot_swimming.inc)\2    BOOL procZmSwimHook();\2",
        "swim hook decls",
    ),
    (
        r"(BOOL daPy_lk_c::checkNextModeSwim\(\) \{\r?\n    BOOL res;\r?\n)(?!    if \(ZmSwimhookStart)",
        r"\1    if (ZmSwimhookStart(this)) return TRUE; // [zeldamix] TP's Clawshot while swimming\n",
        "swim hook start",
    ),
    # TP's Clawshot stuck in a moving BG actor's surface marks that actor
    # hook-carried (fopAcM_setHookCarryNow, d_a_alink_hook.inc): the Sky Cannon
    # fires on it (cannons.inc)
    (
        r"^(?<!// \[zeldamix\] \(cannons\.inc\)\n\n)(/\* 800F104C-800F12C8       \.text draw__16daHookshot_shapeFv \*/)",
        r"void ZmHookBgCarry(const cBgS_PolyInfo&); // [zeldamix] (cannons.inc)\n\n\1",
        "hook bg carry decl",
    ),
    (
        r"(            if \(dComIfG_Bgsp\(\)->ChkPolyHSStick\(mLinChk\)\) \{\r?\n)(?!\s+ZmHookBgCarry)",
        r"\1                ZmHookBgCarry(mLinChk); // [zeldamix] TP: a moving BG actor hooked is carried\n",
        "hook bg carry",
    ),
    # TP's Clawshot on hang-kind actors (status 0x200000: Peahats, Argorok, pull
    # switches; hookshot_on_actors.inc): the hit marks the actor hook-carried
    # with the hook point in its own frame, the flight follows TP's hook point
    # (and ends if the actor lets go), the flight's end remembers the actor for
    # TP's hang on it
    (
        r"^(?<!// \[zeldamix\] \(hookshot_on_actors\.inc\)\n)(/\* 800F1344-800F13E8 )",
        r"void ZmHookActorHit(daHookshot_c*, fopAc_ac_c*); bool ZmHookActorFollow(daHookshot_c*, fopAc_ac_c*); void ZmHookActorArrive(daHookshot_c*); // [zeldamix] (hookshot_on_actors.inc)\n\1",
        "hook actor decls",
    ),
    (
        r"(                m2A4 = hit_ac->shape_angle\.y;\r?\n)(?!\s+ZmHookActorHit)",
        r"\1                ZmHookActorHit(this, hit_ac); // [zeldamix] TP: the actor is hook-carried, its hook point kept in its frame\n",
        "hook actor hit",
    ),
    (
        r"(        current\.pos = carry_actor->current\.pos \+ mCarryOffset;\r?\n)(?!\s+if \(!ZmHookActorFollow)",
        r"\1        if (!ZmHookActorFollow(this, carry_actor)) { // [zeldamix] TP: the flight follows its hook point, ends if it lets go\n            mCurrProcFunc = &daHookshot_c::procReturn;\n            mCarryActorID = fpcM_ERROR_PROCESS_ID_e;\n            return TRUE;\n        }\n",
        "hook actor follow",
    ),
    (
        r"(    if \(mChainCnt <= 0\) \{\r?\n)(?!\s+ZmHookActorArrive)(        if \(carry_actor && carry_actor == dComIfGp_getShipActor\(\)\))",
        r"\1        ZmHookActorArrive(this); // [zeldamix] (hookshot_on_actors.inc: TP's hang on the actor)\n\2",
        "hook actor arrive",
    ),
    # TP's flight end first (hookshot_on_actors.inc ZmHookActorFlyEnd): the boss
    # body hang on Morpheel / Argorok's back (ground or not), and an actor that
    # let go of the Clawshot (or went) mid-flight ends the flight - no hang from
    # nothing
    (
        r"^(?<!BOOL ZmHookActorFlyEnd\(daPy_lk_c\*, daHookshot_c\*\); // \[zeldamix\] \(hookshot_on_actors\.inc\)\n)(/\* 8014B854-8014BA84       \.text procHookshotFly__9daPy_lk_cFv \*/)",
        r"BOOL ZmHookActorFlyEnd(daPy_lk_c*, daHookshot_c*); // [zeldamix] (hookshot_on_actors.inc)\n\1",
        "hook actor fly end decl",
    ),
    (
        r"(BOOL daPy_lk_c::procHookshotFly\(\) \{\r?\n    if \(!checkItemModeActorPointer\(\)\) \{\r?\n        voiceStart\(10\);\r?\n        return true;\r?\n    \}\r?\n\r?\n    daHookshot_c\* hookshot = \(daHookshot_c\*\)mActorKeepEquip\.getActor\(\);(\r?\n))(?!    if \(ZmHookActorFlyEnd)",
        r"\1    if (ZmHookActorFlyEnd(this, hookshot)) return true; // [zeldamix] TP's flight end first: boss hang, an actor that let go (hookshot_on_actors.inc)\2",
        "hook actor fly end",
    ),
    # TP's Ending Blow (ending_blow.inc): TP's "Finish" on A over a downed
    # locked-on enemy (decideCommonDoStatus) and its own proc (TP procCutDown
    # rules, WW jump-attack poses)
    (
        r"(        daPyProc_ZM_FREEZE_e = 0xEF, [^\r\n]*)(\r?\n)(?!\s+daPyProc_ZM_CUT_DOWN_e)",
        r"\1\2        daPyProc_ZM_CUT_DOWN_e = 0xF0, // [zeldamix] TP's Ending Blow\2",
        "cut down id",
    ),
    (
        r"(    /\* 0xEF \*/ \{&daPy_lk_c::procZmFreeze,[^\r\n]*)(\r?\n)(?!\s+/\* 0xF0)",
        r"\1\2    /* 0xF0 */ {&daPy_lk_c::procZmCutDown,            ModeFlg_MIDAIR | ModeFlg_00000400 | ModeFlg_08000000}, // [zeldamix] TP's Ending Blow\2",
        "cut down entry",
    ),
    (
        r"(    BOOL procZmFreeze\(\);)(\r?\n)(?!\s+BOOL procZmCutDown_init)",
        r"\1\2    BOOL procZmCutDown_init(::fopAc_ac_c*); // [zeldamix] TP's Ending Blow (ending_blow.inc)\2    BOOL procZmCutDown();\2",
        "cut down decls",
    ),
    (
        r"(        if \(ZmCrodDoStatus\(this\)\) return;[^\r\n]*)(\r?\n)(?!\s+if \(ZmCutDownDoStatus)",
        r"\1\2        if (ZmCutDownDoStatus(this)) return; // [zeldamix] TP's Ending Blow: Finish on A\2",
        "cut down prompt",
    ),
    (
        r"(            if \(doTrigger\(\)\) \{)(\r?\n)(?=                if \(dComIfGp_getDoStatus\(\) == dActStts_ba_sake__dupe_31\))",
        r"\1\2                if (ZmCutDownTrigger(this)) return true; // [zeldamix] TP's Ending Blow\2",
        "cut down trigger",
    ),
    # WW's parry against TP's enemies (parry.inc, parry.cc): TP's A label
    # + WW's chance sound when the chance shows, a trace when A takes it
    (
        r"(        dComIfGp_setDoStatus\(dActStts_PARRY_e\);)(\r?\n)(?!\s+ZmParryPrompt)",
        r"\1\2        ZmParryPrompt(this, enemy); // [zeldamix] TP's label for it, WW's chance sound (parry.inc)\2",
        "parry prompt",
    ),
    (
        r"(        if \(m34C5 == 5 \|\| \(spBattleTrigger\(\) && [^\r\n]*\{)(\r?\n)(?!\s+ZmParryStart)",
        r"\1\2            ZmParryStart(this, enemy); // [zeldamix] trace (parry.inc)\2",
        "parry start trace",
    ),
    # WW's Ganondorf (stage GTower) offers the chance in the middle of his own
    # cuts too; in TP that fight is Ganondorf's sword duel (parry.inc
    # ZmParryGanon)
    (
        r"(    if \(param_0 && strcmp\(dComIfGp_getStartStageName\(\), \"GTower\"\) != 0)\) \{",
        r"\1 && !ZmParryGanon(this)) { // [zeldamix] TP: Ganondorf's sword duel (parry.inc)",
        "parry: Ganondorf mid-cut",
        "d_a_player_battle.inc",
    ),
    # ... the start aimed at the enemy, "behind it" = its far side from Link
    # (parry.cc; a spinning enemy's facing means nothing), then the move
    # follows it every frame and the cut faces it (parry.inc ZmParryTrack /
    # ZmParryCutAim; critic r2: aiming once missed TP's lunging enemies)
    # (these only in d_a_player_battle.inc: a 4th item names the one file a rule
    # applies to)
    (
        r"\benemy->current\.pos\b",
        "::zm::TpParryEnemyPos(enemy)",
        "parry aim: the enemy",
        "d_a_player_battle.inc",
    ),
    (
        r"\bfopAcM_searchActorAngleY\(this, enemy\)",
        "::zm::TpParryAimAngle(this, enemy)",
        "parry aim: toward it",
        "d_a_player_battle.inc",
    ),
    (
        r"\benemy->shape_angle\.y\b",
        "::zm::TpParryEnemyFace(enemy)",
        "parry aim: behind it = far side from Link",
        "d_a_player_battle.inc",
    ),
    (
        r"(BOOL daPy_lk_c::procBt(?:Jump|Roll|JumpCut|RollCut)\(\) \{)(\r?\n)(?!    ZmParryTrack)",
        r"\1\2    ZmParryTrack(this); // [zeldamix] follows the enemy where it is now (parry.inc)\2",
        "parry: follow the enemy",
        "d_a_player_battle.inc",
    ),
    (
        r"(    setExtraFinishCutAtParam\(CUT_TYPE_BT_(?:JUMPCUT|ROLLCUT)\);)(\r?\n)(?!    ZmParryCutAim)",
        r"\1\2    ZmParryCutAim(this); // [zeldamix] faces the enemy where it is now (parry.inc)\2",
        "parry: the cut faces it",
        "d_a_player_battle.inc",
    ),
    (
        r"(    shape_angle\.y = mProcVar3\.m34D6 \+ 0x8000;)(\r?\n)(?!    ZmParryRollFace)",
        r"\1\2    ZmParryRollFace(this); // [zeldamix] faces the enemy as he goes round it (parry.inc)\2",
        "parry: the roll faces it",
        "d_a_player_battle.inc",
    ),
    # TP's spin reach (ending_blow.inc): his spin also carries TP Link's spin
    # sphere (50 up, radius 130 -> 260)
    (
        r"(        dComIfG_Ccsp\(\)->SetMass\(&mAtCyl, 1\);)(\r?\n)(?!\s+ZmSpinSphere\(this\))",
        r"\1\2        ZmSpinSphere(this); // [zeldamix] TP's spin reach (ending_blow.inc)\2",
        "spin sphere",
    ),
    (
        r"(        mAtCyl\.OffAtSetBit\(\);)(\r?\n)(?=        offNoResetFlg0\(daPyFlg0_CUT_AT_FLG\);)",
        r"\1\2        ZmSpinSphereOff(); // [zeldamix] TP's spin reach\2",
        "spin sphere off",
    ),
    # Ledge catch off an edge (ledge_catch.inc): sliding off a TP slope he falls
    # like TP Link, no catch (user 2026-10-18; WW caught the lip, climbed back
    # onto the slope and slid again, forever)
    (
        r"if \(pcVar4 != NULL && std::abs\(pcVar4->GetNP\(\)->y\) <= 0\.05f &&",
        r"if (pcVar4 != NULL && ZmTpHangCatch(this, dVar11) && std::abs(pcVar4->GetNP()->y) <= 0.05f && // [zeldamix] no ledge catch from a slide (TP)",
        "no ledge catch from a slide",
    ),
    # ---- Deku Leaf (WWITEMS 2026-10-30, d_a_player_fan.inc; TP side
    # ww_link/ww_items/deku_leaf.cc) ---- WW's squal (the gust's point wind:
    # grass, flags) is TP's dKyw_plight_collision_set (same code and arguments)
    (
        r"(?<![:\w])dKyw_squal_set\(",
        "::dKyw_plight_collision_set(",
        "squal = TP's plight collision set",
    ),
    # The gust's WW attack type AT_TYPE_WIND is 1 << 21 = TP's Iron Boots roll:
    # off; TP colliders take its shape (Deku Leaf gust (deku_leaf.cc): TP's
    # gale + tornado winds, per-target lists)
    (
        r"(static dCcD_SrcCps l_fan_wind_cps_src = \{\r?\n(?:.*\r?\n){3}        /\* SrcObjAt  Type    \*/ )AT_TYPE_WIND,",
        r"\g<1>0, // [zeldamix] TP's winds instead (deku_leaf.cc)",
        "leaf gust capsule: no WW wind type",
    ),
    (
        r"(static dCcD_SrcSph l_fan_wind_sph_src = \{\r?\n(?:.*\r?\n){3}        /\* SrcObjAt  Type    \*/ )AT_TYPE_WIND,",
        r"\g<1>0, // [zeldamix] TP's winds instead (deku_leaf.cc)",
        "leaf burst sphere: no WW wind type",
    ),
    (
        r"^( +)dComIfG_Ccsp\(\)->SetMass\(&mFanWindCps, 1\);(\r?\n)(?! +::zm::FanWindCps)",
        r"\1dComIfG_Ccsp()->SetMass(&mFanWindCps, 1);\2\1::zm::FanWindCps(sp94, sp88, in_f31, spC4); // [zeldamix] TP's gale + tornado wind (deku_leaf.cc)\2",
        "leaf gust capsule -> TP winds",
    ),
    (
        r"^( +)dComIfG_Ccsp\(\)->SetMass\(&mFanWindSph, 1\);(\r?\n)(?! +::zm::FanWindSph)",
        r"\1dComIfG_Ccsp()->SetMass(&mFanWindSph, 1);\2\1::zm::FanWindSph(mFanWindSph.GetC(), mFanWindSph.GetR()); // [zeldamix] TP's winds (deku_leaf.cc)\2",
        "leaf burst sphere -> TP winds",
    ),
    # His wind cylinder takes TP's winds as TP Link's does (d_a_alink.cpp
    # mWindTgCyls: TG type 0xD8FBFFFF, TG material WIND, SPrm 0x20): TP's
    # tornado columns / Argorok's wind push him and his Deku Leaf glide (user
    # pick)
    (
        r"^( +)mWindCyl\.SetStts\(&mStts\);(\r?\n)(?! +mWindCyl\.SetTgType)",
        r"\1mWindCyl.SetStts(&mStts);\2\1mWindCyl.SetTgType(0xD8FBFFFF); mWindCyl.SetTgMtrl(::dCcD_MTRL_WIND); mWindCyl.OnTgSPrmBit(0x20); // [zeldamix] TP Link's wind TG\2",
        "wind cylinder = TP Link's wind TG",
    ),
    # The leaf swing's own hit (WW AT_TYPE_FAN_SWING, 1 << 25 = TP's Dominion
    # statue type, ignored by TP's enemies): TP's lantern swing, the weak swing
    # TP's targets know (atp 1 as WW)
    (
        r"setAtParam\(AT_TYPE_FAN_SWING,",
        "setAtParam(::AT_TYPE_LANTERN_SWING /* [zeldamix] TP's weak swing (WW fan swing) */,",
        "leaf swing = TP lantern swing type",
    ),
    # The glide's parachute leaf (fanb, an McaMorf): WW's diff flags 0x11020203
    # drew nothing with the HD-converted materials; the body's 0x37221222 as the
    # other HD item models (body.inc)
    (
        r"(        0x00000000,\r?\n        )0x11020203(\r?\n    \);\r?\n    if \(mpParachuteFanMorf == NULL)",
        r"\g<1>0x37221222 /* [zeldamix] HD item diff flags */\2",
        "leaf parachute diff flags",
    ),
    # WW's item animation buffer is 0x1000; HD's are bigger (the glide's fanba
    # is 5600 bytes: read failed, the parachute leaf got a stale animation and
    # the game crashed): 0x4000
    (
        r"m_item_bck_buffer = new u8\[0x1000\];",
        "m_item_bck_buffer = new u8[0x4000]; // [zeldamix] HD item anims are bigger",
        "item anim buffer 0x4000",
    ),
    (
        r"JKRReadIdxResource\(m_item_bck_buffer, 0x1000,",
        "JKRReadIdxResource(m_item_bck_buffer, 0x4000 /* [zeldamix] */,",
        "item anim buffer 0x4000 read",
    ),
    # WW's mDoExt_McaMorf::calc() calculates its model; TP's calc() is the
    # per-joint J3DMtxCalc step and TP calculates the model with modelCalc():
    # the glide's parachute leaf kept zero matrices (drew nothing)
    (
        r"mpParachuteFanMorf->calc\(\);",
        "mpParachuteFanMorf->modelCalc(); // [zeldamix] TP's McaMorf: modelCalc",
        "leaf parachute model calc",
    ),
    # ---- Skull Hammer (WWITEMS 2026-10-30, d_a_player_hammer.inc; TP side
    # ww_link/ww_items/skull_hammer.cc; user picks) ---- Its hits are TP's Ball
    # and Chain's (AT_TYPE_IRON_BALL; WW's AT_TYPE_SKULL_HAMMER 1 << 16 is TP's
    # boomerang): the smash and the jump smash at the thrown ball's power 3
    # (breaks TP's ice walls), the side swing 2
    (
        r"setAtParam\(AT_TYPE_SKULL_HAMMER, 4, (dCcG_At_Spl_UNK0, dCcG_SE_METAL, dCcG_AtHitMark_Nrm_e, CUT_TYPE_HAMMER_FRONTSWING)",
        r"setAtParam(::AT_TYPE_IRON_BALL /* [zeldamix] TP's ball-and-chain hit */, 3, \1",
        "hammer smash = TP iron ball 3",
    ),
    (
        r"setAtParam\(AT_TYPE_SKULL_HAMMER, 4, (dCcG_At_Spl_UNK0, dCcG_SE_METAL, dCcG_AtHitMark_Nrm_e, CUT_TYPE_HAMMER_SIDESWING)",
        r"setAtParam(::AT_TYPE_IRON_BALL /* [zeldamix] TP's ball-and-chain hit */, 2, \1",
        "hammer side swing = TP iron ball 2",
    ),
    (
        r"setAtParam\(AT_TYPE_SKULL_HAMMER, 4, (dCcG_At_Spl_UNK1, dCcG_SE_METAL, dCcG_AtHitMark_Nrm_e, CUT_TYPE_JUMPCUT_HAMMER)",
        r"setAtParam(::AT_TYPE_IRON_BALL /* [zeldamix] TP's ball-and-chain hit */, 3, \1",
        "hammer jump smash = TP iron ball 3",
    ),
    (
        r"GetAtType\(\) ([=!]=) AT_TYPE_SKULL_HAMMER\b",
        r"GetAtType() \1 ::AT_TYPE_IRON_BALL /* [zeldamix] the hammer's TP type */",
        "hammer type checks",
    ),
    # Its hit sound on TP targets is the ball's (TP d_a_alink_ironball.inc:
    # dCcD_SE_HAMMER; user pick 2026-10-31): WW's 6 is TP's hammer in
    # sheets/hit_sounds.json (WwHitSeToTp), WW's metal would be TP's metal
    # weapon
    (
        r"(::AT_TYPE_IRON_BALL /\* \[zeldamix\] TP's ball-and-chain hit \*/, [23], dCcG_At_Spl_UNK[01], )dCcG_SE_METAL\b",
        r"\1dCcG_SE_UNK6 /* [zeldamix] TP's ball hit sound */",
        "hammer hit sound = TP's ball",
    ),
    # The smash's ground hit: TP's Dominion Rod statue ground shock too
    # (d_a_cstatue.cpp, radius 240)
    (
        r"^(    if \(param_1 != NULL && m355C == 0\) \{(\r?\n))(?!        ::zm::HammerShock)",
        r"\1        ::zm::HammerShock(*param_2); // [zeldamix] TP's statue ground shock (skull_hammer.cc)\2",
        "hammer ground shock",
    ),
    # The smash's whirl (HM_SENPU00, a stripe-cross ring of 36 particles under a
    # vortex field) drew here as a pink fan floating above him and a tall ring
    # wall (hammer critic r2); WWHD shows the lines and a light ring on the
    # ground only (_cache/rec/wwhd_hammer.mkv 6.9-7.0 s), which the other two
    # (HM_SENKO00 lines, HM_SYOGEKI00 ring) give: ::zm::HammerWhirl
    # (ww_link/particle_unit.cc) hides it (dev ZM_DEV_HAMSENPU=1 shows it)
    (
        r"(emitter = dComIfGp_particle_setP1\(dPa_name::ID_IT_JN_HM_SENPU00, &local_38\);(\r?\n)(\s+)if \(emitter != NULL\) \{(\r?\n)(\s+))emitter->setGlobalRTMatrix\(mDoMtx_stack_c::get\(\)\);",
        r"\1::zm::HammerWhirl(emitter, mDoMtx_stack_c::get()); // [zeldamix] not drawn (WWHD)",
        "hammer: whirl",
    ),
    (
        r"::zm::hammer_flash\(emitter, mDoMtx_stack_c::get\(\)\); // \[zeldamix\] the shock flash as WWHD shows it",
        "emitter->setGlobalRTMatrix(mDoMtx_stack_c::get());",
        "hammer: shock flash as WW (undo a dev test)",
    ),
    # ---- Hurricane Spin (WWITEMS3 2026-10-31, user picks: its hits are TP's
    # Great Spin - cut type LARGE_TURN (sheets/cut_types.json cut_roll) at TP's
    # Great Spin power 4 for every sword (d_a_alink_cut.inc procCutTurnInit: atp
    # = 4 when checkCutLargeTurnState); WW's rules otherwise: learned bit 0B20
    # (magic_meter.cc HurricaneGrant), magic >= 2, -2, WW input, dizzy end) ----
    (
        r"(    mAtCyl\.SetR\(m35A4 \* 0\.5f\);(\r?\n))(    mProcVar0\.m34D0 = m_HIO->mCut\.mCutRoll\.m\.field_0x2;)",
        r"\1    mAtCyl.SetAtAtp(0x4); mAtCyl.SetAtSe(::dCcD_SE_SWORD); // [zeldamix] TP's Great Spin: power 4 every sword, sword hit sound (user pick)\2\3",
        "Hurricane Spin: TP's Great Spin power",
    ),
    (
        r"    mAtCyl\.SetAtAtp\((?:0x4|::ww::ZmTpSwordAtp\(4, 1\)\); mAtCyl\.SetAtMtrl\(::zm::WwTpSwordMtrl\(\))\); // \[zeldamix\] (?:TP Link's power // \[zeldamix\] )?TP's Great Spin power, every sword \(user pick\)",
        "    mAtCyl.SetAtAtp(0x4); mAtCyl.SetAtSe(::dCcD_SE_SWORD); // [zeldamix] TP's Great Spin: power 4 every sword, sword hit sound (user pick)",
        "Hurricane Spin: TP's Great Spin power",
    ),
    # His normal spin (procCutTurn_init) never set the cylinder's hit sound:
    # l_at_cyl_src's 0 = TP dCcD_SE_NONE (no hit sound), and after one Hurricane
    # (the only SetAtSe) every later spin kept its sword sound. TP Link's spin
    # sets dCcD_SE_SWORD each time (d_a_alink_cut.inc initCutTurnAt); a WW
    # weapon spin keeps WW's own 0 every time
    (
        r"(    mAtCyl\.SetR\(m35A4 \* 0\.5f\);(\r?\n))(    m35EC = fVar1;)",
        r"\1    mAtCyl.SetAtSe(mEquipItem == daPyItem_SWORD_e ? u8(::dCcD_SE_SWORD) : ::zm::WwHitSeToTp(0)); // [zeldamix] TP's spin hit sound (initCutTurnAt)\2\3",
        "normal spin: TP's sword hit sound",
    ),
    # ---- Fire / Ice / Light Arrows (WWITEMS2 2026-10-31, d_a_arrow.cpp; TP
    # side ww_link/ww_items/magic_arrows.cc; user picks) ---- WW's elemental AT
    # types (1 << 18/19/20) are TP's electromagnet pull / Spinner / statue boss
    # swing: his magic arrows hit as TP arrows with TP's material (ZmArrowMtrl,
    # arrows.inc); fire and ice at power 3 (TP 30, twice TP's arrow as WW's 4 is
    # twice WW's 2), light at TP's light arrow's 2 (TP's material kills:
    # cc_at_check)
    (
        r"/\* mAtType      \*/ AT_TYPE_(FIRE|ICE)_ARROW,(\r?\n)(\s+)/\* mAtp         \*/ 4,",
        r"/* mAtType      */ ::AT_TYPE_ARROW /* [zeldamix] TP arrow, \1 material */,\2\3/* mAtp         */ 3,",
        "magic arrows: TP arrow type, power 3",
    ),
    (
        r"/\* mAtType      \*/ AT_TYPE_LIGHT_ARROW,(\r?\n)(\s+)/\* mAtp         \*/ 0xFF,",
        r"/* mAtType      */ ::AT_TYPE_ARROW /* [zeldamix] TP's light arrow (LIGHT material) */,\1\2/* mAtp         */ 2,",
        "light arrow: TP's light arrow",
    ),
    (
        r"^(    mAtCps\.SetAtAtp\(arrow_mat\[mArrowType\]\.mAtp\);(\r?\n))(?!    mAtCps\.SetAtMtrl)",
        r"\1    mAtCps.SetAtMtrl(ZmArrowMtrl(mArrowType)); // [zeldamix] TP's fire / ice / light (arrows.inc)\2",
        "magic arrows: TP material",
    ),
    # The type he nocks: the item ring's bow combo on that button (WW's R swap
    # off), still WW's magic check after
    (
        r"^(void daArrow_c::setTypeByPlayer\(\) \{(\r?\n))(?!    m_keep_type = ZmArrowKeepType)",
        r"\1    m_keep_type = ZmArrowKeepType(); // [zeldamix] the ring's bow combo (arrows.inc)\2",
        "magic arrows: ring combo type",
    ),
    # TP's torches light from the Lantern's fire only: a fire arrow's hit lights
    # them too (magic_arrows.cc)
    (
        r"^(            if \(hitActor\) \{(\r?\n))(?!                if \(mArrowType == TYPE_FIRE\) ::zm::FireArrowProbe)",
        r"\1                if (mArrowType == TYPE_FIRE) ::zm::FireArrowProbe(hitPos); // [zeldamix] TP's torches light\2",
        "fire arrow: TP torch probe",
    ),
    # An actor without joint data (TP's: fopAcM_GetJntHit answers every actor)
    # ends TP's arrow at the hit; in WW such an actor has no JntHit and the
    # arrow goes on into the BG behind its collider (a box): a magic arrow does
    # that when there is BG there this frame (critic r1: an ice arrow on a
    # movebox left no ice)
    (
        r"\} else if \(mHitJointIndex == JntHitIdx_DELETE_e\) \{",
        "} else if (mHitJointIndex == JntHitIdx_DELETE_e && (mArrowType == TYPE_NORMAL || !dComIfG_Bgsp()->LineCross(&mLinChk))) { // [zeldamix] magic: into the BG behind (WW)",
        "magic arrows: into the BG behind a jointless actor",
    ),
    # The magic arrows' WW effect actors (d_a_arrow_iceeff.cpp /
    # d_a_arrow_lighteff.cpp, hosted: hosted_item_actors.inc)
    (
        r"mBck\.init\(modelData, bck, true, J3DFrameCtrl::EMode_NONE\)",
        "mBck.init(bck, true, J3DFrameCtrl::EMode_NONE, 1.0f, 0, -1, false) /* [zeldamix] TP mDoExt_bckAnm::init */",
        "arrow effects: TP bck init",
    ),
    (
        r"(m(?:Btk|Brk)\.init\(modelData, b[rt]k, true, J3DFrameCtrl::EMode_\w+)\)",
        r"\1, 1.0f, 0, -1) /* [zeldamix] TP init */",
        "arrow effects: TP btk / brk init",
    ),
    (
        r"\.mPos = field_0x29C;",
        ".mPosition = field_0x29C; // [zeldamix] TP's LIGHT_INFLUENCE",
        "arrow effects: TP point light",
    ),
    (r"\.mPower = \(s16\)", ".mPow = (s16)", "arrow effects: TP point light"),
    (
        r"if\(mDoGph_gInf_c::isMonotone\(\)\) \{",
        "if(false /* [zeldamix] no WW monotone screen in TP */) {",
        "arrow effects: no monotone",
    ),
    # The light arrow's particles (ARWG_TSUBU00 / FLASH00: long rays) in first
    # person: WW dims the ice arrow's to 0x64 there and leaves light's - its
    # rays covered the aim view (arrows critic r1): dimmed as ice's (0x40)
    (
        r"(    else \{(\r?\n)        fopAcM_seStartCurrent\(this, JA_SE_OBJ_LIGHT_ARROW_AMB, 0\);(\r?\n))(?!        \{ const u8 zmA)",
        r"\1        { const u8 zmA = dComIfGp_checkCameraAttentionStatus(cam, dCamAttnStts_00000020_e) ? 0x40 : 0xFF; // [zeldamix] dimmed in first person as ice (aim readable)\2"
        r"          if(field_0x2F4.getEmitter()) { field_0x2F4.getEmitter()->setGlobalAlpha(zmA); }\2"
        r"          if(field_0x308.getEmitter()) { field_0x308.getEmitter()->setGlobalAlpha(zmA); } }\2",
        "arrow effects: light dimmed in first person",
    ),
    # The ice arrow's hit flash (ARWI_HITA00) right before his first-person eye
    # whited out the whole view (arrows critic r2, a movebox in front): not
    # shown within 300 of the camera (::zm::WwNearEye, body.inc)
    (
        r"(?<!if \(!::zm::WwNearEye\(field_0x6a8, 300\.0f\)\) )dComIfGp_particle_setP1\(dPa_name::ID_IT_JN_ARWI_HITA00, &field_0x6a8, &temp10\);",
        "if (!::zm::WwNearEye(field_0x6a8, 300.0f)) dComIfGp_particle_setP1(dPa_name::ID_IT_JN_ARWI_HITA00, &field_0x6a8, &temp10); // [zeldamix] not at his eye",
        "ice arrow: no hit flash at the eye",
    ),
    # the aura: from both sides, not while the camera is inside it (critic r1: a
    # hard edge in third person)
    (
        r"(?<!// )mDoExt_modelUpdateDL\(field_0x298\);",
        "::zm::WwDrawArrowAura(field_0x298, field_0x2E8); // [zeldamix] HD aura, unlit, not from inside",
        "arrow effects: HD aura",
    ),
    (
        r"::zm::WwDraw(?:HdEffect|ArrowAura)\(field_0x298\); // \[zeldamix\] HD (?:effect model, unlit|aura, unlit, not from inside)",
        "::zm::WwDrawArrowAura(field_0x298, field_0x2E8); // [zeldamix] HD aura, unlit, not from inside",
        "arrow effects: HD aura",
    ),
    (
        r"^(\s+)(g_env_light\.setLightTevColorType\(field_0x298\[i\], &tevStr\);)",
        r"\1// \2 // [zeldamix] lit as his body (WwDrawHdItem)",
        "arrow effects: HD ice models",
    ),
    # the ice: toon lit as WW lights it (setLightTevColorType; critic r1: flat
    # lavender in first person) (each crystal shard not drawn while the camera
    # is inside it: a hit right in front of his first-person bow view filled the
    # view with one shard's inside - critic r1; WW has no such rule, its camera
    # never sat in them there)
    (
        r"(?<!// )mDoExt_modelUpdateDL\(field_0x298\[i\]\);",
        "::zm::WwDrawIceShard(field_0x298[i]); // [zeldamix] HD ice, toon lit",
        "arrow effects: HD ice models",
    ),
    (
        r"::zm::WwDrawHd(?:Item|Effect)\(field_0x298\[i\]\); // \[zeldamix\] HD (?:model, toon lit|ice, unlit|ice, toon lit)",
        "::zm::WwDrawIceShard(field_0x298[i]); // [zeldamix] HD ice, toon lit",
        "arrow effects: HD ice models",
    ),
    (
        r"(mBck\.entry\(mdl_data\);(\r?\n)\s+if\(field_0xA3C == 1\) \{(\r?\n)\s+)::zm::WwDrawHd(?:Item|Effect)\(mpModel\); // \[zeldamix\] HD (?:model, toon lit|ice, unlit)",
        r"\1::zm::WwDrawHdItem(mpModel); // [zeldamix] HD ice, toon lit",
        "arrow effects: HD ice floe",
    ),
    # ---- Grappling Hook (WWITEMS5 2026-11-01, d_a_himo2.cpp /
    # d_a_player_rope.inc; TP side
    # ww_link/player_unit/ww_items/grappling_hook.inc; user picks) ---- WW's
    # hook latches only onto Kui actors (placed grapple points); TP has none:
    # its target is TP's overhead Clawshot surface under his aim dot
    # (ZmGrappleTarget: a stand-in Kui at that point)
    (
        r"^(static fopAc_ac_c\* search_target\(himo2_class\* i_this, cXyz param_2\) \{)(\r?\n)(?!    return ::ww::ZmGrappleTarget)",
        r"\1\2    return ::ww::ZmGrappleTarget(i_this, param_2); // [zeldamix] TP's overhead Clawshot surfaces (user pick)\2",
        "grappling hook: TP targets",
    ),
    # WW-only actors his hook looks for (Kui posts, Gohdan, the Helmaroc King):
    # WW process names compared with TP actors' TP names could match some TP
    # actor, whose memory the boss branches then write - never matched in TP
    (
        r"fopAcM_GetName\(param_1\) == fpcNm_(KUI|DR2|BTD)_e",
        r"false /* [zeldamix] WW-only \1: not in TP */",
        "grappling hook: no WW-only actors",
    ),
    (
        r"if \(fopAcM_GetName\(r4_r27\) == fpcNm_BK_e\) \{",
        "if (false /* [zeldamix] WW Bokoblin: not in TP */) {",
        "grappling hook: no WW Bokoblin",
    ),
    # WW's hanging ropes (himo3) are caught by touching them: none in TP (a TP
    # actor's name could match WW's number)
    (
        r"fopAcM_GetName\(hit_actor\) == fpcNm_HIMO3_e",
        "false /* [zeldamix] no WW hanging ropes in TP */",
        "grappling hook: no WW hanging ropes",
    ),
    # WW engine names on TP's: camera eye, BG, acch poly, toon colour, attention
    # (TP returns a pointer)
    (
        r"view\.mLookat\.mEye",
        "view.lookat.eye",
        "grappling hook: TP camera eye",
    ),
    (
        r"g_dComIfG_gameInfo\.play\.mBgS\b",
        "::dComIfG_Bgsp()",
        "grappling hook: TP BG",
    ),
    (
        r"i_this->m2574\.GetOnePolyInfo\(&local_24\)",
        "::ww::ZmAcchOnePoly(i_this->m2574, &local_24)",
        "grappling hook: acch poly",
    ),
    (
        r"&actor->ZmActorK0\(\)",
        "&ZmActorK0()",
        "grappling hook: toon colour",
    ),
    (
        r"attention = &dComIfGp_getAttention\(\);",
        "attention = dComIfGp_getAttention(); // [zeldamix] TP: a pointer",
        "grappling hook: TP attention",
    ),
    (
        r"COMPOUND_LITERAL\(GXColor\)\{200, 0x96, 50, 0xFF\}",
        "::ww::ZmRopeColor()",
        "grappling hook: rope colour",
    ),
    # WW's wrap shot (the camera circling the rope as it coils round the post)
    # is a WW event the hook orders itself; his hook is no TP process (TP's
    # events can't take it), and a TP event hands WW Link to TP: the shot runs
    # on TP's camera without one (WW's case -1 goes straight on; no TP event
    # reset)
    (
        r"(    case -1: \{(\r?\n)        if \()!actor->eventInfo\.checkCommandDemoAccrpt\(\)\)",
        r"\1false /* [zeldamix] no TP event: WW's wrap shot runs on TP's camera */)",
        "grappling hook: no TP event",
    ),
    (
        r"(fopAcM_SetParam\(actor, 2\);(\r?\n)\s+)dComIfGp_event_reset\(\);",
        r"\1// dComIfGp_event_reset(); // [zeldamix] no event of his to end",
        "grappling hook: no TP event reset",
    ),
    # (the special Ganon's Tower rope: an int of a u32 - std::abs is ambiguous)
    # (WW's wood chips where the hook strikes wood: TP's same-signature function
    # is found too, by its arguments)
    (
        r"emitter = dComIfGp_particle_set\((\r?\n\s+dPa_name::ID_AK_JN_ELEMENTKIKUZU00,)",
        r"emitter = ::ww::dComIfGp_particle_set(\1",
        "grappling hook: WW particle",
    ),
    # the hook's strike effect on BG: TP's surface numbers read as WW's (wood
    # chips on TP wood, sparks on TP hard ground)
    (
        r"int attrib_code = dComIfG_Bgsp\(\)->GetAttributeCode\(local_24\);",
        "int attrib_code = ::ww::ZmHookAttr(dComIfG_Bgsp()->GetAttributeCode(local_24)); // [zeldamix] TP surfaces",
        "grappling hook: TP surface effects",
    ),
    # ---- Telescope (WWITEMS5 2026-11-02, procScope; TP side
    # ww_link/ww_items/telescope.cc; user picks: TP Hawkeye controls) ---- TP's
    # Hawkeye is left with B or its own button again (procCoSubjectivity:
    # checkSetItemTrigger(HAWK_EYE)); WW leaves the telescope with B only - its
    # button leaves it too
    (
        r"\(cancelTrigger\(\) \|\| checkNoResetFlg0\(daPyFlg0_SCOPE_CANCEL\)(?! \|\| \(dComIfGp_checkPlayerStatus0)",
        "(cancelTrigger() || checkNoResetFlg0(daPyFlg0_SCOPE_CANCEL) || (dComIfGp_checkPlayerStatus0(0, daPyStts0_TELESCOPE_LOOK_e) && checkSetItemTrigger(dItemNo_TELESCOPE_e, FALSE)) /* [zeldamix] TP Hawkeye: its button again */",
        "telescope: its button leaves (TP Hawkeye)",
    ),
    # (critic r1) TP's Hawkeye leaves on A too (checkSubjectEnd: doTrigger, A
    # labelled "Back")
    (
        r"(checkSetItemTrigger\(dItemNo_TELESCOPE_e, FALSE\)\))( /\* \[zeldamix\] TP Hawkeye: its button again \*/\))(?! \|\| \(dComIfGp_checkPlayerStatus0\(0, daPyStts0_TELESCOPE_LOOK_e\) && doTrigger)",
        r"\1\2 || (dComIfGp_checkPlayerStatus0(0, daPyStts0_TELESCOPE_LOOK_e) && doTrigger()) /* [zeldamix] TP Hawkeye: A leaves */",
        "telescope: A leaves (TP Hawkeye)",
    ),
    # (critic r1) A says "Back" in the view (TP checkSubjectEnd:
    # setDoStatus(BUTTON_STATUS_BACK)); leaving, he holds nothing (WW kept
    # mEquipItem = TELESCOPE, so its setDoStatusBasic offered TP's "Put away"
    # with nothing in his hand)
    (
        r"(BOOL daPy_lk_c::procScope\(\) \{)(\r?\n)(    if \(checkScopeEnd\(\)\) \{\r?\n)(        procWait_init\(\);)",
        r"\1\2    if (dComIfGp_checkPlayerStatus0(0, daPyStts0_TELESCOPE_LOOK_e)) dComIfGp_setDoStatus(dActStts_RETURN_e); // [zeldamix] TP Hawkeye: A = Back\2\3        if (mEquipItem == dItemNo_TELESCOPE_e) deleteEquipItem(FALSE); // [zeldamix] nothing left in his hand\2\4",
        "telescope: A Back, nothing held after",
    ),
    # (critic r1) TP's Hawkeye turns with the main stick
    # (daAlink_c::setBodyAngleToCamera, TP's camera follows Link's camera
    # angles); WW's camera turned the GameCube telescope itself, and his body
    # followed it: TP's rule instead (telescope.cc)
    (
        r"(?<!else )if \(dComIfGp_checkCameraAttentionStatus\(mCameraInfoIdx, dCamAttnStts_00000010_e\)\) \{(\r?\n)(\s+)shape_angle\.y = fopCamM_GetAngleY\(dComIfGp_getCamera\(mCameraInfoIdx\)\);(\r?\n)(\s+current\.angle\.y = shape_angle\.y;\r?\n\s+\}\r?\n    \}\r?\n    offNoResetFlg0\(daPyFlg0_SCOPE_CANCEL\);)",
        r"if (ZmTelescopeLook(this)) { // [zeldamix] TP Hawkeye: the main stick turns the view\1\2current.angle.y = shape_angle.y;\1        } else if (dComIfGp_checkCameraAttentionStatus(mCameraInfoIdx, dCamAttnStts_00000010_e)) {\1\2shape_angle.y = fopCamM_GetAngleY(dComIfGp_getCamera(mCameraInfoIdx));\3\4",
        "telescope: TP Hawkeye stick look",
    ),
    (
        r"int iVar2 = abs\(uVar1\);",
        "int iVar2 = (int)uVar1; // [zeldamix] (abs of a 0/1)",
        "grappling hook: abs",
    ),
    # ---- Hero's Charm (WWITEMS6 2026-11-02; TP side
    # ww_link/ww_items/heros_charm.cc; user picks: on X / Y, a press toggles it)
    # ---- WW wears it from the Collection screen (d_menu_collect.cpp:
    # dComIfGs_onCollect(4, 1)), never from X / Y: its button toggles worn / not
    # worn where WW lets him change items (checkItemChangeFromButton's rules),
    # no proc
    (
        r"(    if \(int zw = ZmBowButton\(this, i_itemBtn\); zw >= 0\) return zw; // \[zeldamix\] TP: another bow combo = another item)(\r?\n)(?!\s+if \(int zh)",
        r"\1\2    if (int zh = ZmCharmButton(this, i_itemBtn); zh >= 0) return zh; // [zeldamix] the Hero's Charm: worn / not worn\2",
        "hero's charm button",
    ),
    # ---- Wooden Sword (WOOD1 2026-11-03; wooden_sword.inc; user picks: TP's
    # own Wooden Sword (al_SWB) toon-lit in his hand on the Hero's Sword blade
    # line, on his back like TP with no sheath; WW's sword moves; TP's wood
    # rules) ---- the sword's place (hand or back) and its tip: his reach, TP
    # measures it on the held model (l_swordTopLocalN)
    (
        r"(        mDoMtx_multVecZero\(mpCLModel->getAnmMtx\(CL_JNT_CL_PODA_e\), &mSwordTopPos\);\r?\n    \}\r?\n)(?!    ZmWoodFrame)",
        r"\1    ZmWoodFrame(this); // [zeldamix] TP's Wooden Sword: its place and its tip\n",
        "wooden sword: place, tip",
    ),
    # TP's wood hit sound (setSwordAtParam / setCylAtParam: checkWoodSwordEquip,
    # a sword sound -> dCcD_SE_WOOD)
    (
        r"cps->SetAtSe\(::zm::WwHitSeToTp\(se\)\);",
        "cps->SetAtSe(ZmWoodSe(::zm::WwHitSeToTp(se))); // [zeldamix] TP: Wooden Sword hits sound wood",
        "wooden sword: wood hit sound",
    ),
    (
        r"mAtCyl\.SetAtSe\(mEquipItem == daPyItem_SWORD_e \? u8\(::dCcD_SE_SWORD\) : ::zm::WwHitSeToTp\(0\)\);",
        "mAtCyl.SetAtSe(ZmWoodSe(mEquipItem == daPyItem_SWORD_e ? u8(::dCcD_SE_SWORD) : ::zm::WwHitSeToTp(0))); // [zeldamix] TP: Wooden Sword spin sounds wood",
        "wooden sword: wood spin hit sound",
    ),
    (
        r"mAtCyl\.SetAtAtp\(0x4\); mAtCyl\.SetAtSe\(::dCcD_SE_SWORD\);",
        "mAtCyl.SetAtAtp(0x4); mAtCyl.SetAtSe(ZmWoodSe(::dCcD_SE_SWORD)); // [zeldamix] TP: Wooden Sword Great Spin sounds wood",
        "wooden sword: wood great spin hit sound",
    ),
    # striking a wall: WW's wood-weapon sound (as for WW's Boko stick) and no
    # sparks / chips (TP: none for the Wooden Sword)
    (
        r"if \(mAtCps\[0\]\.GetAtType\(\) == AT_TYPE_BOKO_STICK\) \{",
        "if (mAtCps[0].GetAtType() == AT_TYPE_BOKO_STICK || ZmWoodWallHit(this)) { // [zeldamix] Wooden Sword: WW's wood weapon (traced)",
        "wooden sword: wall hit sound",
    ),
    (
        r"(int attrib_code = dComIfG_Bgsp\(\)->GetAttributeCode\(mLinkLinChk\);\r?\n\s+)if \(attrib_code == dBgS_Attr_WOOD_e \|\| attrib_code == dBgS_Attr_STONE_e \|\|(\r?\n\s+)attrib_code == dBgS_Attr_METAL_e\)",
        r"\1if (!(ZmWoodSword() && mEquipItem == daPyItem_SWORD_e) && (attrib_code == dBgS_Attr_WOOD_e || attrib_code == dBgS_Attr_STONE_e ||\2attrib_code == dBgS_Attr_METAL_e)) // [zeldamix] TP: no wall sparks for the Wooden Sword",
        "wooden sword: no wall sparks",
    ),
    # no charge glint (TP: no sword shine for the Wooden Sword while charging):
    # WW's charge sparks off - only them, the Hurricane Spin's charge (m34D0)
    # still runs
    (
        r"^(\s+)(m32E4\.makeEmitter\(dPa_name::ID_AK_JN_CHARGEPOWER00,)",
        r"\1if (!ZmWoodSword()) \2",
        "wooden sword: no charge sparks (00)",
    ),
    (
        r"^(\s+)(m32F0\.makeEmitter\(dPa_name::ID_AK_JN_CHARGEPOWER01,)",
        r"\1if (!ZmWoodSword()) \2",
        "wooden sword: no charge sparks (01)",
    ),
    # ... and TP's charge sounds for it: no sword charge hum, TP's
    # Z2SE_WOLF_POWER_COME when it is charged (d_a_alink_effect.inc: checkWolf()
    # || checkWoodSwordEquip() -> Z2SE_WOLF_POWER_COME)
    (
        r"(        if \(mProcVar0\.m34D0 == 0\) \{\r?\n            dComIfGp_setPlayerStatus1\(0, daPyStts1_UNK20000_e\);\r?\n)(?!            ZmWoodCharged)",
        r"\1            ZmWoodCharged(this); // [zeldamix] TP: the Wooden Sword's charged sound\n",
        "wooden sword: charged sound",
    ),
    (
        r"    if \(mProcVar0\.m34D0 != -1\) \{(\r?\n        seStartSystem\(JA_SE_LK_SWORD_CHARGE\);)",
        r"    if (mProcVar0.m34D0 != -1 && !ZmWoodSword()) { // [zeldamix] TP: no sword charge hum (Wooden Sword)\1",
        "wooden sword: no charge hum",
    ),
    # no blade glint / glow (soup power, the chance glow) - only WW's green
    # parry-chance flash, on the blade (user pick 2026-11-03: a gameplay cue)
    (
        r"(void daPy_lk_c::setLightSaver\(\) \{\r?\n)(?!    if \(ZmWoodParryFlash)",
        r"\1    if (ZmWoodParryFlash(this)) return; // [zeldamix] Wooden Sword: only WW's parry-chance flash, on the blade\n",
        "wooden sword: only the parry flash",
    ),
    # no metal draw / sheathe sound: WW's item take-out sound (TP:
    # Z2SE_AL_ITEM_TAKEOUT_FAST for the Wooden Sword)
    (
        r"seStartOnlyReverb\(JA_SE_LK_SW_PUTIN_S\);",
        "seStartOnlyReverb(ZmWoodDrawSe(JA_SE_LK_SW_PUTIN_S)); // [zeldamix] TP: no metal sound (Wooden Sword)",
        "wooden sword: sheathe sound",
    ),
    (
        r"seStartOnlyReverb\(JA_SE_LK_SW_PULLOUT_S\);",
        "seStartOnlyReverb(ZmWoodDrawSe(JA_SE_LK_SW_PULLOUT_S)); // [zeldamix] TP: no metal sound (Wooden Sword)",
        "wooden sword: draw sound",
    ),
    # ---- TP wooden shields (SHIELD 2026-11-22, decision D10;
    # wooden_shields.inc): TP's Ordon / Wooden Shield model toon-lit where WW
    # puts his Hero's Shield, TP's burn rule, TP's wood guard sound ---- placed
    # after his item models (and his Wooden Sword); then TP's burn countdown,
    # flames, stuck arrows
    (
        r"(    ZmWoodFrame\(this\); // \[zeldamix\] TP's Wooden Sword: its place and its tip\r?\n)(?!    ZmTpshieldFrame)",
        r"\1    ZmTpshieldFrame(this, false); // [zeldamix] TP's wooden shields: placed, TP's burn rule\n",
        "tp wooden shields: place, burn rule",
    ),
    # a guarded blow with a wooden shield: TP's setGuardSe (wood, no rebound)
    # instead of WW's metal clang
    (
        r"(u8 hitSe = ::zm::WwHitSeFromTp\(mCyl\.GetTgHitObjSe\(\)\); // \[zeldamix\] TP hit sound type\r?\n(\s+))if \(hitSe == dCcG_SE_UNK6\) \{",
        r"\1if (ZmTpshieldGuard(this)) { // [zeldamix] TP: a wooden shield's guard sound\n\2} else if (hitSe == dCcG_SE_UNK6) {",
        "tp wooden shields: guard sound",
    ),
    # His room check (stay room) in TP's events: TP's own execute runs Link
    # there and does TP's room check (daAlink_c::setRoomInfo), which TP skips
    # while a twilight gate pulls Link in (PROC_TW_GATE: the pull crosses into
    # the gate's next room, and the event's NEXT cut reads the stay room's scene
    # list - with WW's check it found room 2 with none, changed scene to "" and
    # hung on a black screen, story audit T7)
    (
        r"^(        )dStage_RoomCheck\(&mAcch\.m_gnd\);(\r?)$",
        r"\1if (!ZmPuppetOn(this)) dStage_RoomCheck(&mAcch.m_gnd); // [zeldamix] TP's events: TP's room check (TP skips it in its twilight gate pull)\2",
        "puppet: TP's room check",
    ),
    # Boomerang hit sound: WW's dCcG_SE_WOOD is 4, which TP reads as
    # dCcD_SE_WOLF_BITE (the wolf's bite sound on every boomerang hit); TP's own
    # boomerang uses dCcD_SE_WOOD (5, d_a_boomerang.cpp:1443).
    (
        r"/\* SrcGObjAt Se      \*/ dCcG_SE_WOOD,",
        "/* SrcGObjAt Se      */ ::dCcD_SE_WOOD, // [zeldamix] TP's boomerang hit sound (WW 4 = TP wolf bite)",
        "boomerang hit sound",
    ),
    # A on a vine wall, a ladder or a ledge hang: TP's "Drop down" (TP
    # checkLadderFall / changeHangEndProc, d_a_alink_hang.inc:205/:1302 -
    # ladders, vine walls and ledge hangs), not WW's "Let go". The fall while
    # carrying (d_a_player_main.cpp, after "m34D0--;") stays "Let go", as TP's
    # (d_a_alink.cpp:16917).
    (
        r"(?<!m34D0--;\n        )(?<!m34D0--;\r\n        )dComIfGp_setDoStatus\(dActStts_LET_GO_e\);",
        'dComIfGp_setDoStatus(dActStts_DROP_e); // [zeldamix] TP\'s "Drop down" (climb, ladder, ledge hang)',
        "climb/ladder/ledge: TP's Drop down",
    ),
    # Hints: WW's hint (Tingle / the King of Red Lions) took the A button -
    # nothing else on A while one is on offer. TP's hints (Midna's: Tag_Mhint,
    # wolf jump tags, warp bridges, the sky cannon, volcano bombs) are Z's: TP
    # Link's A never looks at them (the one reader: daAlink_c::orderZTalk,
    # d_a_alink.cpp:11532; ours: midna_call.inc). With WW's rule WW Link had
    # no A prompt anywhere in a hint's reach: all of Goron Mines rooms 1, 3, 4
    # (the door to room 3 gave no "Open"), many Forest Temple rooms...
    (
        r"    if \(dComIfGp_att_getZHint\(\) != 0 && !dComIfGp_event_runCheck\(\) && !checkPlayerDemoMode\(\)\) \{",
        "    if (false /* [zeldamix] TP's hints are Z's (midna_call.inc), not A's */ && !dComIfGp_event_runCheck() && !checkPlayerDemoMode()) {",
        "hints: not on A",
    ),
    # TP's electric blows (electric_damage.inc): WW's shock by TP's material,
    # held, thrown and shown as TP does
    (
        r"== dCcG_At_Spl_UNKB\) \{",
        "== dCcG_At_Spl_UNKB || ZmTpElecHit(tgHitGObj)) { // [zeldamix] TP's electric blows",
        "tp electric blow",
    ),
    (
        r"if \(daPy_dmEcallBack_c::checkElec\(\)\) \{(\r?\n\s+if \((?:procElecDamage_init|checkModeFlg\(ModeFlg_ROPE))",
        r"if (daPy_dmEcallBack_c::checkElec() && mCyl.ChkTgHit() && ZmTpElecHit(mCyl.GetTgHitGObj())) { // [zeldamix] TP: this blow's material\1",
        "electric by this blow",
    ),
    (
        r"(BOOL daPy_lk_c::procElecDamage_init\(const cXyz\* param_1\) \{\r?\n    if \(!)dComIfGp_event_compulsory\(this\)\) \{",
        r"\1ZmElecEvent(this)) { // [zeldamix] TP's",
        "electric event",
    ),
    (
        r"^(        )(current\.pos\.y \+= m35C4;\r?\n        mProcVar2\.m34D4 = 1;\r?\n        swimOutAfter\(1\);)",
        r"\1ZmElecSwim(this); /* [zeldamix] under the surface he stays there */ \2",
        "electric while swimming",
    ),
    (
        r"mProcVar0\.m34D0 = m_HIO->mDam\.mElecDamage\.m\.field_0x0;",
        "mProcVar0.m34D0 = ZmElecStart(this, param_1 != 0); // [zeldamix] TP's time, camera",
        "electric start",
    ),
    (
        r"(?:dComIfGp_event_reset\(\);\r?\n        )?endDemoMode\(\);\r?\n        if \(mAcch\.ChkGroundHit\(\) && mProcVar3\.m34D6 == 0\) \{(\r?\n)(            checkNextMode\(0\);\r?\n        \} else \{\r?\n            if \(mProcVar3\.m34D6 != 0\))",
        r"endDemoMode();\1        const int zmEnd = ZmElecEnd(this); // [zeldamix] its event ended; TP: thrown in the air or by a large blow\1        if (zmEnd == 2) return true;\1        if (zmEnd == 1) {\1\2",
        "electric end",
    ),
    # ... and TP's damage for his own blow on an electrified target
    # (setDamagePointNormal(2)); WW took 1
    (
        r"setDamagePoint\(-1\.0f\);(\r?\n\s+onResetFlg0\(daPyRFlg0_UNK80000\);)",
        r"setDamagePoint(-2.0f); // [zeldamix] TP's\1",
        "electric own blow damage",
    ),
    # ---- Fall damage (D113): TP's damage numbers (4 quarter-hearts from 2000,
    # 8 from 6000) + TP's 3000-unit roll-cancel checked before the 2000-unit
    # damage threshold (TP d_a_alink.cpp:10733-10782 checkLandAction,
    # d_a_alink_damage.inc:87-101 checkCutLandDamage, 1599-1626
    # procLandDamageInit). WW's own landing anims and 1000-unit zero-damage
    # pained landing stay. ----
    (
        r"(    f32 dVar7 = m35F0 - current\.pos\.y;\r?\n)"
        r"    if \(mCurrAttributeCode != dBgS_Attr_GIANT_FLOWER_e &&\r?\n"
        r"        \(\(dVar7 >= \(100\.0f \* m_HIO->mFall\.m\.field_0x14\)\)\)\)\r?\n"
        r"    \{\r?\n"
        r"        if \(dVar7 >= \(100\.0f \* m_HIO->mFall\.m\.field_0x10\)\) \{\r?\n"
        r"            return procLandDamage_init\(2\);\r?\n"
        r"        \} else \{\r?\n"
        r"            return procLandDamage_init\(1\);\r?\n"
        r"        \}\r?\n"
        r"    \}\r?\n"
        r"(    int direction = getDirectionFromAngle\(current\.angle\.y - shape_angle\.y\);\r?\n"
        r"    BOOL bVar2;\r?\n"
        r"    if \(mCurProc == daPyProc_CUT_EX_MJ_e && \(\(m34C5 != 0 \|\| checkNoResetFlg0\(daPyFlg0_UNK4\)\)\)\) \{\r?\n"
        r"        bVar2 = true;\r?\n"
        r"    \} else \{\r?\n"
        r"        bVar2 = false;\r?\n"
        r"    \}\r?\n"
        r"    if \(!checkGrabAnime\(\) && mStickDistance > 0\.5f && direction != DIR_BACKWARD && !bVar2 &&\r?\n"
        r"        \(mCurProc == daPyProc_CUT_EX_MJ_e \|\| \(m3688\.y - current\.pos\.y\) >= 300\.0f\) &&\r?\n)"
        r"(        !checkNoResetFlg1\(daPyFlg1_UNK8000000\) && getDirectionFromCurrentAngle\(\) == DIR_FORWARD\)\r?\n"
        r"    \{\r?\n"
        r"        voiceStart\(7\);\r?\n"
        r"        if \(direction == DIR_FORWARD\) \{\r?\n"
        r"            speedF = m_HIO->mMove\.m\.field_0x18;\r?\n"
        r"            procFrontRoll_init\(m_HIO->mFall\.m\.field_0x38\);\r?\n"
        r"        \} else \{\r?\n"
        r"            procSideRoll_init\(\);\r?\n"
        r"        \}\r?\n"
        r"    \} else \{)",
        r"\1\2"
        r"        dVar7 < 3000.0f && // [zeldamix] D113: TP's 3000-unit roll-cancel checked before 2000-unit damage\n"
        r"\3"
        r"\n        if (mCurrAttributeCode != dBgS_Attr_GIANT_FLOWER_e &&\n"
        r"            !::zm::WwTpNoLandDmgPoly(mCurrAttributeCode, mAcch.m_gnd) && // [zeldamix] D113: TP's checkNoLandDamageSlidePolygon\n"
        r"            ((dVar7 >= (100.0f * m_HIO->mFall.m.field_0x14))))\n"
        r"        {\n"
        r"            if (dVar7 >= (100.0f * m_HIO->mFall.m.field_0x10)) {\n"
        r"                return procLandDamage_init(2);\n"
        r"            } else {\n"
        r"                return procLandDamage_init(1);\n"
        r"            }\n"
        r"        }",
        "fall damage: TP 3000-unit roll-cancel before damage",
        "d_a_player_main.cpp",
    ),
    (
        r"(        if \(\(\(dVar7 >= \(0\.5f \* \(m_HIO->mFall\.m\.field_0x14 \* 100\.0f\)\)\) &&\r?\n"
        r"             !checkBossGomaStage\(\)\) &&\r?\n"
        r"            mCurrAttributeCode != dBgS_Attr_GIANT_FLOWER_e)\)",
        r"\1 &&\n"
        r"            !::zm::WwTpNoLandDmgPoly(mCurrAttributeCode, mAcch.m_gnd)) // [zeldamix] D113: TP's checkNoLandDamageSlidePolygon",
        "fall damage: TP slide/sand exemption on 1000-unit pained landing",
        "d_a_player_main.cpp",
    ),
    (
        r"(BOOL daPy_lk_c::procLandDamage_init\(int param_1\) \{\r?\n"
        r"    if \(param_1 == 2\) \{\r?\n"
        r"        if \(!dComIfGp_event_runCheck\(\)\) \{\r?\n"
        r"            )setDamagePoint\(-2\.0f\);(\r?\n"
        r"        \}\r?\n"
        r"        [^\r\n]+\r?\n"
        r"    \} else if \(param_1 == 1\) \{\r?\n"
        r"        if \(!dComIfGp_event_runCheck\(\)\) \{\r?\n"
        r"            )setDamagePoint\(-1\.0f\);",
        r"\1setDamagePoint(-8.0f); // [zeldamix] D113: TP's setLandDamagePoint(8) (2 hearts from 6000)\2"
        r"setDamagePoint(-4.0f); // [zeldamix] D113: TP's setLandDamagePoint(4) (1 heart from 2000)",
        "fall damage: TP numbers in procLandDamage_init",
        "d_a_player_main.cpp",
    ),
    (
        r"(BOOL daPy_lk_c::procJumpCutLand_init\(\) \{\r?\n"
        r"    f32 dVar3 = m35F0 - current\.pos\.y;\r?\n"
        r"    commonProcInit\(daPyProc_JUMP_CUT_LAND_e\);\r?\n"
        r"    if \(!dComIfGp_event_runCheck\(\)\) \{\r?\n"
        r"        if \(dVar3 >= \(100\.0f \* m_HIO->mFall\.m\.field_0x10\)\) \{\r?\n"
        r"            )setDamagePoint\(-2\.0f\);(\r?\n"
        r"        \} else if \(dVar3 >= \(100\.0f \* m_HIO->mFall\.m\.field_0x14\)\) \{\r?\n"
        r"            )setDamagePoint\(-1\.0f\);",
        r"\1setDamagePoint(-8.0f); // [zeldamix] D113: TP's checkCutLandDamage(8) (2 hearts from 6000)\2"
        r"setDamagePoint(-4.0f); // [zeldamix] D113: TP's checkCutLandDamage(4) (1 heart from 2000)",
        "fall damage: TP numbers in procJumpCutLand_init",
        "d_a_player_sword.inc",
    ),
    (
        r"(BOOL daPy_lk_c::procJumpCutLand_init\(\) \{\r?\n"
        r"    f32 dVar3 = m35F0 - current\.pos\.y;\r?\n"
        r"    commonProcInit\(daPyProc_JUMP_CUT_LAND_e\);\r?\n"
        r"    if \(!dComIfGp_event_runCheck\(\))\) \{",
        r"\1 && !::zm::WwTpNoLandDmgPoly(mCurrAttributeCode, mAcch.m_gnd)) { // [zeldamix] D113: TP's checkNoLandDamageSlidePolygon",
        "fall damage: TP slide/sand exemption in procJumpCutLand_init",
        "d_a_player_sword.inc",
    ),
    # Water height when no water was hit (setWaterY): TP's dBgS_SplGrpChk::Init
    # sets m_wtr.m_height to ground.y (pos.y - 50 when ground is -G_CM3D_F_INF),
    # and TP's daAlink_c::setWaterY resets mWaterY to -G_CM3D_F_INF when
    # !ChkWaterHit(). WW read m_wtr.GetHeight() unconditionally, leaving stale
    # mWaterY > -1e9 over bottomless pits (e.g. F_SP121 room 13: -7052 > -1e9 ->
    # bVar4 = TRUE -> fell forever).
    (
        r"(    if \(!daSea_ChkArea\(current\.pos\.x, current\.pos\.z\)\) \{\r?\n)"
        r"(        if \(mAcch\.ChkWaterHit\(\)\) \{\r?\n)"
        r"(            onNoResetFlg0\(daPyFlg0_UNK80\);\r?\n)"
        r"(        \} else \{\r?\n)"
        r"(            offNoResetFlg0\(daPyFlg0_UNK80\);\r?\n)"
        r"(        \}\r?\n)"
        r"        mWaterY = mAcch\.m_wtr\.GetHeight\(\);(\r?\n)",
        r"\1\2\3            mWaterY = mAcch.m_wtr.GetHeight();\7\4\5            mWaterY = -G_CM3D_F_INF; // [zeldamix] TP resets mWaterY when !ChkWaterHit\7\6",
        "setWaterY: reset mWaterY to -G_CM3D_F_INF when !ChkWaterHit (TP parity)",
        "d_a_player_main.cpp",
    ),
]
# pylint: enable=line-too-long


def main() -> None:
    """Applies RULES to the vendored sources in place.

    Reads every .cpp, .inc and .h file in ROOT/src, then ROOT/include (each
    folder sorted by name, d_particle.* skipped), runs all rules over it in
    order and writes it back only if its text changed, keeping its line
    endings. Prints "patched N files" with the number of files written.
    """
    total = 0
    for subdir in ("src", "include"):
        for file_name in sorted(os.listdir(os.path.join(ROOT, subdir))):
            if not file_name.endswith((".cpp", ".inc", ".h")):
                continue
            if file_name.startswith("d_particle."):
                # WW's own particle manager: runs on WW's JParticle
                # (tools/ww_jpa_port.py).
                continue
            path = os.path.join(ROOT, subdir, file_name)
            with open(path, encoding="utf-8", newline="") as f:
                text = f.read()
            new_text = text
            for rule in RULES:
                pattern, replacement = rule[0], rule[1]
                if len(rule) > 3 and rule[3] != file_name:
                    continue  # (a rule for one file only)
                new_text = re.sub(pattern, replacement, new_text, flags=re.M)
            if new_text != text:
                with open(path, "w", encoding="utf-8", newline="") as f:
                    f.write(new_text)
                total += 1
    print("patched %d files" % total)


if __name__ == "__main__":
    main()
