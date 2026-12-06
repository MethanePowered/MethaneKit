/******************************************************************************

Copyright 2019-2022 Evgeny Gorodetskiy

Licensed under the Apache License, Version 2.0 (the "License"),
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

*******************************************************************************

FILE: Methane/Graphics/Vulkan/RenderContext.cpp
Vulkan implementation of the render context interface.

******************************************************************************/

#include <Methane/Graphics/Vulkan/RenderContext.h>
#include <Methane/Graphics/Vulkan/Device.h>
#include <Methane/Graphics/Vulkan/System.h>
#include <Methane/Graphics/Vulkan/CommandQueue.h>
#include <Methane/Graphics/Vulkan/Shader.h>
#include <Methane/Graphics/Vulkan/Program.h>
#include <Methane/Graphics/Vulkan/RenderPass.h>
#include <Methane/Graphics/Vulkan/RenderState.h>
#include <Methane/Graphics/Vulkan/RenderPattern.h>
#include <Methane/Graphics/Vulkan/Buffer.h>
#include <Methane/Graphics/Vulkan/Texture.h>
#include <Methane/Graphics/Vulkan/Sampler.h>
#include <Methane/Graphics/Vulkan/ICommandList.h>
#include <Methane/Graphics/Vulkan/Platform.h>
#include <Methane/Graphics/Vulkan/Types.h>
#include <Methane/Graphics/Vulkan/Utils.hpp>
#include <Methane/Instrumentation.h>

#include <fmt/format.h>
#include <magic_enum/magic_enum.hpp>
#include <sstream>
#include <ranges>
#include <algorithm>
#include <cassert>
#include <mutex>

namespace Methane::Graphics::Vulkan
{

static constexpr uint64_t g_image_acquire_timeout_ns = 1000000000ULL; // 1 second

// Maximum number of vkAcquireNextImageKHR retries on timeout or after a swapchain reset.
static constexpr uint32_t g_max_image_acquire_attempts = 3U;

#ifndef __APPLE__

RenderContext::RenderContext(const Methane::Platform::AppEnvironment& app_env, Device& device,
                                 tf::Executor& parallel_executor, const Rhi::RenderContextSettings& settings)
    : Context<Base::RenderContext>(device, parallel_executor, settings)
    , m_app_env(app_env)
    , m_vk_device(device.GetNativeDevice())
    , m_vk_unique_surface(Platform::CreateVulkanSurfaceForWindow(static_cast<System&>(Rhi::ISystem::Get()).GetNativeInstance(), app_env))
{ }

RenderContext::~RenderContext()
{
    META_FUNCTION_TASK();
    TryRelease();
}

#endif // #ifndef __APPLE__

[[nodiscard]] Ptr<Rhi::ITexture> RenderContext::CreateTexture(const Rhi::TextureSettings& settings) const
{
    META_FUNCTION_TASK();
    if (settings.type == Rhi::TextureType::FrameBuffer)
         return std::make_shared<Texture>(*this, settings, settings.frame_index_opt.value());

    return Context::CreateTexture(settings);
}

Ptr<Rhi::IRenderState> RenderContext::CreateRenderState(const Rhi::RenderStateSettings& settings) const
{
    META_FUNCTION_TASK();
    return std::make_shared<RenderState>(*this, settings);
}

Ptr<Rhi::IRenderPattern> RenderContext::CreateRenderPattern(const Rhi::RenderPatternSettings& settings)
{
    META_FUNCTION_TASK();
    return std::make_shared<RenderPattern>(*this, settings);
}

void RenderContext::Release()
{
    META_FUNCTION_TASK();

    // GPU has to be idle before anything is destroyed, and it is waited for while the context
    // still owns its command queues, which are released by the base context implementation below.
    WaitForGpu(WaitFor::RenderComplete);

    // Base context release emits IContextCallback::OnContextReleased, in response to which the application
    // destroys frame-buffer textures along with the image views and framebuffers created from swap-chain images.
    Context<Base::RenderContext>::Release();

    // Presentable images are owned by the swap-chain, so it may be destroyed only after all objects
    // created from those images have been destroyed by the context release above.
    DestroyNativeSwapchainResources();
}

bool RenderContext::TryRelease()
{
    META_FUNCTION_TASK();
    try
    {
        RenderContext::Release();
    }
    catch(const std::exception& e)
    {
        META_UNUSED(e);
        META_LOG("WARNING: Unexpected error during RenderContext release: {}", e.what());
        assert(false);
        return false;
    }
    return true;
}

bool RenderContext::SetName(std::string_view name)
{
    META_FUNCTION_TASK();
    if (!Context::SetName(name))
        return false;

    ResetNativeObjectNames();
    return true;
}

void RenderContext::Initialize(Base::Device& device, bool is_callback_emitted)
{
    META_FUNCTION_TASK();
    SetDevice(device);

    // Context can be re-initialized with another device when the rendering device is switched in runtime,
    // so the cached native device handle has to be updated before creating any device-owned objects below,
    // otherwise the swap-chain and frame semaphores would be created with the previously used device.
    const bool is_device_changed = static_cast<Device&>(device).GetNativeDevice() != m_vk_device;
    m_vk_device = static_cast<Device&>(device).GetNativeDevice();

    // NOTE: VULKAN_HPP_DEFAULT_DISPATCHER is intentionally NOT specialized with this render context device,
    //       see the detailed explanation in Device::Initialize(). The global dispatcher keeps the
    //       instance-level loader trampolines, which dispatch correctly on multi-GPU systems.
    if (is_device_changed)
    {
        PrimeSurfacePresentation();
    }

    InitializeNativeSwapchain();
    Context<Base::RenderContext>::Initialize(device, is_callback_emitted);
}

void RenderContext::WaitForGpu(WaitFor wait_for)
{
    META_FUNCTION_TASK();
    Context<Base::RenderContext>::WaitForGpu(wait_for);

    std::optional<Data::Index> frame_buffer_index;
    Rhi::CommandListType cl_type = Rhi::CommandListType::Render;
    switch (wait_for)
    {
    using enum WaitFor;
    case RenderComplete:    m_vk_device.waitIdle(); break;
    case FramePresented:    frame_buffer_index = GetFrameBufferIndex(); break;
    case ResourcesUploaded: cl_type = Rhi::CommandListType::Transfer; break;
    default: META_UNEXPECTED(wait_for);
    }

    GetVulkanDefaultCommandQueue(cl_type).WaitUntilCompleted(frame_buffer_index);

    std::scoped_lock lock_guard(m_vk_deferred_release_pipelines_mutex);
    m_vk_deferred_release_pipelines.clear();
}

bool RenderContext::ReadyToRender() const
{
    META_FUNCTION_TASK();
    return true;
}

void RenderContext::Resize(const FrameSize& frame_size)
{
    META_FUNCTION_TASK();
    ReleaseNativeSwapchainResources();

    Context<Base::RenderContext>::Resize(frame_size);

    try
    {
#ifdef __ANDROID__
        // NOTE: Android samples the geometry and the display transform of the native window when the window
        //       surface is created and keeps reporting them as the capabilities of that surface, so that the
        //       surface of a rotated display keeps reporting the extent and the transform the window had
        //       before the rotation, while the application view is already resized to the new ones. The
        //       swapchain created from those stale capabilities would get the images of the previous
        //       orientation, which the frame buffer textures and the render passes of the new frame size
        //       would then be created for, breaking the requirement for a frame buffer to be no larger than
        //       its attachments (VUID-VkFramebufferCreateInfo-pAttachments-00882) and hanging the GPU.
        //       The surface is re-created for the very same window to sample them anew. This is done on
        //       Android only, where the window surface is the only one sampling its window once: the
        //       capabilities of a desktop window surface follow the geometry of its window.
        if (IsNativeSurfaceExtentOutdated(frame_size))
        {
            ResetNativeSurface();

            // The window geometry can still be in flux, for example when the display is rotated again while
            // the previous rotation is being applied, so that rendering is stopped until the application view
            // is resized once more instead of creating a swapchain which does not match the render context.
            if (IsNativeSurfaceExtentOutdated(frame_size))
                throw Methane::Platform::AppViewResizeRequiredError();
        }
#endif

        InitializeNativeSwapchain();
    }
    catch(const vk::SurfaceLostKHRError&)
    {
        // The window the surface was created for no longer exists, which happens on Android where the
        // native window is destroyed every time the application goes to the background and is created
        // anew when it returns to the foreground, so that the surface is re-created for the current
        // window of the application environment the same way as it is done in GetNextFrameBufferIndex().
        // NOTE: swapchain resources are released once again, because the loss of the surface can also be
        //       reported by the acquisition of the first image done by InitializeNativeSwapchain() after
        //       it has already created a new swapchain from that surface, which has to be destroyed
        //       before the surface itself (VUID-vkDestroySurfaceKHR-surface-01266).
        ReleaseNativeSwapchainResources();
        ResetNativeSurface();
        InitializeNativeSwapchain();
    }

    UpdateFrameBufferIndex();
}

void RenderContext::Present()
{
    META_FUNCTION_TASK();
    META_SCOPE_TIMER("RenderContextDX::Present");
    Context<Base::RenderContext>::Present();

    auto& render_command_queue = static_cast<CommandQueue&>(GetRenderCommandKit().GetQueue());

    // Present frame to screen
    const uint32_t image_index = GetFrameBufferIndex();
    const vk::PresentInfoKHR present_info(
        render_command_queue.GetWaitForFrameExecutionCompleted(image_index).semaphores,
        GetNativeSwapchain(), image_index
    );

    vk::Result present_result = vk::Result::eSuccess;
    try
    {
        std::scoped_lock queue_guard(render_command_queue.GetNativeQueueMutex());
        present_result = render_command_queue.GetNativeQueue().presentKHR(present_info);
    }
    catch(const vk::OutOfDateKHRError&)
    {
        throw Methane::Platform::AppViewResizeRequiredError();
    }

    if (present_result != vk::Result::eSuccess && present_result != vk::Result::eSuboptimalKHR)
        throw InvalidArgumentException<vk::Result>(std::source_location::current(), "present_result", present_result,
                                                   "failed to present frame image on screen");

    render_command_queue.ResetWaitForFrameExecution(image_index);

    Context<Base::RenderContext>::OnCpuPresentComplete();
    UpdateFrameBufferIndex();
}

#ifndef __APPLE__

bool RenderContext::SetVSyncEnabled(bool vsync_enabled)
{
    META_FUNCTION_TASK();
    if (Base::RenderContext::SetVSyncEnabled(vsync_enabled))
    {
        ResetNativeSwapchain();
        return true;
    }
    return false;
}

#endif // # !defined(__APPLE__)

bool RenderContext::SetFrameBuffersCount(uint32_t frame_buffers_count)
{
    META_FUNCTION_TASK();
    if (Base::RenderContext::SetFrameBuffersCount(frame_buffers_count))
    {
        ResetNativeSwapchain();
        return true;
    }
    return false;
}

const vk::Image& RenderContext::GetNativeFrameImage(uint32_t frame_buffer_index) const
{
    META_FUNCTION_TASK();
    META_CHECK_LESS(frame_buffer_index, m_vk_frame_images.size());
    return m_vk_frame_images[frame_buffer_index];
}

const vk::Semaphore& RenderContext::GetNativeFrameImageAvailableSemaphore() const
{
    META_FUNCTION_TASK();
    return GetNativeFrameImageAvailableSemaphore(GetFrameBufferIndex());
}

const vk::Semaphore& RenderContext::GetNativeFrameImageAvailableSemaphore(uint32_t frame_buffer_index) const
{
    META_FUNCTION_TASK();
    META_CHECK_LESS(frame_buffer_index, m_vk_frame_image_available_semaphores.size());
    return m_vk_frame_image_available_semaphores[frame_buffer_index];
}

const vk::Semaphore& RenderContext::GetNativeFrameImageAvailableSemaphore(Opt<uint32_t> frame_buffer_index_opt) const
{
    return frame_buffer_index_opt ? GetNativeFrameImageAvailableSemaphore(*frame_buffer_index_opt)
                                  : GetNativeFrameImageAvailableSemaphore();
}

uint32_t RenderContext::GetNextFrameBufferIndex()
{
    META_FUNCTION_TASK();
    // Acquire next frame image with signalling GPU semaphore when image will be acquired
    uint32_t next_image_index = 0;
    uint32_t frame_sync_index = 0;
    for (uint32_t acquire_attempt = 0U;; ++acquire_attempt)
    {
        // NOTE: frame-sync pool is destroyed and re-created together with the swapchain, so the ring slot
        // has to be taken anew on every attempt, because a swapchain reset done in the retry branches below
        // invalidates all references to the pool elements taken before it.
        frame_sync_index = Base::RenderContext::GetFrameIndex() % m_frame_sync_pool.size();
        FrameSync& curr_frame_sync = m_frame_sync_pool[frame_sync_index];

        // The image-available semaphore in this ring slot was last signalled for the render submission
        // targeting frame 'consumer_frame_index'. Vulkan requires that a binary semaphore passed to
        // acquireNextImageKHR must not have any pending signal or wait operations, so we have to wait
        // until the GPU has actually finished that submission (not just until it was acquired) before
        // it can be safely signalled again here (VUID-vkAcquireNextImageKHR-semaphore-01779).
        if (curr_frame_sync.consumer_frame_index.has_value())
        {
            GetVulkanDefaultCommandQueue(Rhi::CommandListType::Render).WaitUntilCompleted(curr_frame_sync.consumer_frame_index);
        }

        const vk::Result image_acquire_result = m_vk_device.acquireNextImageKHR(GetNativeSwapchain(),
                                                                               g_image_acquire_timeout_ns,
                                                                               curr_frame_sync.vk_unique_semaphore.get(),
                                                                               {},
                                                                               &next_image_index);
        bool retry_acquire = false;
        switch (image_acquire_result)
        {
        using enum vk::Result;
        case eSuccess:
        case eSuboptimalKHR:
            break;

        case eErrorSurfaceLostKHR:
            // NOTE: the swapchain created for the lost surface has to be destroyed before the surface itself
            // (VUID-vkDestroySurfaceKHR-surface-01266), which is why ReleaseNativeSwapchainResources() is called
            // before ResetNativeSurface(). Swapchain resources are released and re-initialized directly instead
            // of calling ResetNativeSwapchain(), because the latter calls UpdateFrameBufferIndex(), which would
            // re-enter this function recursively.
            ReleaseNativeSwapchainResources();
            ResetNativeSurface();
            InitializeNativeSwapchain();
            // Image was not acquired, and it has to be taken from the newly created swapchain.
            retry_acquire = true;
            break;

        case eErrorOutOfDateKHR:
            // Swapchain no longer matches the surface properties, which happens for example after the
            // device rotation on Android: rendering is stopped until the application view is resized,
            // the same way as it is done for the vk::OutOfDateKHRError thrown from Present() below.
            throw Methane::Platform::AppViewResizeRequiredError();

        case eTimeout:
        case eNotReady:
            // No presentable image became available in time. Vulkan guarantees that the semaphore is left
            // untouched in this case (VUID-vkAcquireNextImageKHR-semaphore-01780), so it can be reused as is.
            retry_acquire = true;
            break;

        default:
            throw InvalidArgumentException<vk::Result>(std::source_location::current(), "image_acquire_result",
                                                      image_acquire_result, "failed to acquire next image");
        }

        if (!retry_acquire)
            break;

        if (acquire_attempt >= g_max_image_acquire_attempts)
            throw InvalidArgumentException<vk::Result>(std::source_location::current(), "image_acquire_result",
                                                      image_acquire_result, "failed to acquire next image in several attempts");
    }

    FrameSync& curr_frame_sync = m_frame_sync_pool[frame_sync_index];
    const uint32_t next_frame_index = next_image_index % Base::RenderContext::GetSettings().frame_buffers_count;
    m_vk_frame_image_available_semaphores[next_frame_index] = curr_frame_sync.vk_unique_semaphore.get();
    curr_frame_sync.consumer_frame_index = next_frame_index;

    return next_frame_index;
}

vk::SurfaceFormatKHR RenderContext::ChooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& available_formats) const
{
    META_FUNCTION_TASK();

    static constexpr vk::ColorSpaceKHR s_required_color_space  = vk::ColorSpaceKHR::eSrgbNonlinear;
    const vk::Format required_color_format = TypeConverter::PixelFormatToVulkan(GetSettings().color_format);

    const auto format_it = std::ranges::find_if(available_formats,
                                        [required_color_format](const vk::SurfaceFormatKHR& format)
                                        { return format.format == required_color_format &&
                                                 format.colorSpace == s_required_color_space; });
    if (format_it == available_formats.end())
        throw Rhi::IContext::IncompatibleException(fmt::format("{} surface format with {} color space is not available for window surface.",
                                                         magic_enum::enum_name(GetSettings().color_format), magic_enum::enum_name(s_required_color_space)));

    return *format_it;
}

vk::PresentModeKHR RenderContext::ChooseSwapPresentMode(const std::vector<vk::PresentModeKHR>& available_present_modes) const
{
    META_FUNCTION_TASK();
    // NOTE: Mailbox is preferred over Immediate when V-Sync is disabled, because it presents the most recent
    //       frame without tearing. On hybrid-GPU systems this has a known driver-side cost: after the rendering
    //       device has been switched in runtime and another physical device has presented to this window surface,
    //       Mailbox presentation is demoted to a path limited to twice the display refresh rate, and nothing
    //       restores it (swap-chain re-creation, context reset, surface re-creation and window re-positioning were
    //       all measured to have no effect), while Immediate keeps presenting at the full rate. This is a frame
    //       rate difference only: frames rendered above the refresh rate are discarded by Mailbox in any case,
    //       so the displayed image is the same, and tearing-free presentation is kept as the default behavior.
    const std::vector<vk::PresentModeKHR> required_present_modes = GetSettings().vsync_enabled
        ? std::vector<vk::PresentModeKHR>{ vk::PresentModeKHR::eFifoRelaxed, vk::PresentModeKHR::eFifo }
        : std::vector<vk::PresentModeKHR>{ vk::PresentModeKHR::eMailbox,     vk::PresentModeKHR::eImmediate };

    std::optional<vk::PresentModeKHR> present_mode_opt;
    for (vk::PresentModeKHR required_present_mode : required_present_modes)
    {
        const auto present_mode_it = std::ranges::find_if(available_present_modes,
                                                  [required_present_mode](const vk::PresentModeKHR& present_mode)
                                                  { return present_mode == required_present_mode; });

        if (present_mode_it != available_present_modes.end())
        {
            present_mode_opt = required_present_mode;
            break;
        }
    }

    if (!present_mode_opt)
    {
        std::stringstream ss;
        for (vk::PresentModeKHR required_present_mode : required_present_modes)
        {
            ss << " " << magic_enum::enum_name(required_present_mode);
        }
        throw Rhi::IContext::IncompatibleException(fmt::format("None of required present modes ({}) is available for window surface.", ss.str()));
    }

    return *present_mode_opt;
}

vk::Extent2D RenderContext::ChooseSwapExtent(const vk::SurfaceCapabilitiesKHR& surface_caps) const
{
    META_FUNCTION_TASK();
    if (surface_caps.currentExtent.width != std::numeric_limits<uint32_t>::max())
        return surface_caps.currentExtent;

    const FrameSize&    frame_size = GetSettings().frame_size;
    const vk::Extent2D& min_extent = surface_caps.minImageExtent;
    const vk::Extent2D& max_extent = surface_caps.maxImageExtent;

    // Upper bounds are taken as max(min, max) to keep std::clamp well-defined
    // in case of a driver reporting inconsistent surface capabilities.
    return vk::Extent2D(
        std::clamp(frame_size.GetWidth(),  min_extent.width,  std::max(min_extent.width,  max_extent.width)),
        std::clamp(frame_size.GetHeight(), min_extent.height, std::max(min_extent.height, max_extent.height))
    );
}

#ifdef __ANDROID__

bool RenderContext::IsNativeSurfaceExtentOutdated(const FrameSize& frame_size) const
{
    META_FUNCTION_TASK();
    const vk::SurfaceCapabilitiesKHR surface_caps = GetVulkanDevice().GetNativePhysicalDevice().getSurfaceCapabilitiesKHR(GetNativeSurface());

    // The extent of a surface which leaves the choice of the swapchain size to the application can not be
    // outdated: ChooseSwapExtent() takes the frame size of the render context itself for such a surface.
    if (surface_caps.currentExtent.width == std::numeric_limits<uint32_t>::max())
        return false;

    return surface_caps.currentExtent.width  != frame_size.GetWidth() ||
           surface_caps.currentExtent.height != frame_size.GetHeight();
}

#endif // __ANDROID__

vk::SurfaceTransformFlagBitsKHR RenderContext::ChooseSwapPreTransform(const vk::SurfaceCapabilitiesKHR& surface_caps)
{
    META_FUNCTION_TASK();

    // NOTE: the pre-transform of a swapchain tells the presentation engine which transform the application
    //       has already applied to the rendered content itself. Android reports the rotation of the display
    //       as the current transform of the window surface, which is not the identity one as soon as the
    //       device is rotated, while Methane renders in the coordinates of the application view and applies
    //       no rotation of its own, so that creating the swapchain with the current transform would present
    //       the content rotated. The identity transform is requested instead whenever the surface supports
    //       it, which leaves the rotation to the presentation engine, and the current transform is used only
    //       as a fallback for a surface which does not support the identity one. The current transform of a
    //       desktop window surface is the identity one, so that nothing changes on the other platforms.
    if (surface_caps.supportedTransforms & vk::SurfaceTransformFlagBitsKHR::eIdentity)
        return vk::SurfaceTransformFlagBitsKHR::eIdentity;

    return surface_caps.currentTransform;
}

vk::CompositeAlphaFlagBitsKHR RenderContext::ChooseSwapCompositeAlpha(const vk::SurfaceCapabilitiesKHR& surface_caps)
{
    META_FUNCTION_TASK();

    // NOTE: the composite alpha of a swapchain tells the presentation engine how to blend the presented
    //       content with the rest of the content of the window system. Methane presents opaque frames, so
    //       that the opaque mode is requested whenever the surface supports it, which every desktop window
    //       surface does. The window surface of Android supports the inherit mode alone, which leaves the
    //       blending to the window system, where the Native Activity window is opaque anyway, so that the
    //       first supported mode is requested as a fallback instead of the unsupported opaque one.
    using enum vk::CompositeAlphaFlagBitsKHR;
    for (const vk::CompositeAlphaFlagBitsKHR composite_alpha : { eOpaque, eInherit, ePreMultiplied, ePostMultiplied })
    {
        if (surface_caps.supportedCompositeAlpha & composite_alpha)
            return composite_alpha;
    }

    META_UNEXPECTED_RETURN_DESCR(static_cast<uint32_t>(surface_caps.supportedCompositeAlpha),
                                 eOpaque, "window surface supports no known composite alpha mode");
}

RenderContext::NativeSwapchain RenderContext::CreateNativeSwapchain(Opt<vk::PresentModeKHR> forced_present_mode_opt) const
{
    META_FUNCTION_TASK();

    if (const uint32_t present_queue_family_index = GetVulkanDevice().GetQueueFamilyReservation(Rhi::CommandListType::Render).GetFamilyIndex();
        !GetVulkanDevice().GetNativePhysicalDevice().getSurfaceSupportKHR(present_queue_family_index, GetNativeSurface()))
    {
        throw Rhi::IContext::IncompatibleException("Device does not support presentation to the window surface.");
    }

    const Device::SwapChainSupport swap_chain_support  = GetVulkanDevice().GetSwapChainSupportForSurface(GetNativeSurface());
    const vk::SurfaceFormatKHR     swap_surface_format = ChooseSwapSurfaceFormat(swap_chain_support.formats);
    const vk::Extent2D             swap_extent         = ChooseSwapExtent(swap_chain_support.capabilities);
    const vk::PresentModeKHR       swap_present_mode   = forced_present_mode_opt // NOSONAR - can not use value_or here
                                                       ? *forced_present_mode_opt
                                                       : ChooseSwapPresentMode(swap_chain_support.present_modes);

    uint32_t image_count = std::max(swap_chain_support.capabilities.minImageCount, GetSettings().frame_buffers_count);
    if (swap_chain_support.capabilities.maxImageCount && image_count > swap_chain_support.capabilities.maxImageCount)
    {
        image_count = swap_chain_support.capabilities.maxImageCount;
    }

    return NativeSwapchain{
        m_vk_device.createSwapchainKHRUnique(
            vk::SwapchainCreateInfoKHR(
                vk::SwapchainCreateFlagsKHR(),
                GetNativeSurface(),
                image_count,
                swap_surface_format.format,
                swap_surface_format.colorSpace,
                swap_extent,
                1,
                vk::ImageUsageFlagBits::eColorAttachment,
                vk::SharingMode::eExclusive, 0, nullptr,
                ChooseSwapPreTransform(swap_chain_support.capabilities),
                ChooseSwapCompositeAlpha(swap_chain_support.capabilities),
                swap_present_mode,
                true
            )
        ),
        swap_surface_format.format,
        swap_extent,
        image_count
    };
}

void RenderContext::ResetNativeSurface()
{
    META_FUNCTION_TASK();
    // NOTE: reset() is used instead of release() used here before, which only gave up the handle ownership,
    //       leaking the surface object and leaving it bound to the window it was created for.
    m_vk_unique_surface.reset();
    m_vk_unique_surface = Platform::CreateVulkanSurfaceForWindow(static_cast<System&>(Rhi::ISystem::Get()).GetNativeInstance(), m_app_env);
}

void RenderContext::InitializeNativeSwapchain()
{
    META_FUNCTION_TASK();

    NativeSwapchain native_swapchain = CreateNativeSwapchain();
    m_vk_unique_swapchain = std::move(native_swapchain.vk_unique_swapchain);
    m_vk_frame_format     = native_swapchain.format;
    m_vk_frame_extent     = native_swapchain.extent;
    m_vk_frame_images     = m_vk_device.getSwapchainImagesKHR(GetNativeSwapchain());

    // Guard against a swapchain which reports no images at all: frame buffers count would be invalidated to zero,
    // leaving the context without any frame synchronization semaphores and failing in an obscure way much later.
    META_CHECK_NOT_ZERO_DESCR(m_vk_frame_images.size(),
                              "swapchain was created with {} images, but no swapchain images were returned by the device",
                              native_swapchain.requested_image_count);

    if (m_vk_frame_images.size() != GetSettings().frame_buffers_count)
        InvalidateFrameBuffersCount(static_cast<uint32_t>(m_vk_frame_images.size()));

    // Create frame semaphores in pool
    const uint32_t frame_buffers_count = GetSettings().frame_buffers_count;
    m_frame_sync_pool.resize(frame_buffers_count);
    for(FrameSync& frame_sync : m_frame_sync_pool)
    {
        if (!frame_sync.vk_unique_semaphore)
            frame_sync.vk_unique_semaphore = m_vk_device.createSemaphoreUnique(vk::SemaphoreCreateInfo());

        frame_sync.consumer_frame_index.reset();
    }

    // Image available semaphores are assigned from frame semaphores in GetNextFrameBufferIndex
    m_vk_frame_image_available_semaphores.resize(frame_buffers_count);

    // Acquire first image from swapchain
    const vk::UniqueFence first_image_fence = m_vk_device.createFenceUnique(vk::FenceCreateInfo());
    uint32_t first_image_index = 0U;
    try
    {
        const vk::ResultValue<uint32_t> first_image_acquire_result = m_vk_device.acquireNextImageKHR(GetNativeSwapchain(), std::numeric_limits<uint64_t>::max(), {}, first_image_fence.get());
        META_CHECK_EQUAL_DESCR(first_image_acquire_result.result, vk::Result::eSuccess, "failed to acquire first image of the just created swapchain");
        first_image_index = first_image_acquire_result.value;
    }
    catch(const vk::OutOfDateKHRError&)
    {
        // Surface properties no longer match the swapchain which has just been created from them, which
        // happens for example when the device is rotated again while the view is being resized, so that
        // the resize of the application view is requested the same way as it is done for the same error
        // in GetNextFrameBufferIndex() and in Present() instead of failing the swapchain initialization.
        throw Methane::Platform::AppViewResizeRequiredError();
    }
    InvalidateFrameBufferIndex(first_image_index);

    const vk::Result wait_first_image_result = m_vk_device.waitForFences(first_image_fence.get(), true, std::numeric_limits<uint64_t>::max());
    META_CHECK_EQUAL_DESCR(wait_first_image_result, vk::Result::eSuccess, "failed to wait for acquiring first image of the just created swapchain");

    ResetNativeObjectNames();

    Data::Emitter<IRenderContextCallback>::Emit(&IRenderContextCallback::OnRenderContextSwapchainChanged, std::ref(*this));
}

void RenderContext::PrimeSurfacePresentation()
{
    META_FUNCTION_TASK();

    // Workaround for a presentation failure observed on hybrid-GPU systems when the rendering device is
    // switched in runtime: once a swap-chain of another physical device has presented to this window surface,
    // a newly created swap-chain with a non-FIFO present mode (Mailbox or Immediate, used when V-Sync is off)
    // presents frames with VK_SUCCESS, but the window content is never updated on screen again.
    // Creating a throw-away FIFO swap-chain for the surface resets that state in the presentation engine,
    // after which the swap-chain created with the requested present mode presents normally.
    // FIFO present mode is guaranteed by the Vulkan specification to be supported by any presentable surface.
    // Priming swap-chain is destroyed immediately when this unique handle goes out of scope.
    const NativeSwapchain priming_swapchain = CreateNativeSwapchain(vk::PresentModeKHR::eFifo);
    META_UNUSED(priming_swapchain);
}

void RenderContext::ReleaseNativeSwapchainResources()
{
    META_FUNCTION_TASK();
    // Waiting for GPU idle guarantees that all frame-sync semaphores are no longer in use
    WaitForGpu(WaitFor::RenderComplete);

    DestroyNativeSwapchainResources();
}

void RenderContext::DestroyNativeSwapchainResources()
{
    META_FUNCTION_TASK();
    m_frame_sync_pool.clear();
    m_vk_frame_image_available_semaphores.clear();
    m_vk_frame_images.clear();
    m_vk_unique_swapchain.reset();
}

void RenderContext::ResetNativeSwapchain()
{
    META_FUNCTION_TASK();
    ReleaseNativeSwapchainResources();
    InitializeNativeSwapchain();
    UpdateFrameBufferIndex();
}

void RenderContext::ResetNativeObjectNames() const
{
    META_FUNCTION_TASK();
    const std::string_view context_name = GetName();
    if (context_name.empty())
        return;

    // NOTE: Do not set name of the m_vk_unique_surface because it was not created with m_vk_device,
    // and attempt to set name of the unrelated object may cause crash on some platforms (SIGSEGV on Linux).
    SetVulkanObjectName(m_vk_device, m_vk_unique_swapchain.get(), context_name);

    uint32_t frame_index = 0u;
    for (const FrameSync& frame_sync : m_frame_sync_pool)
    {
        if (frame_sync.vk_unique_semaphore)
            SetVulkanObjectName(m_vk_device, frame_sync.vk_unique_semaphore.get(),
                                fmt::format("{} Frame {} Image Available Semaphore", context_name, frame_index));

        frame_index++;
    }
}

} // namespace Methane::Graphics::Vulkan
