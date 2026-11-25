// Wind Waker's particles (ww/particle_tu.cpp, WW's JParticle in its own
// translation unit): what WW Link's body code and the hooks call.
#ifndef ZELDAMIX_WW_PARTICLE_TU_H_
#define ZELDAMIX_WW_PARTICLE_TU_H_

struct cXyz;

namespace zm {

// WW's particles (load once, each frame, draw, before the body goes).
bool ww_particles_init();
void ww_particles_calc();  // WW particles, once a frame
void ww_particles_queue(cXyz sort_pos);
void ww_particles_clear();

}  // namespace zm

#endif  // ZELDAMIX_WW_PARTICLE_TU_H_
