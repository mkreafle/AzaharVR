// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>

#include <fmt/format.h>

#include "frame_xr/vis/scene_draw.h"
#include "frame_xr/vis/town_shaders.h"
#include "common/common_types.h"
#include "video_core/renderer_vulkan/vk_shader_util.h"

namespace FrameXr::Vis {

ScenePush PushFor(const Mat& projection, const Input::Posef& eye, const SceneStand& at,
                  const SceneLook& look, bool fog, double seconds) {
    const float s = std::sin(at.turn), c = std::cos(at.turn);
    const Mat stand{c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, at.middle.x, at.ground, at.middle.z, 1};
    const float x = eye.position.x - at.middle.x, z = eye.position.z - at.middle.z;
    // The fog's clouds repeat, so the clock may: every 1000 s, a whole number of both drifts.
    return {Times(projection, Times(ViewOf(eye), stand)),
            {c * x - s * z, eye.position.y - at.ground, s * x + c * z,
             static_cast<float>(std::fmod(seconds, 1000.0))},
            {look.sun[0], look.sun[1], look.sun[2], 0.0f},
            {fog ? look.fog_thick : 0.0f, look.fog_height, 0.0f, 0.0f}};
}

void WriteLamps(vk::CommandBuffer cmd, vk::Buffer to, const SceneLook& look,
                const SceneLook::V3& eye, double seconds) {
    if (!look.lamps) {
        return;
    }
    SceneLamps lamps{};
    look.lamps(static_cast<float>(std::fmod(seconds, 1000.0)), eye, lamps);
    const auto barrier = [&](vk::PipelineStageFlags a, vk::PipelineStageFlags b, vk::AccessFlags from,
                             vk::AccessFlags into) {
        cmd.pipelineBarrier(a, b, {}, vk::MemoryBarrier{.srcAccessMask = from, .dstAccessMask = into}, {}, {});
    };
    // The picture before may still read them.
    barrier(vk::PipelineStageFlagBits::eFragmentShader, vk::PipelineStageFlagBits::eTransfer, {},
            vk::AccessFlagBits::eTransferWrite);
    cmd.updateBuffer(to, 0, sizeof(lamps), &lamps);
    barrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eFragmentShader,
            vk::AccessFlagBits::eTransferWrite, vk::AccessFlagBits::eUniformRead);
}

std::array<vk::DescriptorSetLayoutBinding, 2> SceneBindings() {
    return {{{0, vk::DescriptorType::eCombinedImageSampler, 1, vk::ShaderStageFlagBits::eFragment},
             {1, vk::DescriptorType::eUniformBuffer, 1, vk::ShaderStageFlagBits::eFragment}}};
}

void PointLamps(vk::Device device, vk::DescriptorSet set, vk::Buffer lamps) {
    const vk::DescriptorBufferInfo info{lamps, 0, sizeof(SceneLamps)};
    device.updateDescriptorSets(vk::WriteDescriptorSet{.dstSet = set,
                                                       .dstBinding = 1,
                                                       .descriptorCount = 1,
                                                       .descriptorType = vk::DescriptorType::eUniformBuffer,
                                                       .pBufferInfo = &info},
                                {});
}

void CompileScene(const SceneLook& look, bool srgb, std::vector<uint32_t>& vert,
                  std::vector<uint32_t>& frag, int tile_size) {
    const auto colour = [](const char* name, const SceneLook::V3& c) {
        return fmt::format("const vec3 {} = vec3({:.4f}, {:.4f}, {:.4f});\n", name, c[0], c[1], c[2]);
    };
    const auto number = [](const char* name, float f) {
        return fmt::format("const float {} = {:.6f};\n", name, f);
    };
    const std::string head =
        fmt::format("#version 450\n#define OUT_LINEAR {}\n#define SKY_BELOW {}\n#define SKY {}\n"
                    "#define NOISE {}.0\n",
                    srgb, look.below, static_cast<int>(TownTile::Sky),
                    static_cast<int>(TownTile::Noise)) +
        colour("SKY_0", look.sky[0]) + colour("SKY_1", look.sky[1]) +
        colour("SKY_2", look.sky[2]) + colour("SKY_3", look.sky[3]) +
        colour("SUN_GLOW", look.sun_glow) + colour("SUN_DISC", look.sun_disc) +
        colour("FOG", look.fog) + colour("HAZE", look.haze) +
        number("SUN_HEIGHT", look.sun_height) + number("SUN_SIZE", look.sun_size) +
        number("STARS", look.stars) + number("HAZE_RATE", look.haze_rate) + number("CLOUDS", look.clouds) +
        number("SIZE", static_cast<float>(tile_size)) +
        fmt::format("#define SMOOTH {}\n", look.smooth ? 1 : 0) + Shaders::kTownPush;
    vert = Vulkan::CompileGLSL(
        fmt::format("{}vec3 move(vec3 p, int kind, float t) {{\n{}\nreturn p;\n}}\n"
                    "void change(vec3 p, inout vec3 light, inout vec2 uv, int kind, float t) {{\n{}\n"
                    "}}\n{}",
                    head, look.move, look.change, Shaders::kTownVert),
        vk::ShaderStageFlagBits::eVertex);
    const std::string gloss =
        *look.gloss ? fmt::format("#define HAS_GLOSS\n{}\n", look.gloss) : std::string{};
    const std::string reads =
        std::string{"layout(set = 0, binding = 0) uniform sampler2DArray u_tiles;\n"} +
        (look.lamps ? fmt::format(R"(
layout(set = 0, binding = 1) uniform Lamps {{ vec4 lamps[32]; uvec4 near_cells[{1}]; }};
uint near_lamps(vec3 d) {{
    vec2 p = d.xz / (abs(d.x) + abs(d.y) + abs(d.z));
    if (d.y < 0.0) p = (1.0 - abs(p.yx)) * vec2(p.x < 0.0 ? -1.0 : 1.0, p.y < 0.0 ? -1.0 : 1.0);
    ivec2 at = clamp(ivec2((p * 0.5 + 0.5) * {0}.0), 0, {0} - 1);
    int i = at.y * {0} + at.x;
    return near_cells[i >> 2][i & 3];
}}
)", kLookCells, kLookCells * kLookCells / 4)
                    : std::string{});
    frag = Vulkan::CompileGLSL(head + reads + gloss + Shaders::kTownFrag, vk::ShaderStageFlagBits::eFragment);
}

vk::Pipeline ScenePipeline(vk::Device device, vk::ShaderModule vert, vk::ShaderModule frag,
                           vk::PipelineLayout layout, vk::RenderPass pass,
                           vk::SampleCountFlagBits samples) {
    const std::array<vk::PipelineShaderStageCreateInfo, 2> stages{{
        {.stage = vk::ShaderStageFlagBits::eVertex, .module = vert, .pName = "main"},
        {.stage = vk::ShaderStageFlagBits::eFragment, .module = frag, .pName = "main"},
    }};
    const vk::VertexInputBindingDescription binding{0, sizeof(TownVertex),
                                                    vk::VertexInputRate::eVertex};
    const std::array<vk::VertexInputAttributeDescription, 3> attributes{{
        {0, 0, vk::Format::eR32G32B32Sfloat, offsetof(TownVertex, at)},
        {1, 0, vk::Format::eR32G32B32Sfloat, offsetof(TownVertex, uvw)},
        {2, 0, vk::Format::eR8G8B8A8Unorm, offsetof(TownVertex, light)},
    }};
    const vk::PipelineVertexInputStateCreateInfo input{
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &binding,
        .vertexAttributeDescriptionCount = static_cast<uint32_t>(attributes.size()),
        .pVertexAttributeDescriptions = attributes.data(),
    };
    const vk::PipelineInputAssemblyStateCreateInfo assembly{
        .topology = vk::PrimitiveTopology::eTriangleList};
    const vk::PipelineViewportStateCreateInfo viewport{.viewportCount = 1, .scissorCount = 1};
    // The shapes face out, counter-clockwise; clip space has y down.
    const vk::PipelineRasterizationStateCreateInfo raster{
        .polygonMode = vk::PolygonMode::eFill,
        .cullMode = vk::CullModeFlagBits::eBack,
        .frontFace = vk::FrontFace::eCounterClockwise,
        .lineWidth = 1.0f,
    };
    const vk::PipelineMultisampleStateCreateInfo multisample{.rasterizationSamples = samples};
    const vk::PipelineDepthStencilStateCreateInfo depth{
        .depthTestEnable = true,
        .depthWriteEnable = true,
        .depthCompareOp = vk::CompareOp::eLessOrEqual,
    };
    const vk::PipelineColorBlendAttachmentState blend{
        .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                          vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA,
    };
    const vk::PipelineColorBlendStateCreateInfo blending{.attachmentCount = 1,
                                                         .pAttachments = &blend};
    const std::array<vk::DynamicState, 2> dynamics{vk::DynamicState::eViewport,
                                                   vk::DynamicState::eScissor};
    const vk::PipelineDynamicStateCreateInfo dynamic{
        .dynamicStateCount = static_cast<uint32_t>(dynamics.size()),
        .pDynamicStates = dynamics.data()};
    const auto made = device.createGraphicsPipeline({}, {
                                                            .stageCount = 2,
                                                            .pStages = stages.data(),
                                                            .pVertexInputState = &input,
                                                            .pInputAssemblyState = &assembly,
                                                            .pViewportState = &viewport,
                                                            .pRasterizationState = &raster,
                                                            .pMultisampleState = &multisample,
                                                            .pDepthStencilState = &depth,
                                                            .pColorBlendState = &blending,
                                                            .pDynamicState = &dynamic,
                                                            .layout = layout,
                                                            .renderPass = pass,
                                                            .subpass = 0,
                                                        });
    if (made.result != vk::Result::eSuccess) {
        throw std::runtime_error("pipeline");
    }
    return made.value;
}

std::vector<uint8_t> SceneLevels(const std::vector<uint8_t>& textures, int tile_size,
                                 std::vector<vk::BufferImageCopy>& copies) {
    // The textures with their smaller sizes, made here: in light, not in sRGB numbers.
    const auto kSize = static_cast<uint32_t>(tile_size);
    constexpr uint32_t kLevels = kSceneLevels;
    std::vector<uint8_t> bytes = textures;
    copies.clear();
    std::array<float, 256> lights{};
    for (std::size_t i = 0; i < lights.size(); i++) {
        lights[i] = std::pow(static_cast<float>(i) / 255.0f, 2.2f);
    }
    const auto to_light = [&lights](uint8_t v) { return lights[v]; };
    std::size_t from = 0;
    for (uint32_t level = 0, side = kSize; level < kLevels; level++, side /= 2) {
        const std::size_t at = level == 0 ? 0 : bytes.size();
        if (level > 0) {
            const uint32_t big = side * 2;
            for (std::size_t t = 0; t < static_cast<std::size_t>(kTownTextures); t++) {
                for (uint32_t y = 0; y < side; y++) {
                    for (uint32_t x = 0; x < side; x++) {
                        for (uint32_t c = 0; c < 4; c++) {
                            float sum = 0.0f;
                            for (const uint32_t k : {0u, 1u, big, big + 1}) {
                                sum += to_light(bytes[from + (t * big * big + y * 2 * big + x * 2 + k) * 4 + c]);
                            }
                            bytes.push_back(static_cast<uint8_t>(
                                std::pow(sum * 0.25f, 1.0f / 2.2f) * 255.0f + 0.5f));
                        }
                    }
                }
            }
        }
        from = at;
        copies.push_back({at, 0, 0,
                          {vk::ImageAspectFlagBits::eColor, level, 0,
                           static_cast<uint32_t>(kTownTextures)},
                          {0, 0, 0}, {side, side, 1}});
    }
    return bytes;
}

} // namespace FrameXr::Vis
