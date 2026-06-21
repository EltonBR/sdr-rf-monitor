#pragma once

namespace dsp {

class Squelch {
public:
  void configure(float levelDb, int attackFrames, int releaseFrames, int hangFrames);
  bool update(float channelPowerDb, float audioEnergy);
  bool open() const { return open_; }

private:
  float levelDb_ = -55.0f;
  int attackFrames_ = 2;
  int releaseFrames_ = 8;
  int hangFrames_ = 80;
  int attack_ = 0;
  int release_ = 0;
  int hang_ = 0;
  bool open_ = false;
};

} // namespace dsp
