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

FILE: Methane/Platform/Android/Utils.h
Android platform utility functions.

******************************************************************************/

#pragma once

#include <string>
#include <string_view>

namespace Methane::Platform::Android
{

// An APK run by the Native Activity has no executable file and no resource directory of its own, so that
// Android::App takes these locations from the ANativeActivity and sets them here for the platform-
// independent Methane::Platform::Utils functions: the internal data directory of the application is
// returned by GetExecutableDir() and GetResourceDir(), its package name by GetExecutableFileName().
void SetApplicationDataDir(std::string_view data_dir);
void SetApplicationPackageName(std::string_view package_name);

// Tag used as a source of all messages printed to the Android log with PrintToDebugOutput()
std::string_view GetLogTag() noexcept;
void SetLogTag(std::string_view log_tag);

// Name of the application package taken from "/proc/self/cmdline",
// which is used as a command line argument of the application entry point function
std::string GetProcessName();

} // namespace Methane::Platform::Android
