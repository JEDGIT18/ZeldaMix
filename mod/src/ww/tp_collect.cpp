// Switch Link button in TP's Collection screen (d_menu_collect.cpp; design:
// memory zeldamix-link-switch, swap logic: ww/compat/ww_linkswitch.inc).
//
// The button is TP's own Save button drawn a second time: a pane (ZmButton) in
// TP's button row (sa_op_n) with Save's bounds borrows Save's children (its
// window picture and its three text layers) while it draws - they are moved
// under it in its drawSelf, drawn by J2DPane::draw's child loop with its
// matrix, scale and alpha, and moved back by a last child (ZmRestore) - with
// its own label. So it looks exactly like TP's buttons. TP's cursor and
// selection frame treat it as one of them: it sits in TP's cursor grid at (2,
// 5), which TP leaves empty (its CPaneMgr in mpSelPm[2][5]; TP's getItemTag
// can't be hooked, so its selection scale is set here), between Save (0, 5) and
// Options (1, 5) (cursorMove hook: left / right go Save - Switch Link -
// Options; down from the grid lands on Save / Options as in TP).
//
// A on it: when the swap is allowed (Link stands on the ground,
// ww_linkswitch.inc) it is picked / unpicked (TP's equip sound; picked = gold
// label, its description says the swap comes at menu close); the swap happens
// once the menu closes, instantly (the menu's fade-out covers it). Otherwise
// the button is dimmed and A plays TP's "can't" sound (Z2SE_SYS_ERROR, as TP's
// map / ring menus). Pad only: Dusklight's mouse pointer (dusk::menu_pointer,
// TP's grid via getItemTag) isn't exported to mods, so the mouse doesn't reach
// it.
//
// Lab tuning file (ZM_DEV_LANTERN_FILE) line LSBTN=spread,dim,picked[,label] -
// Save / Options moved out by `spread` layout units each (default kSpread),
// dimmed alpha (0-255) when greyed, picked look (0 / 1 gold), the label text
// (look options; read when the menu opens).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/d_menu_collect.h"
#include "d/d_menu_window.h"
#include "d/actor/d_a_alink.h"
#include "d/d_lib.h"
#include "d/d_meter2_info.h"
#include "d/d_pane_class.h"
#include "d/d_select_cursor.h"
#include "d/d_meter_HIO.h"
#include "JSystem/J2DGraph/J2DPane.h"
#include "JSystem/J2DGraph/J2DScreen.h"
#include "JSystem/J2DGraph/J2DTextBox.h"
#include "JSystem/JKernel/JKRHeap.h"
#include "Z2AudioLib/Z2AudioMgr.h"
#include "m_Do/m_Do_audio.h"
#include "m_Do/m_Do_graphic.h"

DEFINE_HOOK(&dMenu_Collect2D_c::screenSet, CollectScreenSet);
DEFINE_HOOK(&dMenu_Collect2D_c::cursorPosSet, CollectCursorPosSet);
DEFINE_HOOK(&dMenu_Collect2D_c::cursorMove, CollectCursorMove);
DEFINE_HOOK(&dMenu_Collect2D_c::setItemNameString, CollectSetItemName);
DEFINE_HOOK(&dMenu_Collect2D_c::wait_proc, CollectWaitProc);
DEFINE_HOOK(&dMenu_Collect2D_c::_draw, CollectDraw);
DEFINE_HOOK(&dMenu_Collect2D_c::_delete, CollectDelete);
DEFINE_HOOK_SYMBOL("daAlink_c::statusWindowExecute",
                   void(daAlink_c*, const cXyz*, s16), AlinkStatusExecute);
DEFINE_HOOK_SYMBOL("daAlink_c::statusWindowDraw", void(daAlink_c*),
                   AlinkStatusDraw);
DEFINE_HOOK_SYMBOL("daAlink_c::resetStatusWindow", void(daAlink_c*),
                   AlinkStatusReset);

namespace zm {
// Switch Link's state: a swap is allowed now (Link stands on the ground); a
// swap is picked for the menu's close, and picking / unpicking it; TP Link
// plays this save file.
bool link_switch_allowed();  // ww_linkswitch.inc
bool link_switch_pending();
void link_switch_set_pending(bool on);
bool link_tp_mode();
// ww_linkswitch.inc: WW Link in the preview
bool link_preview_execute(daAlink_c* a, const cXyz* pos, s16 angle);
bool link_preview_draw(daAlink_c* a);
void link_preview_end();
bool ww_link_shown();  // hooks.cpp

namespace {
// The button pane's tag (also its cursor pane's, mpSelPm[kX][kY]).
constexpr u64 kTag = MULTI_CHAR('zm_swl_n');
constexpr int kX = 2, kY = 5;  // its place in TP's cursor grid (empty in TP)
// (TP: 258 between Save and Options, 161 wide: 172 apart leaves 11)
constexpr f32 kSpread = 43.0f;

// The button's look: the LSBTN line's values, in its order.
struct Look {
  f32 spread = kSpread;
  int dim = 110;  // greyed: Save's look at alpha 110 (main's pick G1)
  // picked look: 1 = gold label (main's pick P1), 0 = only its description says
  // it
  int picked = 1;
  std::string label = "Switch Link";
};
// The look in use (defaults, or the tuning file's line).
Look g_look;

// dev: the live tuning file's LSBTN line (re-read when a menu opens)
void read_look() {
  const char* path = std::getenv("ZM_DEV_LANTERN_FILE");
  if (!path) {
    return;
  }
  FILE* f = std::fopen(path, "r");
  if (!f) {
    return;
  }
  char line[256];
  while (std::fgets(line, sizeof(line), f)) {
    if (std::strncmp(line, "LSBTN=", 6) != 0) {
      continue;
    }
    f32 spread = g_look.spread;
    int dim = g_look.dim, picked = g_look.picked;
    char label[64] = {};
    const int n = std::sscanf(line + 6, "%f,%d,%d,%63[^\r\n]", &spread, &dim,
                              &picked, label);
    if (n >= 1) {
      g_look.spread = spread;
    }
    if (n >= 2) {
      g_look.dim = dim;
    }
    if (n >= 3) {
      g_look.picked = picked;
    }
    if (n >= 4) {
      g_look.label = label;
    }
    ::zm::dev("collect: LSBTN spread {} dim {} picked {} label '{}'",
              g_look.spread, g_look.dim, g_look.picked, g_look.label);
  }
  std::fclose(f);
}

// Copies src into a text box's buffer, cut to fit.
void copy_text(TEXT_SPAN dst, const char* src) {
  if (dst.buffer == nullptr || dst.size == 0) {
    return;
  }
  std::strncpy(dst.buffer, src, dst.size - 1);
  dst.buffer[dst.size - 1] = 0;
}

// Multiplies the alpha of p and every pane under it by k; each old alpha is
// appended to `keep`, to be put back.
void set_alpha_tree(J2DPane* p, std::vector<std::pair<J2DPane*, u8>>* keep,
                    f32 k) {
  keep->push_back({p, p->getAlpha()});
  p->setAlpha(static_cast<u8>(p->getAlpha() * k));
  for (JSUTreeIterator<J2DPane> it(p->getFirstChild()); it != p->getEndChild();
       ++it) {
    set_alpha_tree(it.getObject(), keep, k);
  }
}

class ZmButton;
ZmButton* g_button = nullptr;  // (the open Collection screen's)
// TP's cursor frame to be put on the button again (its box placed)
bool g_cursorAgain = false;

// The button's last child: when it draws, Save's children have drawn under the
// button and go back to Save (ZmButton::restore).
class ZmRestore : public J2DPane {
 public:
  explicit ZmRestore(const JGeometry::TBox2<f32>& box)
      : J2DPane(MULTI_CHAR('zm_swl_r'), box) {}
  void drawSelf(f32, f32, Mtx*) override;
  void drawSelf(f32, f32) override {}
};

// The Switch Link button: a pane in TP's button row that draws Save's children
// with its own label and look (see the file comment). Made in TP's heap by
// on_screen_set; deleted with TP's screen.
class ZmButton : public J2DPane {
 public:
  ZmButton(J2DPane* src, const JGeometry::TBox2<f32>& box)
      : J2DPane(kTag, box), src_(src) {}
  // Save's children under this pane while it draws, with this button's label
  // and look
  void drawSelf(f32, f32, Mtx*) override {
    restore();  // (a draw that never reached the restorer)
    if (src_ == nullptr || restore_ == nullptr) {
      return;
    }
    if (!box_set_) {
      // its box (TP's cursor frame, the clip) where its drawing is: Save's
      // global box moved as far as this pane's translation is from Save's (J2D
      // draws the children from the translations; the box came out offset by
      // the layout's set-up); from the second frame on (the menu fades in)
      box_set_ = true;
      const auto& sg = src_->getGlbBounds();
      const auto& mg = getGlbBounds();
      const f32 dx =
                    sg.i.x + (getTranslateX() - src_->getTranslateX()) - mg.i.x,
                dy =
                    sg.i.y + (getTranslateY() - src_->getTranslateY()) - mg.i.y;
      mBounds.addPos(JGeometry::TVec2<f32>(dx, dy));
      restore_->mBounds = mBounds;
      g_cursorAgain = true;
      ::zm::dev("collect: Switch Link box moved ({:+.0f}, {:+.0f})", dx, dy);
    }
    for (JSUTreeIterator<J2DPane> it(src_->getFirstChild());
         it != src_->getEndChild(); ++it) {
      moved_.push_back(it.getObject());
    }
    for (J2DPane* c : moved_) {
      insertChild(restore_, c);
    }
    for (u64 t :
         {MULTI_CHAR('f_sav_0'), MULTI_CHAR('f_sav_1'), MULTI_CHAR('f_sav_2'),
          MULTI_CHAR('sav_0'), MULTI_CHAR('sav_1'), MULTI_CHAR('sav_2')}) {
      J2DTextBox* tb = static_cast<J2DTextBox*>(search(t));
      if (tb == nullptr) {
        continue;
      }
      TEXT_SPAN s = tb->getStringPtr();
      texts_.push_back({tb, std::string(s.buffer ? s.buffer : ""),
                        tb->getCharColor(), tb->getGradColor()});
      copy_text(s, g_look.label.c_str());
      if (g_look.picked != 0 && link_switch_pending() &&
          t != MULTI_CHAR('f_sav_2') && t != MULTI_CHAR('sav_2')) {
        // gold while picked (shadow layer _2 kept)
        tb->setCharColor(JUtility::TColor(255, 230, 120, 255));
        tb->setGradColor(JUtility::TColor(220, 170, 40, 255));
      }
    }
    if (!link_switch_allowed()) {  // greyed: dimmed
      for (J2DPane* c : moved_) {
        set_alpha_tree(c, &alphas_, static_cast<f32>(g_look.dim) / 255.0f);
      }
    }
    // narrow windows (taller than 4:3): TP's layout narrows there and its text
    // keeps its width; its own short labels still fit their plates, the longer
    // "Switch Link" ran over Options (critic round 1): the label narrowed with
    // the plates once their room is short (3/4 of the squeeze, from 4:3 down)
    const f32 squeeze = mDoGph_gInf_c::getAspect() / (4.0f / 3.0f);
    if (squeeze < 0.75f) {
      for (J2DPane* c : moved_) {
        if (c->mInfoTag != MULTI_CHAR('sa_tex_n')) {
          continue;
        }
        text_scale_ = {c, c->getScaleX()};
        c->scale(c->getScaleX() * squeeze / 0.75f, c->getScaleY());
      }
    }
    grafted_ = true;
  }
  void drawSelf(f32, f32) override {}
  // Save's children back home (ZmRestore, the last child, after they drew)
  void restore() {
    if (!grafted_) {
      return;
    }
    for (auto& a : alphas_) {
      a.first->setAlpha(a.second);
    }
    if (text_scale_.first != nullptr) {
      text_scale_.first->scale(text_scale_.second,
                               text_scale_.first->getScaleY());
      text_scale_ = {nullptr, 1.0f};
    }
    for (auto& t : texts_) {
      copy_text(t.tb->getStringPtr(), t.text.c_str());
      t.tb->setCharColor(t.c0);
      t.tb->setGradColor(t.c1);
    }
    for (J2DPane* c : moved_) {
      src_->appendChild(c);
    }
    alphas_.clear();
    texts_.clear();
    moved_.clear();
    grafted_ = false;
  }
  // TP's Save button, whose children it borrows.
  J2DPane* src_;
  // Its box was moved to where its drawing is (first drawSelf).
  bool box_set_ = false;
  ZmRestore* restore_ = nullptr;
  // Save's children are under this pane now.
  bool grafted_ = false;
  // Save's children, in their order, while they are under this pane.
  std::vector<J2DPane*> moved_;
  // A Save label given this button's text: what to put back.
  struct Text {
    J2DTextBox* tb;
    std::string text;
    JUtility::TColor c0, c1;
  };
  std::vector<Text> texts_;
  // Alphas changed to dim it (greyed), to be put back.
  std::vector<std::pair<J2DPane*, u8>> alphas_;
  // (the label's plate text narrowed: narrow windows)
  std::pair<J2DPane*, f32> text_scale_{nullptr, 1.0f};
};

void ZmRestore::drawSelf(f32, f32, Mtx*) {
  if (ZmButton* b = static_cast<ZmButton*>(getParentPane())) {
    b->restore();
  }
}

// Whether TP's cursor is on the button's grid place.
bool on_button(dMenu_Collect2D_c* c) {
  return c->mCursorX == kX && c->mCursorY == kY;
}

// The button's selection scale (defined below).
void scale_button(dMenu_Collect2D_c* c);

// Before TP's screenSet makes its cursor panes: the button, Save / Options
// moved out
void on_screen_set(ModContext*, void* args, void*, void*) {
  dMenu_Collect2D_c* c = mods::arg<dMenu_Collect2D_c*>(args, 0);
  read_look();
  J2DPane* row = c->mpScreen->search(MULTI_CHAR('sa_op_n'));
  J2DPane* save = c->mpScreen->search(MULTI_CHAR('save_n'));
  J2DPane* opt = c->mpScreen->search(MULTI_CHAR('option_n'));
  g_button = nullptr;
  const bool was_on_button = dMeter2Info_getCollectCursorPosX() == kX &&
                             dMeter2Info_getCollectCursorPosY() == kY;
  if (row && save && opt) {
    // centred between Save and Options, level with them: Save's own box (a J2D
    // box is relative to its pane's translation), at the middle of the two
    // buttons' translations; then Save / Options move out
    const f32 ts = save->getTranslateX(), to = opt->getTranslateX();
    // (its own box; J2DPane::getBounds adds the translation)
    const JGeometry::TBox2<f32> box = save->mBounds;
    // (TP's heap: deleted with TP's screen, its pane tree)
    ZmButton* b = JKR_NEW ZmButton(save, box);
    b->restore_ = JKR_NEW ZmRestore(box);
    b->appendChild(b->restore_);
    // (J2DPane::appendChild moves a new child by the parent's box origin:
    // placed after)
    row->appendChild(b);
    b->restore_->translate(0.0f, 0.0f);
    b->translate(0.5f * (ts + to), save->getTranslateY());
    save->translate(ts - g_look.spread, save->getTranslateY());
    opt->translate(to + g_look.spread, opt->getTranslateY());
    ::zm::dev(
        "collect: Switch Link button at {:.0f} (Save {:.0f}, Options {:.0f}), {}",
        0.5f * (ts + to), ts - g_look.spread, to + g_look.spread,
        link_switch_allowed() ? "allowed" : "greyed");
    g_button = b;
  }
  CollectScreenSet::g_orig(c);
  // its place in TP's cursor grid: TP's cursor and selection frame go to
  // mpSelPm[x][y] (TP's _delete frees it)
  if (g_button != nullptr && c->mpSelPm[kX][kY] == nullptr) {
    c->mpSelPm[kX][kY] = JKR_NEW CPaneMgr(c->mpScreen, kTag, 0, nullptr);
    // closed on it: opens on it again, as TP's own places (TP reset it to its
    // first)
    if (was_on_button) {
      c->mCursorX = kX;
      c->mCursorY = kY;
      c->field_0x259 = kX;
      c->field_0x25a = kY;
      c->setItemNameString(kX, kY);
      g_cursorAgain = true;  // (its frame once its box is placed: first draw)
    }
    scale_button(c);
  }
}

// TP's cursor panes scale with the selection; the button too (TP's grid lookup
// getItemTag doesn't know it)
void scale_button(dMenu_Collect2D_c* c) {
  if (g_button == nullptr) {
    return;
  }
  const f32 k = on_button(c)
                    ? g_drawHIO.mCollectScreen.mSelectSaveOptionScale
                    : g_drawHIO.mCollectScreen.mUnselectSaveOptionScale;
  g_button->scale(k, k);
}

// After TP's cursorPosSet: the button's selection scale as well.
void on_cursor_pos_set(ModContext*, void* args, void*, void*) {
  dMenu_Collect2D_c* c = mods::arg<dMenu_Collect2D_c*>(args, 0);
  CollectCursorPosSet::g_orig(c);
  scale_button(c);
}

// TP's row 5 goes Save (0) <-> Options (1); with the button: Save - Switch Link
// - Options
void on_cursor_move(ModContext*, void* args, void*, void*) {
  dMenu_Collect2D_c* c = mods::arg<dMenu_Collect2D_c*>(args, 0);
  const u8 ox = c->mCursorX, oy = c->mCursorY;
  // (TP's left / right repeat timer: set when a left / right fires)
  const s16 x_wait = c->mpStick->field_0x0e;
  CollectCursorMove::g_orig(c);
  const s16 x_wait_now = c->mpStick->field_0x0e;
  const bool fired =
      x_wait_now > 0 && x_wait <= 1 && (x_wait_now != x_wait || x_wait == 0);
  if (c->mCursorX != ox || c->mCursorY != oy) {
    ::zm::dev("collect: cursor ({}, {}) -> ({}, {})", ox, oy, c->mCursorX,
              c->mCursorY);
  }
  if (g_button == nullptr || oy != kY || c->mCursorY != kY) {
    return;
  }
  const bool right =
      fired && (c->mpStick->mDirectionTrig & STControl::TRIG_RIGHT) != 0;
  u8 nx = c->mCursorX;
  if (ox == 0 && nx == 1) {
    nx = kX;  // Save -> right
  } else if (ox == 1 && nx == 0) {
    nx = kX;  // Options -> left
  } else if (ox == kX && nx == 1) {
    nx = 0;  // (TP's left from x 2 lands on 1)
  } else if (ox == kX && nx == kX && right) {
    nx = 1;  // (TP's right from x 2 finds nothing)
  }
  if (nx == c->mCursorX) {
    return;
  }
  // (then TP's cursorMove played its cursor sound already)
  const bool tp_moved = c->mCursorX != ox;
  ::zm::dev("collect: cursor row 5 -> {} (Switch Link order){}", nx,
            tp_moved ? "" : ", cursor sound");
  c->mCursorX = nx;
  c->field_0x259 = ox;
  c->field_0x25a = oy;
  if (!tp_moved) {
    Z2GetAudioMgr()->seStart(Z2SE_SY_CURSOR_OPTION, nullptr, 0, 0, 1.0f, 1.0f,
                             -1.0f, -1.0f, 0);
  }
  c->cursorPosSet();
  c->setItemNameString(c->mCursorX, c->mCursorY);
}

// Writes s into the screen's item name text boxes.
void name_text(dMenu_Collect2D_c* c, const char* s) {
  for (u64 t :
       {MULTI_CHAR('item_n00'), MULTI_CHAR('item_n01'), MULTI_CHAR('item_n02'),
        MULTI_CHAR('item_n03'), MULTI_CHAR('item_n04'), MULTI_CHAR('item_n05'),
        MULTI_CHAR('item_n06'), MULTI_CHAR('item_n07')}) {
    if (J2DTextBox* tb = static_cast<J2DTextBox*>(c->mpScreen->search(t))) {
      copy_text(tb->getStringPtr(), s);
    }
  }
}

// After TP's setItemNameString: on the button's place, its label is the name.
void on_set_item_name(ModContext*, void* args, void*, void*) {
  dMenu_Collect2D_c* c = mods::arg<dMenu_Collect2D_c*>(args, 0);
  const u8 x = mods::arg<u8>(args, 1), y = mods::arg<u8>(args, 2);
  CollectSetItemName::g_orig(c, x, y);
  if (x == kX && y == kY && g_button != nullptr) {
    c->mItemNameString = 0;
    name_text(c, g_look.label.c_str());
  }
}

// A on the button: picked / unpicked when allowed, TP's "can't" sound when
// greyed
void press(dMenu_Collect2D_c* c) {
  if (!link_switch_allowed()) {
    Z2GetAudioMgr()->seStart(Z2SE_SYS_ERROR, nullptr, 0, 0, 1.0f, 1.0f, -1.0f,
                             -1.0f, 0);
    ::zm::dev("collect: Switch Link greyed (can't)");
    return;
  }
  link_switch_set_pending(!link_switch_pending());
  mDoAud_seStart(Z2SE_SY_ITEM_SET_X, nullptr, 0, 0);
  dMeter2Info_set2DVibration();
  c->setItemNameString(c->mCursorX, c->mCursorY);
}

// Around TP's wait_proc (the menu's idle frames): A on the button presses it,
// TP's cursor frame goes onto it once its box is placed, and its A label.
void on_wait_proc(ModContext*, void* args, void*, void*) {
  dMenu_Collect2D_c* c = mods::arg<dMenu_Collect2D_c*>(args, 0);
  const bool mine = g_button != nullptr && on_button(c);
  const bool a = mine && dMw_A_TRIGGER();
  // (TP: nothing at (2, 5) on A; the cursor moves otherwise)
  CollectWaitProc::g_orig(c);
  if (g_cursorAgain && g_button != nullptr && g_button->box_set_) {
    g_cursorAgain = false;
    if (on_button(c)) {
      c->cursorPosSet();
    }
  }
  if (a && on_button(c) && c->mProcess == 0) {
    press(c);
  }
  // ("Confirm", as Save / Options)
  if (g_button != nullptr && on_button(c)) {
    c->setAButtonString(link_switch_allowed() ? 0x40C : 0);
  }
}

// The description under the name (TP's f_text / i_text boxes; TP clears them
// when it has no message)
void on_draw(ModContext*, void* args, void*, void*) {
  dMenu_Collect2D_c* c = mods::arg<dMenu_Collect2D_c*>(args, 0);
  if (g_button != nullptr && on_button(c) && c->mProcess == 0) {
    const char* desc;
    if (!link_switch_allowed()) {
      desc = "You can switch Link only while\nstanding on the ground.";
    } else if (link_switch_pending()) {
      desc =
          link_tp_mode()
              ? "Link will switch to Wind Waker Link\nwhen you close this menu."
              : "Link will switch to Twilight Princess Link\nwhen you close this menu.";
    } else {
      desc = link_tp_mode() ? "Play as Wind Waker Link."
                            : "Play as Twilight Princess Link.";
    }
    // narrow windows (see ZmButton): TP's text box narrows, its text doesn't -
    // shorter lines there
    std::string text = desc;
    if (mDoGph_gInf_c::getAspect() / (4.0f / 3.0f) < 0.75f) {
      for (char& ch : text) {
        if (ch == '\n') {
          ch = ' ';
        }
      }
      size_t line_start = 0, last_space = std::string::npos;
      for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == ' ') {
          last_space = i;
        }
        if (i - line_start >= 22 && last_space != std::string::npos &&
            last_space > line_start) {
          text[last_space] = '\n';
          line_start = last_space + 1;
          last_space = std::string::npos;
        }
      }
    }
    for (u64 t : {MULTI_CHAR('f_text0'), MULTI_CHAR('f_text1'),
                  MULTI_CHAR('i_text0'), MULTI_CHAR('i_text1')}) {
      if (J2DTextBox* tb = static_cast<J2DTextBox*>(c->mpScreen->search(t))) {
        copy_text(tb->getStringPtr(), text.c_str());
      }
    }
  }
  CollectDraw::g_orig(c);
  // (TP's screen drew: Save's children back, in case the restorer didn't draw)
  if (g_button != nullptr) {
    g_button->restore();
  }
}
// The screen (and the button in its pane tree) goes with the menu
void on_delete(ModContext*, void* args, void*, void*) {
  dMenu_Collect2D_c* c = mods::arg<dMenu_Collect2D_c*>(args, 0);
  if (g_button != nullptr) {
    g_button->restore();
  }
  g_button = nullptr;
  CollectDelete::g_orig(c);
}

// The Collection screen's preview of Link (dMenu_Collect3D_c ->
// daAlink_c::statusWindow*): TP's own for TP Link; WW Link posed and drawn in
// its place while he is the active Link (ww_linkswitch.inc). TP's execute still
// runs (its clothes / shield reloads and equip timers for TP Link's model);
// only its draw is replaced.
void on_status_execute(ModContext*, void* args, void*, void*) {
  daAlink_c* a = mods::arg<daAlink_c*>(args, 0);
  const cXyz* pos = mods::arg<const cXyz*>(args, 1);
  const s16 angle = mods::arg<s16>(args, 2);
  AlinkStatusExecute::g_orig(a, pos, angle);
  link_preview_execute(a, pos, angle);
}

// TP's preview draw, unless WW Link is drawn in it.
void on_status_draw(ModContext*, void* args, void*, void*) {
  daAlink_c* a = mods::arg<daAlink_c*>(args, 0);
  if (!link_preview_draw(a)) {
    AlinkStatusDraw::g_orig(a);
  }
}

// The preview ends (TP's resetStatusWindow): WW Link's body back as it was.
void on_status_reset(ModContext*, void* args, void*, void*) {
  daAlink_c* a = mods::arg<daAlink_c*>(args, 0);
  link_preview_end();
  // TP's reset places the hidden TP Link's gear (setItemMatrix(0)): his sword
  // is not drawn, so his shield goes on his back, which puts a burning wooden
  // shield out and hides its flames (clearWoodShieldBurnEffect). While WW Link
  // plays, his own shield decides (ww_tpshield.inc, his next frame): no burn
  // timer for TP's reset to see, then back as it was
  const u8 burn = (!link_tp_mode() && ww_link_shown() && !a->checkWolf())
                      ? a->field_0x2fcb
                      : 0;
  if (burn != 0) {
    a->field_0x2fcb = 0;
  }
  AlinkStatusReset::g_orig(a);
  if (burn != 0) {
    a->field_0x2fcb = burn;
    ::zm::dev("shield: menu closed, WW Link's shield burns on (timer {})",
              static_cast<int>(burn));
  }
}
}  // namespace

// Installs the Collection screen hooks. Always MOD_OK: a hook that fails is
// only logged to dev.log, and the mod loads without it.
ModResult install_collect_hooks(ModError* error) {
  (void)error;
  struct {
    const char* name;
    ModResult r;
  } res[] = {
      {"screenSet", mods::hook::replace<CollectScreenSet>(on_screen_set)},
      {"cursorPosSet",
       mods::hook::replace<CollectCursorPosSet>(on_cursor_pos_set)},
      {"cursorMove", mods::hook::replace<CollectCursorMove>(on_cursor_move)},
      {"setItemNameString",
       mods::hook::replace<CollectSetItemName>(on_set_item_name)},
      {"wait_proc", mods::hook::replace<CollectWaitProc>(on_wait_proc)},
      {"_draw", mods::hook::replace<CollectDraw>(on_draw)},
      {"_delete", mods::hook::replace<CollectDelete>(on_delete)},
      {"daAlink_c::statusWindowExecute",
       mods::hook::replace<AlinkStatusExecute>(on_status_execute)},
      {"daAlink_c::statusWindowDraw",
       mods::hook::replace<AlinkStatusDraw>(on_status_draw)},
      {"daAlink_c::resetStatusWindow",
       mods::hook::replace<AlinkStatusReset>(on_status_reset)},
  };
  for (auto& r : res) {
    if (r.r != MOD_OK) {
      ::zm::dev("collect: could not hook dMenu_Collect2D_c::{}", r.name);
    }
  }
  return MOD_OK;
}

}  // namespace zm
