// Suite Control — panel.cpp
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/panel.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <unistd.h>
#include <cstdio>
#include <cstring>

namespace suite {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kHeaderH = 64.0;
constexpr double kPlateY = 72.0;
constexpr double kPlateH = 680.0;
constexpr double kStripX0 = 16.0;
constexpr double kStripW = 120.0;
constexpr double kStripGap = 5.0;
constexpr double kStripTop = 110.0;
constexpr double kStripH = 604.0;
constexpr double kBusX = 1021.0;
constexpr double kBusW = 251.0;
constexpr int kVisible = 8;

struct Rgb {
  double r, g, b;
};

void setRgb(cairo_t* cr, Rgb c, double a = 1.0) {
  cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}

Rgb mix(Rgb a, Rgb b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
          a.b + (b.b - a.b) * t};
}

void roundRect(cairo_t* cr, double x, double y, double w, double h, double r) {
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -kPi / 2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, kPi / 2);
  cairo_arc(cr, x + r, y + h - r, r, kPi / 2, kPi);
  cairo_arc(cr, x + r, y + r, r, kPi, 3 * kPi / 2);
  cairo_close_path(cr);
}

double clamp01(double v) { return std::min(std::max(v, 0.0), 1.0); }
double knobAngle(double f) { return (135.0 + 270.0 * f) * kPi / 180.0; }

const Rgb kBodyTop{0.20, 0.22, 0.26};
const Rgb kBodyBottom{0.10, 0.11, 0.14};
const Rgb kLegend{0.84, 0.87, 0.91};
const Rgb kLegendDim{0.48, 0.52, 0.58};
const Rgb kHeaderBg{0.09, 0.10, 0.12};
const Rgb kAccent{0.30, 0.76, 0.66};
const Rgb kBtnOff{0.15, 0.17, 0.20};
const Rgb kBtnText{0.72, 0.76, 0.80};
const Rgb kScrew{0.38, 0.40, 0.44};

struct KnobPalette {
  Rgb cap, edge, indicator;
};

KnobPalette paletteFor(int group) {
  switch (group) {
    case 1:
      return {{0.64, 0.42, 0.16}, {0.28, 0.16, 0.05}, {1.0, 0.92, 0.78}};
    case 2:
      return {{0.72, 0.20, 0.16}, {0.34, 0.06, 0.05}, {1.0, 0.90, 0.84}};
    case 3:
      return {{0.24, 0.58, 0.28}, {0.06, 0.24, 0.09}, {0.90, 1.0, 0.88}};
    case 4:
      return {{0.58, 0.36, 0.18}, {0.25, 0.14, 0.05}, {1.0, 0.93, 0.80}};
    case 5:
      return {{0.30, 0.32, 0.35}, {0.12, 0.13, 0.15}, {0.94, 0.95, 0.96}};
    default:
      return {{0.22, 0.42, 0.72}, {0.06, 0.16, 0.34}, {0.86, 0.93, 1.0}};
  }
}

struct DetailEntry {
  int plus;
  const char* label;
  int palette;
  int fmt;
};

const DetailEntry kDetail[] = {
    {0, "POWER", 0, 5},       {1, "INPUT", 0, 0},      {2, "POLARITY", 0, 5},
    {3, "COLOUR", 4, 6},      {4, "AMOUNT", 4, 3},     {5, "HPF", 5, 7},
    {6, "LPF", 5, 7},         {7, "EQ TYPE", 0, 6},    {8, "EQ IN", 0, 5},
    {9, "LF", 1, 1},          {10, "LF FREQ", 1, 4},   {11, "LF BELL", 1, 5},
    {12, "LMF", 0, 1},        {13, "LMF FREQ", 0, 4},  {14, "LMF Q", 0, 8},
    {15, "HMF", 3, 1},        {16, "HMF FREQ", 3, 4},  {17, "HMF Q", 3, 8},
    {18, "HF", 2, 1},         {19, "HF FREQ", 2, 4},   {20, "HF BELL", 2, 5},
    {21, "COMP", 0, 6},       {22, "COMP IN", 0, 5},   {23, "THRESH", 0, 9},
    {24, "MAKEUP", 0, 2},     {25, "F.ATK", 0, 5},     {26, "AUTO", 0, 5},
    {27, "GATE IN", 3, 5},    {28, "GATE THR", 3, 9},  {29, "RANGE", 3, 1},
    {30, "GATE REL", 3, 10},  {31, "GATE F.ATK", 3, 5},{32, "GATE MODE", 3, 6},
    {33, "POST EQ", 0, 5},    {34, "OUTPUT", 0, 11},   {35, "OVERSAMPLE", 5, 6},
    {36, "GATE HOLD", 3, 12}, {37, "LIMITER", 0, 5},   {38, "BUS", 5, 6},
};
constexpr int kDetailCount =
    static_cast<int>(sizeof(kDetail) / sizeof(kDetail[0]));

int enumCount(int plus) {
  switch (plus) {
    case 3: return 5;
    case 7: return 2;
    case 21: return 2;
    case 32: return 3;
    case 35: return 3;
    case 38: return 9;
    default: return 0;
  }
}

const char* enumName(int plus, int i) {
  static const char* kColour[] = {"VALVE", "CONSOLE", "BUS", "TAPE", "XFMR"};
  static const char* kTwo[] = {"VCA", "76"};
  static const char* kEq[] = {"BROWN", "BLACK"};
  static const char* kGate[] = {"EXP", "GATE", "DUCK"};
  static const char* kOs[] = {"OFF", "2X", "4X"};
  switch (plus) {
    case 3: return kColour[std::clamp(i, 0, 4)];
    case 7: return kEq[std::clamp(i, 0, 1)];
    case 21: return kTwo[std::clamp(i, 0, 1)];
    case 32: return kGate[std::clamp(i, 0, 2)];
    case 35: return kOs[std::clamp(i, 0, 2)];
    case 38: return kBusLabels[std::clamp(i, 0, 8)];
    default: return "";
  }
}

const char* formatDetail(int plus, int fmt, double v, char* buf, size_t n) {
  switch (fmt) {
    case 0:
      std::snprintf(buf, n, "%+.1f dB", -18.0 + 36.0 * v);
      break;
    case 1:
      std::snprintf(buf, n, "%+.1f dB", -15.0 + 30.0 * v);
      break;
    case 2:
      std::snprintf(buf, n, "%+.1f dB", -9.0 + 18.0 * v);
      break;
    case 3:
      std::snprintf(buf, n, "%.0f%%", 100.0 * v);
      break;
    case 4: {
      double hz = 1000.0;
      switch (plus) {
        case 10: hz = 30.0 * std::pow(15.0, v); break;
        case 13: hz = 200.0 * std::pow(12.5, v); break;
        case 16: hz = 600.0 * std::pow(11.67, v); break;
        case 19: hz = 1500.0 * std::pow(10.67, v); break;
        default: hz = 1000.0; break;
      }
      if (hz >= 1000.0) {
        std::snprintf(buf, n, "%.1fk", hz / 1000.0);
      } else {
        std::snprintf(buf, n, "%.0f", hz);
      }
      break;
    }
    case 5:
      return v > 0.5 ? "ON" : "OFF";
    case 6:
      return enumName(plus, static_cast<int>(v + 0.5));
    case 7:
      if (v <= 0.001) {
        std::snprintf(buf, n, "OUT");
      } else if (plus == 5) {
        std::snprintf(buf, n, "%.0f", 16.0 + 334.0 * v);
      } else {
        std::snprintf(buf, n, "%.1fk", (3000.0 + 12200.0 * v) / 1000.0);
      }
      break;
    case 8:
      std::snprintf(buf, n, "%.1f", 0.5 + 2.5 * v);
      break;
    case 9:
      std::snprintf(buf, n, "%+.0f dB", 10.0 - 30.0 * v);
      break;
    case 10:
      std::snprintf(buf, n, "%.2fs", 0.1 + 3.9 * v);
      break;
    case 11: {
      if (v <= 0.001) {
        std::snprintf(buf, n, "OFF");
      } else if (v >= 0.75) {
        std::snprintf(buf, n, "%+.1f dB", 48.0 * (v - 0.75));
      } else {
        const double t = v / 0.75;
        std::snprintf(buf, n, "%.1f dB",
                      60.0 * std::log10(std::max(t * t * t, 1e-6)));
      }
      break;
    }
    case 12:
      std::snprintf(buf, n, "%.0f ms", 500.0 * v);
      break;
    default:
      std::snprintf(buf, n, "%.2f", v);
      break;
  }
  return buf;
}

const char* dbText(char* buf, size_t n, double v01, double lo, double hi) {
  std::snprintf(buf, n, "%+.1f", lo + (hi - lo) * clamp01(v01));
  return buf;
}
const char* pctText(char* buf, size_t n, double v01) {
  std::snprintf(buf, n, "%.0f%%", 100.0 * clamp01(v01));
  return buf;
}

const char* faderText(char* buf, size_t n, double v) {
  if (v <= 0.001) {
    std::snprintf(buf, n, "OFF");
  } else if (v >= 0.75) {
    std::snprintf(buf, n, "%+.1f", 48.0 * (v - 0.75));
  } else {
    const double t = v / 0.75;
    std::snprintf(buf, n, "%.1f",
                  60.0 * std::log10(std::max(t * t * t, 1e-6)));
  }
  return buf;
}

double chDefault(int plus) {
  switch (plus) {
    case 0: return 1.0;    // power
    case 1: return 0.5;    // input
    case 3: return 1.0;    // colour model (Console)
    case 4: return 0.35;   // colour amount
    case 8: return 1.0;    // eq in
    case 10: return 0.70;  // lf freq
    case 13: return 0.637; // lmf freq
    case 14: return 0.4;   // lmf q
    case 16: return 0.655; // hmf freq
    case 17: return 0.4;   // hmf q
    case 19: return 0.707; // hf freq
    case 23: return 0.73;  // comp threshold
    case 24: return 0.5;   // makeup
    case 26: return 1.0;   // auto
    case 28: return 0.25;  // gate threshold
    case 29: return 0.6;   // gate range
    case 30: return 0.5;   // gate release
    case 32: return 1.0;   // gate mode
    case 34: return 0.75;  // output
    case 35: return 2.0;   // oversample
    case 37: return 1.0;   // limiter
    case 9:
    case 12:
    case 15:
    case 18: return 0.5;   // eq gains
    default: return 0.0;
  }
}

// Parses "‑6.5 dB", "35%", "250", "1.5k".
bool parseNumberText(const char* text, double* out, bool* percent) {
  if (!text) return false;
  while (*text == ' ') ++text;
  char* end = nullptr;
  const double v = std::strtod(text, &end);
  if (end == text) return false;
  bool scale = false;
  for (const char* p = end; *p; ++p) {
    if (*p == '%') scale = true;
    if (*p == 'k' || *p == 'K') {
      *out = v * 1000.0;
      *percent = scale;
      return true;
    }
  }
  *out = v;
  *percent = scale;
  return true;
}

double parseRemoteValue(int plus, const char* text) {
  double n = 0.0;
  bool pct = false;
  if (!parseNumberText(text, &n, &pct)) return -1.0;
  switch (plus) {
    case 1: return (n + 18.0) / 36.0;
    case 4: return n / 100.0;
    case 5: return n <= 0.0 ? 0.0 : (n - 16.0) / 334.0;
    case 6: return n <= 0.0 ? 0.0 : (n - 3000.0) / 12200.0;
    case 9:
    case 12:
    case 15:
    case 18: return (n + 15.0) / 30.0;
    case 10: return n <= 0.0 ? 0.0 : std::log(n / 30.0) / std::log(15.0);
    case 13: return n <= 0.0 ? 0.0 : std::log(n / 200.0) / std::log(12.5);
    case 16: return n <= 0.0 ? 0.0 : std::log(n / 600.0) / std::log(11.67);
    case 19: return n <= 0.0 ? 0.0 : std::log(n / 1500.0) / std::log(10.67);
    case 14:
    case 17: return (n - 0.5) / 2.5;
    case 23: return (10.0 - n) / 30.0;
    case 24: return (n + 9.0) / 18.0;
    case 28: return (10.0 - n) / 40.0;
    case 29: return n / 40.0;
    case 30: return (n - 0.1) / 3.9;
    case 34:
      if (n >= 0.0) return 0.75 + n / 48.0;
      return 0.75 * std::pow(10.0, n / 180.0);
    case 36: return n / 500.0;
    default:
      if (pct) return n / 100.0;
      return n;
  }
}

double parseLocalValue(uint32_t param, const char* text) {
  double n = 0.0;
  bool pct = false;
  if (!parseNumberText(text, &n, &pct)) return -1.0;
  switch (param) {
    case P_COMP_THRESHOLD: return (10.0 - n) / 30.0;
    case P_COMP_ATTACK: return n <= 0.0 ? 0.0 : std::log(n / 0.1) / std::log(300.0);
    case P_COMP_RELEASE: return n <= 0.0 ? 0.0 : std::log(n / 100.0) / std::log(12.0);
    case P_COMP_MIX:
    case P_SUM_AMOUNT: return n / 100.0;
    case P_INPUT:
    case P_OUTPUT: return (n + 18.0) / 36.0;
    case P_EQ_LF_GAIN:
    case P_EQ_LM_GAIN:
    case P_EQ_HM_GAIN:
    case P_EQ_HF_GAIN: return (n + 15.0) / 30.0;
    case P_COMP_RATIO: return std::floor(n + 0.5);
    default:
      if (pct) return n / 100.0;
      return n;
  }
}

// Shared display formatting for the bus knobs.
const char* busKnobText(uint32_t param, double v, char* buf, size_t n) {
  if (param == P_COMP_THRESHOLD) return dbText(buf, n, v, 10.0, -20.0);
  if (param == P_COMP_ATTACK) return dbText(buf, n, v, 0.1, 30.0);
  if (param == P_COMP_RELEASE) return dbText(buf, n, v, 100.0, 1200.0);
  if (param == P_COMP_MIX || param == P_SUM_AMOUNT) return pctText(buf, n, v);
  if (param == P_INPUT || param == P_OUTPUT) return dbText(buf, n, v, -18.0, 18.0);
  if (param == P_COMP_RATIO) {
    static const char* kR[] = {"2:1", "4:1", "10:1"};
    return kR[std::clamp(static_cast<int>(v + 0.5), 0, 2)];
  }
  return dbText(buf, n, v, -15.0, 15.0);
}

// Shared display formatting for the mirrored channel knobs.
const char* remoteText(int plus, double v, char* buf, size_t n) {
  switch (plus) {
    case 1: return dbText(buf, n, v, -18.0, 18.0);
    case 4: return pctText(buf, n, v);
    case 5:
    case 6:
      if (v <= 0.001) return "OUT";
      if (plus == 5) {
        std::snprintf(buf, n, "%.0f", 16.0 + 334.0 * v);
      } else {
        std::snprintf(buf, n, "%.1fk", (3000.0 + 12200.0 * v) / 1000.0);
      }
      return buf;
    case 9:
    case 12:
    case 15:
    case 18: return dbText(buf, n, v, -15.0, 15.0);
    case 10: {
      const double hz = 30.0 * std::pow(15.0, v);
      if (hz >= 1000.0) std::snprintf(buf, n, "%.1fk", hz / 1000.0);
      else std::snprintf(buf, n, "%.0f", hz);
      return buf;
    }
    case 13: {
      const double hz = 200.0 * std::pow(12.5, v);
      if (hz >= 1000.0) std::snprintf(buf, n, "%.1fk", hz / 1000.0);
      else std::snprintf(buf, n, "%.0f", hz);
      return buf;
    }
    case 16: {
      const double hz = 600.0 * std::pow(11.67, v);
      if (hz >= 1000.0) std::snprintf(buf, n, "%.1fk", hz / 1000.0);
      else std::snprintf(buf, n, "%.0f", hz);
      return buf;
    }
    case 19: {
      const double hz = 1500.0 * std::pow(10.67, v);
      std::snprintf(buf, n, "%.1fk", hz / 1000.0);
      return buf;
    }
    case 14:
    case 17: std::snprintf(buf, n, "%.1f", 0.5 + 2.5 * v); return buf;
    case 23: return dbText(buf, n, v, 10.0, -20.0);
    case 24: return dbText(buf, n, v, -9.0, 9.0);
    case 28: return dbText(buf, n, v, -30.0, 10.0);
    case 29: std::snprintf(buf, n, "%.0f dB", 40.0 * v); return buf;
    case 30: std::snprintf(buf, n, "%.2fs", 0.1 + 3.9 * v); return buf;
    case 34: return faderText(buf, n, v);
    case 36: std::snprintf(buf, n, "%.0f ms", 500.0 * v); return buf;
    default: return dbText(buf, n, v, -15.0, 15.0);
  }
}

bool isToggleKind(int fmt) { return fmt == 5; }
bool isEnumKind(int fmt) { return fmt == 6; }

bool isDefaultName(const char* name) {
  return !name || name[0] == '\0' || std::strcmp(name, "Suite Channel Plus") == 0;
}

bool metaIsPill(const suite::peer::ParamMeta& m) {
  if (m.flags & suite::peer::kMetaHidden) return false;
  if (m.flags & suite::peer::kMetaToggle) return true;
  if (m.labelCount > 0) return true;
  if ((m.flags & suite::peer::kMetaStepped) &&
      std::strstr(m.symbol, "_model") != nullptr) {
    return true;  // e.g. colour model selector without room for 16 labels
  }
  return false;
}

// Natural-value cycling for stepped metadata pills, used for pills without
// label tables (colour model selector) and for owner-formatted combos.
double nextMetaPillValue(const suite::peer::ParamMeta& m, double current,
                         int direction) {
  const double lo = m.min;
  const double hi = m.max;
  if (m.labelCount > 0) {
    int idx = 0;
    for (uint32_t i = 0; i < m.labelCount; ++i) {
      if (std::fabs(m.labelValue[i] - current) <
          std::fabs(m.labelValue[idx] - current)) {
        idx = static_cast<int>(i);
      }
    }
    int next = idx + (direction > 0 ? 1 : -1);
    if (next < 0) next = static_cast<int>(m.labelCount) - 1;
    if (next >= static_cast<int>(m.labelCount)) next = 0;
    return m.labelValue[next];
  }
  if (m.flags & suite::peer::kMetaToggle) {
    return current > 0.5 ? 0.0 : 1.0;
  }
  const double span = std::max(1.0, std::round(hi - lo));
  const int steps = static_cast<int>(span) + 1;
  int idx = static_cast<int>(std::lround(current - lo));
  idx = (idx % steps + steps) % steps;
  idx = (idx + (direction > 0 ? 1 : -1) + steps) % steps;
  return lo + static_cast<double>(idx);
}


} // namespace

Panel::Panel() {
  fallbackFont_ = cairo_toy_font_face_create(
      "sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
  font_ = fallbackFont_;
}

Panel::~Panel() {
  if (font_ && font_ != fallbackFont_) cairo_font_face_destroy(font_);
  if (fallbackFont_) cairo_font_face_destroy(fallbackFont_);
  if (ftFace_) FT_Done_Face(ftFace_);
  if (ft_) FT_Done_FreeType(ft_);
}

void Panel::loadFont(const std::string& dir) {
  FT_Library lib = nullptr;
  if (FT_Init_FreeType(&lib) != 0) return;
  FT_Face face = nullptr;
  const std::string path = dir + "/Jost-ExtraBold.ttf";
  if (FT_New_Face(lib, path.c_str(), 0, &face) != 0) {
    FT_Done_FreeType(lib);
    return;
  }
  cairo_font_face_t* cf = cairo_ft_font_face_create_for_ft_face(face, 0);
  if (font_ && font_ != fallbackFont_) cairo_font_face_destroy(font_);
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
  cairo_set_source_rgb(cr, r, g, b);
  cairo_move_to(cr, tx, y);
  cairo_show_text(cr, s);
}

std::string Panel::fitLabel(cairo_t* cr, const std::string& s, double maxW,
                            double* size) const {
  if (!size || maxW <= 0.0) return s;
  cairo_set_font_face(cr, font_);
  double sz = *size;
  cairo_text_extents_t ext{};
  for (;;) {
    cairo_set_font_size(cr, sz);
    cairo_text_extents(cr, s.c_str(), &ext);
    if (ext.width <= maxW || sz <= 6.2) break;
    sz = std::max(6.2, sz * 0.93);
  }
  std::string out = s;
  if (ext.width > maxW) {
    while (out.size() > 1) {
      out.pop_back();
      const std::string trial = out + "\u2026";
      cairo_text_extents(cr, trial.c_str(), &ext);
      if (ext.width <= maxW) {
        out = trial;
        break;
      }
    }
  }
  *size = sz;
  return out;
}

int Panel::visibleCount() const {
  int n = 0;
  for (int i = 0; i < hub_.size(); ++i) {
    if (bus_ != 0 && static_cast<int>(hub_.bus(i)) != bus_) continue;
    ++n;
  }
  return n;
}

int Panel::maxScroll() const { return std::max(0, visibleCount() - kVisible); }

int Panel::channelOf(int i) const {
  if (i < 0 || i >= hub_.size()) return 0;
  const uint32_t bus = hub_.bus(i);
  int ordinal = 0;
  for (int k = 0; k <= i; ++k) {
    if (hub_.bus(k) == bus) ++ordinal;
  }
  return ordinal;
}

int Panel::linkedInsert(int i, int slot) const {
  if (i < 0 || i >= hub_.size() || slot < 1) return -1;
  const uint32_t bus = hub_.bus(i);
  const int channel = channelOf(i);
  for (int k = 0; k < hub_.size(); ++k) {
    if (hub_.kind(k) != peer::kKindInsert) continue;
    const peer::LinkInfo link = hub_.link(k);
    if (link.bus == bus && link.channel == channel && link.slot == slot) {
      return k;
    }
  }
  return -1;
}

namespace {
std::string shortInsertName(const char* name) {
  std::string out;
  for (int i = 0; name && name[i] && out.size() < 4; ++i) {
    const unsigned char c = static_cast<unsigned char>(name[i]);
    if (c >= 'a' && c <= 'z') {
      out.push_back(static_cast<char>(c - 'a' + 'A'));
    } else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
      out.push_back(static_cast<char>(c));
    }
  }
  return out;
}

int labelIndex(const suite::peer::ParamMeta& m, double value) {
  int best = 0;
  double delta = 1.0e9;
  for (uint32_t i = 0; i < m.labelCount; ++i) {
    const double d = std::fabs(static_cast<double>(m.labelValue[i]) - value);
    if (d < delta) {
      delta = d;
      best = static_cast<int>(i);
    }
  }
  return best;
}

int nextLabel(const suite::peer::ParamMeta& m, double value) {
  const int current = labelIndex(m, value);
  const int next = current + 1;
  return next >= static_cast<int>(m.labelCount) ? 0 : next;
}

void insertValueText(const suite::peer::ParamMeta& m, double v, char* out,
                     size_t size) {
  if (m.labelCount > 0) {
    int index = static_cast<int>(v + 0.5);
    index = std::clamp(index, 0, static_cast<int>(m.labelCount) - 1);
    std::snprintf(out, size, "%s", m.label[index]);
    return;
  }
  if (m.flags & suite::peer::kMetaToggle) {
    std::snprintf(out, size, "%s", v > 0.5 ? "ON" : "OFF");
    return;
  }
  const char* unit = m.unit[0] ? m.unit : "";
  if (m.flags & suite::peer::kMetaStepped) {
    std::snprintf(out, size, "%.0f%s", v, unit);
  } else {
    std::snprintf(out, size, "%.1f%s", v, unit);
  }
}
} // namespace

double Panel::insertNormalised(int entry, uint32_t param) const {
  const peer::ParamMeta& m = hub_.meta(entry, static_cast<int>(param));
  const double v = hub_.value(entry, static_cast<int>(param));
  if ((m.flags & peer::kMetaLog) && m.min > 0.0 && m.max > m.min) {
    return clamp01(std::log(v / m.min) / std::log(m.max / m.min));
  }
  if (m.max <= m.min) return 0.0;
  return clamp01((v - m.min) / (m.max - m.min));
}

void Panel::writeInsert(int entry, uint32_t param, double normalised) {
  const peer::ParamMeta& m = hub_.meta(entry, static_cast<int>(param));
  double v = m.min + clamp01(normalised) * (m.max - m.min);
  if ((m.flags & peer::kMetaLog) && m.min > 0.0 && m.max > m.min) {
    v = m.min * std::pow(m.max / m.min, clamp01(normalised));
  }
  hub_.write(entry, static_cast<int>(param), v);
}

int Panel::metaSymbol(int entry, const char* symbol) const {
  if (entry < 0 || entry >= hub_.size() || !symbol) return -1;
  const uint32_t count = hub_.paramCount(entry);
  for (uint32_t p = 0; p < count; ++p) {
    const peer::ParamMeta& m = hub_.meta(entry, static_cast<int>(p));
    if (m.flags & peer::kMetaHidden) continue;
    if (std::strcmp(m.symbol, symbol) == 0) return static_cast<int>(p);
  }
  return -1;
}

void Panel::layoutChannelMeta() {
  const int entry = detail_;
  if (entry < 0 || entry >= hub_.size()) return;
  const uint32_t count = hub_.paramCount(entry);
  std::vector<uint32_t> order;
  std::vector<std::string> groups;
  for (uint32_t p = 0; p < count; ++p) {
    const peer::ParamMeta& m = hub_.meta(entry, static_cast<int>(p));
    if (m.flags & peer::kMetaHidden) continue;
    const std::string group = m.group[0] ? m.group : "Parameters";
    if (std::find(groups.begin(), groups.end(), group) == groups.end()) {
      groups.push_back(group);
    }
    order.push_back(p);
  }
  auto groupIndex = [&](const peer::ParamMeta& m) {
    const std::string group = m.group[0] ? m.group : "Parameters";
    return static_cast<int>(
        std::find(groups.begin(), groups.end(), group) - groups.begin());
  };
  std::stable_sort(order.begin(), order.end(),
                   [&](uint32_t a, uint32_t b) {
                     return groupIndex(hub_.meta(entry, static_cast<int>(a))) <
                            groupIndex(hub_.meta(entry, static_cast<int>(b)));
                   });
  insertCurve_ = false;
  insertGr_ = false;
  constexpr int kCols = 7;
  constexpr int visibleRows = 8;
  const double x0 = 56.0;
  const double y0 = 150.0;
  const double rowH = 74.0;
  const double headerW = 118.0, cellW = 142.0;
  struct Placement { uint32_t param; int row; int col; int palette; };
  std::vector<Placement> places;
  struct Header { std::string text; int row; };
  std::vector<Header> headers;
  int row = -1;
  int col = 0;
  int palette = -1;
  std::string current;
  for (uint32_t p : order) {
    const peer::ParamMeta& m = hub_.meta(entry, static_cast<int>(p));
    const std::string group = m.group[0] ? m.group : "Parameters";
    if (group != current) {
      current = group;
      ++row;
      col = 0;
      ++palette;
      headers.push_back({group, row});
    } else if (col == kCols) {
      ++row;
      col = 0;
    }
    places.push_back({p, row, col, palette % 5});
    ++col;
  }
  insertMaxScroll_ = std::max(0, row + 1 - visibleRows);
  insertScroll_ = std::clamp(insertScroll_, 0, insertMaxScroll_);
  for (const Header& h : headers) {
    const int visible = h.row - insertScroll_;
    if (visible < 0 || visible >= visibleRows) continue;
    insertHeaders_.push_back({h.text, x0, y0 + visible * rowH + 34.0});
  }
  for (const Placement& pl : places) {
    const int visible = pl.row - insertScroll_;
    if (visible < 0 || visible >= visibleRows) continue;
    const peer::ParamMeta& m = hub_.meta(entry, static_cast<int>(pl.param));
    const double x = x0 + headerW + pl.col * cellW;
    const double y = y0 + visible * rowH;
    if (metaIsPill(m)) {
      Widget w;
      w.kind = Kind::InsertPill;
      w.index = entry;
      w.plus = static_cast<int>(pl.param);
      w.x = x;
      w.y = y + 20.0;
      w.w = 110.0;
      w.h = 22.0;
      w.label = m.name;
      w.palette = pl.palette;
      widgets_.push_back(w);
    } else {
      Widget w;
      w.kind = Kind::InsertKnob;
      w.index = entry;
      w.plus = static_cast<int>(pl.param);
      w.x = x + 52.0;
      w.y = y + 32.0;
      w.r = 18.0;
      w.label = m.name;
      w.palette = pl.palette;
      widgets_.push_back(w);
    }
  }
}

void Panel::layoutInsertPage() {
  const int entry = linkedInsert(detail_, insertSlot_);
  if (entry < 0) return;
  const uint32_t count = hub_.paramCount(entry);

  // Group the parameters by module, keeping first-appearance order.
  std::vector<uint32_t> order;
  std::vector<std::string> groups;
  for (uint32_t p = 0; p < count; ++p) {
    const peer::ParamMeta& m = hub_.meta(entry, static_cast<int>(p));
    if (m.flags & peer::kMetaHidden) continue;
    const std::string group = m.group[0] ? m.group : "Parameters";
    if (std::find(groups.begin(), groups.end(), group) == groups.end()) {
      groups.push_back(group);
    }
    order.push_back(p);
  }
  auto groupIndex = [&](const peer::ParamMeta& m) {
    const std::string group = m.group[0] ? m.group : "Parameters";
    return static_cast<int>(
        std::find(groups.begin(), groups.end(), group) - groups.begin());
  };
  std::stable_sort(order.begin(), order.end(),
                   [&](uint32_t a, uint32_t b) {
                     return groupIndex(hub_.meta(entry, static_cast<int>(a))) <
                            groupIndex(hub_.meta(entry, static_cast<int>(b)));
                   });

  insertCurve_ = hub_.curveCount(entry) > 0;
  insertGr_ = hub_.hasGr(entry);
  constexpr int kCols = 7;
  const int visibleRows = insertCurve_ ? 6 : 8;
  const double x0 = 56.0;
  const double y0 = insertCurve_ ? 300.0 : 150.0;
  const double rowH = 74.0;
  const double headerW = 118.0, cellW = 142.0;

  struct Placement {
    uint32_t param;
    int row;
    int col;
    int palette;
  };
  std::vector<Placement> places;
  struct Header {
    std::string text;
    int row;
  };
  std::vector<Header> headers;

  int row = -1;
  int col = 0;
  int palette = -1;
  std::string current;
  for (uint32_t p : order) {
    const peer::ParamMeta& m = hub_.meta(entry, static_cast<int>(p));
    const std::string group = m.group[0] ? m.group : "Parameters";
    if (group != current) {
      current = group;
      ++row;
      col = 0;
      ++palette;
      headers.push_back({group, row});
    } else if (col == kCols) {
      ++row;
      col = 0;
    }
    places.push_back({p, row, col, palette % 5});
    ++col;
  }

  insertMaxScroll_ = std::max(0, row + 1 - visibleRows);
  insertScroll_ = std::clamp(insertScroll_, 0, insertMaxScroll_);

  for (const Header& h : headers) {
    const int visible = h.row - insertScroll_;
    if (visible < 0 || visible >= visibleRows) continue;
    insertHeaders_.push_back({h.text, x0, y0 + visible * rowH + 34.0});
  }
  for (const Placement& pl : places) {
    const int visible = pl.row - insertScroll_;
    if (visible < 0 || visible >= visibleRows) continue;
    const peer::ParamMeta& m = hub_.meta(entry, static_cast<int>(pl.param));
    const double x = x0 + headerW + pl.col * cellW;
    const double y = y0 + visible * rowH;
    if (m.labelCount > 0 || (m.flags & peer::kMetaToggle)) {
      Widget w;
      w.kind = Kind::InsertPill;
      w.index = entry;
      w.plus = static_cast<int>(pl.param);
      w.x = x;
      w.y = y + 20.0;
      w.w = 110.0;
      w.h = 22.0;
      w.label = m.name;
      w.palette = pl.palette;
      widgets_.push_back(w);
    } else {
      Widget w;
      w.kind = Kind::InsertKnob;
      w.index = entry;
      w.plus = static_cast<int>(pl.param);
      w.x = x + 52.0;
      w.y = y + 32.0;
      w.r = 18.0;
      w.label = m.name;
      w.palette = pl.palette;
      widgets_.push_back(w);
    }
  }
}

void Panel::openPicker(int strip, int slot) {
  if (strip < 0 || strip >= hub_.size() || slot < 1 || slot > 4) return;
  pickerOpen_ = true;
  pickerBus_ = hub_.bus(strip);
  pickerChannel_ = channelOf(strip);
  pickerSlot_ = slot;
  pickerTrackKey_ = hub_.trackKey(strip);
  char tn[suite::peer::kTrackBytes] = {};
  hub_.trackName(strip, tn, sizeof(tn));
  pickerTrackName_ = tn;
  // If the host did not give us a track identity (some hosts/LV2), fall back
  // to the old all-inserts picker.  With a known track, scope by default and
  // only widen when the user explicitly asks for all tracks.
  pickerShowAll_ = pickerTrackKey_ == 0;
}

void Panel::layoutPicker() {
  pickerEntries_.clear();
  const int self = static_cast<int>(getpid());
  // Prefer inserts running in this host process; sandboxed/other hosts' ones
  // still appear, but after the ones the user is most likely to mean.
  const bool scoped = pickerTrackKey_ != 0 && !pickerShowAll_;
  for (int pass = 0; pass < 2; ++pass) {
    for (int k = 0; k < hub_.size(); ++k) {
      if (hub_.kind(k) != peer::kKindInsert) continue;
      if (!hub_.metaReady(k)) continue;
      if (hub_.link(k).bus != 0) continue;  // already assigned somewhere
      if (scoped && hub_.trackKey(k) != pickerTrackKey_) continue;
      const bool local = hub_.ownerPid(k) == self;
      if ((pass == 0) != local) continue;
      pickerEntries_.push_back(k);
    }
  }
  const int count = static_cast<int>(pickerEntries_.size());
  pickerH_ = 96 + std::max(1, count) * 26 + 40;
  for (int i = 0; i < count; ++i) {
    Widget row;
    row.kind = Kind::PickerItem;
    row.index = i;
    row.x = pickerX_ + 20;
    row.y = pickerY_ + 74 + i * 26;
    row.w = pickerW_ - 40;
    row.h = 24;
    row.label = hub_.name(pickerEntries_[i]);
    widgets_.push_back(row);
  }
  if (pickerTrackKey_ != 0) {
    Widget all;
    all.kind = Kind::PickerAll;
    all.x = pickerX_ + pickerW_ - 174.0;
    all.y = pickerY_ + 14.0;
    all.w = 154.0;
    all.h = 24.0;
    all.label = pickerShowAll_ ? "SAME TRACK ONLY" : "SHOW ALL TRACKS";
    widgets_.push_back(all);
  }
  Widget cancel;
  cancel.kind = Kind::PickerCancel;
  cancel.x = pickerX_ + pickerW_ - 112;
  cancel.y = pickerY_ + pickerH_ - 38;
  cancel.w = 92;
  cancel.h = 24;
  cancel.label = "CANCEL";
  widgets_.push_back(cancel);
}

int Panel::nameKey(int i) const {
  if (i < 0 || i >= hub_.size()) return 0;
  const uint32_t bus = hub_.bus(i);
  int ordinal = 0;
  for (int k = 0; k <= i; ++k) {
    if (hub_.bus(k) == bus) ++ordinal;
  }
  const int key = static_cast<int>(bus) * 32 + (ordinal - 1);
  return std::clamp(key, 0, Shared::kNameSlots - 1);
}

void Panel::stripLabel(int i, const Shared& shared, char* buf, size_t n) const {
  const int key = nameKey(i);
  const char* custom = shared.names[key];
  if (custom[0]) {
    std::snprintf(buf, n, "%s", custom);
    return;
  }
  const uint32_t bus = hub_.bus(i);
  int ordinal = 0;
  for (int k = 0; k <= i; ++k) {
    if (hub_.bus(k) == bus) ++ordinal;
  }
  if (bus == 0) {
    std::snprintf(buf, n, "OFF CH%d", ordinal);
  } else {
    std::snprintf(buf, n, "BUS %s CH%d", kBusLabels[std::clamp<int>(bus, 0, 8)],
                  ordinal);
  }
}

void Panel::applyMuteSolo(Shared& shared) {
  // Solo is scoped to what is on screen: the whole console on ALL, or the
  // current bus otherwise.  This keeps solo from silencing other buckets.
  auto visible = [&](int i) {
    return bus_ == 0 || static_cast<int>(hub_.bus(i)) == bus_;
  };
  bool anySolo = false;
  for (int k = 0; k < hub_.size(); ++k) {
    if (visible(k) && shared.soloed[nameKey(k)]) {
      anySolo = true;
      break;
    }
  }
  for (int i = 0; i < hub_.size(); ++i) {
    if (!visible(i)) continue;
    const int key = nameKey(i);
    const bool audible = !shared.muted[key] &&
                         (!anySolo || shared.soloed[key]);
    if (!audible) {
      if (!shared.gainForced[key]) {
        // Capture the fader position, but never adopt a zero: a stale read
        // during a fast mute/unmute cycle would leave the channel silent.
        const double current = hub_.value(i, ch::kOutput);
        shared.savedGain[key] =
            static_cast<float>(current > 0.001 ? current : 0.75);
        shared.gainForced[key] = true;
      }
      hub_.write(i, ch::kOutput, 0.0);
    } else if (shared.gainForced[key]) {
      hub_.write(i, ch::kOutput, shared.savedGain[key]);
      shared.gainForced[key] = false;
    }
  }
}

void Panel::tick(const Shared& shared, PanelState& state) {
  (void)state;
  bus_ = std::clamp(static_cast<int>(shared.get(P_BUS) + 0.5), 0, 8);
  hub_.refresh();
  if (detail_ >= hub_.size()) detail_ = hub_.size() - 1;
  scroll_ = std::clamp(scroll_, 0, maxScroll());
}

void Panel::wheel(Shared& shared, PanelState& state, double x, double y,
                  double d, bool fine) {
  layout(shared, state);
  if (pickerOpen_) return;
  const Widget* w = hitTest(x, y);
  if (w) {
    const double step = (fine ? 0.002 : 0.02) * (d > 0 ? 1.0 : -1.0);
    if (w->kind == Kind::Knob) {
      shared.set(w->param, clamp01(shared.get(w->param) + step));
      return;
    }
    if (w->kind == Kind::Remote || w->kind == Kind::RemoteFader) {
      hub_.write(w->index, w->plus,
                 clamp01(hub_.value(w->index, w->plus) + step));
      return;
    }
    if (w->kind == Kind::InsertKnob) {
      writeInsert(w->index, static_cast<uint32_t>(w->plus),
                  clamp01(insertNormalised(w->index,
                                           static_cast<uint32_t>(w->plus)) +
                          step));
      return;
    }
    if (w->kind == Kind::InsertPill) {
      const peer::ParamMeta& m = hub_.meta(w->index, w->plus);
      const double v = hub_.value(w->index, w->plus);
      hub_.write(w->index, w->plus, nextMetaPillValue(m, v, d > 0 ? 1 : -1));
      return;
    }
  }
  if (page_ != 0) {
    if ((insertSlot_ > 0 || hub_.metaReady(detail_)) && !w) {
      insertScroll_ = std::clamp(insertScroll_ + (d > 0 ? -1 : 1), 0,
                                 insertMaxScroll_);
    }
    return;
  }
  if (x > kBusX - 10 || y < kStripTop - 20) return;
  scroll_ = std::clamp(scroll_ - static_cast<int>(d), 0, maxScroll());
}

const Panel::Widget* Panel::hitTest(double x, double y) const {
  for (const Widget& w : widgets_) {
    const bool hit =
        (w.kind == Kind::Knob || w.kind == Kind::Remote ||
         w.kind == Kind::InsertKnob || w.kind == Kind::OscKnob)
            ? ((x - w.x) * (x - w.x) + (y - w.y) * (y - w.y) <=
               w.r * w.r * 1.6)
            : (w.kind == Kind::OscFader)
                  ? (x >= w.x - 26.0 && x <= w.x + 26.0 && y >= w.y &&
                     y <= w.y + w.h)
                  : (x >= w.x && x <= w.x + w.w && y >= w.y &&
                     y <= w.y + w.h);
    if (hit) return &w;
  }
  return nullptr;
}

void Panel::resetWidget(Shared& shared, const Widget& w) {
  switch (w.kind) {
    case Kind::Knob:
      shared.set(w.param, kParamSpecs[w.param].def);
      break;
    case Kind::Remote:
    case Kind::RemoteFader:
    case Kind::RemotePill:
    case Kind::RemoteButton:
      hub_.write(w.index, w.plus, chDefault(w.plus));
      break;
    case Kind::InsertKnob:
    case Kind::InsertPill:
      if (w.index >= 0 && w.index < hub_.size()) {
        const peer::ParamMeta& m = hub_.meta(w.index, w.plus);
        hub_.write(w.index, w.plus, static_cast<double>(m.def));
      }
      break;
    default:
      break;
  }
}

static double steadyMs() {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

void Panel::plate(cairo_t* cr, double x, double y, double w, double h,
                  const char* title) const {
  roundRect(cr, x, y, w, h, 5);
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.16);
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.07);
  roundRect(cr, x + 0.5, y + 0.5, w - 1, h - 1, 5);
  cairo_stroke(cr);
  if (title) {
    text(cr, title, x + 10, y + 18, 10.0, 0, kLegend.r, kLegend.g, kLegend.b);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
    cairo_move_to(cr, x + 10, y + 26);
    cairo_line_to(cr, x + w - 10, y + 26);
    cairo_stroke(cr);
  }
}

void Panel::layoutBus(const Shared& shared, const PanelState& state) {
  (void)state;
  // Bus tabs.
  for (int i = 0; i <= 8; ++i) {
    Widget t;
    t.kind = Kind::Tab;
    t.param = P_BUS;
    t.value = static_cast<double>(i);
    t.x = 300.0 + i * 36.0;
    t.y = 18.0;
    t.w = 34.0;
    t.h = 28.0;
    t.label = kBusLabels[i];
    widgets_.push_back(t);
  }
  {
    Widget c;
    c.kind = Kind::Capture;
    c.x = 636.0;
    c.y = 18.0;
    c.w = 120.0;
    c.h = 28.0;
    c.label = "CAPTURE";
    widgets_.push_back(c);
  }
  {
    Widget s;
    s.kind = Kind::Scroll;
    s.value = -1.0;
    s.x = 768.0;
    s.y = 18.0;
    s.w = 24.0;
    s.h = 28.0;
    s.label = "<";
    widgets_.push_back(s);
    s.value = 1.0;
    s.x = 796.0;
    s.label = ">";
    widgets_.push_back(s);
  }

  // View selector row across the console area.
  static const char* kViews[] = {"MIX", "INPUT", "EQ", "DYN", "OUT", "OSC"};
  constexpr double kViewGap = 8.0;
  const double viewW = (980.0 - 48.0 - 5.0 * kViewGap) / 6.0;
  for (int v = 0; v < 6; ++v) {
    Widget w;
    w.kind = Kind::View;
    w.value = static_cast<double>(v);
    w.x = 48.0 + v * (viewW + kViewGap);
    w.y = 78.0;
    w.w = viewW;
    w.h = 24.0;
    w.label = kViews[v];
    widgets_.push_back(w);
  }

  auto knob = [&](uint32_t p, double x, double y, double r, const char* label,
                  int palette) {
    Widget k;
    k.kind = Kind::Knob;
    k.param = p;
    k.x = x;
    k.y = y;
    k.r = r;
    k.label = label;
    k.palette = palette;
    widgets_.push_back(k);
  };
  auto pill = [&](uint32_t p, double x, double y, double w, double h,
                  const char* label) {
    Widget b;
    b.kind = Kind::Pill;
    b.param = p;
    b.x = x;
    b.y = y;
    b.w = w;
    b.h = h;
    b.label = label;
    widgets_.push_back(b);
  };
  auto remote = [&](int i, int plus, double x, double y, double r,
                    const char* label, int palette) {
    Widget k;
    k.kind = Kind::Remote;
    k.index = i;
    k.plus = plus;
    k.x = x;
    k.y = y;
    k.r = r;
    k.label = label;
    k.palette = palette;
    widgets_.push_back(k);
  };
  auto rpill = [&](int i, int plus, double x, double y, double w, double h,
                   const char* label) {
    Widget b;
    b.kind = Kind::RemotePill;
    b.index = i;
    b.plus = plus;
    b.x = x;
    b.y = y;
    b.w = w;
    b.h = h;
    b.label = label;
    widgets_.push_back(b);
  };

  if (view_ == 5) {
    layoutHostStrips(state);
  } else {
  int shown = 0;
  int idx = 0;
  for (int i = 0; i < hub_.size() && shown < kVisible; ++i) {
    if (bus_ != 0 && static_cast<int>(hub_.bus(i)) != bus_) continue;
    if (idx++ < scroll_) continue;
    const double x = kStripX0 + shown * (kStripW + kStripGap);
    {
      Widget r;
      r.kind = Kind::Rename;
      r.index = i;
      r.x = x + kStripW - 28;
      r.y = kStripTop + 5;
      r.w = 22;
      r.h = 18;
      r.label = "REN";
      widgets_.push_back(r);
    }
    {
      Widget w;
      w.kind = Kind::Strip;
      w.index = i;
      w.value = shown;
      w.x = x;
      w.y = kStripTop + 2;
      w.w = kStripW - 32;
      w.h = 26.0;
      widgets_.push_back(w);
    }
    const bool hasMeta = hub_.metaReady(i);
    auto metaSlot = [&](const char* sym) -> int {
      if (!hasMeta || !sym) return -1;
      const uint32_t pc = hub_.paramCount(i);
      for (uint32_t p = 0; p < pc; ++p) {
        const peer::ParamMeta& m = hub_.meta(i, static_cast<int>(p));
        if (m.flags & peer::kMetaHidden) continue;
        if (std::strcmp(m.symbol, sym) == 0) return static_cast<int>(p);
      }
      return -1;
    };
    auto mknob = [&](const char* sym, double mx, double my, double r,
                     const char* label, int palette, int fixedSlot = -1) {
      const int slot = fixedSlot >= 0 ? fixedSlot : metaSlot(sym);
      if (slot < 0) return;
      Widget k;
      k.kind = Kind::InsertKnob;
      k.index = i;
      k.plus = slot;
      k.x = mx;
      k.y = my;
      k.r = r;
      k.label = label;
      k.palette = palette;
      widgets_.push_back(k);
    };
    auto mpill = [&](const char* sym, double mx, double my, double mw,
                     double mh, const char* label) {
      const int slot = metaSlot(sym);
      if (slot < 0) return;
      Widget b;
      b.kind = Kind::InsertPill;
      b.index = i;
      b.plus = slot;
      b.x = mx;
      b.y = my;
      b.w = mw;
      b.h = mh;
      b.label = label;
      widgets_.push_back(b);
    };
    if (hasMeta) {
      switch (view_) {
        case 0:  // mix
          mknob("input", x + 34, kStripTop + 84, 21, "INPUT", 0);
          mknob("comp_threshold", x + 86, kStripTop + 84, 21, "COMP", 0);
          mknob("comp_makeup", x + 34, kStripTop + 192, 21, "MAKEUP", 0);
          mknob("output", x + 86, kStripTop + 192, 21, "OUTPUT", 0);
          mpill("comp_in", x + 16, kStripTop + 262, 48, 22, "COMP");
          mpill("eq_in", x + 68, kStripTop + 262, 38, 22, "EQ");
          break;
        case 1:  // input / colour / filters
          mknob("input", x + 34, kStripTop + 84, 21, "INPUT", 0);
          mknob("color_amount", x + 86, kStripTop + 84, 21, "COLOUR", 4);
          mknob("hpf", x + 34, kStripTop + 192, 21, "HPF", 5);
          mknob("lpf", x + 86, kStripTop + 192, 21, "LPF", 5);
          mpill("power", x + 12, kStripTop + 262, 50, 22, "POWER");
          mpill("polarity", x + 66, kStripTop + 262, 40, 22, "POL");
          mpill("color_model", x + 20, kStripTop + 304, 80, 22, "COLOUR");
          break;
        case 2: {  // eq: active model selector, toggles and band gains
          const int typeSlot = metaSlot("eq_type");
          char modelName[32] = {};
          if (typeSlot >= 0) {
            hub_.text(i, typeSlot, modelName, sizeof(modelName));
          }
          if (typeSlot >= 0) {
            Widget b;
            b.kind = Kind::InsertPill;
            b.index = i;
            b.plus = typeSlot;
            b.x = x + 6.0;
            b.y = kStripTop + 46.0;
            b.w = 108.0;
            b.h = 24.0;
            b.label = "EQ MODEL";
            widgets_.push_back(b);
          }
          // Toggles: EQ IN + model-specific bell/shelf/x3 switches (up to 4).
          std::vector<int> toggleSlots;
          const int eqIn = metaSlot("eq_in");
          if (eqIn >= 0) toggleSlots.push_back(eqIn);
          auto addToggle = [&](int slot) {
            if (slot < 0 || toggleSlots.size() >= 4) return;
            for (int t : toggleSlots) if (t == slot) return;
            toggleSlots.push_back(slot);
          };
          addToggle(metaSlot("lf_bell"));
          addToggle(metaSlot("hf_bell"));
          if (modelName[0]) {
            const uint32_t pc = hub_.paramCount(i);
            for (uint32_t p = 0; p < pc && toggleSlots.size() < 4; ++p) {
              const peer::ParamMeta& m = hub_.meta(i, static_cast<int>(p));
              if (m.flags & peer::kMetaHidden) continue;
              if (std::strcmp(m.group, modelName) != 0) continue;
              if (!(m.flags & peer::kMetaToggle)) continue;
              const std::string nm = m.name;
              if (nm.find("Bell") == std::string::npos &&
                  nm.find("Shelf") == std::string::npos &&
                  nm.find("Hi-Q") == std::string::npos &&
                  nm.find("x3") == std::string::npos &&
                  nm.find("/3") == std::string::npos &&
                  nm.find("All") == std::string::npos &&
                  nm.find("Transformer") == std::string::npos) {
                continue;
              }
              addToggle(static_cast<int>(p));
            }
          }
          static const double px[4] = {10.0, 62.0, 10.0, 62.0};
          static const double py[4] = {90.0, 90.0, 140.0, 140.0};
          for (size_t j = 0; j < toggleSlots.size() && j < 4; ++j) {
            const peer::ParamMeta& m =
                hub_.meta(i, toggleSlots[j]);
            Widget b;
            b.kind = Kind::InsertPill;
            b.index = i;
            b.plus = toggleSlots[j];
            b.x = x + px[j];
            b.y = kStripTop + py[j];
            b.w = 48.0;
            b.h = 22.0;
            b.label = toggleSlots[j] == eqIn ? "EQ IN" : m.name;
            widgets_.push_back(b);
          }
          // Pick gain controls for the correct bands.
          std::vector<int> gains;
          const char* bandSyms[4] = {"lf_gain", "lm_gain", "hm_gain",
                                     "hf_gain"};
          for (const char* sym : bandSyms) {
            const int slot = metaSlot(sym);
            if (slot >= 0) gains.push_back(slot);
          }
          if (gains.size() < 3 && modelName[0]) {
            std::vector<int> groupKnobs;
            const uint32_t pc = hub_.paramCount(i);
            for (uint32_t p = 0; p < pc; ++p) {
              const peer::ParamMeta& m = hub_.meta(i, static_cast<int>(p));
              if (m.flags & peer::kMetaHidden) continue;
              if (metaIsPill(m)) continue;
              if (std::strcmp(m.group, modelName) != 0) continue;
              if (std::strstr(m.symbol, "gain") != nullptr ||
                  std::strstr(m.name, "Gain") != nullptr ||
                  std::string(m.unit) == "db" || std::string(m.unit) == "dB") {
                groupKnobs.push_back(static_cast<int>(p));
              }
            }
            if (groupKnobs.empty()) {
              for (uint32_t p = 0; p < pc; ++p) {
                const peer::ParamMeta& m = hub_.meta(i, static_cast<int>(p));
                if (m.flags & peer::kMetaHidden) continue;
                if (metaIsPill(m)) continue;
                if (std::strcmp(m.group, modelName) != 0) continue;
                groupKnobs.push_back(static_cast<int>(p));
              }
            }
            gains = groupKnobs;
          }
          if (gains.size() > 6) {
            std::vector<int> sampled;
            const int n = static_cast<int>(gains.size());
            for (int k = 0; k < 6; ++k) {
              const int idx = static_cast<int>(
                  std::lround(k * (n - 1) / 5.0));
              if (sampled.empty() || sampled.back() != gains[idx]) {
                sampled.push_back(gains[idx]);
              }
            }
            gains = sampled;
          }
          const int n = static_cast<int>(gains.size());
          const bool compact = n > 4;
          const double r = compact ? 18.0 : 21.0;
          for (int j = 0; j < n; ++j) {
            const peer::ParamMeta& m = hub_.meta(i, gains[j]);
            const bool second = (j % 2) == 1;
            const int row = j / 2;
            double cx = second ? x + 86.0 : x + 34.0;
            if (!second && j == n - 1 && !compact) cx = x + 60.0;
            const double cy =
                compact ? kStripTop + 205.0 + row * 95.0
                        : kStripTop + 250.0 + row * 110.0;
            Widget k;
            k.kind = Kind::InsertKnob;
            k.index = i;
            k.plus = gains[j];
            k.x = cx;
            k.y = cy;
            k.r = r;
            k.label = m.name;
            k.palette = static_cast<int>((j + 1) % 4);
            widgets_.push_back(k);
          }
          break;
        }
        case 3: {  // dynamics: model selector, comp/gate controls
          int modelSlot = metaSlot("comp_model");
          if (modelSlot < 0) modelSlot = metaSlot("comp_type");
          if (modelSlot >= 0) {
            Widget b;
            b.kind = Kind::InsertPill;
            b.index = i;
            b.plus = modelSlot;
            b.x = x + 6.0;
            b.y = kStripTop + 46.0;
            b.w = 108.0;
            b.h = 24.0;
            b.r = 0.0;
            b.label = "COMP MODEL";
            widgets_.push_back(b);
          }
          const char* toggleSyms[4] = {"comp_in", "comp_auto", "gate_in",
                                       "gate_fast"};
          const char* toggleLabels[4] = {"COMP IN", "AUTO", "GATE",
                                         "F.ATK"};
          static const double tx[4] = {10.0, 62.0, 10.0, 62.0};
          static const double ty[4] = {90.0, 90.0, 140.0, 140.0};
          for (int j = 0; j < 4; ++j) {
            const int slot = metaSlot(toggleSyms[j]);
            if (slot < 0) continue;
            Widget b;
            b.kind = Kind::InsertPill;
            b.index = i;
            b.plus = slot;
            b.x = x + tx[j];
            b.y = kStripTop + ty[j];
            b.w = 48.0;
            b.h = 22.0;
            b.label = toggleLabels[j];
            widgets_.push_back(b);
          }
          const struct { const char* sym; const char* shortLabel; } compOrder[] = {
              {"comp_threshold", "THRESH"}, {"c4c_threshold", "THRESH"},
              {"comp_ratio", "RATIO"},      {"c4c_ratio", "RATIO"},
              {"comp_attack", "ATTACK"},    {"comp_release", "RELEASE"},
              {"c4c_release", "RELEASE"},   {"comp_makeup", "MAKEUP"},
              {"comp_mix", "MIX"},          {"comp_input", "INPUT"},
              {"comp_output", "OUTPUT"},    {"comp_knee", "KNEE"},
              {"comp_distortion", "DIST"},  {"comp_sc_hpf", "SC HPF"},
              {"comp_beef", "BEEF"},        {"comp_air", "AIR"}};
          std::vector<int> knobs;
          std::vector<const char*> labels;
          auto addKnob = [&](int slot, const char* label) {
            if (slot < 0 || knobs.size() >= 8) return;
            for (int k : knobs) if (k == slot) return;
            for (const char* existing : labels) {
              if (std::strcmp(existing, label) == 0) return;
            }
            knobs.push_back(slot);
            labels.push_back(label);
          };
          for (const auto& co : compOrder) {
            if (knobs.size() >= 6) break;
            addKnob(metaSlot(co.sym), co.shortLabel);
          }
          addKnob(metaSlot("gate_threshold"), "G THR");
          addKnob(metaSlot("gate_release"), "G REL");
          if (knobs.size() < 4) {
            addKnob(metaSlot("gate_range"), "RANGE");
            addKnob(metaSlot("gate_hold"), "HOLD");
          }
          const int n = static_cast<int>(knobs.size());
          const bool compact = n > 4;
          const double r = compact ? 17.0 : 21.0;
          const int rows = (n + 1) / 2;
          const double firstY = compact ? 208.0 : 250.0;
          const double lastY = compact ? 452.0 : 360.0;
          for (int j = 0; j < n; ++j) {
            const bool second = (j % 2) == 1;
            const int row = j / 2;
            double cx = second ? x + 86.0 : x + 34.0;
            if (!second && j == n - 1 && !compact) cx = x + 60.0;
            double cy;
            if (rows <= 1) cy = kStripTop + firstY;
            else {
              cy = kStripTop + firstY +
                   row * (lastY - firstY) / std::max(1, rows - 1);
            }
            Widget k;
            k.kind = Kind::InsertKnob;
            k.index = i;
            k.plus = knobs[j];
            k.x = cx;
            k.y = cy;
            k.r = r;
            k.label = labels[static_cast<size_t>(j)];
            k.palette = static_cast<int>((j + 1) % 4);
            widgets_.push_back(k);
          }
          break;
        }
        default: {  // output fader with the four insert slots above it
          for (int slot = 1; slot <= 4; ++slot) {
            Widget c;
            c.kind = Kind::InsertCell;
            c.index = i;
            c.value = slot;
            c.x = x + 6 + ((slot - 1) % 2) * 56;
            c.y = kStripTop + 40 + ((slot - 1) / 2) * 22;
            c.w = 52;
            c.h = 18;
            widgets_.push_back(c);
          }
          const int outSlot = metaSlot("output");
          if (outSlot >= 0) {
            Widget f;
            f.kind = Kind::RemoteFader;
            f.index = i;
            f.plus = outSlot;
            f.x = x + 34;
            f.y = kStripTop + 96;
            f.w = 60.0;
            f.h = 366.0;
            f.label = "OUTPUT";
            widgets_.push_back(f);
          }
          mpill("limiter_on", x + 14, kStripTop + 490, 60, 22, "LIMIT");
          mpill("oversample", x + 78, kStripTop + 490, 32, 22, "OS");
          break;
        }
      }
    } else {
      switch (view_) {
        case 0:  // mix
          remote(i, ch::kInput, x + 34, kStripTop + 84, 21, "INPUT", 0);
          remote(i, ch::kCompThreshold, x + 86, kStripTop + 84, 21, "COMP", 0);
          remote(i, ch::kCompMakeup, x + 34, kStripTop + 192, 21, "MAKEUP", 0);
          remote(i, ch::kOutput, x + 86, kStripTop + 192, 21, "OUTPUT", 0);
          rpill(i, ch::kCompIn, x + 16, kStripTop + 262, 48, 22, "COMP");
          rpill(i, ch::kEqIn, x + 68, kStripTop + 262, 38, 22, "EQ");
          break;
        case 1:  // input / colour / filters
          remote(i, ch::kInput, x + 34, kStripTop + 84, 21, "INPUT", 0);
          remote(i, 4, x + 86, kStripTop + 84, 21, "COLOUR", 4);
          remote(i, 5, x + 34, kStripTop + 192, 21, "HPF", 5);
          remote(i, 6, x + 86, kStripTop + 192, 21, "LPF", 5);
          rpill(i, ch::kEnabled, x + 12, kStripTop + 262, 50, 22, "POWER");
          rpill(i, 2, x + 66, kStripTop + 262, 40, 22, "POL");
          rpill(i, 3, x + 20, kStripTop + 294, 80, 22, "COLOUR");
          break;
        case 2:  // eq
          remote(i, 9, x + 34, kStripTop + 84, 21, "LF", 1);
          remote(i, 12, x + 86, kStripTop + 84, 21, "LMF", 0);
          remote(i, 15, x + 34, kStripTop + 192, 21, "HMF", 3);
          remote(i, 18, x + 86, kStripTop + 192, 21, "HF", 2);
          rpill(i, ch::kEqIn, x + 10, kStripTop + 262, 46, 22, "EQ IN");
          rpill(i, 7, x + 60, kStripTop + 262, 50, 22, "TYPE");
          rpill(i, 11, x + 10, kStripTop + 294, 46, 22, "LF BELL");
          rpill(i, 20, x + 60, kStripTop + 294, 50, 22, "HF BELL");
          break;
        case 3:  // dynamics
          remote(i, ch::kCompThreshold, x + 34, kStripTop + 84, 21, "THRESH", 0);
          remote(i, ch::kCompMakeup, x + 86, kStripTop + 84, 21, "MAKEUP", 0);
          remote(i, 28, x + 34, kStripTop + 192, 21, "GATE THR", 3);
          remote(i, 30, x + 86, kStripTop + 192, 21, "GATE REL", 3);
          rpill(i, ch::kCompIn, x + 10, kStripTop + 262, 46, 22, "COMP");
          rpill(i, 26, x + 60, kStripTop + 262, 50, 22, "AUTO");
          rpill(i, 27, x + 10, kStripTop + 294, 46, 22, "GATE");
          rpill(i, 25, x + 60, kStripTop + 294, 50, 22, "F.ATK");
          break;
        default: {  // output fader with the four insert slots above it
          for (int slot = 1; slot <= 4; ++slot) {
            Widget c;
            c.kind = Kind::InsertCell;
            c.index = i;
            c.value = slot;
            c.x = x + 6 + ((slot - 1) % 2) * 56;
            c.y = kStripTop + 40 + ((slot - 1) / 2) * 22;
            c.w = 52;
            c.h = 18;
            widgets_.push_back(c);
          }
          Widget f;
          f.kind = Kind::RemoteFader;
          f.index = i;
          f.plus = ch::kOutput;
          f.x = x + 34;
          f.y = kStripTop + 96;
          f.w = 60.0;
          f.h = 366.0;
          f.label = "OUTPUT";
          widgets_.push_back(f);
          rpill(i, 37, x + 14, kStripTop + 490, 60, 22, "LIMIT");
          rpill(i, 35, x + 78, kStripTop + 490, 32, 22, "OS");
          break;
        }
      }
    }
    {
      Widget m;
      m.kind = Kind::Mute;
      m.index = i;
      m.x = x + 10;
      m.y = kStripTop + 556;
      m.w = 46;
      m.h = 22;
      m.label = "MUTE";
      widgets_.push_back(m);
    }
    {
      Widget so;
      so.kind = Kind::Solo;
      so.index = i;
      so.x = x + 62;
      so.y = kStripTop + 556;
      so.w = 46;
      so.h = 22;
      so.label = "SOLO";
      widgets_.push_back(so);
    }
    ++shown;
  }
  }

  const double bx = kBusX + 8;
  pill(P_COMP_IN, bx, 138, 54, 20, "COMP");
  knob(P_COMP_THRESHOLD, bx + 30, 218, 19, "THRESH", 0);
  knob(P_COMP_RATIO, bx + 96, 218, 19, "RATIO", 0);
  knob(P_COMP_MIX, bx + 162, 218, 17, "MIX", 0);
  knob(P_COMP_ATTACK, bx + 30, 316, 19, "ATTACK", 0);
  knob(P_COMP_RELEASE, bx + 96, 316, 19, "RELEASE", 0);

  pill(P_EQ_IN, bx, 386, 40, 20, "EQ");
  pill(P_EQ_TYPE, bx + 48, 386, 60, 20, "TYPE");
  // Left column shares one axis: THRESH, ATTACK, LF and SUM.
  knob(P_EQ_LF_GAIN, bx + 30, 466, 19, "LF", 1);
  knob(P_EQ_LM_GAIN, bx + 82, 466, 19, "LMF", 0);
  knob(P_EQ_HM_GAIN, bx + 134, 466, 19, "HMF", 3);
  knob(P_EQ_HF_GAIN, bx + 186, 466, 19, "HF", 2);

  knob(P_SUM_AMOUNT, bx + 30, 600, 20, "SUM", 4);

  pill(P_LIMITER, bx + 8, 676, 60, 20, "LIMIT");
  knob(P_INPUT, bx + 110, 700, 17, "IN", 0);
  knob(P_OUTPUT, bx + 172, 700, 19, "OUT", 0);

  // Transport row between the bottom corner screws.
  if (oscHidden_) {
    Widget chip;
    chip.kind = Kind::OscHide;
    chip.x = 478.0;
    chip.y = 724.0;
    chip.w = 64.0;
    chip.h = 22.0;
    widgets_.push_back(chip);
    transportX0_ = chip.x;
    transportRowW_ = chip.w;
    transportChip_ = true;
  } else {
    constexpr double kTransportW = 40.0;
    constexpr double kTransportGap = 6.0;
    constexpr double kLoopW = 46.0;
    constexpr double kTimeW = 88.0;
    constexpr double kHideW = 16.0;
    constexpr double kSetupW = 44.0;
    const double cluster = 5 * kTransportW + 4 * kTransportGap;
    const double total = cluster + 10.0 + kLoopW + 10.0 + kTimeW + 8.0 +
                         kSetupW + 8.0 + kHideW;
    const double transportX = 20.0 + (1000.0 - 20.0 - total) * 0.5;
    transportX0_ = transportX;
    transportRowW_ = total;
    transportChip_ = false;
    for (int i = 0; i < 5; ++i) {
      Widget t;
      t.kind = Kind::Transport;
      t.value = static_cast<double>(i);
      t.x = transportX + i * (kTransportW + kTransportGap);
      t.y = 724.0;
      t.w = kTransportW;
      t.h = 22.0;
      widgets_.push_back(t);
    }
    const double loopX = transportX + cluster + 10.0;
    Widget loop;
    loop.kind = Kind::Transport;
    loop.value = static_cast<double>(kTransportLoop);
    loop.x = loopX;
    loop.y = 724.0;
    loop.w = kLoopW;
    loop.h = 22.0;
    widgets_.push_back(loop);
    timeX_ = loopX + kLoopW + 10.0;
    timeW_ = kTimeW;
    Widget setup;
    setup.kind = Kind::OscSetup;
    setup.x = timeX_ + kTimeW + 8.0;
    setup.y = 724.0;
    setup.w = kSetupW;
    setup.h = 22.0;
    widgets_.push_back(setup);
    Widget hide;
    hide.kind = Kind::OscHide;
    hide.x = setup.x + kSetupW + 8.0;
    hide.y = 724.0;
    hide.w = kHideW;
    hide.h = 22.0;
    widgets_.push_back(hide);
  }
}

void Panel::layoutHostStrips(const PanelState& state) {
  (void)state;
  for (int t = 0; t < kHostTracks; ++t) {
    const double x = kStripX0 + t * (kStripW + kStripGap);
    Widget name;
    name.kind = Kind::OscStrip;
    name.index = t;
    name.x = x;
    name.y = kStripTop + 2;
    name.w = kStripW;
    name.h = 26.0;
    widgets_.push_back(name);

    Widget pan;
    pan.kind = Kind::OscKnob;
    pan.index = t;
    pan.value = kHostPan;
    pan.x = x + 30;
    pan.y = kStripTop + 80;
    pan.r = 17;
    pan.label = "PAN";
    widgets_.push_back(pan);

    Widget fader;
    fader.kind = Kind::OscFader;
    fader.index = t;
    fader.value = kHostVolume;
    fader.x = x + 90;
    fader.y = kStripTop + 52;
    fader.h = 250;
    widgets_.push_back(fader);

    struct ButtonSpec {
      int control;
      double bx;
      double by;
      double w;
      const char* label;
    };
    const ButtonSpec buttons[] = {
        {kHostMute, 8, 318, 46, "MUTE"},
        {kHostSolo, 66, 318, 46, "SOLO"},
        {kHostRec, 8, 346, 46, "REC"},
        {kHostSelect, 66, 346, 46, "SEL"},
    };
    for (const ButtonSpec& b : buttons) {
      Widget pill;
      pill.kind = Kind::OscPill;
      pill.index = t;
      pill.value = b.control;
      pill.x = x + b.bx;
      pill.y = kStripTop + b.by;
      pill.w = b.w;
      pill.h = 22;
      pill.label = b.label;
      widgets_.push_back(pill);
    }
  }
}

void Panel::oscSettingsGeometry() {
  constexpr double px = 330.0, py = 170.0, pw = 620.0, ph = 390.0;
  oscSendRect_ = {px + 170.0, py + 84.0, 96.0, 26.0};
  oscRecvRect_ = {px + 170.0, py + 122.0, 96.0, 26.0};
  oscSyncRect_ = {px + 20.0, py + ph - 54.0, 130.0, 32.0};
  oscCloseRect_ = {px + pw - 110.0, py + ph - 54.0, 90.0, 32.0};
}

void Panel::drawOscSettings(cairo_t* cr, const PanelState& state) {
  oscSettingsGeometry();
  constexpr double px = 330.0, py = 170.0, pw = 620.0, ph = 390.0;

  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.55);
  cairo_paint(cr);
  plate(cr, px, py, pw, ph, nullptr);

  text(cr, "OSC SETTINGS", px + 20, py + 32, 14, 0, kLegend.r, kLegend.g,
       kLegend.b);
  const char* host = state.oscProtocol == 1
                         ? "ARDOUR"
                         : (state.oscProtocol == 2 ? "AUTO (ARDOUR + REAPER)"
                                                   : "REAPER");
  text(cr, host, px + 20, py + 58, 10, 0, kLegendDim.r, kLegendDim.g,
       kLegendDim.b);
  cairo_arc(cr, px + pw - 116, py + 54, 3.5, 0.0, 6.2831853);
  setRgb(cr, state.osc ? Rgb{0.24, 0.76, 0.50} : Rgb{0.55, 0.34, 0.30});
  cairo_fill(cr);
  text(cr, state.osc ? "ONLINE" : "OFFLINE", px + pw - 106, py + 57, 8,
       0, kLegendDim.r, kLegendDim.g, kLegendDim.b);

  auto portRow = [&](const Rect& rect, const char* label, const char* hint,
                     int value, bool edit) {
    text(cr, label, px + 20, rect.y + 18, 9, 0, kLegend.r, kLegend.g,
         kLegend.b);
    roundRect(cr, rect.x, rect.y, rect.w, rect.h, 3);
    setRgb(cr, {0.07, 0.08, 0.09});
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
    cairo_set_line_width(cr, 1.0);
    roundRect(cr, rect.x + 0.5, rect.y + 0.5, rect.w - 1, rect.h - 1, 3);
    cairo_stroke(cr);
    char buf[16];
    if (edit) {
      std::snprintf(buf, sizeof(buf), "%s_", editText_.c_str());
    } else {
      std::snprintf(buf, sizeof(buf), "%d", value);
    }
    text(cr, buf, rect.x + rect.w * 0.5, rect.y + 18, 11, 1, kLegend.r,
         kLegend.g, kLegend.b);
    text(cr, hint, rect.x + rect.w + 12, rect.y + 17, 8, 0, kLegendDim.r,
         kLegendDim.g, kLegendDim.b);
  };
  const bool editingSend =
      editing_ && editKind_ == 3 && editPortKind_ == 0;
  const bool editingRecv =
      editing_ && editKind_ == 3 && editPortKind_ == 1;
  portRow(oscSendRect_, "SEND PORT", "plug-in to host, e.g. 8000",
          state.oscSendPort, editingSend);
  portRow(oscRecvRect_, "RECEIVE PORT", "host to plug-in, e.g. 9000",
          state.oscRecvPort, editingRecv);

  if (state.oscProtocol != 0) {
    text(cr, "Ardour: Preferences > Control Surfaces > Open Sound Control",
         px + 20, py + 186, 9, 0, kLegendDim.r, kLegendDim.g, kLegendDim.b);
    text(cr, "Ardour listens on UDP 3819 and replies to the RECEIVE port.",
         px + 20, py + 204, 9, 0, kLegendDim.r, kLegendDim.g, kLegendDim.b);
  }
  if (state.oscProtocol != 1) {
    text(cr, "REAPER: Preferences > Control/OSC/web > Add > OSC",
         px + 20, py + 222, 9, 0, kLegendDim.r, kLegendDim.g, kLegendDim.b);
    text(cr, "Mode: Configure device IP+local port   Device IP: 127.0.0.1",
         px + 20, py + 240, 9, 0, kLegendDim.r, kLegendDim.g, kLegendDim.b);
    text(cr, "Device port = RECEIVE   Local listen port = SEND   Pattern: Default",
         px + 20, py + 258, 9, 0, kLegendDim.r, kLegendDim.g, kLegendDim.b);
    text(cr, "REAPER publishes each track as the sweep selects it; SYNC re-reads.",
         px + 20, py + 276, 8.5, 0, kLegendDim.r, kLegendDim.g,
         kLegendDim.b);
  }
  text(cr, "Ports are session-only; set SUITE_OSC_SEND_PORT / SUITE_OSC_RECV_PORT",
       px + 20, py + 300, 8.5, 0, kLegendDim.r, kLegendDim.g, kLegendDim.b);
  text(cr, "to keep them.", px + 20, py + 316, 8.5, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);

  auto button = [&](const Rect& rect, const char* label, bool accent) {
    roundRect(cr, rect.x, rect.y, rect.w, rect.h, 4);
    setRgb(cr, accent ? kAccent : kBtnOff);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.30);
    cairo_set_line_width(cr, 1.0);
    roundRect(cr, rect.x + 0.5, rect.y + 0.5, rect.w - 1, rect.h - 1, 4);
    cairo_stroke(cr);
    text(cr, label, rect.x + rect.w * 0.5, rect.y + 21, 9, 1,
         accent ? 1.0 : kBtnText.r, accent ? 1.0 : kBtnText.g,
         accent ? 1.0 : kBtnText.b);
  };
  button(oscSyncRect_, "SYNC TRACKS", true);
  button(oscCloseRect_, "CLOSE", false);
}

bool Panel::pointerDownOscSettings(Shared& shared, PanelState& state,
                                   double x, double y) {
  (void)shared;
  oscSettingsGeometry();
  constexpr double px = 330.0, py = 170.0, pw = 620.0, ph = 390.0;
  if (oscCloseRect_.hit(x, y)) {
    oscSettings_ = false;
    editPortKind_ = -1;
    return true;
  }
  if (oscSyncRect_.hit(x, y)) {
    // Jump straight to the DAW's current positions, then keep adopting its
    // levels while the fresh state arrives so the jump lands on the values it
    // actually reports.  After that the faders lock (non-motorized).
    for (int i = 0; i < kHostTracks; ++i) {
      oscLocalValid_[i] = state.host[i].valid;
      oscLocalVolume_[i] = state.host[i].volume;
      oscGrab_[i] = true;
    }
    oscLocalBank_ = state.hostBank;
    oscSyncUntil_ = steadyMs() + 1500.0;
    if (state.oscSync) state.oscSync();
    return true;
  }
  auto beginPortEdit = [&](int kind, int value) {
    editing_ = true;
    editKind_ = 3;
    editPortKind_ = kind;
    editSend_ = state.oscSendPort;
    editRecv_ = state.oscRecvPort;
    editText_.clear();
    char buf[8];
    std::snprintf(buf, sizeof(buf), "%d", value);
    editText_ = buf;
  };
  if (oscSendRect_.hit(x, y)) {
    beginPortEdit(0, state.oscSendPort);
    return true;
  }
  if (oscRecvRect_.hit(x, y)) {
    beginPortEdit(1, state.oscRecvPort);
    return true;
  }
  if (x >= px && x <= px + pw && y >= py && y <= py + ph) {
    return true;  // modal sheet: swallow clicks inside
  }
  oscSettings_ = false;
  editPortKind_ = -1;
  return true;
}

void Panel::drawHostStrips(cairo_t* cr, const PanelState& state) {
  for (int t = 0; t < kHostTracks; ++t) {
    const double x = kStripX0 + t * (kStripW + kStripGap);
    const HostTrack& h = state.host[t];
    roundRect(cr, x, kStripTop, kStripW, kStripH, 6);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.14);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.06);
    cairo_set_line_width(cr, 1.0);
    roundRect(cr, x + 0.5, kStripTop + 0.5, kStripW - 1, kStripH - 1, 6);
    cairo_stroke(cr);

    if (h.gain[0]) {
      text(cr, h.gain, x + 30, kStripTop + 142, 8.0, 1, kLegendDim.r,
           kLegendDim.g, kLegendDim.b);
    }
    text(cr, "VOL", x + 90, kStripTop + 312, 7.0, 1, kLegendDim.r,
         kLegendDim.g, kLegendDim.b);
    char number[16];
    std::snprintf(number, sizeof(number), "TRK %d",
                  state.hostBank * kHostTracks + t + 1);
    text(cr, number, x + 90, kStripTop + 420, 7.0, 1, kLegendDim.r,
         kLegendDim.g, kLegendDim.b);
    meter(cr, x + 8, kStripTop + 382, 44, 150, h.vuL, h.vuR);
    text(cr, "LVL", x + 30, kStripTop + 548, 7.0, 1, kLegendDim.r,
         kLegendDim.g, kLegendDim.b);
  }
}

void Panel::layoutDetail() {
  auto pillWidget = [&](int plus, double x, double y, double w, double h,
                        const char* label) {
    Widget b;
    b.kind = Kind::RemotePill;
    b.index = detail_;
    b.plus = plus;
    b.x = x;
    b.y = y;
    b.w = w;
    b.h = h;
    b.label = label;
    widgets_.push_back(b);
  };
  auto buttonWidget = [&](int plus, double x, double y, double w, double h,
                          double value, const char* label) {
    Widget b;
    b.kind = Kind::RemoteButton;
    b.index = detail_;
    b.plus = plus;
    b.x = x;
    b.y = y;
    b.w = w;
    b.h = h;
    b.value = value;
    b.label = label;
    widgets_.push_back(b);
  };
  auto knobWidget = [&](int plus, double x, double y, double r,
                        const char* label, int palette) {
    Widget k;
    k.kind = Kind::Remote;
    k.index = detail_;
    k.plus = plus;
    k.x = x;
    k.y = y;
    k.r = r;
    k.label = label;
    k.palette = palette;
    widgets_.push_back(k);
  };

  // Header row, inset past the corner screw.
  {
    Widget back;
    back.kind = Kind::Page;
    back.value = 0.0;
    back.x = 44;
    back.y = 80;
    back.w = 100;
    back.h = 26;
    back.label = "< MIX BUS";
    widgets_.push_back(back);
  }
  // Tabs: the channel page plus one per insert assigned to this channel.
  {
    Widget tab;
    tab.kind = Kind::InsertTab;
    tab.value = 0;
    tab.index = detail_;
    tab.x = 156.0;
    tab.y = 80;
    tab.w = 70;
    tab.h = 26;
    tab.label = "CHANNEL";
    widgets_.push_back(tab);
  }
  double tabX = 234.0;
  for (int slot = 1; slot <= 4; ++slot) {
    const int entry = linkedInsert(detail_, slot);
    if (entry < 0) continue;
    Widget tab;
    tab.kind = Kind::InsertTab;
    tab.value = slot;
    tab.index = entry;
    tab.x = tabX;
    tab.y = 80;
    tab.w = 66;
    tab.h = 26;
    tab.label = hub_.name(entry);
    widgets_.push_back(tab);
    tabX += 72.0;
  }
  if (insertSlot_ > 0) {
    if (linkedInsert(detail_, insertSlot_) < 0) {
      insertSlot_ = 0;
    } else {
      layoutInsertPage();
      return;
    }
  }
  if (hub_.metaReady(detail_) &&
      std::strcmp(hub_.name(detail_), "Suite Channel Plus") != 0) {
    layoutChannelMeta();
    return;
  }

  // INPUT / COLOUR
  pillWidget(0, 30, 141, 58, 20, "POWER");
  pillWidget(2, 94, 141, 38, 20, "POL");
  knobWidget(1, 66, 197, 20, "INPUT", 0);
  knobWidget(4, 142, 197, 20, "COLOUR", 4);
  pillWidget(3, 200, 185, 92, 22, "COLOUR");

  // DYNAMICS
  pillWidget(22, 30, 286, 58, 20, "COMP IN");
  buttonWidget(21, 94, 286, 40, 20, 0.0, "VCA");
  buttonWidget(21, 138, 286, 40, 20, 1.0, "76");
  knobWidget(23, 62, 356, 22, "THRESH", 0);
  knobWidget(24, 136, 356, 22, "MAKEUP", 0);
  pillWidget(25, 204, 338, 46, 20, "F.ATK");
  pillWidget(26, 204, 364, 46, 20, "AUTO");
  pillWidget(33, 204, 390, 46, 20, "POST EQ");

  // GATE
  pillWidget(27, 30, 478, 54, 20, "GATE IN");
  pillWidget(32, 90, 478, 62, 20, "MODE");
  knobWidget(28, 56, 546, 20, "THRESH", 3);
  knobWidget(29, 112, 546, 20, "RANGE", 3);
  knobWidget(30, 168, 546, 20, "RELEASE", 3);
  pillWidget(31, 228, 536, 44, 20, "F.ATK");
  knobWidget(36, 246, 596, 14, "HOLD", 3);

  // FILTERS
  knobWidget(5, 72, 704, 17, "HPF", 5);
  knobWidget(6, 180, 704, 17, "LPF", 5);

  // EQUALISER
  pillWidget(8, 322, 140, 46, 20, "EQ IN");
  buttonWidget(7, 374, 140, 64, 20, 0.0, "BROWN");
  buttonWidget(7, 444, 140, 64, 20, 1.0, "BLACK");
  knobWidget(9, 392, 222, 24, "LF GAIN", 1);
  knobWidget(10, 546, 222, 22, "LF FREQ", 1);
  pillWidget(11, 664, 210, 62, 20, "LF BELL");
  knobWidget(12, 392, 332, 24, "LMF GAIN", 0);
  knobWidget(13, 546, 332, 22, "LMF FREQ", 0);
  knobWidget(14, 700, 332, 22, "LMF Q", 0);
  knobWidget(15, 392, 442, 24, "HMF GAIN", 3);
  knobWidget(16, 546, 442, 22, "HMF FREQ", 3);
  knobWidget(17, 700, 442, 22, "HMF Q", 3);
  knobWidget(18, 392, 552, 24, "HF GAIN", 2);
  knobWidget(19, 546, 552, 22, "HF FREQ", 2);
  pillWidget(20, 664, 540, 62, 20, "HF BELL");

  // OUTPUT
  {
    Widget f;
    f.kind = Kind::RemoteFader;
    f.index = detail_;
    f.plus = 34;
    f.x = 1058;
    f.y = 190;
    f.w = 60.0;
    f.h = 430.0;
    f.label = "OUTPUT";
    widgets_.push_back(f);
  }
  pillWidget(37, 1004, 640, 62, 22, "LIMIT");
  pillWidget(35, 1074, 640, 66, 22, "OVERSAMPLE");
}

void Panel::layout(const Shared& shared, const PanelState& state) {
  widgets_.clear();
  insertHeaders_.clear();
  if (page_ == 0) {
    layoutBus(shared, state);
  } else {
    layoutDetail();
  }
  if (pickerOpen_) layoutPicker();
}

bool Panel::pointerDown(Shared& shared, PanelState& state, double x, double y,
                        bool fine) {
  if (editing_) closeEdit();
  layout(shared, state);
  state.fine = fine;
  if (oscSettings_ && pointerDownOscSettings(shared, state, x, y)) {
    return true;
  }
  if (pickerOpen_) {
    const bool inside = x >= pickerX_ && x <= pickerX_ + pickerW_ &&
                        y >= pickerY_ && y <= pickerY_ + pickerH_;
    if (!inside) {
      pickerOpen_ = false;
      return true;
    }
  }
  for (const Widget& w : widgets_) {
    const bool hit =
        (w.kind == Kind::Knob || w.kind == Kind::Remote ||
         w.kind == Kind::InsertKnob || w.kind == Kind::OscKnob)
            ? ((x - w.x) * (x - w.x) + (y - w.y) * (y - w.y) <=
               w.r * w.r * 1.6)
            : (w.kind == Kind::OscFader)
                  ? (x >= w.x - 26.0 && x <= w.x + 26.0 && y >= w.y &&
                     y <= w.y + w.h)
                  : (x >= w.x && x <= w.x + w.w && y >= w.y &&
                     y <= w.y + w.h);
    if (!hit) continue;
    if (pickerOpen_ && w.kind != Kind::PickerItem &&
        w.kind != Kind::PickerCancel && w.kind != Kind::PickerAll) {
      continue;  // the picker is modal over the strips
    }
    if (w.kind == Kind::PickerAll) {
      pickerShowAll_ = !pickerShowAll_;
      layout(shared, state);
      return true;
    }
    if (w.kind == Kind::PickerItem) {
      const int entry = pickerEntries_[static_cast<size_t>(w.index)];
      hub_.setLink(entry, pickerBus_, pickerChannel_, pickerSlot_);
      pickerOpen_ = false;
      return true;
    }
    if (w.kind == Kind::PickerCancel) {
      pickerOpen_ = false;
      return true;
    }
    if (w.kind == Kind::InsertCell) {
      const int entry = linkedInsert(w.index, static_cast<int>(w.value));
      if (entry < 0) {
        openPicker(w.index, static_cast<int>(w.value));
        return true;
      }
      const int bypass = hub_.bypassParam(entry);
      if (bypass >= 0) {
        const bool on = hub_.value(entry, bypass) > 0.5;
        hub_.write(entry, bypass, on ? 0.0 : 1.0);
      }
      return true;
    }
    // Double-click resets the control to its default.
    uint64_t id = 0;
    if (w.kind == Kind::Knob) {
      id = 0x10000000ull + w.param;
    } else if (w.kind == Kind::Remote || w.kind == Kind::RemoteFader ||
               w.kind == Kind::RemotePill || w.kind == Kind::RemoteButton) {
      id = 0x20000000ull + static_cast<uint64_t>(w.index) * 64 +
           static_cast<uint64_t>(w.plus + 1);
    } else if (w.kind == Kind::InsertKnob || w.kind == Kind::InsertPill) {
      id = 0x30000000ull + static_cast<uint64_t>(w.index) * 256 +
           static_cast<uint64_t>(w.plus + 1);
    }
    const double now = steadyMs();
    if (id != 0 && id == lastClickId_ && now - lastClickMs_ < 350.0) {
      resetWidget(shared, w);
      lastClickId_ = 0;
      lastClickMs_ = now;
      return true;
    }
    lastClickId_ = id;
    lastClickMs_ = now;
    switch (w.kind) {
      case Kind::InsertCell:
      case Kind::PickerItem:
      case Kind::PickerAll:
      case Kind::PickerCancel:
        return true;  // handled above
      case Kind::Transport:
        flashAction_ = static_cast<int>(w.value);
        flashUntil_ = steadyMs() + 180.0;
        if (state.transport) {
          state.transport(static_cast<int>(w.value));
        }
        return true;
      case Kind::OscHide:
        oscHidden_ = !oscHidden_;
        return true;
      case Kind::OscSetup:
        oscSettings_ = true;
        editing_ = false;
        editPortKind_ = -1;
        return true;
      case Kind::OscStrip:
        if (state.hostSelect) state.hostSelect(w.index);
        return true;
      case Kind::OscPill: {
        const int control = static_cast<int>(w.value);
        if (control == kHostSelect) {
          if (state.hostSelect) state.hostSelect(w.index);
          return true;
        }
        if (state.hostControl && w.index >= 0 && w.index < kHostTracks) {
          const HostTrack& h = state.host[w.index];
          const bool on = control == kHostMute ? h.mute
                          : control == kHostSolo ? h.solo
                                                 : h.rec;
          state.hostControl(w.index, control, on ? 0.0 : 1.0);
        }
        return true;
      }
      case Kind::OscFader: {
        const double top = w.y;
        const double bottom = w.y + w.h;
        const double v = clamp01((bottom - y) / std::max(1.0, bottom - top));
        oscHoldVolume_[w.index] = v;
        oscHoldVolumeUntil_[w.index] = steadyMs() + 2500.0;
        dragging_ = true;
        dragKind_ = 4;
        dragIndex_ = w.index;
        dragParam_ = -1;
        dragPlus_ = -1;
        dragY_ = y;
        dragStart_ = v;
        dragValue_ = v;
        if (state.hostControl) {
          state.hostControl(w.index, kHostVolume, v);
        }
        return true;
      }
      case Kind::OscKnob:
        dragging_ = true;
        dragKind_ = 5;
        dragIndex_ = w.index;
        dragParam_ = -1;
        dragPlus_ = -1;
        dragY_ = y;
        dragStart_ = (w.index >= 0 && w.index < kHostTracks)
                         ? state.host[w.index].pan
                         : 0.5;
        dragValue_ = dragStart_;
        return true;
      case Kind::InsertTab:
        insertSlot_ = static_cast<int>(w.value);
        return true;
      case Kind::InsertKnob:
        dragging_ = true;
        dragKind_ = 3;
        dragIndex_ = w.index;
        dragParam_ = w.plus;
        dragStart_ = insertNormalised(w.index, static_cast<uint32_t>(w.plus));
        dragY_ = y;
        return true;
      case Kind::InsertPill: {
        const peer::ParamMeta& m = hub_.meta(w.index, w.plus);
        const double v = hub_.value(w.index, w.plus);
        hub_.write(w.index, w.plus, nextMetaPillValue(m, v, 1));
        return true;
      }
      case Kind::View:
        view_ = static_cast<int>(w.value);
        return true;
      case Kind::Scroll:
        if (view_ == 5) {
          if (state.hostBankChange) {
            state.hostBankChange(static_cast<int>(w.value));
          }
          return true;
        }
        scroll_ = std::clamp(scroll_ + static_cast<int>(w.value), 0,
                             maxScroll());
        return true;
      case Kind::Page:
        if (w.value == 0.0) {
          page_ = 0;
        } else {
          page_ = 1;
          detail_ = w.index;
        }
        return true;
      case Kind::Rename:
        editKind_ = 0;
        editIndex_ = w.index;
        editKey_ = nameKey(w.index);
        editText_ = shared.names[editKey_];
        editing_ = true;
        return true;
      case Kind::Strip:
        state.selectedStrip = static_cast<int>(w.value);
        page_ = 1;
        detail_ = w.index;
        return true;
      case Kind::Tab:
        shared.set(P_BUS, w.value);
        bus_ = static_cast<int>(w.value + 0.5);
        scroll_ = 0;
        return true;
      case Kind::Capture: {
        hub_.refresh();
        int count = 0;
        if (bus_ > 0) {
          for (int i = 0; i < hub_.size(); ++i) {
            hub_.write(i, ch::kBus, bus_);
            ++count;
          }
        }
        captureCount_ = count;
        captureNoticeUntil_ =
            std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now().time_since_epoch())
                .count() +
            2200.0;
        return true;
      }
      case Kind::Pill:
        if (w.param == P_EQ_TYPE) {
          shared.set(P_EQ_TYPE, shared.get(P_EQ_TYPE) > 0.5 ? 0.0 : 1.0);
        } else {
          shared.set(w.param, shared.get(w.param) > 0.5 ? 0.0 : 1.0);
        }
        return true;
      case Kind::Mute: {
        const int key = nameKey(w.index);
        shared.muted[key] = !shared.muted[key];
        applyMuteSolo(shared);
        return true;
      }
      case Kind::Solo: {
        const int key = nameKey(w.index);
        shared.soloed[key] = !shared.soloed[key];
        applyMuteSolo(shared);
        return true;
      }
      case Kind::RemoteButton:
        hub_.write(w.index, w.plus, w.value);
        return true;
      case Kind::RemotePill: {
        const double v = hub_.value(w.index, w.plus);
        const int count = enumCount(w.plus);
        if (count > 0) {
          const int next = (static_cast<int>(v + 0.5) + 1) % count;
          hub_.write(w.index, w.plus, static_cast<double>(next));
        } else {
          hub_.write(w.index, w.plus, v > 0.5 ? 0.0 : 1.0);
        }
        return true;
      }
      case Kind::RemoteFader:
        dragging_ = true;
        dragKind_ = 2;
        dragIndex_ = w.index;
        dragPlus_ = w.plus;
        dragY_ = y;
        dragStart_ = hub_.value(w.index, w.plus);
        return true;
      case Kind::Knob:
        dragging_ = true;
        dragKind_ = 0;
        dragParam_ = static_cast<int>(w.param);
        dragY_ = y;
        dragStart_ = shared.get(w.param);
        return true;
      case Kind::Remote:
        dragging_ = true;
        dragKind_ = 1;
        dragIndex_ = w.index;
        dragPlus_ = w.plus;
        dragY_ = y;
        dragStart_ = hub_.value(w.index, w.plus);
        return true;
    }
  }
  return false;
}

bool Panel::pointerMove(Shared& shared, PanelState& state, double x, double y,
                        bool fine) {
  (void)x;
  (void)state;
  if (!dragging_) return false;
  if (dragKind_ == 2) {
    // Fader: full travel over ~380 px.
    const double delta = (dragY_ - y) / 380.0;
    dragValue_ = clamp01(dragStart_ + delta);
    hub_.write(dragIndex_, dragPlus_, dragValue_);
    return true;
  }
  if (dragKind_ == 3) {
    const double delta = (dragY_ - y) / 190.0;
    dragValue_ = clamp01(dragStart_ + delta);
    writeInsert(dragIndex_, static_cast<uint32_t>(dragParam_), dragValue_);
    return true;
  }
  if (dragKind_ == 4 || dragKind_ == 5) {
    const double span = (fine || state.fine) ? 640.0 : 190.0;
    const double v = clamp01(dragStart_ + (dragY_ - y) / span);
    dragValue_ = v;
    if (dragKind_ == 4) {
      oscHoldVolume_[dragIndex_] = v;
      oscHoldVolumeUntil_[dragIndex_] = steadyMs() + 2500.0;
    } else {
      oscHoldPan_[dragIndex_] = v;
      oscHoldPanUntil_[dragIndex_] = steadyMs() + 2500.0;
    }
    if (state.hostControl) {
      state.hostControl(dragIndex_,
                        dragKind_ == 4 ? kHostVolume : kHostPan, v);
    }
    return true;
  }
  const double span = (fine || state.fine) ? 640.0 : 190.0;
  const double delta = (dragY_ - y) / span;
  const double v = clamp01(dragStart_ + delta);
  dragValue_ = v;
  if (dragKind_ == 0) {
    shared.set(static_cast<uint32_t>(dragParam_), v);
  } else if (dragKind_ == 1) {
    hub_.write(dragIndex_, dragPlus_, v);
  }
  return true;
}

void Panel::pointerUp() {
  dragging_ = false;
  dragKind_ = -1;
  dragParam_ = -1;
  dragIndex_ = -1;
  dragPlus_ = -1;
}

bool Panel::sameEditTarget(const Widget& w) const {
  if (editKind_ == 0) {
    return w.kind == Kind::Rename && w.index == editIndex_;
  }
  if (editKind_ == 1) {
    return w.kind == Kind::Knob && static_cast<int>(w.param) == editParam_;
  }
  if (editKind_ == 2) {
    return (w.kind == Kind::Remote || w.kind == Kind::RemoteFader) &&
           w.index == editIndex_ && w.plus == editPlus_;
  }
  return false;
}

void Panel::closeEdit() {
  editing_ = false;
  editText_.clear();
  editKey_ = -1;
  editIndex_ = -1;
  editParam_ = -1;
  editPlus_ = -1;
  editPortKind_ = -1;
}

bool Panel::beginTextEntry(Shared& shared, PanelState& state, double x,
                           double y) {
  layout(shared, state);
  if (pickerOpen_) return false;
  const Widget* w = hitTest(x, y);
  // A second right-click on the same control, or a right-click on empty
  // space, closes the editor without applying.  A different control cancels
  // the current entry and opens the new one.
  if (editing_) {
    if (!w || sameEditTarget(*w)) {
      closeEdit();
      return true;
    }
    closeEdit();
  }
  if (!w) return false;
  if (w->kind == Kind::Rename) {
    editKind_ = 0;
    editIndex_ = w->index;
    editKey_ = nameKey(w->index);
    editText_ = shared.names[editKey_];
    editing_ = true;
    return true;
  }
  if (w->kind == Kind::Knob) {
    // Typed entry starts empty so the whole value can be replaced.
    editKind_ = 1;
    editParam_ = static_cast<int>(w->param);
    editText_.clear();
    editing_ = true;
    return true;
  }
  if (w->kind == Kind::Remote || w->kind == Kind::RemoteFader) {
    editKind_ = 2;
    editIndex_ = w->index;
    editPlus_ = w->plus;
    editText_.clear();
    editing_ = true;
    return true;
  }
  return false;
}

void Panel::textKey(Shared& shared, PanelState& state, int code, unsigned ch) {
  (void)state;
  if (!editing_) return;
  if (code == kTextEnter) {
    if (editKind_ == 0) {
      if (editKey_ >= 0 && editKey_ < Shared::kNameSlots) {
        std::snprintf(shared.names[editKey_], Shared::kNameBytes, "%s",
                      editText_.c_str());
      }
    } else if (editKind_ == 1) {
      const double v = parseLocalValue(static_cast<uint32_t>(editParam_),
                                       editText_.c_str());
      if (v >= 0.0) shared.set(static_cast<uint32_t>(editParam_), clamp01(v));
    } else if (editKind_ == 2) {
      const double v = parseRemoteValue(editPlus_, editText_.c_str());
      if (v >= 0.0) hub_.write(editIndex_, editPlus_, clamp01(v));
    } else if (editKind_ == 3) {
      const int port = std::atoi(editText_.c_str());
      if (port >= 1024 && port <= 65535 && state.oscConfigure) {
        if (editPortKind_ == 0) {
          state.oscConfigure(port, editRecv_);
          state.oscSendPort = port;
        } else {
          state.oscConfigure(editSend_, port);
          state.oscRecvPort = port;
        }
      }
    }
    editing_ = false;
    editText_.clear();
    editKey_ = -1;
  } else if (code == kTextTab && editKind_ == 0) {
    // Commit this name and open the next strip's field.
    if (editKey_ >= 0 && editKey_ < Shared::kNameSlots) {
      std::snprintf(shared.names[editKey_], Shared::kNameBytes, "%s",
                    editText_.c_str());
    }
    int next = -1;
    bool seen = false;
    for (int i = 0; i < hub_.size() && next < 0; ++i) {
      if (bus_ != 0 && static_cast<int>(hub_.bus(i)) != bus_) continue;
      if (seen) {
        next = i;
        break;
      }
      if (i == editIndex_) seen = true;
    }
    if (next >= 0) {
      editIndex_ = next;
      editKey_ = nameKey(next);
      editText_ = shared.names[editKey_];
    } else {
      editing_ = false;
      editText_.clear();
      editKey_ = -1;
      editIndex_ = -1;
    }
  } else if (code == kTextEscape) {
    editing_ = false;
    editText_.clear();
    editKey_ = -1;
    editIndex_ = -1;
    editPortKind_ = -1;
  } else if (code == kTextBackspace) {
    if (!editText_.empty()) editText_.pop_back();
  } else if (ch >= 32 && ch < 127 && editText_.size() < 8) {
    if (editKind_ == 3 && (ch < '0' || ch > '9')) return;
    editText_.push_back(static_cast<char>(ch));
  }
}

void Panel::knob(cairo_t* cr, const Widget& w, double value,
                 const char* readout, int palette) const {
  const KnobPalette pal = paletteFor(palette);
  const double cx = w.x;
  const double cy = w.y;
  const double r = w.r;

  setRgb(cr, kLegendDim, 0.55);
  cairo_set_line_width(cr, 1.0);
  for (int i = 0; i <= 10; ++i) {
    const double a = knobAngle(i / 10.0);
    cairo_move_to(cr, cx + std::cos(a) * r * 1.10,
                  cy + std::sin(a) * r * 1.10);
    cairo_line_to(cr, cx + std::cos(a) * r * 1.19,
                  cy + std::sin(a) * r * 1.19);
    cairo_stroke(cr);
  }

  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.18);
  cairo_arc(cr, cx + 0.5, cy + 1.5, r * 1.03, 0, 2 * kPi);
  cairo_fill(cr);

  cairo_pattern_t* body = cairo_pattern_create_linear(0, cy - r, 0, cy + r);
  const Rgb top = mix({0.10, 0.12, 0.14}, {1, 1, 1}, 0.16);
  const Rgb bot = mix({0.10, 0.12, 0.14}, {0, 0, 0}, 0.30);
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
  cairo_pattern_add_color_stop_rgb(cap, 0.75, pal.cap.r, pal.cap.g, pal.cap.b);
  cairo_pattern_add_color_stop_rgb(cap, 1.0, pal.edge.r, pal.edge.g,
                                   pal.edge.b);
  cairo_arc(cr, cx, cy, r * 0.82, 0, 2 * kPi);
  cairo_set_source(cr, cap);
  cairo_fill(cr);
  cairo_pattern_destroy(cap);

  const double a = knobAngle(clamp01(value));
  cairo_set_line_width(cr, 2.0);
  setRgb(cr, pal.indicator);
  cairo_move_to(cr, cx + std::cos(a) * r * 0.26,
                cy + std::sin(a) * r * 0.26);
  cairo_line_to(cr, cx + std::cos(a) * r * 0.78,
                cy + std::sin(a) * r * 0.78);
  cairo_stroke(cr);

  if (readout && readout[0]) {
    double fs = 8.5;
    const std::string ro =
        fitLabel(cr, readout, std::max(34.0, r * 3.2), &fs);
    text(cr, ro.c_str(), cx, cy - r - 7.0, fs, 1, kLegend.r, kLegend.g,
         kLegend.b);
  }
  {
    double fs = 9.0;
    const std::string lab =
        fitLabel(cr, w.label ? w.label : "", std::max(34.0, r * 3.2), &fs);
    text(cr, lab.c_str(), cx, cy + r + 13.0, fs, 1, kLegend.r, kLegend.g,
         kLegend.b);
  }
}

void Panel::fader(cairo_t* cr, const Widget& w, double value) const {
  const double h = w.h;
  const double top = w.y;
  const double cx = w.x;
  roundRect(cr, cx - 7, top, 14, h, 5);
  setRgb(cr, {0.06, 0.07, 0.08});
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.07);
  roundRect(cr, cx - 6.5, top + 0.5, 13, h - 1, 5);
  cairo_stroke(cr);

  // Scale ticks.
  static const struct {
    double v;
    const char* label;
  } kTicks[] = {{1.0, "+12"}, {0.75, "0"},   {0.5, "-12"},
                {0.25, "-24"}, {0.0, "OFF"}};
  for (const auto& t : kTicks) {
    const double y = top + (1.0 - t.v) * (h - 4.0) + 2.0;
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.12);
    cairo_move_to(cr, cx - 9, y);
    cairo_line_to(cr, cx - 15, y);
    cairo_stroke(cr);
    cairo_move_to(cr, cx + 9, y);
    cairo_line_to(cr, cx + 15, y);
    cairo_stroke(cr);
  }

  const double capY = top + (1.0 - clamp01(value)) * (h - 20.0);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, capY, 0, capY + 20);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.46, 0.48, 0.51);
  cairo_pattern_add_color_stop_rgb(pat, 0.5, 0.30, 0.32, 0.35);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.18, 0.19, 0.21);
  roundRect(cr, cx - 26, capY, 52, 20, 4);
  cairo_set_source(cr, pat);
  cairo_fill(cr);
  cairo_pattern_destroy(pat);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.35);
  cairo_set_line_width(cr, 1.0);
  cairo_move_to(cr, cx - 22, capY + 10);
  cairo_line_to(cr, cx + 22, capY + 10);
  cairo_stroke(cr);

  char buf[24];
  text(cr, faderText(buf, sizeof(buf), value), cx, top - 8, 9.0, 1,
       kLegend.r, kLegend.g, kLegend.b);
  text(cr, w.label, cx, top + h + 14, 9.0, 1, kLegend.r, kLegend.g,
       kLegend.b);
}

void Panel::pill(cairo_t* cr, const Widget& w, const char* label,
                 bool on) const {
  roundRect(cr, w.x, w.y, w.w, w.h, 5);
  setRgb(cr, on ? kAccent : kBtnOff);
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.35);
  roundRect(cr, w.x + 0.5, w.y + 0.5, w.w - 1.0, w.h - 1.0, 5);
  cairo_stroke(cr);
  const Rgb tc = on ? Rgb{1, 1, 1} : kBtnText;
  double fs = 8.5;
  const std::string shown = fitLabel(cr, label ? label : "", w.w - 8.0, &fs);
  text(cr, shown.c_str(), w.x + w.w * 0.5, w.y + w.h * 0.5 + 3.5, fs, 1,
       tc.r, tc.g, tc.b);
}

void Panel::meter(cairo_t* cr, double x, double y, double w, double h,
                  float dbL, float dbR) const {
  roundRect(cr, x, y, w, h, 3);
  setRgb(cr, {0.06, 0.07, 0.08});
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.06);
  roundRect(cr, x + 0.5, y + 0.5, w - 1, h - 1, 3);
  cairo_stroke(cr);
  auto bar = [&](double bx, float db) {
    const double t = clamp01((db + 54.0) / 60.0);
    const double bh = (h - 4.0) * t;
    const double by = y + h - 2.0 - bh;
    const Rgb c = t > 0.9 ? Rgb{0.86, 0.28, 0.20}
                          : (t > 0.74 ? Rgb{0.88, 0.72, 0.26}
                                      : Rgb{0.42, 0.78, 0.46});
    setRgb(cr, c);
    cairo_rectangle(cr, bx, by, 3.5, bh);
    cairo_fill(cr);
  };
  bar(x + 4.0, dbL);
  bar(x + 9.0, dbR);
}

void Panel::grMeter(cairo_t* cr, double x, double y, double w, double h,
                    float grDb, bool vertical) const {
  roundRect(cr, x, y, w, h, 3);
  setRgb(cr, {0.06, 0.07, 0.08});
  cairo_fill(cr);
  const double t = clamp01(grDb / 24.0);
  setRgb(cr, {0.95, 0.55, 0.20});
  if (vertical) {
    // Reduction hangs from the top, like a console GR ladder.
    cairo_rectangle(cr, x + 2.0, y + 2.0, w - 4.0, (h - 4.0) * t);
  } else {
    cairo_rectangle(cr, x + 2.0, y + 2.0, (w - 4.0) * t, h - 4.0);
  }
  cairo_fill(cr);
}

void Panel::draw(cairo_t* cr, const Shared& shared, const PanelState& state) {
  layout(shared, state);
  cairo_set_source_rgb(cr, 0.045, 0.050, 0.060);
  cairo_paint(cr);

  cairo_rectangle(cr, 0, 0, kPanelWidth, kHeaderH);
  setRgb(cr, kHeaderBg);
  cairo_fill(cr);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
  cairo_set_line_width(cr, 1.0);
  cairo_move_to(cr, 0, 0.5);
  cairo_line_to(cr, kPanelWidth, 0.5);
  cairo_stroke(cr);
  text(cr, "SUITE CONTROL", 24, 40, 22.0, 0, kLegend.r, kLegend.g, kLegend.b);

  cairo_pattern_t* face = cairo_pattern_create_linear(0, kPlateY, 0,
                                                      kPlateY + kPlateH);
  cairo_pattern_add_color_stop_rgb(face, 0.0, kBodyTop.r, kBodyTop.g,
                                   kBodyTop.b);
  cairo_pattern_add_color_stop_rgb(face, 1.0, kBodyBottom.r, kBodyBottom.g,
                                   kBodyBottom.b);
  roundRect(cr, 8, kPlateY, kPanelWidth - 16, kPlateH, 6);
  cairo_set_source(cr, face);
  cairo_fill(cr);
  cairo_pattern_destroy(face);
  setRgb(cr, {1, 1, 1}, 0.12);
  cairo_set_line_width(cr, 1.0);
  roundRect(cr, 8.5, kPlateY + 0.5, kPanelWidth - 17, kPlateH - 1, 6);
  cairo_stroke(cr);
  for (double sx : {24.0, kPanelWidth - 24.0}) {
    for (double sy : {kPlateY + 16.0, kPlateY + kPlateH - 16.0}) {
      cairo_arc(cr, sx, sy, 4.0, 0, 2 * kPi);
      setRgb(cr, kScrew, 0.9);
      cairo_fill(cr);
    }
  }

  if (page_ == 0) {
    drawBusPage(cr, shared, state);
  } else {
    drawDetailPage(cr, shared, state);
  }

  if (editing_ && editKind_ != 0) {
    const double w = 220.0, h = 30.0;
    const double x = (kPanelWidth - w) * 0.5;
    const double y = kPlateY + 10.0;
    roundRect(cr, x, y, w, h, 4);
    setRgb(cr, {0.06, 0.07, 0.08});
    cairo_fill(cr);
    setRgb(cr, kAccent, 0.9);
    cairo_set_line_width(cr, 1.0);
    roundRect(cr, x + 0.5, y + 0.5, w - 1, h - 1, 4);
    cairo_stroke(cr);
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%s_", editText_.c_str());
    text(cr, buf, x + 12, y + 20, 12, 0, kLegend.r, kLegend.g, kLegend.b);
    text(cr, "ENTER", x + w - 12, y + 20, 8, 2, kLegendDim.r, kLegendDim.g,
         kLegendDim.b);
  }
}

void Panel::drawBusPage(cairo_t* cr, const Shared& shared,
                        const PanelState& state) {
  const int total = visibleCount();
  const double nowMs = std::chrono::duration<double, std::milli>(
                           std::chrono::steady_clock::now().time_since_epoch())
                           .count();
  char status[128];
  if (view_ == 5) {
    std::snprintf(status, sizeof(status), "BANK %d  \xc2\xb7  OSC %s",
                  state.hostBank + 1, state.osc ? "ONLINE" : "OFFLINE");
    if (state.osc) {
      text(cr, status, kPanelWidth - 24, 40, 8.5, 2, kAccent.r, kAccent.g,
           kAccent.b);
    } else {
      text(cr, status, kPanelWidth - 24, 40, 8.5, 2, 0.80, 0.45, 0.35);
    }
  } else if (captureCount_ >= 0 && nowMs < captureNoticeUntil_) {
    std::snprintf(status, sizeof(status), "CAPTURED %d CHANNEL%s TO BUS %s",
                  captureCount_, captureCount_ == 1 ? "" : "S",
                  kBusLabels[std::clamp(bus_, 0, 8)]);
    text(cr, status, kPanelWidth - 24, 40, 9.0, 2, kAccent.r * 0.7 + 0.2,
         kAccent.g, kAccent.b);
  } else if (total == 0) {
    std::snprintf(status, sizeof(status), "NO CHANNELS ON BUS %s",
                  kBusLabels[std::clamp(bus_, 0, 8)]);
    text(cr, status, kPanelWidth - 24, 40, 8.5, 2, 0.80, 0.45, 0.35);
  } else {
    const int first = std::min(scroll_ + 1, total);
    const int last = std::min(scroll_ + kVisible, total);
    std::snprintf(status, sizeof(status), "SHOWING %d-%d OF %d", first, last,
                  total);
    text(cr, status, kPanelWidth - 24, 40, 8.5, 2, kLegendDim.r, kLegendDim.g,
         kLegendDim.b);
  }

  if (view_ != 5 && total == 0) {
    const bool anyChannels = hub_.size() > 0;
    char line1[128];
    if (anyChannels) {
      std::snprintf(line1, sizeof(line1), "NO CHANNELS ON BUS %s",
                    kBusLabels[std::clamp(bus_, 0, 8)]);
    } else if (hub_.segments() == 0) {
      std::snprintf(line1, sizeof(line1), "NO PEER SEGMENTS");
    } else {
      std::snprintf(line1, sizeof(line1), "PEER SEGMENTS FOUND, NO CHANNELS");
    }
    text(cr, line1, 500, 350, 14, 1, kLegend.r, kLegend.g, kLegend.b);
    if (anyChannels) {
      text(cr, "Set the BUS knob to this bus, or press CAPTURE to assign every",
           500, 378, 9, 1, kLegendDim.r, kLegendDim.g, kLegendDim.b);
      text(cr, "Suite Channel Plus instance to it.", 500, 394, 9, 1,
           kLegendDim.r, kLegendDim.g, kLegendDim.b);
    } else if (hub_.segments() == 0) {
      text(cr, "Suite Channel Plus has not registered in this session.", 500,
           378, 9, 1, kLegendDim.r, kLegendDim.g, kLegendDim.b);
      text(cr, "Fully restart the host after installing and check that", 500,
           394, 9, 1, kLegendDim.r, kLegendDim.g, kLegendDim.b);
      text(cr, "Suite Channel Plus is loaded on at least one track.", 500, 410,
           9, 1, kLegendDim.r, kLegendDim.g, kLegendDim.b);
    } else {
      text(cr, "Suite Channel Plus is loaded but has not registered a slot.",
           500, 378, 9, 1, kLegendDim.r, kLegendDim.g, kLegendDim.b);
      text(cr, "Reinstall Suite Channel Plus and restart the host.", 500, 394,
           9, 1, kLegendDim.r, kLegendDim.g, kLegendDim.b);
    }
  }

  if (view_ == 5) drawHostStrips(cr, state);

  // Strip plates.
  int shown = 0;
  int idx = 0;
  for (int i = 0; view_ != 5 && i < hub_.size() && shown < kVisible; ++i) {
    if (bus_ != 0 && static_cast<int>(hub_.bus(i)) != bus_) continue;
    if (idx++ < scroll_) continue;
    const double x = kStripX0 + shown * (kStripW + kStripGap);
    roundRect(cr, x, kStripTop, kStripW, kStripH, 6);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.14);
    cairo_fill(cr);
    setRgb(cr, {1, 1, 1}, 0.06);
    cairo_set_line_width(cr, 1.0);
    roundRect(cr, x + 0.5, kStripTop + 0.5, kStripW - 1, kStripH - 1, 6);
    cairo_stroke(cr);
    ++shown;
  }

  plate(cr, kBusX, kPlateY + 8, kBusW, kPlateH - 16, nullptr);
  text(cr, "MIX BUS", kBusX + kBusW * 0.5, kPlateY + 34, 12, 1, kLegend.r,
       kLegend.g, kLegend.b);
  text(cr, "COMPRESSOR", kBusX + 18, kPlateY + 58, 8.5, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);
  text(cr, "EQUALISER", kBusX + 18, kPlateY + 304, 8.5, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);
  text(cr, "SUMMING", kBusX + 18, kPlateY + 474, 8.5, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);
  text(cr, "OUTPUT", kBusX + 18, kPlateY + 594, 8.5, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);

  for (const Widget& w : widgets_) {
    switch (w.kind) {
      case Kind::View: {
        const bool on = view_ == static_cast<int>(w.value);
        pill(cr, w, w.label, on);
        break;
      }
      case Kind::Scroll:
        pill(cr, w, w.label, false);
        break;
      case Kind::Tab: {
        const bool on = std::fabs(shared.get(P_BUS) - w.value) < 0.5;
        pill(cr, w, w.label, on);
        break;
      }
      case Kind::Capture:
        pill(cr, w, "CAPTURE", false);
        break;
      case Kind::Rename:
        pill(cr, w, "REN", false);
        break;
      case Kind::Mute: {
        const int key = nameKey(w.index);
        pill(cr, w, "MUTE", shared.muted[key]);
        break;
      }
      case Kind::Solo: {
        const int key = nameKey(w.index);
        pill(cr, w, "SOLO", shared.soloed[key]);
        break;
      }
      case Kind::Strip: {
        const bool sel = state.selectedStrip == static_cast<int>(w.value);
        roundRect(cr, w.x, w.y, w.w, w.h, 4);
        setRgb(cr, sel ? Rgb{0.24, 0.21, 0.16} : Rgb{0.13, 0.15, 0.18});
        cairo_fill(cr);
        char buf[40];
        if (editing_ && editKey_ == nameKey(w.index)) {
          std::snprintf(buf, sizeof(buf), "%s_", editText_.c_str());
        } else {
          stripLabel(w.index, shared, buf, sizeof(buf));
        }
        text(cr, buf, w.x + w.w * 0.5, w.y + 17, 8.0, 1,
             sel ? 0.96 : kLegend.r, sel ? 0.86 : kLegend.g,
             sel ? 0.62 : kLegend.b);
        break;
      }
      case Kind::Knob: {
        char buf[40];
        const char* ro = busKnobText(w.param, shared.get(w.param), buf,
                                     sizeof(buf));
        knob(cr, w, shared.get(w.param), ro, w.palette);
        break;
      }
      case Kind::Remote: {
        const bool live = dragging_ && dragKind_ == 1 &&
                          w.index == dragIndex_ && w.plus == dragPlus_;
        const double v = live ? dragValue_ : hub_.value(w.index, w.plus);
        char buf[40];
        const char* ro = remoteText(w.plus, v, buf, sizeof(buf));
        knob(cr, w, v, ro, w.palette);
        break;
      }
      case Kind::RemotePill: {
        const double v = hub_.value(w.index, w.plus);
        const int count = enumCount(w.plus);
        if (count > 0) {
          pill(cr, w, enumName(w.plus, static_cast<int>(v + 0.5)), true);
        } else {
          pill(cr, w, w.label, v > 0.5);
        }
        break;
      }
      case Kind::RemoteButton: {
        const bool on = std::fabs(hub_.value(w.index, w.plus) - w.value) < 0.5;
        pill(cr, w, w.label, on);
        break;
      }
      case Kind::RemoteFader: {
        const bool live = dragging_ && dragKind_ == 2 &&
                          w.index == dragIndex_ && w.plus == dragPlus_;
        fader(cr, w, live ? dragValue_ : hub_.value(w.index, w.plus));
        break;
      }
      case Kind::InsertKnob:
      case Kind::InsertPill:
        drawMetaWidget(cr, w);
        break;
      case Kind::Pill: {
        bool on = shared.get(w.param) > 0.5;
        const char* label = w.label;
        if (w.param == P_EQ_TYPE) {
          label = on ? "BLACK" : "BROWN";
          on = true;
        }
        pill(cr, w, label, on);
        break;
      }
      case Kind::InsertCell: {
        const int entry = linkedInsert(w.index, static_cast<int>(w.value));
        roundRect(cr, w.x, w.y, w.w, w.h, 3);
        if (entry >= 0) {
          const int bypass = hub_.bypassParam(entry);
          const bool on = bypass < 0 || hub_.value(entry, bypass) > 0.5;
          setRgb(cr, on ? Rgb{0.14, 0.23, 0.21} : Rgb{0.14, 0.15, 0.17});
          cairo_fill(cr);
          cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
          roundRect(cr, w.x + 0.5, w.y + 0.5, w.w - 1, w.h - 1, 3);
          cairo_stroke(cr);
          cairo_arc(cr, w.x + 7.0, w.y + w.h * 0.5, 2.6, 0.0, 6.2831853);
          setRgb(cr, on ? kAccent : kLegendDim);
          cairo_fill(cr);
          char shortName[8] = {};
          const char* custom = hub_.shortName(entry);
          if (custom[0]) {
            std::snprintf(shortName, sizeof(shortName), "%s", custom);
          } else {
            const char* source = hub_.name(entry);
            int used = 0;
            for (int k = 0; source[k] && used < 4; ++k) {
              const unsigned char c = static_cast<unsigned char>(source[k]);
              if (c >= 'a' && c <= 'z') {
                shortName[used++] = static_cast<char>(c - 'a' + 'A');
              } else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
                shortName[used++] = static_cast<char>(c);
              }
            }
          }
          text(cr, shortName, w.x + 14.0, w.y + w.h * 0.5 + 2.5, 6.5, 0,
               on ? kLegend.r : kLegendDim.r, on ? kLegend.g : kLegendDim.g,
               on ? kLegend.b : kLegendDim.b);
        } else {
          setRgb(cr, Rgb{0.09, 0.10, 0.12});
          cairo_fill(cr);
          cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.07);
          roundRect(cr, w.x + 0.5, w.y + 0.5, w.w - 1, w.h - 1, 3);
          cairo_stroke(cr);
          text(cr, "+", w.x + w.w * 0.5, w.y + 13.0, 10.0, 1, kLegendDim.r,
               kLegendDim.g, kLegendDim.b);
        }
        break;
      }
      case Kind::Transport: {
        const int action = static_cast<int>(w.value);
        const bool flash = action == flashAction_ && steadyMs() < flashUntil_;
        const bool on = flash ||
            (action == kTransportPlay && state.playing) ||
            (action == kTransportRecord && state.recording) ||
            (action == kTransportLoop && state.loop);
        roundRect(cr, w.x, w.y, w.w, w.h, 4);
        if (action == kTransportRecord && state.recording) {
          setRgb(cr, {0.60, 0.18, 0.18});
        } else if (on) {
          setRgb(cr, kAccent);
        } else {
          setRgb(cr, kBtnOff);
        }
        cairo_fill(cr);
        cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.35);
        cairo_set_line_width(cr, 1.0);
        roundRect(cr, w.x + 0.5, w.y + 0.5, w.w - 1, w.h - 1, 4);
        cairo_stroke(cr);
        const double cx = w.x + w.w * 0.5;
        const double cy = w.y + w.h * 0.5;
        setRgb(cr, on ? Rgb{1, 1, 1} : kBtnText);
        auto triangle = [&](double base, double dir) {
          cairo_move_to(cr, base, cy - 5.5);
          cairo_line_to(cr, base, cy + 5.5);
          cairo_line_to(cr, base + 7.0 * dir, cy);
          cairo_close_path(cr);
          cairo_fill(cr);
        };
        switch (action) {
          case kTransportLoop:
            text(cr, "LOOP", cx, cy + 3.0, 7.5, 1, on ? 1.0 : kBtnText.r,
                 on ? 1.0 : kBtnText.g, on ? 1.0 : kBtnText.b);
            break;
          case kTransportPlay:
            cairo_move_to(cr, cx - 3.5, cy - 6.0);
            cairo_line_to(cr, cx - 3.5, cy + 6.0);
            cairo_line_to(cr, cx + 6.5, cy);
            cairo_close_path(cr);
            cairo_fill(cr);
            break;
          case kTransportStop:
            cairo_rectangle(cr, cx - 5.0, cy - 5.0, 10.0, 10.0);
            cairo_fill(cr);
            break;
          case kTransportRecord:
            cairo_arc(cr, cx, cy, 5.5, 0.0, 6.2831853);
            cairo_fill(cr);
            break;
          case kTransportRewind:
            triangle(cx + 8.0, -1.0);
            triangle(cx + 1.0, -1.0);
            break;
          case kTransportForward:
            triangle(cx - 8.0, 1.0);
            triangle(cx - 1.0, 1.0);
            break;
          default:
            break;
        }
        break;
      }
      case Kind::OscStrip: {
        const HostTrack& h = state.host[static_cast<size_t>(w.index)];
        roundRect(cr, w.x, w.y, w.w, w.h, 4);
        setRgb(cr, h.valid ? Rgb{0.15, 0.18, 0.21} : Rgb{0.11, 0.12, 0.14});
        cairo_fill(cr);
        char name[40];
        if (h.name[0]) {
          std::snprintf(name, sizeof(name), "%s", h.name);
        } else {
          std::snprintf(name, sizeof(name), "TRACK %d",
                        state.hostBank * kHostTracks + w.index + 1);
        }
        text(cr, name, w.x + w.w * 0.5, w.y + 17, 8.0, 1,
             h.valid ? kLegend.r : kLegendDim.r,
             h.valid ? kLegend.g : kLegendDim.g,
             h.valid ? kLegend.b : kLegendDim.b);
        break;
      }
      case Kind::OscKnob: {
        const HostTrack& h = state.host[static_cast<size_t>(w.index)];
        const bool live = dragging_ && dragKind_ == 5 &&
                          w.index == dragIndex_;
        const double now = steadyMs();
        double v = live ? dragValue_ : h.pan;
        if (!live && oscHoldPanUntil_[w.index] > now &&
            std::fabs(h.pan - oscHoldPan_[w.index]) > 0.004) {
          v = oscHoldPan_[w.index];
        }
        char ro[16];
        if (std::fabs(v - 0.5) < 0.01) {
          std::snprintf(ro, sizeof(ro), "C");
        } else if (v < 0.5) {
          std::snprintf(ro, sizeof(ro), "L%d",
                        static_cast<int>((0.5 - v) * 200.0));
        } else {
          std::snprintf(ro, sizeof(ro), "R%d",
                        static_cast<int>((v - 0.5) * 200.0));
        }
        knob(cr, w, v, ro, 0);
        break;
      }
      case Kind::OscFader: {
        const HostTrack& h = state.host[static_cast<size_t>(w.index)];
        const bool live = dragging_ && dragKind_ == 4 &&
                          w.index == dragIndex_;
        double v;
        if (live) {
          v = dragValue_;
        } else {
          if (oscLocalBank_ != state.hostBank) {
            for (int i = 0; i < kHostTracks; ++i) oscLocalValid_[i] = false;
            oscLocalBank_ = state.hostBank;
          }
          if (steadyMs() < oscSyncUntil_ && h.valid) {
            oscLocalVolume_[w.index] = h.volume;
            oscLocalValid_[w.index] = true;
          } else if (!oscLocalValid_[w.index] && h.valid) {
            oscLocalVolume_[w.index] = h.volume;
            oscLocalValid_[w.index] = true;
          }
          v = oscLocalValid_[w.index] ? oscLocalVolume_[w.index] : h.volume;
        }
        const double cx = w.x;
        const double top = w.y;
        roundRect(cr, cx - 7, top, 14, w.h, 5);
        setRgb(cr, {0.06, 0.07, 0.08});
        cairo_fill(cr);
        cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.07);
        cairo_set_line_width(cr, 1.0);
        roundRect(cr, cx - 6.5, top + 0.5, 13, w.h - 1, 5);
        cairo_stroke(cr);
        const double capY = top + (1.0 - clamp01(v)) * (w.h - 20.0);
        cairo_pattern_t* pat =
            cairo_pattern_create_linear(0, capY, 0, capY + 20);
        cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.46, 0.48, 0.51);
        cairo_pattern_add_color_stop_rgb(pat, 0.5, 0.30, 0.32, 0.35);
        cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.18, 0.19, 0.21);
        roundRect(cr, cx - 26, capY, 52, 20, 4);
        cairo_set_source(cr, pat);
        cairo_fill(cr);
        cairo_pattern_destroy(pat);
        cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.35);
        cairo_set_line_width(cr, 1.0);
        roundRect(cr, cx - 25.5, capY + 0.5, 51, 19, 4);
        cairo_stroke(cr);
        cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.45);
        cairo_move_to(cr, cx - 22, capY + 10.0);
        cairo_line_to(cr, cx + 22, capY + 10.0);
        cairo_stroke(cr);
        break;
      }
      case Kind::OscPill: {
        const int t = w.index;
        const int control = static_cast<int>(w.value);
        const HostTrack& h = state.host[static_cast<size_t>(t)];
        bool on = false;
        Rgb lit = kAccent;
        if (control == kHostMute) {
          on = h.mute;
          lit = {0.78, 0.60, 0.22};
        } else if (control == kHostSolo) {
          on = h.solo;
          lit = {0.30, 0.72, 0.52};
        } else if (control == kHostRec) {
          on = h.rec;
          lit = {0.66, 0.20, 0.20};
        } else if (control == kHostSelect) {
          lit = {0.32, 0.46, 0.66};
        }
        roundRect(cr, w.x, w.y, w.w, w.h, 3);
        setRgb(cr, on ? lit : kBtnOff);
        cairo_fill(cr);
        cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.30);
        cairo_set_line_width(cr, 1.0);
        roundRect(cr, w.x + 0.5, w.y + 0.5, w.w - 1, w.h - 1, 3);
        cairo_stroke(cr);
        text(cr, w.label, w.x + w.w * 0.5, w.y + 15.0, 7.0, 1,
             on ? 1.0 : kBtnText.r, on ? 1.0 : kBtnText.g,
             on ? 1.0 : kBtnText.b);
        break;
      }
      case Kind::OscSetup: {
        roundRect(cr, w.x, w.y, w.w, w.h, 3);
        setRgb(cr, Rgb{0.10, 0.12, 0.14});
        cairo_fill(cr);
        cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
        cairo_set_line_width(cr, 1.0);
        roundRect(cr, w.x + 0.5, w.y + 0.5, w.w - 1, w.h - 1, 3);
        cairo_stroke(cr);
        const double cy = w.y + w.h * 0.5;
        cairo_arc(cr, w.x + 10.0, cy, 3.0, 0.0, 6.2831853);
        setRgb(cr, state.osc ? Rgb{0.24, 0.76, 0.50} : Rgb{0.30, 0.32, 0.35});
        cairo_fill(cr);
        text(cr, "OSC", w.x + 17.0, cy + 3.0, 7.0, 0, kLegend.r, kLegend.g,
             kLegend.b);
        break;
      }
      case Kind::OscHide: {
        roundRect(cr, w.x, w.y, w.w, w.h, 3);
        setRgb(cr, kBtnOff);
        cairo_fill(cr);
        cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.06);
        cairo_set_line_width(cr, 1.0);
        roundRect(cr, w.x + 0.5, w.y + 0.5, w.w - 1, w.h - 1, 3);
        cairo_stroke(cr);
        const double cx = w.x + w.w * 0.5;
        const double cy = w.y + w.h * 0.5;
        if (transportChip_) {
          cairo_arc(cr, w.x + 10.0, cy, 3.0, 0.0, 6.2831853);
          setRgb(cr, state.osc ? Rgb{0.24, 0.76, 0.50}
                               : Rgb{0.30, 0.32, 0.35});
          cairo_fill(cr);
          text(cr, "OSC", w.x + 18.0, cy + 3.0, 7.0, 0, kLegendDim.r,
               kLegendDim.g, kLegendDim.b);
        } else {
          setRgb(cr, kBtnText);
          cairo_set_line_width(cr, 1.2);
          cairo_move_to(cr, cx - 3.5, cy - 1.5);
          cairo_line_to(cr, cx, cy + 2.0);
          cairo_line_to(cr, cx + 3.5, cy - 1.5);
          cairo_stroke(cr);
        }
        break;
      }
      case Kind::InsertTab:
      case Kind::PickerItem:
      case Kind::PickerAll:
      case Kind::PickerCancel:
        break;  // drawn by their own pass
      case Kind::Page:
        break;
    }
  }

  if (pickerOpen_) drawPicker(cr);

  // Time display and OSC indicator (the collapsed chip draws its own).
  if (!transportChip_) {
    roundRect(cr, timeX_, 724.0, timeW_, 22.0, 3);
    setRgb(cr, {0.055, 0.062, 0.072});
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.06);
    cairo_set_line_width(cr, 1.0);
    roundRect(cr, timeX_ + 0.5, 724.5, timeW_ - 1, 21, 3);
    cairo_stroke(cr);
    text(cr, state.time[0] ? state.time : "--:--.-",
         timeX_ + timeW_ * 0.5, 739.0, 9.5, 1, kLegend.r, kLegend.g,
         kLegend.b);
  }

  // Meters under the strip controls.
  shown = 0;
  idx = 0;
  for (int i = 0; view_ != 5 && i < hub_.size() && shown < kVisible; ++i) {
    if (bus_ != 0 && static_cast<int>(hub_.bus(i)) != bus_) continue;
    if (idx++ < scroll_) continue;
    const double x = kStripX0 + shown * (kStripW + kStripGap);
    float inL = 0, inR = 0, outL = 0, outR = 0, gr = 0;
    hub_.meter(i, &inL, &inR, &outL, &outR, &gr);
    if (view_ == 4) {
      text(cr, "INSERTS", x + kStripW * 0.5, kStripTop + 37, 6.0, 1,
           kLegendDim.r, kLegendDim.g, kLegendDim.b);
      meter(cr, x + 96, kStripTop + 96, 16, 366, outL, outR);
      text(cr, "OUT", x + 104, kStripTop + 478, 7.0, 1, kLegendDim.r,
           kLegendDim.g, kLegendDim.b);
    } else if (view_ == 2 || view_ == 3) {
      // EQ and DYN pages use the space of the per-channel IN/OUT meters for
      // model controls; keep the gain-reduction meter and mute/solo visible.
      grMeter(cr, x + 8, kStripTop + 516, 104, 8, gr);
      text(cr, "GR", x + 8, kStripTop + 540, 7.0, 0, kLegendDim.r,
           kLegendDim.g, kLegendDim.b);
    } else {
      meter(cr, x + 8, kStripTop + 336, 44, 160, inL, inR);
      meter(cr, x + 68, kStripTop + 336, 44, 160, outL, outR);
      text(cr, "IN", x + 30, kStripTop + 508, 7.5, 1, kLegendDim.r,
           kLegendDim.g, kLegendDim.b);
      text(cr, "OUT", x + 90, kStripTop + 508, 7.5, 1, kLegendDim.r,
           kLegendDim.g, kLegendDim.b);
      grMeter(cr, x + 8, kStripTop + 516, 104, 8, gr);
      text(cr, "GR", x + 8, kStripTop + 540, 7.0, 0, kLegendDim.r,
           kLegendDim.g, kLegendDim.b);
    }
    ++shown;
  }

  if (oscSettings_) drawOscSettings(cr, state);

  grMeter(cr, kBusX + 198, kPlateY + 60, 9, 168,
          shared.grDb.load(std::memory_order_relaxed), true);
  meter(cr, kBusX + 212, kPlateY + 60, 22, 168,
        shared.inPeakLDb.load(std::memory_order_relaxed),
        shared.outPeakLDb.load(std::memory_order_relaxed));
  text(cr, "GR", kBusX + 202, kPlateY + 240, 7, 1, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);
  text(cr, "OUT", kBusX + 223, kPlateY + 240, 7, 1, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);
}

void Panel::drawPicker(cairo_t* cr) {
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.55);
  cairo_paint(cr);
  plate(cr, pickerX_, pickerY_, pickerW_, pickerH_, nullptr);
  text(cr, "ADD INSERT", pickerX_ + 20, pickerY_ + 30, 14, 0, kLegend.r,
       kLegend.g, kLegend.b);
  char sub[192];
  if (pickerTrackKey_ == 0) {
    std::snprintf(sub, sizeof(sub), "BUS %s  CH %d  SLOT %d   TRACK UNKNOWN",
                  kBusLabels[std::clamp(pickerBus_, 0, 8)], pickerChannel_,
                  pickerSlot_);
  } else if (pickerShowAll_) {
    std::snprintf(sub, sizeof(sub), "BUS %s  CH %d  SLOT %d   ALL TRACKS",
                  kBusLabels[std::clamp(pickerBus_, 0, 8)], pickerChannel_,
                  pickerSlot_);
  } else {
    std::snprintf(sub, sizeof(sub), "BUS %s  CH %d  SLOT %d   TRACK: %s",
                  kBusLabels[std::clamp(pickerBus_, 0, 8)], pickerChannel_,
                  pickerSlot_, pickerTrackName_.c_str());
  }
  text(cr, sub, pickerX_ + 20, pickerY_ + 54, 9, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);

  if (pickerEntries_.empty()) {
    if (pickerTrackKey_ != 0 && !pickerShowAll_) {
      text(cr, "No unassigned Suite inserts are running on this track.",
           pickerX_ + 20, pickerY_ + 94, 10, 0, kLegendDim.r, kLegendDim.g,
           kLegendDim.b);
      text(cr, "Use SHOW ALL TRACKS to assign an insert from another track.",
           pickerX_ + 20, pickerY_ + 112, 9, 0, kLegendDim.r, kLegendDim.g,
           kLegendDim.b);
    } else {
      text(cr, "No unassigned Suite inserts are running in this process.",
           pickerX_ + 20, pickerY_ + 94, 10, 0, kLegendDim.r, kLegendDim.g,
           kLegendDim.b);
      text(cr,
           "Insert Comp Suite, Space Suite, Common Sense EQ or EQ Suite on a track.",
           pickerX_ + 20, pickerY_ + 112, 9, 0, kLegendDim.r, kLegendDim.g,
           kLegendDim.b);
    }
  }
  for (const Widget& w : widgets_) {
    if (w.kind == Kind::PickerAll) {
      pill(cr, w, w.label, pickerShowAll_);
    }
  }
  for (const Widget& w : widgets_) {
    if (w.kind != Kind::PickerItem) continue;
    roundRect(cr, w.x, w.y, w.w, w.h, 4);
    setRgb(cr, Rgb{0.13, 0.15, 0.18});
    cairo_fill(cr);
    text(cr, w.label, w.x + 12, w.y + 16, 10, 0, kLegend.r, kLegend.g,
         kLegend.b);
    if (pickerTrackKey_ != 0 && pickerShowAll_ &&
        w.index >= 0 && w.index < static_cast<int>(pickerEntries_.size())) {
      const int entry = pickerEntries_[static_cast<size_t>(w.index)];
      char tn[suite::peer::kTrackBytes] = {};
      hub_.trackName(entry, tn, sizeof(tn));
      std::string shown = tn[0] ? tn : "unknown track";
      if (shown.size() > 22) shown = shown.substr(0, 21) + "...";
      const bool same = hub_.trackKey(entry) == pickerTrackKey_;
      if (same) {
        text(cr, shown.c_str(), w.x + w.w - 30, w.y + 16, 8, 2,
             kLegendDim.r, kLegendDim.g, kLegendDim.b);
      } else {
        text(cr, shown.c_str(), w.x + w.w - 30, w.y + 16, 8, 2, 0.94, 0.70,
             0.34);
      }
    }
    text(cr, "+", w.x + w.w - 18, w.y + 17, 12, 1, kAccent.r, kAccent.g,
         kAccent.b);
  }
  for (const Widget& w : widgets_) {
    if (w.kind != Kind::PickerCancel) continue;
    pill(cr, w, "CANCEL", false);
  }
}

void Panel::drawInsertCurve(cairo_t* cr, int entry) {
  float db[suite::peer::kMaxCurve] = {};
  const uint32_t count = hub_.curve(entry, db, suite::peer::kMaxCurve);
  if (count < 2) return;
  const double left = 56.0, right = 1224.0;
  const double top = 130.0, bottom = 276.0;
  const double centre = (top + bottom) * 0.5;
  const double half = (bottom - top) * 0.5 - 8.0;
  auto yFor = [&](double value) {
    return centre - std::clamp(value, -18.0, 18.0) / 18.0 * half;
  };
  auto xFor = [&](double freq) {
    return left + std::log10(freq / 20.0) / std::log10(1000.0) *
                      (right - left);
  };
  plate(cr, left, top, right - left, bottom - top, nullptr);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.06);
  cairo_set_line_width(cr, 1.0);
  for (double f : {100.0, 1000.0, 10000.0}) {
    cairo_move_to(cr, xFor(f), top + 6);
    cairo_line_to(cr, xFor(f), bottom - 6);
    cairo_stroke(cr);
  }
  for (double d : {-12.0, 0.0, 12.0}) {
    cairo_move_to(cr, left + 6, yFor(d));
    cairo_line_to(cr, right - 6, yFor(d));
    cairo_stroke(cr);
  }
  char label[16];
  std::snprintf(label, sizeof(label), "100");
  text(cr, label, xFor(100.0) + 4, bottom - 8, 7.0, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);
  std::snprintf(label, sizeof(label), "1k");
  text(cr, label, xFor(1000.0) + 4, bottom - 8, 7.0, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);
  std::snprintf(label, sizeof(label), "10k");
  text(cr, label, xFor(10000.0) + 4, bottom - 8, 7.0, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);
  std::snprintf(label, sizeof(label), "+12");
  text(cr, label, left + 8, yFor(12.0) - 3, 7.0, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);
  std::snprintf(label, sizeof(label), "-12");
  text(cr, label, left + 8, yFor(-12.0) + 8, 7.0, 0, kLegendDim.r,
       kLegendDim.g, kLegendDim.b);

  cairo_new_path(cr);
  for (uint32_t i = 0; i < count; ++i) {
    const double f = 20.0 * std::pow(1000.0, i / (count - 1.0));
    const double x = xFor(f);
    const double y = yFor(db[i]);
    if (i == 0) {
      cairo_move_to(cr, x, y);
    } else {
      cairo_line_to(cr, x, y);
    }
  }
  cairo_set_source_rgba(cr, kAccent.r, kAccent.g, kAccent.b, 0.16);
  cairo_line_to(cr, right, centre);
  cairo_line_to(cr, left, centre);
  cairo_close_path(cr);
  cairo_fill(cr);

  cairo_new_path(cr);
  for (uint32_t i = 0; i < count; ++i) {
    const double f = 20.0 * std::pow(1000.0, i / (count - 1.0));
    const double x = xFor(f);
    const double y = yFor(db[i]);
    if (i == 0) {
      cairo_move_to(cr, x, y);
    } else {
      cairo_line_to(cr, x, y);
    }
  }
  cairo_set_source_rgb(cr, kAccent.r, kAccent.g, kAccent.b);
  cairo_set_line_width(cr, 1.6);
  cairo_stroke(cr);

  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.14);
  cairo_set_line_width(cr, 1.0);
  cairo_move_to(cr, left + 6, yFor(0.0));
  cairo_line_to(cr, right - 6, yFor(0.0));
  cairo_stroke(cr);
}

void Panel::drawMetaWidget(cairo_t* cr, const Widget& w) {
  if (w.kind == Kind::InsertKnob) {
    const peer::ParamMeta& m = hub_.meta(w.index, w.plus);
    const bool live = dragging_ && dragKind_ == 3 &&
                      w.index == dragIndex_ && w.plus == dragParam_;
    const double normalised =
        live ? dragValue_
             : insertNormalised(w.index, static_cast<uint32_t>(w.plus));
    char readout[32] = {};
    hub_.text(w.index, w.plus, readout, sizeof(readout));
    if (!readout[0]) {
      const double natural = m.min + normalised * (m.max - m.min);
      insertValueText(m, natural, readout, sizeof(readout));
    }
    knob(cr, w, normalised, readout, w.palette);
  } else if (w.kind == Kind::InsertPill) {
    const peer::ParamMeta& m = hub_.meta(w.index, w.plus);
    char readout[32] = {};
    hub_.text(w.index, w.plus, readout, sizeof(readout));
    if (!readout[0]) {
      insertValueText(m, hub_.value(w.index, w.plus), readout,
                      sizeof(readout));
    }
    const char* label = w.label && w.label[0] ? w.label : m.name;
    double lfs = 8.0;
    const std::string ltxt = fitLabel(cr, label, w.w + 8.0, &lfs);
    text(cr, ltxt.c_str(), w.x + w.w * 0.5, w.y - 6.0, lfs, 1, kLegend.r,
         kLegend.g, kLegend.b);
    pill(cr, w, readout, true);
  }
}

void Panel::drawInsertPage(cairo_t* cr, const Shared&) {
  const int entry = linkedInsert(detail_, insertSlot_);
  if (insertCurve_ && entry >= 0) drawInsertCurve(cr, entry);
  if (insertGr_ && entry >= 0) {
    float inL = 0, inR = 0, outL = 0, outR = 0, gr = 0;
    hub_.meter(entry, &inL, &inR, &outL, &outR, &gr);
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%.1f dB", -static_cast<double>(gr));
    text(cr, "GR", 800, 143, 8.0, 0, kLegendDim.r, kLegendDim.g, kLegendDim.b);
    text(cr, buf, 900, 143, 8.0, 2, kLegend.r, kLegend.g, kLegend.b);
    const double bx = 912, by = 134, bw = 312, bh = 10;
    roundRect(cr, bx, by, bw, bh, 4);
    setRgb(cr, {0.07, 0.08, 0.09});
    cairo_fill(cr);
    const double t = std::clamp(static_cast<double>(gr) / 24.0, 0.0, 1.0);
    if (t > 0.001) {
      roundRect(cr, bx, by, std::max(4.0, bw * t), bh, 4);
      setRgb(cr, {0.86, 0.48, 0.22});
      cairo_fill(cr);
    }
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
    cairo_set_line_width(cr, 1.0);
    roundRect(cr, bx + 0.5, by + 0.5, bw - 1, bh - 1, 4);
    cairo_stroke(cr);
  }
  for (const InsertHeader& header : insertHeaders_) {
    text(cr, header.text.c_str(), header.x, header.y, 9.0, 0, kLegendDim.r,
         kLegendDim.g, kLegendDim.b);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.06);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, header.x, header.y + 7.0);
    cairo_line_to(cr, header.x + 88.0, header.y + 7.0);
    cairo_stroke(cr);
  }
  for (const Widget& w : widgets_) {
    if (w.kind == Kind::InsertKnob || w.kind == Kind::InsertPill) {
      drawMetaWidget(cr, w);
    }
  }
}

void Panel::drawDetailPage(cairo_t* cr, const Shared& shared,
                           const PanelState& state) {
  if (detail_ < 0 || detail_ >= hub_.size()) {
    page_ = 0;
    return;
  }
  char title[96];
  stripLabel(detail_, shared, title, sizeof(title));
  text(cr, title, 700, 99, 15, 1, kLegend.r, kLegend.g, kLegend.b);

  for (const Widget& w : widgets_) {
    if (w.kind != Kind::Page) continue;
    if (w.value == 0.0) pill(cr, w, "< MIX BUS", false);
  }
  for (const Widget& w : widgets_) {
    if (w.kind != Kind::InsertTab) continue;
    const bool on = insertSlot_ == static_cast<int>(w.value);
    if (w.value == 0) {
      pill(cr, w, "CHANNEL", on);
    } else {
      const char* custom = hub_.shortName(w.index);
      const std::string name =
          custom[0] ? std::string(custom) : shortInsertName(w.label);
      pill(cr, w, name.c_str(), on);
    }
  }
  if (insertSlot_ > 0) {
    cairo_save(cr);
    cairo_rectangle(cr, 20.0, 118.0, 1240.0, 630.0);
    cairo_clip(cr);
    drawInsertPage(cr, shared);
    cairo_restore(cr);
    return;
  }
  if (hub_.metaReady(detail_) &&
      std::strcmp(hub_.name(detail_), "Suite Channel Plus") != 0) {
    cairo_save(cr);
    cairo_rectangle(cr, 20.0, 118.0, 1240.0, 630.0);
    cairo_clip(cr);
    drawInsertPage(cr, shared);
    cairo_restore(cr);
    return;
  }

  // Same section grouping as Suite Channel, widened for the console.
  plate(cr, 20, 110, 280, 142, "INPUT / COLOUR");
  plate(cr, 20, 258, 280, 186, "DYNAMICS");
  plate(cr, 20, 452, 280, 180, "GATE / EXPANDER");
  plate(cr, 20, 640, 280, 104, "FILTERS");
  plate(cr, 310, 110, 670, 626, "EQUALISER");
  plate(cr, 990, 110, 274, 626, "OUTPUT");

  // Output meters.
  float inL = 0, inR = 0, outL = 0, outR = 0, gr = 0;
  hub_.meter(detail_, &inL, &inR, &outL, &outR, &gr);
  meter(cr, 1140, 190, 16, 430, outL, outR);
  grMeter(cr, 1168, 190, 10, 430, gr, true);
  text(cr, "OUT", 1148, 636, 7.5, 1, kLegendDim.r, kLegendDim.g, kLegendDim.b);
  text(cr, "GR", 1173, 636, 7.5, 1, kLegendDim.r, kLegendDim.g, kLegendDim.b);

  for (const Widget& w : widgets_) {
    switch (w.kind) {
      case Kind::Page:
      case Kind::InsertTab:
      case Kind::InsertCell:
      case Kind::InsertKnob:
      case Kind::InsertPill:
      case Kind::PickerItem:
      case Kind::PickerAll:
      case Kind::PickerCancel:
        break;  // drawn by the tab pass or the insert page

      case Kind::RemoteButton: {
        const bool on = std::fabs(hub_.value(w.index, w.plus) - w.value) < 0.5;
        pill(cr, w, w.label, on);
        break;
      }
      case Kind::RemotePill: {
        const double v = hub_.value(w.index, w.plus);
        const int count = enumCount(w.plus);
        if (count > 0) {
          pill(cr, w, enumName(w.plus, static_cast<int>(v + 0.5)), true);
        } else {
          pill(cr, w, w.label, v > 0.5);
        }
        break;
      }
      case Kind::RemoteFader: {
        const bool live = dragging_ && dragKind_ == 2 &&
                          w.index == dragIndex_ && w.plus == dragPlus_;
        fader(cr, w, live ? dragValue_ : hub_.value(w.index, w.plus));
        break;
      }
      case Kind::Remote: {
        const bool live = dragging_ && dragKind_ == 1 &&
                          w.index == dragIndex_ && w.plus == dragPlus_;
        const double v = live ? dragValue_ : hub_.value(w.index, w.plus);
        char buf[40];
        const char* ro = remoteText(w.plus, v, buf, sizeof(buf));
        knob(cr, w, v, ro, w.palette);
        break;
      }
      default:
        break;
    }
  }
}

} // namespace suite
