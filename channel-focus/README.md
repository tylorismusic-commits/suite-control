# Suite Channel Focus

**Version 0.1.0** · Suite Control edition · GPL-3.0-or-later · CLAP + LV2 · Linux

Suite Channel Focus is a console-style channel strip for the Suite bundle,
inspired by the classic Focusrite Studio Console channel (ISA 110 / ISA 130)
and laid out in the same control language as Suite Channel Plus. It combines:

- input trim, polarity, five Patina colour voicings and optional THD drive;
- a continuous threshold / ratio / attack / release compressor with auto
  makeup and fast attack;
- a split-band de-esser with sensitivity, mix, frequency and listen;
- an expander / gate / ducker with hold and external sidechain keying;
- HPF / LPF filters with routing into the dynamics path;
- an original Focusrite-console-style equaliser: LF/HF shelves (optional bell),
  LMF/HMF peaking bands with per-band In and x3 frequency switches, All EQ,
  HPF/LPF with x3 / /3 range switches, and a separate 60–600 Hz Peak filter
  with x10 range;
- a vertical output fader with mute, safety limiter and oversampling;
- factory and user presets with save, rename, duplicate, delete, export and
  drag-drop import;
- the same Suite Control peer integration and REAPER MCP/TCP embedded strip
  as Suite Channel Plus.

The 1000×680 editor opens at 1.0× on a 1080p display and scales on smaller
screens. Its visual layout follows the Focusrite console strip rather than the
SSL-style Suite channel: blue-slate compressor/filter/equaliser modules, a
light-grey gate module and EQ half, round red/green/amber LED switches, warm
yellow knobs, silver frequency/Peak knobs, a dark GR meter bay and a grey
output fader bay. Preset, A/B, voicing and BUS controls sit in the slim header.
It is an independent design and is not affiliated with or endorsed by
Focusrite, Brainworx or any hardware manufacturer.

![Suite Channel Focus](docs/suite-channel-focus.png)

## Signal flow

```
Input trim / phase → Colour → [HPF/LPF pre-dynamics] → Gate → Compressor →
De-Esser → THD → [HPF/LPF] → 4-band EQ → Output mute / fader / limiter
```

`EQ POST` moves the dynamics block after the equaliser. `FILT COMP` and
`FILT GATE` route the HPF/LPF ahead of the dynamics path.

The Focus EQ is a new four-band design built from RBJ biquads with its own
switchable 2×/4× oversampling; no Dusk 4K EQ code is used by this plug-in. The
colour stage uses ADAA and the dynamics are linear gain, so the only reported
latency is the EQ oversampler.

## Controls

### Input / Colour

- **Input**: ±18 dB trim.
- **Colour Amount**: one knob for the selected Patina colour model, level
  neutral by auto-gain.
- Colour tabs: **Valve**, **Console**, **Bus**, **Tape**, **Transformer**.
- **PHASE**: polarity invert.
- **THD**: extra transformer-style harmonic drive.

### Compressor

- **COMP IN**: compressor bypass.
- **THRESH**: +10…−20 dB.
- **RATIO**: 1.2:1…20:1 continuous.
- **GAIN**: ±9 dB makeup.
- **ATTACK**: 0.2…50 ms; **RELEASE**: 40 ms…1.5 s.
- **FAST**: instant attack.
- **AUTO**: slow average gain-reduction makeup.
- The engine keeps the VCA and FET gain-cell voicings; the default VCA path is
  used on the Focus surface.

### De-Esser

- **DE-ESS**: bypass.
- **SENS**: 0–100% sensitivity (detector threshold).
- **MIX**: dry/wet blend of the reduced high band.
- **FREQ**: 2.5–12 kHz split point.
- **LISTEN**: monitor the high band after reduction.

### Gate / Expander

- **GATE IN**, **GATE / EXP / DUCK** mode, **F.ATK**, **THRESH** −30…+10 dB,
  **RANGE** 0–40 dB, **RELEASE** 0.1–4 s and **HOLD** 0–500 ms.
- A patched sidechain keys the detector; a silent unpatched sidechain buffer
  is ignored.

### Filters and EQ

The equaliser follows the Focusrite console workflow rather than the Dusk 4K
core:

- **HPF**: out, 16–350 Hz; **HPF x3** moves the range to 48 Hz–1.05 kHz.
- **LPF**: out, 3–15.2 kHz; **LPF /3** moves the range to 1–5.07 kHz.
- **FILT COMP / FILT GATE**: route HPF/LPF ahead of the dynamics block.
- **LF**: ±15 dB, 30–450 Hz shelving (optional bell via the stored LF Bell
  compatibility control).
- **LMF**: ±15 dB, 40–400 Hz peaking, Q 0.5–3.0; **Band In** bypasses the
  band; **x3** moves the range to 120 Hz–1.2 kHz.
- **HMF**: ±15 dB, 600 Hz–6 kHz peaking, Q 0.5–3.0; **Band In** bypasses the
  band; **x3** moves the range to 1.8–18 kHz.
- **HF**: ±15 dB, 1.5–16 kHz shelving (optional bell compatibility control).
- **PEAK FILTER**: separate ±15 dB peaking filter at 60–600 Hz, fixed Q;
  **PEAK IN** switches it in and **x10** moves the range to 600–6000 Hz.
- **ALL EQ**: master bypass for the four main bands.
- **EQ IN**: constant-latency wet/dry crossfade.
- **EQ POST**: dynamics after EQ.
- The stored EQ Slope parameter offers ISA (steeper shelves) and Wide voicing.

### Output / metering

- **Output fader**: Off to +12 dB, with 0 dB about 3/4 of the way up.
- **MUTE**: output hard mute.
- **LIMIT**: −0.2 dBFS safety ceiling (on by default).
- **OS**: Off / 2× / 4× oversampling on the Focus EQ.
- Live **COMP** and **GATE** GR meters, stereo output peak meter.
- A/B compare, COPY/PASTE, right-click typed value entry and double-click
  reset work as on the other Suite Channel strips.

## REAPER embedded mixer UI

In REAPER, right-click Suite Channel Focus in the FX list (or its title bar)
and choose **Show embedded UI in MCP** (or **Show embedded UI in TCP**). The
strip requests a tall slot and fills the available height. At mixer width it
uses a single-column scrollable list with large knobs, live values, selector
pills and a visible scrollbar; at 140 px and wider it switches to the compact
three-column grid. Sections stay in signal order: INPUT, DYNAMICS, EQUALISER,
OUTPUT. Drag knobs or the output fader, use the mouse wheel to scroll (or
adjust a knob in the grid), and double-click anywhere to open the full editor
in a floating window. The header carries power and the Suite Control BUS
selector.

## Presets

Factory banks cover vocals, drums, bass, guitars, mix bus and utility, plus a
user bank with save, rename, duplicate, delete, export and drag-drop import.
Oversampling and power stay global.

## Suite Control integration

The **BUS** header selector assigns this instance to a Suite Control bucket
(Off / A–H). Suite Control on the folder track lists every registered strip on
the selected bucket and mirrors the shared controls both ways. `CAPTURE`
assigns unassigned strips to the current bucket. The peer link uses the same
per-host-process shared-memory registry as Suite Channel Plus, so no
configuration is needed. Parameter indices 0–38 match the Suite Control strip
contract; the Focus-only controls are appended after those.

## Build

Requirements: Linux, C++17, CMake ≥ 3.16, `lv2`, `cairo`, `freetype2`, `x11`.
Inside the Suite Control checkout:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
./install.sh build
```

This builds `build/clap/SuiteChannelFocus.clap` and the shared
`build/lv2/suite.lv2` bundle alongside Suite Control and Suite Channel Plus.
The standalone build in this folder produces
`~/.lv2/suite-channel-focus.lv2` and `~/.clap/SuiteChannelFocus.clap`.

## URI stability

The LV2 URI is
`https://github.com/tylorismusic-commits/suite-channel-focus`. It is part of
saved sessions and must not change.

## Licence

GPL-3.0-or-later. See `LICENSE` and `THIRD_PARTY_NOTICES.md`.
