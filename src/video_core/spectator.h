// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// AzaharVR spectator: the seam between the PC window (renderer_vulkan/alt_window_target.h) and what
// draws the Full View into it (frame_xr/vis/spectator_view.h). video_core only sees this.

#pragma once

#include <atomic>
#include <cstdint>
#include <functional>

#include "video_core/renderer_vulkan/vk_common.h"

namespace VideoCore {

/// Everything but Wanted is the renderer's thread's.
class SpectatorPainter {
public:
    struct Picture {
        vk::ImageView view; ///< null: none; else in eShaderReadOnlyOptimal, sRGB numbers in UNORM
        uint32_t width = 0, height = 0;
    };
    struct Target {
        vk::Device device;
        vk::PhysicalDevice physical;
        vk::ImageView view; ///< to be left in eTransferSrcOptimal
        vk::Format format = vk::Format::eUndefined;
        uint32_t width = 0, height = 0;
        bool remade = false; ///< the views were made again, with the GPU idle: forget the old ones
        Picture primary, secondary;
        std::function<void()> finish; ///< waits until the GPU is done with every picture so far
    };

    virtual ~SpectatorPainter() = default;
    virtual bool Wanted() const = 0;
    /// What draws one picture, on whichever thread records; empty: nothing can be drawn.
    virtual std::function<void(vk::CommandBuffer)> Draw(const Target& target) = 0;
    /// The GPU is idle and the device about to go.
    virtual void Release() = 0;
};

inline std::atomic<SpectatorPainter*>& SpectatorPainterSlot() {
    static std::atomic<SpectatorPainter*> painter{nullptr};
    return painter;
}

} // namespace VideoCore
