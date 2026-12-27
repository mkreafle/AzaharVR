// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <future>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>

#include "common/frame_product.h"
#include "common/logging/log.h"
#include "common/settings.h"
#include "frame_xr/vis/beam.h"
#include "frame_xr/vis/scene_draw.h"
#include "frame_xr/vis/spectator_view.h"
#include "common/common_types.h"
#include "video_core/renderer_vulkan/vk_shader_util.h"

namespace FrameXr::Vis {

namespace {

constexpr float kHalfHeight = 0.5236f; ///< the camera sees 60 degrees from top to bottom
constexpr float kNear = 0.05f, kFar = 260.0f;
constexpr float kLaserWidth = 0.008f;
constexpr int64_t kStaleNs = 2'000'000'000;

/// The art of the quads, in one image.
constexpr uint32_t kArtSize = 1024;
struct ArtRect {
    int x, y, w, h;
};
constexpr ArtRect kSpaceAt{0, 0, kSpaceArtW, kSpaceArtH};
constexpr ArtRect kShotAt{0, kSpaceArtH + 4, kShotArtW, kShotArtH};
constexpr ArtRect kBeamAt{kSpaceArtW + 4, 0, kBeamLevels * kBeamTexWidth, kBeamTexHeight};
constexpr ArtRect kDotAt{kSpaceArtW + 4, kBeamTexHeight + 4, kLaserDotPixels, kLaserDotPixels};
static_assert(kShotAt.y + kShotAt.h <= static_cast<int>(kArtSize) &&
              kBeamAt.x + kBeamAt.w <= static_cast<int>(kArtSize));

struct QuadPush {
    Mat mvp;
    std::array<float, 4> uv;   ///< from, and how far
    std::array<float, 4> size; ///< metres; z: the bend's radius or 0; w: 1 to keep pixels sharp
    std::array<float, 4> texels;
};
static_assert(sizeof(QuadPush) == 112);

constexpr uint32_t kSteps = 24; ///< of a curved screen

constexpr const char* kQuadPush = R"(#version 450
layout(push_constant) uniform PC {
    mat4 mvp;
    vec4 uv;
    vec4 size;
    vec4 texels;
} pc;
)";
constexpr const char* kQuadVert = R"(
layout(location = 0) out vec2 v_uv;
void main() {
    vec2 at = vec2(float(gl_VertexIndex / 2) / 24.0, float(gl_VertexIndex % 2));
    v_uv = pc.uv.xy + at * pc.uv.zw;
    vec3 p = vec3((at.x - 0.5) * pc.size.x, (0.5 - at.y) * pc.size.y, 0.0);
    if (pc.size.z > 0.0) {
        float turn = p.x / pc.size.z;
        p.x = sin(turn) * pc.size.z;
        p.z = pc.size.z - cos(turn) * pc.size.z;
    }
    gl_Position = pc.mvp * vec4(p, 1.0);
}
)";
constexpr const char* kQuadFrag = R"(
layout(set = 0, binding = 0) uniform sampler2D u_picture;
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 fragColor;
void main() {
    vec2 uv = v_uv;
    if (pc.size.w > 0.0) { // a game's pixels stay sharp, their edges one of the window's soft
        vec2 p = uv * pc.texels.xy, w = max(fwidth(p), vec2(1e-5));
        vec2 seam = floor(p + 0.5);
        uv = (seam + clamp((p - seam) / w, -0.5, 0.5)) / pc.texels.xy;
        fragColor = vec4(textureLod(u_picture, uv, 0.0).rgb, 1.0);
        return;
    }
    fragColor = texture(u_picture, uv);
}
)";

struct SceneMade {
    Scene3d scene;
    std::vector<uint32_t> vert, frag;
};

std::vector<uint8_t> MakeArt(PlaySpace space, ShotStyle style) {
    std::vector<uint8_t> art(std::size_t{kArtSize} * kArtSize * 4);
    const auto put = [&art](const ArtRect& at, const std::vector<uint8_t>& from) {
        const std::size_t row = static_cast<std::size_t>(at.w) * 4;
        if (from.size() < row * static_cast<std::size_t>(at.h)) {
            return;
        }
        for (int y = 0; y < at.h; y++) {
            std::memcpy(art.data() + (static_cast<std::size_t>(at.y + y) * kArtSize +
                                      static_cast<std::size_t>(at.x)) * 4,
                        from.data() + row * static_cast<std::size_t>(y), row);
        }
    };
    if (space != PlaySpace::None) {
        put(kSpaceAt, PlaySpaceArt(space));
    }
    if (style != ShotStyle::None) {
        put(kShotAt, ShotArt(style));
    }
    put(kBeamAt, BeamArt(kLaserRgb));
    put(kDotAt, LaserDotArt());
    return art;
}

template <typename T>
bool Ready(const std::future<T>& f) {
    return f.valid() && f.wait_for(std::chrono::seconds{0}) == std::future_status::ready;
}

} // namespace

struct SpectatorView::Impl {
    std::mutex feed_mutex;
    SpectatorFeed feed;
    std::atomic<int64_t> fed_ns{0}; ///< by the steady clock
    std::atomic<bool> failed{false};

    // All of the rest is the renderer's thread's.
    using Owned = std::pair<vk::Buffer, vk::DeviceMemory>;
    using OwnedImage = std::pair<vk::Image, vk::DeviceMemory>;
    vk::Device device;
    vk::PhysicalDevice physical;
    vk::Format format = vk::Format::eUndefined, depth_format = vk::Format::eD32Sfloat;
    vk::SampleCountFlagBits samples = vk::SampleCountFlagBits::e1;
    vk::RenderPass pass;
    vk::Sampler clamp, repeat;
    vk::DescriptorSetLayout set_layout;
    vk::DescriptorPool set_pool;
    vk::PipelineLayout layout;
    vk::ShaderModule quad_vert, quad_frag;
    vk::Pipeline quads;

    // As big as the window.
    uint32_t width = 0, height = 0;
    std::array<OwnedImage, 2> buffers; ///< the smooth edges' and the depth
    std::array<vk::ImageView, 2> buffer_views;
    /// One of the window's pictures; its sets are free again whenever it is.
    struct Shown {
        vk::Framebuffer framebuffer;
        std::array<vk::DescriptorSet, 2> screens;
    };
    std::map<VkImageView, Shown> shown;

    struct {
        PlaySpace want = PlaySpace::None, space = PlaySpace::None; ///< being made, and on the GPU
        std::future<SceneMade> made;
        SceneLook look;
        Owned staging, vertices, indices, lamps;
        OwnedImage image;
        vk::ImageView view;
        vk::DescriptorSet set;
        vk::Pipeline pipeline;
        uint32_t index_count = 0;
    } scene;
    struct {
        PlaySpace want_space = PlaySpace::None, space = PlaySpace::None;
        ShotStyle want_style = ShotStyle::None, style = ShotStyle::None;
        std::future<std::vector<uint8_t>> made;
        Owned staging;
        OwnedImage image;
        vk::ImageView view;
        vk::DescriptorSet set;
    } art;
    SteadyCamera camera;
    SceneStand stand;
    std::optional<int64_t> began_ns;

    // For the log.
    int64_t log_ns = 0;
    uint32_t drawn = 0;

    uint32_t Memory(uint32_t bits, vk::MemoryPropertyFlags want) const {
        const auto props = physical.getMemoryProperties();
        for (uint32_t i = 0; i < props.memoryTypeCount; i++) {
            if ((bits & (1u << i)) && (props.memoryTypes[i].propertyFlags & want) == want) {
                return i;
            }
        }
        throw std::runtime_error("no memory type");
    }
    // Each is owned as soon as it is made, so whatever throws, Release finds it.
    void Make(Owned& to, vk::DeviceSize size, vk::BufferUsageFlags usage,
              vk::MemoryPropertyFlags mem) {
        to.first = device.createBuffer({.size = size, .usage = usage});
        const auto need = device.getBufferMemoryRequirements(to.first);
        to.second = device.allocateMemory(
            {.allocationSize = need.size, .memoryTypeIndex = Memory(need.memoryTypeBits, mem)});
        device.bindBufferMemory(to.first, to.second, 0);
    }
    void Make(OwnedImage& to, vk::ImageView& view, const vk::ImageCreateInfo& info,
              vk::ImageAspectFlags aspect) {
        to.first = device.createImage(info);
        const auto need = device.getImageMemoryRequirements(to.first);
        to.second = device.allocateMemory(
            {.allocationSize = need.size,
             .memoryTypeIndex =
                 Memory(need.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal)});
        device.bindImageMemory(to.first, to.second, 0);
        view = device.createImageView({
            .image = to.first,
            .viewType =
                info.arrayLayers > 1 ? vk::ImageViewType::e2DArray : vk::ImageViewType::e2D,
            .format = info.format,
            .subresourceRange = {aspect, 0, info.mipLevels, 0, info.arrayLayers},
        });
    }
    void Fill(const Owned& to, std::initializer_list<std::pair<const void*, std::size_t>> parts) {
        auto* at = static_cast<uint8_t*>(device.mapMemory(to.second, 0, VK_WHOLE_SIZE));
        for (const auto& [from, size] : parts) {
            std::memcpy(at, from, size);
            at += size;
        }
        device.unmapMemory(to.second);
    }
    void Drop(Owned& o) {
        device.destroyBuffer(o.first);
        device.freeMemory(o.second);
        o = {};
    }
    void Drop(OwnedImage& o, vk::ImageView& view) {
        device.destroyImageView(view);
        device.destroyImage(o.first);
        device.freeMemory(o.second);
        o = {};
        view = vk::ImageView{};
    }
    void DropWindow() {
        for (const auto& [view, s] : shown) {
            device.destroyFramebuffer(s.framebuffer);
            device.freeDescriptorSets(set_pool, s.screens);
        }
        shown.clear();
        for (std::size_t i = 0; i < buffers.size(); i++) {
            Drop(buffers[i], buffer_views[i]);
        }
        width = height = 0;
    }
    void DropScene() {
        Drop(scene.staging);
        Drop(scene.vertices);
        Drop(scene.indices);
        Drop(scene.lamps);
        Drop(scene.image, scene.view);
        device.destroyPipeline(scene.pipeline);
        scene.pipeline = vk::Pipeline{};
        scene.space = PlaySpace::None;
    }
    void DropArt() {
        Drop(art.staging);
        Drop(art.image, art.view);
    }

    vk::DescriptorSet NewSet() {
        return device
            .allocateDescriptorSets(
                {.descriptorPool = set_pool, .descriptorSetCount = 1, .pSetLayouts = &set_layout})
            .front();
    }
    void Point(vk::DescriptorSet set, vk::ImageView view, vk::Sampler sampler) {
        const vk::DescriptorImageInfo info{sampler, view, vk::ImageLayout::eShaderReadOnlyOptimal};
        device.updateDescriptorSets(
            vk::WriteDescriptorSet{.dstSet = set,
                                   .dstBinding = 0,
                                   .descriptorCount = 1,
                                   .descriptorType = vk::DescriptorType::eCombinedImageSampler,
                                   .pImageInfo = &info},
            {});
    }

    void Setup(const Target& t);
    void MakePass();
    void MakeQuads();
    void MakeWindow(const Target& t);
    Shown& ShownFor(const Target& t);
    using Uploads = std::vector<std::function<void(vk::CommandBuffer)>>;
    void TakeScene(const SpectatorFeed& f, const Target& t, Uploads& uploads);
    void TakeArt(const SpectatorFeed& f, const Target& t, Uploads& uploads);
    std::function<void(vk::CommandBuffer)> Draw(const Target& t);
    void Release();
};

void SpectatorView::Impl::Setup(const Target& t) {
    device = t.device;
    physical = t.physical;
    format = t.format;
    const auto limits = physical.getProperties().limits;
    samples = (limits.framebufferColorSampleCounts & limits.framebufferDepthSampleCounts &
               vk::SampleCountFlagBits::e4)
                  ? vk::SampleCountFlagBits::e4
                  : vk::SampleCountFlagBits::e1;
    depth_format = (physical.getFormatProperties(vk::Format::eD32Sfloat).optimalTilingFeatures &
                    vk::FormatFeatureFlagBits::eDepthStencilAttachment)
                       ? vk::Format::eD32Sfloat
                       : vk::Format::eX8D24UnormPack32;
    const auto sampler = [&](vk::SamplerAddressMode mode) {
        return device.createSampler({.magFilter = vk::Filter::eLinear,
                                     .minFilter = vk::Filter::eLinear,
                                     .mipmapMode = vk::SamplerMipmapMode::eLinear,
                                     .addressModeU = mode,
                                     .addressModeV = mode,
                                     .addressModeW = mode,
                                     .maxLod = VK_LOD_CLAMP_NONE});
    };
    clamp = sampler(vk::SamplerAddressMode::eClampToEdge);
    repeat = sampler(vk::SamplerAddressMode::eRepeat);
    const auto bindings = SceneBindings(); // the flat pictures leave the second one alone
    set_layout = device.createDescriptorSetLayout(
        {.bindingCount = static_cast<uint32_t>(bindings.size()), .pBindings = bindings.data()});
    const std::array<vk::DescriptorPoolSize, 2> sizes{
        {{vk::DescriptorType::eCombinedImageSampler, 40}, {vk::DescriptorType::eUniformBuffer, 40}}};
    set_pool =
        device.createDescriptorPool({.flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
                                     .maxSets = 40,
                                     .poolSizeCount = static_cast<uint32_t>(sizes.size()),
                                     .pPoolSizes = sizes.data()});
    static_assert(sizeof(ScenePush) == sizeof(QuadPush));
    const vk::PushConstantRange push{
        vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, 0, sizeof(QuadPush)};
    layout = device.createPipelineLayout({.setLayoutCount = 1,
                                          .pSetLayouts = &set_layout,
                                          .pushConstantRangeCount = 1,
                                          .pPushConstantRanges = &push});
    scene.set = NewSet();
    art.set = NewSet();
    MakePass();
    MakeQuads();
}

void SpectatorView::Impl::MakePass() {
    const bool msaa = samples != vk::SampleCountFlagBits::e1;
    const auto part = [](vk::Format f, vk::SampleCountFlagBits s, vk::AttachmentLoadOp load,
                         vk::AttachmentStoreOp store, vk::ImageLayout last) {
        return vk::AttachmentDescription{.format = f,
                                         .samples = s,
                                         .loadOp = load,
                                         .storeOp = store,
                                         .stencilLoadOp = vk::AttachmentLoadOp::eDontCare,
                                         .stencilStoreOp = vk::AttachmentStoreOp::eDontCare,
                                         .initialLayout = vk::ImageLayout::eUndefined,
                                         .finalLayout = last};
    };
    const auto colour_at = vk::ImageLayout::eColorAttachmentOptimal;
    const auto depth_at = vk::ImageLayout::eDepthStencilAttachmentOptimal;
    const auto copied = vk::ImageLayout::eTransferSrcOptimal;
    using Load = vk::AttachmentLoadOp;
    using Store = vk::AttachmentStoreOp;
    std::vector<vk::AttachmentDescription> parts{
        part(format, samples, Load::eClear, msaa ? Store::eDontCare : Store::eStore,
             msaa ? colour_at : copied),
        part(depth_format, samples, Load::eClear, Store::eDontCare, depth_at)};
    if (msaa) {
        parts.push_back(
            part(format, vk::SampleCountFlagBits::e1, Load::eDontCare, Store::eStore, copied));
    }
    const vk::AttachmentReference colour{0, colour_at}, depth{1, depth_at}, resolve{2, colour_at};
    const vk::SubpassDescription subpass{.pipelineBindPoint = vk::PipelineBindPoint::eGraphics,
                                         .colorAttachmentCount = 1,
                                         .pColorAttachments = &colour,
                                         .pResolveAttachments = msaa ? &resolve : nullptr,
                                         .pDepthStencilAttachment = &depth};
    using Stage = vk::PipelineStageFlagBits;
    using Access = vk::AccessFlagBits;
    const vk::PipelineStageFlags stages = Stage::eColorAttachmentOutput |
                                          Stage::eEarlyFragmentTests | Stage::eLateFragmentTests;
    const std::array<vk::SubpassDependency, 2> dependencies{{
        {.srcSubpass = VK_SUBPASS_EXTERNAL,
         .dstSubpass = 0,
         .srcStageMask = stages,
         .dstStageMask = stages,
         .srcAccessMask = Access::eDepthStencilAttachmentWrite | Access::eColorAttachmentWrite,
         .dstAccessMask = Access::eColorAttachmentWrite | Access::eDepthStencilAttachmentWrite |
                          Access::eDepthStencilAttachmentRead},
        {.srcSubpass = 0,
         .dstSubpass = VK_SUBPASS_EXTERNAL,
         .srcStageMask = Stage::eColorAttachmentOutput,
         .dstStageMask = Stage::eTransfer,
         .srcAccessMask = Access::eColorAttachmentWrite,
         .dstAccessMask = Access::eTransferRead},
    }};
    pass = device.createRenderPass({.attachmentCount = static_cast<uint32_t>(parts.size()),
                                    .pAttachments = parts.data(),
                                    .subpassCount = 1,
                                    .pSubpasses = &subpass,
                                    .dependencyCount = static_cast<uint32_t>(dependencies.size()),
                                    .pDependencies = dependencies.data()});
}

void SpectatorView::Impl::MakeQuads() {
    quad_vert = Vulkan::Compile(std::string{kQuadPush} + kQuadVert,
                                vk::ShaderStageFlagBits::eVertex, device);
    quad_frag = Vulkan::Compile(std::string{kQuadPush} + kQuadFrag,
                                vk::ShaderStageFlagBits::eFragment, device);
    if (!quad_vert || !quad_frag) {
        throw std::runtime_error("shader modules");
    }
    const std::array<vk::PipelineShaderStageCreateInfo, 2> stages{{
        {.stage = vk::ShaderStageFlagBits::eVertex, .module = quad_vert, .pName = "main"},
        {.stage = vk::ShaderStageFlagBits::eFragment, .module = quad_frag, .pName = "main"},
    }};
    const vk::PipelineVertexInputStateCreateInfo input{};
    const vk::PipelineInputAssemblyStateCreateInfo assembly{
        .topology = vk::PrimitiveTopology::eTriangleStrip};
    const vk::PipelineViewportStateCreateInfo viewport{.viewportCount = 1, .scissorCount = 1};
    const vk::PipelineRasterizationStateCreateInfo raster{.polygonMode = vk::PolygonMode::eFill,
                                                          .cullMode = vk::CullModeFlagBits::eNone,
                                                          .lineWidth = 1.0f};
    const vk::PipelineMultisampleStateCreateInfo multisample{.rasterizationSamples = samples};
    // As the headset shows them: one over the other, whatever is nearer.
    const vk::PipelineDepthStencilStateCreateInfo depth{};
    const vk::PipelineColorBlendAttachmentState blend{
        .blendEnable = true,
        .srcColorBlendFactor = vk::BlendFactor::eOne,
        .dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
        .colorBlendOp = vk::BlendOp::eAdd,
        .srcAlphaBlendFactor = vk::BlendFactor::eOne,
        .dstAlphaBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
        .alphaBlendOp = vk::BlendOp::eAdd,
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
    const auto made = device.createGraphicsPipeline({}, {.stageCount = 2,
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
                                                         .subpass = 0});
    if (made.result != vk::Result::eSuccess) {
        throw std::runtime_error("pipeline");
    }
    quads = made.value;
}

void SpectatorView::Impl::MakeWindow(const Target& t) {
    const auto buffer = [&](std::size_t i, vk::Format f, vk::ImageUsageFlags use,
                            vk::ImageAspectFlags aspect) {
        Make(buffers[i], buffer_views[i],
             {.imageType = vk::ImageType::e2D,
              .format = f,
              .extent = {t.width, t.height, 1},
              .mipLevels = 1,
              .arrayLayers = 1,
              .samples = samples,
              .tiling = vk::ImageTiling::eOptimal,
              .usage = use},
             aspect);
    };
    if (samples != vk::SampleCountFlagBits::e1) {
        buffer(0, format, vk::ImageUsageFlagBits::eColorAttachment,
               vk::ImageAspectFlagBits::eColor);
    }
    buffer(1, depth_format, vk::ImageUsageFlagBits::eDepthStencilAttachment,
           vk::ImageAspectFlagBits::eDepth);
    width = t.width;
    height = t.height;
}

SpectatorView::Impl::Shown& SpectatorView::Impl::ShownFor(const Target& t) {
    const auto found = shown.find(static_cast<VkImageView>(t.view));
    if (found != shown.end()) {
        return found->second;
    }
    Shown& s = shown[static_cast<VkImageView>(t.view)];
    const std::vector<vk::ImageView> all =
        samples != vk::SampleCountFlagBits::e1
            ? std::vector{buffer_views[0], buffer_views[1], t.view}
            : std::vector{t.view, buffer_views[1]};
    s.framebuffer = device.createFramebuffer({.renderPass = pass,
                                              .attachmentCount = static_cast<uint32_t>(all.size()),
                                              .pAttachments = all.data(),
                                              .width = t.width,
                                              .height = t.height,
                                              .layers = 1});
    s.screens = {NewSet(), NewSet()};
    return s;
}

namespace {

constexpr auto kLocal = vk::MemoryPropertyFlagBits::eDeviceLocal;
constexpr auto kMapped =
    vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent;

/// The whole image, from nothing to what the shaders read.
void CopyImage(vk::CommandBuffer cmd, vk::Buffer from, vk::Image image, uint32_t levels,
               uint32_t layers, const std::vector<vk::BufferImageCopy>& copies) {
    vk::ImageMemoryBarrier change{
        .srcAccessMask = {},
        .dstAccessMask = vk::AccessFlagBits::eTransferWrite,
        .oldLayout = vk::ImageLayout::eUndefined,
        .newLayout = vk::ImageLayout::eTransferDstOptimal,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, levels, 0, layers},
    };
    cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTopOfPipe, vk::PipelineStageFlagBits::eTransfer,
                        {}, {}, {}, change);
    cmd.copyBufferToImage(from, image, vk::ImageLayout::eTransferDstOptimal, copies);
    change.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
    change.dstAccessMask = vk::AccessFlagBits::eShaderRead;
    change.oldLayout = vk::ImageLayout::eTransferDstOptimal;
    change.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
    cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer,
                        vk::PipelineStageFlagBits::eFragmentShader, {}, {}, {}, change);
}

} // namespace

/// The scene is made on a thread of its own; until it is there, the one before shows, or none.
void SpectatorView::Impl::TakeScene(const SpectatorFeed& f, const Target& t, Uploads& uploads) {
    if (Ready(scene.made)) {
        const PlaySpace space = scene.want;
        SceneMade made = scene.made.get();
        if (made.vert.empty() || made.frag.empty()) {
            throw std::runtime_error("the scene's shaders did not compile");
        }
        t.finish();
        DropScene();
        std::vector<vk::BufferImageCopy> copies;
        const std::vector<uint8_t> tiles = SceneLevels(made.scene.textures, made.scene.tile_size, copies);
        const TownMesh& mesh = made.scene.mesh;
        const std::size_t vertex_n = mesh.vertices.size() * sizeof(TownVertex);
        const std::size_t index_n = mesh.indices.size() * sizeof(uint32_t);
        Make(scene.staging, tiles.size() + vertex_n + index_n,
             vk::BufferUsageFlagBits::eTransferSrc, kMapped);
        Fill(scene.staging, {{tiles.data(), tiles.size()},
                             {mesh.vertices.data(), vertex_n},
                             {mesh.indices.data(), index_n}});
        const auto into = vk::BufferUsageFlagBits::eTransferDst;
        Make(scene.vertices, vertex_n, vk::BufferUsageFlagBits::eVertexBuffer | into, kLocal);
        Make(scene.indices, index_n, vk::BufferUsageFlagBits::eIndexBuffer | into, kLocal);
        const auto layers = static_cast<uint32_t>(kTownTextures);
        Make(scene.image, scene.view,
             {.imageType = vk::ImageType::e2D,
              .format = vk::Format::eR8G8B8A8Srgb,
              .extent = {static_cast<uint32_t>(made.scene.tile_size),
                         static_cast<uint32_t>(made.scene.tile_size), 1},
              .mipLevels = kSceneLevels,
              .arrayLayers = layers,
              .samples = vk::SampleCountFlagBits::e1,
              .tiling = vk::ImageTiling::eOptimal,
              .usage = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferDst},
             vk::ImageAspectFlagBits::eColor);
        Make(scene.lamps, sizeof(SceneLamps), vk::BufferUsageFlagBits::eUniformBuffer | into, kLocal);
        Point(scene.set, scene.view, repeat);
        PointLamps(device, scene.set, scene.lamps.first);
        const vk::ShaderModule vert = Vulkan::CompileSPV(made.vert, device);
        const vk::ShaderModule frag = Vulkan::CompileSPV(made.frag, device);
        try {
            scene.pipeline = ScenePipeline(device, vert, frag, layout, pass, samples);
        } catch (...) {
            device.destroyShaderModule(vert);
            device.destroyShaderModule(frag);
            throw;
        }
        device.destroyShaderModule(vert);
        device.destroyShaderModule(frag);
        scene.look = made.scene.look;
        scene.index_count = static_cast<uint32_t>(mesh.indices.size());
        scene.space = space;
        uploads.push_back([from = scene.staging.first, image = scene.image.first,
                           vertices = scene.vertices.first, indices = scene.indices.first,
                           at = tiles.size(), vertex_n, index_n, layers,
                           copies](vk::CommandBuffer cmd) {
            CopyImage(cmd, from, image, kSceneLevels, layers, copies);
            cmd.copyBuffer(from, vertices, vk::BufferCopy{at, 0, vertex_n});
            cmd.copyBuffer(from, indices, vk::BufferCopy{at + vertex_n, 0, index_n});
            const vk::MemoryBarrier read{.srcAccessMask = vk::AccessFlagBits::eTransferWrite,
                                         .dstAccessMask = vk::AccessFlagBits::eVertexAttributeRead |
                                                          vk::AccessFlagBits::eIndexRead};
            cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer,
                                vk::PipelineStageFlagBits::eVertexInput, {}, read, {}, {});
        });
    }
    if (f.in_3d && f.space != PlaySpace::None && f.space != scene.space && !scene.made.valid()) {
        scene.want = f.space;
        scene.made = std::async(std::launch::async, [space = f.space] {
            SceneMade m;
            m.scene = Make3dScene(space);
            CompileScene(m.scene.look, false, m.vert, m.frag, m.scene.tile_size);
            return m;
        });
    }
}

void SpectatorView::Impl::TakeArt(const SpectatorFeed& f, const Target& t, Uploads& uploads) {
    if (Ready(art.made)) {
        const std::vector<uint8_t> pixels = art.made.get();
        t.finish();
        DropArt();
        Make(art.staging, pixels.size(), vk::BufferUsageFlagBits::eTransferSrc, kMapped);
        Fill(art.staging, {{pixels.data(), pixels.size()}});
        Make(art.image, art.view,
             {.imageType = vk::ImageType::e2D,
              .format = vk::Format::eR8G8B8A8Unorm,
              .extent = {kArtSize, kArtSize, 1},
              .mipLevels = 1,
              .arrayLayers = 1,
              .samples = vk::SampleCountFlagBits::e1,
              .tiling = vk::ImageTiling::eOptimal,
              .usage = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferDst},
             vk::ImageAspectFlagBits::eColor);
        Point(art.set, art.view, clamp);
        art.space = art.want_space;
        art.style = art.want_style;
        uploads.push_back([from = art.staging.first, image = art.image.first](vk::CommandBuffer c) {
            CopyImage(c, from, image, 1, 1,
                      {{0, 0, 0, {vk::ImageAspectFlagBits::eColor, 0, 0, 1}, {0, 0, 0},
                        {kArtSize, kArtSize, 1}}});
        });
    }
    if ((!art.view || f.space != art.space || f.style != art.style) && !art.made.valid()) {
        art.want_space = f.space;
        art.want_style = f.style;
        art.made = std::async(std::launch::async, MakeArt, f.space, f.style);
    }
}

std::function<void(vk::CommandBuffer)> SpectatorView::Impl::Draw(const Target& t) {
    if (t.width == 0 || t.height == 0) {
        return {};
    }
    if (device && (device != t.device || format != t.format)) {
        t.finish();
        Release();
    }
    if (!device) {
        Setup(t);
    }
    if (t.remade || width != t.width || height != t.height) {
        t.finish();
        DropWindow();
        MakeWindow(t);
    }
    SpectatorFeed f;
    {
        std::scoped_lock lock{feed_mutex};
        f = feed;
    }
    Uploads uploads;
    TakeScene(f, t, uploads);
    TakeArt(f, t, uploads);

    if (!began_ns) {
        began_ns = f.time_ns;
    }
    const double seconds = static_cast<double>(f.time_ns - *began_ns) * 1e-9;
    const Input::Posef& eye = camera.Follow(f.head, f.time_ns);
    const float across = std::atan(std::tan(kHalfHeight) * static_cast<float>(t.width) /
                                   static_cast<float>(t.height));
    const Mat lens = ProjectionOf(-across, across, kHalfHeight, -kHalfHeight, kNear, kFar);

    struct Quad {
        vk::DescriptorSet set;
        QuadPush push;
    };
    std::vector<Quad> list;
    const Mat view = Times(lens, ViewOf(eye));
    const auto add = [&](vk::DescriptorSet set, const Input::Posef& pose, float w, float h,
                         const std::array<float, 4>& uv, float curve, bool sharp, float tw,
                         float th) {
        const Input::Vec3f x = Input::Rotate(pose.orientation, {1, 0, 0});
        const Input::Vec3f y = Input::Rotate(pose.orientation, {0, 1, 0});
        const Input::Vec3f z = Input::Rotate(pose.orientation, {0, 0, 1});
        const Input::Vec3f& p = pose.position;
        const Mat at{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, p.x, p.y, p.z, 1};
        list.push_back({set, {Times(view, at), uv, {w, h, curve, sharp ? 1.0f : 0.0f}, {tw, th}}});
    };
    const auto add_art = [&](const ArtRect& from, int x, int y, int w, int h,
                             const Input::Posef& pose, float width_m, float height_m) {
        constexpr float k = 1.0f / static_cast<float>(kArtSize);
        add(art.set, pose, width_m, height_m,
            {static_cast<float>(from.x + x) * k, static_cast<float>(from.y + y) * k,
             static_cast<float>(w) * k, static_cast<float>(h) * k},
            0.0f, false, 0.0f, 0.0f);
    };

    const bool scenery = f.space != PlaySpace::None && f.space_screen.visible;
    const bool in_3d = scenery && f.in_3d && scene.space == f.space && scene.pipeline;
    if (in_3d) {
        stand.Place(f.head.position, f.space_screen);
    } else {
        stand.placed = false;
        if (scenery && !f.in_3d && art.view && art.space == f.space) {
            std::vector<SceneQuad> flat = PlaySpaceScene(
                f.space, f.space_screen, static_cast<double>(f.time_ns) * 1e-9);
            const auto away = [&eye](const SceneQuad& q) {
                return Input::Length(q.pose.position - eye.position);
            };
            std::stable_sort(flat.begin(), flat.end(), [&](const SceneQuad& a, const SceneQuad& b) {
                return away(a) > away(b);
            });
            for (const SceneQuad& q : flat) {
                add_art(kSpaceAt, q.x, q.y, q.w, q.h, q.pose, q.width, q.height);
            }
        }
    }
    Shown& target = ShownFor(t);
    const auto screen = [&](std::size_t i, const Input::PanelQuad& q, const Picture& picture) {
        if (!q.visible || !picture.view || q.width_m <= 0.0f || q.height_m <= 0.0f) {
            return;
        }
        Point(target.screens[i], picture.view, clamp);
        add(target.screens[i], q.pose, q.width_m, q.height_m, {0, 0, 1, 1}, q.curve_radius, true,
            static_cast<float>(picture.width), static_cast<float>(picture.height));
    };
    const auto off = [&eye](const Input::PanelQuad& q) {
        return Input::Length(q.pose.position - eye.position);
    };
    const bool primary_first = off(f.primary) >= off(f.secondary);
    if (primary_first) {
        screen(0, f.primary, t.primary);
    }
    screen(1, f.secondary, t.secondary);
    if (!primary_first) {
        screen(0, f.primary, t.primary);
    }
    if (art.view) {
        if (art.style == f.style) {
            for (const ShotQuad& q : f.shots) {
                add_art(kShotAt, q.x, q.y, q.w, q.h, q.pose, q.width, q.height);
            }
        }
        if (f.laser) {
            if (const auto b = PlaceBeam(f.laser_from, f.laser_to, eye, kLaserWidth)) {
                add_art(kBeamAt, 0, 0, kBeamTexWidth, kBeamTexHeight, b->pose, b->width, b->length);
            }
            const float size = LaserDotSize(Input::Length(f.laser_to - eye.position));
            add_art(kDotAt, 0, 0, kLaserDotPixels, kLaserDotPixels,
                    {Input::FaceViewer(f.laser_to, eye.position, {0.0f, 1.0f, 0.0f}), f.laser_to},
                    size, size);
        }
    }

    drawn++;
    if (log_ns == 0 || f.time_ns - log_ns >= 10'000'000'000) {
        if (log_ns != 0) {
            LOG_INFO(Frontend, "xr: Full View: {}x{}, {:.1f} pictures a second, play space {}{}",
                     width, height,
                     drawn / (static_cast<double>(f.time_ns - log_ns) * 1e-9),
                     static_cast<int>(f.space), in_3d ? " in 3D" : "");
        }
        log_ns = f.time_ns;
        drawn = 0;
    }

    struct {
        vk::DescriptorSet set;
        vk::Pipeline pipeline;
        vk::Buffer vertices, indices, lamps;
        uint32_t count = 0;
        ScenePush push;
        SceneLook look;
        double seconds = 0.0;
    } place;
    if (in_3d) {
        place = {scene.set, scene.pipeline, scene.vertices.first, scene.indices.first, scene.lamps.first,
                 scene.index_count, PushFor(lens, eye, stand, scene.look, f.fog, seconds), scene.look,
                 seconds};
    }
    return [uploads = std::move(uploads), list = std::move(list), place, pass = pass,
            framebuffer = target.framebuffer, layout = layout, quads = quads, w = width, h = height,
            msaa = samples != vk::SampleCountFlagBits::e1](vk::CommandBuffer cmd) {
        for (const auto& upload : uploads) {
            upload(cmd);
        }
        if (place.count > 0) {
            const auto& eye = place.push.eye;
            WriteLamps(cmd, place.lamps, place.look, {eye[0], eye[1], eye[2]}, place.seconds);
        }
        constexpr auto stages =
            vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment;
        std::array<vk::ClearValue, 3> clear{};
        clear[0].color = vk::ClearColorValue{std::array<float, 4>{0, 0, 0, 1}};
        clear[1].depthStencil = vk::ClearDepthStencilValue{1.0f, 0};
        const vk::Rect2D area{{0, 0}, {w, h}};
        cmd.setViewport(0, vk::Viewport{0, 0, static_cast<float>(w), static_cast<float>(h), 0, 1});
        cmd.setScissor(0, area);
        cmd.beginRenderPass({.renderPass = pass,
                             .framebuffer = framebuffer,
                             .renderArea = area,
                             .clearValueCount = msaa ? 3u : 2u,
                             .pClearValues = clear.data()},
                            vk::SubpassContents::eInline);
        if (place.count > 0) {
            cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, place.pipeline);
            cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, layout, 0, place.set, {});
            cmd.bindVertexBuffers(0, place.vertices, vk::DeviceSize{0});
            cmd.bindIndexBuffer(place.indices, 0, vk::IndexType::eUint32);
            cmd.pushConstants(layout, stages, 0, sizeof(ScenePush), &place.push);
            cmd.drawIndexed(place.count, 1, 0, 0, 0);
        }
        if (!list.empty()) {
            cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, quads);
            for (const Quad& q : list) {
                cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, layout, 0, q.set, {});
                cmd.pushConstants(layout, stages, 0, sizeof(QuadPush), &q.push);
                cmd.draw((kSteps + 1) * 2, 1, 0, 0);
            }
        }
        cmd.endRenderPass();
    };
}

void SpectatorView::Impl::Release() {
    if (!device) {
        return;
    }
    DropWindow();
    DropScene();
    DropArt();
    device.destroyPipeline(quads);
    device.destroyShaderModule(quad_vert);
    device.destroyShaderModule(quad_frag);
    device.destroyPipelineLayout(layout);
    device.destroyRenderPass(pass);
    device.destroyDescriptorPool(set_pool);
    device.destroyDescriptorSetLayout(set_layout);
    device.destroySampler(clamp);
    device.destroySampler(repeat);
    quads = vk::Pipeline{};
    quad_vert = quad_frag = vk::ShaderModule{};
    layout = vk::PipelineLayout{};
    pass = vk::RenderPass{};
    set_pool = vk::DescriptorPool{};
    set_layout = vk::DescriptorSetLayout{};
    clamp = repeat = vk::Sampler{};
    camera.Reset();
    stand.placed = false;
    began_ns.reset();
    log_ns = 0;
    drawn = 0;
    device = vk::Device{};
}

SpectatorView::SpectatorView() : impl{std::make_unique<Impl>()} {}
SpectatorView::~SpectatorView() = default;

SpectatorView& SpectatorView::Get() {
    static SpectatorView view;
    return view;
}

namespace {
int64_t NowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
} // namespace

bool SpectatorView::Enabled() {
    return Common::FrameProduct::kPc && Settings::values.vr_spectator_view.GetValue();
}

void SpectatorView::Publish(SpectatorFeed&& feed) {
    {
        std::scoped_lock lock{impl->feed_mutex};
        impl->feed = std::move(feed);
    }
    impl->fed_ns = NowNs();
    VideoCore::SpectatorPainterSlot() = this;
}

void SpectatorView::Stop() {
    impl->fed_ns = 0;
}

bool SpectatorView::Wanted() const {
    return Enabled() && !impl->failed && NowNs() - impl->fed_ns < kStaleNs;
}

std::function<void(vk::CommandBuffer)> SpectatorView::Draw(const Target& target) {
    try {
        return impl->Draw(target);
    } catch (const std::exception& e) {
        LOG_ERROR(Frontend, "xr: Full View: {}; the PC window stays empty", e.what());
        impl->failed = true;
        target.finish();
        impl->Release();
        return {};
    }
}

void SpectatorView::Release() {
    impl->Release();
    impl->failed = false; // the next game may try again
}

} // namespace FrameXr::Vis
