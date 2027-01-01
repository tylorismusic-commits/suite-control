// Suite Control - Cocoa view host
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <memory>

namespace suite {

struct Shared;
struct PanelState;
class Panel;

// Hosts the cairo Panel inside an NSView.  The view ticks the panel and
// repaints; the optional onTick callback lets the editor poll OSC and flush
// dirty parameters before each frame.
class CocoaView {
public:
  CocoaView();
  ~CocoaView();
  CocoaView(const CocoaView&) = delete;
  CocoaView& operator=(const CocoaView&) = delete;

  void setContent(Panel* panel, Shared* shared, PanelState* state);
  void setOnTick(std::function<void()> callback);
  void attach(void* parentNsView);
  void detach();
  void resize(int width, int height);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace suite
