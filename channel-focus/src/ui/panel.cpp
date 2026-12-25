// Suite Channel Focus — panel.cpp
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/panel.hpp"

#include "presets.hpp"

#include <cairo-ft.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

namespace suite {

namespace {

struct Rgb {
  double r, g, b;
};

// One neutral Comp Suite faceplate, with the selected Patina colour used as an
// accent for the tabs and a few indicators.
struct Skin {
  Rgb bodyTop, bodyBottom;
  Rgb legend, legendDim;
  Rgb headerBg;
  Rgb tabOff, tabOn, tabTextOff, tabTextOn;
  Rgb knobCap, knobCapEdge, knobSkirt, knobIndicator;
  Rgb btnOff, btnOn, btnText, btnTextOn;
  Rgb screw;
};

Rgb colourAccent(int colour) {
  switch (colour) {
    case 0: return {0.90, 0.55, 0.22};  // Valve
    case 1: return {0.30, 0.76, 0.66};  // Console
    case 2: return {0.40, 0.62, 0.92};  // Bus
    case 3: return {0.72, 0.48, 0.88};  // Tape
    default: return {0.38, 0.66, 0.54}; // Transformer
  }
}

Skin skinFor(int colour) {
  Skin s;
  s.bodyTop = {0.22, 0.27, 0.41};
  s.bodyBottom = {0.13, 0.17, 0.28};
  s.legend = {0.95, 0.93, 0.86};
  s.legendDim = {0.82, 0.82, 0.80};
  s.headerBg = {0.12, 0.15, 0.25};
  s.tabOff = {0.25, 0.28, 0.38};
  s.tabOn = {0.88, 0.72, 0.22};
  s.tabTextOff = {0.82, 0.82, 0.78};
  s.tabTextOn = {0.10, 0.10, 0.10};
  s.knobCap = {0.92, 0.75, 0.22};
  s.knobCapEdge = {0.45, 0.31, 0.06};
  s.knobSkirt = {0.12, 0.13, 0.16};
  s.knobIndicator = {0.18, 0.13, 0.04};
  s.btnOff = {0.23, 0.27, 0.37};
  s.btnOn = colourAccent(colour);
  s.btnText = {0.90, 0.89, 0.84};
  s.btnTextOn = {1.0, 1.0, 1.0};
  s.screw = {0.52, 0.54, 0.58};
  return s;
}

struct KnobPalette {
  Rgb cap;
  Rgb edge;
  Rgb indicator;
};

// Warm yellow knobs for dynamics, input and tonal bands; silver-grey for
// the large frequency controls and the Peak filter, as on the console.
KnobPalette paletteFor(uint32_t param, bool blackEq) {
  (void)blackEq;
  switch (param) {
    case P_HM_FREQ:
    case P_LM_FREQ:
    case P_PEAK_GAIN:
    case P_PEAK_FREQ:
      return {{0.68, 0.69, 0.70}, {0.30, 0.31, 0.33}, {0.07, 0.07, 0.08}};
    default:
      return {{0.93, 0.76, 0.22}, {0.46, 0.32, 0.06}, {0.16, 0.12, 0.03}};
  }
}

const char* const kScaleInput[] = {"-18", "", "+18"};
const char* const kScaleAmount[] = {"0", "", "10"};
const char* const kScaleHPF[] = {"OUT", "40", "90", "190", "350"};
const char* const kScaleLPF[] = {"OUT", "3k", "6k", "10k", "15.2k"};
const char* const kScaleGain[] = {"-15", "0", "+15"};
const char* const kScaleFreqLF[] = {"30", "100", "200", "450"};
const char* const kScaleFreqLM[] = {"40", "80", "160", "400"};
const char* const kScaleFreqHM[] = {"600", "1.2k", "2.4k", "6k"};
const char* const kScaleFreqHF[] = {"1.5k", "4k", "8k", "16k"};
const char* const kScaleQ[] = {"0.5", "1", "2", "3"};
const char* const kScalePeakFreq[] = {"60", "150", "300", "600"};
const char* const kScaleCompThresh[] = {"+10", "0", "-10", "-20"};
const char* const kScaleMakeup[] = {"-9", "0", "+9"};
const char* const kScaleCompRatio[] = {"1.2", "4", "10", "20"};
const char* const kScaleCompAttack[] = {"0.2", "1", "10", "50"};
const char* const kScaleCompRelease[] = {"40", "150", "500", "1.5k"};
const char* const kScaleDeessSens[] = {"0", "", "100"};
const char* const kScaleDeessMix[] = {"0", "", "100"};
const char* const kScaleDeessFreq[] = {"2.5k", "6k", "12k"};
const char* const kScaleGateThresh[] = {"-30", "-15", "0", "+10"};
const char* const kScaleRange[] = {"0", "20", "40"};
const char* const kScaleRelease[] = {"0.1", "1", "4"};

template <size_t N>
std::vector<const char*> sc(const char* const (&labels)[N]) {
  return std::vector<const char*>(labels, labels + N);
}

constexpr double kPi = 3.14159265358979323846;
constexpr double kFaderInset = 34.0;

constexpr double kPresetX = 58.0;
constexpr double kPresetY = 14.0;
constexpr double kPresetW = 258.0;
constexpr double kPresetH = 34.0;
constexpr double kListY = 52.0;
constexpr double kListRow = 20.0;
constexpr double kListVisible = 16.0;
constexpr double kListFooterH = 78.0;

double knobAngle(double f) {
  return (135.0 + 270.0 * f) * kPi / 180.0;
}

double clamp01(double v) {
  return std::min(std::max(v, 0.0), 1.0);
}

void roundRect(cairo_t* cr, double x, double y, double w, double h, double r) {
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -kPi / 2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, kPi / 2);
  cairo_arc(cr, x + r, y + h - r, r, kPi / 2, kPi);
  cairo_arc(cr, x + r, y + r, r, kPi, 3 * kPi / 2);
  cairo_close_path(cr);
}

void setRgb(cairo_t* cr, Rgb c, double a = 1.0) {
  cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}

Rgb mix(Rgb a, Rgb b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
          a.b + (b.b - a.b) * t};
}

int currentColour(const Shared& shared) {
  return std::clamp(static_cast<int>(shared.get(P_COLOR_MODEL) + 0.5), 0, 4);
}

} // namespace

double nowMs() {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

int Panel::presetCount(const PanelState& state) const {
  return kPresetCount + static_cast<int>(state.userPresets.size());
}

const char* Panel::presetName(const PanelState& state, int index) const {
  if (index >= 0 && index < kPresetCount) return kPresets[index].name;
  const int user = index - kPresetCount;
  if (user >= 0 && user < static_cast<int>(state.userPresets.size())) {
    return state.userPresets[static_cast<size_t>(user)].name.c_str();
  }
  return "Init";
}

const char* Panel::presetCategory(const PanelState& state, int index) const {
  if (index >= 0 && index < kPresetCount) return kPresets[index].category;
  const int user = index - kPresetCount;
  if (user >= 0 && user < static_cast<int>(state.userPresets.size())) {
    return "User";
  }
  return "";
}

std::vector<int> Panel::presetOrder(const PanelState& state) const {
  std::vector<int> v;
  for (int i = 0; i < kPresetCount; ++i) v.push_back(i);
  std::stable_sort(v.begin(), v.end(), [](int a, int b) {
    const int c = std::strcmp(kPresets[a].category, kPresets[b].category);
    if (c != 0) return c < 0;
    return std::strcmp(kPresets[a].name, kPresets[b].name) < 0;
  });
  for (int i = 0; i < static_cast<int>(state.userPresets.size()); ++i) {
    v.push_back(kPresetCount + i);
  }
  return v;
}

Panel::Panel() {
  grain_ = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 64, 64);
  unsigned char* data = cairo_image_surface_get_data(grain_);
  const int stride = cairo_image_surface_get_stride(grain_);
  unsigned int seed = 0x5u;
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      seed = seed * 1103515245u + 12345u;
      const unsigned v = (seed >> 16) & 0xff;
      const unsigned a = (v < 128) ? 16u : 0u;
      const unsigned c = (v < 128) ? 0u : 255u;
      unsigned char* px = data + y * stride + x * 4;
      px[0] = static_cast<unsigned char>(c & 0xff);
      px[1] = static_cast<unsigned char>(c & 0xff);
      px[2] = static_cast<unsigned char>(c & 0xff);
      px[3] = static_cast<unsigned char>(a);
    }
  }
  cairo_surface_mark_dirty(grain_);
  fallbackFont_ = cairo_toy_font_face_create(
      "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
  font_ = fallbackFont_;
}

Panel::~Panel() {
  if (grain_) {
    cairo_surface_destroy(grain_);
  }
  if (font_ && font_ != fallbackFont_) {
    cairo_font_face_destroy(font_);
  }
  if (fallbackFont_) {
    cairo_font_face_destroy(fallbackFont_);
  }
  if (ftFace_) {
    FT_Done_Face(static_cast<FT_Face>(ftFace_));
  }
  if (ft_) {
    FT_Done_FreeType(static_cast<FT_Library>(ft_));
  }
}

void Panel::loadFont(const std::string& dir) {
  const std::string path = dir + "/Jost-ExtraBold.ttf";
  FT_Library lib = nullptr;
  if (FT_Init_FreeType(&lib) != 0) {
    return;
  }
  FT_Face face = nullptr;
  if (FT_New_Face(lib, path.c_str(), 0, &face) != 0) {
    FT_Done_FreeType(lib);
    return;
  }
  cairo_font_face_t* cf = cairo_ft_font_face_create_for_ft_face(face, 0);
  if (font_ && font_ != fallbackFont_) {
    cairo_font_face_destroy(font_);
  }
  ft_ = lib;
  ftFace_ = face;
  font_ = cf;
}

void Panel::text(cairo_t* cr, const char* s, double x, double y, double size,
                 int align, double r, double g, double b) const {
  cairo_set_font_face(cr, font_);
  cairo_set_font_size(cr, size);
  cairo_text_extents_t ext;
  cairo_text_extents(cr, s, &ext);
  double tx = x;
  if (align == 1) {
    tx -= (ext.width * 0.5 + ext.x_bearing);
  } else if (align == 2) {
    tx -= (ext.width + ext.x_bearing);
  }
  // Snap the baseline to physical pixels. At fractional UI scales a baseline
  // on a half pixel is the main reason small labels look soft.
  cairo_matrix_t m;
  cairo_get_matrix(cr, &m);
  if (m.xx != 0.0 && m.yy != 0.0) {
    const double devX = std::round(m.xx * tx + m.x0);
    const double devY = std::round(m.yy * y + m.y0);
    tx = (devX - m.x0) / m.xx;
    y = (devY - m.y0) / m.yy;
  }
  cairo_set_source_rgb(cr, r, g, b);
  cairo_move_to(cr, tx, y);
  cairo_show_text(cr, s);
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void Panel::layout(const Shared& shared, const PanelState& state) {
  (void)state;
  widgets_.clear();

  auto knob = [&](uint32_t param, double x, double y, double r,
                  const char* label, double scaleRadius = 1.34) {
    Widget w;
    w.kind = Kind::Knob;
    w.param = param;
    w.x = x;
    w.y = y;
    w.r = r;
    w.label = label;
    w.labelBelow = true;
    w.scaleRadius = scaleRadius;
    widgets_.push_back(w);
  };
  auto led = [&](uint32_t param, double x, double y, double w, double h,
                 const char* label, double value = 0.0, int choices = 0) {
    Widget b;
    b.kind = Kind::Led;
    b.param = param;
    b.x = x;
    b.y = y;
    b.w = w;
    b.h = h;
    b.label = label;
    b.value = value;
    b.steps = choices;
    widgets_.push_back(b);
  };
  auto markSilver = [&](size_t first) {
    for (size_t i = first; i < widgets_.size(); ++i) {
      widgets_[i].onSilver = true;
    }
  };

  // ---- Header: power, preset, compare/clipboard, voicing, bus -------------
  {
    Widget p;
    p.kind = Kind::Power;
    p.param = P_ENABLED;
    p.x = 32;
    p.y = 32;
    p.r = 14;
    widgets_.push_back(p);
  }
  {
    Widget c;
    c.kind = Kind::Cycle;
    c.param = P_COLOR_MODEL;
    c.x = 486;
    c.y = 18;
    c.w = 112;
    c.h = 28;
    widgets_.push_back(c);
  }
  {
    Widget bus;
    bus.kind = Kind::Bus;
    bus.param = P_BUS;
    bus.x = 880;
    bus.y = 18;
    bus.w = 100;
    bus.h = 28;
    widgets_.push_back(bus);
  }
  {
    Widget a;
    a.kind = Kind::AB;
    a.value = 0.0;
    a.x = 332;
    a.y = 19;
    a.w = 28;
    a.h = 26;
    a.label = "A";
    widgets_.push_back(a);
  }
  {
    Widget b;
    b.kind = Kind::AB;
    b.value = 1.0;
    b.x = 362;
    b.y = 19;
    b.w = 28;
    b.h = 26;
    b.label = "B";
    widgets_.push_back(b);
  }
  {
    Widget c;
    c.kind = Kind::Copy;
    c.x = 392;
    c.y = 20;
    c.w = 36;
    c.h = 24;
    c.label = "COPY";
    widgets_.push_back(c);
  }
  {
    Widget q;
    q.kind = Kind::Paste;
    q.x = 432;
    q.y = 20;
    q.w = 40;
    q.h = 24;
    q.label = "PASTE";
    widgets_.push_back(q);
  }

  // ---- Blue-slate dynamics compressor module ------------------------------
  led(P_COMP_IN, 28, 106, 54, 48, "COMP IN");
  led(P_COMP_AUTO, 84, 106, 54, 48, "AUTO");
  led(P_COMP_FAST, 140, 106, 52, 48, "F.ATK");
  knob(P_COMP_THRESHOLD, 62, 176, 17, "THRESH");
  widgets_.back().labelY = 208.0;
  knob(P_COMP_RATIO, 112, 176, 14, "RATIO");
  widgets_.back().labelY = 208.0;
  knob(P_COMP_MAKEUP, 160, 176, 14, "GAIN");
  widgets_.back().labelY = 208.0;
  knob(P_COMP_ATTACK, 62, 238, 16, "ATTACK");
  widgets_.back().labelY = 268.0;
  knob(P_COMP_RELEASE, 126, 238, 16, "RELEASE");
  widgets_.back().labelY = 268.0;
  knob(P_DEESS_SENS, 52, 298, 14, "SENS");
  widgets_.back().labelY = 326.0;
  knob(P_DEESS_MIX, 104, 298, 14, "MIX");
  widgets_.back().labelY = 326.0;
  knob(P_DEESS_FREQ, 158, 298, 14, "FREQ");
  widgets_.back().labelY = 326.0;
  led(P_DEESS_IN, 30, 344, 78, 46, "DE-ESS");
  led(P_DEESS_LISTEN, 114, 344, 76, 46, "LISTEN");

  // ---- Grey gate module ---------------------------------------------------
  const size_t gateFirst = widgets_.size();
  led(P_GATE_IN, 210, 106, 68, 48, "GATE IN");
  led(P_GATE_FAST, 280, 106, 64, 48, "F.ATK");
  knob(P_GATE_THRESHOLD, 246, 180, 18, "THRESH");
  widgets_.back().labelY = 212.0;
  knob(P_GATE_RANGE, 310, 180, 15, "RANGE");
  widgets_.back().labelY = 212.0;
  knob(P_GATE_HOLD, 246, 244, 16, "HOLD");
  widgets_.back().labelY = 276.0;
  knob(P_GATE_RELEASE, 310, 244, 16, "RELEASE");
  widgets_.back().labelY = 276.0;
  led(P_GATE_MODE, 208, 326, 42, 48, "EXP", 0.0, 3);
  led(P_GATE_MODE, 252, 326, 44, 48, "GATE", 1.0, 3);
  led(P_GATE_MODE, 298, 326, 44, 48, "DUCK", 2.0, 3);
  markSilver(gateFirst);

  // ---- Blue-slate dynamics filters + Peak module --------------------------
  led(P_FILTER_COMP, 34, 448, 74, 48, "FILT COMP");
  led(P_FILTER_GATE, 112, 448, 74, 48, "FILT GATE");
  led(P_PEAK_IN, 190, 448, 68, 48, "PEAK IN");
  led(P_PEAK_X10, 262, 448, 64, 48, "x10");
  knob(P_PEAK_GAIN, 98, 566, 24, "PEAK");
  knob(P_PEAK_FREQ, 204, 566, 22, "FREQ");

  // ---- Centre top filter strip -------------------------------------------
  knob(P_HPF, 402, 140, 17, "HPF");
  led(P_HPF_X3, 432, 94, 52, 46, "HPF x3");
  knob(P_LPF, 520, 140, 17, "LPF");
  led(P_LPF_DIV3, 548, 94, 52, 46, "LPF /3");

  // ---- Centre equaliser: blue left (HMF/LMF), grey right (HF/LF) ---------
  // HMF block: x 360..504, y 204..390.
  knob(P_HM_FREQ, 400, 258, 22, "FREQ");
  widgets_.back().labelY = 314.0;
  knob(P_HM_GAIN, 462, 240, 14, "GAIN");
  widgets_.back().labelY = 268.0;
  knob(P_HM_Q, 462, 292, 12, "Q");
  widgets_.back().labelY = 318.0;
  led(P_HM_IN, 368, 330, 58, 48, "BAND IN");
  led(P_HM_X3, 436, 330, 58, 48, "x3");
  // LMF block: x 360..504, y 396..584.
  knob(P_LM_FREQ, 400, 450, 22, "FREQ");
  widgets_.back().labelY = 506.0;
  knob(P_LM_GAIN, 462, 432, 14, "GAIN");
  widgets_.back().labelY = 460.0;
  knob(P_LM_Q, 462, 484, 12, "Q");
  widgets_.back().labelY = 510.0;
  led(P_LM_IN, 368, 522, 58, 48, "BAND IN");
  led(P_LM_X3, 436, 522, 58, 48, "x3");
  // HF/LF blocks on the grey half get dark ink.
  const size_t eqRightFirst = widgets_.size();
  knob(P_HF_FREQ, 546, 258, 21, "FREQ");
  widgets_.back().labelY = 304.0;
  knob(P_HF_GAIN, 608, 244, 15, "GAIN");
  widgets_.back().labelY = 276.0;
  led(P_HF_IN, 512, 330, 62, 48, "BAND IN");
  knob(P_LF_FREQ, 546, 450, 21, "FREQ");
  widgets_.back().labelY = 496.0;
  knob(P_LF_GAIN, 608, 436, 15, "GAIN");
  widgets_.back().labelY = 468.0;
  led(P_LF_IN, 512, 522, 62, 48, "BAND IN");
  markSilver(eqRightFirst);
  // Bottom strip of the EQ on grey.
  const size_t eqBottomFirst = widgets_.size();
  led(P_EQ_IN, 366, 598, 80, 50, "EQ IN");
  led(P_DYN_POST, 466, 598, 80, 50, "EQ POST");
  led(P_ALL_EQ, 566, 598, 80, 50, "ALL EQ");
  markSilver(eqBottomFirst);

  // ---- Right input strip --------------------------------------------------
  knob(P_INPUT, 700, 136, 21, "INPUT");
  widgets_.back().labelY = 180.0;
  knob(P_COLOR_AMOUNT, 778, 136, 18, "COLOUR");
  widgets_.back().labelY = 180.0;
  led(P_POLARITY, 832, 98, 48, 46, "PHASE");
  led(P_THD, 882, 98, 44, 46, "THD");
  led(P_OUTPUT_MUTE, 930, 98, 40, 46, "MUTE");

  // ---- Right fader strip (grey) ------------------------------------------
  const size_t faderFirst = widgets_.size();
  {
    Widget f;
    f.kind = Kind::Fader;
    f.param = P_OUTPUT;
    f.x = 804;
    f.y = 232;
    f.w = 110;
    f.h = 326;
    f.label = "OUTPUT";
    widgets_.push_back(f);
  }
  led(P_LIMITER_ON, 800, 584, 76, 50, "LIMIT");
  {
    Widget os;
    os.kind = Kind::Cycle;
    os.param = P_OVERSAMPLE;
    os.x = 884;
    os.y = 598;
    os.w = 80;
    os.h = 24;
    widgets_.push_back(os);
  }
  markSilver(faderFirst);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void Panel::draw(cairo_t* cr, const Shared& shared, const PanelState& state) {
  layout(shared, state);
  // Full hinting and integer advance metrics keep 8-10 px labels crisp when
  // the 1000x680 panel is scaled down to fit a smaller screen.
  cairo_font_options_t* fontOptions = cairo_font_options_create();
  cairo_surface_get_font_options(cairo_get_target(cr), fontOptions);
  cairo_font_options_set_hint_style(fontOptions, CAIRO_HINT_STYLE_FULL);
  cairo_font_options_set_hint_metrics(fontOptions, CAIRO_HINT_METRICS_ON);
  cairo_set_font_options(cr, fontOptions);
  cairo_font_options_destroy(fontOptions);

  cairo_set_source_rgb(cr, 0.055, 0.060, 0.070);
  cairo_paint(cr);

  drawHeader(cr, shared, state);
  drawBody(cr, shared, state);

  for (const Widget& w : widgets_) {
    drawWidget(cr, w, shared, state);
  }

  if (dragParam_ >= 0 && !editing_) {
    const uint32_t param = static_cast<uint32_t>(dragParam_);
    drawValueBubble(cr, param, shared.get(param));
  }
  if (editing_) {
    drawTextEntry(cr, shared);
  }
  if (state.presetOpen) {
    drawPresetList(cr, shared, state);
  }
}

void Panel::drawHeader(cairo_t* cr, const Shared& shared,
                       const PanelState& state) const {
  cairo_pattern_t* bar = cairo_pattern_create_linear(0, 0, 0, 64);
  cairo_pattern_add_color_stop_rgb(bar, 0.0, 0.20, 0.24, 0.37);
  cairo_pattern_add_color_stop_rgb(bar, 1.0, 0.11, 0.14, 0.24);
  cairo_rectangle(cr, 0, 0, kPanelWidth, 64);
  cairo_set_source(cr, bar);
  cairo_fill(cr);
  cairo_pattern_destroy(bar);

  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
  cairo_set_line_width(cr, 1.0);
  cairo_move_to(cr, 0, 0.5);
  cairo_line_to(cr, kPanelWidth, 0.5);
  cairo_stroke(cr);
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.60);
  cairo_move_to(cr, 0, 63.5);
  cairo_line_to(cr, kPanelWidth, 63.5);
  cairo_stroke(cr);

  text(cr, "SUITE FOCUS", 730, 39, 16, 1, 0.94, 0.92, 0.86);
  drawPresetBar(cr, shared, state);
}

void Panel::drawPresetBar(cairo_t* cr, const Shared& shared,
                          const PanelState& state) const {
  (void)shared;
  roundRect(cr, kPresetX, kPresetY, kPresetW, kPresetH, 4);
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.35);
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.12);
  roundRect(cr, kPresetX + 0.5, kPresetY + 0.5, kPresetW - 1, kPresetH - 1,
            4);
  cairo_stroke(cr);

  text(cr, "\u2039", kPresetX + 18, kPresetY + 22, 18, 1, 0.72, 0.75, 0.78);
  text(cr, "\u203a", kPresetX + kPresetW - 18, kPresetY + 22, 18, 1, 0.72,
       0.75, 0.78);

  char label[96];
  if (state.presetIndex >= 0 && state.presetIndex < presetCount(state)) {
    std::snprintf(label, sizeof(label), "%s%s",
                  presetName(state, state.presetIndex),
                  state.presetDirty ? " *" : "");
  } else {
    std::snprintf(label, sizeof(label), "Init%s",
                  state.presetDirty ? " *" : "");
  }
  text(cr, label, kPresetX + kPresetW * 0.5, kPresetY + 21, 13, 1, 0.90,
       0.92, 0.94);
}

void Panel::drawPresetList(cairo_t* cr, const Shared& shared,
                           const PanelState& state) const {
  const Skin skin = skinFor(currentColour(shared));
  const double h = kListVisible * kListRow + kListFooterH + 10;
  roundRect(cr, kPresetX, kListY, kPresetW, h, 5);
  cairo_set_source_rgba(cr, 0.07, 0.08, 0.09, 0.97);
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.0);
  setRgb(cr, skin.tabOn, 0.7);
  roundRect(cr, kPresetX + 0.5, kListY + 0.5, kPresetW - 1, h - 1, 5);
  cairo_stroke(cr);

  const double rowsH = kListVisible * kListRow + 8;
  cairo_save(cr);
  roundRect(cr, kPresetX + 1, kListY + 1, kPresetW - 2, rowsH, 4);
  cairo_clip(cr);

  const char* lastCategory = nullptr;
  double y = kListY + 6 - state.presetScroll * kListRow;
  for (int i : presetOrder(state)) {
    const char* category = presetCategory(state, i);
    if (!lastCategory || std::strcmp(lastCategory, category) != 0) {
      lastCategory = category;
      text(cr, category, kPresetX + 14, y + 14, 10.5, 0, 0.52, 0.66, 0.80);
      y += kListRow;
      if (y > kListY + rowsH) break;
    }
    if (y + kListRow > kListY && y < kListY + rowsH) {
      if (i == state.presetIndex) {
        roundRect(cr, kPresetX + 6, y + 1, kPresetW - 12, kListRow - 2, 3);
        setRgb(cr, skin.tabOn, 0.85);
        cairo_fill(cr);
      }
      text(cr, presetName(state, i), kPresetX + 26, y + 14, 11.5, 0,
           i == state.presetIndex ? 1.0 : 0.86,
           i == state.presetIndex ? 1.0 : 0.88,
           i == state.presetIndex ? 1.0 : 0.90);
    }
    y += kListRow;
  }
  cairo_restore(cr);

  const double footerY = kListY + kListVisible * kListRow + 7;
  const double row2 = footerY + 30;
  const bool userCurrent = state.presetIndex >= kPresetCount &&
                           state.presetIndex < presetCount(state);
  const bool anyCurrent = state.presetIndex >= 0 &&
                          state.presetIndex < presetCount(state);

  if (state.savePreset || state.renamePreset) {
    const double bx = kPresetX + 8;
    const double bw = kPresetW - 16;
    roundRect(cr, bx, footerY, bw, 24, 4);
    cairo_set_source_rgba(cr, 0.025, 0.03, 0.04, 0.98);
    cairo_fill(cr);
    setRgb(cr, state.presetError.empty() ? skin.tabOn : Rgb{0.82, 0.20, 0.18},
           0.9);
    cairo_set_line_width(cr, 1.2);
    roundRect(cr, bx + 0.5, footerY + 0.5, bw - 1, 23, 4);
    cairo_stroke(cr);
    text(cr, state.renamePreset ? "RENAME" : "SAVE AS", bx + 6, footerY + 16,
         7.5, 0, 0.55, 0.62, 0.70);
    const std::string shown = state.presetText + "|";
    text(cr, shown.c_str(), bx + 58, footerY + 16, 10.0, 0, 0.98, 0.80, 0.32);
    const std::string hint = state.presetError.empty()
                                 ? "Enter saves · Esc cancels"
                                 : state.presetError;
    text(cr, hint.c_str(), bx + 2, footerY + 40, 7.5, 0,
         state.presetError.empty() ? 0.55 : 0.82,
         state.presetError.empty() ? 0.60 : 0.20,
         state.presetError.empty() ? 0.66 : 0.18);
    return;
  }

  auto button = [&](double x, double yy, double w, const char* label,
                    bool accent) {
    roundRect(cr, x, yy, w, 24, 4);
    setRgb(cr, accent ? skin.tabOn : Rgb{0.16, 0.19, 0.23});
    cairo_fill(cr);
    text(cr, label, x + w * 0.5, yy + 16, 7.0, 1, accent ? 0.06 : 0.80,
         accent ? 0.08 : 0.84, accent ? 0.10 : 0.88);
  };
  button(kPresetX + 8, footerY, 68, "SAVE", false);
  if (anyCurrent) button(kPresetX + 80, footerY, 84, "DUPLICATE", false);
  button(kPresetX + kPresetW - 64, footerY, 56, "CLOSE", false);
  if (userCurrent) {
    button(kPresetX + 8, row2, 56, "RENAME", false);
    button(kPresetX + 68, row2, 58,
           state.deletePresetConfirm ? "CONFIRM" : "DELETE",
           state.deletePresetConfirm);
    button(kPresetX + 130, row2, 56, "EXPORT", false);
  } else if (anyCurrent) {
    button(kPresetX + 8, row2, 56, "EXPORT", false);
    text(cr, "Factory · read-only", kPresetX + 72, row2 + 16, 7.5, 0, 0.55,
         0.60, 0.66);
  } else {
    text(cr, "Save or drop a preset", kPresetX + 8, row2 + 16, 7.5, 0, 0.55,
         0.60, 0.66);
  }
  const bool notice = state.presetNoticeUntil > nowMs();
  if (notice) {
    text(cr, state.presetNotice.c_str(), kPresetX + 8, footerY + 66, 7.5, 0,
         0.62, 0.78, 0.64);
  } else {
    text(cr, "Drop a .suite-channel file to import", kPresetX + 8,
         footerY + 66, 7.0, 0, 0.48, 0.53, 0.59);
  }
}

void Panel::applyPreset(Shared& shared, PanelState& state, int index) const {
  if (index < 0 || index >= presetCount(state)) {
    return;
  }
  if (index >= kPresetCount) {
    const int user = index - kPresetCount;
    if (user < 0 || user >= static_cast<int>(state.userPresets.size())) return;
    const auto& values = state.userPresets[static_cast<size_t>(user)].values;
    for (uint32_t p = 0; p < P_COUNT && p < values.size(); ++p) {
      shared.set(p, values[p]);
    }
    state.presetIndex = index;
    state.presetDirty = false;
    state.presetOpen = 0;
    return;
  }
  // Deterministic recall: reset every sound-shaping parameter first, leaving
  // power and oversampling alone.
  for (uint32_t p = 0; p < P_COUNT; ++p) {
    if (p == P_ENABLED || p == P_OVERSAMPLE) {
      continue;
    }
    shared.set(p, kParamSpecs[p].def);
  }
  const Preset& p = kPresets[index];
  for (const PresetValue& v : p.values) {
    if (v.param >= 0 && v.param < static_cast<int>(P_COUNT)) {
      shared.set(static_cast<uint32_t>(v.param), v.value);
    }
  }
  state.presetIndex = index;
  state.presetDirty = false;
  state.presetOpen = 0;
}

void Panel::applyAB(Shared& shared, PanelState& state, int target) const {
  auto snapshot = [&](double* dst) {
    for (uint32_t p = 0; p < P_COUNT; ++p) {
      dst[p] = shared.get(p);
    }
  };
  auto restore = [&](const double* src) {
    for (uint32_t p = 0; p < P_COUNT; ++p) {
      shared.set(p, src[p]);
    }
  };

  if (!state.aValid) {
    snapshot(state.aValues);
    state.aValid = true;
    state.activeAB = 0;
    state.presetDirty = true;
    return;
  }
  if (state.activeAB == 0) {
    snapshot(state.aValues);
  } else {
    snapshot(state.bValues);
  }

  if (target == 0) {
    restore(state.aValues);
    state.activeAB = 0;
  } else {
    if (!state.bValid) {
      snapshot(state.bValues);
      state.bValid = true;
    } else {
      restore(state.bValues);
    }
    state.activeAB = 1;
  }
  state.presetDirty = true;
}

bool Panel::flashLit(const std::chrono::steady_clock::time_point& t) {
  return t.time_since_epoch().count() != 0 &&
         std::chrono::steady_clock::now() < t;
}

void Panel::copyAB(Shared& shared, PanelState& state) const {
  for (uint32_t p = 0; p < P_COUNT; ++p) {
    state.clipboardValues[p] = shared.get(p);
  }
  state.clipboardValid = true;
  copyFlash_ =
      std::chrono::steady_clock::now() + std::chrono::milliseconds(220);
}

void Panel::pasteClipboard(Shared& shared, PanelState& state) const {
  if (!state.clipboardValid) {
    return;
  }
  for (uint32_t p = 0; p < P_COUNT; ++p) {
    shared.set(p, state.clipboardValues[p]);
  }
  state.presetDirty = true;
  pasteFlash_ =
      std::chrono::steady_clock::now() + std::chrono::milliseconds(220);
}

void Panel::beginTextEntry(Shared& shared, PanelState& state, double x,
                           double y) {
  (void)shared;
  mouseX_ = x;
  mouseY_ = y;
  state.presetOpen = 0;
  state.savePreset = false;
  state.renamePreset = false;
  state.deletePresetConfirm = false;
  state.presetText.clear();
  state.presetTextFresh = false;
  state.presetError.clear();
  state.presetOverwriteConfirm = false;
  for (const Widget& w : widgets_) {
    if (!hitWidget(w, x, y)) {
      continue;
    }
    if (w.kind != Kind::Knob && w.kind != Kind::Fader &&
        w.kind != Kind::Hold) {
      return;
    }
    editing_ = true;
    editParam_ = w.param;
    editText_.clear();
    // Anchor the field next to the control once; it must not follow the
    // pointer afterwards or it becomes impossible to click into.
    editBoxX_ = std::clamp(x + 16.0, 4.0, kPanelWidth - kEditW - 4.0);
    editBoxY_ = y - kEditH - 14.0;
    if (editBoxY_ < 4.0) {
      editBoxY_ = std::min(y + 20.0, kPanelHeight - kEditH - 4.0);
    }
    return;
  }
}

bool Panel::hitTextEntry(double x, double y) const {
  return editing_ && x >= editBoxX_ && x <= editBoxX_ + kEditW &&
         y >= editBoxY_ && y <= editBoxY_ + kEditH;
}

bool Panel::textKey(Shared& shared, PanelState& state, int key, char ch) {
  if (state.savePreset || state.renamePreset) {
    if (key == kTextEnter) return commitPresetName(shared, state);
    if (key == kTextEscape) {
      state.savePreset = false;
      state.renamePreset = false;
      state.presetText.clear();
      state.presetTextFresh = false;
      state.presetError.clear();
      state.presetOverwriteConfirm = false;
      state.presetOpen = 0;
      return true;
    }
    if (key == kTextBackspace) {
      state.presetError.clear();
      state.presetOverwriteConfirm = false;
      if (state.presetTextFresh) {
        state.presetText.clear();
        state.presetTextFresh = false;
      } else if (!state.presetText.empty()) {
        state.presetText.pop_back();
      }
      return true;
    }
    if (ch >= 32 && ch < 127) {
      state.presetError.clear();
      state.presetOverwriteConfirm = false;
      if (state.presetTextFresh) {
        state.presetText.clear();
        state.presetTextFresh = false;
      }
      if (state.presetText.size() < 60) state.presetText.push_back(ch);
    }
    return true;
  }
  if (!editing_) {
    return false;
  }
  if (key == kTextEnter) {
    return commitTextEntry(shared, state);
  }
  if (key == kTextEscape) {
    editing_ = false;
    editText_.clear();
    return true;
  }
  if (key == kTextBackspace) {
    if (!editText_.empty()) {
      editText_.pop_back();
    }
    return true;
  }
  if (ch >= 32 && ch < 127 && editText_.size() < 24) {
    editText_.push_back(ch);
  }
  return true;
}

bool Panel::commitTextEntry(Shared& shared, PanelState& state) {
  if (!editing_) {
    return false;
  }
  if (editText_.empty()) {
    editing_ = false;
    return false;
  }
  double value = 0.0;
  if (!parseParamValue(editParam_, editText_, &value)) {
    return false;
  }
  shared.set(editParam_, value);
  state.presetDirty = true;
  editing_ = false;
  editText_.clear();
  return true;
}

void Panel::drawValueBubble(cairo_t* cr, uint32_t param, double value) const {
  const Skin skin = skinFor(1);
  const std::string label = formatParamValue(param, value);
  constexpr double w = 92.0;
  constexpr double h = 20.0;
  const double x =
      std::clamp(mouseX_ + 14.0, 4.0, kPanelWidth - w - 4.0);
  const double y =
      std::clamp(mouseY_ - 34.0, 4.0, kPanelHeight - h - 4.0);
  roundRect(cr, x, y, w, h, 4);
  cairo_set_source_rgba(cr, 0.045, 0.05, 0.06, 0.96);
  cairo_fill(cr);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.16);
  cairo_set_line_width(cr, 1.0);
  roundRect(cr, x + 0.5, y + 0.5, w - 1, h - 1, 4);
  cairo_stroke(cr);
  text(cr, label.c_str(), x + w * 0.5, y + 14.0, 9.5, 1, skin.legend.r,
       skin.legend.g, skin.legend.b);
}

void Panel::drawTextEntry(cairo_t* cr, const Shared& shared) const {
  if (!editing_) {
    return;
  }
  const Skin skin = skinFor(1);
  const ParamSpec& spec = kParamSpecs[editParam_];
  const std::string current =
      formatParamValue(editParam_, shared.get(editParam_));
  const std::string shown =
      (editText_.empty() ? current : editText_) + "|";

  roundRect(cr, editBoxX_, editBoxY_, kEditW, kEditH, 4);
  cairo_set_source_rgba(cr, 0.035, 0.04, 0.05, 0.98);
  cairo_fill(cr);
  cairo_set_source_rgba(cr, skin.tabOn.r, skin.tabOn.g, skin.tabOn.b, 0.9);
  cairo_set_line_width(cr, 1.2);
  roundRect(cr, editBoxX_ + 0.5, editBoxY_ + 0.5, kEditW - 1, kEditH - 1, 4);
  cairo_stroke(cr);

  text(cr, spec.name, editBoxX_ + 8, editBoxY_ + 11, 8.0, 0,
       skin.legendDim.r, skin.legendDim.g, skin.legendDim.b);
  text(cr, shown.c_str(), editBoxX_ + 8, editBoxY_ + 24, 10.5, 0,
       editText_.empty() ? skin.legendDim.r : skin.legend.r,
       editText_.empty() ? skin.legendDim.g : skin.legend.g,
       editText_.empty() ? skin.legendDim.b : skin.legend.b);
}

bool Panel::handlePresetClick(Shared& shared, PanelState& state, double x,
                              double y) {
  if (state.savePreset || state.renamePreset) return true;
  if (y >= kPresetY && y <= kPresetY + kPresetH) {
    if (x >= kPresetX && x <= kPresetX + 36) {
      rescanUserPresets(state);
      const int next = state.presetIndex <= 0 ? 0 : state.presetIndex - 1;
      applyPreset(shared, state, next);
      return true;
    }
    if (x >= kPresetX + kPresetW - 36 && x <= kPresetX + kPresetW) {
      rescanUserPresets(state);
      const int next = state.presetIndex < 0 ? 0 : state.presetIndex + 1;
      applyPreset(shared, state, std::min(presetCount(state) - 1, next));
      return true;
    }
    if (x > kPresetX + 36 && x < kPresetX + kPresetW - 36) {
      state.presetOpen = state.presetOpen ? 0 : 1;
      state.deletePresetConfirm = false;
      state.presetError.clear();
      state.presetOverwriteConfirm = false;
      if (state.presetOpen) {
        rescanUserPresets(state);
        state.presetScroll = 0;
      }
      return true;
    }
  }
  if (!state.presetOpen) return false;
  const double h = kListVisible * kListRow + kListFooterH + 10;
  if (x < kPresetX || x > kPresetX + kPresetW || y < kListY || y > kListY + h) {
    state.presetOpen = 0;
    return true;
  }
  double rowY = kListY + 6 - state.presetScroll * kListRow;
  const double rowsBottom = kListY + kListVisible * kListRow + 6;
  const char* lastCategory = nullptr;
  for (int i : presetOrder(state)) {
    const char* category = presetCategory(state, i);
    if (!lastCategory || std::strcmp(lastCategory, category) != 0) {
      lastCategory = category;
      rowY += kListRow;
      if (rowY >= rowsBottom) break;
    }
    if (rowY < kListY) {
      rowY += kListRow;
      continue;
    }
    if (y >= rowY && y < rowY + kListRow) {
      applyPreset(shared, state, i);
      return true;
    }
    rowY += kListRow;
    if (rowY >= rowsBottom) break;
  }

  const double footerY = kListY + kListVisible * kListRow + 7;
  const double row2 = footerY + 30;
  const bool userCurrent = state.presetIndex >= kPresetCount &&
                           state.presetIndex < presetCount(state);
  const bool anyCurrent = state.presetIndex >= 0 &&
                          state.presetIndex < presetCount(state);
  const bool inRow1 = y >= footerY && y <= footerY + 24;
  const bool inRow2 = y >= row2 && y <= row2 + 24;

  if (inRow1 && x >= kPresetX + 8 && x <= kPresetX + 76) {
    state.savePreset = true;
    state.renamePreset = false;
    state.deletePresetConfirm = false;
    state.presetError.clear();
    state.presetOverwriteConfirm = false;
    state.presetText = userCurrent ? presetName(state, state.presetIndex)
                                   : "My Preset";
    state.presetTextFresh = true;
    return true;
  }
  if (anyCurrent && inRow1 && x >= kPresetX + 80 && x <= kPresetX + 164) {
    duplicatePreset(shared, state);
    state.presetOpen = 0;
    return true;
  }
  if (inRow1 && x >= kPresetX + kPresetW - 64 &&
      x <= kPresetX + kPresetW - 8) {
    state.presetOpen = 0;
    return true;
  }
  if (userCurrent && inRow2 && x >= kPresetX + 8 && x <= kPresetX + 64) {
    state.renamePreset = true;
    state.savePreset = false;
    state.deletePresetConfirm = false;
    state.presetError.clear();
    state.presetOverwriteConfirm = false;
    state.presetText = presetName(state, state.presetIndex);
    state.presetTextFresh = true;
    return true;
  }
  if (userCurrent && inRow2 && x >= kPresetX + 68 && x <= kPresetX + 126) {
    if (!state.deletePresetConfirm) {
      state.deletePresetConfirm = true;
      return true;
    }
    const std::string name = presetName(state, state.presetIndex);
    if (deleteUserPreset(userPresetDir(), name)) {
      reloadUserPresets(state);
      state.presetIndex = -1;
      state.presetDirty = true;
      setPresetNotice(state, "Deleted · " + name);
    }
    state.deletePresetConfirm = false;
    state.presetOpen = 0;
    return true;
  }
  state.deletePresetConfirm = false;
  if (anyCurrent &&
      ((userCurrent && inRow2 && x >= kPresetX + 130 &&
        x <= kPresetX + 186) ||
       (!userCurrent && inRow2 && x >= kPresetX + 8 &&
        x <= kPresetX + 64))) {
    exportPreset(shared, state);
    state.presetOpen = 0;
    return true;
  }
  return true;
}

void Panel::reloadUserPresets(PanelState& state) {
  state.userPresets = loadUserPresets(userPresetDir());
}

void Panel::rescanUserPresets(PanelState& state) {
  std::string selected;
  if (state.presetIndex >= kPresetCount &&
      state.presetIndex < presetCount(state)) {
    selected = presetName(state, state.presetIndex);
  }
  reloadUserPresets(state);
  if (state.presetIndex < kPresetCount) return;
  int found = -1;
  for (int i = 0; i < static_cast<int>(state.userPresets.size()); ++i) {
    if (state.userPresets[static_cast<size_t>(i)].name == selected) {
      found = kPresetCount + i;
      break;
    }
  }
  state.presetIndex = found;
  if (found < 0) state.presetDirty = false;
}

void Panel::setPresetNotice(PanelState& state, const std::string& text) const {
  state.presetNotice = text;
  state.presetNoticeUntil = nowMs() + 3500.0;
}

void Panel::duplicatePreset(Shared& shared, PanelState& state) {
  const int index = state.presetIndex;
  if (index < 0 || index >= presetCount(state)) return;
  std::vector<double> values;
  std::string base;
  if (index >= kPresetCount) {
    const int user = index - kPresetCount;
    if (user < 0 || user >= static_cast<int>(state.userPresets.size())) return;
    values = state.userPresets[static_cast<size_t>(user)].values;
    base = state.userPresets[static_cast<size_t>(user)].name;
  } else {
    values.reserve(P_COUNT);
    for (uint32_t i = 0; i < P_COUNT; ++i) values.push_back(shared.get(i));
    base = kPresets[index].name;
  }
  const std::string name =
      uniquePresetName(userPresetDir(), base + " copy");
  if (!writeUserPreset(userPresetDir(), name, values)) {
    setPresetNotice(state, "Duplicate failed");
    return;
  }
  reloadUserPresets(state);
  int found = -1;
  for (int i = 0; i < static_cast<int>(state.userPresets.size()); ++i) {
    if (state.userPresets[static_cast<size_t>(i)].name == name) {
      found = kPresetCount + i;
      break;
    }
  }
  state.presetIndex = found;
  state.presetDirty = false;
  setPresetNotice(state, "Duplicated · " + name);
}

void Panel::exportPreset(const Shared& shared, PanelState& state) const {
  const int index = state.presetIndex;
  if (index < 0 || index >= presetCount(state)) return;
  std::vector<double> values;
  values.reserve(P_COUNT);
  for (uint32_t i = 0; i < P_COUNT; ++i) values.push_back(shared.get(i));
  const std::string name = presetName(state, index);
  if (!writeUserPreset(userPresetExportDir(), name, values)) {
    setPresetNotice(state, "Export failed");
    return;
  }
  setPresetNotice(state, "Exported · " + name);
}

bool Panel::importPresetFile(Shared& shared, PanelState& state,
                             const std::string& path) {
  UserPreset preset;
  if (!readUserPresetFile(path, preset)) {
    setPresetNotice(state, "Not a Suite Channel Focus preset");
    return false;
  }
  const std::string name = uniquePresetName(userPresetDir(), preset.name);
  if (!writeUserPreset(userPresetDir(), name, preset.values)) {
    setPresetNotice(state, "Import failed");
    return false;
  }
  reloadUserPresets(state);
  int found = -1;
  for (int i = 0; i < static_cast<int>(state.userPresets.size()); ++i) {
    if (state.userPresets[static_cast<size_t>(i)].name == name) {
      found = kPresetCount + i;
      break;
    }
  }
  if (found >= 0) applyPreset(shared, state, found);
  state.presetError.clear();
  state.presetOpen = 0;
  setPresetNotice(state, "Imported · " + name);
  return true;
}

bool Panel::importDroppedFile(Shared& shared, PanelState& state,
                              const std::string& path) {
  std::string ext = std::filesystem::path(path).extension().string();
  std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  if (ext == kUserPresetExt) return importPresetFile(shared, state, path);
  return false;
}

bool Panel::commitPresetName(Shared& shared, PanelState& state) {
  const std::string name = sanitizePresetName(state.presetText);
  if (name.empty()) return false;
  const std::filesystem::path target =
      userPresetDir() / (name + kUserPresetExt);
  std::error_code ec;
  const bool exists = std::filesystem::exists(target, ec) && !ec;
  if (state.savePreset) {
    const std::string current =
        state.presetIndex >= kPresetCount
            ? presetName(state, state.presetIndex)
            : "";
    if (exists && name != current && !state.presetOverwriteConfirm) {
      state.presetError = "Name in use · Enter again to overwrite";
      state.presetOverwriteConfirm = true;
      return false;
    }
    if (!saveUserPreset(userPresetDir(), name, shared)) {
      state.presetError = "Could not write the preset file";
      return false;
    }
    reloadUserPresets(state);
    int index = -1;
    for (int i = 0; i < static_cast<int>(state.userPresets.size()); ++i) {
      if (state.userPresets[static_cast<size_t>(i)].name == name) {
        index = kPresetCount + i;
        break;
      }
    }
    state.presetIndex = index;
    state.presetDirty = false;
    setPresetNotice(state, "Saved · " + name);
  } else if (state.renamePreset) {
    const int user = state.presetIndex - kPresetCount;
    if (user < 0 || user >= static_cast<int>(state.userPresets.size())) {
      return false;
    }
    const std::string oldName =
        state.userPresets[static_cast<size_t>(user)].name;
    if (exists && name != oldName) {
      state.presetError = "Name already in use";
      return false;
    }
    const std::vector<double> values =
        state.userPresets[static_cast<size_t>(user)].values;
    if (!renameUserPreset(userPresetDir(), oldName, name, values)) {
      state.presetError = "Could not rename the preset file";
      return false;
    }
    reloadUserPresets(state);
    int index = -1;
    for (int i = 0; i < static_cast<int>(state.userPresets.size()); ++i) {
      if (state.userPresets[static_cast<size_t>(i)].name == name) {
        index = kPresetCount + i;
        break;
      }
    }
    state.presetIndex = index;
    setPresetNotice(state, "Renamed · " + name);
  }
  state.savePreset = false;
  state.renamePreset = false;
  state.deletePresetConfirm = false;
  state.presetOpen = 0;
  state.presetText.clear();
  state.presetTextFresh = false;
  state.presetError.clear();
  state.presetOverwriteConfirm = false;
  return true;
}

void Panel::drawBody(cairo_t* cr, const Shared& shared,
                     const PanelState& state) const {
  const Rgb lightInk{0.95, 0.93, 0.86};
  const Rgb lightDim{0.80, 0.78, 0.72};
  const Rgb darkInk{0.10, 0.10, 0.11};
  const Rgb darkDim{0.27, 0.27, 0.27};

  // Dark console chassis around the modules.
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, 70, 0, 670);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.12, 0.14, 0.20);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.065, 0.075, 0.11);
  roundRect(cr, 12, 70, 976, 600, 7);
  cairo_set_source(cr, pat);
  cairo_fill(cr);
  cairo_pattern_destroy(pat);
  if (grain_) {
    cairo_pattern_t* grain = cairo_pattern_create_for_surface(grain_);
    cairo_pattern_set_extend(grain, CAIRO_EXTEND_REPEAT);
    cairo_save(cr);
    cairo_rectangle(cr, 13, 71, 974, 598);
    cairo_clip(cr);
    cairo_set_source(cr, grain);
    cairo_paint_with_alpha(cr, 0.018);
    cairo_restore(cr);
    cairo_pattern_destroy(grain);
  }
  cairo_set_line_width(cr, 1.0);
  setRgb(cr, {1, 1, 1}, 0.13);
  roundRect(cr, 12.5, 70.5, 975, 599, 7);
  cairo_stroke(cr);

  auto pod = [&](double x, double y, double w, double h, bool grey,
                 const char* title, bool titleDark) {
    const Rgb top = grey ? Rgb{0.69, 0.69, 0.67} : Rgb{0.24, 0.30, 0.46};
    const Rgb bot = grey ? Rgb{0.55, 0.55, 0.53} : Rgb{0.17, 0.22, 0.36};
    cairo_pattern_t* p = cairo_pattern_create_linear(0, y, 0, y + h);
    cairo_pattern_add_color_stop_rgb(p, 0.0, top.r, top.g, top.b);
    cairo_pattern_add_color_stop_rgb(p, 1.0, bot.r, bot.g, bot.b);
    roundRect(cr, x, y, w, h, 5);
    cairo_set_source(cr, p);
    cairo_fill(cr);
    cairo_pattern_destroy(p);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1, 1, 1, grey ? 0.38 : 0.20);
    roundRect(cr, x + 0.5, y + 0.5, w - 1, h - 1, 5);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.40);
    cairo_move_to(cr, x + 5, y + h - 0.5);
    cairo_line_to(cr, x + w - 5, y + h - 0.5);
    cairo_stroke(cr);
    if (title && *title) {
      const Rgb ink = titleDark ? darkInk : lightInk;
      text(cr, title, x + 8, y + 16, 8.5, 0, ink.r, ink.g, ink.b);
    }
  };

  // Module chassis: blue-slate dynamics, grey gate, blue filters, blue/grey
  // equaliser, dark meter bay and grey output fader bay.
  pod(22, 82, 176, 326, false, "ISA 130 COMPRESSOR", false);
  pod(204, 82, 146, 326, true, "GATE / EXPANDER", true);
  pod(22, 416, 328, 244, false, "DYNAMICS FILTERS / PEAK", false);
  pod(360, 82, 288, 108, false, "FILTERS", false);
  pod(360, 198, 288, 462, false, nullptr, false);
  // The equaliser's HF/LF half and bottom switch strip form one clean grey
  // L-shape clipped to the rounded blue pod, so no seams cross the modules.
  {
    cairo_save(cr);
    roundRect(cr, 360.5, 198.5, 287.0, 461.0, 4.5);
    cairo_clip(cr);
    cairo_pattern_t* p = cairo_pattern_create_linear(0, 198, 0, 660);
    cairo_pattern_add_color_stop_rgb(p, 0.0, 0.69, 0.69, 0.67);
    cairo_pattern_add_color_stop_rgb(p, 1.0, 0.55, 0.55, 0.53);
    cairo_rectangle(cr, 504, 198, 144, 462);
    cairo_set_source(cr, p);
    cairo_fill(cr);
    cairo_rectangle(cr, 360, 584, 144, 76);
    cairo_set_source(cr, p);
    cairo_fill(cr);
    cairo_pattern_destroy(p);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.34);
    cairo_move_to(cr, 504.5, 198);
    cairo_line_to(cr, 504.5, 584.5);
    cairo_stroke(cr);
    cairo_move_to(cr, 360, 584.5);
    cairo_line_to(cr, 648, 584.5);
    cairo_stroke(cr);
    cairo_restore(cr);
  }
  pod(660, 82, 316, 108, false, nullptr, false);
  pod(660, 198, 122, 462, false, nullptr, false);
  pod(788, 198, 188, 462, true, nullptr, true);

  // Band captions.
  text(cr, "HMF", 372, 224, 11.0, 0, lightInk.r, lightInk.g, lightInk.b);
  text(cr, "LMF", 372, 416, 11.0, 0, lightInk.r, lightInk.g, lightInk.b);
  text(cr, "HF", 516, 224, 11.0, 0, darkInk.r, darkInk.g, darkInk.b);
  text(cr, "LF", 516, 416, 11.0, 0, darkInk.r, darkInk.g, darkInk.b);

  // Dynamic-filter note and output legends.
  text(cr, "PEAK FILTER  ·  60 Hz - 600 Hz  ·  x10 = 600 Hz - 6 kHz",
       36, 528, 7.2, 0, lightDim.r, lightDim.g, lightDim.b);
  text(cr, "OUTPUT", 858, 220, 9.0, 1, darkInk.r, darkInk.g, darkInk.b);
  text(cr, "OVERSAMPLE", 924, 590, 7.0, 1, darkDim.r, darkDim.g, darkDim.b);

  // GR meters on the dark bay.
  auto grMeter = [&](double x, double y, double w, double h, float gr,
                     double maxGr, Rgb colour, const char* label) {
    roundRect(cr, x, y, w, h, 3);
    cairo_set_source_rgba(cr, 0.015, 0.02, 0.03, 0.96);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.12);
    roundRect(cr, x + 0.5, y + 0.5, w - 1, h - 1, 3);
    cairo_stroke(cr);

    constexpr int kSegments = 15;
    const double top = y + 5.0;
    const double bottom = y + h - 5.0;
    const double segH = (bottom - top) / kSegments;
    const double f = clamp01(static_cast<double>(gr) / maxGr);
    for (int i = 0; i < kSegments; ++i) {
      const double sy = top + i * segH;
      const bool lit = f * kSegments > static_cast<double>(i);
      roundRect(cr, x + 5, sy + 1.2, w - 10, segH - 2.4, 1.5);
      if (lit) {
        setRgb(cr, colour, 0.98);
      } else {
        setRgb(cr, mix(colour, {0, 0, 0}, 0.80), 0.65);
      }
      cairo_fill(cr);
    }
    text(cr, label, x + w * 0.5, y + h + 12, 8.0, 1, lightInk.r, lightInk.g,
         lightInk.b);
  };
  grMeter(672, 232, 38, 168, state.grDb, 24.0, {0.98, 0.60, 0.16}, "COMP");
  grMeter(718, 232, 38, 168, state.gateGrDb, 40.0, {0.35, 0.86, 0.46},
          "GATE");

  // Output meters under the GR pair.
  drawLevelMeter(cr, 674, 438, 94, 186, state.outLevelL, state.outLevelR,
                 -60.0, 6.0, true);
  text(cr, "OUTPUT", 721, 640, 8.5, 1, lightInk.r, lightInk.g, lightInk.b);

  // Small footer line.
  text(cr, "Suite Channel Focus  ·  Focusrite-console channel strip", 500,
       678, 8.0, 1, 0.72, 0.74, 0.80);
  (void)shared;
}

void Panel::drawWidget(cairo_t* cr, const Widget& w, const Shared& shared,
                       const PanelState& state) const {
  const int colour = currentColour(shared);
  const Skin skin = skinFor(colour);
  switch (w.kind) {
    case Kind::Power: {
      const bool on = shared.get(P_ENABLED) > 0.5;
      cairo_arc(cr, w.x, w.y, w.r, 0, 2 * kPi);
      setRgb(cr, {0.12, 0.12, 0.12});
      cairo_fill(cr);
      cairo_arc(cr, w.x, w.y, w.r - 1.5, 0, 2 * kPi);
      setRgb(cr, on ? Rgb{0.36, 0.86, 0.46} : Rgb{0.42, 0.42, 0.42});
      cairo_set_line_width(cr, 2.2);
      cairo_new_path(cr);
      cairo_arc(cr, w.x, w.y, 7, -kPi / 2 + 0.6, -kPi / 2 + 2 * kPi - 0.6);
      cairo_stroke(cr);
      cairo_move_to(cr, w.x, w.y - 9);
      cairo_line_to(cr, w.x, w.y - 1);
      cairo_stroke(cr);
      break;
    }
    case Kind::ModelTab: {
      const bool selected =
          std::fabs(shared.get(P_COLOR_MODEL) - w.value) < 0.5;
      roundRect(cr, w.x, w.y, w.w, w.h, 4);
      setRgb(cr, selected ? skin.tabOn : skin.tabOff);
      cairo_fill(cr);
      const Rgb tc = selected ? skin.tabTextOn : skin.tabTextOff;
      text(cr, w.label, w.x + w.w * 0.5, w.y + w.h * 0.5 + 4.5, 10.5, 1,
           tc.r, tc.g, tc.b);
      break;
    }
    case Kind::Knob:
      drawKnob(cr, w, knobValue(shared, w));
      break;
    case Kind::Button:
      drawButton(cr, w, isLit(shared, w));
      break;
    case Kind::Led:
      drawLed(cr, w, shared);
      break;
    case Kind::Toggle:
      drawToggle(cr, w, shared.get(w.param) > 0.5);
      break;
    case Kind::Pill:
      drawPill(cr, w, shared.get(w.param) > 0.5);
      break;
    case Kind::Bus: {
      const int v = std::clamp(static_cast<int>(shared.get(P_BUS) + 0.5), 0, 8);
      char buf[24];
      std::snprintf(buf, sizeof(buf), "BUS %s", kBusLabels[v]);
      Widget copy = w;
      copy.label = buf;
      drawPill(cr, copy, v != 0);
      break;
    }
    case Kind::Cycle: {
      static const char* const kOsNames[] = {"OS OFF", "OS 2X", "OS 4X"};
      const int v = std::clamp(static_cast<int>(shared.get(w.param) + 0.5),
                               0, 2);
      Widget copy = w;
      if (w.param == P_COLOR_MODEL) {
        static const char* const kVoiceNames[] = {"VALVE", "CONSOLE", "BUS",
                                                   "TAPE", "XFMR"};
        copy.label = kVoiceNames[std::clamp(v, 0, 4)];
        drawPill(cr, copy, true);
      } else {
        copy.label = kOsNames[v];
        drawPill(cr, copy, v != 0);
      }
      break;
    }
    case Kind::Fader:
      drawFader(cr, w, knobValue(shared, w));
      break;
    case Kind::AB:
      drawButton(cr, w, state.activeAB == static_cast<int>(w.value));
      break;
    case Kind::Copy:
      drawButton(cr, w, flashLit(copyFlash_));
      break;
    case Kind::Paste:
      drawButton(cr, w, flashLit(pasteFlash_));
      break;
    case Kind::Hold: {
      std::string label =
          "HOLD " + formatParamValue(P_GATE_HOLD, shared.get(P_GATE_HOLD));
      Widget copy = w;
      copy.label = label.c_str();
      drawPill(cr, copy, shared.get(P_GATE_HOLD) > 0.001);
      break;
    }
  }
}

void Panel::drawKnob(cairo_t* cr, const Widget& w, double value) const {
  const Skin skin = skinFor(1);
  const KnobPalette pal = paletteFor(w.param, w.blackEq);
  const Rgb legend = w.onSilver ? Rgb{0.13, 0.14, 0.15} : skin.legend;
  const Rgb legendDim = w.onSilver ? Rgb{0.30, 0.31, 0.33} : skin.legendDim;
  const double cx = w.x;
  const double cy = w.y;
  const double r = w.r;

  setRgb(cr, legendDim, 0.55);
  cairo_set_line_width(cr, 1.0);
  for (int i = 0; i <= 10; ++i) {
    const double a = knobAngle(i / 10.0);
    cairo_move_to(cr, cx + std::cos(a) * r * 1.10,
                  cy + std::sin(a) * r * 1.10);
    cairo_line_to(cr, cx + std::cos(a) * r * 1.19,
                  cy + std::sin(a) * r * 1.19);
    cairo_stroke(cr);
  }

  const ParamSpec& spec = kParamSpecs[w.param];
  if (w.scale.empty() && !spec.stepped) {
    const double a0 = knobAngle(0.0);
    const double a1 = knobAngle(1.0);
    text(cr, "\u2212", cx + std::cos(a0) * (r * 1.44),
         cy + std::sin(a0) * (r * 1.44) + 4, 12, 1, legendDim.r,
         legendDim.g, legendDim.b);
    text(cr, "+", cx + std::cos(a1) * (r * 1.44),
         cy + std::sin(a1) * (r * 1.44) + 4, 12, 1, legendDim.r,
         legendDim.g, legendDim.b);
  }

  const size_t n = w.scale.size();
  for (size_t i = 0; i < n; ++i) {
    const double f = n > 1 ? static_cast<double>(i) / (n - 1) : 0.0;
    const double a = knobAngle(f);
    const double lx = cx + std::cos(a) * (r * w.scaleRadius);
    const double ly = cy + std::sin(a) * (r * w.scaleRadius);
    text(cr, w.scale[i], lx, ly + 4, 9.0, 1, legend.r, legend.g,
         legend.b);
  }

  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.18);
  cairo_arc(cr, cx + 0.5, cy + 1.5, r * 1.03, 0, 2 * kPi);
  cairo_fill(cr);

  cairo_pattern_t* body = cairo_pattern_create_linear(0, cy - r, 0, cy + r);
  const Rgb top = mix(skin.knobSkirt, {1, 1, 1}, 0.16);
  const Rgb bot = mix(skin.knobSkirt, {0, 0, 0}, 0.30);
  cairo_pattern_add_color_stop_rgb(body, 0.0, top.r, top.g, top.b);
  cairo_pattern_add_color_stop_rgb(body, 1.0, bot.r, bot.g, bot.b);
  cairo_arc(cr, cx, cy, r, 0, 2 * kPi);
  cairo_set_source(cr, body);
  cairo_fill(cr);
  cairo_pattern_destroy(body);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.45);
  cairo_arc(cr, cx, cy, r - 0.5, 0, 2 * kPi);
  cairo_stroke(cr);

  cairo_pattern_t* cap = cairo_pattern_create_radial(
      cx - r * 0.35, cy - r * 0.40, r * 0.05, cx, cy, r * 0.98);
  const Rgb hi = mix(pal.cap, {1, 1, 1}, 0.24);
  cairo_pattern_add_color_stop_rgb(cap, 0.0, hi.r, hi.g, hi.b);
  cairo_pattern_add_color_stop_rgb(cap, 0.75, pal.cap.r, pal.cap.g,
                                   pal.cap.b);
  cairo_pattern_add_color_stop_rgb(cap, 1.0, pal.edge.r,
                                   pal.edge.g, pal.edge.b);
  cairo_arc(cr, cx, cy, r * 0.82, 0, 2 * kPi);
  cairo_set_source(cr, cap);
  cairo_fill(cr);
  cairo_pattern_destroy(cap);

  const ParamSpec& spec2 = kParamSpecs[w.param];
  const double vmax = w.steps > 1 ? w.steps - 1 : spec2.max;
  const double span = vmax - spec2.min;
  const double frac =
      span > 0.0 ? (std::min(value, vmax) - spec2.min) / span : 0.0;
  const double a = knobAngle(clamp01(frac));
  cairo_set_line_width(cr, 2.0);
  setRgb(cr, pal.indicator);
  cairo_move_to(cr, cx + std::cos(a) * r * 0.26,
                cy + std::sin(a) * r * 0.26);
  cairo_line_to(cr, cx + std::cos(a) * r * 0.78,
                cy + std::sin(a) * r * 0.78);
  cairo_stroke(cr);

  const double labelY =
      w.labelY > 0.0
          ? w.labelY
          : (w.labelBelow ? cy + r * 1.44 + 18 : cy - r * 1.44 - 16);
  text(cr, w.label, cx, labelY, 8.2, 1, legend.r, legend.g,
       legend.b);
}

void Panel::drawLed(cairo_t* cr, const Widget& w, const Shared& shared) const {
  const bool choice = w.steps > 1;
  const bool lit = choice ? std::fabs(shared.get(w.param) - w.value) < 0.5
                          : shared.get(w.param) > 0.5;
  Rgb colour{0.93, 0.16, 0.12};
  switch (w.param) {
    case P_GATE_IN:
      colour = {0.20, 0.90, 0.55};
      break;
    case P_POLARITY:
    case P_THD:
    case P_COMP_AUTO:
    case P_DEESS_LISTEN:
    case P_LM_X3:
    case P_HM_X3:
    case P_PEAK_X10:
    case P_HPF_X3:
    case P_LPF_DIV3:
      colour = {0.97, 0.72, 0.16};
      break;
    case P_COMP_IN:
    case P_FILTER_COMP:
      colour = {0.96, 0.64, 0.16};
      break;
    case P_FILTER_GATE:
      colour = {0.12, 0.74, 0.80};
      break;
    case P_LIMITER_ON:
      colour = {0.25, 0.88, 0.46};
      break;
    case P_GATE_MODE:
      colour = w.value < 0.5 ? Rgb{0.10, 0.70, 0.80}
                             : (w.value < 1.5 ? Rgb{0.20, 0.88, 0.52}
                                              : Rgb{0.93, 0.16, 0.12});
      break;
    default:
      colour = {0.95, 0.15, 0.10};
      break;
  }

  const double cx = w.x + w.w * 0.5;
  const double cy = w.y + 13.0;
  const double r = std::min({10.0, w.w * 0.20, w.h * 0.28});
  // Recessed chrome bezel.
  cairo_arc(cr, cx, cy + 0.8, r + 3.2, 0, 2 * kPi);
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.50);
  cairo_fill(cr);
  cairo_arc(cr, cx, cy, r + 2.6, 0, 2 * kPi);
  setRgb(cr, {0.33, 0.34, 0.36});
  cairo_fill(cr);
  cairo_arc(cr, cx, cy, r + 1.6, 0, 2 * kPi);
  setRgb(cr, {0.12, 0.12, 0.13});
  cairo_fill(cr);

  if (lit) {
    cairo_arc(cr, cx, cy, r + 3.2, 0, 2 * kPi);
    setRgb(cr, colour, 0.22);
    cairo_fill(cr);
    cairo_arc(cr, cx, cy, r + 0.6, 0, 2 * kPi);
    setRgb(cr, colour, 0.98);
    cairo_fill(cr);
    cairo_arc(cr, cx - r * 0.28, cy - r * 0.32, r * 0.38, 0, 2 * kPi);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.52);
    cairo_fill(cr);
  } else {
    cairo_arc(cr, cx, cy, r + 0.6, 0, 2 * kPi);
    setRgb(cr, mix(colour, {0.10, 0.10, 0.11}, 0.76), 0.92);
    cairo_fill(cr);
    cairo_arc(cr, cx - r * 0.25, cy - r * 0.30, r * 0.32, 0, 2 * kPi);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.16);
    cairo_fill(cr);
  }

  const Rgb ink = w.onSilver ? Rgb{0.10, 0.10, 0.11} : Rgb{0.95, 0.93, 0.86};
  const char* label = w.label ? w.label : "";
  double fs = 7.4;
  cairo_set_font_face(cr, font_);
  cairo_set_font_size(cr, fs);
  cairo_text_extents_t ext;
  cairo_text_extents(cr, label, &ext);
  const double maxW = w.w - 2.0;
  if (ext.width > maxW && ext.width > 0.0) {
    fs = std::max(5.2, fs * maxW / ext.width);
  }
  text(cr, label, cx, w.y + w.h - 4.0, fs, 1, ink.r, ink.g, ink.b);
}

void Panel::drawPill(cairo_t* cr, const Widget& w, bool on) const {
  const Skin skin = skinFor(1);
  const Rgb off = w.onSilver ? Rgb{0.40, 0.42, 0.45} : skin.btnOff;
  const Rgb offText = w.onSilver ? Rgb{0.12, 0.13, 0.14} : skin.btnText;
  roundRect(cr, w.x, w.y, w.w, w.h, 5);
  setRgb(cr, on ? skin.btnOn : off);
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.0);
  setRgb(cr, {0.0, 0.0, 0.0}, 0.35);
  roundRect(cr, w.x + 0.5, w.y + 0.5, w.w - 1.0, w.h - 1.0, 5);
  cairo_stroke(cr);
  const Rgb tc = on ? skin.btnTextOn : offText;
  text(cr, w.label, w.x + w.w * 0.5, w.y + w.h * 0.5 + 3.5, 9.0, 1, tc.r,
       tc.g, tc.b);
}

void Panel::drawButton(cairo_t* cr, const Widget& w, bool lit) const {
  const Skin skin = skinFor(1);
  const Rgb base =
      lit ? skin.btnOn : (w.onSilver ? Rgb{0.40, 0.42, 0.45} : skin.btnOff);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, w.y, 0, w.y + w.h);
  const Rgb hi = mix(base, {1, 1, 1}, lit ? 0.10 : 0.07);
  const Rgb lo = mix(base, {0, 0, 0}, 0.10);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, hi.r, hi.g, hi.b);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, lo.r, lo.g, lo.b);
  roundRect(cr, w.x, w.y, w.w, w.h, 3);
  cairo_set_source(cr, pat);
  cairo_fill(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, mix(base, lit ? Rgb{1, 1, 1} : Rgb{0, 0, 0}, 0.35), 0.9);
  cairo_set_line_width(cr, 1.0);
  roundRect(cr, w.x + 0.5, w.y + 0.5, w.w - 1, w.h - 1, 3);
  cairo_stroke(cr);
  const Rgb tc =
      lit ? skin.btnTextOn
          : (w.onSilver ? Rgb{0.12, 0.13, 0.14} : skin.btnText);
  text(cr, w.label, w.x + w.w * 0.5, w.y + w.h * 0.5 + 4, 10.0, 1, tc.r,
       tc.g, tc.b);
}

void Panel::drawToggle(cairo_t* cr, const Widget& w, bool on) const {
  const Skin skin = skinFor(1);
  roundRect(cr, w.x - w.w * 0.5, w.y, w.w, w.h, 4);
  setRgb(cr, mix(skin.knobSkirt, {0, 0, 0}, 0.3));
  cairo_fill(cr);
  const double leverY = on ? w.y + 12 : w.y + w.h - 12;
  cairo_arc(cr, w.x, leverY, 8, 0, 2 * kPi);
  setRgb(cr, skin.knobCap);
  cairo_fill(cr);
  if (w.buttonText.size() >= 2) {
    text(cr, w.buttonText[0], w.x, w.y - 6, 9.0, 1, skin.legend.r,
         skin.legend.g, skin.legend.b);
    text(cr, w.buttonText[1], w.x, w.y + w.h + 13, 9.0, 1, skin.legend.r,
         skin.legend.g, skin.legend.b);
  }
}

void Panel::drawFader(cairo_t* cr, const Widget& w, double value) const {
  const Skin skin = skinFor(1);
  const Rgb ink = w.onSilver ? Rgb{0.16, 0.16, 0.17} : skin.legendDim;
  const double lineA = w.onSilver ? 0.38 : 0.14;
  const double cx = w.x + w.w * 0.5;
  const double top = w.y + kFaderInset;
  const double bottom = w.y + w.h - kFaderInset;
  const double f = clamp01(value);
  const double hy = bottom - f * (bottom - top);

  // Long fader scale, like the reference's centre-section fader.
  if (w.onSilver) {
    cairo_set_source_rgba(cr, 0, 0, 0, lineA);
  } else {
    cairo_set_source_rgba(cr, 1, 1, 1, lineA);
  }
  cairo_set_line_width(cr, 1.0);
  cairo_move_to(cr, cx - 34, top);
  cairo_line_to(cr, cx - 34, bottom);
  cairo_stroke(cr);
  for (int i = 0; i <= 8; ++i) {
    const double frac = i / 8.0;
    const double ty = bottom - frac * (bottom - top);
    const double len = (i == 4) ? 11.0 : 5.0;
    cairo_move_to(cr, cx - 34, ty);
    cairo_line_to(cr, cx - 34 + len, ty);
    cairo_stroke(cr);
  }
  if (w.onSilver) {
    cairo_set_source_rgba(cr, 0, 0, 0, 0.38);
  } else {
    cairo_set_source_rgba(cr, 1, 1, 1, 0.16);
  }
  cairo_move_to(cr, cx - 36, (top + bottom) * 0.5);
  cairo_line_to(cr, cx + 30, (top + bottom) * 0.5);
  cairo_stroke(cr);

  // Dark groove with a thin centre line; the Reapertips-style thumb is a
  // dark cap with a light, ribbed grip rather than a plastic knob.
  roundRect(cr, cx - 7, top, 14, bottom - top, 4);
  setRgb(cr, {0.035, 0.038, 0.045}, 0.98);
  cairo_fill(cr);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.08);
  cairo_move_to(cr, cx - 6.5, top + 4);
  cairo_line_to(cr, cx - 6.5, bottom - 4);
  cairo_stroke(cr);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.9);
  cairo_move_to(cr, cx, top + 4);
  cairo_line_to(cr, cx, bottom - 4);
  cairo_stroke(cr);

  // Thumb: 27x53, matching the Reapertips MCP volume thumb. Dark outer cap,
  // light inset grip and horizontal ribs.
  constexpr double kHandleW = 27.0;
  constexpr double kHandleH = 53.0;
  roundRect(cr, cx - kHandleW * 0.5, hy - kHandleH * 0.5, kHandleW,
            kHandleH, 4);
  cairo_pattern_t* cap =
      cairo_pattern_create_linear(0, hy - kHandleH * 0.5, 0,
                                  hy + kHandleH * 0.5);
  cairo_pattern_add_color_stop_rgb(cap, 0.0, 0.22, 0.23, 0.25);
  cairo_pattern_add_color_stop_rgb(cap, 1.0, 0.075, 0.08, 0.09);
  cairo_set_source(cr, cap);
  cairo_fill(cr);
  cairo_pattern_destroy(cap);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.20);
  roundRect(cr, cx - kHandleW * 0.5 + 0.5, hy - kHandleH * 0.5 + 0.5,
            kHandleW - 1.0, kHandleH - 1.0, 4);
  cairo_stroke(cr);

  roundRect(cr, cx - 7.5, hy - 18, 15, 36, 3);
  cairo_set_source_rgba(cr, 0.80, 0.82, 0.84, 0.98);
  cairo_fill(cr);
  cairo_set_source_rgba(cr, 0.12, 0.13, 0.14, 0.70);
  cairo_set_line_width(cr, 1.0);
  for (int i = -5; i <= 5; ++i) {
    const double ly = hy + i * 3.0;
    cairo_move_to(cr, cx - 5, ly);
    cairo_line_to(cr, cx + 5, ly);
    cairo_stroke(cr);
  }

  struct FaderMark {
    const char* label;
    double value;
  };
  const FaderMark marks[] = {{"+12", 1.0},    {"+6", 0.875}, {"0", 0.75},
                             {"-12", 0.4732}, {"-24", 0.2986}, {"OFF", 0.0}};
  for (const FaderMark& mark : marks) {
    const double ty = bottom - mark.value * (bottom - top);
    text(cr, mark.label, cx + 28, ty + 3, 7.5, 0, ink.r, ink.g, ink.b);
  }
}

void Panel::drawLevelMeter(cairo_t* cr, double x, double y, double w, double h,
                           double dbL, double dbR, double minDb,
                           double maxDb, bool labelsRight) const {
  const Skin skin = skinFor(1);
  roundRect(cr, x, y, w, h, 3);
  cairo_set_source_rgba(cr, 0.02, 0.02, 0.03, 0.95);
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
  roundRect(cr, x + 0.5, y + 0.5, w - 1, h - 1, 3);
  cairo_stroke(cr);

  constexpr int kSegments = 18;
  const double top = y + 4.0;
  const double bottom = y + h - 4.0;
  const double segH = (bottom - top) / kSegments;

  auto bar = [&](double bx, double db) {
    for (int i = 0; i < kSegments; ++i) {
      const double sy = bottom - (i + 1) * segH;
      const double segDb =
          minDb + (maxDb - minDb) * (i + 1) / kSegments;
      const bool lit = db >= segDb;
      roundRect(cr, bx, sy + 1, 16, segH - 2, 1.5);
      if (lit) {
        if (segDb >= -1.0) {
          setRgb(cr, {0.96, 0.30, 0.22}, 0.98);
        } else if (segDb >= -6.0) {
          setRgb(cr, {0.96, 0.78, 0.25}, 0.98);
        } else {
          setRgb(cr, {0.35, 0.84, 0.42}, 0.98);
        }
      } else {
        setRgb(cr, {0.07, 0.08, 0.09}, 0.9);
      }
      cairo_fill(cr);
    }
  };
  bar(x + 5, dbL);
  bar(x + w - 21, dbR);

  if (labelsRight) {
    const double marks[] = {0.0, -6.0, -12.0, -24.0, -48.0};
    for (double marked : marks) {
      if (marked < minDb || marked > maxDb) {
        continue;
      }
      const double f = (marked - minDb) / (maxDb - minDb);
      const double ly = bottom - f * (bottom - top);
      cairo_set_source_rgba(cr, 1, 1, 1, 0.16);
      cairo_move_to(cr, x + 2, ly);
      cairo_line_to(cr, x + w - 2, ly);
      cairo_stroke(cr);
      char label[16];
      std::snprintf(label, sizeof(label), "%.0f", marked);
      text(cr, label, x + w + 2, ly + 3, 7.0, 0, skin.legendDim.r,
           skin.legendDim.g, skin.legendDim.b);
    }
  }
}

void Panel::tick(const Shared& shared, PanelState& state) const {
  state.grDb = shared.grDb.load(std::memory_order_relaxed);
  state.gateGrDb = shared.gateGrDb.load(std::memory_order_relaxed);
  state.inLevelL = shared.inPeakLDb.load(std::memory_order_relaxed);
  state.inLevelR = shared.inPeakRDb.load(std::memory_order_relaxed);
  state.outLevelL = shared.outPeakLDb.load(std::memory_order_relaxed);
  state.outLevelR = shared.outPeakRDb.load(std::memory_order_relaxed);
  state.inLevel = std::max(state.inLevelL, state.inLevelR);
  state.outLevel = std::max(state.outLevelL, state.outLevelR);
  state.outPeakHold = std::max(state.outPeakHold - 0.25f, state.outLevel);
}

// ---------------------------------------------------------------------------
// Interaction
// ---------------------------------------------------------------------------

bool Panel::hitWidget(const Widget& w, double x, double y) const {
  switch (w.kind) {
    case Kind::Knob:
    case Kind::Power: {
      const double dx = x - w.x;
      const double dy = y - w.y;
      return dx * dx + dy * dy <= w.r * w.r * 1.35;
    }
    case Kind::Toggle:
      return x >= w.x - w.w * 0.5 && x <= w.x + w.w * 0.5 && y >= w.y &&
             y <= w.y + w.h;
    default:
      return x >= w.x && x <= w.x + w.w && y >= w.y && y <= w.y + w.h;
  }
}

double Panel::knobValue(const Shared& shared, const Widget& w) const {
  return shared.get(w.param);
}

bool Panel::isLit(const Shared& shared, const Widget& w) const {
  return std::fabs(shared.get(w.param) - w.value) < 1e-3;
}

bool Panel::pointerDown(Shared& shared, PanelState& state, double x, double y,
                        bool fine) {
  (void)fine;
  mouseX_ = x;
  mouseY_ = y;
  if (editing_) {
    if (hitTextEntry(x, y)) {
      return true;  // Clicking the field keeps the edit alive.
    }
    commitTextEntry(shared, state);
    editing_ = false;
    editText_.clear();
  }
  if (handlePresetClick(shared, state, x, y)) {
    return true;
  }
  auto doubleClicked = [&](uint32_t param) {
    const auto now = std::chrono::steady_clock::now();
    const bool twice =
        param == lastClickParam_ &&
        now - lastClickTime_ < std::chrono::milliseconds(350);
    lastClickParam_ = twice ? 0xffffffffu : param;
    lastClickTime_ = now;
    if (twice) {
      shared.set(param, kParamSpecs[param].def);
      state.presetDirty = true;
      return true;
    }
    return false;
  };

  for (const Widget& w : widgets_) {
    if (!hitWidget(w, x, y)) {
      continue;
    }
    switch (w.kind) {
      case Kind::Knob:
        if (doubleClicked(w.param)) {
          return true;
        }
        dragParam_ = static_cast<int>(w.param);
        dragFader_ = false;
        dragSteps_ = w.steps;
        dragStartY_ = y;
        dragStartValue_ = shared.get(w.param);
        if (dragSteps_ > 1) {
          dragStartValue_ = std::min(dragStartValue_, dragSteps_ - 1.0);
        }
        return false;
      case Kind::Fader:
        if (doubleClicked(w.param)) {
          return true;
        }
        dragParam_ = static_cast<int>(w.param);
        dragFader_ = true;
        dragStartY_ = y;
        dragStartValue_ = shared.get(w.param);
        {
          const double top = w.y + kFaderInset;
          const double bottom = w.y + w.h - kFaderInset;
          const double v = (bottom - y) / (bottom - top);
          shared.set(w.param, v);
          state.presetDirty = true;
        }
        return true;
      case Kind::Power:
        shared.set(P_ENABLED, shared.get(P_ENABLED) > 0.5 ? 0.0 : 1.0);
        state.presetDirty = true;
        return true;
      case Kind::ModelTab:
        shared.set(w.param, w.value);
        state.presetDirty = true;
        return true;
      case Kind::Button:
        shared.set(w.param, w.value);
        state.presetDirty = true;
        return true;
      case Kind::Led:
        if (w.steps > 1) {
          shared.set(w.param, w.value);
        } else {
          shared.set(w.param, shared.get(w.param) > 0.5 ? 0.0 : 1.0);
        }
        state.presetDirty = true;
        return true;
      case Kind::Toggle: {
        const double f = (y - w.y) / w.h;
        shared.set(w.param, f < 0.5 ? 1.0 : 0.0);
        state.presetDirty = true;
        return true;
      }
      case Kind::Pill:
        shared.set(w.param, shared.get(w.param) > 0.5 ? 0.0 : 1.0);
        state.presetDirty = true;
        return true;
      case Kind::Bus: {
        const int v = std::clamp(static_cast<int>(shared.get(P_BUS) + 0.5), 0, 8);
        shared.set(P_BUS, static_cast<double>((v + 1) % 9));
        state.presetDirty = true;
        return true;
      }
      case Kind::Cycle: {
        const ParamSpec& spec = kParamSpecs[w.param];
        const int lo = static_cast<int>(std::lround(spec.min));
        const int hi = static_cast<int>(std::lround(spec.max));
        const int cur = std::clamp(
            static_cast<int>(std::lround(shared.get(w.param))), lo, hi);
        shared.set(w.param, static_cast<double>(lo + (cur - lo + 1) % (hi - lo + 1)));
        state.presetDirty = true;
        return true;
      }
      case Kind::AB:
        applyAB(shared, state, static_cast<int>(w.value));
        return true;
      case Kind::Copy:
        copyAB(shared, state);
        return true;
      case Kind::Paste:
        pasteClipboard(shared, state);
        return true;
      case Kind::Hold: {
        static const double steps[] = {0.0, 0.1, 0.2, 0.4, 0.8, 1.0};
        const double v = shared.get(P_GATE_HOLD);
        int idx = 0;
        for (int i = 0; i < 6; ++i) {
          if (std::fabs(v - steps[i]) < 0.05) {
            idx = i;
            break;
          }
        }
        idx = (idx + 1) % 6;
        shared.set(P_GATE_HOLD, steps[idx]);
        state.presetDirty = true;
        return true;
      }
    }
  }
  return false;
}

bool Panel::pointerMove(Shared& shared, PanelState& state, double x, double y,
                        bool fine) {
  mouseX_ = x;
  mouseY_ = y;
  if (dragParam_ < 0) {
    return false;
  }
  const uint32_t param = static_cast<uint32_t>(dragParam_);
  const ParamSpec& spec = kParamSpecs[param];

  if (dragFader_) {
    for (const Widget& w : widgets_) {
      if (w.kind == Kind::Fader && w.param == param) {
        const double top = w.y + kFaderInset;
        const double bottom = w.y + w.h - kFaderInset;
        shared.set(param, (bottom - y) / (bottom - top));
        state.presetDirty = true;
        return true;
      }
    }
    return false;
  }

  const double perPixel = spec.stepped
                              ? 1.0 / 18.0
                              : (spec.max - spec.min) / (fine ? 800.0 : 200.0);
  double v = dragStartValue_ + (dragStartY_ - y) * perPixel;
  if (dragSteps_ > 1) {
    v = std::min(v, dragSteps_ - 1.0);
  }
  shared.set(param, v);
  state.presetDirty = true;
  return true;
}

void Panel::pointerUp() {
  dragParam_ = -1;
  dragFader_ = false;
}

bool Panel::wheel(Shared& shared, PanelState& state, double x, double y,
                  double dy) {
  if (state.presetOpen && x >= kPresetX && x <= kPresetX + kPresetW &&
      y >= kListY &&
      y <= kListY + kListVisible * kListRow + kListFooterH + 10) {
    int rows = presetCount(state);
    const char* last = nullptr;
    for (int i : presetOrder(state)) {
      const char* category = presetCategory(state, i);
      if (!last || std::strcmp(last, category) != 0) {
        last = category;
        ++rows;
      }
    }
    const int maxScroll =
        std::max(0, rows - static_cast<int>(kListVisible));
    state.presetScroll =
        std::min(maxScroll, std::max(0, state.presetScroll - (int)dy));
    return true;
  }
  for (const Widget& w : widgets_) {
    if ((w.kind == Kind::Knob || w.kind == Kind::Fader) &&
        hitWidget(w, x, y)) {
      const ParamSpec& spec = kParamSpecs[w.param];
      if (spec.stepped) {
        shared.set(w.param, shared.get(w.param) - (dy > 0 ? 1.0 : -1.0));
      } else {
        shared.set(w.param,
                   shared.get(w.param) - dy * (spec.max - spec.min) * 0.01);
      }
      state.presetDirty = true;
      return true;
    }
  }
  return false;
}

std::vector<Panel::WidgetRect> Panel::widgetRects() const {
  std::vector<WidgetRect> out;
  out.reserve(widgets_.size());
  for (const Widget& w : widgets_) {
    WidgetRect r;
    r.param = w.param;
    r.label = w.label;
    r.knob = w.kind == Kind::Knob;
    r.toggle = w.kind == Kind::Toggle;
    r.r = w.r;
    if (w.kind == Kind::Knob) {
      r.x = w.x - w.r;
      r.y = w.y - w.r;
      r.w = w.r * 2.0;
      r.h = w.r * 2.0;
    } else if (w.kind == Kind::Toggle) {
      r.x = w.x - w.w * 0.5;
      r.y = w.y;
      r.w = w.w;
      r.h = w.h;
    } else {
      r.x = w.x;
      r.y = w.y;
      r.w = w.w;
      r.h = w.h;
    }
    out.push_back(r);
  }
  return out;
}

} // namespace suite
