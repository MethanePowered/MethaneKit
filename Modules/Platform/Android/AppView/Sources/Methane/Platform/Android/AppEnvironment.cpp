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

FILE: Methane/Platform/Android/AppEnvironment.cpp
Android application environment.

******************************************************************************/

#include <Methane/Platform/Android/AppEnvironment.h>
#include <Methane/Instrumentation.h>

#include <android/native_activity.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>

namespace Methane::Platform
{

ANativeWindow* AppEnvironment::GetNativeWindow() const noexcept
{
    META_FUNCTION_TASK();
    return app_ptr ? app_ptr->window : nullptr;
}

AAssetManager* AppEnvironment::GetAssetManager() const noexcept
{
    META_FUNCTION_TASK();
    return app_ptr && app_ptr->activity ? app_ptr->activity->assetManager : nullptr;
}

Data::FrameSize AppEnvironment::GetNativeWindowSize() const noexcept
{
    META_FUNCTION_TASK();
    ANativeWindow* const window_ptr = GetNativeWindow();
    if (!window_ptr)
        return Data::FrameSize();

    const int32_t window_width  = ANativeWindow_getWidth(window_ptr);
    const int32_t window_height = ANativeWindow_getHeight(window_ptr);
    if (window_width <= 0 || window_height <= 0)
        return Data::FrameSize();

    return Data::FrameSize(static_cast<uint32_t>(window_width), static_cast<uint32_t>(window_height));
}

} // namespace Methane::Platform
