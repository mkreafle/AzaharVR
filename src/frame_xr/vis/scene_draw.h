// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// What the two pictures of a 3D Play Space (scene_3d.h) share: its shaders, its pipeline, its
// textures' smaller sizes and what a draw is told. Used by the headset's (town_renderer.h) and the PC
// window's (spectator_view.h).

#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "frame_xr/vis/scene_3d.h"
#include "frame_xr/vis/scene_view.h"
#include "video_core/renderer_vulkan/vk_common.h"

namespace FrameXr::Vis {

struct ScenePush {
    Mat mvp;
    std::array<float, 4> eye, sun, fog;
};
static_assert(sizeof(ScenePush) == 112);

/// `seconds`: a running clock.
ScenePush PushFor(const Mat& projection, const Input::Posef& eye, const SceneStand& stand,
                  const SceneLook& look, bool fog, double seconds);

/// The scene's moving lamps, for binding 1; `eye`: between the eyes, in the scene's metres. Outside a render pass; what is drawn next sees them.
void WriteLamps(vk::CommandBuffer cmd, vk::Buffer to, const SceneLook& look,
                const SceneLook::V3& eye, double seconds);
/// The layout every scene's set has: 0 its textures, 1 its lamps.
std::array<vk::DescriptorSetLayoutBinding, 2> SceneBindings();
void PointLamps(vk::Device device, vk::DescriptorSet set, vk::Buffer lamps);

/// SPIR-V; empty when it does not compile. `srgb`: what it is drawn into turns light into sRGB.
void CompileScene(const SceneLook& look, bool srgb, std::vector<uint32_t>& vert,
                  std::vector<uint32_t>& frag, int tile_size = kTownTileSize);

/// Throws. The viewport and the scissor are dynamic.
vk::Pipeline ScenePipeline(vk::Device device, vk::ShaderModule vert, vk::ShaderModule frag,
                           vk::PipelineLayout layout, vk::RenderPass pass,
                           vk::SampleCountFlagBits samples);

inline constexpr uint32_t kSceneLevels = 7;
/// The scene's textures followed by their smaller sizes, and where each goes in the image.
std::vector<uint8_t> SceneLevels(const std::vector<uint8_t>& textures, int tile_size,
                                 std::vector<vk::BufferImageCopy>& copies);

} // namespace FrameXr::Vis
