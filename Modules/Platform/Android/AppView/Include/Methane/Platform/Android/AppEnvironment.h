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

FILE: Methane/Platform/Android/AppEnvironment.h
Android application environment.

******************************************************************************/

#pragma once

#include <Methane/Data/Types.h>

struct ANativeWindow;
struct AAssetManager;
struct android_app; // Native Activity application instance from the Android Native App Glue

namespace Methane::Platform
{

// NOTE: Android destroys the native window every time the application goes to background and creates
//       a new one when it returns to foreground, so that the window is intentionally NOT stored in the
//       environment. Instead it is requested from the Native Activity application instance on demand,
//       which keeps the environment copy stored by the render context valid across the application
//       life-cycle and lets the Vulkan surface be re-created for the new window after resume.
struct AppEnvironment
{
    android_app* app_ptr = nullptr;

    [[nodiscard]] ANativeWindow* GetNativeWindow() const noexcept;
    [[nodiscard]] AAssetManager* GetAssetManager() const noexcept;
    [[nodiscard]] Data::FrameSize GetNativeWindowSize() const noexcept;
};

} // namespace Methane::Platform
