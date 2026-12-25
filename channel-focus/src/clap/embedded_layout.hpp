// Suite Channel Focus — REAPER TCP/MCP embedded layout
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Geometry-only layout for the mixer-strip view.  Grid (>= 140 px) uses
// three columns per knob row; narrower slots use one large control per row
// with label and live value beside it and a scrollable virtual height.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include "params.hpp"

namespace suite {
namespace embed {

enum class Kind { Knob, Pill, Fader };
constexpr double kListThreshold = 140.0;

struct Cell {
  Kind kind = Kind::Knob;
  uint32_t param = 0;
  const char* label = "";
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
};
struct Section {
  const char* title = "";
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
};
struct Rect {
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
};
struct Layout {
  double width = 0.0, height = 0.0;
  double pad = 0.0, headY = 0.0, headH = 0.0, innerX = 0.0, innerW = 0.0;
  double boxX = 0.0, boxW = 0.0, secHeadH = 0.0, pillH = 0.0, rowGap = 0.0;
  double boxPad = 0.0, knobH = 0.0, faderH = 0.0;
  bool listMode = false;
  Rect powerRect, busRect, meterRect;
  std::vector<Cell> cells;
  std::vector<Section> sections;
};

inline double clampd(double v, double lo, double hi) {
  return std::max(lo, std::min(v, hi));
}

inline bool hasBus() { return true; }

struct RowItem {
  Kind kind;
  uint32_t param;
  const char* label;
};

inline void fillHeader(Layout& L, double W, double H) {
  L.width = W;
  L.pad = clampd(W * 0.035, 3.0, 9.0);
  L.innerX = L.pad;
  L.innerW = std::max(10.0, W - 2.0 * L.pad - 9.0);
  L.headY = L.pad * 0.6;
  L.headH = clampd(H * 0.040, 22.0, 30.0);
  L.powerRect = {L.innerX, L.headY, L.headH, L.headH};
  if (hasBus()) {
    const double bh = clampd(L.headH * 0.58, 14.0, 20.0);
    const double bw = clampd(L.innerW * 0.34, 32.0, 60.0);
    L.busRect = {L.innerX + L.innerW - bw,
                 L.headY + (L.headH - bh) * 0.5, bw, bh};
  }
}

inline void addKnobRow(Layout& L, double cx, double cw, double cellW,
                       double& ry, double rowH, double rowGap,
                       std::initializer_list<RowItem> items) {
  (void)cw;
  int idx = 0;
  for (const RowItem& it : items) {
    const double cellX = cx + idx * cellW;
    if (it.kind == Kind::Pill) {
      const double ph = clampd(rowH * 0.42, 16.0, 24.0);
      const double pw = std::min(cellW * 0.88, 72.0);
      const double px = cellX + (cellW - pw) * 0.5;
      const double py = ry + (rowH - ph) * 0.5 - std::min(4.0, rowH * 0.08);
      L.cells.push_back({Kind::Pill, it.param, it.label, px, py, pw, ph});
    } else {
      L.cells.push_back({Kind::Knob, it.param, it.label, cellX, ry, cellW, rowH});
    }
    ++idx;
  }
  ry += rowH + rowGap;
}

inline void addStrip(Layout& L, double cx, double cw, double W, double& ry,
                     double pillH, double rowGap,
                     std::initializer_list<RowItem> items) {
  const int n = static_cast<int>(items.size());
  const double gap = clampd(W * 0.008, 1.0, 2.0);
  const double pw = (cw - gap * (n - 1)) / n;
  int idx = 0;
  for (const RowItem& it : items) {
    L.cells.push_back({Kind::Pill, it.param, it.label,
                       cx + idx * (pw + gap), ry, pw, pillH});
    ++idx;
  }
  ry += pillH + rowGap;
}

inline Layout buildGridLayout(double W, double viewH) {
  Layout L;
  fillHeader(L, W, viewH);
  L.listMode = false;
  L.knobH = 0.0;

  const double naturalMin = clampd(W * 6.6, 900.0, 1700.0);
  const double H = std::max(viewH, naturalMin);
  L.height = H;

  const double bodyTop = L.headY + L.headH + L.pad * 0.5;
  const double bodyBottom = H - L.pad;
  const double bodyH = std::max(20.0, bodyBottom - bodyTop);
  const double sectionGap = clampd(W * 0.02, 2.0, 4.0);
  L.secHeadH = clampd(W * 0.075, 11.0, 16.0);
  L.pillH = clampd(H * 0.026, 14.0, 20.0);
  L.rowGap = clampd(W * 0.012, 1.0, 2.5);
  L.boxPad = clampd(W * 0.02, 1.0, 3.0);
  L.boxX = L.innerX;
  L.boxW = L.innerW;

  // Four sections: 11 knob rows, 12 pill strips, 19 gaps between rows.
  constexpr int kKnobRows = 11;
  constexpr int kStrips = 12;
  constexpr int kSections = 4;
  constexpr int kRowGaps = 19;
  const double fixed = kStrips * L.pillH + kSections * L.secHeadH +
                       (kSections - 1) * sectionGap +
                       2 * kSections * L.boxPad + kRowGaps * L.rowGap;
  const double minFader = clampd(H * 0.13, 40.0, 130.0);
  double knobH = (bodyH - fixed - minFader) / kKnobRows;
  const double minKnob = std::max(12.0, L.pillH * 0.8);
  if (knobH < minKnob) knobH = minKnob;
  if (knobH > 84.0) knobH = 84.0;
  double faderH = bodyH - fixed - kKnobRows * knobH;
  if (faderH < 24.0) {
    const double available = bodyH - fixed;
    const double shrunk = (available - 24.0) / kKnobRows;
    if (shrunk < knobH) knobH = std::max(6.0, shrunk);
    faderH = bodyH - fixed - kKnobRows * knobH;
    if (faderH < 10.0) faderH = 10.0;
  }
  L.knobH = knobH;
  L.faderH = faderH;

  const double cx = L.boxX + L.boxPad;
  const double cw = L.boxW - 2.0 * L.boxPad;
  const double cellW = cw / 3.0;
  double y = bodyTop;
  auto section = [&](const char* title, double height) {
    Section s;
    s.title = title;
    s.x = L.boxX;
    s.y = y;
    s.w = L.boxW;
    s.h = height;
    L.sections.push_back(s);
    const double rowY = y + L.secHeadH + L.boxPad;
    y += height + sectionGap;
    return rowY;
  };
  auto row = [&](double& ry, std::initializer_list<RowItem> items) {
    addKnobRow(L, cx, cw, cellW, ry, L.knobH, L.rowGap, items);
  };
  auto strip = [&](double& ry, std::initializer_list<RowItem> items) {
    addStrip(L, cx, cw, W, ry, L.pillH, L.rowGap, items);
  };

  // INPUT
  {
    const double h = L.secHeadH + 2 * L.boxPad + L.knobH + L.pillH + L.rowGap;
    double ry = section("INPUT", h);
    row(ry, {{Kind::Knob, P_INPUT, "INPUT"},
             {Kind::Knob, P_COLOR_AMOUNT, "COLOUR"},
             {Kind::Pill, P_POLARITY, "PHASE"}});
    strip(ry, {{Kind::Pill, P_COLOR_MODEL, ""}});
  }
  // DYNAMICS
  {
    const double h = L.secHeadH + 2 * L.boxPad + 4 * L.knobH + 4 * L.pillH +
                     7 * L.rowGap;
    double ry = section("DYNAMICS", h);
    row(ry, {{Kind::Knob, P_COMP_THRESHOLD, "THRESH"},
             {Kind::Knob, P_COMP_RATIO, "RATIO"},
             {Kind::Knob, P_COMP_MAKEUP, "GAIN"}});
    row(ry, {{Kind::Knob, P_COMP_ATTACK, "ATTACK"},
             {Kind::Knob, P_COMP_RELEASE, "RELEASE"},
             {Kind::Pill, P_COMP_FAST, "F.ATK"}});
    strip(ry, {{Kind::Pill, P_COMP_IN, "CMP"},
               {Kind::Pill, P_COMP_AUTO, "AUTO"}});
    row(ry, {{Kind::Knob, P_DEESS_SENS, "SENS"},
             {Kind::Knob, P_DEESS_MIX, "MIX"},
             {Kind::Knob, P_DEESS_FREQ, "FREQ"}});
    strip(ry, {{Kind::Pill, P_DEESS_IN, "DE-ESS"},
               {Kind::Pill, P_DEESS_LISTEN, "LISTEN"}});
    row(ry, {{Kind::Knob, P_GATE_THRESHOLD, "THRESH"},
             {Kind::Knob, P_GATE_RANGE, "RANGE"},
             {Kind::Knob, P_GATE_RELEASE, "RELEASE"}});
    strip(ry, {{Kind::Pill, P_GATE_IN, "GATE"},
               {Kind::Pill, P_GATE_FAST, "F.ATK"},
               {Kind::Pill, P_GATE_MODE, ""}});
    strip(ry, {{Kind::Pill, P_GATE_HOLD, ""}});
  }
  // EQUALISER / FILTERS / PEAK
  {
    const double h = L.secHeadH + 2 * L.boxPad + 6 * L.knobH + 5 * L.pillH +
                     10 * L.rowGap;
    double ry = section("EQUALISER", h);
    row(ry, {{Kind::Knob, P_HPF, "HPF"},
             {Kind::Knob, P_LPF, "LPF"},
             {Kind::Pill, P_ALL_EQ, "ALL"}});
    strip(ry, {{Kind::Pill, P_FILTER_COMP, "F.COMP"},
               {Kind::Pill, P_FILTER_GATE, "F.GATE"},
               {Kind::Pill, P_HPF_X3, "HPF x3"},
               {Kind::Pill, P_LPF_DIV3, "LPF /3"}});
    strip(ry, {{Kind::Pill, P_EQ_IN, "EQ IN"},
               {Kind::Pill, P_DYN_POST, "POST"}});
    row(ry, {{Kind::Knob, P_HF_GAIN, "HF"},
             {Kind::Knob, P_HF_FREQ, "FREQ"},
             {Kind::Pill, P_HF_IN, "HF IN"}});
    row(ry, {{Kind::Knob, P_HM_GAIN, "HMF"},
             {Kind::Knob, P_HM_FREQ, "FREQ"},
             {Kind::Knob, P_HM_Q, "Q"}});
    strip(ry, {{Kind::Pill, P_HM_IN, "BAND IN"},
               {Kind::Pill, P_HM_X3, "x3"}});
    row(ry, {{Kind::Knob, P_LM_GAIN, "LMF"},
             {Kind::Knob, P_LM_FREQ, "FREQ"},
             {Kind::Knob, P_LM_Q, "Q"}});
    strip(ry, {{Kind::Pill, P_LM_IN, "BAND IN"},
               {Kind::Pill, P_LM_X3, "x3"}});
    row(ry, {{Kind::Knob, P_LF_GAIN, "LF"},
             {Kind::Knob, P_LF_FREQ, "FREQ"},
             {Kind::Pill, P_LF_IN, "LF IN"}});
    row(ry, {{Kind::Knob, P_PEAK_GAIN, "PEAK"},
             {Kind::Knob, P_PEAK_FREQ, "FREQ"},
             {Kind::Pill, P_PEAK_IN, "PEAK IN"}});
    strip(ry, {{Kind::Pill, P_PEAK_X10, "x10"}});
  }
  // OUTPUT
  {
    const double h = L.secHeadH + 2 * L.boxPad + L.faderH + 2 * L.pillH +
                     L.rowGap;
    double ry = section("OUTPUT", h);
    const double faderW = cw * 0.50;
    L.cells.push_back(
        {Kind::Fader, P_OUTPUT, "OUTPUT", cx, ry, faderW, L.faderH});
    const double mg = clampd(W * 0.01, 1.0, 3.0);
    L.meterRect = {cx + faderW + mg, ry, cw - faderW - mg, L.faderH};
    ry += L.faderH + L.rowGap;
    strip(ry, {{Kind::Pill, P_LIMITER_ON, "LIMIT"},
               {Kind::Pill, P_OVERSAMPLE, ""}});
    strip(ry, {{Kind::Pill, P_OUTPUT_MUTE, "MUTE"},
               {Kind::Pill, P_THD, "THD"}});
  }
  return L;
}

inline Layout buildListLayout(double W, double viewH) {
  Layout L;
  fillHeader(L, W, viewH);
  L.listMode = true;

  const double pad = L.pad;
  const double boxX = L.innerX;
  const double boxW = L.innerW;
  const double boxPad = clampd(W * 0.02, 1.0, 3.0);
  const double secHeadH = 12.0;
  const double rowGap = clampd(W * 0.015, 1.0, 2.0);
  const double sectionGap = clampd(W * 0.03, 2.0, 4.0);
  const double pillH = clampd(W * 0.24, 18.0, 24.0);
  const double baseRowH = clampd(W * 0.42, 28.0, 40.0);
  const double faderMin = clampd(W * 1.15, 72.0, 120.0);
  const double bodyTop = L.headY + L.headH + pad * 0.5;
  // 27 knob rows, 15 pill strips, 4 sections => 38 inter-row gaps.
  const double fixed = 4.0 * secHeadH + 8.0 * boxPad +
                       3.0 * sectionGap + 38.0 * rowGap;
  const double baseNatural = bodyTop + fixed + 27.0 * baseRowH +
                             15.0 * pillH + faderMin + pad;
  const double H = std::max(viewH, baseNatural);
  const double extra = H - baseNatural;
  double rowH = std::min(baseRowH + std::min(extra / 27.0,
                                             std::max(0.0, 46.0 - baseRowH)),
                         46.0);
  const double usedByRows = 27.0 * (rowH - baseRowH);
  const double faderH = faderMin + std::max(0.0, extra - usedByRows);

  L.height = H;
  L.boxX = boxX;
  L.boxW = boxW;
  L.secHeadH = secHeadH;
  L.pillH = pillH;
  L.rowGap = rowGap;
  L.boxPad = boxPad;
  L.knobH = rowH;
  L.faderH = faderH;

  const double cx = boxX + boxPad;
  const double cw = boxW - 2.0 * boxPad;
  const double cellW = cw;
  double y = bodyTop;
  auto section = [&](const char* title, double height) {
    Section s;
    s.title = title;
    s.x = boxX;
    s.y = y;
    s.w = boxW;
    s.h = height;
    L.sections.push_back(s);
    const double rowY = y + secHeadH + boxPad;
    y += height + sectionGap;
    return rowY;
  };
  auto oneKnob = [&](double& ry, uint32_t param, const char* label) {
    addKnobRow(L, cx, cw, cellW, ry, rowH, rowGap,
               {{Kind::Knob, param, label}});
  };
  auto pills = [&](double& ry, std::initializer_list<RowItem> items) {
    addStrip(L, cx, cw, W, ry, pillH, rowGap, items);
  };

  // INPUT: 2 knobs, 1 strip.
  {
    const double h = secHeadH + 2 * boxPad + 2 * rowH + pillH + 2 * rowGap;
    double ry = section("INPUT", h);
    oneKnob(ry, P_INPUT, "INPUT");
    oneKnob(ry, P_COLOR_AMOUNT, "COLOUR");
    pills(ry, {{Kind::Pill, P_POLARITY, "PHASE"},
               {Kind::Pill, P_COLOR_MODEL, ""}});
  }
  // DYNAMICS: 11 knobs, 4 strips.
  {
    const double h = secHeadH + 2 * boxPad + 11 * rowH + 4 * pillH +
                     14 * rowGap;
    double ry = section("DYNAMICS", h);
    oneKnob(ry, P_COMP_THRESHOLD, "THRESH");
    oneKnob(ry, P_COMP_RATIO, "RATIO");
    oneKnob(ry, P_COMP_MAKEUP, "GAIN");
    oneKnob(ry, P_COMP_ATTACK, "ATTACK");
    oneKnob(ry, P_COMP_RELEASE, "RELEASE");
    pills(ry, {{Kind::Pill, P_COMP_IN, "CMP"},
               {Kind::Pill, P_COMP_AUTO, "AUTO"},
               {Kind::Pill, P_COMP_FAST, "F.ATK"}});
    oneKnob(ry, P_DEESS_SENS, "SENS");
    oneKnob(ry, P_DEESS_MIX, "MIX");
    oneKnob(ry, P_DEESS_FREQ, "FREQ");
    pills(ry, {{Kind::Pill, P_DEESS_IN, "DE-ESS"},
               {Kind::Pill, P_DEESS_LISTEN, "LISTEN"}});
    oneKnob(ry, P_GATE_THRESHOLD, "THRESH");
    oneKnob(ry, P_GATE_RANGE, "RANGE");
    oneKnob(ry, P_GATE_RELEASE, "RELEASE");
    pills(ry, {{Kind::Pill, P_GATE_IN, "GATE"},
               {Kind::Pill, P_GATE_FAST, "F.ATK"},
               {Kind::Pill, P_GATE_MODE, ""}});
    pills(ry, {{Kind::Pill, P_GATE_HOLD, ""}});
  }
  // EQUALISER: 14 knobs, 8 strips.
  {
    const double h = secHeadH + 2 * boxPad + 14 * rowH + 8 * pillH +
                     21 * rowGap;
    double ry = section("EQUALISER", h);
    oneKnob(ry, P_HPF, "HPF");
    oneKnob(ry, P_LPF, "LPF");
    pills(ry, {{Kind::Pill, P_HPF_X3, "HPF x3"},
               {Kind::Pill, P_LPF_DIV3, "LPF /3"}});
    pills(ry, {{Kind::Pill, P_FILTER_COMP, "F.COMP"},
               {Kind::Pill, P_FILTER_GATE, "F.GATE"}});
    pills(ry, {{Kind::Pill, P_EQ_IN, "EQ IN"},
               {Kind::Pill, P_DYN_POST, "POST"},
               {Kind::Pill, P_ALL_EQ, "ALL"}});
    oneKnob(ry, P_HF_GAIN, "HF");
    oneKnob(ry, P_HF_FREQ, "FREQ");
    pills(ry, {{Kind::Pill, P_HF_IN, "BAND IN"}});
    oneKnob(ry, P_HM_GAIN, "HMF");
    oneKnob(ry, P_HM_FREQ, "FREQ");
    oneKnob(ry, P_HM_Q, "Q");
    pills(ry, {{Kind::Pill, P_HM_IN, "BAND IN"},
               {Kind::Pill, P_HM_X3, "x3"}});
    oneKnob(ry, P_LM_GAIN, "LMF");
    oneKnob(ry, P_LM_FREQ, "FREQ");
    oneKnob(ry, P_LM_Q, "Q");
    pills(ry, {{Kind::Pill, P_LM_IN, "BAND IN"},
               {Kind::Pill, P_LM_X3, "x3"}});
    oneKnob(ry, P_LF_GAIN, "LF");
    oneKnob(ry, P_LF_FREQ, "FREQ");
    pills(ry, {{Kind::Pill, P_LF_IN, "BAND IN"}});
    oneKnob(ry, P_PEAK_GAIN, "PEAK");
    oneKnob(ry, P_PEAK_FREQ, "FREQ");
    pills(ry, {{Kind::Pill, P_PEAK_IN, "PEAK IN"},
               {Kind::Pill, P_PEAK_X10, "x10"}});
  }
  // OUTPUT: fader, 2 strips.
  {
    const double h = secHeadH + 2 * boxPad + faderH + 2 * pillH + rowGap;
    double ry = section("OUTPUT", h);
    const double faderW = cw * 0.62;
    L.cells.push_back(
        {Kind::Fader, P_OUTPUT, "OUTPUT", cx, ry, faderW, faderH});
    const double mg = clampd(W * 0.015, 1.0, 3.0);
    L.meterRect = {cx + faderW + mg, ry, cw - faderW - mg, faderH};
    ry += faderH + rowGap;
    pills(ry, {{Kind::Pill, P_LIMITER_ON, "LIMIT"},
               {Kind::Pill, P_OVERSAMPLE, ""}});
    pills(ry, {{Kind::Pill, P_OUTPUT_MUTE, "MUTE"},
               {Kind::Pill, P_THD, "THD"}});
  }
  return L;
}

inline Layout buildLayout(double W, double viewH) {
  if (W < kListThreshold) return buildListLayout(W, viewH);
  return buildGridLayout(W, viewH);
}

inline bool scrollable(const Layout& L, double viewH) {
  return L.height > viewH + 0.5;
}

} // namespace embed
} // namespace suite
