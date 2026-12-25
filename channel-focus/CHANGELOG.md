# Changelog

## 0.1.0 — 2026-12-25

- Spaced the Focus knob captions away from their tick rings and cleaned up the
  equaliser's grey L-shaped backdrop so the HF/LF half and bottom switch strip
  share one unbroken panel. Embedded MCP labels were shortened to fit their
  cells (`COMP`, `GATE`, `POST`, `ALL`, `F.COMP`, `F.GATE`).
- Redesigned the editor as a Focusrite-console-style 1000×680 strip instead of
  an SSL-style faceplate: blue-slate compressor/filter/equaliser modules,
  light-grey gate and EQ-half panels, round LED switches in red, green, amber
  and cyan, warm yellow knobs, silver frequency/Peak knobs, a dark GR and
  output meter bay and a grey fader bay. The embedded MCP strip uses the same
  blue-slate, yellow-knob, LED-pill language.
- Replaced the Dusk 4K EQ core with a new original Focusrite-console-style
  equaliser built from RBJ biquads and `hdsp::Oversampler`: HPF x3 and LPF /3
  range switches, LF/HF shelves with optional bells, LMF/HMF peaking bands
  with Band In and x3 switches, All EQ, EQ Post, and a separate 60–600 Hz
  (x10 600–6000 Hz) Peak filter. The plug-in no longer depends on the Dusk 4K
  sources or attribution.
- New **Suite Channel Focus** channel strip: console-style Focus layout in the
  Suite slate-blue faceplate, with yellow compressor/de-esser knobs, green
  gate, colour-coded four-band EQ and a vertical output fader.
- Compressor now has continuous ratio, attack and release plus fast attack and
  auto makeup. Added a split-band de-esser with sensitivity, mix, frequency
  and listen controls.
- HPF/LPF can route ahead of dynamics (`FILT COMP` / `FILT GATE`); added THD
  drive, output mute and EQ post routing.
- Integrates with Suite Control through peer protocol v6 as a strip: BUS
  selector, remote parameter mirroring, CAPTURE and saved state. Parameter
  indices 0–38 retain the Suite Channel strip contract; Focus additions are
  appended after index 38.
- REAPER embedded TCP/MCP UI (`cockos.reaper_embedui`): tall auto-filling
  strip, single-column scrollable list at mixer width, compact grid at 140 px+,
  scrollbar, drag/wheel editing, GR and output meters, and double-click to open
  the full editor in a floating window.
- Ships in the Suite LV2 bundle (`suite.lv2`) and as `SuiteChannelFocus.clap`.

