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

// NOTE: the native window is intentionally NOT stored here, but requested from the Native Activity on
//       demand, because Android destroys it when the application goes to the background and creates a
//       new one on resume, see Modules/Platform/Android/README.md
struct AppEnvironment
{
    android_app* app_ptr = nullptr;

    [[nodiscard]] ANativeWindow* GetNativeWindow() const noexcept;
    [[nodiscard]] AAssetManager* GetAssetManager() const noexcept;
    [[nodiscard]] Data::FrameSize GetNativeWindowSize() const noexcept;
};

} // namespace Methane::Platform
