#!/usr/bin/env python3
"""Source-level adaptations of the vendored tww player code (mod/ww/tww) to Dusklight's (TP's)
engine, where a compat definition in mod/src/ww/compat can't do it (member names of TP classes,
forward declarations that would hide TP classes). Each rule is a regex with the reason; the script
is idempotent and the result is committed, so `git log -p mod/ww/tww` shows every change.
"""
import os
import re

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "mod", "ww", "tww")

RULES = [
    # TP's dKy_tevstr_c names the same fields differently (d_kankyo_tev_str.h).
    (r"tevStr\.mColorK0\b", "tevStr.TevKColor", "dKy_tevstr_c: WW mColorK0 = TP TevKColor"),
    (r"tevStr\.mColorC0\b", "tevStr.TevColor", "dKy_tevstr_c: WW mColorC0 = TP TevColor"),
    (r"tevStr\.mFogColor\b", "tevStr.FogCol", "dKy_tevstr_c: WW mFogColor = TP FogCol"),
    (r"tevStr\.mRoomNo\b", "tevStr.room_no", "dKy_tevstr_c: WW mRoomNo = TP room_no"),
    (r"tevStr\.mEnvrIdxOverride\b", "tevStr.YukaCol", "dKy_tevstr_c: WW mEnvrIdxOverride = TP YukaCol (floor poly color)"),
    # 64-bit: tww passes Link's `this` through 32-bit integers (GameCube pointers are 32-bit).
    (r"\(u32 i_userArea", "(uintptr_t i_userArea", "joint callbacks carry a pointer: uintptr_t on PC"),
    (r"daPy_jointAfterCallback\(u32 userArea", "daPy_jointAfterCallback(uintptr_t userArea", "joint callbacks carry a pointer: uintptr_t on PC"),
    (r"u32 buffer_start = reinterpret_cast<u32>\(", "uintptr_t buffer_start = reinterpret_cast<uintptr_t>(", "heap pointer arithmetic: uintptr_t on PC"),
    (r"buffer_start = reinterpret_cast<u32>\(", "buffer_start = reinterpret_cast<uintptr_t>(", "heap pointer arithmetic: uintptr_t on PC"),
    (r"reinterpret_cast<void\*>\(reinterpret_cast<u32>\(tmp_img\)", "reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(tmp_img)", "texture pointer arithmetic: uintptr_t on PC"),
    # J3D texture-pattern / SRT animation API changed between WW's and TP's JSystem. These drive the
    # face (eyes, mouth); HD face animation is a planned asset row (link_face_anims), so inert here.
    (r"m_texNoAnms\[i\]\.setAnmTexPattern\(btp\);", "(void)btp; // [zeldamix] face BTP: planned", "TP J3DTexNoAnm API"),
    (r"m_texMtxAnm\[i\]\.setAnmTransform\(btk\);", "(void)btk; // [zeldamix] face BTK: planned", "TP J3DTexMtxAnm API"),
    (r"m_texNoAnms\[i\]\.setAnmIndex\(i\);", "// [zeldamix] face BTP: planned", "TP J3DTexNoAnm API"),
    (r"m_texMtxAnm\[no\]\.setAnmIndex\(no\);", "// [zeldamix] face BTK: planned", "TP J3DTexMtxAnm API"),
    (r"btk->getSRTCenter\(no\)\.(x|y|z)\b", r"btk->getSRTCenter(no)->\1", "TP returns a pointer"),
    (r"mpCLModelData->setTexMtxAnimator\(mpTexScrollResData, m_texMtxAnm, NULL\);", "// [zeldamix] face BTK: planned", "TP J3DModelData API"),
    (r"if \(mTexMtxAnm\[i\]\) \{", "if (false) { // [zeldamix] face BTK: planned (TP J3DMaterialAnm keeps this private)", "TP J3DMaterialAnm API"),
    (r"JKRReadIdResource\(m_tex_anm_heap\.m_buffer, 0x1000, btpIdx, dComIfGp_getLkDemoAnmArchive\(\)\);", "// [zeldamix] demo face BTP: planned", "WW demo archive"),
    (r"\bJ3DNode\* node\b", "J3DJoint* node", "TP joint callbacks take J3DJoint"),
    (r"sp10\.mColor\.(r|g|b|a)\b", r"sp10.\1", "TP J3DGXColorS10 is a GXColorS10"),
    (r"mpAttention = &dComIfGp_getAttention\(\);", "mpAttention = dComIfGp_getAttention();", "TP returns a pointer"),
    (r"mpAttention->getActionBtn(X|Y|Z)\(\)", "(dAttList_c*)NULL /* [zeldamix] WW X/Y/Z talk: none in TP */", "WW-only attention buttons"),
    (r"boomerang->onCancelFlg\(\);", "(void)boomerang; // [zeldamix] items stage", "TP boomerang differs"),
    (r"movebox->set_rollCrash\(\);", "(void)movebox; // [zeldamix] TP movebox has no roll crash", "TP movebox"),
    (r"daDitem_c::FLAG_UNK01 \| daDitem_c::FLAG_UNK04", "0 /* [zeldamix] WW get-item demo flags */", "WW demo item flags"),
    (r"msg_p->mStatus\b", "::zm::ww_msg_status(msg_p)", "TP msg_class differs"),
    (r"msg_p->mSelectNum\b", "0", "TP msg_class differs"),
    (r"emitter1->setGlobalParticleWidthScale\(", "(void)(", "WW-only emitter API (effects inert)"),
    (r"daNpc_Sarace_c::ship_race_result = 3;", "// [zeldamix] no boat race in TP", "absent"),
    (r"mLightInfluence\.mPos\b", "mLightInfluence.mPosition", "TP LIGHT_INFLUENCE"),
    (r"mLightInfluence\.mPower\b", "mLightInfluence.mPow", "TP LIGHT_INFLUENCE"),
    (r"new\(0x20\) u8\[0x1000\]", "new u8[0x1000]", "JKR aligned new: plain new on PC"),
    (r"ret\ =\ mSwgripmsabBckAnim\.init\(mpSwgripmsModel\->getModelData\(\),\ bck,\ false,\ J3DFrameCtrl::EMode_LOOP\);", "ret = bck ? mSwgripmsabBckAnim.init(bck, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init", "TP mDoExt_bckAnm init"),
    (r"ret\ =\ TRUE;\ \(void\)bck;\ //\ \[zeldamix\]\ sword\ stage(?=\r?$)", "ret = bck ? mSwgripmsabBckAnim.init(bck, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init", "TP mDoExt_bckAnm init"),
    (r"ret\ =\ mYaura00rBrk\.init\(tmp_modelData,\ brk,\ false,\ J3DFrameCtrl::EMode_LOOP\);", "ret = brk ? mYaura00rBrk.init(tmp_modelData, brk, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1) : TRUE; // [zeldamix] TP mDoExt_brkAnm::init", "TP mDoExt_brkAnm init"),
    (r"ret\ =\ TRUE;\ \(void\)brk;\ //\ \[zeldamix\]\ magic\ armor\ aura:\ not\ in\ TP(?=\r?$)", "ret = brk ? mYaura00rBrk.init(tmp_modelData, brk, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1) : TRUE; // [zeldamix] TP mDoExt_brkAnm::init", "TP mDoExt_brkAnm init"),
    (r"mtl->getBlend\(\)->getType\(\)", "mtl->getBlend()->getBlendMode()", "TP J3DBlend naming"),
    (r"pos_p = demo_actor_p->getTrans\(\);", "{ static cXyz s_demoTrans; s_demoTrans = demo_actor_p->getTrans(); pos_p = &s_demoTrans; }", "TP dDemo_actor_c returns by value"),
    (r"demo_actor_p->getRatate\(\)->y", "demo_actor_p->getRatate().y", "TP dDemo_actor_c returns by value"),
    (r"^static actor_method_class2 l_daPy_Method = \{\s*$", "#if 0 // [zeldamix] WW Link isn't registered as a process; TP's daAlink_c stays the player\nstatic actor_method_class2 l_daPy_Method = { // [zeldamix]", "no WW process profile"),
    (r"/\* field_0x30   \*/ 2,\r?\n\};\s*\Z", "/* field_0x30   */ 2,\n};\n#endif // [zeldamix]\n", "no WW process profile"),
    (r"JKRReadIdResource\(m_tex_scroll_heap\.m_buffer, 0x800, btkIdx, dComIfGp_getLkDemoAnmArchive\(\)\);", "// [zeldamix] demo face BTK: planned", "WW demo archive"),
    (r"::zm::ww_msg_status\(msg_p\) = (\w+);", r"// [zeldamix] TP msg_class differs (message status \1)", "TP msg_class"),
    (r"emitter\d->setGlobalParticleWidthScale\(", "(void)(", "WW-only emitter API (effects inert)"),
    (r"new\(0x20\) u8\[(0x[0-9A-Fa-f]+)\]", r"new u8[\1]", "JKR aligned new: plain new on PC"),
    (r"ret\ =\ mYuchw00Bck\.init\(tmp_modelData,\ bck,\ 1,\ J3DFrameCtrl::EMode_LOOP\);", "ret = bck ? mYuchw00Bck.init(bck, 1, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init", "TP mDoExt_bckAnm init"),
    (r"ret\ =\ TRUE;\ \(void\)bck;\ //\ \[zeldamix\]\ Deku\ Leaf:\ items\ stage(?=\r?$)", "ret = bck ? mYuchw00Bck.init(bck, 1, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init", "TP mDoExt_bckAnm init"),
    (r"m_texMtxAnm\[no\]\.setAnmTransform\(btk\);", "(void)btk; // [zeldamix] face BTK: planned", "TP J3DTexMtxAnm API"),
    (r"ret\ =\ mAtngshaBck\.init\(mpShaModel\->getModelData\(\),\ bck,\ false,\ J3DFrameCtrl::EMode_NONE\);", "ret = bck ? mAtngshaBck.init(bck, false, J3DFrameCtrl::EMode_NONE, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init", "TP mDoExt_bckAnm init"),
    (r"ret\ =\ TRUE;\ \(void\)bck;\ //\ \[zeldamix\]\ shield\ stage(?=\r?$)", "ret = bck ? mAtngshaBck.init(bck, false, J3DFrameCtrl::EMode_NONE, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init", "TP mDoExt_bckAnm init"),
    (r"ret\ =\ mYmgcs00Brk\.init\(tmp_modelData,\ brk,\ false,\ J3DFrameCtrl::EMode_LOOP\);", "ret = brk ? mYmgcs00Brk.init(tmp_modelData, brk, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1) : TRUE; // [zeldamix] TP mDoExt_brkAnm::init", "TP mDoExt_brkAnm init"),
    (r"ret\ =\ TRUE;\ \(void\)brk;\ //\ \[zeldamix\]\ sword\ stage\ \(glow\)(?=\r?$)", "ret = brk ? mYmgcs00Brk.init(tmp_modelData, brk, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1) : TRUE; // [zeldamix] TP mDoExt_brkAnm::init", "TP mDoExt_brkAnm init"),
    (r"dBgW::PPLABEL_UNK4\b", "dBgW::PPLABEL_4", "TP name"),
    (r"&dPa_control_c::mSingleRippleEcallBack\)", "nullptr) /* [zeldamix] effects inert */", "TP particle control"),
    # Animation buffers x4: HD animations converted from FSKA are larger than the GameCube BCKs the
    # slots were sized for (largest converted: 35 KB; slots become 36 KB).
    (r"m_anm_heap_under\[UNDER_MOVE0_e\]\.m_buffer = new u8\[0xB400\];", "m_anm_heap_under[UNDER_MOVE0_e].m_buffer = new u8[0x2D000]; // [zeldamix] x4", "HD anim size"),
    (r"m_buffer\) \+ 0x2400;", "m_buffer) + 0x9000; // [zeldamix] x4", "HD anim size"),
    (r"m_buffer\) \+ 0x4800;", "m_buffer) + 0x12000; // [zeldamix] x4", "HD anim size"),
    (r"m_buffer\) \+ i\*0x2400;", "m_buffer) + i*0x9000; // [zeldamix] x4", "HD anim size"),
    (r"if \(i_bufSize == 0xB400\) \{", "if (i_bufSize == 0x2D000) { // [zeldamix] x4", "HD anim size"),
    (r"i_bufSize = 0x4800;", "i_bufSize = 0x12000; // [zeldamix] x4", "HD anim size"),
    (r"(getUnderUpperAnime\([^;]*), 0x2400\);", r"\1, 0x9000); // [zeldamix] x4", "HD anim size"),
    (r"(getUnderUpperAnime\([^;]*), 0xB400\);", r"\1, 0x2D000); // [zeldamix] x4", "HD anim size"),
    (r"getAnimeResource\(&m_anm_heap_upper\[i_upperIdx\], i_resIdx, 0x2400\);", "getAnimeResource(&m_anm_heap_upper[i_upperIdx], i_resIdx, 0x9000); // [zeldamix] x4", "HD anim size"),
    # Face texture animation (eyes/mouth BTP, eye-scroll BTK) is off until the HD face animations are
    # converted (assets row link_face_anims): these entry points return before touching anim data.
    (r"(void daPy_lk_c::setTextureAnimeResource\(J3DAnmTexPattern\* btp, int r31\) \{)(?! return;)", r"\1 return; // [zeldamix] face anims planned", "face anims"),
    (r"(J3DAnmTexPattern\* daPy_lk_c::loadTextureAnimeResource\(u32 btpIdx, BOOL isDemo\) \{)(?! return)", r"\1 return NULL; // [zeldamix] face anims planned", "face anims"),
    (r"(void daPy_lk_c::setTextureAnime\(u16 param_1, int param_2\) \{)(?! return;)", r"\1 return; // [zeldamix] face anims planned", "face anims"),
    (r"(void daPy_lk_c::setTextureScrollResource\(J3DAnmTextureSRTKey\* btk, int r31\) \{)(?! return;)", r"\1 return; // [zeldamix] face anims planned", "face anims"),
    (r"(J3DAnmTextureSRTKey\* daPy_lk_c::loadTextureScrollResource\(u32 btkIdx, BOOL isDemo\) \{)(?! return)", r"\1 return NULL; // [zeldamix] face anims planned", "face anims"),
    (r"(void daPy_lk_c::playTextureAnime\(\) \{)(?! return;)", r"\1 return; // [zeldamix] face anims planned", "face anims"),
    (r"(void daPy_lk_c::initTextureAnime\(\) \{)(?! return;)", r"\1 return; // [zeldamix] face anims planned", "face anims"),
    # Eye scroll (where the pupils look) keeps its two offset holders; they reach the eye materials
    # once the face animations are converted.
    (r"(void daPy_lk_c::initTextureScroll\(\) \{)(?: return; // \[zeldamix\] face anims planned)?(?! m_tex_eye_scroll)",
     r"\1 m_tex_eye_scroll[0] = new daPy_matAnm_c(); m_tex_eye_scroll[1] = new daPy_matAnm_c(); return; // [zeldamix] face anims planned", "face anims"),
    (r"(void daPy_lk_c::changeTextureAnime\(u16 btpIdx, u16 btkIdx, int r7\) \{)(?! return;)", r"\1 return; // [zeldamix] face anims planned", "face anims"),
    # Model instances for the HD body (more materials/shapes than GameCube's cl.bdl) need more heap.
    (r"u32 heapSize = 0xB0000;", "u32 heapSize = 0x2C0000; // [zeldamix] x4 for HD models", "HD model size"),
    # The bridge (mod/src/ww/compat/ww_body.inc) reads the body's model and state fields.
    (r"^private:(\r?)$", r"public: // [zeldamix] bridge reads fields (was private)\1", "bridge access"),
    # The HD eyes/brows are depth-tested (TP has no EFB alpha), so playerInit's split of their shapes
    # into ZOn/ZOffNone/ZOffBlend no longer comes out 4/4/4: keep the writes inside the arrays.
    (r"^(\s*)(mpZ(?:OffBlend|OffNone|On)Shape)\[(\w+)\+\+\] = mtl->getShape\(\);",
     r"\1if (\3 < 4) \2[\3++] = mtl->getShape(); // [zeldamix] bounded", "HD eye shapes"),
    # Slopes: TP's maps expect TP's slide rule (steep untagged ground slides), see bridge.cpp.
    (r"if \(iVar2 != NULL && dComIfG_Bgsp\(\)->GetGroundCode\(mAcch\.m_gnd\) != 8 && iVar3 == 1\) \{",
     "if (iVar2 != NULL && ::zm::ww_tp_slide_ground(iVar2->GetNP()->y, dComIfG_Bgsp()->GetGroundCode(mAcch.m_gnd), iVar3)) { // [zeldamix] TP's slide rule",
     "TP slopes"),
    # Sword stage. JKR's aligned array new for the sword's buffers: plain new on PC (current heap).
    (r"new \(0x20\) (u8|Vec)\[", r"new \1[", "JKR aligned new: plain new on PC"),
    # The sword's material animations are read from LkAnm into raw buffers; the converter doesn't
    # write btk/brk/bpk yet, so an unfilled buffer gets an empty animation instead of a parse.
    (r"static_cast<(J3DAnm\w+)\*>\(J3DAnmLoaderDataBase::load\(buffer\)\)", r"::ww::ww_anm_load_or_empty<\1>(buffer)", "unconverted material anims"),
    (r"BOOL ret = mSwordAnim\.init\(modelData, bck, false, J3DFrameCtrl::EMode_LOOP\);",
     "BOOL ret = bck ? mSwordAnim.init(bck, false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false) : TRUE; // [zeldamix] TP mDoExt_bckAnm::init",
     "TP mDoExt_bckAnm init"),
    # TP's J3DAnmColor / material color animators work on the material table.
    (r"mpCutfBpk->searchUpdateMaterialID\(modelData\);", "mpCutfBpk->searchUpdateMaterialID(&modelData->getMaterialTable());", "TP J3D material table"),
    (r"modelData->entryMatColorAnimator\(", "modelData->getMaterialTable().entryMatColorAnimator(", "TP J3D material table"),
    # WW-only JPA emitter setters (effects are inert: emitters are null in TP).
    (r"emitter->(setVolumeSweep|setEmitterTranslation)\(", "(void)(", "WW-only emitter API (effects inert)"),
    # Parry: WW enemies publish attack windows (fopEn_enemy_c::setBtAttackData); TP's enemies don't.
    (r"\b(\w+)->getBt(AttackType|StartFrame|NowFrame|EndFrame|MaxDis|Height|BodyR)\(\)", r"::ww::ww_enemy_bt_\2(\1)", "TP enemies have no parry data"),
    # Sword blur texture: GameCube's is 16x4 I4 and WW hardcodes that; the HD one is 64x16 RGBA8.
    (r"u16 texWidth = 16;", "u16 texWidth = mpTex->width; // [zeldamix] HD blur texture", "HD blur texture"),
    (r"u16 texHeight = 4;", "u16 texHeight = mpTex->height; // [zeldamix] HD blur texture", "HD blur texture"),
    (r"GXTexFmt texFormat = GX_TF_I4;", "GXTexFmt texFormat = (GXTexFmt)mpTex->format; // [zeldamix] HD blur texture", "HD blur texture"),
    # Effects file (d_a_player_particle.inc). TP's JPA getters take pointers.
    (r"emitter->getGlobalTranslation\((\w+)\);", r"emitter->getGlobalTranslation(&\1);", "TP JPA API"),
    (r"ptcl->getGlobalPosition\((\w+)\);", r"ptcl->getGlobalPosition(&\1);", "TP JPA API"),
    (r"emitter->getParticleList\(\)->getFirst\(\)", "(JSULink<JPABaseParticle>*)NULL /* [zeldamix] WW particle list: emitters are WW-only */", "WW-only emitter API (effects inert)"),
    (r"emitter->(setEmitterScale|setParticleCallBackPtr)\(", "(void)(", "WW-only emitter API (effects inert)"),
    (r"GXCallDisplayList\(&l_sightDL, sizeof\(l_sightDL\) - 0x09\);", "// [zeldamix] WW lock-on sight: TP draws its own", "TP lock-on sight"),
    (r"fopKyM_create\(fpcNm_WATER_MARK_e,[^;]*\);", "// [zeldamix] WW water mark: not in TP", "WW-only kankyo"),
    (r"(\.init\([^;]*J3DFrameCtrl::EMode_NONE, 1\.0f, 0, -1), true, 0\);", r"\1); // [zeldamix] TP mDoExt_brkAnm::init", "TP mDoExt_brkAnm init"),
    # TP defines mDoExt_MtxCalcOldFrame; a forward declaration inside namespace ww would hide it.
    (r"^class mDoExt_MtxCalcOldFrame;\s*$", "// [zeldamix] uses TP's mDoExt_MtxCalcOldFrame", "TP has this class"),
]


def main():
    total = 0
    for d in ("src", "include"):
        for fn in sorted(os.listdir(os.path.join(ROOT, d))):
            if not fn.endswith((".cpp", ".inc", ".h")):
                continue
            if fn.startswith("d_particle."):
                continue  # WW's own particle manager: runs on WW's JParticle (tools/ww_jpa_port.py)
            path = os.path.join(ROOT, d, fn)
            text = open(path, encoding="utf-8", newline="").read()
            new = text
            for pat, rep, _why in RULES:
                new = re.sub(pat, rep, new, flags=re.M)
            if new != text:
                open(path, "w", encoding="utf-8", newline="").write(new)
                total += 1
    print("patched %d files" % total)


if __name__ == "__main__":
    main()
