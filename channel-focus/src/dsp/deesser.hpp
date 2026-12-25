// Suite Channel Focus — de-esser
// SPDX-License-Identifier: GPL-3.0-or-later
//
// High-band split de-esser: a steep high-pass isolates the sibilance band,
// an envelope follower reduces it above the sensitivity threshold, and the
// dry/wet Mix blends the de-essed high band back into the untouched low band.
// Listen monitors the high band post-reduction.
#pragma once

#include <algorithm>
#include <cmath>

#include <hdsp/hdsp.hpp>

#include "controls.hpp"

namespace suite {

class DeEsser {
public:
  void prepare(float sampleRate) noexcept {
    sr_ = sampleRate > 0.0f ? sampleRate : 48000.0f;
    detAttack_ = hdsp::timeCoeff(0.5f, sr_);
    detRelease_ = hdsp::timeCoeff(30.0f, sr_);
    grAttack_ = hdsp::timeCoeff(0.8f, sr_);
    grRelease_ = hdsp::timeCoeff(65.0f, sr_);
    setFilters();
    reset();
  }

  void setControls(const Controls& c) noexcept {
    controls_ = c;
    enabled_ = c.deessIn;
    thresholdDb_ = deessThresholdDb(c.deessSens);
    mix_ = clamp01(c.deessMix);
    listen_ = c.deessListen;
    setFilters();
  }

  // Processes one stereo frame in place. Returns gain reduction in dB.
  float process(float& left, float& right) noexcept {
    if (!enabled_) {
      grDb_ = 0.0f;
      env_ = 0.0f;
      return 0.0f;
    }
    const float highL = hp_[0].process(left);
    const float highR = hp_[1].process(right);
    const float lowL = left - highL;
    const float lowR = right - highR;
    const float peak = std::max(std::fabs(highL), std::fabs(highR));
    const float det = peak > env_ ? detAttack_ : detRelease_;
    env_ = det * env_ + (1.0f - det) * peak;
    const float overDb = std::max(0.0f, hdsp::gainToDb(env_ + 1.0e-12f) -
                                         thresholdDb_);
    const float target = std::min(overDb * 0.8f, 24.0f);
    const float coeff = target > grDb_ ? grAttack_ : grRelease_;
    grDb_ = coeff * grDb_ + (1.0f - coeff) * target;
    if (grDb_ < 1.0e-5f) grDb_ = 0.0f;
    const float gain = hdsp::dbToGain(-grDb_);
    const float wetL = lowL + highL * gain;
    const float wetR = lowR + highR * gain;
    if (listen_) {
      left = highL * gain;
      right = highR * gain;
    } else {
      left = left + mix_ * (wetL - left);
      right = right + mix_ * (wetR - right);
    }
    return grDb_;
  }

  void reset() noexcept {
    hp_[0].reset();
    hp_[1].reset();
    env_ = 0.0f;
    grDb_ = 0.0f;
  }

private:
  void setFilters() noexcept {
    const float hz = deessFreqHz(controls_.deessFreq);
    for (int ch = 0; ch < 2; ++ch) {
      hp_[ch].highPass(hz, 0.7071f, sr_);
    }
  }

  float sr_ = 48000.0f;
  Controls controls_;
  bool enabled_ = false;
  bool listen_ = false;
  float thresholdDb_ = -18.0f;
  float mix_ = 0.5f;
  float detAttack_ = 0.0f;
  float detRelease_ = 0.0f;
  float grAttack_ = 0.0f;
  float grRelease_ = 0.0f;
  float env_ = 0.0f;
  float grDb_ = 0.0f;
  hdsp::Biquad hp_[2];
};

} // namespace suite
