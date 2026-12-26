<div class="cover">
  <div class="cover-kicker">SUITE · LINUX AUDIO PLUGINS</div>
  <h1 class="cover-title">Suite Control</h1>
  <div class="cover-sub">and Suite Channel Plus</div>
  <p class="cover-tag">The bus processor and remote surface for your mix.</p>
  <img class="cover-art" src="manual-images/overview.png" alt="Suite Control MIX page">
  <div class="cover-meta">
    User Manual · Suite 0.11.0 · Suite Channel Plus 0.3.0<br>
    CLAP + LV2 · Linux x86_64 · GPL-3.0-or-later
  </div>
</div>

<div class="toc-title">Contents</div>

[TOC]

<div class="pagebreak"></div>

# Before you start

This manual covers **Suite Control** and its companion channel strip, **Suite Channel Plus**. They are designed to be used together, but each one also works on its own.

You do not need to read this manual from cover to cover. If you want to get sound moving immediately, read **The five-minute setup** and come back later. If something is not behaving, the **Troubleshooting** chapter at the end is the fastest place to look.

<div class="callout">
<strong>The one idea to remember:</strong> your DAW already sums the folder. Suite Control sits on that summed bus and shapes it. The A–H buttons are <em>control groups</em> for Suite Channel Plus strips, not audio buses. Suite Control never processes the individual channel audio.
</div>

## What is in the box

- **Suite Control** — a CLAP/LV2 mix-bus processor with an SSL-style VCA compressor, the Dusk 4K four-band bus EQ, console summing colour, input/output trim and an optional limiter. It also provides eight remote strips for Suite Channel Plus.
- **Suite Channel Plus** — a vertical channel strip with five colour voicings, an expander/gate, VCA and 76-style compression, a four-band EQ with filters, output fader, limiter and presets.
- **Optional Suite inserts** — Comp Suite, Space Suite and Common Sense EQ. They are separate plug-ins; when they are running in the same host process, Suite Control gives you remote pages for them.

## A note on the screenshots

Every screenshot in this manual was taken from the Linux build on a real REAPER session. The colours and fonts may look slightly different in another host, but the controls and layout are the same. The main window uses a dark charcoal theme with a mint accent; the accent is used for “on” states and the currently selected view.

<div class="pagebreak"></div>

# 1. What Suite Control is — and is not

Suite Control has two personalities.

## 1.1 The mix-bus processor

Place Suite Control on a folder track, group track or bus. Its job is to make the summed audio sound finished. The signal path is deliberately short and console-like:

```text
input trim
   → bus compressor
   → four-band bus EQ
   → summing colour
   → output trim
   → optional limiter
```

Each stage can be bypassed. At the default settings the compressor and EQ are on, the limiter is off, and the summing colour is at 35 percent.

## 1.2 The remote surface

Suite Control can also mirror Suite Channel Plus instances, eight at a time. The strips show the channel's input, compressor threshold and makeup, compressor and EQ on/off states, and output level. Changes made on either side travel both ways.

The A–H buttons let you keep groups of channels together:

- **A** might be drums.
- **B** might be guitars.
- **C** might be vocals.
- **D** might be the rest of the mix.

Those letters are not audio routing. They are simply a way to say “show me these channels now.” The host still does all of the audio summing.

<div class="callout">
<strong>Why this matters:</strong> if you put Suite Control on a folder and expect it to sum the children, it will not. Put it <em>after</em> the folder's own summing, on the folder track itself. The folder track already receives the summed children from the host.
</div>

## 1.3 What Suite Control does not do

- It is not a summing mixer and has no per-channel audio inputs.
- It does not host or process the insert plug-ins. Comp Suite, Space Suite and Common Sense EQ run as normal plug-ins in your host; Suite Control gives you a remote page for them.
- It does not replace your host's mute, solo or automation. Its MUTE and SOLO buttons are convenience controls that move the Channel Plus output fader (see section 6.5).
- It has no internal undo. Use the host's undo history.



# 2. Install and first run

## 2.1 Install

From the Suite Control folder:

```sh
./install.sh
```

This installs:

- `~/.lv2/suite.lv2` — both plug-ins, one manifest, shared resources.
- `~/.clap/SuiteControl.clap` and its resources.
- `~/.clap/SuiteChannelPlus.clap` and its resources.

To remove them again:

```sh
./uninstall.sh
```

You can override the destinations with the `LV2_DIR` and `CLAP_DIR` environment variables.

## 2.2 Put the pieces in the right place

1. Add **Suite Channel Plus** as an insert on each channel you want to control. It can go anywhere in the channel's FX chain, but most people put it near the end, after the channel's own processing.
2. Add **Suite Control** as an insert on the folder, group or bus track that already carries the summed audio.
3. Open Suite Control. You should see a strip for each Channel Plus instance that is running in the same host process.

If you see `NO CHANNELS ON BUS A`, the strips are either on a different bus or not registered. Press the **A** tab, then **CAPTURE** to assign every running Channel Plus instance to bus A. If that still does nothing, see section 14.2.

## 2.3 Rescan or restart

After installing or updating, restart the host or run its plug-in rescan. CLAP and LV2 hosts keep their own plug-in caches. Suite Control and Suite Channel Plus must both be loaded in the **same host process** for the remote strips to appear. If your host sandboxes plug-ins into separate processes, the strips cannot see each other; Suite Control will still work as a bus processor.

## 2.4 A quick sanity check

- Load a drum loop or a full mix on the folder.
- Open Suite Control and confirm that the MIX BUS meters move.
- Turn the **SUM** knob from 0 to 35 percent. You should hear the low end tighten and the midrange thicken slightly. At 0 the stage is bit-exact dry.
- Move the **THRESH** knob until the **GR** meter shows 1–3 dB on peaks. That is the compressor working.



# 3. The five-minute setup

Here is the shortest path to a working mix.

<div class="callout">
<strong>Step 1 — channels.</strong> Put Suite Channel Plus on each track you want to control (drums, bass, guitars, vocals). Leave its <strong>BUS</strong> pill at <strong>A</strong>, or choose B–H if you want separate groups.
</div>

<div class="callout">
<strong>Step 2 — folder.</strong> Put Suite Control on the folder or group track. This track must already be receiving the summed children.
</div>

<div class="callout">
<strong>Step 3 — assign.</strong> In Suite Control, click the <strong>A</strong> tab. If the strips are empty, click <strong>CAPTURE</strong>. It writes bus A to every Channel Plus instance it can see.
</div>

<div class="callout">
<strong>Step 4 — balance.</strong> Stay on <strong>MIX</strong>. Use the <strong>INPUT</strong> and <strong>OUTPUT</strong> knobs on each strip to balance the channels, and the <strong>MIX BUS</strong> compressor to glue them together.
</div>

<div class="callout">
<strong>Step 5 — polish.</strong> Use <strong>EQ</strong> for broad tone, <strong>SUM</strong> for console colour, and the <strong>OUT</strong> view to add insert pages. Keep the limiter off until you actually need it.
</div>

## 3.1 The signal flow, in one picture

```text
Your tracks
  ├── Suite Channel Plus A ─┐
  ├── Suite Channel Plus A ─┤   (the host sums these)
  └── Suite Channel Plus A ─┘
                              │
                              ▼
                    Folder / group track
                              │
                    ┌─────────▼─────────┐
                    │   Suite Control   │
                    │ In → Comp → EQ    │
                    │ → Sum → Out → Lim │
                    └─────────┬─────────┘
                              ▼
                         Master out
```

And inside Suite Channel Plus:

```text
Input → Polarity → Colour → Gate → Compressor
      → HPF/LPF → EQ → Output fader → Limiter
```

The **POST EQ** switch moves the gate and compressor after the EQ block. Use it when you want the compressor to react to the EQ'd signal rather than the raw one.



# 4. A tour of the Suite Control window

<figure>
<img src="manual-images/overview.png" alt="Suite Control main window">
<figcaption>The Suite Control MIX page with three Suite Channel Plus strips and the MIX BUS strip on the right.</figcaption>
</figure>

## 4.1 The header

Across the top you will find:

- **A–H and ALL** — choose which control group is visible. **ALL** shows every registered strip.
- **CAPTURE** — assign the current bus to every running Channel Plus instance. It does nothing on **ALL**; choose a letter first.
- **‹ ›** — scroll the eight-wide strip bank when there are more than eight channels. The status text reads `SHOWING 1-8 OF N`.
- The status line on the right — shows the visible range, the current bank, and `OSC ONLINE` or `OSC OFFLINE`.

## 4.2 The view row

Six buttons choose what each strip shows:

| View | What it is for |
|---|---|
| **MIX** | The default. Input, compressor threshold, makeup and output, plus COMP/EQ on/off. |
| **INPUT** | Input trim, colour amount, HPF/LPF, polarity and power. |
| **EQ** | The four band gains plus EQ IN, Brown/Black and bell switches. |
| **DYN** | Compressor and gate controls at a glance. |
| **OUT** | Four insert cells and the long output fader. |
| **OSC** | The host-track remote view (chapter 9). |

## 4.3 The strips

Each strip has:

- **REN** — rename the strip. Names are limited to eight typed characters. The stored name can be longer, but the strip shows eight.
- The **name button** — click it to open the full channel detail page (chapter 7).
- **MUTE** and **SOLO** — convenience controls, not host mute/solo. See section 6.5.
- **IN / OUT / GR** meters on most views. The OUT view shows the insert cells and a single vertical OUT meter.

The strip order follows the order in which the Channel Plus instances registered. The console bank arrows scroll the strip bank; they do not change the audio routing.

## 4.4 The MIX BUS strip

The right-hand column is always the bus processor, even when you are looking at a channel detail page. It contains the compressor, EQ, summing and output sections described in chapter 6.

## 4.5 The transport row

Along the bottom:

- Go to start, play, stop, record, go to end.
- **LOOP** toggles the host's loop.
- The time display follows the host.
- The **OSC** button opens the OSC settings sheet.
- The chevron collapses the transport row into a small **OSC** chip.

Buttons flash green when pressed. Play stays green while the host is playing, record turns red while recording, and loop stays green while looping.



# 5. The six strip views

## 5.1 MIX

<figure>
<img src="manual-images/overview.png" alt="MIX view">
<figcaption>MIX view: the everyday balance page.</figcaption>
</figure>

| Control | What it does |
|---|---|
| **INPUT** | Input trim for the Channel Plus strip, ±18 dB. |
| **COMP** | Compressor threshold, +10 to −20 dB. |
| **MAKEUP** | Compressor makeup gain, ±9 dB. |
| **OUTPUT** | Channel output level. |
| **COMP** pill | Compressor on/off. |
| **EQ** pill | EQ on/off. |

**GR** shows compressor gain reduction. **IN** and **OUT** show peak levels.

## 5.2 INPUT

<figure>
<img src="manual-images/input.png" alt="INPUT view">
<figcaption>INPUT view: trim, colour, filters and polarity.</figcaption>
</figure>

| Control | What it does |
|---|---|
| **INPUT** | Input trim, ±18 dB. |
| **COLOUR** | Amount of the selected colour voicing, 0–10. |
| **HPF / LPF** | Filters. The knob reads `OUT` when the filter is off. |
| **POWER** | Channel Plus master bypass. |
| **POL** | Polarity invert. |
| **COLOUR pill** | Cycles the voicing: VALVE, CONSOLE, BUS, TAPE, XFMR. |

The colour models are the same five as on the Channel Plus strip. **CONSOLE** is a good default for drums and mix bus work; **VALVE** is warmer and thicker; **TAPE** adds a gentle high-frequency softening; **XFMR** is the most coloured.

## 5.3 EQ

<figure>
<img src="manual-images/eq.png" alt="EQ view">
<figcaption>EQ view: four bands, Brown or Black, with bell switches.</figcaption>
</figure>

| Control | What it does |
|---|---|
| **LF / LMF / HMF / HF** | Band gains, ±15 dB. |
| **EQ IN** | EQ on/off. |
| **BROWN / BLACK** | Voicing. Brown is warmer and rounder; Black is more open and forward. |
| **LF BELL / HF BELL** | Switches the low and high shelves into bell curves. |

The frequencies and Q values are host parameters. The panel gives you the four gains and the broad character; automation or the host's generic parameter view gives you the rest.

## 5.4 DYN

<figure>
<img src="manual-images/dynamics.png" alt="DYN view">
<figcaption>DYN view: compressor and gate in one place.</figcaption>
</figure>

| Control | What it does |
|---|---|
| **THRESH** | Compressor threshold. |
| **MAKEUP** | Compressor makeup. |
| **GATE THR** | Gate/expander threshold. |
| **GATE REL** | Gate release. |
| **COMP** | Compressor on/off. |
| **AUTO** | Auto makeup. (This is not auto-release.) |
| **GATE** | Gate on/off. |
| **F.ATK** | Fast gate attack. |

The gate is the Channel Plus expander/gate. It is useful for tightening drums and noisy guitar amps. If you do not need it, leave **GATE** off.

## 5.5 OUT

<figure>
<img src="manual-images/output.png" alt="OUT view">
<figcaption>OUT view: four insert cells and the output fader.</figcaption>
</figure>

| Control | What it does |
|---|---|
| Insert cells | Four slots. An empty cell shows `+` and opens the insert picker. A linked cell shows a dot and a short name (COMP, SPAC, CSEQ). |
| **OUTPUT** | Long output fader. |
| **LIMIT** | Channel Plus safety limiter. |
| **OS** | Oversampling: `OFF`, `2X`, `4X`. |

Clicking a linked insert cell toggles its bypass. Clicking an empty cell opens **ADD INSERT**. Chapter 8 explains the insert workflow.

## 5.6 OSC

<figure>
<img src="manual-images/osc.png" alt="OSC view">
<figcaption>OSC view: the host's tracks as a remote surface.</figcaption>
</figure>

The OSC view replaces the Channel Plus strips with the host's tracks. Each strip has a pan knob, a non-motorised volume fader, a stereo meter, **MUTE**, **SOLO**, **REC** and **SEL**. The header shows the bank number and online status. See chapter 9 for setup.



# 6. The MIX BUS strip

The right-hand column is where Suite Control earns its keep. It is the same on every strip view.

## 6.1 Compressor

| Control | Range | Notes |
|---|---|---|
| **THRESH** | +10 to −20 dB | Lower threshold means more compression. |
| **RATIO** | 2:1, 4:1, 10:1 | Stepped. |
| **MIX** | 0–100% | Parallel compression. 100% is fully compressed. |
| **ATTACK** | 0.1–30 ms | Faster attacks catch transients; slower attacks let them through. |
| **RELEASE** | 100–1200 ms | Ignored when auto release is active. |
| **COMP** | On/off | |

The bus compressor is a feed-forward VCA design with a 90 Hz sidechain high-pass, a soft knee and a fixed auto-release option (host parameter). The default release in the current build is around 600 ms, which is a good general-purpose setting.

**A good starting point:** 2:1, threshold around −12 dB, attack 10 ms, release auto or 600 ms, mix 100%. Aim for 1–3 dB of gain reduction on the loudest choruses. If the mix starts to feel small, reduce the mix to 50–70% and let the dry signal back in.

## 6.2 Equaliser

| Control | Range | Notes |
|---|---|---|
| **EQ** | On/off | |
| **TYPE** | Brown / Black | Brown is warmer; Black is more open. |
| **LF** | ±15 dB | Low shelf or bell. |
| **LMF** | ±15 dB | Low-mid bell. |
| **HMF** | ±15 dB | High-mid bell. |
| **HF** | ±15 dB | High shelf or bell. |

The bus EQ is the Dusk 4K core. It is musical and broad. Small moves go a long way: ±1–2 dB is usually enough on a full mix. The panel exposes gain; frequency and Q are available as host parameters.

## 6.3 Summing

**SUM** controls the console colour stage:

- At **0%** the stage is bit-exact dry.
- As you turn it up, Suite Control adds a 20 Hz high-pass, a gentle 90 Hz low shelf, asymmetric transformer-style saturation, a little inter-channel crosstalk, a low noise floor and soft clipping.
- The stage is level-compensated, so turning it up should not make the mix louder.

**35%** is the factory default and a good “console” amount. Try **15–25%** for a cleaner mix, **50–70%** for a denser rock or electronic bus. If you want to hear exactly what it is doing, automate it between 0 and 100% on a loop.

## 6.4 Output

| Control | Range | Notes |
|---|---|---|
| **IN** | ±18 dB | Input trim. |
| **OUT** | ±18 dB | Output trim. |
| **LIMIT** | On/off | −0.3 dB safety limiter. |
| **GR meter** | 0–24 dB | Compressor gain reduction. |
| **OUT meter** | stereo | Peak output. |

The input meter taps after the input trim and before compression. The output meter taps after the output trim and limiter. Use **IN** to drive the compressor harder without changing the final level, and **OUT** to make up the difference.

## 6.5 MUTE and SOLO are fader controls

This is worth knowing before it surprises you.

- **MUTE** on a strip does not send a host mute. It moves that Channel Plus output fader to zero and remembers the previous value.
- **SOLO** does the same for every strip that is not soloed, scoped to the visible set (all strips on **ALL**, or only the current bus otherwise).
- When you unmute or unsolo, the saved fader position is restored. If the saved value was zero, it restores to 0 dB rather than silence.
- Mute is saved with the session. Solo is not.

If you need true host mute/solo, use the host. The Suite Control buttons are a convenience for auditioning within the remote surface.



# 7. The channel detail page

<figure>
<img src="manual-images/channel-detail.png" alt="Channel detail page">
<figcaption>The channel detail page shows the full Suite Channel Plus strip, not just the remote summary.</figcaption>
</figure>

Click a strip's name button to open it. The view row is replaced by a **‹ MIX BUS** back button, the channel name, and tabs for **CHANNEL** plus any linked inserts.

The channel page adapts to the selected plug-in from the metadata it publishes:

- **Suite Channel Plus** keeps its dedicated console strip page described in 7.1–7.6 below (with the output fader and meters).
- **Suite Channel Focus** shows its own EQ slope selector (ISA / Wide), Focus EQ bands, de-esser/THD and extra filters with the correct ranges and readouts.
- **Creative Channel Suite** shows its packed visible controls: choose any of the 16 colour models, 12 compressors and 10 EQ models, and the page reflows to the active models' controls (for example Pultec boost/cut/frequency, SSL/4k band controls, AIR EQ bands). The **EQ Model** pill cycles all ten models; it does not toggle between two modules. Scroll the page with the mouse wheel when the active strip has more controls than fit on screen.

The section reference below describes the original Suite Channel Plus layout; the equivalent Focus and Creative Channel controls use the same positions and interaction model.

## 7.1 INPUT / COLOUR

| Control | What it does |
|---|---|
| **POWER** | Master bypass for the channel. |
| **POL** | Polarity invert. |
| **INPUT** | Input trim, ±18 dB. |
| **COLOUR** | Amount, 0–10. |
| **COLOUR pill** | Cycles VALVE, CONSOLE, BUS, TAPE, XFMR. |

## 7.2 DYNAMICS

| Control | What it does |
|---|---|
| **COMP IN** | Compressor on/off. |
| **VCA / 76** | Compressor type. VCA is clean and controlled; 76 is the FET-style, faster and more aggressive option. |
| **THRESH** | +10 to −20 dB. |
| **MAKEUP** | ±9 dB. |
| **F.ATK** | Fast attack. |
| **AUTO** | Auto makeup, not auto release. |
| **POST EQ** | Moves the compressor after the EQ/filter block. |

## 7.3 GATE / EXPANDER

| Control | What it does |
|---|---|
| **GATE IN** | Gate on/off. |
| **MODE** | EXP, GATE or DUCK. |
| **THRESH** | −30 to +10 dB. |
| **RANGE** | 0–40 dB. |
| **RELEASE** | 0.1–4 s. |
| **F.ATK** | Fast attack. |
| **HOLD** | 0–500 ms. On this page it is a continuous knob; on the standalone Channel Plus it is a stepped pill. |

## 7.4 FILTERS

- **HPF** — off, or 16–350 Hz.
- **LPF** — off, or 3–15.2 kHz.

## 7.5 EQUALISER

| Control | Range |
|---|---|
| **EQ IN** | On/off. |
| **BROWN / BLACK** | Voicing. |
| **LF GAIN / LF FREQ / LF BELL** | ±15 dB, 30–450 Hz, shelf/bell. |
| **LMF GAIN / LMF FREQ / LMF Q** | ±15 dB, 200–2500 Hz, Q 0.5–3.0. |
| **HMF GAIN / HMF FREQ / HMF Q** | ±15 dB, 600–7000 Hz, Q 0.5–3.0. |
| **HF GAIN / HF FREQ / HF BELL** | ±15 dB, 1.5–16 kHz, shelf/bell. |

This is the full EQ; the strip views only show the four gains.

## 7.6 OUTPUT

- **OUTPUT** fader.
- **LIMIT** — safety limiter.
- **OVERSAMPLE** — OFF, 2X or 4X.
- **OUT** and **GR** meters.

Oversampling changes the reported latency. In CLAP the host may need to re-activate the plug-in after you change it. In practice, set it before you start mixing and leave it alone.



# 8. Suite Channel Plus on its own

<figure>
<img src="manual-images/channel-plus.png" alt="Suite Channel Plus strip">
<figcaption>Suite Channel Plus: the full channel strip that Suite Control mirrors.</figcaption>
</figure>

## 8.1 Header

| Control | What it does |
|---|---|
| Power symbol | Master bypass. |
| **‹ / ›** | Previous/next preset. |
| Preset name | Opens the preset browser. A `*` means unsaved changes. |
| **A / B** | Two compare slots. |
| **COPY / PASTE** | Copy the live settings to the clipboard, or paste them back. |
| **BUS** | Off, or A–H. This is the Suite Control group. |
| **VALVE / CONSOLE / BUS / TAPE / XFMR** | Colour voicing. |
| **OS OFF / 2X / 4X** | Oversampling. |
| **LIMIT** | −0.2 dBFS safety limiter. |
| **OUTPUT** | Output fader. |

The default bus in the current build is **A**. If your strip shows **BUS Off**, click the pill until it reads **A**.

## 8.2 Input and colour

- **INPUT** ±18 dB.
- **COLOUR** 0–10.
- **Ø** polarity invert.
- Five voicings: **VALVE**, **CONSOLE**, **BUS**, **TAPE**, **XFMR**.

The colour stage is auto-gained. Turning it up should change the character, not the level.

## 8.3 Dynamics

**Compressor**

- **VCA** or **76**.
- **THRESH** +10 to −20 dB.
- **MAKEUP** −9 to +9 dB.
- **F.ATK** fast attack.
- **AUTO** auto makeup.
- **COMP** on/off.
- **POST EQ** moves dynamics after the EQ.

The VCA is fixed at 3.5:1 with a 30 ms attack (3 ms in fast mode) and a 300 ms release. The 76 is fixed at 4:1 with a much faster attack and a 370 ms release. Use VCA for control and 76 for attitude.

**Gate / expander**

- **GATE IN** on/off.
- **MODE** GATE, EXP or DUCK.
- **THRESH** −30 to +10 dB.
- **RANGE** 0–40 dB.
- **RELEASE** 0.1–4 s.
- **HOLD** 0, 50, 100, 200, 400 or 500 ms. Click to cycle; right-click to type.
- **F.ATK** fast attack.

Expander mode is gentle and good for noisy sources. Gate mode is harder and good for tight drums. Ducker mode pulls the channel down when the sidechain is active; it is useful for ducking pads or room mics.

## 8.4 Filters and EQ

**Filters:** HPF off/16–350 Hz; LPF off/3–15.2 kHz.

**EQ:** four bands, Brown or Black, all with ±15 dB gain. LF and HF can be shelves or bells; LMF and HMF are bells with Q 0.5–3.0. Frequencies:

- LF 30–450 Hz
- LMF 200–2500 Hz
- HMF 600–7000 Hz
- HF 1.5–16 kHz

## 8.5 Output

The output fader runs from **Off** to **+12 dB**, with unity at three-quarters of the travel. The safety limiter is on by default. **OS** cycles OFF, 2X, 4X.

## 8.6 Presets

Click the preset name to open the browser.

- **Factory presets** are read-only.
- **User presets** live in `~/.config/SuiteChannel/presets` (or `$XDG_CONFIG_HOME/SuiteChannel/presets`) with the `.suite-channel` extension.
- **SAVE**, **DUPLICATE**, **RENAME**, **DELETE** and **EXPORT** are available from the browser.
- Drag a `.suite-channel` file onto the window to import it.
- **A/B** and **COPY/PASTE** are editor-only; they are not saved in the preset or the project.

<div class="callout">
<strong>Factory preset recall resets almost everything.</strong> It resets all parameters except Power and Oversampling — including the Control Bus, which returns to A. User preset recall applies the saved values directly. If a factory preset seems to “lose” your bus assignment, this is why.
</div>



# 9. Inserts: Comp Suite, Space Suite and Common Sense EQ

<figure>
<img src="manual-images/output.png" alt="Insert cells">
<figcaption>The OUT view is where inserts live: four cells per channel.</figcaption>
</figure>

## 9.1 What an insert is

The inserts are normal Suite plug-ins that run in your host. Suite Control does not process their audio and does not host their DSP. It gives you a remote control page and a bypass button, and it remembers which insert belongs in which slot.

The three inserts are:

- **Comp Suite** — a compressor with its own character and sidechain options.
- **Space Suite** — a space/reverb processor.
- **Common Sense EQ** — a musical EQ with a response curve.

They are separate plug-ins, not part of the Suite Control install. The Suite Bundle includes them; otherwise install them individually. If none are installed, the insert picker will be empty and that is expected.

## 9.2 Linking an insert

1. Add the insert plug-in to the track whose audio you want it to process (often the same track as the Suite Channel Plus instance), in the host's FX chain. Put it where you want it in the audio path.
2. Open Suite Control and go to the channel's **OUT** view.
3. Click an empty insert cell (the `+`).
4. The **ADD INSERT** picker lists the unassigned inserts running on the **same track** as that channel strip (matching the host's per-track identity in REAPER). If you need an insert from another track on purpose, click **SHOW ALL TRACKS**; other tracks' inserts then appear marked in amber.
5. Click the insert you want. It is assigned to that slot.

A linked cell shows a short name (COMP, SPAC, CSEQ) and a dot. Clicking the cell toggles bypass. Clicking the channel's insert tab opens the generated control page.

<div class="callout">
<strong>Limitations in this build:</strong> there is no unlink or reorder button in Suite Control. A linked cell always toggles bypass. If you need to move an insert to a different slot, remove the insert from its host track and add a fresh instance; the picker will see it as unassigned again.
</div>

## 9.3 Insert pages

Insert pages are generated from the insert's published metadata. They can show:

- Grouped knobs and switches.
- Enum pills.
- Formatted values from the insert itself.
- A live EQ response curve, if the insert publishes one.
- A gain-reduction meter, if the insert publishes one.

The page scrolls with the mouse wheel when the pointer is not over a control. Insert knobs do not support right-click typed entry; drag, click or wheel them.



# 10. OSC: control the host from Suite Control

<figure>
<img src="manual-images/osc.png" alt="OSC view">
<figcaption>The OSC view mirrors the host's tracks, eight at a time.</figcaption>
</figure>

OSC is a second remote surface, aimed at the host rather than at Channel Plus. It is localhost-only UDP and works with REAPER and Ardour.

## 10.1 What you need

- A running host with its OSC surface enabled.
- Suite Control on a track (it can be the mix bus).
- The **OSC** view and the **OSC SETTINGS** sheet.

## 10.2 REAPER setup

1. In REAPER: **Preferences → Control/OSC/web → Add → OSC**.
2. Mode: **Configure device IP+local port**.
3. Device IP: `127.0.0.1`.
4. **Device port** = Suite Control's **RECEIVE** port (default `9000`).
5. **Local listen port** = Suite Control's **SEND** port (default `8000`).
6. Pattern config: **Default**.
7. In Suite Control, open **OSC SETTINGS** and confirm **ONLINE**.
8. Press **SYNC TRACKS** if the names are blank.

The direction is the part people get wrong: REAPER's *device* port is what it sends to, so it must match Suite Control's *receive* port. REAPER's *local listen* port is what it receives on, so it must match Suite Control's *send* port.

## 10.3 Ardour setup

1. In Ardour: **Preferences → Control Surfaces → Open Sound Control**.
2. Enable the surface. Ardour listens on UDP `3819` and replies to Suite Control's receive port.
3. In Suite Control, open **OSC SETTINGS** and confirm **ONLINE**.
4. Press **SYNC TRACKS** to re-send the surface description.

The LV2 build auto-detects REAPER or Ardour. The CLAP build is aimed at REAPER.

## 10.4 Ports and environment

| Setting | Default | Override |
|---|---|---|
| Send (plug-in → host) | 8000 | `SUITE_OSC_SEND_PORT` |
| Receive (host → plug-in) | 9000 | `SUITE_OSC_RECV_PORT` |
| Ardour listen port | 3819 | `SUITE_OSC_ARDOUR_PORT` |

Ports typed in the sheet are **session-only**. They are not saved in the project. If you want a permanent change, set the environment variables before launching the host.

<figure>
<img src="manual-images/osc-settings.png" alt="OSC settings">
<figcaption>The OSC SETTINGS sheet shows the detected host, live status, ports and setup hints.</figcaption>
</figure>

## 10.5 The OSC strips

- Eight tracks per bank.
- **‹ ›** in the header change the bank.
- **TRK n** is the one-based global track number.
- **PAN** follows the host, with a short hold after you move it.
- **MUTE / SOLO / REC / SEL** are per-track.
- Clicking the track name or **SEL** selects the track in the host.
- The volume fader is **non-motorised** (see below).

## 10.6 Non-motorised faders and SYNC

The OSC volume faders do not follow host automation continuously. That is intentional: they are “pickup” faders, not motor faders.

- On the first valid feedback for a bank, each fader adopts the host level once.
- Dragging sends the new level to the host.
- The gain text and meters keep following the host; only the fader cap stops moving.
- Changing bank re-arms the adoption, so the next feedback sets the fader.
- **SYNC TRACKS** copies the host's current levels into the local faders, keeps listening for 1.5 seconds while the replies arrive, then locks again.

This is why a fader may not move when you move the host's fader. Press **SYNC TRACKS** to re-align. For REAPER, SYNC also restarts the 8-track selection sweep that makes REAPER publish track names.

## 10.7 Transport

| Button | REAPER | Ardour |
|---|---|---|
| Go to start | action 40042 | `/goto_start` |
| Play | `/play` + `/1/play` | `/transport_play` |
| Stop | `/stop` + `/1/stop` | `/transport_stop` |
| Record | `/record` + `/1/record` | rec-enable, then play if stopped |
| Go to end | action 40043 | `/goto_end` |
| Loop | `/repeat` + `/1/repeat` | `/loop_toggle` |

REAPER mute/solo/rec are sent as toggles. If rapid clicking seems inverted, wait for the host feedback to catch up.

## 10.8 OSC troubleshooting

- **OFFLINE** — the host surface is not enabled, the ports are reversed, the pattern is wrong, the port is already in use, or the host is silent. `ONLINE` requires traffic within 2.5 seconds.
- **Blank names** — press **SYNC TRACKS**. REAPER publishes names through its selection sweep.
- **Faders don't follow the host** — expected; they are non-motorised. Use SYNC.
- **Only eight tracks** — use the bank arrows.
- **Ports reset after reopening** — expected; use the environment variables for permanent settings.
- **Ardour has no feedback** — make sure the OSC surface is enabled and Ardour is replying to Suite Control's receive port.



# 11. Workflows that work

## 11.1 Glue a drum bus

1. Put Suite Control on the drum folder.
2. Bus compressor: 4:1, threshold around −10 dB, attack 10–30 ms, release 300 ms, mix 100%.
3. Aim for 2–4 dB of gain reduction on the loudest hits.
4. EQ: a small low-mid dip (LMF −1 dB) and a gentle HF lift (+1 dB) if the cymbals need air.
5. Summing: 35%.
6. If the kick loses weight, slow the attack to 30 ms or reduce the mix to 60%.

## 11.2 Parallel crush

1. Bus compressor: 10:1, fast attack, release 100–200 ms, mix 25–40%.
2. Push the threshold until the GR meter moves 6–10 dB.
3. Keep the dry signal dominant; the parallel path should add density, not replace the transients.

## 11.3 Console colour on a clean mix

1. Leave the compressor off.
2. Set EQ to Brown and all gains at 0.
3. Set summing to 15–25%.
4. Compare 0% and 25% on a loop. The difference should be subtle: a little low-end weight and midrange cohesion.

## 11.4 Mix with the remote strips

1. Assign drums to A, guitars to B, vocals to C.
2. Use the A/B/C tabs to move between groups without touching the host.
3. Use **INPUT** to drive Channel Plus, **COMP** to control dynamics, and **OUTPUT** to balance.
4. Use **OUT** to add a Comp Suite on a vocal or a Space Suite on a snare.
5. Use **MUTE/SOLO** for quick auditions, then use the host for final automation.

## 11.5 Set up OSC for a second screen

1. Put Suite Control on the mix bus.
2. Enable REAPER's OSC surface with the ports from section 10.2.
3. Open the OSC view.
4. Press **SYNC TRACKS**.
5. Use the bank arrows to page through tracks.

The faders are intentionally pickup-style: they will not fight your host automation.



# 12. Mouse and keyboard reference

## 12.1 Suite Control

| Gesture | Action |
|---|---|
| Left-click + drag | Change a knob or fader; up increases. |
| **Shift** + drag | Fine control. |
| Mouse wheel over a knob | 0.02 per notch; 0.002 with Shift. |
| Mouse wheel over the console | Scroll the strip bank. |
| Double-click a knob | Reset to default. |
| Right-click a knob, fader or **REN** | Type a value. |
| Enter | Apply the typed value. |
| Esc | Cancel the typed value. |
| Backspace | Edit the typed value. |
| Tab (in a name field) | Commit and move to the next strip's name. |

There are no tooltips and no context menus in this build.

## 12.2 Suite Channel Plus

| Gesture | Action |
|---|---|
| Left-click + drag | Change a knob or fader. |
| Click a fader | Jump to the clicked position. |
| **Shift** + drag | Fine control. |
| Mouse wheel | Adjust; stepped controls move one step. |
| Double-click | Reset to default. |
| Right-click a knob or fader | Type a value. |
| **HOLD** pill | Click to cycle; right-click to type. |
| **BUS** pill | Cycle Off → A … H → Off. |
| **OS** pill | Cycle Off → 2X → 4X. |

## 12.3 Window size

Suite Control's design size is 1280 × 760. Channel Plus is 700 × 920. Both scale from 0.5× to 2.5× in 0.05 steps and keep their aspect ratio. Resize through the host's plug-in window; there is no zoom control inside the panel. Suite Control opens at a fit-to-screen scale on first launch.



# 13. Files, state and compatibility

## 13.1 What is saved

Suite Control saves its parameters and the console name/mute table with the project. Channel names are keyed by bus and position, not by plug-in instance, so moving a strip to another bus can leave its old name behind under the old bus key.

Insert links are saved by the insert plug-ins, not by Suite Control. Solo is not saved; mute is. OSC ports, the selected view and the collapsed transport state are not saved.

Suite Channel Plus saves its parameters and editor scale in CLAP state. The LV2 build saves parameters but not UI scale. A/B slots and the copy/paste clipboard are editor-only.

## 13.2 Compatibility

- Suite Control is Linux/X11. The CLAP build is aimed at REAPER; the LV2 build speaks REAPER and Ardour.
- On Wayland, the X11 UIs need XWayland.
- The peer link uses POSIX shared memory in `/dev/shm`. If the host isolates plug-ins in separate processes and cannot share it, the remote strips will not appear, but the bus processor still works.
- There is no macOS or Windows build of Suite Control in this release.

## 13.3 Uninstall

```sh
./uninstall.sh
```

This removes the LV2 bundle and both CLAP bundles. Your project files keep their settings; the plug-ins will show as missing until you reinstall.



# 14. Troubleshooting

## 14.1 The bus works but there are no strips

The strips come from Suite Channel Plus instances registered in the same host process.

- Is Channel Plus actually loaded on at least one track?
- Are both plug-ins from the same install? Mixing an old standalone Channel Plus with a new Suite Control can break the peer protocol.
- Does the host sandbox plug-ins into separate processes? If so, the shared-memory registry cannot connect them.
- Try **CAPTURE** on bus A. It assigns every visible instance.
- Restart the host after installing. Hosts cache plug-in bundles.

The empty-state text in Suite Control is deliberately specific:

- `NO PEER SEGMENTS` — no shared-memory registry was found.
- `PEER SEGMENTS FOUND, NO CHANNELS` — the registry exists but no Channel Plus has registered a slot.
- `Suite Channel Plus has not registered in this session.` — the plug-in is loaded but not publishing.

## 14.2 A strip is on the wrong bus

Click the Channel Plus **BUS** pill until it reads the letter you want. Or select the bus in Suite Control and press **CAPTURE** to write that bus to every instance. **CAPTURE** overwrites existing assignments; it does not only fill empty ones.

## 14.3 MUTE/SOLO moved my fader

That is what they do. They are fader controls, not host mute/solo. Use the host for true mute/solo, or accept the convenience behaviour and let the fader move.

## 14.4 OSC says OFFLINE

- Check that the host's OSC surface is enabled.
- In REAPER, device port = Suite Control **receive** (9000), local listen = Suite Control **send** (8000).
- Try the other pattern config.
- Make sure nothing else is using the ports.
- `ONLINE` requires a packet within 2.5 seconds; a host that only speaks when you touch it may look offline until you move something.

## 14.5 OSC names are blank

Press **SYNC TRACKS**. In REAPER this restarts the selection sweep that makes the host publish names.

## 14.6 The insert picker is empty

The picker only lists inserts that are running in the same process, are not already linked, and are on the same track as the selected channel strip. Add the insert to that track, open its UI once, then reopen the picker. If the host does not provide track identity, or you deliberately want another track's insert, use **SHOW ALL TRACKS**.

## 14.7 The insert cell will not unlink

There is no unlink button in this build. Clicking a linked cell toggles bypass. To free a slot, remove the insert from its host track and add a fresh instance.

## 14.8 The sound is thin or the low end disappeared

Check the **SUM** stage and the bus EQ. The summing stage includes a 20 Hz high-pass and a low shelf; at high amounts it can feel tighter. If you want the full low end, lower **SUM** or bypass the EQ and compare. Also check that you did not put Suite Control before the folder summing.

## 14.9 The limiter is working too hard

The limiter is a safety stage, not a loudness tool. If the **GR** meter is moving constantly, lower the output or the input trim. Leave headroom for the master.



# 15. Quick reference

## 15.1 Suite Control at a glance

| Section | Controls |
|---|---|
| Header | ALL/A–H, CAPTURE, bank arrows, status |
| Views | MIX, INPUT, EQ, DYN, OUT, OSC |
| MIX BUS compressor | THRESH, RATIO, MIX, ATTACK, RELEASE, COMP |
| MIX BUS EQ | EQ, TYPE, LF, LMF, HMF, HF |
| MIX BUS summing | SUM |
| MIX BUS output | IN, OUT, LIMIT, GR/OUT meters |
| Transport | start, play, stop, record, end, LOOP, time, OSC |

## 15.2 Channel Plus at a glance

| Section | Controls |
|---|---|
| Header | Power, presets, A/B, COPY/PASTE, BUS, colour, OS, LIMIT, OUTPUT |
| Input | INPUT, COLOUR, Ø |
| Compressor | VCA/76, THRESH, MAKEUP, F.ATK, AUTO, COMP, POST EQ |
| Gate | GATE IN, MODE, THRESH, RANGE, RELEASE, HOLD, F.ATK |
| Filters | HPF, LPF |
| EQ | EQ IN, BROWN/BLACK, LF, LMF, HMF, HF |
| Output | fader, LIMIT, OS, meters |

<div class="callout">
<strong>If you remember only three things:</strong> the host sums the folder, Suite Control shapes the summed bus, and the A–H buttons are control groups for Channel Plus — not audio buses.
</div>



# 16. Credits and licence

Suite Control and Suite Channel Plus are part of the Suite series by Tylorismusic.

- Plug-in code: GPL-3.0-or-later.
- Dusk 4K EQ core and other third-party components: see `THIRD_PARTY_NOTICES.md` and the licences in the repository.
- Jost and Rasa fonts: SIL Open Font License; see the OFL files in the repository.

The manual was written for Suite 0.11.0 / Suite Channel Plus 0.3.0. If a control in your build differs, the plug-in itself is the final authority.
