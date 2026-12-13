/******************************************************************************

Copyright 2026 Evgeny Gorodetskiy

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

FILE: Methane/Graphics/Vulkan/Android/PlatformExt.cpp
Vulkan platform dependent functions for Android.

******************************************************************************/

#include <Methane/Graphics/Vulkan/Platform.h>
#include <Methane/Instrumentation.h>
#include <Methane/Checks.hpp>

#include <android/native_window.h>

namespace Methane::Graphics::Vulkan
{

const std::vector<std::string_view>& Platform::GetVulkanInstanceRequiredExtensions()
{
    META_FUNCTION_TASK();
    static const std::vector<std::string_view> s_instance_extensions = GetPlatformInstanceExtensions({
        VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
    });
    return s_instance_extensions;
}

vk::UniqueSurfaceKHR Platform::CreateVulkanSurfaceForWindow(const vk::Instance& instance, const Methane::Platform::AppEnvironment& env)
{
    META_FUNCTION_TASK();
    // NOTE: the native window is taken from the Native Activity application instance instead of being
    //       stored in the environment, because Android destroys the window when the application goes to
    //       background and creates a new one on resume. This lets the surface be re-created for the new
    //       window from the environment copy stored by the render context, which is done in response to
    //       the vk::Result::eErrorSurfaceLostKHR result of the swapchain image acquisition.
    ANativeWindow* const window_ptr = env.GetNativeWindow();
    META_CHECK_NOT_NULL_DESCR(window_ptr, "Android native window does not exist, Vulkan surface can not be created for it");
    return instance.createAndroidSurfaceKHRUnique(vk::AndroidSurfaceCreateInfoKHR({}, window_ptr));
}

} // namespace Methane::Graphics::Vulkan
