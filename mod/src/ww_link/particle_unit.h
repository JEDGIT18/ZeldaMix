// Wind Waker's particles (ww_link/particle_unit.cc, WW's JParticle in its own
// translation unit): what WW Link's body code and the hooks call.
#ifndef ZELDAMIX_WW_LINK_PARTICLE_UNIT_H_
#define ZELDAMIX_WW_LINK_PARTICLE_UNIT_H_

struct cXyz;

namespace zm {

// WW's particles (load once, each frame, draw, before the body goes).
bool WwParticlesInit();
void WwParticlesCalc();  // WW particles, once a frame
void WwParticlesQueue(cXyz sort_pos);
void WwParticlesClear();

}  // namespace zm

#endif  // ZELDAMIX_WW_LINK_PARTICLE_UNIT_H_
