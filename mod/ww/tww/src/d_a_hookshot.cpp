/**
 * d_a_hookshot.cpp
 * Item - Hookshot
 */

// [zeldamix] engine header, pre-included from TP: "d/dolzel.h"
#include "ww/tww/include/d_a_hookshot.h"
// [zeldamix] engine header, pre-included from TP: "d/d_com_inf_game.h"
// [zeldamix] engine header, pre-included from TP: "m_Do/m_Do_mtx.h"
// [zeldamix] engine header, pre-included from TP: "SSystem/SComponent/c_counter.h"
#include "ww/tww/include/d_a_player_main.h"
// [zeldamix] engine header, pre-included from TP: "d/actor/d_a_ship.h"

// [zeldamix] engine header, pre-included from TP: "assets/l_chainS3TCTEX__d_hookshot.h"
const u16 l_chainS3TCTEX__width = 32;
const u16 l_chainS3TCTEX__height = 32;

// [zeldamix] engine header, pre-included from TP: "assets/l_pos__d_hookshot.h"
// [zeldamix] engine header, pre-included from TP: "assets/l_texCoord__d_hookshot.h"

// [zeldamix] engine header, pre-included from TP: "assets/l_chainDL__d_hookshot.h"

// [zeldamix] engine header, pre-included from TP: "assets/l_matDL__d_hookshot.h"
// l_matDL__d_hookshot(l_chainS3TCTEX); [zeldamix] rebuilt: zm_hookshot_chain_draw

void zm_hook_bg_carry(const cBgS_PolyInfo&); // [zeldamix] (ww_cannon.inc)

/* 800F104C-800F12C8       .text draw__16daHookshot_shapeFv */
void daHookshot_shape::draw() {
    zm_hookshot_chain_draw(reinterpret_cast<daHookshot_c*>(getUserArea()));  // [zeldamix] rebuilt chain draw
}

/* 800F12C8-800F1324       .text draw__12daHookshot_cFv */
BOOL daHookshot_c::draw() {
    // g_env_light.settingTevStruct(TEV_TYPE_ACTOR, &current.pos, &tevStr); // [zeldamix] lit as his body (ww_draw_hd_item)
    dComIfGd_getOpaListP1()->entryImm(&mShape, 0);
    return TRUE;
}

/* 800F1324-800F1344       .text daHookshot_Draw__FP12daHookshot_c */
static BOOL daHookshot_Draw(daHookshot_c* i_this) {
    return i_this->draw();
}

void zm_hook_actor_hit(daHookshot_c*, fopAc_ac_c*); bool zm_hookshot_hit(daHookshot_c*); fopAc_ac_c* zm_hookshot_hit_ac(); const cXyz& zm_hookshot_hit_pos(); void zm_hookshot_shot_hit(fopAc_ac_c*, dCcD_GObjInf*, fopAc_ac_c*, dCcD_GObjInf*); bool zm_hook_actor_follow(daHookshot_c*, fopAc_ac_c*); void zm_hook_actor_arrive(daHookshot_c*); void zm_hookshot_chase_start(); void zm_hookshot_chase(daHookshot_c*); // [zeldamix] (ww_hookactor.inc)
/* 800F1344-800F13E8       .text daHookshot_rockLineCallback__FP10fopAc_ac_cP12dCcD_GObjInfP10fopAc_ac_cP12dCcD_GObjInf */
void daHookshot_rockLineCallback(fopAc_ac_c* hookshot_actor, dCcD_GObjInf* objInf, fopAc_ac_c* collided_actor, dCcD_GObjInf*) {
    daHookshot_c* i_this = (daHookshot_c*)zm_hookshot_of_owner(hookshot_actor); // [zeldamix] owner is TP Link
    if (!i_this) return;
    f32 f31 = objInf->GetAtHitPosP()->abs2(i_this->current.pos);
    f32 f1 = i_this->getObjSightCrossPos()->abs2(i_this->current.pos);
    if (f1 > f31) {
        i_this->setObjSightCrossPos(objInf->GetAtHitPosP());
#if VERSION == VERSION_USA
        if (fopAcM_CheckStatus(collided_actor, fopAcStts_UNK80000_e | fopAcStts_UNK200000_e | fopAcStts_UNK10000000_e))
#else
        if (fopAcM_CheckStatus(collided_actor, fopAcStts_UNK80000_e | fopAcStts_UNK200000_e))
#endif
        {
            i_this->onObjHookFlg();
        } else {
            i_this->offObjHookFlg();
        }
    }
}

/* 800F13E8-800F14CC       .text procWait_init__12daHookshot_cFi */
BOOL daHookshot_c::procWait_init(BOOL playSe) {
    daPy_lk_c* link = daPy_getPlayerLinkActorClass();
    fopAcM_SetParam(this, Mode_Wait);
    mCurrProcFunc = &daHookshot_c::procWait;
    mChainCnt = 0;
    current.pos = link->getHookshotRootPos();
    mCarryActorID = fpcM_ERROR_PROCESS_ID_e;
    mObjHookFlg = FALSE;
    if (playSe) {
        mDoAud_seStart(JA_SE_LK_HS_WIND_UP_FIN, &link->current.pos, 0, dComIfGp_getReverb(fopAcM_GetRoomNo(this)));
    }
    return TRUE;
}

/* 800F14CC-800F1990       .text procWait__12daHookshot_cFv */
BOOL daHookshot_c::procWait() {
    daPy_lk_c* link = daPy_getPlayerLinkActorClass();
    current.pos = link->getHookshotRootPos();
    MtxP leftHandtx = link->getModelJointMtx(zm_hook_hand_jnt()); // cl_LhandA joint [zeldamix] or the Double Clawshot's right hand
    cMtx_copy(leftHandtx, mMtx);
    mMtx[0][3] = current.pos.x;
    mMtx[1][3] = current.pos.y;
    mMtx[2][3] = current.pos.z;
    mObjHookFlg = FALSE;
    
    if (fopAcM_GetParam(this) == Mode_Shot) {
        s16 angleY = link->getBodyAngleY() + link->shape_angle.y;
        s16 angleX = link->getBodyAngleX();
        mMoveVec.x = cM_ssin(angleY) * cM_scos(angleX);
        mMoveVec.y = -cM_ssin(angleX);
        mMoveVec.z = cM_scos(angleY) * cM_scos(angleX);
        mSightCps.ResetAtHit();
        mSightCps.OffAtNoTgHitInfSet();
        zm_hookshot_chase_start(); mSightCps.SetAtHitCallback(zm_hookshot_shot_hit); // [zeldamix] TP's hit rule (ww_hookactor.inc)
        
        cXyz r1_3C = current.pos - mMoveVec * 60.0f;
        mLinChk.Set(&r1_3C, &current.pos, this);
        m2A0 = true;
        if (dComIfG_Bgsp()->LineCross(&mLinChk)) {
            if (dComIfG_Bgsp()->ChkPolyHSStick(mLinChk)) {
                zm_hook_bg_carry(mLinChk); // [zeldamix] TP: a moving BG actor hooked is carried
                fopAcM_SetParam(this, Mode_Pull);
                mShipRideFlg = false;
                mCurrProcFunc = &daHookshot_c::procPlayerPull;
                cM3dGPla* triPla = dComIfG_Bgsp()->GetTriPla(mLinChk);
                mHookAngle.x = cM_atan2s(triPla->GetNP()->y, triPla->GetNP()->absXZ());
                mHookAngle.y = cM_atan2s(-triPla->GetNP()->x, -triPla->GetNP()->z);
                mHookAngle.z = 0;
                mMoveVec = cXyz::Zero;
            } else {
                fopAcM_SetParam(this, Mode_Return);
                mCurrProcFunc = &daHookshot_c::procReturn;
            }
        } else {
            mMoveVec *= 7.0f;
            
            mSightCps.SetStartEnd(r1_3C, current.pos);
            mSightCps.SetR(5.0f);
            mSightCps.CalcAtVec();
            dComIfG_Ccsp()->Set(&mSightCps);
            dComIfG_Ccsp()->SetMass(&mSightCps, 1);
            
            m2A3 = false;
            mCurrProcFunc = &daHookshot_c::procShot;
        }
    } else {
        mSightCps.OnAtNoTgHitInfSet();
        mObjSightCrossPos.set(
            current.pos.x + cM_ssin(link->shape_angle.y) * ZM_HOOKSHOT_RANGE * cM_scos(link->getBodyAngleX()),
            current.pos.y - cM_ssin(link->getBodyAngleX()) * ZM_HOOKSHOT_RANGE,
            current.pos.z + cM_scos(link->shape_angle.y) * ZM_HOOKSHOT_RANGE * cM_scos(link->getBodyAngleX())
        );
        mSightCps.SetStartEnd(current.pos, mObjSightCrossPos);
        mSightCps.SetR(5.0f);
        mSightCps.CalcAtVec();
        mSightCps.SetAtHitCallback(daHookshot_rockLineCallback);
        dComIfG_Ccsp()->Set(&mSightCps);
    }
    
    return TRUE;
}

/* 800F1990-800F2144       .text procShot__12daHookshot_cFv */
BOOL daHookshot_c::procShot() {
    if (fopAcM_GetParam(this) == Mode_Return) {
        mCurrProcFunc = &daHookshot_c::procReturn;
        return TRUE;
    }
    
    if (mSightCps.ChkAtHit() && zm_hookshot_hit(this)) { // [zeldamix] TP's hit rule
        fopAc_ac_c* hit_ac = zm_hookshot_hit_ac();
        if (hit_ac) {
            mCarryActorID = fopAcM_GetID(hit_ac);
            if (fopAcM_CheckStatus(hit_ac, fopAcStts_UNK80000_e)) {
                fopAcM_setHookCarryNow(hit_ac);
                mCarryOffset = hit_ac->current.pos - current.pos;
                fopAcM_seStartCurrent(this, JA_SE_LK_HS_SPIKE, 0);
#if VERSION > VERSION_DEMO
                dComIfGp_getVibration().StartShock(4, (-0x21) & ~0x40 /* [zeldamix] TP: 0x40 = 10x shake */, cXyz(0.0f, 1.0f, 0.0f));
#endif
            } else if (fopAcM_CheckStatus(hit_ac, fopAcStts_UNK200000_e)) {
                current.pos = zm_hookshot_hit_pos();
                mCarryOffset = current.pos - hit_ac->current.pos;
                m2A4 = hit_ac->shape_angle.y;
                zm_hook_actor_hit(this, hit_ac); // [zeldamix] TP: the actor is hook-carried, its hook point kept in its frame
                mHookAngle.x = shape_angle.x;
                mHookAngle.y = shape_angle.y;
                mHookAngle.z = 0;
                mMoveVec = cXyz::Zero;
                fopAcM_SetParam(this, Mode_Pull);
                mShipRideFlg = false;
                mCurrProcFunc = &daHookshot_c::procPlayerPull;
                fopAcM_seStartCurrent(this, JA_SE_LK_HS_SPIKE, 0);
#if VERSION > VERSION_DEMO
                dComIfGp_getVibration().StartShock(4, (-0x21) & ~0x40 /* [zeldamix] TP: 0x40 = 10x shake */, cXyz(0.0f, 1.0f, 0.0f));
#endif
                return TRUE;
            } else if (mSightCps.ChkAtShieldHit()) {
                fopAcM_seStartCurrent(this, JA_SE_LK_HS_REBOUND, 0x20);
            }
        }
        fopAcM_SetParam(this, Mode_Return);
        mCurrProcFunc = &daHookshot_c::procReturn;
    } else if (m2A3 || current.pos.abs(daPy_getPlayerLinkActorClass()->getHookshotRootPos()) >= ZM_HOOKSHOT_RANGE) {
        if (m2A3) {
            if (m2A6 == dPa_name::ID_IT_SN_LK_FKSHOT_SUNA00) {
                dComIfGp_particle_setP1(m2A6, &current.pos);
            } else {
                dComIfGp_particle_setP1(m2A6, &current.pos, &m2BA);
            }
            fopAcM_seStartCurrent(this, JA_SE_LK_HS_REBOUND, mMtrlSndId);
        }
        fopAcM_SetParam(this, Mode_Return);
        mCurrProcFunc = &daHookshot_c::procReturn;
    } else {
        zm_hookshot_chase(this); cXyz sp8C = current.pos + (mMoveVec * zm_hookshot_shot_units()); // [zeldamix] Argorok's arena: TP's speed
        mLinChk.Set(&current.pos, &sp8C, this);
        if (dComIfG_Bgsp()->LineCross(&mLinChk)) {
            sp8C = mLinChk.GetCross();
            if (dComIfG_Bgsp()->ChkPolyHSStick(mLinChk)) {
                zm_hook_bg_carry(mLinChk); // [zeldamix] TP: a moving BG actor hooked is carried
                fopAcM_SetParam(this, Mode_Pull);
                mShipRideFlg = false;
                mCurrProcFunc = &daHookshot_c::procPlayerPull;
                
                cM3dGPla* plane = dComIfG_Bgsp()->GetTriPla(mLinChk);
                mHookAngle.x = cM_atan2s(plane->GetNP()->y, plane->GetNP()->absXZ());
                mHookAngle.y = cM_atan2s(-plane->GetNP()->x, -plane->GetNP()->z);
                mHookAngle.z = 0;
                mMoveVec = cXyz::Zero;
                
                fopAcM_seStartCurrent(this, JA_SE_LK_HS_SPIKE, dComIfG_Bgsp()->GetMtrlSndId(mLinChk));
#if VERSION > VERSION_DEMO
                dComIfGp_getVibration().StartShock(4, (-0x21) & ~0x40 /* [zeldamix] TP: 0x40 = 10x shake */, cXyz(0.0f, 1.0f, 0.0f));
#endif
            } else {
                cM3dGPla* plane = dComIfG_Bgsp()->GetTriPla(mLinChk);
                cM3d_CalcVecZAngle(*plane->GetNP(), &m2BA);
                if (
                    strcmp(dComIfGp_getStartStageName(), "kazeB") == 0 &&
                    (
                        (sp8C.y < 950.0f && cBgW_CheckBGround(dComIfG_Bgsp()->GetTriPla(mLinChk)->GetNP()->y)) ||
                        dComIfG_Bgsp()->GetAttributeCode(mLinChk) == dBgS_Attr_SAND_e
                    )
                ) {
                    m2A6 = dPa_name::ID_IT_SN_LK_FKSHOT_SUNA00;
                } else {
                    m2A6 = dPa_name::ID_AK_JN_NG;
                }
                mMtrlSndId = dComIfG_Bgsp()->GetMtrlSndId(mLinChk);
                m2A3 = true;
            }
        }
        
        mSightCps.SetStartEnd(current.pos, sp8C);
        mSightCps.SetR(5.0f);
        mSightCps.CalcAtVec();
        dComIfG_Ccsp()->Set(&mSightCps);
        dComIfG_Ccsp()->SetMass(&mSightCps, 1);
        current.pos = sp8C;
    }

    return TRUE;
}

/* 800F2144-800F247C       .text procPlayerPull__12daHookshot_cFv */
BOOL daHookshot_c::procPlayerPull() {
    fopAc_ac_c* carry_actor = NULL;
    if (mCarryActorID != fpcM_ERROR_PROCESS_ID_e) {
        carry_actor = ::ww::fopAcM_SearchByID(mCarryActorID);
        if (carry_actor == NULL || fopAcM_GetParam(this) == Mode_Return) {
            mCurrProcFunc = &daHookshot_c::procReturn;
            mCarryActorID = fpcM_ERROR_PROCESS_ID_e;
            return TRUE;
        }
        if (carry_actor->shape_angle.y != m2A4) {
            mDoMtx_stack_c::YrotS(carry_actor->shape_angle.y - m2A4);
            cXyz sp4C;
            mDoMtx_stack_c::multVec(&mCarryOffset, &sp4C);
            mCarryOffset = sp4C;
            m2A4 = carry_actor->shape_angle.y;
        }
        current.pos = carry_actor->current.pos + mCarryOffset;
        if (!zm_hook_actor_follow(this, carry_actor)) { // [zeldamix] TP: the flight follows its hook point, ends if it lets go
            mCurrProcFunc = &daHookshot_c::procReturn;
            mCarryActorID = fpcM_ERROR_PROCESS_ID_e;
            return TRUE;
        }
    } else {
        if (fopAcM_GetParam(this) == Mode_Return || !dComIfG_Bgsp()->ChkPolySafe(mLinChk)) {
            mCurrProcFunc = &daHookshot_c::procReturn;
            return TRUE;
        }
        if (dComIfG_Bgsp()->ChkMoveBG(mLinChk)) {
            dComIfG_Bgsp()->MoveBgTransPos(mLinChk, true, &current.pos, &mHookAngle, NULL);
        }
    }
    
    cXyz sp40 = current.pos - daPy_getPlayerLinkActorClass()->getHookshotRootPos();
    f32 f1 = sp40.abs();
    int r5 = f1 / 7.0f;
    if (r5 >= 1) {
        r5 = (r5 > mChainCnt ? r5 - mChainCnt : 0);
        int iVar6;
        if (mChainCnt <= 9) {
            iVar6 = r5 + mChainCnt;
        } else {
            iVar6 = r5 + 9;
        }
        mChainCnt -= iVar6;
        mMoveVec = sp40 * ((iVar6 * 7.0f) / f1);
    } else {
        mChainCnt = 0;
    }
    
    if (mChainCnt <= 0) {
        zm_hook_actor_arrive(this); // [zeldamix] (ww_hookactor.inc: TP's hang on the actor)
        if (carry_actor && carry_actor == dComIfGp_getShipActor()) {
            mShipRideFlg = true;
        }
        procWait_init(TRUE);
    }
    
    return TRUE;
}

/* 800F247C-800F26EC       .text procReturn__12daHookshot_cFv */
BOOL daHookshot_c::procReturn() {
    fopAc_ac_c* carry_actor;
    if (mCarryActorID != fpcM_ERROR_PROCESS_ID_e) {
        carry_actor = ::ww::fopAcM_SearchByID(mCarryActorID);
        if (carry_actor == NULL || !fopAcM_checkHookCarryNow(carry_actor)) {
            mCarryActorID = fpcM_ERROR_PROCESS_ID_e;
            carry_actor = NULL;
        }
    } else {
        carry_actor = NULL;
    }
    
    if (mChainCnt <= zm_hookshot_return_units(carry_actor != NULL)) { // [zeldamix] (Argorok's arena)
        if (carry_actor) {
            fopAcM_cancelHookCarryNow(carry_actor);
        }
        procWait_init(TRUE);
        procWait();
    } else {
        cXyz sp4C = current.pos - daPy_getPlayerLinkActorClass()->getHookshotRootPos();
        f32 f1 = sp4C.abs();
        if ((int)(f1 / 7.0f) <= zm_hookshot_return_units(carry_actor != NULL)) {
            if (carry_actor != NULL) {
                fopAcM_cancelHookCarryNow(carry_actor);
            }
            procWait_init(TRUE);
            procWait();
        } else {
            mChainCnt -= zm_hookshot_return_units(carry_actor != NULL);
            current.pos -= sp4C * (7.0f * zm_hookshot_return_units(carry_actor != NULL) / f1); // [zeldamix] (Argorok's arena)
            
            if (carry_actor) {
                carry_actor->current.pos = current.pos + mCarryOffset;
                cXyz sp40(
                    carry_actor->current.pos.x,
                    carry_actor->current.pos.y + 100.0f,
                    carry_actor->current.pos.z
                );
                sp40.y += 100.0f;
                mGndChk.SetPos(&sp40);
                f32 ground_y = dComIfG_Bgsp()->GroundCross(&mGndChk);
                if (ground_y > carry_actor->current.pos.y) {
                    carry_actor->current.pos.y = ground_y;
                    mCarryOffset.y = ground_y - current.pos.y;
                }
            }
        }
    }
    
    return TRUE;
}

/* 800F26EC-800F2B54       .text execute__12daHookshot_cFv */
BOOL daHookshot_c::execute() {
    daPy_lk_c* link = daPy_getPlayerLinkActorClass();
    
    if (fopAcM_GetParam(this) != Mode_Wait) {
        mDoAud_seStart(JA_SE_LK_HS_CHAIN, &link->current.pos, 0, dComIfGp_getReverb(fopAcM_GetRoomNo(this)));
        if (fopAcM_GetParam(this) != Mode_Shot) {
            mDoAud_seStart(JA_SE_LK_HS_WIND_UP, &link->current.pos, 0, dComIfGp_getReverb(fopAcM_GetRoomNo(this)));
        }
    }
    
    if (mCurrProcFunc != NULL) {
        (this->*mCurrProcFunc)();
    }
    
    eyePos = attention_info.position = current.pos;
    cXyz sp3C;
    sp3C = current.pos - link->getHookshotRootPos();
    mChainCnt = sp3C.abs() / 7.0f;
    
    if (fopAcM_GetParam(this) != Mode_Pull || mChainCnt > 18) {
        shape_angle.x = cM_atan2s(-sp3C.y, sp3C.absXZ());
        shape_angle.y = cM_atan2s(sp3C.x, sp3C.z);
    } else {
        shape_angle.x = link->shape_angle.x;
        shape_angle.y = link->shape_angle.y;
    }
    
    if (fopAcM_GetParam(this) != Mode_Wait && !m2A0) {
        mDoMtx_stack_c::transS(current.pos);
        mDoMtx_stack_c::ZXYrotM(shape_angle.x, shape_angle.y, 0);
        mDoMtx_stack_c::YrotM(-0x4000);
        MTXCopy(mDoMtx_stack_c::get(), mMtx);
    } else {
        m2A0 = false;
    }
    
    int roomNo = dComIfGp_roomControl_getStayNo();
    tevStr.room_no = roomNo;
    mStts.SetRoomId(roomNo);
    current.roomNo = roomNo;
    
    if (fopAcM_GetParam(this) != Mode_Wait) {
        m2A1 = link->setItemWaterEffect(this, m2A1, 0);
    }
    
    if (fopAcM_GetParam(this) == Mode_Shot) {
        speedF = current.pos.abs(old.pos);
    } else if (fopAcM_GetParam(this) == Mode_Return || fopAcM_GetParam(this) == Mode_Pull) {
        speedF = -current.pos.abs(old.pos);
    } else {
        speedF = 0.0f;
    }
    
    return TRUE;
}

/* 800F2B54-800F2B74       .text daHookshot_Execute__FP12daHookshot_c */
static BOOL daHookshot_Execute(daHookshot_c* i_this) {
    return i_this->execute();
}

/* 800F2B74-800F2B7C       .text daHookshot_IsDelete__FP12daHookshot_c */
static BOOL daHookshot_IsDelete(daHookshot_c* i_this) {
    UNUSED(i_this);
    return TRUE;
}

/* 800F2B7C-800F2BF0       .text hookshot_delete__12daHookshot_cFv */
BOOL daHookshot_c::hookshot_delete() {
    if (mCarryActorID != fpcM_ERROR_PROCESS_ID_e) {
        fopAc_ac_c* carry_actor = ::ww::fopAcM_SearchByID(mCarryActorID);
        if (carry_actor && fopAcM_CheckStatus(carry_actor, fopAcStts_HOOK_CARRY_e)) {
            fopAcM_cancelHookCarryNow(carry_actor);
            mCarryActorID = fpcM_ERROR_PROCESS_ID_e;
        }
    }
    return TRUE;
}

/* 800F2BF0-800F2C14       .text daHookshot_Delete__FP12daHookshot_c */
static BOOL daHookshot_Delete(daHookshot_c* i_this) {
    i_this->hookshot_delete();
    return TRUE;
}

static dCcD_SrcCps l_at_cps_src = {
    // dCcD_SrcGObjInf
    {
        /* Flags             */ 0,
        /* SrcObjAt  Type    */ ::AT_TYPE_HOOKSHOT /* [zeldamix] TP's Clawshot type */,
        /* SrcObjAt  Atp     */ 0 /* [zeldamix] TP's Clawshot power */,
        /* SrcObjAt  SPrm    */ cCcD_AtSPrm_Set_e | cCcD_AtSPrm_VsEnemy_e | ZM_TP_AT_VS_OTHER,
        /* SrcObjTg  Type    */ 0,
        /* SrcObjTg  SPrm    */ 0,
        /* SrcObjCo  SPrm    */ 0,
        /* SrcGObjAt Se      */ dCcG_SE_HOOKSHOT,
        /* SrcGObjAt HitMark */ 0,
        /* SrcGObjAt Spl     */ 0,
        /* SrcGObjAt Mtrl    */ 0,
        /* SrcGObjAt SPrm    */ 0,
        /* SrcGObjTg Se      */ 0,
        /* SrcGObjTg HitMark */ 0,
        /* SrcGObjTg Spl     */ 0,
        /* SrcGObjTg Mtrl    */ 0,
        /* SrcGObjTg SPrm    */ 0,
        /* SrcGObjCo SPrm    */ 0,
    },
    // cM3dGCpsS
    {{
        /* Start  */ {0.0f, 0.0f, 0.0f},
        /* End    */ {0.0f, 0.0f, 0.0f},
        /* Radius */ 5.0f,
    }},
};

/* 800F2C14-800F2CC8       .text create__12daHookshot_cFv */
cPhs_State daHookshot_c::create() {
    fopAcM_ct(this, daHookshot_c);
    
    mShape.setUserArea(reinterpret_cast<uintptr_t>(this));
    mLinChk.ClrSttsRoofOff();
    procWait_init(FALSE);
    gravity = -5.0f;
    
    mStts.Init(10, 0xFF, this);
    mSightCps.Set(l_at_cps_src);
    mSightCps.SetStts(&mStts);
    
    int roomNo = dComIfGp_roomControl_getStayNo();
    tevStr.room_no = roomNo;
    mStts.SetRoomId(roomNo);
    current.roomNo = roomNo;
    
    return cPhs_COMPLEATE_e;
}

/* 800F3134-800F3154       .text daHookshot_Create__FP10fopAc_ac_c */
static cPhs_State daHookshot_Create(fopAc_ac_c* i_actor) {
    return reinterpret_cast<daHookshot_c*>(i_actor)->create();
}

static actor_method_class l_daHookshot_Method = {
    (process_method_func)daHookshot_Create,
    (process_method_func)daHookshot_Delete,
    (process_method_func)daHookshot_Execute,
    (process_method_func)daHookshot_IsDelete,
    (process_method_func)daHookshot_Draw,
};

actor_process_profile_definition g_profile_HOOKSHOT = {
    /* Layer ID     */ fpcLy_CURRENT_e,
    /* List ID      */ 0x0006,
    /* List Prio    */ fpcPi_CURRENT_e,
    /* Proc Name    */ fpcNm_HOOKSHOT_e,
    /* Proc SubMtd  */ &g_fpcLf_Method.base,
    /* Size         */ sizeof(daHookshot_c),
    /* Size Other   */ 0,
    /* Parameters   */ 0,
    /* Leaf SubMtd  */ &g_fopAc_Method.base,
    /* Draw Prio    */ fpcDwPi_HOOKSHOT_e,
    /* Actor SubMtd */ &l_daHookshot_Method,
    /* Status       */ fopAcStts_UNK4000_e | fopAcStts_UNK40000_e,
    /* Group        */ fopAc_ACTOR_e,
    /* Cull Type    */ fopAc_CULLBOX_CUSTOM_e,
};
