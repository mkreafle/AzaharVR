// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <fmt/format.h>

#include "common/frame_test_switches.h"
#include "common/logging/log.h"
#include "common/settings.h"
#include "frame_xr/retired_swapchains.h"
#include "frame_xr/session.h"
#include "frame_xr/vis/scene_3d.h"
#include "frame_xr/vis/scene_draw.h"
#include "frame_xr/vis/town_renderer.h"
#include "frame_xr/xr_loader.h"
#include "video_core/renderer_vulkan/vk_shader_util.h"

namespace FrameXr::Vis {

namespace {

Input::Posef ToInput(const XrPosef& p) {
    return {{p.orientation.x, p.orientation.y, p.orientation.z, p.orientation.w},
            {p.position.x, p.position.y, p.position.z}};
}

float Number(const char* name, float otherwise, float least, float most) {
    const auto v = Common::FrameTestSwitches::Value(name);
    const float f = v ? static_cast<float>(std::atof(v->c_str())) : 0.0f;
    return f > 0.0f ? std::clamp(f, least, most) : otherwise;
}

} // namespace

struct TownRenderer::Impl {
    // Made on a thread of its own, when the scene is first wanted.
    PlaySpace space = PlaySpace::None;
    SceneLook look;
    TownMesh mesh;
    std::vector<uint8_t> textures;
    int tile_size = kTownTileSize;
    std::vector<uint32_t> vert_spv, frag_spv;
    std::thread loader;
    std::atomic<int> load_state{0}; ///< 0 not started, 1 at it, 2 done, 3 failed

    int state = 0; ///< 0 nothing on the GPU, 1 uploading, 2 live, 3 failed (this session)
    QueueLock* queue_lock = nullptr;
    vk::Device device;
    vk::PhysicalDevice physical;
    vk::Queue queue;
    vk::CommandPool pool;
    vk::CommandBuffer cmd;
    vk::Fence fence;
    std::vector<std::pair<vk::Buffer, vk::DeviceMemory>> buffers;
    std::vector<std::pair<vk::Image, vk::DeviceMemory>> images;
    std::vector<vk::ImageView> views;
    std::vector<vk::Framebuffer> framebuffers;
    std::vector<vk::ShaderModule> modules;
    vk::Buffer vertices, indices, lamps;
    vk::Sampler sampler;
    vk::DescriptorSetLayout set_layout;
    vk::DescriptorPool set_pool;
    vk::DescriptorSet set;
    vk::PipelineLayout layout;
    vk::RenderPass pass;
    vk::Pipeline pipeline;
    vk::QueryPool queries;
    double tick_ns = 1.0;
    uint32_t index_count = 0;
    vk::SampleCountFlagBits samples = vk::SampleCountFlagBits::e1;

    XrSwapchain swapchain = XR_NULL_HANDLE;
    uint32_t eye_w = 0, eye_h = 0;
    uint32_t image = 0;
    bool acquired = false; ///< `image` is ours, not drawn yet
    bool in_flight = false, has_image = false, fresh = false;
    ViewPose drawn, shown;
    XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
    std::array<XrCompositionLayerProjectionView, 2> eyes{
        {{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}, {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}}};
    bool ready = false;

    SceneStand stand;
    int64_t began_ns = 0;
    uint32_t refresh = 0;

    // For the log, every ten seconds.
    int64_t log_ns = 0;
    double gpu_sum = 0.0, gpu_most = 0.0;
    uint32_t gpu_n = 0, busy = 0, refreshes = 0;

    uint32_t Memory(uint32_t bits, vk::MemoryPropertyFlags want, vk::MemoryPropertyFlags also) {
        const auto props = physical.getMemoryProperties();
        for (const auto flags : {want | also, want}) {
            for (uint32_t i = 0; i < props.memoryTypeCount; i++) {
                if ((bits & (1u << i)) && (props.memoryTypes[i].propertyFlags & flags) == flags) {
                    return i;
                }
            }
        }
        throw std::runtime_error("no memory type");
    }
    std::pair<vk::Buffer, vk::DeviceMemory> Buffer(vk::DeviceSize size, vk::BufferUsageFlags usage,
                                                   vk::MemoryPropertyFlags mem) {
        const vk::Buffer b = device.createBuffer({.size = size, .usage = usage});
        const auto need = device.getBufferMemoryRequirements(b);
        const vk::DeviceMemory m = device.allocateMemory(
            {.allocationSize = need.size, .memoryTypeIndex = Memory(need.memoryTypeBits, mem, {})});
        buffers.emplace_back(b, m);
        device.bindBufferMemory(b, m, 0);
        return {b, m};
    }
    vk::Image Image(const vk::ImageCreateInfo& info, bool lazy) {
        const vk::Image image = device.createImage(info);
        const auto need = device.getImageMemoryRequirements(image);
        const vk::DeviceMemory m = device.allocateMemory(
            {.allocationSize = need.size,
             .memoryTypeIndex = Memory(need.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal,
                                       lazy ? vk::MemoryPropertyFlagBits::eLazilyAllocated
                                            : vk::MemoryPropertyFlags{})});
        images.emplace_back(image, m);
        device.bindImageMemory(image, m, 0);
        return image;
    }
    vk::ImageView View(vk::Image image, vk::Format format, vk::ImageAspectFlags aspect,
                       uint32_t levels = 1, uint32_t layers = 1) {
        views.push_back(device.createImageView({
            .image = image,
            .viewType = layers > 1 ? vk::ImageViewType::e2DArray : vk::ImageViewType::e2D,
            .format = format,
            .subresourceRange = {aspect, 0, levels, 0, layers},
        }));
        return views.back();
    }

    void Load(bool srgb);
    void Setup(Runtime& rt);
    void Upload();
    void Record(const ViewPose& at, uint32_t image, int mode, int64_t now_ns);
    void Finish();
    void Log(int64_t now_ns, int mode);
    void Destroy();
};

TownRenderer::TownRenderer() = default;

TownRenderer::~TownRenderer() {
    if (impl && impl->loader.joinable()) {
        impl->loader.join();
    }
}

int TownRenderer::Wanted() {
    const auto v = Common::FrameTestSwitches::Value("AZAHARFRAME_XR_TOWN");
    if (v) {
        return std::clamp(std::atoi(v->c_str()), 0, 2);
    }
    if (!Settings::values.vr_gun_play_space_3d.GetValue()) {
        return 0;
    }
    return Settings::values.vr_gun_play_space_fog.GetValue() ? 2 : 1;
}

void TownRenderer::Impl::Load(bool srgb) {
    const auto began = std::chrono::steady_clock::now();
    Scene3d scene = Make3dScene(space);
    mesh = std::move(scene.mesh);
    textures = std::move(scene.textures);
    look = scene.look;
    tile_size = scene.tile_size;
    CompileScene(look, srgb, vert_spv, frag_spv, tile_size);
    const bool ok = !vert_spv.empty() && !frag_spv.empty();
    LOG_INFO(Frontend, "xr: 3D play space {}: {} triangles in {:.2f} s{}",
             static_cast<int>(space), mesh.indices.size() / 3,
             std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(),
             ok ? "" : "; its shaders did not compile");
    load_state = ok ? 2 : 3;
}

void TownRenderer::Impl::Setup(Runtime& rt) {
    auto& xr = Xr();
    queue_lock = &rt.queue_lock;
    device = vk::Device{rt.vulkan->Device()};
    physical = vk::PhysicalDevice{rt.vulkan->PhysicalDevice()};
    queue = device.getQueue(rt.vulkan->QueueFamily(), 0);
    const auto format = static_cast<vk::Format>(rt.swapchain_format);

    uint32_t count = 0;
    xr.xrEnumerateViewConfigurationViews(rt.instance, rt.system,
                                         XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 0, &count,
                                         nullptr);
    std::vector<XrViewConfigurationView> config(count, {XR_TYPE_VIEW_CONFIGURATION_VIEW});
    xr.xrEnumerateViewConfigurationViews(rt.instance, rt.system,
                                         XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, count, &count,
                                         config.data());
    const auto limits = physical.getProperties().limits;
    const float scale = Number("AZAHARFRAME_XR_TOWN_SCALE", 0.8f, 0.3f, 1.5f);
    const uint32_t rec_w = count ? config[0].recommendedImageRectWidth : 2000;
    const uint32_t rec_h = count ? config[0].recommendedImageRectHeight : 2000;
    const float fits = std::min(
        scale, static_cast<float>(limits.maxImageDimension2D) / static_cast<float>(rec_w * 2));
    eye_w = std::max(200u, static_cast<uint32_t>(static_cast<float>(rec_w) * fits));
    eye_h = std::max(200u, static_cast<uint32_t>(static_cast<float>(rec_h) * fits));
    XrSwapchainCreateInfo sci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    sci.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
    sci.format = rt.swapchain_format;
    sci.sampleCount = 1;
    sci.width = eye_w * 2;
    sci.height = eye_h;
    sci.faceCount = sci.arraySize = sci.mipCount = 1;
    const XrResult r =
        queue_lock->With([&] { return xr.xrCreateSwapchain(rt.session, &sci, &swapchain); });
    if (XR_FAILED(r)) {
        swapchain = XR_NULL_HANDLE;
        throw std::runtime_error(std::string{"xrCreateSwapchain: "} + ResultName(r));
    }
    xr.xrEnumerateSwapchainImages(swapchain, 0, &count, nullptr);
    std::vector<XrSwapchainImageVulkan2KHR> list(count, {XR_TYPE_SWAPCHAIN_IMAGE_VULKAN2_KHR});
    xr.xrEnumerateSwapchainImages(swapchain, count, &count,
                                  reinterpret_cast<XrSwapchainImageBaseHeader*>(list.data()));

    if (Number("AZAHARFRAME_XR_TOWN_MSAA", 4.0f, 1.0f, 4.0f) >= 4.0f &&
        (limits.framebufferColorSampleCounts & vk::SampleCountFlagBits::e4) &&
        (limits.framebufferDepthSampleCounts & vk::SampleCountFlagBits::e4)) {
        samples = vk::SampleCountFlagBits::e4;
    }
    const bool msaa = samples != vk::SampleCountFlagBits::e1;
    // Far off is 180 m: 16 bits are too few.
    vk::Format depth = vk::Format::eD32Sfloat;
    if (!(physical.getFormatProperties(depth).optimalTilingFeatures &
          vk::FormatFeatureFlagBits::eDepthStencilAttachment)) {
        depth = vk::Format::eX8D24UnormPack32;
    }

    const auto attachment = [&](vk::Format f, vk::SampleCountFlagBits s, vk::AttachmentLoadOp load,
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
    std::vector<vk::AttachmentDescription> parts{
        attachment(format, samples, vk::AttachmentLoadOp::eClear,
                   msaa ? vk::AttachmentStoreOp::eDontCare : vk::AttachmentStoreOp::eStore,
                   colour_at),
        attachment(depth, samples, vk::AttachmentLoadOp::eClear, vk::AttachmentStoreOp::eDontCare,
                   depth_at)};
    if (msaa) {
        parts.push_back(attachment(format, vk::SampleCountFlagBits::e1,
                                   vk::AttachmentLoadOp::eDontCare, vk::AttachmentStoreOp::eStore,
                                   colour_at));
    }
    const vk::AttachmentReference colour_ref{0, colour_at}, depth_ref{1, depth_at},
        resolve_ref{2, colour_at};
    const vk::SubpassDescription subpass{
        .pipelineBindPoint = vk::PipelineBindPoint::eGraphics,
        .colorAttachmentCount = 1,
        .pColorAttachments = &colour_ref,
        .pResolveAttachments = msaa ? &resolve_ref : nullptr,
        .pDepthStencilAttachment = &depth_ref,
    };
    const vk::PipelineStageFlags stages = vk::PipelineStageFlagBits::eColorAttachmentOutput |
                                          vk::PipelineStageFlagBits::eEarlyFragmentTests |
                                          vk::PipelineStageFlagBits::eLateFragmentTests;
    const vk::SubpassDependency dependency{
        .srcSubpass = VK_SUBPASS_EXTERNAL,
        .dstSubpass = 0,
        .srcStageMask = stages,
        .dstStageMask = stages,
        .srcAccessMask = vk::AccessFlagBits::eDepthStencilAttachmentWrite,
        .dstAccessMask = vk::AccessFlagBits::eColorAttachmentWrite |
                         vk::AccessFlagBits::eDepthStencilAttachmentWrite |
                         vk::AccessFlagBits::eDepthStencilAttachmentRead,
    };
    pass = device.createRenderPass({
        .attachmentCount = static_cast<uint32_t>(parts.size()),
        .pAttachments = parts.data(),
        .subpassCount = 1,
        .pSubpasses = &subpass,
        .dependencyCount = 1,
        .pDependencies = &dependency,
    });

    const auto target = [&](vk::Format f, vk::ImageUsageFlags use, vk::ImageAspectFlags aspect) {
        return View(Image({.imageType = vk::ImageType::e2D,
                           .format = f,
                           .extent = {eye_w * 2, eye_h, 1},
                           .mipLevels = 1,
                           .arrayLayers = 1,
                           .samples = samples,
                           .tiling = vk::ImageTiling::eOptimal,
                           .usage = use | vk::ImageUsageFlagBits::eTransientAttachment},
                          true),
                    f, aspect);
    };
    const vk::ImageView depth_view = target(depth, vk::ImageUsageFlagBits::eDepthStencilAttachment,
                                            vk::ImageAspectFlagBits::eDepth);
    const vk::ImageView msaa_view =
        msaa ? target(format, vk::ImageUsageFlagBits::eColorAttachment,
                      vk::ImageAspectFlagBits::eColor)
             : vk::ImageView{};
    for (const auto& image : list) {
        const vk::ImageView v =
            View(vk::Image{image.image}, format, vk::ImageAspectFlagBits::eColor);
        const std::vector<vk::ImageView> all = msaa ? std::vector{msaa_view, depth_view, v}
                                                    : std::vector{v, depth_view};
        framebuffers.push_back(device.createFramebuffer({
            .renderPass = pass,
            .attachmentCount = static_cast<uint32_t>(all.size()),
            .pAttachments = all.data(),
            .width = eye_w * 2,
            .height = eye_h,
            .layers = 1,
        }));
    }

    const auto bindings = SceneBindings();
    set_layout = device.createDescriptorSetLayout(
        {.bindingCount = static_cast<uint32_t>(bindings.size()), .pBindings = bindings.data()});
    const std::array<vk::DescriptorPoolSize, 2> sizes{
        {{vk::DescriptorType::eCombinedImageSampler, 1}, {vk::DescriptorType::eUniformBuffer, 1}}};
    set_pool = device.createDescriptorPool({.maxSets = 1,
                                            .poolSizeCount = static_cast<uint32_t>(sizes.size()),
                                            .pPoolSizes = sizes.data()});
    const vk::PushConstantRange push{
        vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, 0, sizeof(ScenePush)};
    layout = device.createPipelineLayout({.setLayoutCount = 1,
                                          .pSetLayouts = &set_layout,
                                          .pushConstantRangeCount = 1,
                                          .pPushConstantRanges = &push});
    for (const auto& code : {vert_spv, frag_spv}) {
        modules.push_back(Vulkan::CompileSPV(code, device));
        if (!modules.back()) {
            throw std::runtime_error("shader modules");
        }
    }
    pipeline = ScenePipeline(device, modules[0], modules[1], layout, pass, samples);

    const uint32_t family = rt.vulkan->QueueFamily();
    pool = device.createCommandPool({.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
                                     .queueFamilyIndex = family});
    cmd = device
              .allocateCommandBuffers({.commandPool = pool,
                                       .level = vk::CommandBufferLevel::ePrimary,
                                       .commandBufferCount = 1})
              .front();
    fence = device.createFence({});
    const auto families = physical.getQueueFamilyProperties();
    if (family < families.size() && families[family].timestampValidBits >= 40) {
        queries = device.createQueryPool({.queryType = vk::QueryType::eTimestamp, .queryCount = 2});
        tick_ns = limits.timestampPeriod;
    }
    Upload();
    LOG_INFO(Frontend, "xr: 3D play space: {}x{} an eye, {}x MSAA", eye_w, eye_h,
             static_cast<int>(samples));
}

void TownRenderer::Impl::Upload() {
    const auto kSize = static_cast<uint32_t>(tile_size);
    constexpr uint32_t kLevels = kSceneLevels;
    std::vector<vk::BufferImageCopy> copies;
    const std::vector<uint8_t> bytes = SceneLevels(textures, tile_size, copies);
    const std::size_t vertex_at = bytes.size();
    const std::size_t vertex_n = mesh.vertices.size() * sizeof(TownVertex);
    const std::size_t index_n = mesh.indices.size() * sizeof(uint32_t);
    const auto [staging, memory] = Buffer(vertex_at + vertex_n + index_n,
                                          vk::BufferUsageFlagBits::eTransferSrc,
                                          vk::MemoryPropertyFlagBits::eHostVisible |
                                              vk::MemoryPropertyFlagBits::eHostCoherent);
    auto* const map = static_cast<uint8_t*>(device.mapMemory(memory, 0, VK_WHOLE_SIZE));
    std::memcpy(map, bytes.data(), bytes.size());
    std::memcpy(map + vertex_at, mesh.vertices.data(), vertex_n);
    std::memcpy(map + vertex_at + vertex_n, mesh.indices.data(), index_n);
    device.unmapMemory(memory);
    index_count = static_cast<uint32_t>(mesh.indices.size());

    const auto local = vk::MemoryPropertyFlagBits::eDeviceLocal;
    const auto into = vk::BufferUsageFlagBits::eTransferDst;
    vertices = Buffer(vertex_n, vk::BufferUsageFlagBits::eVertexBuffer | into, local).first;
    indices = Buffer(index_n, vk::BufferUsageFlagBits::eIndexBuffer | into, local).first;
    lamps = Buffer(sizeof(SceneLamps), vk::BufferUsageFlagBits::eUniformBuffer | into, local).first;
    const vk::Format format = vk::Format::eR8G8B8A8Srgb;
    const auto layers = static_cast<uint32_t>(kTownTextures);
    const vk::Image image = Image({.imageType = vk::ImageType::e2D,
                                   .format = format,
                                   .extent = {kSize, kSize, 1},
                                   .mipLevels = kLevels,
                                   .arrayLayers = layers,
                                   .samples = vk::SampleCountFlagBits::e1,
                                   .tiling = vk::ImageTiling::eOptimal,
                                   .usage = vk::ImageUsageFlagBits::eSampled |
                                            vk::ImageUsageFlagBits::eTransferDst},
                                  false);
    const vk::ImageView view =
        View(image, format, vk::ImageAspectFlagBits::eColor, kLevels, layers);
    sampler = device.createSampler({
        .magFilter = vk::Filter::eLinear,
        .minFilter = vk::Filter::eLinear,
        .mipmapMode = vk::SamplerMipmapMode::eLinear,
        .addressModeU = vk::SamplerAddressMode::eRepeat,
        .addressModeV = vk::SamplerAddressMode::eRepeat,
        .addressModeW = vk::SamplerAddressMode::eRepeat,
        .anisotropyEnable = false,
        .maxLod = VK_LOD_CLAMP_NONE,
    });
    set = device.allocateDescriptorSets(
                    {.descriptorPool = set_pool, .descriptorSetCount = 1, .pSetLayouts = &set_layout})
              .front();
    const vk::DescriptorImageInfo info{sampler, view, vk::ImageLayout::eShaderReadOnlyOptimal};
    device.updateDescriptorSets(
        vk::WriteDescriptorSet{.dstSet = set,
                               .dstBinding = 0,
                               .descriptorCount = 1,
                               .descriptorType = vk::DescriptorType::eCombinedImageSampler,
                               .pImageInfo = &info},
        {});
    PointLamps(device, set, lamps);

    cmd.begin({.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
    const auto barrier = [&](vk::ImageLayout a, vk::ImageLayout b, vk::AccessFlags src,
                             vk::AccessFlags dst, vk::PipelineStageFlags src_at,
                             vk::PipelineStageFlags dst_at) {
        const vk::ImageMemoryBarrier change{
            .srcAccessMask = src,
            .dstAccessMask = dst,
            .oldLayout = a,
            .newLayout = b,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image,
            .subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, kLevels, 0, layers},
        };
        cmd.pipelineBarrier(src_at, dst_at, {}, {}, {}, change);
    };
    barrier(vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal, {},
            vk::AccessFlagBits::eTransferWrite, vk::PipelineStageFlagBits::eTopOfPipe,
            vk::PipelineStageFlagBits::eTransfer);
    cmd.copyBufferToImage(staging, image, vk::ImageLayout::eTransferDstOptimal, copies);
    barrier(vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eShaderReadOnlyOptimal,
            vk::AccessFlagBits::eTransferWrite, vk::AccessFlagBits::eShaderRead,
            vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eFragmentShader);
    cmd.copyBuffer(staging, vertices, vk::BufferCopy{vertex_at, 0, vertex_n});
    cmd.copyBuffer(staging, indices, vk::BufferCopy{vertex_at + vertex_n, 0, index_n});
    const vk::MemoryBarrier drawn_from{.srcAccessMask = vk::AccessFlagBits::eTransferWrite,
                                       .dstAccessMask = vk::AccessFlagBits::eVertexAttributeRead |
                                                        vk::AccessFlagBits::eIndexRead};
    cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer,
                        vk::PipelineStageFlagBits::eVertexInput, {}, drawn_from, {}, {});
    cmd.end();
    const vk::SubmitInfo submit{.commandBufferCount = 1, .pCommandBuffers = &cmd};
    queue_lock->With([&] {
        queue.submit(submit, fence);
        return 0;
    });
    state = 1;
}

void TownRenderer::Impl::Record(const ViewPose& at, uint32_t image, int mode, int64_t now_ns) {
    cmd.reset();
    cmd.begin({.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
    if (queries) {
        cmd.resetQueryPool(queries, 0, 2);
        cmd.writeTimestamp(vk::PipelineStageFlagBits::eTopOfPipe, queries, 0);
    }
    const double seconds = static_cast<double>(now_ns - began_ns) * 1e-9;
    std::array<ScenePush, 2> push;
    for (std::size_t e = 0; e < 2; e++) {
        push[e] = PushFor(ProjectionOf(at.fov[e].angleLeft, at.fov[e].angleRight,
                                       at.fov[e].angleUp, at.fov[e].angleDown, 0.08f, 260.0f),
                          ToInput(at.eye[e]), stand, look, mode >= 2, seconds);
    }
    const auto middle = [&push](std::size_t i) { return (push[0].eye[i] + push[1].eye[i]) * 0.5f; };
    WriteLamps(cmd, lamps, look, {middle(0), middle(1), middle(2)}, seconds);
    std::array<vk::ClearValue, 3> clear{};
    clear[0].color = vk::ClearColorValue{std::array<float, 4>{0, 0, 0, 1}};
    clear[1].depthStencil = vk::ClearDepthStencilValue{1.0f, 0};
    cmd.beginRenderPass({.renderPass = pass,
                         .framebuffer = framebuffers[image],
                         .renderArea = {{0, 0}, {eye_w * 2, eye_h}},
                         .clearValueCount = samples != vk::SampleCountFlagBits::e1 ? 3u : 2u,
                         .pClearValues = clear.data()},
                        vk::SubpassContents::eInline);
    cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, layout, 0, set, {});
    cmd.bindVertexBuffers(0, vertices, vk::DeviceSize{0});
    cmd.bindIndexBuffer(indices, 0, vk::IndexType::eUint32);
    cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, pipeline);
    for (std::size_t e = 0; e < 2; e++) {
        const auto left = static_cast<int32_t>(eye_w * e);
        cmd.setViewport(0, vk::Viewport{static_cast<float>(left), 0, static_cast<float>(eye_w),
                                        static_cast<float>(eye_h), 0, 1});
        cmd.setScissor(0, vk::Rect2D{{left, 0}, {eye_w, eye_h}});
        cmd.pushConstants(layout,
                          vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, 0,
                          sizeof(ScenePush), &push[e]);
        cmd.drawIndexed(index_count, 1, 0, 0, 0);
    }
    cmd.endRenderPass();
    if (queries) {
        cmd.writeTimestamp(vk::PipelineStageFlagBits::eBottomOfPipe, queries, 1);
    }
    cmd.end();
}

/// Lets go of the picture in flight once the GPU is done with it.
void TownRenderer::Impl::Finish() {
    if (!in_flight || device.getFenceStatus(fence) != vk::Result::eSuccess) {
        return;
    }
    device.resetFences(fence);
    const XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    const XrResult r =
        queue_lock->With([&] { return Xr().xrReleaseSwapchainImage(swapchain, &ri); });
    in_flight = false;
    if (XR_SUCCEEDED(r)) {
        shown = drawn;
        has_image = fresh = true;
    }
    std::array<uint64_t, 2> t{};
    if (queries && device.getQueryPoolResults(queries, 0, 2, sizeof(t), t.data(), sizeof(uint64_t),
                                              vk::QueryResultFlagBits::e64) == vk::Result::eSuccess &&
        t[1] > t[0]) {
        const double ms = static_cast<double>(t[1] - t[0]) * tick_ns * 1e-6;
        gpu_sum += ms;
        gpu_most = std::max(gpu_most, ms);
        gpu_n++;
    }
}

void TownRenderer::Impl::Log(int64_t now_ns, int mode) {
    refreshes++;
    if (log_ns == 0) {
        log_ns = now_ns;
    }
    if (now_ns - log_ns < 10'000'000'000) {
        return;
    }
    LOG_INFO(Frontend,
             "xr: 3D play space {}: GPU {:.2f} ms a picture, {:.2f} at most; {} pictures in {} "
             "refreshes, {} still busy; {}x{} an eye, {}x MSAA",
             mode, gpu_n ? gpu_sum / gpu_n : 0.0, gpu_most, gpu_n, refreshes, busy, eye_w, eye_h,
             static_cast<int>(samples));
    log_ns = now_ns;
    gpu_sum = gpu_most = 0.0;
    gpu_n = busy = refreshes = 0;
}

void TownRenderer::Frame(Runtime& rt, const ViewPose& views, PlaySpace space,
                         const Input::PanelQuad& screen, int64_t now_ns) {
    const bool show = space != PlaySpace::None;
    if (!show && !impl) {
        return;
    }
    if (!impl) {
        impl = std::make_unique<Impl>();
    }
    Impl& m = *impl;
    m.ready = false;
    if (show && space != m.space && m.load_state != 1) {
        // Another scene: everything anew, as the player chose it in the menu or started a game.
        if (m.loader.joinable()) {
            m.loader.join(); // done: load_state says so
        }
        m.Destroy();
        m.space = space;
        m.state = 0;
        m.load_state = 0;
    }
    if (m.state == 3 || m.load_state == 3) {
        return;
    }
    if (m.load_state == 0) {
        m.load_state = 1;
        const bool srgb = rt.swapchain_format == VK_FORMAT_R8G8B8A8_SRGB ||
                          rt.swapchain_format == VK_FORMAT_B8G8R8A8_SRGB;
        m.loader = std::thread{[&m, srgb] { m.Load(srgb); }};
        return;
    }
    if (m.load_state == 1) {
        return;
    }
    try {
        if (m.state == 0) {
            if (show) {
                m.Setup(rt);
            }
            return;
        }
        if (m.state == 1) {
            if (m.device.getFenceStatus(m.fence) != vk::Result::eSuccess) {
                return;
            }
            m.device.resetFences(m.fence);
            m.device.destroyBuffer(m.buffers.front().first); // what it was copied from
            m.device.freeMemory(m.buffers.front().second);
            m.buffers.erase(m.buffers.begin());
            m.state = 2;
        }
        m.Finish();
        if (!show) {
            m.fresh = m.stand.placed = false;
            return;
        }
        if (m.began_ns == 0) {
            m.began_ns = now_ns;
        }
        const int mode = Wanted();
        const auto every = static_cast<uint32_t>(Number("AZAHARFRAME_XR_TOWN_EVERY", 1, 1, 8));
        const bool turn = m.refresh++ % every == 0 || !m.fresh;
        if (m.in_flight) {
            m.busy += turn ? 1 : 0;
        } else if (turn && views.valid && views.views_valid) {
            m.stand.Place(ToInput(views.head).position, screen);
            if (!m.acquired) {
                const XrSwapchainImageAcquireInfo ai{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
                m.acquired = XR_SUCCEEDED(m.queue_lock->With(
                    [&] { return Xr().xrAcquireSwapchainImage(m.swapchain, &ai, &m.image); }));
            }
            XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
            wi.timeout = 0; // else the next refresh tries again
            if (m.acquired && Xr().xrWaitSwapchainImage(m.swapchain, &wi) == XR_SUCCESS) {
                m.acquired = false;
                m.Record(views, m.image, mode, now_ns);
                const vk::SubmitInfo submit{.commandBufferCount = 1, .pCommandBuffers = &m.cmd};
                m.queue_lock->With([&] {
                    m.queue.submit(submit, m.fence);
                    return 0;
                });
                m.in_flight = true;
                m.drawn = views;
            }
        }
        m.Log(now_ns, mode);
    } catch (const std::exception& e) {
        LOG_ERROR(Frontend, "xr: 3D play space: {}; the flat one shows", e.what());
        m.Destroy();
        m.state = 3;
        return;
    }
    if (!m.has_image || !m.fresh) {
        return;
    }
    for (std::size_t e = 0; e < 2; e++) {
        m.eyes[e].pose = m.shown.eye[e];
        m.eyes[e].fov = m.shown.fov[e];
        m.eyes[e].subImage.swapchain = m.swapchain;
        m.eyes[e].subImage.imageRect = {
            {static_cast<int32_t>(m.eye_w * e), 0},
            {static_cast<int32_t>(m.eye_w), static_cast<int32_t>(m.eye_h)}};
    }
    m.layer.space = rt.local_space;
    m.layer.viewCount = 2;
    m.layer.views = m.eyes.data();
    m.ready = true;
}

const XrCompositionLayerBaseHeader* TownRenderer::Layer() const {
    return impl && impl->ready
               ? reinterpret_cast<const XrCompositionLayerBaseHeader*>(&impl->layer)
               : nullptr;
}

void TownRenderer::Impl::Destroy() {
    ready = has_image = fresh = stand.placed = acquired = false;
    if (!device) {
        return;
    }
    if (in_flight || state == 1) {
        static_cast<void>(device.waitForFences(fence, true, 1'000'000'000));
    }
    if (in_flight) {
        const XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
        queue_lock->With([&] { return Xr().xrReleaseSwapchainImage(swapchain, &ri); });
        in_flight = false;
    }
    try {
        queue_lock->With([&] { // the release may have sent work of the runtime's own
            queue.waitIdle();
            return 0;
        });
    } catch (const std::exception& e) {
        LOG_ERROR(Frontend, "xr: waiting for the GPU before the 3D play space goes: {}", e.what());
    }
    for (const auto f : framebuffers) {
        device.destroyFramebuffer(f);
    }
    for (const auto v : views) {
        device.destroyImageView(v);
    }
    for (const auto& [image, memory] : images) {
        device.destroyImage(image);
        device.freeMemory(memory);
    }
    for (const auto& [buffer, memory] : buffers) {
        device.destroyBuffer(buffer);
        device.freeMemory(memory);
    }
    for (const auto s : modules) {
        device.destroyShaderModule(s);
    }
    device.destroyPipeline(pipeline);
    device.destroyPipelineLayout(layout);
    device.destroyRenderPass(pass);
    device.destroyDescriptorPool(set_pool);
    device.destroyDescriptorSetLayout(set_layout);
    device.destroySampler(sampler);
    device.destroyQueryPool(queries);
    device.destroyFence(fence);
    device.destroyCommandPool(pool);
    if (swapchain != XR_NULL_HANDLE) {
        RetiredSwapchains::Note(reinterpret_cast<uint64_t>(swapchain));
        queue_lock->With([&] { return Xr().xrDestroySwapchain(swapchain); });
        swapchain = XR_NULL_HANDLE;
    }
    framebuffers.clear();
    views.clear();
    images.clear();
    buffers.clear();
    modules.clear();
    pipeline = vk::Pipeline{};
    layout = vk::PipelineLayout{};
    pass = vk::RenderPass{};
    set_pool = vk::DescriptorPool{};
    set_layout = vk::DescriptorSetLayout{};
    sampler = vk::Sampler{};
    queries = vk::QueryPool{};
    fence = vk::Fence{};
    pool = vk::CommandPool{};
    samples = vk::SampleCountFlagBits::e1;
    device = vk::Device{};
}

void TownRenderer::DestroyXr() {
    if (impl) {
        impl->Destroy();
        impl->state = 0;
    }
}

} // namespace FrameXr::Vis
