// HD Wind Waker Link's model inside Twilight Princess: loads the converted J3D
// files from the mod's data folder into a private JKR heap, poses them, and
// draws them in daAlink_c's place.
#ifndef ZELDAMIX_LINK_HD_LINK_H_
#define ZELDAMIX_LINK_HD_LINK_H_

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "mods/api.h"

class daAlink_c;
struct cXyz;
class J3DAnmTransform;
class J3DLightObj;
class J3DMaterial;
class J3DModel;
class J3DModelData;
class JKRExpHeap;
class mDoExt_bckAnm;

namespace zm {

// HD Link's cl model and his animations, in a heap of their own, and how he is
// lit by TP's lights. One instance: g_hd_link.
class HdLink {
 public:
  HdLink();
  ~HdLink();

  // dir: the converted cache (models/, anims/). Returns false with a reason on
  // failure.
  bool load(const std::string& dir, std::string& error);
  // Destroys his heap and everything in it (models, animations, files).
  void unload();
  bool loaded() const { return cl_ != nullptr; }

  // Plays one of his animations by its Wind Waker name ("waits", "walk",
  // "dash", ...).
  // False if he is not loaded or it does not load; `morf` is not used.
  bool play(const std::string& anim, float rate, bool loop, float morf);
  // Stage-1 driver until tww's player code runs him: picks wait/walk/run from
  // TP Link's speed.
  void choose_anim_from(daAlink_c* link);
  // Poses the model at Link's position and advances the animation (after
  // daAlink_c::execute).
  void calc(daAlink_c* link);
  // Draws him (replaces daAlink_c::draw).
  void draw(daAlink_c* link);
  // The light his materials use as GX light 1 (draw_model)
  const J3DLightObj* toon_light() const { return toon_light_.get(); }
  // TP's lights 2..7 as set for him (draw_model), loaded by each of his
  // material packets
  J3DLightObj* own_light(int k) const;
  // TP's light type for draw_model (g_env_light.settingTevStruct): 10 = the
  // player in the world, 12 = the Collection screen's preview
  // (daAlink_c::statusWindowDraw)
  void set_light_type(int type) { light_type_ = type; }
  // Draws a model built on this model data (WW Link's own body instance), lit
  // like draw(). update: recalculate the model's matrices first (else draw the
  // ones already set). lit: TP's lighting setup (it also writes each material's
  // TEV color 0 / konst 0, so unlit effect models skip it). only_material: draw
  // only that material's shapes (first-person views that show only his sleeves)
  // (one name or a comma-separated list; applies only when update is false).
  void draw_model(daAlink_c* link, J3DModel* model, bool update = true,
                  bool lit = true, const char* only_material = nullptr);

  // cl's model data, set up for TP (eye lift callbacks, base eye variants);
  // shared with tww's body.
  J3DModelData* model_data() const { return cl_data_; }
  // HD Link's heap; WW Link's other resources live in a child of it (see
  // ww/resources.cpp).
  JKRExpHeap* heap() const { return heap_; }

  // His cl model; null until loaded.
  J3DModel* model() const { return cl_; }
  // Returns the animation anims/<name>.bck, loaded into his heap on first use;
  // null if it does not load (remembered: not tried again) or he is not loaded.
  J3DAnmTransform* anim(const std::string& name);

 private:
  // A file read into his heap; J3D points into it, so it stays until unload.
  struct File {
    uint8_t* data = nullptr;
    size_t size = 0;
  };
  // Reads a whole file into his heap (32-byte aligned) and keeps it in files_;
  // `size` receives its length. Returns null if it cannot be read or does not
  // fit.
  uint8_t* load_file(const std::string& path, size_t& size);

  // His heap, a child of TP's game heap; null while not loaded.
  JKRExpHeap* heap_ = nullptr;
  std::vector<File> files_;
  // The converted cache folder given to load.
  std::string dir_;
  J3DModelData* cl_data_ = nullptr;
  J3DModel* cl_ = nullptr;
  // Animations by name; a null entry: it did not load.
  std::map<std::string, J3DAnmTransform*> anims_;
  // Plays cl's animation (play, calc).
  std::unique_ptr<mDoExt_bckAnm> bck_;
  std::unique_ptr<J3DLightObj> toon_light_;
  // the toon band's light direction (world, eased) from the strongest of TP's
  // lights on him (aim_toon_light)
  void aim_toon_light(daAlink_c* link);
  float toon_dir_[3] = {0.0f, 1.0f, 0.0f};
  // toon_dir_ has been aimed once (the first aim is not eased).
  bool toon_aimed_ = false;
  // The game frame toon_dir_ was last eased in (once per frame).
  unsigned toon_frame_ = 0;
  // TP's lights 2..7 as set for him (own_light).
  std::unique_ptr<J3DLightObj[]> own_lights_;
  // The animation playing; empty: none yet.
  std::string cur_anim_;
  int light_type_ = 10;
};

// The one HD Link: loaded by frame_update (state.cpp), drawn by the daAlink_c
// draw hook (hooks.cpp).
extern HdLink g_hd_link;

// The eye the face overlay lift moves his eyes/brows toward: nullptr = the
// world camera's; the Collection preview sets its own camera's
// (ww_linkswitch.inc) while it calculates his pose
extern const float* g_face_lift_eye;

// TP's lantern light as it reaches WW Link (ww_lantern.inc sets it each frame
// after TP's setLight): TP puts its light at the flame (TP Link holds it at his
// belly, in front); WW Link's smaller lantern hangs by his shin, under his
// face, so his materials take the light from "at" (the flame moved to where TP
// Link's is on his body) while the world keeps it at the flame. on = lit this
// frame; flame = where TP's light is (TP's env light slot 0)
void lantern_light_set(bool on, const float* flame, const float* at);

// dev (ZM_DEV_LIGHTTRACE=1): TP's lights on Link (his tevStr) measured at eye
// (world), every 30 calls
void dev_light_trace(daAlink_c* link, const ::cXyz& eye);
// lab (ZM_DEV_HOUR=h): time of day set once (hd_link.cpp)
void dev_lab_hour();

ModResult install_hd_link_hooks(ModError* error);

}  // namespace zm

#endif  // ZELDAMIX_LINK_HD_LINK_H_
