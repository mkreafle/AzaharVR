// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// Draws the 3D Play Space (scene_3d.h) as the frame's one projection layer, under every quad.
// SteamVR shakes a second projection layer (layer_plan.h), so it shows only while there is no
// other: not in passthrough, nor with the controllers or the screens in a projection layer.
//
// It keeps the rules of the controllers' pass (controller_models.h): no waits for the GPU on the
// XR thread, the queue lock only around submits and swapchain calls, one image in flight, and an
// image released only once its fence has signalled. Until then the layer shows the one before at
// the eyes it was drawn for.
//
// The scene and its ground fog come from the settings. For tests (frame_test_switches.h):
//   AZAHARFRAME_XR_TOWN=0|1|2    none, the scene, or the scene with ground fog, whatever is set
//   AZAHARFRAME_XR_TOWN_SCALE=x  of the eyes' recommended size (0.3 to 1.5; at the next start of VR)
//   AZAHARFRAME_XR_TOWN_MSAA=1   no smooth edges (at the next start of VR)
//   AZAHARFRAME_XR_TOWN_EVERY=n  a new picture each nth refresh

#pragma once

#include <memory>

#include "frame_xr/frame_xr.h"
#include "frame_xr/input/geometry.h"
#include "frame_xr/vis/play_space.h"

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

    /// XR thread, each frame. `space`: the scene that is wanted now, around `screen`, or None.
    void Frame(Runtime& rt, const ViewPose& views, PlaySpace space, const Input::PanelQuad& screen,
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
