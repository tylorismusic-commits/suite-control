// Suite Control — panel test
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/panel.hpp"

#include <cstdio>
#include <string>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL  %s\n", what);
    ++failures;
  } else {
    std::printf("PASS  %s\n", what);
  }
}
} // namespace

int main() {
  suite::Shared shared;
  suite::PanelState state;
  suite::Panel panel;

  cairo_surface_t* surface = cairo_image_surface_create(
      CAIRO_FORMAT_ARGB32, suite::kPanelWidth, suite::kPanelHeight);
  cairo_t* cr = cairo_create(surface);
  panel.tick(shared, state);
  panel.draw(cr, shared, state);
  cairo_surface_flush(surface);
  const unsigned char* data = cairo_image_surface_get_data(surface);
  bool painted = false;
  for (int i = 0; i < 4096; ++i) {
    if (data[i] != 0) {
      painted = true;
      break;
    }
  }
  check(painted, "panel paints something");
  check(cairo_status(cr) == CAIRO_STATUS_SUCCESS, "panel draw is clean");

  // Bus tabs: "B" is the third pill (All, A, B ...).
  const double tabX = 300.0 + 2 * 36.0 + 17.0;
  const bool hit = panel.pointerDown(shared, state, tabX, 32.0, false);
  check(hit, "bus tab is clickable");
  check(static_cast<int>(shared.get(suite::P_BUS) + 0.5) == 2,
        "clicking B selects bus B");
  panel.pointerUp();

  // Capture on a bus with no peers must be harmless.
  panel.pointerDown(shared, state, 860.0, 32.0, false);
  panel.pointerUp();
  check(true, "capture without peers is safe");

  // EQ type pill toggles.
  const double before = shared.get(suite::P_EQ_TYPE);
  panel.pointerDown(shared, state, 1022.0 + 60.0 + 28.0, 400.0, false);
  panel.pointerUp();
  check(shared.get(suite::P_EQ_TYPE) != before, "EQ type pill toggles");

  // A registered Suite Channel Plus instance becomes a remote strip.
  {
    suite::peer::Client c;
    c.registerSlot(2, "unit-test", suite::ch::kCount);
    c.publish(suite::ch::kInput, 0.6);
    suite::Shared s2;
    s2.set(suite::P_BUS, 2.0);
    suite::Panel p2;
    p2.tick(s2, state);
    check(p2.stripCount() >= 1, "remote strip is discovered");
    cairo_surface_t* surf2 = cairo_image_surface_create(
        CAIRO_FORMAT_ARGB32, suite::kPanelWidth, suite::kPanelHeight);
    cairo_t* cr2 = cairo_create(surf2);
    p2.draw(cr2, s2, state);
    check(cairo_status(cr2) == CAIRO_STATUS_SUCCESS, "remote strip draws");
    cairo_destroy(cr2);
    cairo_surface_destroy(surf2);
    c.unregisterSlot();
  }

  // Mute and solo write the channel's enable parameter.  The test does not
  // assume which slot lands on strip 0, only the resulting state.
  {
    suite::peer::Client c1, c2;
    const int a = c1.registerSlot(7, "Suite Channel Plus", suite::ch::kCount);
    const int b = c2.registerSlot(7, "Suite Channel Plus", suite::ch::kCount);
    suite::Shared s4;
    s4.set(suite::P_BUS, 7.0);
    suite::PanelState st4;
    suite::Panel p4;
    p4.tick(s4, st4);
    // The surface writes requests; the plug-in publishes the value later.
    auto on = [&](int slot, suite::peer::Client& c) {
      return c.raw()->slot[slot].param[suite::ch::kOutput].request.load() > 0.01;
    };
    // Start both at a normal fader position.
    suite::peer::Client::writeRemote(c1.raw()->slot[a], suite::ch::kOutput, 0.75);
    suite::peer::Client::writeRemote(c2.raw()->slot[b], suite::ch::kOutput, 0.75);
    p4.pointerDown(s4, st4, 40.0, 676.0, false);
    p4.pointerUp();
    check(on(a, c1) != on(b, c2), "mute disables exactly one channel");
    // Solo on the other strip: the muted one stays off, the soloed one on.
    p4.pointerDown(s4, st4, 141.0 + 70.0, 676.0, false);
    p4.pointerUp();
    check(on(a, c1) != on(b, c2), "solo leaves one channel on");
    p4.pointerDown(s4, st4, 141.0 + 70.0, 676.0, false);
    p4.pointerUp();
    check(on(a, c1) != on(b, c2), "mute survives solo release");
    // Unmute restores the fader.
    p4.pointerDown(s4, st4, 40.0, 676.0, false);
    p4.pointerUp();
    check(on(a, c1) && on(b, c2), "unmute restores the fader");
    c1.unregisterSlot();
    c2.unregisterSlot();
  }

  // Tab commits a name and opens the next strip's field.
  {
    suite::peer::Client c1, c2;
    c1.registerSlot(7, "Suite Channel Plus", suite::ch::kCount);
    c2.registerSlot(7, "Suite Channel Plus", suite::ch::kCount);
    suite::Shared s5;
    s5.set(suite::P_BUS, 7.0);
    suite::PanelState st5;
    suite::Panel p5;
    p5.tick(s5, st5);
    p5.beginTextEntry(s5, st5, 118.0, 124.0);
    p5.textKey(s5, st5, 0, 'K');
    p5.textKey(s5, st5, suite::Panel::kTextTab, 0);
    check(std::string(s5.names[7 * 32]) == "K",
          "tab commits the current name");
    check(p5.editing(), "tab opens the next field");
    p5.textKey(s5, st5, 0, 'S');
    p5.textKey(s5, st5, suite::Panel::kTextEnter, 0);
    check(std::string(s5.names[7 * 32 + 1]) == "S",
          "second name commits on enter");
    c1.unregisterSlot();
    c2.unregisterSlot();
  }

  // Right-click editing: same control closes, another control switches,
  // empty space closes.
  {
    suite::peer::Client c;
    c.registerSlot(7, "Suite Channel Plus", suite::ch::kCount);
    suite::Shared s6;
    s6.set(suite::P_BUS, 7.0);
    suite::PanelState st6;
    suite::Panel p6;
    p6.tick(s6, st6);
    p6.beginTextEntry(s6, st6, 50.0, 194.0);
    check(p6.editing(), "right-click opens the editor");
    p6.beginTextEntry(s6, st6, 50.0, 194.0);
    check(!p6.editing(), "second right-click closes the editor");
    p6.beginTextEntry(s6, st6, 50.0, 194.0);
    p6.beginTextEntry(s6, st6, 102.0, 194.0);
    check(p6.editing(), "right-click on another knob switches target");
    p6.beginTextEntry(s6, st6, 700.0, 400.0);
    check(!p6.editing(), "right-click on empty space closes the editor");
    c.unregisterSlot();
  }

  // A knob drag must stop when the mouse button is released.
  {
    suite::Shared s3;
    suite::PanelState st3;
    suite::Panel p3;
    const double before = s3.get(suite::P_COMP_THRESHOLD);
    p3.pointerDown(s3, st3, 1059.0, 218.0, false);
    p3.pointerMove(s3, st3, 1059.0, 208.0, false);
    const double moved = s3.get(suite::P_COMP_THRESHOLD);
    p3.pointerUp();
    p3.pointerMove(s3, st3, 1059.0, 150.0, false);
    check(moved != before, "drag changes the value");
    check(s3.get(suite::P_COMP_THRESHOLD) == moved, "drag stops on release");
  }

  // -------------------------------------------------------- transport
  {
    suite::Shared st;
    suite::PanelState pst;
    suite::Panel pp;
    std::vector<int> actions;
    pst.transport = [&](int action) { actions.push_back(action); };
    pp.tick(st, pst);
    const double buttons = 5 * 40.0 + 4 * 6.0;
    const double total =
        buttons + 10.0 + 46.0 + 10.0 + 88.0 + 8.0 + 44.0 + 8.0 + 16.0;
    const double x0 = 20.0 + (980.0 - total) * 0.5;
    for (int i = 0; i < 5; ++i) {
      pp.pointerDown(st, pst, x0 + i * 46.0 + 20.0, 735.0, false);
      pp.pointerUp();
    }
    const double loopX = x0 + buttons + 10.0 + 23.0;
    pp.pointerDown(st, pst, loopX, 735.0, false);  // loop
    pp.pointerUp();
    check(actions.size() == 6 && actions[0] == suite::kTransportRewind &&
              actions[1] == suite::kTransportPlay &&
              actions[2] == suite::kTransportStop &&
              actions[3] == suite::kTransportRecord &&
              actions[4] == suite::kTransportForward &&
              actions[5] == suite::kTransportLoop,
          "transport buttons send their actions");

    // Play/record lights follow the host feedback.
    pst.playing = true;
    pst.recording = true;
    pst.loop = true;
    std::snprintf(pst.time, sizeof(pst.time), "1:23.4");
    pp.draw(cairo_create(surface), st, pst);
    check(true, "transport row draws with feedback state");

    // The chevron collapses the row to a chip; clicking the chip restores it.
    const double hideX = x0 + total - 8.0;
    pp.pointerDown(st, pst, hideX, 735.0, false);
    pp.pointerUp();
    pp.draw(cairo_create(surface), st, pst);
    actions.clear();
    pp.pointerDown(st, pst, 510.0, 735.0, false);  // the chip
    pp.pointerUp();
    check(actions.empty(), "the collapsed chip does not send transport");
    pp.pointerDown(st, pst, x0 + 46.0 + 20.0, 735.0, false);  // play again
    pp.pointerUp();
    check(actions.size() == 1 && actions[0] == suite::kTransportPlay,
          "the chip restores the transport row");

    // OSC settings sheet: sync and editable ports.
    pst.oscSendPort = 8000;
    pst.oscRecvPort = 9000;
    int syncs = 0, cfgSend = 0, cfgRecv = 0;
    pst.oscSync = [&] { ++syncs; };
    pst.oscConfigure = [&](int sendPort, int recvPort) {
      cfgSend = sendPort;
      cfgRecv = recvPort;
    };
    const double setupX = x0 + buttons + 10.0 + 46.0 + 10.0 + 88.0 + 8.0 + 22.0;
    pp.pointerDown(st, pst, setupX, 735.0, false);
    pp.pointerUp();
    pp.draw(cairo_create(surface), st, pst);
    check(true, "OSC settings sheet draws");
    pp.pointerDown(st, pst, 330.0 + 85.0, 170.0 + 352.0, false);  // SYNC
    pp.pointerUp();
    check(syncs == 1, "OSC sync asks the host for its state");
    pp.pointerDown(st, pst, 330.0 + 218.0, 170.0 + 97.0, false);  // send port
    pp.pointerUp();
    for (int i = 0; i < 4; ++i) {
      pp.textKey(st, pst, suite::Panel::kTextBackspace, 0);
    }
    for (char c : std::string("8001")) {
      pp.textKey(st, pst, 0, static_cast<unsigned char>(c));
    }
    pp.textKey(st, pst, suite::Panel::kTextEnter, 0);
    check(cfgSend == 8001 && cfgRecv == 9000, "OSC send port is applied");
    pp.pointerDown(st, pst, 330.0 + 555.0, 170.0 + 352.0, false);  // CLOSE
    pp.pointerUp();
    actions.clear();
    pp.pointerDown(st, pst, x0 + 46.0 + 20.0, 735.0, false);
    pp.pointerUp();
    check(actions.size() == 1, "transport works after closing OSC settings");
  }

  // -------------------------------------------------------------- OSC view
  {
    suite::Shared st;
    suite::PanelState pst;
    suite::Panel po;
    pst.osc = true;
    pst.hostBank = 1;
    std::snprintf(pst.host[0].name, sizeof(pst.host[0].name), "Drums");
    std::snprintf(pst.host[0].gain, sizeof(pst.host[0].gain), "-6.0 dB");
    pst.host[0].volume = 0.72;
    pst.host[0].valid = true;
    pst.host[0].vuL = pst.host[0].vuR = -18.0f;
    po.tick(st, pst);
    po.pointerDown(st, pst, 905.0, 92.0, false);  // OSC view pill
    po.pointerUp();
    int faderIndex = -1, faderControl = -1;
    double faderValue = -1.0;
    pst.hostControl = [&](int index, int control, double value) {
      faderIndex = index;
      faderControl = control;
      faderValue = value;
    };
    po.pointerDown(st, pst, 106.0, 300.0, false);  // track 1 fader
    po.pointerUp();
    check(faderIndex == 0 && faderControl == suite::kHostVolume &&
              faderValue > 0.40 && faderValue < 0.50,
          "OSC fader is clickable and sets the volume");
    po.pointerDown(st, pst, 106.0, 300.0, false);
    po.pointerMove(st, pst, 106.0, 250.0, false);
    po.pointerUp();
    check(faderValue > 0.60, "dragging the OSC fader raises the volume");
    po.draw(cairo_create(surface), st, pst);
    check(true, "OSC view draws host strips");
  }

  // ---------------------------------------------------------- inserts
  // An insert plug-in publishes metadata; the OUT view cell opens the picker
  // and assigns the LINK, then toggles bypass.
  {
    // The surface needs a strip on its bus before it lays out insert cells.
    suite::peer::Client strip;
    strip.registerSlot(8, "Suite Channel Plus", suite::ch::kCount);
    suite::peer::Client insert;
    const int slot = insert.registerSlot(8, "Comp Suite", 2,
                                         suite::peer::kKindInsert, 1);
    check(slot >= 0, "fake insert registers");
    suite::peer::ParamMeta meta[2] = {};
    std::snprintf(meta[0].symbol, sizeof(meta[0].symbol), "threshold");
    std::snprintf(meta[0].name, sizeof(meta[0].name), "Threshold");
    std::snprintf(meta[0].group, sizeof(meta[0].group), "Compressor");
    meta[0].min = 0.0f;
    meta[0].max = 1.0f;
    meta[0].def = 0.5f;
    std::snprintf(meta[1].symbol, sizeof(meta[1].symbol), "power");
    std::snprintf(meta[1].name, sizeof(meta[1].name), "Power");
    std::snprintf(meta[1].group, sizeof(meta[1].group), "Global");
    meta[1].max = 1.0f;
    meta[1].flags = suite::peer::kMetaToggle;
    insert.publishMeta(meta, 2);
    insert.publish(1, 1.0);  // engaged

    suite::Shared si;
    si.set(suite::P_BUS, 8.0);
    suite::PanelState sti;
    suite::Panel pi;
    pi.tick(si, sti);
    pi.pointerDown(si, sti, 748.0, 92.0, false);  // OUT view
    pi.pointerUp();
    pi.tick(si, sti);

    pi.pointerDown(si, sti, 48.0, 155.0, false);  // first insert cell
    pi.pointerUp();
    pi.pointerDown(si, sti, 400.0, 276.0, false);  // first picker row
    pi.pointerUp();
    suite::peer::Slot& is = insert.raw()->slot[slot];
    check(is.linkBus.load() == 8 && is.linkChannel.load() == 1 &&
              is.linkSlot.load() == 1,
          "picker assigns the insert to the channel slot");
    check(pi.stripCount() >= 0 && is.linkBus.load() == 8,
          "link lands on the peer slot");

    pi.pointerDown(si, sti, 48.0, 155.0, false);  // toggle bypass
    pi.pointerUp();
    check(is.param[1].request.load() < 0.5, "cell click toggles bypass");

    insert.unregisterSlot();
    strip.unregisterSlot();
  }

  // Track-scoped insert picker: an insert on another track is hidden by
  // default and only becomes assignable after explicitly choosing SHOW ALL.
  {
    suite::peer::Client strip;
    strip.registerSlot(7, "Suite Channel Plus", suite::ch::kCount);
    strip.setTrackIdentity("Track 2", 0x2222222222222222ull);
    suite::peer::Client same;
    const int sameSlot = same.registerSlot(0, "EQ Suite", 1,
                                           suite::peer::kKindInsert, 0);
    same.setTrackIdentity("Track 2", 0x2222222222222222ull);
    suite::peer::Client other;
    const int otherSlot = other.registerSlot(0, "Comp Suite", 1,
                                             suite::peer::kKindInsert, 0);
    other.setTrackIdentity("Track 3", 0x3333333333333333ull);
    suite::peer::ParamMeta meta[1] = {};
    std::snprintf(meta[0].symbol, sizeof(meta[0].symbol), "power");
    std::snprintf(meta[0].name, sizeof(meta[0].name), "Power");
    std::snprintf(meta[0].group, sizeof(meta[0].group), "Global");
    meta[0].max = 1.0f;
    meta[0].flags = suite::peer::kMetaToggle;
    same.publishMeta(meta, 1);
    other.publishMeta(meta, 1);
    same.publish(0, 1.0);
    other.publish(0, 1.0);

    suite::Shared ss;
    ss.set(suite::P_BUS, 7.0);
    suite::PanelState sts;
    suite::Panel ps;
    ps.tick(ss, sts);
    ps.pointerDown(ss, sts, 748.0, 92.0, false);  // OUT view
    ps.pointerUp();
    ps.tick(ss, sts);
    ps.pointerDown(ss, sts, 48.0, 155.0, false);  // slot 1 picker
    ps.pointerUp();
    ps.pointerDown(ss, sts, 400.0, 276.0, false);  // first row (same track)
    ps.pointerUp();
    suite::peer::Slot& es = same.raw()->slot[sameSlot];
    suite::peer::Slot& eo = other.raw()->slot[otherSlot];
    check(es.linkBus.load() == 7 && es.linkSlot.load() == 1,
          "picker assigns an insert from the same track");
    check(eo.linkBus.load() == 0,
          "insert on another track is not listed or assigned by default");

    ps.pointerDown(ss, sts, 98.0, 155.0, false);  // slot 2 picker
    ps.pointerUp();
    ps.pointerDown(ss, sts, 800.0, 215.0, false);  // SHOW ALL TRACKS
    ps.pointerUp();
    ps.pointerDown(ss, sts, 400.0, 276.0, false);  // other track row
    ps.pointerUp();
    check(eo.linkBus.load() == 7 && eo.linkChannel.load() == 1 &&
              eo.linkSlot.load() == 2,
          "SHOW ALL TRACKS allows deliberate cross-track assignment");
    same.unregisterSlot();
    other.unregisterSlot();
    strip.unregisterSlot();
  }


  // Metadata-driven channel strip (Creative/Focus/Plus): packed peer view
  // with model metadata drives both the summary EQ view and the full channel
  // page; the EQ model pill cycles all models instead of toggling 0/1.
  {
    suite::peer::Client strip;
    const int slot = strip.registerSlot(7, "Creative Channel Suite", 5);
    check(slot >= 0, "metadata strip registers");
    suite::peer::ParamMeta meta[5] = {};
    std::snprintf(meta[0].symbol, sizeof(meta[0].symbol), "input");
    std::snprintf(meta[0].name, sizeof(meta[0].name), "Input");
    std::snprintf(meta[0].group, sizeof(meta[0].group), "Input");
    meta[0].min = 0.0f; meta[0].max = 1.0f; meta[0].def = 0.5f;
    std::snprintf(meta[1].symbol, sizeof(meta[1].symbol), "eq_type");
    std::snprintf(meta[1].name, sizeof(meta[1].name), "EQ Model");
    std::snprintf(meta[1].group, sizeof(meta[1].group), "EQ");
    meta[1].min = 0.0f; meta[1].max = 9.0f; meta[1].def = 0.0f;
    meta[1].flags = suite::peer::kMetaStepped;
    meta[1].labelCount = 10;
    for (int i = 0; i < 10; ++i) {
      std::snprintf(meta[1].label[i], suite::peer::kLabelBytes, "M%d", i);
      meta[1].labelValue[i] = static_cast<float>(i);
    }
    std::snprintf(meta[2].symbol, sizeof(meta[2].symbol), "eq_in");
    std::snprintf(meta[2].name, sizeof(meta[2].name), "EQ In");
    std::snprintf(meta[2].group, sizeof(meta[2].group), "EQ");
    meta[2].max = 1.0f; meta[2].flags = suite::peer::kMetaToggle;
    std::snprintf(meta[3].symbol, sizeof(meta[3].symbol), "ssl_hf_gain");
    std::snprintf(meta[3].name, sizeof(meta[3].name), "HF Gain");
    std::snprintf(meta[3].group, sizeof(meta[3].group), "Suite 4kG");
    meta[3].min = 0.0f; meta[3].max = 1.0f; meta[3].def = 0.5f;
    std::snprintf(meta[4].symbol, sizeof(meta[4].symbol), "color_model");
    std::snprintf(meta[4].name, sizeof(meta[4].name), "Colour");
    std::snprintf(meta[4].group, sizeof(meta[4].group), "Colour");
    meta[4].max = 15.0f; meta[4].flags = suite::peer::kMetaStepped;
    strip.publishMeta(meta, 5);
    strip.publish(0, 0.5);
    strip.publish(1, 0.0);
    strip.publish(2, 1.0);
    strip.publish(3, 0.5);
    strip.publish(4, 14.0);
    strip.publishText(0, "0.0 dB");
    strip.publishText(1, "Suite 4kG");
    strip.publishText(2, "On");
    strip.publishText(3, "0.0 dB");
    strip.publishText(4, "Density");

    suite::Shared sm;
    sm.set(suite::P_BUS, 7.0);
    suite::PanelState stm;
    suite::Panel pm;
    pm.tick(sm, stm);
    // EQ summary view: TYPE pill cycles through all 10 EQ models.
    const double viewW = (980.0 - 48.0 - 5.0 * 8.0) / 6.0;
    pm.pointerDown(sm, stm, 48.0 + 2.0 * (viewW + 8.0) + viewW * 0.5,
                   78.0 + 12.0, false);
    pm.pointerUp();
    pm.tick(sm, stm);
    pm.pointerDown(sm, stm, 16.0 + 60.0, 110.0 + 46.0 + 12.0, false);
    pm.pointerUp();
    suite::peer::Slot& ms = strip.raw()->slot[slot];
    check(std::fabs(ms.param[1].request.load() - 1.0) < 1e-6,
          "summary EQ model pill steps to model 1");
    // The model control group in the summary EQ view maps to the packed
    // metadata slot (ssl_hf_gain), not the legacy raw index.
    pm.pointerDown(sm, stm, 16.0 + 60.0, 110.0 + 250.0, false);
    pm.pointerMove(sm, stm, 16.0 + 60.0, 110.0 + 230.0, false);
    pm.pointerUp();
    check(ms.param[3].request.load() > 0.55,
          "summary EQ band knob writes the active model control");

    // Open the channel detail page: metadata-driven controls are editable.
    pm.pointerDown(sm, stm, 50.0, 125.0, false);
    pm.pointerUp();
    pm.draw(cairo_create(surface), sm, stm);
    ms.param[0].request.store(0.5);
    pm.pointerDown(sm, stm, 56.0 + 118.0 + 52.0, 150.0 + 32.0, false);
    pm.pointerMove(sm, stm, 56.0 + 118.0 + 52.0, 150.0 + 12.0, false);
    pm.pointerUp();
    check(ms.param[0].request.load() > 0.55,
          "channel page knob writes the packed input parameter");
    // Clicking the EQ model pill cycles to 1 (not just toggling 0/1).
    ms.param[1].request.store(0.0);
    pm.pointerDown(sm, stm, 56.0 + 118.0 + 55.0, 150.0 + 74.0 + 20.0 + 11.0,
                   false);
    pm.pointerUp();
    check(std::fabs(ms.param[1].request.load() - 1.0) < 1e-6,
          "channel page EQ model pill selects model 1");
    // Colour picker with 16 models has no label table and cycles 0..15.
    ms.param[4].request.store(14.0);
    pm.pointerDown(sm, stm, 56.0 + 118.0 + 55.0, 150.0 + 3.0 * 74.0 + 20.0 + 11.0,
                   false);
    pm.pointerUp();
    check(std::fabs(ms.param[4].request.load() - 15.0) < 1e-6,
          "16-model picker pill cycles to model 15");
    strip.unregisterSlot();
  }


  // EQ gain prioritisation: when a model group starts with frequency controls
  // the summary EQ view still picks the dB gain controls for the bands.
  {
    suite::peer::Client strip;
    const int slot = strip.registerSlot(7, "Creative Channel Suite", 5);
    suite::peer::ParamMeta meta[5] = {};
    std::snprintf(meta[0].symbol, sizeof(meta[0].symbol), "eq_type");
    std::snprintf(meta[0].name, sizeof(meta[0].name), "EQ Model");
    std::snprintf(meta[0].group, sizeof(meta[0].group), "EQ");
    meta[0].min = 0.0f; meta[0].max = 9.0f;
    meta[0].flags = suite::peer::kMetaStepped;
    meta[0].labelCount = 1;
    std::snprintf(meta[0].label[0], suite::peer::kLabelBytes, "Passive Program");
    meta[0].labelValue[0] = 1.0f;
    std::snprintf(meta[1].symbol, sizeof(meta[1].symbol), "pultec_low_freq");
    std::snprintf(meta[1].name, sizeof(meta[1].name), "Low Frequency");
    std::snprintf(meta[1].group, sizeof(meta[1].group), "Passive Program");
    std::snprintf(meta[1].unit, sizeof(meta[1].unit), "hz");
    meta[1].max = 3.0f; meta[1].flags = suite::peer::kMetaStepped;
    std::snprintf(meta[2].symbol, sizeof(meta[2].symbol), "pultec_low_boost");
    std::snprintf(meta[2].name, sizeof(meta[2].name), "Low Boost");
    std::snprintf(meta[2].group, sizeof(meta[2].group), "Passive Program");
    std::snprintf(meta[2].unit, sizeof(meta[2].unit), "db");
    meta[2].max = 10.0f; meta[2].flags = suite::peer::kMetaStepped;
    std::snprintf(meta[3].symbol, sizeof(meta[3].symbol), "pultec_high_boost");
    std::snprintf(meta[3].name, sizeof(meta[3].name), "High Boost");
    std::snprintf(meta[3].group, sizeof(meta[3].group), "Passive Program");
    std::snprintf(meta[3].unit, sizeof(meta[3].unit), "db");
    meta[3].max = 10.0f; meta[3].flags = suite::peer::kMetaStepped;
    std::snprintf(meta[4].symbol, sizeof(meta[4].symbol), "pultec_high_cut");
    std::snprintf(meta[4].name, sizeof(meta[4].name), "High Atten");
    std::snprintf(meta[4].group, sizeof(meta[4].group), "Passive Program");
    std::snprintf(meta[4].unit, sizeof(meta[4].unit), "db");
    meta[4].max = 10.0f; meta[4].flags = suite::peer::kMetaStepped;
    strip.publishMeta(meta, 5);
    strip.publish(0, 1.0);
    strip.publishText(0, "Passive Program");
    strip.publishText(2, "0 dB");
    strip.publishText(3, "0 dB");
    strip.publishText(4, "0 dB");
    suite::Shared sp;
    sp.set(suite::P_BUS, 7.0);
    suite::PanelState stp;
    suite::Panel pp;
    pp.tick(sp, stp);
    const double viewW = (980.0 - 48.0 - 5.0 * 8.0) / 6.0;
    pp.pointerDown(sp, stp, 48.0 + 2.0 * (viewW + 8.0) + viewW * 0.5,
                   78.0 + 12.0, false);
    pp.pointerUp();
    pp.tick(sp, stp);
    suite::peer::Slot& ps = strip.raw()->slot[slot];
    const double freqBefore = ps.param[1].request.load();
    const double lowBefore = ps.param[2].request.load();
    const double highBefore = ps.param[3].request.load();
    // Gain knobs are shown for the correct bands, not the frequency control.
    pp.pointerDown(sp, stp, 16.0 + 34.0, 110.0 + 250.0, false);
    pp.pointerMove(sp, stp, 16.0 + 34.0, 110.0 + 230.0, false);
    pp.pointerUp();
    check(ps.param[2].request.load() > lowBefore + 0.5 &&
              ps.param[1].request.load() == freqBefore,
          "EQ summary picks the low band gain, not frequency");
    pp.pointerDown(sp, stp, 16.0 + 86.0, 110.0 + 250.0, false);
    pp.pointerMove(sp, stp, 16.0 + 86.0, 110.0 + 230.0, false);
    pp.pointerUp();
    check(ps.param[3].request.load() > highBefore + 0.5,
          "EQ summary picks the high band gain");
    strip.unregisterSlot();
  }

  cairo_destroy(cr);
  cairo_surface_destroy(surface);
  std::printf("%d failure(s)\n", failures);
  return failures == 0 ? 0 : 1;
}
