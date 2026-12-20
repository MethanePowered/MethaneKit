/******************************************************************************

Copyright 2019-2020 Evgeny Gorodetskiy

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

FILE: Methane/Graphics/App.hpp
Base template class of the Methane graphics application with multiple frame buffers.
Base frame class provides frame buffer management with resize handling.

******************************************************************************/

#pragma once

#include "AppBase.h"

#include <Methane/Data/AppResourceProviders.h>
#include <Methane/Graphics/AppController.h>
#include <Methane/Graphics/RHI/Texture.h>
#include <Methane/Graphics/RHI/RenderPass.h>
#include <Methane/Instrumentation.h>
#include <Methane/Checks.hpp>

#include <vector>

namespace Methane::Graphics
{

struct AppFrame
{
    const uint32_t  index = 0;
    Rhi::Texture    screen_texture;
    Rhi::RenderPass screen_pass;

    explicit AppFrame(uint32_t frame_index)
        : index(frame_index)
    { }

    AppFrame(AppFrame&&) = default;

    virtual ~AppFrame() = default;

    // AppFrame interface
    virtual void ReleaseScreenPassAttachmentTextures()
    {
        screen_pass.ReleaseAttachmentTextures();
        screen_texture = {};
    }
};

template<typename FrameT, typename IAppType = IApp> requires std::is_base_of_v<AppFrame, FrameT>
class App
    : public Graphics::AppBase
    , public IAppType
{
    static_assert(std::is_base_of_v<AppFrame, FrameT>, "Application Frame type must be derived from AppFrame.");

public:
    explicit App(const CombinedAppSettings& settings)
        : AppBase(settings, Data::TextureProvider::Get())
    { }

    App(const CombinedAppSettings& settings, const std::string& help_description)
        : App(settings)
    {
        META_FUNCTION_TASK();
        AddInputControllers({ std::make_shared<AppController>(*this, help_description) });
    }

    // WARNING: Don't forget to wait for GPU rendering completion in the derived class destructor to release resources properly
    // m_context.WaitForGpu(IRenderContext::WaitFor::RenderComplete)

    // Platform::App interface

    void Init() override
    {
        META_FUNCTION_TASK();
        AppBase::Init();

        // Create frame resources
        const Rhi::RenderContext& render_context = GetRenderContext();
        const Rhi::RenderContextSettings& context_settings = render_context.GetSettings();
        for (uint32_t frame_index = 0; frame_index < context_settings.frame_buffers_count; ++frame_index)
        {
            FrameT& frame = m_frames.emplace_back(frame_index);

            // Create color texture for frame buffer
            frame.screen_texture = render_context.CreateTexture(Rhi::TextureSettings::ForFrameBuffer(render_context.GetSettings(), frame.index));
            frame.screen_texture.SetName(fmt::format("Frame Buffer {}", frame.index));

            // Configure render pass: color, depth, stencil attachments and shader access
            frame.screen_pass = CreateScreenRenderPass(frame.screen_texture);
        }
    }

    bool Resize(const FrameSize& frame_size, bool is_minimized) override
    {
        META_FUNCTION_TASK();
        if (!AppBase::Resize(frame_size, is_minimized))
            return false;

        // Save frame and depth textures restore information and delete obsolete resources.
        // NOTE: the information saved by a resize which has failed with AppViewResizeRequiredError is kept
        //       until that resize is re-applied by the platform application, because the textures it
        //       describes were already released by the failed resize and can not be described again, while
        //       the render context can be left without the frame buffers they are restored from: the
        //       Vulkan RHI reports that error from Resize() also before a new swapchain has been created,
        //       when the extent of an Android window surface is still outdated after the surface has been
        //       re-created for the rotated display. Rendering is blocked until the resize is re-applied,
        //       so that the textures released here are not dereferenced while the restore is pending.
        if (!m_is_frame_restore_pending)
        {
            m_frame_restore_infos.clear();
            m_frame_restore_infos.reserve(m_frames.size());
            for (FrameT& frame : m_frames)
            {
                m_frame_restore_infos.emplace_back(frame.screen_texture.GetInterface());
                frame.ReleaseScreenPassAttachmentTextures();
            }
            m_depth_restore_info_opt = ReleaseDepthTexture();
            m_is_frame_restore_pending = true;
        }

        // Resize render context
        GetRenderContext().Resize(frame_size);

        // Restore frame and depth buffers with new size and update textures in render pass settings
        RestoreFrameAndDepthTextures(m_frame_restore_infos, m_depth_restore_info_opt, frame_size);
        m_is_frame_restore_pending = false;
        return true;
    }

    // Graphics::IApp interface

    const Graphics::IApp::Settings& GetGraphicsAppSettings() const noexcept override { return AppBase::GetBaseGraphicsAppSettings(); }
    bool  SetAnimationsEnabled(bool animations_enabled) override                     { return SetBaseAnimationsEnabled(animations_enabled); }

protected:
    void OnContextReleased(Rhi::IContext& context) override
    {
        META_FUNCTION_TASK();
        AppBase::OnContextReleased(context);
        m_frames.clear();

        // The frames the pending restore information describes no longer exist
        m_frame_restore_infos.clear();
        m_depth_restore_info_opt.reset();
        m_is_frame_restore_pending = false;
    }

    FrameT& GetCurrentFrame()
    {
        META_FUNCTION_TASK();
        return m_frames.at(GetRenderContext().GetFrameBufferIndex());
    }

    const FrameT& GetCurrentFrame() const
    {
        META_FUNCTION_TASK();
        return m_frames.at(GetRenderContext().GetFrameBufferIndex());
    }

    std::vector<FrameT>& GetFrames() noexcept { return m_frames; }

private:
    // Re-creates the frame and depth textures released before the render context was resized with the
    // new frame size and updates them in the settings of the render passes they are attached to
    void RestoreFrameAndDepthTextures(const std::vector<ResourceRestoreInfo>& frame_restore_infos,
                                      const Opt<ResourceRestoreInfo>& depth_restore_info_opt,
                                      const FrameSize& frame_size)
    {
        META_FUNCTION_TASK();
        RestoreDepthTexture(depth_restore_info_opt);
        for (FrameT& frame : m_frames)
        {
            const ResourceRestoreInfo& frame_restore_info = frame_restore_infos[frame.index];
            frame.screen_texture = GetRenderContext().CreateTexture(Rhi::TextureSettings::ForFrameBuffer(GetRenderContext().GetSettings(), frame.index));
            frame.screen_texture.RestoreDescriptorViews(frame_restore_info.descriptor_by_view_id);
            frame.screen_texture.SetName(frame_restore_info.name);
            frame.screen_pass.Update({
                GetScreenPassAttachments(frame.screen_texture),
                frame_size
            });
        }
    }

    std::vector<FrameT> m_frames;

    // Restore information of the frame and depth textures released by a resize which has failed with
    // AppViewResizeRequiredError, kept until that resize is re-applied, see Resize() above
    std::vector<ResourceRestoreInfo> m_frame_restore_infos;
    Opt<ResourceRestoreInfo>         m_depth_restore_info_opt;
    bool                             m_is_frame_restore_pending = false;
};

} // namespace Methane::Graphics
