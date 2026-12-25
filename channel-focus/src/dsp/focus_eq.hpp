// Suite Channel Focus — focus_eq.hpp
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Original Focusrite-console-inspired equaliser for Suite Channel Focus.
// Four bands with per-band In and x3 frequency switches for LMF/HMF, shelf or
// optional bell LF/HF, the HPF/LPF with their x3 and /3 range switches, and
// the separate 60–600 Hz (x10 600–6000 Hz) Peak filter.  No Dusk 4K code is
// used here: the bands are plain RBJ biquads with Switchable 2x/4x oversampling.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include <hdsp/hdsp.hpp>

#include "controls.hpp"

namespace suite {

class FocusEq {
public:
  void prepare(float sampleRate, int, int oversampleMode) noexcept {
    baseRate_ = sampleRate > 0.0f ? sampleRate : 48000.0f;
    factor_ = oversampleMode >= 2 ? 4 : (oversampleMode == 1 ? 2 : 1);
    os_.prepare(factor_);
    configure();
    reset();
  }

  void reset() noexcept {
    os_.reset();
    for (int ch = 0; ch < 2; ++ch) {
      hpf_[ch].reset();
      lpf_[ch].reset();
      lf_[ch].reset();
      lm_[ch].reset();
      hm_[ch].reset();
      hf_[ch].reset();
      peak_[ch].reset();
    }
  }

  void setControls(const Controls& c) noexcept {
    controls_ = c;
    configure();
  }

  void processBlock(float* left, float* right, int frames) noexcept {
    if (!left || !right || frames <= 0) return;
    for (int start = 0; start < frames; start += kMaxBase) {
      const int n = std::min(kMaxBase, frames - start);
      float* l = left + start;
      float* r = right + start;
      if (factor_ == 1) {
        processChunk(l, r, n, baseRate_);
      } else {
        os_.up(l, r, n, upL_.data(), upR_.data());
        processChunk(upL_.data(), upR_.data(), n * factor_,
                     baseRate_ * static_cast<float>(factor_));
        os_.down(upL_.data(), upR_.data(), n, l, r);
      }
    }
  }

  int latencySamples() const noexcept { return os_.latencySamples(); }

private:
  static constexpr int kMaxBase = 1024;

  void configure() noexcept {
    const float sr = baseRate_ * static_cast<float>(factor_);
    hpfOn_ = controls_.hpf > 0.001f;
    lpfOn_ = controls_.lpf > 0.001f;
    if (hpfOn_) {
      const float hz = focusHpfHz(controls_.hpf, controls_.hpfX3);
      hpf_[0].highPass(hz, 0.7071f, sr);
      hpf_[1].highPass(hz, 0.7071f, sr);
    }
    if (lpfOn_) {
      const float hz = focusLpfHz(controls_.lpf, controls_.lpfDiv3);
      lpf_[0].lowPass(hz, 0.7071f, sr);
      lpf_[1].lowPass(hz, 0.7071f, sr);
    }

    const bool eqOn = controls_.eqIn && controls_.allEq;
    lfOn_ = eqOn && controls_.lfIn;
    lmOn_ = eqOn && controls_.lmIn;
    hmOn_ = eqOn && controls_.hmIn;
    hfOn_ = eqOn && controls_.hfIn;
    peakOn_ = controls_.eqIn && controls_.peakIn;

    const float shelfQ = controls_.eqType == 1 ? 0.55f : 0.7071f;
    if (lfOn_) {
      const float hz = lfHz(controls_.lfFreq);
      const float gain = bandGainDb(controls_.lfGain);
      for (int ch = 0; ch < 2; ++ch) {
        if (controls_.lfBell) {
          lf_[ch].peak(hz, gain, 0.9f, sr);
        } else {
          lf_[ch].lowShelf(hz, gain, shelfQ, sr);
        }
      }
    }
    if (lmOn_) {
      const float hz = focusLmHz(controls_.lmFreq, controls_.lmX3);
      const float gain = bandGainDb(controls_.lmGain);
      const float q = bandQ(controls_.lmQ);
      for (int ch = 0; ch < 2; ++ch) lm_[ch].peak(hz, gain, q, sr);
    }
    if (hmOn_) {
      const float hz = focusHmHz(controls_.hmFreq, controls_.hmX3);
      const float gain = bandGainDb(controls_.hmGain);
      const float q = bandQ(controls_.hmQ);
      for (int ch = 0; ch < 2; ++ch) hm_[ch].peak(hz, gain, q, sr);
    }
    if (hfOn_) {
      const float hz = hfHz(controls_.hfFreq);
      const float gain = bandGainDb(controls_.hfGain);
      for (int ch = 0; ch < 2; ++ch) {
        if (controls_.hfBell) {
          hf_[ch].peak(hz, gain, 0.9f, sr);
        } else {
          hf_[ch].highShelf(hz, gain, shelfQ, sr);
        }
      }
    }
    if (peakOn_) {
      const float hz = focusPeakHz(controls_.peakFreq, controls_.peakX10);
      const float gain = bandGainDb(controls_.peakGain);
      for (int ch = 0; ch < 2; ++ch) peak_[ch].peak(hz, gain, 2.0f, sr);
    }
  }

  void processChunk(float* left, float* right, int n, float sr) noexcept {
    (void)sr;
    for (int i = 0; i < n; ++i) {
      float l = left[i];
      float r = right[i];
      if (hpfOn_) {
        l = hpf_[0].process(l);
        r = hpf_[1].process(r);
      }
      if (lpfOn_) {
        l = lpf_[0].process(l);
        r = lpf_[1].process(r);
      }
      if (lfOn_) {
        l = lf_[0].process(l);
        r = lf_[1].process(r);
      }
      if (lmOn_) {
        l = lm_[0].process(l);
        r = lm_[1].process(r);
      }
      if (hmOn_) {
        l = hm_[0].process(l);
        r = hm_[1].process(r);
      }
      if (hfOn_) {
        l = hf_[0].process(l);
        r = hf_[1].process(r);
      }
      if (peakOn_) {
        l = peak_[0].process(l);
        r = peak_[1].process(r);
      }
      left[i] = std::isfinite(l) ? l : 0.0f;
      right[i] = std::isfinite(r) ? r : 0.0f;
    }
  }

  float baseRate_ = 48000.0f;
  int factor_ = 1;
  Controls controls_;
  hdsp::Oversampler os_;
  std::array<float, kMaxBase * 4> upL_{};
  std::array<float, kMaxBase * 4> upR_{};
  bool hpfOn_ = false;
  bool lpfOn_ = false;
  bool lfOn_ = false;
  bool lmOn_ = false;
  bool hmOn_ = false;
  bool hfOn_ = false;
  bool peakOn_ = false;
  hdsp::Biquad hpf_[2];
  hdsp::Biquad lpf_[2];
  hdsp::Biquad lf_[2];
  hdsp::Biquad lm_[2];
  hdsp::Biquad hm_[2];
  hdsp::Biquad hf_[2];
  hdsp::Biquad peak_[2];
};

} // namespace suite
