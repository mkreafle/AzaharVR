// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// Full View in PC Window (Settings::values.vr_spectator_view): what the player sees, for a stream
// or a recording: the Play Space, the game's screens, the laser and the shots, from a camera that
// follows the head without its shakes (scene_view.h).
//
// It is drawn apart from the headset's picture, by the renderer's thread into the PC window: the
// XR thread only says what is where (Publish), and nothing of the runtime's is read. The window
// never holds the game back: a picture it has no room for is left out.
// The games are the ones of AltXrRenderer: every console but the 3DS.

#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "frame_xr/vis/gun_shots.h"
#include "frame_xr/vis/play_space.h"
#include "video_core/spectator.h"

namespace FrameXr::Vis {

struct SpectatorFeed {
    int64_t time_ns = 0;
    Input::Posef head;
    Input::PanelQuad primary, secondary;
    PlaySpace space = PlaySpace::None;
    Input::PanelQuad space_screen; ///< the screen the scenery stands around
    bool in_3d = false, fog = false;
    bool laser = false;
    Input::Vec3f laser_from, laser_to;
    ShotStyle style = ShotStyle::None;
    std::vector<ShotQuad> shots;
};

class SpectatorView final : public VideoCore::SpectatorPainter {
public:
    static SpectatorView& Get();

    /// XR thread: the setting is on (Publish is worth its while).
    static bool Enabled();
    /// XR thread, each frame in a game.
    void Publish(SpectatorFeed&& feed);
    /// XR thread, before the session ends.
    void Stop();

    bool Wanted() const override;
    std::function<void(vk::CommandBuffer)> Draw(const Target& target) override;
    void Release() override;

private:
    SpectatorView();
    ~SpectatorView() override;
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace FrameXr::Vis
