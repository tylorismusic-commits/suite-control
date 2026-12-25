// Suite Channel Focus — panel smoke test
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cairo.h>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "presets.hpp"
#include "ui/panel.hpp"

int main() {
  cairo_surface_t* surface = cairo_image_surface_create(
      CAIRO_FORMAT_ARGB32, suite::kPanelWidth, suite::kPanelHeight);
  cairo_t* cr = cairo_create(surface);

  suite::Shared shared;
  suite::PanelState state;
  suite::Panel panel;
  panel.tick(shared, state);
  panel.draw(cr, shared, state);

  const auto rects = panel.widgetRects();
  assert(rects.size() > 20);
  for (const auto& r : rects) {
    assert(r.x + r.w >= 0.0);
    assert(r.y + r.h >= 0.0);
  }

  // Focusrite-style EQ controls: per-band In, x3 switches, All EQ and the
  // dedicated Peak filter all have live widgets on the faceplate.
  assert(shared.get(suite::P_ALL_EQ) == 1.0);
  assert(panel.pointerDown(shared, state, 606, 625, false));
  panel.pointerUp();
  assert(shared.get(suite::P_ALL_EQ) == 0.0);
  assert(panel.pointerDown(shared, state, 606, 625, false));
  panel.pointerUp();
  assert(shared.get(suite::P_ALL_EQ) == 1.0);

  assert(shared.get(suite::P_HF_IN) == 1.0);
  assert(panel.pointerDown(shared, state, 543, 355, false));
  panel.pointerUp();
  assert(shared.get(suite::P_HF_IN) == 0.0);
  assert(panel.pointerDown(shared, state, 543, 355, false));
  panel.pointerUp();
  assert(shared.get(suite::P_HF_IN) == 1.0);

  assert(shared.get(suite::P_HM_X3) == 0.0);
  assert(panel.pointerDown(shared, state, 465, 355, false));
  panel.pointerUp();
  assert(shared.get(suite::P_HM_X3) == 1.0);
  assert(panel.pointerDown(shared, state, 465, 355, false));
  panel.pointerUp();
  assert(shared.get(suite::P_HM_X3) == 0.0);

  assert(shared.get(suite::P_LM_IN) == 1.0);
  assert(panel.pointerDown(shared, state, 397, 547, false));
  panel.pointerUp();
  assert(shared.get(suite::P_LM_IN) == 0.0);
  assert(panel.pointerDown(shared, state, 397, 547, false));
  panel.pointerUp();
  assert(shared.get(suite::P_LM_IN) == 1.0);

  assert(shared.get(suite::P_HPF_X3) == 0.0);
  assert(panel.pointerDown(shared, state, 458, 117, false));
  panel.pointerUp();
  assert(shared.get(suite::P_HPF_X3) == 1.0);
  assert(panel.pointerDown(shared, state, 458, 117, false));
  panel.pointerUp();
  assert(shared.get(suite::P_HPF_X3) == 0.0);

  assert(shared.get(suite::P_PEAK_IN) == 0.0);
  assert(panel.pointerDown(shared, state, 224, 472, false));
  panel.pointerUp();
  assert(shared.get(suite::P_PEAK_IN) == 1.0);
  {
    const double before = shared.get(suite::P_PEAK_GAIN);
    panel.pointerDown(shared, state, 98, 566, false);
    assert(panel.dragging());
    assert(panel.pointerMove(shared, state, 98, 536, false));
    panel.pointerUp();
    assert(shared.get(suite::P_PEAK_GAIN) > before + 0.05);
  }

  // Focus-only controls: de-esser, compressor ratio, gate mode and output
  // mute all have live widgets on the faceplate.
  assert(panel.pointerDown(shared, state, 69, 377, false));
  panel.pointerUp();
  assert(shared.get(suite::P_DEESS_IN) == 1.0);
  assert(panel.pointerDown(shared, state, 69, 377, false));
  panel.pointerUp();
  assert(shared.get(suite::P_DEESS_IN) == 0.0);

  {
    const double before = shared.get(suite::P_COMP_RATIO);
    panel.pointerDown(shared, state, 112, 184, false);
    assert(panel.dragging());
    assert(panel.pointerMove(shared, state, 112, 154, false));
    panel.pointerUp();
    assert(shared.get(suite::P_COMP_RATIO) > before + 0.05);
  }
  assert(panel.pointerDown(shared, state, 229, 348, false));
  panel.pointerUp();
  assert(shared.get(suite::P_GATE_MODE) == 0.0);
  assert(panel.pointerDown(shared, state, 274, 348, false));
  panel.pointerUp();
  assert(shared.get(suite::P_GATE_MODE) == 1.0);

  assert(panel.pointerDown(shared, state, 950, 120, false));
  panel.pointerUp();
  assert(shared.get(suite::P_OUTPUT_MUTE) == 1.0);
  assert(panel.pointerDown(shared, state, 950, 120, false));
  panel.pointerUp();
  assert(shared.get(suite::P_OUTPUT_MUTE) == 0.0);

  // A/B compare: A captures the first state, B the second, switching restores.
  {
    shared.set(suite::P_OUTPUT, 0.9);
    assert(panel.pointerDown(shared, state, 345, 31, false));  // A
    panel.pointerUp();
    assert(panel.pointerDown(shared, state, 375, 31, false));  // B
    panel.pointerUp();
    shared.set(suite::P_OUTPUT, 0.5);
    assert(std::fabs(shared.get(suite::P_OUTPUT) - 0.5) < 1.0e-9);
    assert(panel.pointerDown(shared, state, 345, 31, false));  // back to A
    panel.pointerUp();
    assert(std::fabs(shared.get(suite::P_OUTPUT) - 0.9) < 1.0e-9);
    assert(panel.pointerDown(shared, state, 375, 31, false));  // back to B
    panel.pointerUp();
    assert(std::fabs(shared.get(suite::P_OUTPUT) - 0.5) < 1.0e-9);
  }

  // COPY captures the live state; PASTE applies it to the other slot.
  {
    assert(panel.pointerDown(shared, state, 345, 31, false));  // A = 0.9
    panel.pointerUp();
    assert(panel.pointerDown(shared, state, 409, 31, false));  // COPY
    panel.pointerUp();
    assert(panel.pointerDown(shared, state, 375, 31, false));  // B = 0.5
    panel.pointerUp();
    assert(std::fabs(shared.get(suite::P_OUTPUT) - 0.5) < 1.0e-9);
    assert(panel.pointerDown(shared, state, 451, 31, false));  // PASTE
    panel.pointerUp();
    assert(std::fabs(shared.get(suite::P_OUTPUT) - 0.9) < 1.0e-9);
  }

  // Typed value entry accepts real units and normalizes them.
  {
    shared.set(suite::P_INPUT, 0.5);
    panel.beginTextEntry(shared, state, 700, 136);
    for (const char* c = "6.0 dB"; *c != '\0'; ++c) {
      assert(panel.textKey(shared, state, 0, *c));
    }
    assert(panel.textKey(shared, state, suite::Panel::kTextEnter, 0));
    const double expected = (6.0 + 18.0) / 36.0;
    assert(std::fabs(shared.get(suite::P_INPUT) - expected) < 1.0e-6);

    // Clicking inside the field keeps the edit alive, then Enter applies.
    panel.beginTextEntry(shared, state, 700, 136);
    assert(panel.pointerDown(shared, state, 740, 105, false));
    panel.pointerUp();
    panel.textKey(shared, state, 0, '3');
    assert(panel.textKey(shared, state, suite::Panel::kTextEnter, 0));
    assert(std::fabs(shared.get(suite::P_INPUT) - (3.0 + 18.0) / 36.0) <
           1.0e-6);

    // Escape abandons an edit.
    panel.beginTextEntry(shared, state, 700, 136);
    panel.textKey(shared, state, 0, '9');
    assert(panel.textKey(shared, state, suite::Panel::kTextEscape, 0));
    assert(std::fabs(shared.get(suite::P_INPUT) - (3.0 + 18.0) / 36.0) <
           1.0e-6);
  }

  // Double-click resets a knob to its default.
  {
    shared.set(suite::P_INPUT, 0.9);
    panel.pointerDown(shared, state, 700, 136, false);
    panel.pointerUp();
    panel.pointerDown(shared, state, 700, 136, false);
    panel.pointerUp();
    assert(std::fabs(shared.get(suite::P_INPUT) - 0.5) < 1.0e-9);
  }

  // The gate Hold control is a normal Focusrite-style knob.
  {
    shared.set(suite::P_GATE_HOLD, 0.0);
    panel.pointerDown(shared, state, 246, 258, false);
    assert(panel.dragging());
    assert(panel.pointerMove(shared, state, 246, 218, false));
    panel.pointerUp();
    assert(shared.get(suite::P_GATE_HOLD) > 0.15);
  }

  // Every factory preset must recall a coherent state and draw.
  for (int i = 0; i < suite::kPresetCount; ++i) {
    panel.applyPreset(shared, state, i);
    const int ct = static_cast<int>(shared.get(suite::P_COMP_TYPE) + 0.5);
    const int cm = static_cast<int>(shared.get(suite::P_COLOR_MODEL) + 0.5);
    const int et = static_cast<int>(shared.get(suite::P_EQ_TYPE) + 0.5);
    const int gm = static_cast<int>(shared.get(suite::P_GATE_MODE) + 0.5);
    assert(ct >= 0 && ct <= 1);
    assert(cm >= 0 && cm <= 4);
    assert(et >= 0 && et <= 1);
    assert(gm >= 0 && gm <= 2);
    panel.draw(cr, shared, state);
  }


  {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "suite-channel-preset-test";
    fs::remove_all(root);
    fs::create_directories(root / "config");
    fs::create_directories(root / "home");
    const std::string oldXdg =
        std::getenv("XDG_CONFIG_HOME") ? std::getenv("XDG_CONFIG_HOME") : "";
    const std::string oldHome =
        std::getenv("HOME") ? std::getenv("HOME") : "";
    setenv("XDG_CONFIG_HOME", (root / "config").string().c_str(), 1);
    setenv("HOME", (root / "home").string().c_str(), 1);

    suite::Shared us;
    suite::PanelState st;
    suite::Panel p;
    us.set(suite::P_COLOR_AMOUNT, 0.63);
    const double saved = us.get(suite::P_COLOR_AMOUNT);
    p.handlePresetClick(us, st, 194, 30);
    p.handlePresetClick(us, st, 100, 389);
    assert(st.savePreset);
    for (char c : std::string("My Channel")) p.textKey(us, st, 0, c);
    p.textKey(us, st, suite::Panel::kTextEnter, 0);
    assert(st.userPresets.size() == 1);
    assert(st.presetIndex == suite::kPresetCount);
    us.set(suite::P_COLOR_AMOUNT, 0.1);
    p.applyPreset(us, st, st.presetIndex);
    assert(std::fabs(us.get(suite::P_COLOR_AMOUNT) - saved) < 1e-9);

    p.handlePresetClick(us, st, 194, 30);
    p.handlePresetClick(us, st, 100, 419);
    for (char c : std::string("Renamed")) p.textKey(us, st, 0, c);
    p.textKey(us, st, suite::Panel::kTextEnter, 0);
    assert(st.userPresets.size() == 1 && st.userPresets[0].name == "Renamed");

    p.handlePresetClick(us, st, 194, 30);
    p.handlePresetClick(us, st, 180, 389);
    assert(st.userPresets.size() == 2);

    p.handlePresetClick(us, st, 194, 30);
    p.handlePresetClick(us, st, 220, 419);
    const fs::path exported = suite::userPresetExportDir() /
                              (std::string("Renamed copy") +
                               suite::kUserPresetExt);
    assert(fs::exists(exported));

    p.handlePresetClick(us, st, 194, 30);
    p.handlePresetClick(us, st, 160, 419);
    p.handlePresetClick(us, st, 160, 419);
    assert(st.userPresets.size() == 1);
    assert(p.importDroppedFile(us, st, exported.string()));
    assert(st.userPresets.size() == 2);

    if (!oldXdg.empty()) setenv("XDG_CONFIG_HOME", oldXdg.c_str(), 1);
    else unsetenv("XDG_CONFIG_HOME");
    if (!oldHome.empty()) setenv("HOME", oldHome.c_str(), 1);
    else unsetenv("HOME");
    fs::remove_all(root);
  }

  cairo_destroy(cr);
  cairo_surface_destroy(surface);
  std::printf("suite_panel: ok (%zu widgets)\n", rects.size());
  return 0;
}
