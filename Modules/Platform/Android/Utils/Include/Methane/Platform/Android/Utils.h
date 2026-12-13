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

// Android applications are packaged in the APK and are run by the Native Activity, so that there is
// no executable file and no resource directory which could be found from the process itself.
// These locations are taken from the ANativeActivity instance by Android::App during construction
// and are set here to be returned by the platform-independent Methane::Platform::Utils functions:
//   - GetExecutableDir()      returns the internal data directory of the application
//   - GetExecutableFileName() returns the name of the application package
//   - GetResourceDir()        returns the internal data directory of the application
void SetApplicationDataDir(std::string_view data_dir);
void SetApplicationPackageName(std::string_view package_name);

// Tag used as a source of all messages printed to the Android log with PrintToDebugOutput()
std::string_view GetLogTag() noexcept;
void SetLogTag(std::string_view log_tag);

// Name of the application package taken from "/proc/self/cmdline",
// which is used as a command line argument of the application entry point function
std::string GetProcessName();

} // namespace Methane::Platform::Android
