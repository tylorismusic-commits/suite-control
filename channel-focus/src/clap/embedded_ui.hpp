// Suite Channel Focus — REAPER TCP/MCP embedded strip
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The mixer-strip view is a purpose-built vertical console strip rather than
// the 1000x680 editor shrunk down.  It fills the embedded bitmap edge to edge:
// a dark header, stacked INPUT / DYNAMICS / EQUALISER / OUTPUT modules, and
// the same faceplate grain, knob caps, accents, toggles and fader language as
// the main plug-in.  Knobs and buttons are large enough to use at mixer width.
#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <cairo.h>
#include <cairo-ft.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include "clap/embedded_layout.hpp"
#include "clap/reaper_embed.hpp"
#include "params.hpp"

namespace suite {

namespace embed_detail {

struct Rgb {
  double r = 0.0, g = 0.0, b = 0.0;
};

inline Rgb mix(Rgb a, Rgb b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
          a.b + (b.b - a.b) * t};
}

inline void setRgb(cairo_t* cr, Rgb c, double a = 1.0) {
  cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}

inline double clamp01(double v) {
  return std::max(0.0, std::min(1.0, v));
}

inline Rgb colourAccent(int colour) {
  (void)colour;
  return {0.94, 0.70, 0.20};
}

inline int currentColour(const Shared& shared) {
  return std::clamp(static_cast<int>(shared.get(P_COLOR_MODEL) + 0.5), 0, 4);
}

struct KnobPalette {
  Rgb cap, edge, indicator;
};

inline KnobPalette paletteFor(uint32_t param, bool blackEq) {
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

inline double knobAngle(double f) {
  constexpr double kPi = 3.14159265358979323846;
  return (135.0 + 270.0 * f) * kPi / 180.0;
}

inline void roundRect(cairo_t* cr, double x, double y, double w, double h,
                      double r) {
  constexpr double kPi = 3.14159265358979323846;
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -kPi / 2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, kPi / 2);
  cairo_arc(cr, x + r, y + h - r, r, kPi / 2, kPi);
  cairo_arc(cr, x + r, y + r, r, kPi, 3 * kPi / 2);
  cairo_close_path(cr);
}

inline bool isToggleParam(uint32_t p) {
  switch (p) {
    case P_POLARITY:
    case P_COMP_IN:
    case P_COMP_FAST:
    case P_COMP_AUTO:
    case P_GATE_IN:
    case P_GATE_FAST:
    case P_DYN_POST:
    case P_EQ_IN:
    case P_HF_BELL:
    case P_LF_BELL:
    case P_LIMITER_ON:
    case P_DEESS_IN:
    case P_DEESS_LISTEN:
    case P_FILTER_COMP:
    case P_FILTER_GATE:
    case P_OUTPUT_MUTE:
    case P_THD:
    case P_LF_IN:
    case P_LM_IN:
    case P_HM_IN:
    case P_HF_IN:
    case P_LM_X3:
    case P_HM_X3:
    case P_ALL_EQ:
    case P_PEAK_IN:
    case P_PEAK_X10:
    case P_HPF_X3:
    case P_LPF_DIV3:
      return true;
    default:
      return false;
  }
}

inline std::string upperCopy(const char* s) {
  std::string out = s ? s : "";
  for (char& c : out) {
    if (c >= 'a' && c <= 'z') {
      c = static_cast<char>(c - 'a' + 'A');
    }
  }
  return out;
}

inline std::string pillLabel(uint32_t param, const char* label,
                             const Shared& shared) {
  const int v = static_cast<int>(shared.get(param) + 0.5);
  char buf[48];
  switch (param) {
    case P_COLOR_MODEL: {
      // Same short labels as the main panel's colour tabs so the half-width
      // pill never clips "TRANSFORMER".
      static constexpr const char* kShortColour[] = {
          "VALVE", "CONSOLE", "BUS", "TAPE", "XFMR"};
      return kShortColour[std::clamp(v, 0, 4)];
    }
    case P_COMP_TYPE:
      return v == 0 ? "VCA" : "76BLUE";
    case P_EQ_TYPE:
      return v == 0 ? "BROWN" : "BLACK";
    case P_GATE_MODE:
      return v == 0 ? "EXP" : (v == 1 ? "GATE" : "DUCK");
    case P_GATE_HOLD:
      std::snprintf(buf, sizeof(buf), "HOLD %.0f",
                    gateHoldMs(static_cast<float>(shared.get(P_GATE_HOLD))));
      return buf;
    case P_OVERSAMPLE:
      return v == 0 ? "OS OFF" : (v == 1 ? "OS 2X" : "OS 4X");
    case P_HF_BELL:
    case P_LF_BELL:
      return shared.get(param) > 0.5 ? "BELL" : "SHELF";
#ifdef SUITE_EMBED_PLUS
    case P_BUS:
      return std::string("BUS ") +
             kBusLabels[std::clamp(v, 0, 8)];
#endif
    default:
      return label ? label : "";
  }
}

inline bool pillLit(uint32_t param, const Shared& shared) {
  if (isToggleParam(param)) {
    return shared.get(param) > 0.5;
  }
  const double v = shared.get(param);
  switch (param) {
    case P_COLOR_MODEL:
    case P_GATE_MODE:
      return true;
    case P_COMP_TYPE:
    case P_EQ_TYPE:
    case P_OVERSAMPLE:
#ifdef SUITE_EMBED_PLUS
    case P_BUS:
#endif
      return v > 0.5;
    case P_GATE_HOLD:
      return v > 0.001;
    default:
      return v > 0.5;
  }
}

inline bool cellContains(const embed::Cell& c, double x, double y) {
  return x >= c.x && x <= c.x + c.w && y >= c.y && y <= c.y + c.h &&
         !(c.kind == embed::Kind::Pill && c.h < 4.0);
}

inline double clampRange(double v, double lo, double hi) {
  return std::max(lo, std::min(v, hi));
}

inline double faderValueAt(const embed::Cell& c, double y) {
  const double thumbH = clampRange(c.h * 0.16, 24.0, 48.0);
  const double inset = thumbH * 0.5 + 2.0;
  const double top = c.y + inset;
  const double bottom = c.y + c.h - inset;
  if (bottom <= top) {
    return 0.0;
  }
  return clamp01((bottom - y) / (bottom - top));
}

} // namespace embed_detail

using embed::Cell;
using embed::Kind;
using embed_detail::Rgb;
using embed_detail::clampRange;
using embed_detail::cellContains;
using embed_detail::faderValueAt;
using embed_detail::setRgb;
using embed_detail::clamp01;
using embed_detail::colourAccent;
using embed_detail::currentColour;
using embed_detail::isToggleParam;
using embed_detail::knobAngle;
using embed_detail::mix;
using embed_detail::paletteFor;
using embed_detail::pillLabel;
using embed_detail::pillLit;
using embed_detail::roundRect;
using embed_detail::KnobPalette;

class EmbeddedPanel {
public:
  EmbeddedPanel() = default;
  ~EmbeddedPanel() { releaseFont(); }
  EmbeddedPanel(const EmbeddedPanel&) = delete;
  EmbeddedPanel& operator=(const EmbeddedPanel&) = delete;

  void setResourceDir(std::string dir) { resourceDir_ = std::move(dir); }

  // Set when the user double-clicks the strip's background/header; the CLAP
  // wrapper asks the host to open the full editor in floating mode.
  bool consumeOpenUi() {
    const bool v = openRequested_;
    openRequested_ = false;
    return v;
  }

  void reset() {
    cellsLayout_.width = 0.0;
    cellsLayout_.height = 0.0;
    viewW_ = 0.0;
    viewH_ = 0.0;
    scrollY_ = 0.0;
    scrollDrag_ = false;
    dragParam_ = -1;
    dragFader_ = false;
    dragCell_ = -1;
    openRequested_ = false;
    lastDownValid_ = false;
    cacheValid_ = false;
  }

  reaper::INT_PTR handle(Shared& shared, int msg, void* p1, void* p2) {
    switch (msg) {
      case reaper::WM_IS_SUPPORTED:
        return 1;
      case reaper::WM_NOBORDER:
        return 1;
      case reaper::WM_CREATE:
        ensureFont();
        return 0;
      case reaper::WM_DESTROY:
        reset();
        releaseFont();
        return 0;
      case reaper::WM_HITTEST:
        return 0;
      case reaper::WM_GETMINMAXINFO:
        return sizeHints(p2);
      case reaper::WM_PAINT:
        return paint(shared, p1, p2);
      case reaper::WM_SETCURSOR:
        return 0;
      default:
        break;
    }
    if (msg >= reaper::WM_MOUSEMOVE && msg <= reaper::WM_MOUSEWHEEL) {
      return mouse(shared, msg, p2);
    }
    return 0;
  }

private:
  void ensureFont() {
    if (font_) {
      return;
    }
    fallbackFont_ = cairo_toy_font_face_create(
        "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    font_ = fallbackFont_;
    FT_Library lib = nullptr;
    if (FT_Init_FreeType(&lib) != 0) {
      return;
    }
    FT_Face face = nullptr;
    const std::string path = resourceDir_ + "/Jost-ExtraBold.ttf";
    if (FT_New_Face(lib, path.c_str(), 0, &face) != 0) {
      FT_Done_FreeType(lib);
      return;
    }
    cairo_font_face_t* cf =
        cairo_ft_font_face_create_for_ft_face(face, 0);
    ft_ = lib;
    ftFace_ = face;
    font_ = cf;
  }

  void releaseFont() {
    if (font_ && font_ != fallbackFont_) {
      cairo_font_face_destroy(font_);
    }
    if (fallbackFont_) {
      cairo_font_face_destroy(fallbackFont_);
    }
    font_ = nullptr;
    fallbackFont_ = nullptr;
    if (ftFace_) {
      FT_Done_Face(static_cast<FT_Face>(ftFace_));
      ftFace_ = nullptr;
    }
    if (ft_) {
      FT_Done_FreeType(static_cast<FT_Library>(ft_));
      ft_ = nullptr;
    }
  }

  reaper::INT_PTR sizeHints(void* p2) const {
    auto* hints = static_cast<reaper::SizeHints*>(p2);
    if (!hints) {
      return 0;
    }
    // REAPER derives the MCP embedded-slot height from the strip width and
    // the preferred aspect, capped to roughly 2x the strip width.  A 1:2
    // request gives the tallest slot REAPER allows.  Keep the pixel minimums
    // small: if they conflict with the available width/height REAPER falls
    // back to a one-row slot (about 17 px tall), which hides everything.
    const int context = hints->flags & 15;
    if (context == 2) {  // MCP
      // Ask for the tallest strip REAPER will grant.  In a docked mixer REAPER
      // caps it near 2x the strip width; in a taller/undocked full-page mixer
      // the same hint lets the slot grow with the available height.
      hints->preferred_aspect = 5461;   // 1:12
      hints->minimum_aspect = 3277;     // 1:20
    } else if (context == 1) {  // TCP
      hints->preferred_aspect = 16384;  // 1:4
      hints->minimum_aspect = 10922;    // 1:6
    } else {
      hints->preferred_aspect = 13107;  // 1:5
      hints->minimum_aspect = 9362;     // 1:7
    }
    hints->min_width = 40;
    hints->min_height = 20;
    hints->max_width = 360;
    hints->max_height = 1400;
    return 1;
  }

  double maxScroll() const {
    return std::max(0.0, cellsLayout_.height - viewH_);
  }

  bool scrollNeeded() const {
    return cellsLayout_.height > viewH_ + 0.5;
  }

  double scrollbarW() const {
    return clampRange(viewW_ * 0.10, 8.0, 12.0);
  }

  embed::Rect scrollTrack() const {
    const double w = scrollbarW();
    return {viewW_ - w - 1.0, 3.0, w, std::max(1.0, viewH_ - 6.0)};
  }

  embed::Rect scrollThumb() const {
    const embed::Rect t = scrollTrack();
    const double total = std::max(cellsLayout_.height, viewH_);
    const double th =
        std::max(24.0, t.h * (viewH_ / std::max(1.0, total)));
    const double maxY = std::max(0.0, t.h - th);
    const double my = maxScroll() > 0.0 ? maxScroll() : 1.0;
    const double ty = t.y + maxY * clamp01(scrollY_ / my);
    return {t.x, ty, t.w, std::min(th, t.h)};
  }

  void syncView(double W, double H) {
    if (viewW_ == W && viewH_ == H &&
        cellsLayout_.width == W) {
      return;
    }
    viewW_ = W;
    viewH_ = H;
    cellsLayout_ = embed::buildLayout(W, H);
    scrollY_ = std::max(0.0, std::min(scrollY_, maxScroll()));
    dragParam_ = -1;
    dragCell_ = -1;
    dragFader_ = false;
    scrollDrag_ = false;
    cacheValid_ = false;
  }

  void drawScrollbar(cairo_t* cr, double W, double H) {
    if (!scrollNeeded()) {
      return;
    }
    const embed::Rect t = scrollTrack();
    const embed::Rect th = scrollThumb();
    roundRect(cr, t.x, t.y, t.w, t.h, t.w * 0.5);
    cairo_set_source_rgba(cr, 0.02, 0.025, 0.035, 0.85);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.10);
    roundRect(cr, t.x + 0.5, t.y + 0.5, t.w - 1.0, t.h - 1.0, t.w * 0.5);
    cairo_stroke(cr);
    roundRect(cr, th.x, th.y, th.w, th.h, th.w * 0.5);
    setRgb(cr, {0.58, 0.62, 0.68}, 0.92);
    cairo_fill(cr);
    (void)W;
    (void)H;
  }

  void text(cairo_t* cr, const std::string& s, double x, double y, double size,
            int align, Rgb col) {
    if (!font_ || s.empty()) {
      return;
    }
    cairo_set_font_face(cr, font_);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, s.c_str(), &ext);
    double tx = x;
    if (align == 1) {
      tx -= ext.width * 0.5 + ext.x_bearing;
    } else if (align == 2) {
      tx -= ext.width + ext.x_bearing;
    }
    cairo_matrix_t m;
    cairo_get_matrix(cr, &m);
    if (m.xx != 0.0 && m.yy != 0.0) {
      const double devX = std::round(m.xx * tx + m.x0);
      const double devY = std::round(m.yy * y + m.y0);
      tx = (devX - m.x0) / m.xx;
      y = (devY - m.y0) / m.yy;
    }
    setRgb(cr, col);
    cairo_move_to(cr, tx, y);
    cairo_show_text(cr, s.c_str());
  }

  double fitSize(cairo_t* cr, const std::string& s, double maxW,
                 double start, double minSize) {
    double size = start;
    if (!font_) {
      return size;
    }
    cairo_set_font_face(cr, font_);
    while (size > minSize) {
      cairo_set_font_size(cr, size);
      cairo_text_extents_t ext;
      cairo_text_extents(cr, s.c_str(), &ext);
      if (ext.width <= maxW) {
        break;
      }
      size -= 0.25;
    }
    return std::max(size, minSize);
  }

  void tick(Shared& shared) {
    grDb_ = shared.grDb.load(std::memory_order_relaxed);
    gateGrDb_ = shared.gateGrDb.load(std::memory_order_relaxed);
    inL_ = shared.inPeakLDb.load(std::memory_order_relaxed);
    inR_ = shared.inPeakRDb.load(std::memory_order_relaxed);
    outL_ = shared.outPeakLDb.load(std::memory_order_relaxed);
    outR_ = shared.outPeakRDb.load(std::memory_order_relaxed);
    outPeakHold_ =
        std::max(outPeakHold_ - 0.25f, std::max(outL_, outR_));
  }

  bool unchanged(const Shared& shared) const {
    for (uint32_t p = 0; p < P_COUNT; ++p) {
      if (shared.get(p) != cachedValues_[p]) {
        return false;
      }
    }
    return grDb_ == cachedGrDb_ && gateGrDb_ == cachedGateGrDb_ &&
           inL_ == cachedInL_ && inR_ == cachedInR_ &&
           outL_ == cachedOutL_ && outR_ == cachedOutR_ &&
           outPeakHold_ == cachedOutPeakHold_;
  }

  void remember(const Shared& shared) {
    for (uint32_t p = 0; p < P_COUNT; ++p) {
      cachedValues_[p] = shared.get(p);
    }
    cachedGrDb_ = grDb_;
    cachedGateGrDb_ = gateGrDb_;
    cachedInL_ = inL_;
    cachedInR_ = inR_;
    cachedOutL_ = outL_;
    cachedOutR_ = outR_;
    cachedOutPeakHold_ = outPeakHold_;
    cacheValid_ = true;
  }

  reaper::INT_PTR paint(Shared& shared, void* p1, void* p2) {
    auto* bitmap = static_cast<reaper::IBitmap*>(p1);
    auto* info = static_cast<reaper::DrawInfo*>(p2);
    if (!bitmap || !info) {
      return 0;
    }
    const int bw = bitmap->getWidth();
    const int bh = bitmap->getHeight();
    if (bw <= 0 || bh <= 0) {
      return 0;
    }
    ensureFont();
    syncView(static_cast<double>(bw), static_cast<double>(bh));
    tick(shared);
    const bool optional =
        (info->flags & reaper::kDrawInfoPaintOptional) != 0;
    if (optional && cacheValid_ && unchanged(shared)) {
      return 0;
    }

    std::vector<uint32_t> pixels(static_cast<size_t>(bw) * bh, 0xff000000u);
    cairo_surface_t* surface = cairo_image_surface_create_for_data(
        reinterpret_cast<unsigned char*>(pixels.data()), CAIRO_FORMAT_ARGB32,
        bw, bh, bw * 4);
    if (!surface || cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
      if (surface) {
        cairo_surface_destroy(surface);
      }
      return 0;
    }
    cairo_t* cr = cairo_create(surface);
    if (!cr) {
      cairo_surface_destroy(surface);
      return 0;
    }
    drawView(cr, shared);

    unsigned int* bits = bitmap->getBits();
    if (!bits) {
      cairo_destroy(cr);
      cairo_surface_destroy(surface);
      return 0;
    }
    const int rowSpan = bitmap->getRowSpan();
    const bool flipped = bitmap->isFlipped();
    for (int y = 0; y < bh; ++y) {
      const int src = flipped ? (bh - 1 - y) : y;
      std::memcpy(bits + static_cast<size_t>(y) * rowSpan,
                  pixels.data() + static_cast<size_t>(src) * bw,
                  static_cast<size_t>(bw) * sizeof(uint32_t));
    }
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    remember(shared);
    return 1;
  }

  // -------------------------------------------------------------------------
  // Painting
  // -------------------------------------------------------------------------
  void drawView(cairo_t* cr, const Shared& shared) {
    cairo_save(cr);
    cairo_rectangle(cr, 0.0, 0.0, viewW_, viewH_);
    cairo_clip(cr);
    cairo_translate(cr, 0.0, -scrollY_);
    drawContent(cr, shared);
    cairo_restore(cr);
    drawScrollbar(cr, viewW_, viewH_);
    if (dragParam_ >= 0 &&
        dragParam_ < static_cast<int>(P_COUNT)) {
      drawValueBubble(cr, static_cast<uint32_t>(dragParam_), shared,
                      viewW_);
    }
  }

  void drawContent(cairo_t* cr, const Shared& shared) {
    const auto& L = cellsLayout_;
    const double W = L.width;
    const double H = L.height;
    const int colour = currentColour(shared);
    const Rgb accent = colourAccent(colour);
    const int compType =
        std::clamp(static_cast<int>(shared.get(P_COMP_TYPE) + 0.5), 0, 1);
    const bool blackEq =
        std::clamp(static_cast<int>(shared.get(P_EQ_TYPE) + 0.5), 0, 1) == 1;

    // Faceplate.
    cairo_pattern_t* bg = cairo_pattern_create_linear(0, 0, 0, H);
    cairo_pattern_add_color_stop_rgb(bg, 0.0, 0.24, 0.29, 0.44);
    cairo_pattern_add_color_stop_rgb(bg, 1.0, 0.14, 0.18, 0.29);
    cairo_set_source(cr, bg);
    cairo_rectangle(cr, 0, 0, W, H);
    cairo_fill(cr);
    cairo_pattern_destroy(bg);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.10);
    cairo_rectangle(cr, 0.5, 0.5, W - 1.0, H - 1.0);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.35);
    cairo_rectangle(cr, 1.0, 1.0, W - 2.0, H - 2.0);
    cairo_stroke(cr);

    drawHeader(cr, shared, accent);

    const Rgb legend = {0.95, 0.93, 0.86};
    const Rgb legendDim = {0.84, 0.82, 0.76};
    for (const auto& s : L.sections) {
      roundRect(cr, s.x, s.y, s.w, s.h, 4);
      cairo_set_source_rgba(cr, 0.10, 0.13, 0.21, 0.26);
      cairo_fill(cr);
      cairo_set_line_width(cr, 1.0);
      cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.16);
      roundRect(cr, s.x + 0.5, s.y + 0.5, s.w - 1.0, s.h - 1.0, 4);
      cairo_stroke(cr);
      const double hfs = std::clamp(W * 0.052, 7.5, 10.5);
      text(cr, s.title, s.x + 5.0, s.y + hfs + 1.5, hfs, 0, legendDim);
      cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.18);
      cairo_move_to(cr, s.x + 5.0, s.y + L.secHeadH - 1.0);
      cairo_line_to(cr, s.x + s.w - 5.0, s.y + L.secHeadH - 1.0);
      cairo_stroke(cr);
    }

    for (const auto& c : L.cells) {
      if (c.kind == Kind::Knob) {
        drawKnob(cr, c, shared.get(c.param), blackEq);
      } else if (c.kind == Kind::Pill) {
        drawPillCell(cr, c, shared, accent);
      } else if (c.kind == Kind::Fader) {
        drawFader(cr, c, shared.get(c.param));
      }
    }
    drawMeters(cr, L.meterRect, shared);
    (void)compType;
    (void)legend;

  }

  void drawHeader(cairo_t* cr, const Shared& shared, Rgb accent) {
    const auto& L = cellsLayout_;
    const double W = L.width;
    const double top = L.headY * 0.5;
    const double barH = L.headY + L.headH + L.headY * 0.5;
    cairo_pattern_t* bar = cairo_pattern_create_linear(0, top, 0, barH);
    cairo_pattern_add_color_stop_rgb(bar, 0.0, 0.20, 0.25, 0.39);
    cairo_pattern_add_color_stop_rgb(bar, 1.0, 0.11, 0.14, 0.24);
    cairo_rectangle(cr, 0, top, W, barH - top);
    cairo_set_source(cr, bar);
    cairo_fill(cr);
    cairo_pattern_destroy(bar);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.12);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, 0, top + 0.5);
    cairo_line_to(cr, W, top + 0.5);
    cairo_stroke(cr);
    setRgb(cr, accent, 0.75);
    cairo_rectangle(cr, 0, barH - 1.5, W, 1.5);
    cairo_fill(cr);

    // Power.
    const bool on = shared.get(P_ENABLED) > 0.5;
    const double pcx = L.powerRect.x + L.powerRect.w * 0.5;
    const double pcy = L.powerRect.y + L.powerRect.h * 0.5;
    const double pr = std::min(L.headH * 0.31, 9.5);
    constexpr double kPi = 3.14159265358979323846;
    cairo_arc(cr, pcx, pcy, pr, 0, 2 * kPi);
    setRgb(cr, {0.12, 0.12, 0.12});
    cairo_fill(cr);
    cairo_arc(cr, pcx, pcy, pr - 1.3, 0, 2 * kPi);
    setRgb(cr, on ? Rgb{0.36, 0.86, 0.46} : Rgb{0.42, 0.42, 0.42});
    cairo_set_line_width(cr, 1.8);
    cairo_new_path(cr);
    cairo_arc(cr, pcx, pcy, pr * 0.52, -kPi / 2 + 0.6, -kPi / 2 + 2 * kPi - 0.6);
    cairo_stroke(cr);
    cairo_move_to(cr, pcx, pcy - pr * 0.66);
    cairo_line_to(cr, pcx, pcy - 0.5);
    cairo_stroke(cr);

    // Title.
    const double rightEdge = embed::hasBus() ? L.busRect.x - 3.0
                                             : L.innerX + L.innerW - 2.0;
    const double leftEdge = L.powerRect.x + L.powerRect.w + 2.0;
    const std::string title = "SUITE FOCUS";
    const double maxTitleW = std::max(12.0, rightEdge - leftEdge);
    if (maxTitleW >= 22.0) {
      const double titleSize =
          fitSize(cr, title, maxTitleW,
                  std::clamp(L.headH * 0.42, 7.5, 11.5), 5.5);
      const Rgb legend = {0.95, 0.93, 0.86};
      text(cr, title, (leftEdge + rightEdge) * 0.5,
           L.headY + L.headH * 0.5 + titleSize * 0.35, titleSize, 1,
           legend);
    }

#ifdef SUITE_EMBED_PLUS
    // Plus Control Bus selector lives in the header.
    if (embed::hasBus()) {
      const embed::Rect& b = L.busRect;
      const int bus =
          std::clamp(static_cast<int>(shared.get(P_BUS) + 0.5), 0, 8);
      char label[24];
      std::snprintf(label, sizeof(label), "BUS %s",
                    kBusLabels[static_cast<size_t>(bus)]);
      drawPillRect(cr, b.x, b.y, b.w, b.h, label, bus != 0, false,
                   accent);
    }
#else
    (void)accent;
#endif
  }

  void drawKnob(cairo_t* cr, const Cell& c, double value, bool blackEq) {
    const auto& L = cellsLayout_;
    const KnobPalette pal = paletteFor(c.param, blackEq);
    const Rgb legend = {0.95, 0.93, 0.86};
    const Rgb legendDim = {0.84, 0.82, 0.76};

    const bool list = L.listMode;
    double d = 0.0;
    double cx = 0.0;
    double cy = 0.0;
    double labelSize = 0.0;
    if (list) {
      d = std::max(8.0, std::min(c.h - 8.0, c.w * 0.42));
      const double r0 = d * 0.5;
      cx = c.x + r0 + 3.0;
      cy = c.y + c.h * 0.5;
      labelSize = std::clamp(d * 0.28, 6.2, 9.5);
    } else {
      labelSize =
          std::clamp(std::min(c.w * 0.15, L.knobH * 0.20), 5.0, 9.0);
      const double labelSpace = labelSize + 1.5;
      const double availH = std::max(4.0, c.h - labelSpace);
      d = std::min(c.w * 0.68, availH);
      d = std::max(d, 6.0);
      cx = c.x + c.w * 0.5;
      cy = c.y + d * 0.5 + std::max(0.0, (availH - d) * 0.5);
    }
    const double r = d * 0.5;

    // Ticks.
    setRgb(cr, legendDim, 0.55);
    cairo_set_line_width(cr, 1.0);
    for (int i = 0; i <= 10; ++i) {
      const double a = knobAngle(i / 10.0);
      cairo_move_to(cr, cx + std::cos(a) * r * 1.08,
                    cy + std::sin(a) * r * 1.08);
      cairo_line_to(cr, cx + std::cos(a) * r * 1.17,
                    cy + std::sin(a) * r * 1.17);
      cairo_stroke(cr);
    }

    // Shadow, skirt, cap.
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.18);
    cairo_arc(cr, cx + 0.4, cy + 1.1, r * 1.02, 0, 2 * 3.14159265358979323846);
    cairo_fill(cr);

    const Rgb skirt = {0.10, 0.12, 0.14};
    cairo_pattern_t* body = cairo_pattern_create_linear(0, cy - r, 0, cy + r);
    const Rgb top = mix(skirt, {1, 1, 1}, 0.16);
    const Rgb bot = mix(skirt, {0, 0, 0}, 0.30);
    cairo_pattern_add_color_stop_rgb(body, 0.0, top.r, top.g, top.b);
    cairo_pattern_add_color_stop_rgb(body, 1.0, bot.r, bot.g, bot.b);
    cairo_arc(cr, cx, cy, r, 0, 2 * 3.14159265358979323846);
    cairo_set_source(cr, body);
    cairo_fill(cr);
    cairo_pattern_destroy(body);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.45);
    cairo_arc(cr, cx, cy, r - 0.5, 0, 2 * 3.14159265358979323846);
    cairo_stroke(cr);

    cairo_pattern_t* cap = cairo_pattern_create_radial(
        cx - r * 0.35, cy - r * 0.40, r * 0.05, cx, cy, r * 0.98);
    const Rgb hi = mix(pal.cap, {1, 1, 1}, 0.24);
    cairo_pattern_add_color_stop_rgb(cap, 0.0, hi.r, hi.g, hi.b);
    cairo_pattern_add_color_stop_rgb(cap, 0.75, pal.cap.r, pal.cap.g,
                                     pal.cap.b);
    cairo_pattern_add_color_stop_rgb(cap, 1.0, pal.edge.r, pal.edge.g,
                                     pal.edge.b);
    cairo_arc(cr, cx, cy, r * 0.82, 0, 2 * 3.14159265358979323846);
    cairo_set_source(cr, cap);
    cairo_fill(cr);
    cairo_pattern_destroy(cap);

    const ParamSpec& spec = kParamSpecs[c.param];
    const double span = spec.max - spec.min;
    const double frac =
        span > 0.0 ? clamp01((std::min(value, spec.max) - spec.min) / span)
                   : 0.0;
    const double a = knobAngle(frac);
    cairo_set_line_width(cr, std::max(1.6, r * 0.13));
    setRgb(cr, pal.indicator);
    cairo_move_to(cr, cx + std::cos(a) * r * 0.26,
                  cy + std::sin(a) * r * 0.26);
    cairo_line_to(cr, cx + std::cos(a) * r * 0.78,
                  cy + std::sin(a) * r * 0.78);
    cairo_stroke(cr);

    const std::string lab = c.label ? c.label : "";
    if (list) {
      const double tx = c.x + d + 6.0;
      const double maxW = std::max(8.0, c.x + c.w - tx - 2.0);
      const double ls = fitSize(cr, lab, maxW, labelSize, 5.0);
      text(cr, lab, tx, c.y + c.h * 0.5 - 1.0, ls, 0, legend);
      const std::string val = formatParamValue(c.param, value);
      const double vs = fitSize(cr, val, maxW, std::max(5.5, labelSize - 0.8),
                                4.8);
      text(cr, val, tx, c.y + c.h * 0.5 + vs + 1.5, vs, 0, legendDim);
    } else {
      text(cr, lab, cx, c.y + c.h - 1.0, labelSize, 1, legend);
    }
  }

  void drawPillCell(cairo_t* cr, const Cell& c, const Shared& shared,
                    Rgb accent) {
    const bool silver =
        c.param == P_COMP_TYPE && shared.get(P_COMP_TYPE) > 0.5;
    const bool on = pillLit(c.param, shared);
    const std::string label = pillLabel(c.param, c.label, shared);
    Rgb col = {0.95, 0.16, 0.11};
    switch (c.param) {
      case P_GATE_IN:
        col = {0.20, 0.90, 0.55};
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
        col = {0.97, 0.72, 0.16};
        break;
      case P_COMP_IN:
      case P_FILTER_COMP:
        col = {0.96, 0.64, 0.16};
        break;
      case P_FILTER_GATE:
        col = {0.12, 0.74, 0.80};
        break;
      case P_LIMITER_ON:
        col = {0.25, 0.88, 0.46};
        break;
      case P_GATE_MODE: {
        const double v = shared.get(c.param);
        col = v < 0.5 ? Rgb{0.10, 0.70, 0.80}
                      : (v < 1.5 ? Rgb{0.20, 0.88, 0.52}
                                 : Rgb{0.95, 0.16, 0.11});
        break;
      }
      default:
        col = {0.95, 0.16, 0.11};
        break;
    }
    (void)accent;
    drawPillRect(cr, c.x, c.y, c.w, c.h, label.c_str(), on, silver, col);
  }

  void drawPillRect(cairo_t* cr, double x, double y, double w, double h,
                    const char* label, bool on, bool silver, Rgb accent) {
    const Rgb off = silver ? Rgb{0.40, 0.42, 0.45} : Rgb{0.22, 0.26, 0.36};
    Rgb base = on ? (silver ? Rgb{0.78, 0.80, 0.82} : accent) : off;
    roundRect(cr, x, y, w, h, 3.0);
    setRgb(cr, base);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.0);
    setRgb(cr, {0.0, 0.0, 0.0}, 0.38);
    roundRect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, 3.0);
    cairo_stroke(cr);
    if (on) {
      cairo_set_source_rgba(cr, 1, 1, 1, 0.18);
      cairo_move_to(cr, x + 2.5, y + 1.0);
      cairo_line_to(cr, x + w - 2.5, y + 1.0);
      cairo_stroke(cr);
    }
    const double lum = 0.2126 * base.r + 0.7152 * base.g + 0.0722 * base.b;
    const Rgb textCol =
        on ? ((silver || lum > 0.55) ? Rgb{0.10, 0.10, 0.11}
                                    : Rgb{1.0, 1.0, 1.0})
           : (silver ? Rgb{0.10, 0.11, 0.12} : Rgb{0.88, 0.87, 0.82});
    const std::string s = label ? label : "";
    const double fs =
        fitSize(cr, s, w - 4.0, std::clamp(h * 0.48, 6.0, 10.0), 5.0);
    text(cr, s, x + w * 0.5, y + h * 0.5 + fs * 0.36, fs, 1, textCol);
  }

  void drawFader(cairo_t* cr, const Cell& c, double value) {
    const Rgb legendDim = {0.84, 0.82, 0.76};
    const double thumbH = clampRange(c.h * 0.16, 24.0, 48.0);
    const double thumbW = clampRange(c.w * 0.34, 18.0, 27.0);
    const double inset = thumbH * 0.5 + 2.0;
    const double top = c.y + inset;
    const double bottom = c.y + c.h - inset;
    const double cx = c.x + c.w * 0.60;
    const double trackW = clampRange(c.w * 0.15, 10.0, 14.0);
    const double f = clamp01(value);
    const double hy = bottom - f * (bottom - top);

    // Unity mark and tick scale to the left of the groove.
    cairo_set_source_rgba(cr, 1, 1, 1, 0.14);
    cairo_set_line_width(cr, 1.0);
    const double sx = c.x + c.w * 0.16;
    cairo_move_to(cr, sx, top);
    cairo_line_to(cr, sx, bottom);
    cairo_stroke(cr);
    for (int i = 0; i <= 8; ++i) {
      const double frac = i / 8.0;
      const double ty = bottom - frac * (bottom - top);
      const double len = (i == 6) ? 6.0 : 3.0;
      cairo_move_to(cr, sx, ty);
      cairo_line_to(cr, sx + len, ty);
      cairo_stroke(cr);
    }
    cairo_set_source_rgba(cr, 1, 1, 1, 0.17);
    cairo_move_to(cr, sx, bottom - 0.75 * (bottom - top));
    cairo_line_to(cr, cx + trackW * 0.5 + 2.0, bottom - 0.75 * (bottom - top));
    cairo_stroke(cr);

    // Groove.
    roundRect(cr, cx - trackW * 0.5, top, trackW, bottom - top, 3.0);
    setRgb(cr, {0.035, 0.038, 0.045}, 0.98);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.08);
    cairo_move_to(cr, cx - trackW * 0.5 + 1.0, top + 3.0);
    cairo_line_to(cr, cx - trackW * 0.5 + 1.0, bottom - 3.0);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.90);
    cairo_move_to(cr, cx, top + 3.0);
    cairo_line_to(cr, cx, bottom - 3.0);
    cairo_stroke(cr);

    // Reapertips-style thumb scaled to the strip.
    roundRect(cr, cx - thumbW * 0.5, hy - thumbH * 0.5, thumbW, thumbH, 4.0);
    cairo_pattern_t* cap =
        cairo_pattern_create_linear(0, hy - thumbH * 0.5, 0,
                                    hy + thumbH * 0.5);
    cairo_pattern_add_color_stop_rgb(cap, 0.0, 0.22, 0.23, 0.25);
    cairo_pattern_add_color_stop_rgb(cap, 1.0, 0.075, 0.08, 0.09);
    cairo_set_source(cr, cap);
    cairo_fill(cr);
    cairo_pattern_destroy(cap);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.20);
    roundRect(cr, cx - thumbW * 0.5 + 0.5, hy - thumbH * 0.5 + 0.5,
              thumbW - 1.0, thumbH - 1.0, 4.0);
    cairo_stroke(cr);

    const double gripW = std::max(8.0, thumbW * 0.56);
    const double gripH = std::max(16.0, thumbH * 0.68);
    roundRect(cr, cx - gripW * 0.5, hy - gripH * 0.5, gripW, gripH, 2.5);
    cairo_set_source_rgba(cr, 0.80, 0.82, 0.84, 0.98);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 0.12, 0.13, 0.14, 0.70);
    cairo_set_line_width(cr, 1.0);
    const int ribs = std::max(3, static_cast<int>(gripH / 3.2));
    for (int i = 0; i < ribs; ++i) {
      const double ly = hy - gripH * 0.5 + 3.0 + i * 3.0;
      if (ly > hy + gripH * 0.5 - 2.0) {
        break;
      }
      cairo_move_to(cr, cx - gripW * 0.5 + 1.5, ly);
      cairo_line_to(cr, cx + gripW * 0.5 - 1.5, ly);
      cairo_stroke(cr);
    }
    // Small scale numbers when there is room beside the track.
    if (c.w >= 58.0) {
      const double fs = std::clamp(c.w * 0.11, 5.5, 7.0);
      text(cr, "+12", sx - 1.0, top + fs * 0.4, fs, 2, legendDim);
      text(cr, "0", sx - 1.0, bottom - 0.75 * (bottom - top) + fs * 0.3, fs,
           2, legendDim);
      text(cr, "OFF", sx - 1.0, bottom + fs * 0.2, fs, 2, legendDim);
    }
  }

  void drawMeters(cairo_t* cr, const embed::Rect& mr, const Shared& shared) {
    if (mr.w < 8.0 || mr.h < 8.0) {
      return;
    }
    const double gap = std::max(1.0, mr.w * 0.015);
    const double barW = std::max(4.0, (mr.w - 4.0 * gap) / 4.0);
    const double x0 = mr.x + gap;
    const double x1 = x0 + barW + gap;
    const double x2 = x1 + barW + gap;
    const double x3 = x2 + barW + gap;
    (void)shared;
    drawLevelBar(cr, x0, mr.y, barW, mr.h, outL_);
    drawLevelBar(cr, x1, mr.y, barW, mr.h, outR_);
    // Peak hold line across the two output bars.
    if (outPeakHold_ > -59.0) {
      const double f = clamp01((outPeakHold_ + 60.0) / 66.0);
      const double py = mr.y + mr.h - 4.0 - f * (mr.h - 8.0);
      setRgb(cr, {1.0, 0.95, 0.70}, 0.95);
      cairo_set_line_width(cr, 1.2);
      cairo_move_to(cr, x0 + 1.0, py);
      cairo_line_to(cr, x1 + barW - 1.0, py);
      cairo_stroke(cr);
    }
    drawGrBar(cr, x2, mr.y, barW, mr.h, grDb_, 24.0, {0.95, 0.55, 0.20});
    drawGrBar(cr, x3, mr.y, barW, mr.h, gateGrDb_, 40.0,
              {0.35, 0.80, 0.45});
  }

  void drawLevelBar(cairo_t* cr, double x, double y, double w, double h,
                    double db) {
    roundRect(cr, x, y, w, h, 2.0);
    cairo_set_source_rgba(cr, 0.02, 0.02, 0.03, 0.95);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
    roundRect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, 2.0);
    cairo_stroke(cr);
    constexpr int kSegments = 20;
    const double top = y + 3.0;
    const double bottom = y + h - 3.0;
    const double segH = (bottom - top) / kSegments;
    for (int i = 0; i < kSegments; ++i) {
      const double sy = bottom - (i + 1) * segH;
      const double segDb = -60.0 + 66.0 * (i + 1) / kSegments;
      const bool lit = db >= segDb;
      roundRect(cr, x + 2.0, sy + 0.7, std::max(1.0, w - 4.0),
                std::max(0.8, segH - 1.4), 1.0);
      if (lit) {
        if (segDb >= -1.0) {
          setRgb(cr, {0.96, 0.30, 0.22}, 0.98);
        } else if (segDb >= -6.0) {
          setRgb(cr, {0.96, 0.78, 0.25}, 0.98);
        } else {
          setRgb(cr, {0.35, 0.84, 0.42}, 0.98);
        }
      } else {
        setRgb(cr, {0.07, 0.08, 0.09}, 0.90);
      }
      cairo_fill(cr);
    }
  }

  void drawGrBar(cairo_t* cr, double x, double y, double w, double h,
                 double gr, double maxGr, Rgb colour) {
    roundRect(cr, x, y, w, h, 2.0);
    cairo_set_source_rgba(cr, 0.02, 0.02, 0.03, 0.95);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
    roundRect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, 2.0);
    cairo_stroke(cr);
    constexpr int kSegments = 16;
    const double top = y + 3.0;
    const double bottom = y + h - 3.0;
    const double segH = (bottom - top) / kSegments;
    const double f = clamp01(gr / maxGr);
    for (int i = 0; i < kSegments; ++i) {
      const double sy = top + i * segH;
      const bool lit = f * kSegments > static_cast<double>(i);
      roundRect(cr, x + 2.0, sy + 0.7, std::max(1.0, w - 4.0),
                std::max(0.8, segH - 1.4), 1.0);
      if (lit) {
        setRgb(cr, colour, 0.95);
      } else {
        setRgb(cr, mix(colour, {0, 0, 0}, 0.78), 0.65);
      }
      cairo_fill(cr);
    }
  }

  void drawValueBubble(cairo_t* cr, uint32_t param, const Shared& shared,
                       double viewW) {
    const std::string s = formatParamValue(param, shared.get(param));
    const double fs = 9.0;
    cairo_set_font_face(cr, font_);
    cairo_set_font_size(cr, fs);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, s.c_str(), &ext);
    const double w = std::max(34.0, ext.width + 14.0);
    const double h = 19.0;
    const double x = (viewW - w) * 0.5;
    const double y = 4.0;
    roundRect(cr, x, y, w, h, 5.0);
    cairo_set_source_rgba(cr, 0.04, 0.05, 0.06, 0.96);
    cairo_fill(cr);
    const Rgb accent = colourAccent(currentColour(shared));
    setRgb(cr, accent, 0.9);
    cairo_set_line_width(cr, 1.0);
    roundRect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, 5.0);
    cairo_stroke(cr);
    text(cr, s, x + w * 0.5, y + h * 0.5 + fs * 0.35, fs, 1,
         {1.0, 1.0, 1.0});
  }

  // -------------------------------------------------------------------------
  // Interaction
  // -------------------------------------------------------------------------
  reaper::INT_PTR mouse(Shared& shared, int msg, void* p2) {
    auto* info = static_cast<reaper::DrawInfo*>(p2);
    if (!info || info->width <= 0 || info->height <= 0) {
      return 0;
    }
    ensureFont();
    const double W = static_cast<double>(info->width);
    const double H = static_cast<double>(info->height);
    syncView(W, H);
    const double mx = static_cast<double>(info->mouse_x);
    const double my = static_cast<double>(info->mouse_y);
    cacheValid_ = false;

    // Detect the second click ourselves as well as accepting REAPER's
    // WM_LBUTTONDBLCLK: embedded views can receive two plain button-downs.
    // Any double-click anywhere on the strip asks the host to open the full
    // editor window in floating mode.
    if (msg == reaper::WM_LBUTTONDOWN || msg == reaper::WM_LBUTTONDBLCLK) {
      const auto now = std::chrono::steady_clock::now();
      const bool dblMsg = msg == reaper::WM_LBUTTONDBLCLK;
      const bool second =
          !dblMsg && lastDownValid_ &&
          now - lastDownTime_ < std::chrono::milliseconds(500) &&
          std::fabs(mx - lastDownX_) <= 7.0 &&
          std::fabs(my - lastDownY_) <= 7.0;
      lastDownTime_ = now;
      lastDownX_ = mx;
      lastDownY_ = my;
      lastDownValid_ = true;
      if (dblMsg || second) {
        openRequested_ = true;
        dragParam_ = -1;
        dragCell_ = -1;
        dragFader_ = false;
        scrollDrag_ = false;
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
    }

    if (msg == reaper::WM_MOUSEMOVE) {
      if (scrollDrag_) {
        const embed::Rect t = scrollTrack();
        const double span = std::max(12.0, t.h * 0.80);
        scrollY_ = std::max(
            0.0, std::min(maxScroll(),
                          scrollDragStartScroll_ +
                              (my - scrollDragStartY_) * maxScroll() / span));
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
      if (dragParam_ < 0 || dragCell_ < 0 ||
          dragCell_ >= static_cast<int>(cellsLayout_.cells.size())) {
        return 0;
      }
      updateDrag(shared, my + scrollY_);
      return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
    }
    if (msg == reaper::WM_LBUTTONDOWN || msg == reaper::WM_LBUTTONDBLCLK) {
      if (scrollNeeded()) {
        const embed::Rect t = scrollTrack();
        const embed::Rect th = scrollThumb();
        if (my >= t.y && my <= t.y + t.h &&
            mx >= t.x - 3.0 && mx <= viewW_) {
          if (my >= th.y && my <= th.y + th.h) {
            scrollDrag_ = true;
            scrollDragStartY_ = my;
            scrollDragStartScroll_ = scrollY_;
          } else {
            const double travel = std::max(1.0, t.h - th.h);
            const double f =
                clamp01((my - t.y - th.h * 0.5) / travel);
            scrollY_ = f * maxScroll();
          }
          return static_cast<reaper::INT_PTR>(
              reaper::RETNOTIFY_INVALIDATE);
        }
      }
      const bool dbl = msg == reaper::WM_LBUTTONDBLCLK;
      const bool handled = mouseDown(shared, mx, my + scrollY_, dbl);
      if (!handled && dbl) {
        openRequested_ = true;
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
      return handled ? static_cast<reaper::INT_PTR>(
                           reaper::RETNOTIFY_INVALIDATE)
                     : 0;
    }
    if (msg == reaper::WM_LBUTTONUP) {
      if (scrollDrag_ || dragParam_ >= 0) {
        scrollDrag_ = false;
        dragParam_ = -1;
        dragCell_ = -1;
        dragFader_ = false;
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
      return 0;
    }
    if (msg == reaper::WM_MOUSEWHEEL) {
      const double steps = info->mousewheel_amt / 120.0;
      if (steps == 0.0) {
        return 0;
      }
      return wheel(shared, mx, my + scrollY_, steps)
                 ? static_cast<reaper::INT_PTR>(
                       reaper::RETNOTIFY_INVALIDATE)
                 : 0;
    }
    return 0;
  }

  bool mouseDown(Shared& shared, double x, double y, bool dbl) {
    const auto& L = cellsLayout_;
    if (pointIn(L.powerRect, x, y)) {
      shared.set(P_ENABLED, shared.get(P_ENABLED) > 0.5 ? 0.0 : 1.0);
      return true;
    }
#ifdef SUITE_EMBED_PLUS
    if (embed::hasBus() && pointIn(L.busRect, x, y)) {
      cycleParam(shared, P_BUS, 1);
      return true;
    }
#endif
    for (int i = static_cast<int>(L.cells.size()) - 1; i >= 0; --i) {
      const Cell& c = L.cells[static_cast<size_t>(i)];
      if (!cellContains(c, x, y)) {
        continue;
      }
      if (c.kind == Kind::Pill) {
        if (isToggleParam(c.param)) {
          shared.set(c.param, shared.get(c.param) > 0.5 ? 0.0 : 1.0);
        } else {
          cycleParam(shared, c.param, 1);
        }
        return true;
      }
      // Knob and fader: double-click resets to default.
      const auto now = std::chrono::steady_clock::now();
      const bool twice =
          dbl || (lastClickParam_ == c.param &&
                  now - lastClickTime_ < std::chrono::milliseconds(350));
      lastClickParam_ = twice ? 0xffffffffu : c.param;
      lastClickTime_ = now;
      if (twice) {
        shared.set(c.param, kParamSpecs[c.param].def);
        dragParam_ = -1;
        dragCell_ = -1;
        dragFader_ = false;
        return true;
      }
      dragParam_ = static_cast<int>(c.param);
      dragCell_ = i;
      dragFader_ = c.kind == Kind::Fader;
      dragStartY_ = y;
      dragStartValue_ = shared.get(c.param);
      if (dragFader_) {
        shared.set(c.param, faderValueAt(c, y));
      }
      return true;
    }
    return false;
  }

  void updateDrag(Shared& shared, double y) {
    if (dragCell_ < 0 ||
        dragCell_ >= static_cast<int>(cellsLayout_.cells.size())) {
      return;
    }
    const Cell& c = cellsLayout_.cells[static_cast<size_t>(dragCell_)];
    if (dragFader_) {
      shared.set(c.param, faderValueAt(c, y));
      return;
    }
    const ParamSpec& spec = kParamSpecs[c.param];
    const double perPixel =
        spec.stepped ? 1.0 / 18.0 : (spec.max - spec.min) / 200.0;
    const double v = dragStartValue_ + (dragStartY_ - y) * perPixel;
    shared.set(c.param, v);
  }

  bool wheel(Shared& shared, double x, double y, double steps) {
    // In the narrow single-column strip the wheel scrolls the virtual strip
    // everywhere (so a tiny slot is always navigable).  Knobs are dragged.
    // In the wider grid strip the wheel still nudges knobs; outside knobs and
    // over the scrollbar it scrolls.
    if (scrollNeeded() &&
        (cellsLayout_.listMode || x >= scrollTrack().x - 3.0)) {
      const double before = scrollY_;
      const double step = clampRange(viewH_ * 0.20, 24.0, 72.0);
      scrollY_ =
          std::max(0.0, std::min(maxScroll(), scrollY_ - steps * step));
      return scrollY_ != before;
    }
    for (const Cell& c : cellsLayout_.cells) {
      if (c.kind == Kind::Pill || !cellContains(c, x, y)) {
        continue;
      }
      const ParamSpec& spec = kParamSpecs[c.param];
      if (spec.stepped) {
        shared.set(c.param,
                   shared.get(c.param) - (steps > 0.0 ? 1.0 : -1.0));
      } else {
        shared.set(c.param,
                   shared.get(c.param) -
                       steps * (spec.max - spec.min) * 0.01);
      }
      return true;
    }
    // Not over a knob/fader: the wheel scrolls the strip when the slot is
    // shorter than the virtual console strip.
    if (scrollNeeded()) {
      const double before = scrollY_;
      const double step = clampRange(viewH_ * 0.12, 24.0, 64.0);
      scrollY_ =
          std::max(0.0, std::min(maxScroll(), scrollY_ - steps * step));
      return scrollY_ != before;
    }
    return false;
  }

  void cycleParam(Shared& shared, uint32_t param, int dir) {
    if (param == P_GATE_HOLD) {
      static const double steps[] = {0.0, 0.1, 0.2, 0.4, 0.8, 1.0};
      const double v = shared.get(param);
      int idx = 0;
      for (int i = 0; i < 6; ++i) {
        if (std::fabs(v - steps[i]) < 0.05) {
          idx = i;
          break;
        }
      }
      idx = (idx + dir + 6) % 6;
      shared.set(param, steps[idx]);
      return;
    }
    const ParamSpec& spec = kParamSpecs[param];
    const int lo = static_cast<int>(std::lround(spec.min));
    const int hi = static_cast<int>(std::lround(spec.max));
    int cur = std::clamp(
        static_cast<int>(std::lround(shared.get(param))), lo, hi);
    cur += dir;
    if (cur > hi) {
      cur = lo;
    } else if (cur < lo) {
      cur = hi;
    }
    shared.set(param, static_cast<double>(cur));
  }

  static bool pointIn(const embed::Rect& r, double x, double y) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
  }

  embed::Layout cellsLayout_;
  std::string resourceDir_;
  void* ft_ = nullptr;
  void* ftFace_ = nullptr;
  cairo_font_face_t* font_ = nullptr;
  cairo_font_face_t* fallbackFont_ = nullptr;

  int dragParam_ = -1;
  int dragCell_ = -1;
  bool dragFader_ = false;
  double dragStartY_ = 0.0;
  double dragStartValue_ = 0.0;
  uint32_t lastClickParam_ = 0xffffffffu;
  std::chrono::steady_clock::time_point lastClickTime_{};

  double viewW_ = 0.0;
  double viewH_ = 0.0;
  double scrollY_ = 0.0;
  bool scrollDrag_ = false;
  double scrollDragStartY_ = 0.0;
  double scrollDragStartScroll_ = 0.0;

  bool openRequested_ = false;
  bool lastDownValid_ = false;
  std::chrono::steady_clock::time_point lastDownTime_{};
  double lastDownX_ = 0.0;
  double lastDownY_ = 0.0;
  bool cacheValid_ = false;
  std::array<double, P_COUNT> cachedValues_{};
  float grDb_ = 0.0f;
  float gateGrDb_ = 0.0f;
  float inL_ = -120.0f;
  float inR_ = -120.0f;
  float outL_ = -120.0f;
  float outR_ = -120.0f;
  float outPeakHold_ = -120.0f;
  float cachedGrDb_ = 0.0f;
  float cachedGateGrDb_ = 0.0f;
  float cachedInL_ = -120.0f;
  float cachedInR_ = -120.0f;
  float cachedOutL_ = -120.0f;
  float cachedOutR_ = -120.0f;
  float cachedOutPeakHold_ = -120.0f;
};

} // namespace suite
