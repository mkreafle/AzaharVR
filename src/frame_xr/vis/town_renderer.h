// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// Draws the 3D Play Space (town_scene.h) as the frame's one projection layer, under every quad.
// SteamVR shakes a second projection layer (layer_plan.h), so the town shows only while there is
// no other: not in passthrough, nor with the controllers or the screens in a projection layer.
//
// It keeps the rules of the controllers' pass (controller_models.h): no waits for the GPU on the
// XR thread, the queue lock only around submits and swapchain calls, one image in flight, and an
// image released only once its fence has signalled. Until then the layer shows the one before at
// the eyes it was drawn for.
//
// A test so far, off unless the live test switch asks for it (frame_test_switches.h):
//   AZAHARFRAME_XR_TOWN=1        the town
//                       2        and its ground fog, worked out for each pixel of what it covers
//                       3        and three sheets of fog over that
//   AZAHARFRAME_XR_TOWN_SCALE=x  of the eyes' recommended size (0.3 to 1.5; at the next start of VR)
//   AZAHARFRAME_XR_TOWN_MSAA=1   no smooth edges (at the next start of VR)
//   AZAHARFRAME_XR_TOWN_EVERY=n  a new picture each nth refresh

#pragma once

#include <memory>

#include "frame_xr/frame_xr.h"
#include "frame_xr/input/geometry.h"

namespace FrameXr {
class Runtime;
}

namespace FrameXr::Vis {

class TownRenderer {
public:
    TownRenderer();
    ~TownRenderer();
    TownRenderer(const TownRenderer&) = delete;
    TownRenderer& operator=(const TownRenderer&) = delete;

    /// 0 off, 1 the town, 2 with fog (the settings), 3 with sheets of it too (only the test switch
    /// AZAHARFRAME_XR_TOWN, which goes before the settings).
    static int Wanted();

    /// XR thread, each frame. `show`: the town is wanted now, around `screen`.
    void Frame(Runtime& rt, const ViewPose& views, bool show, const Input::PanelQuad& screen,
               int64_t now_ns);
    /// This frame's layer, or null. Valid until the next Frame.
    const XrCompositionLayerBaseHeader* Layer() const;
    /// XR thread, before the session ends.
    void DestroyXr();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace FrameXr::Vis
