#include "dsp/Squelch.hpp"

#include <algorithm>

namespace dsp {

void Squelch::configure(float levelDb, int attackFrames, int releaseFrames, int hangFrames) {
  levelDb_ = levelDb;
  attackFrames_ = std::max(1, attackFrames);
  releaseFrames_ = std::max(1, releaseFrames);
  hangFrames_ = std::max(1, hangFrames);
}

bool Squelch::update(float channelPowerDb, float audioEnergy) {
  const bool active = channelPowerDb > levelDb_ || audioEnergy > 0.01f;
  if (active) {
    attack_++;
    release_ = 0;
    hang_ = hangFrames_;
    if (attack_ >= attackFrames_) {
      open_ = true;
    }
  } else {
    attack_ = 0;
    if (hang_ > 0) {
      --hang_;
    } else if (++release_ >= releaseFrames_) {
      open_ = false;
    }
  }
  return open_;
}

} // namespace dsp
