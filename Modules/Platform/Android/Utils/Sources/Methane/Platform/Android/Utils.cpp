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

FILE: Methane/Platform/Android/Utils.cpp
Android platform utility functions.

******************************************************************************/

#include <Methane/Platform/Android/Utils.h>
#include <Methane/Platform/Utils.h>
#include <Methane/Instrumentation.h>

#include <android/log.h>

#include <fstream>
#include <string>

namespace Methane::Platform::Android
{

static std::string g_data_dir;      // NOSONAR - static storage is used to keep the application locations
static std::string g_package_name;  // NOSONAR - static storage is used to keep the application locations
static std::string g_log_tag = "MethaneKit"; // NOSONAR - static storage is used to keep the log tag

void SetApplicationDataDir(std::string_view data_dir)
{
    META_FUNCTION_TASK();
    g_data_dir = data_dir;
}

void SetApplicationPackageName(std::string_view package_name)
{
    META_FUNCTION_TASK();
    g_package_name = package_name;
}

std::string_view GetLogTag() noexcept
{
    return g_log_tag;
}

void SetLogTag(std::string_view log_tag)
{
    META_FUNCTION_TASK();
    if (log_tag.empty())
        return;

    g_log_tag = log_tag;
}

std::string GetProcessName()
{
    META_FUNCTION_TASK();
    // Command line of an Android application process contains the name of its package
    std::ifstream cmdline_stream("/proc/self/cmdline", std::ios::binary);
    if (!cmdline_stream.is_open())
        return std::string();

    std::string cmdline;
    std::getline(cmdline_stream, cmdline, '\0');
    return cmdline;
}

} // namespace Methane::Platform::Android

namespace Methane::Platform
{

void PrintToDebugOutput(std::string_view msg)
{
    META_FUNCTION_TASK();
    // Debug output is always written to the Android log on Android, which is also the only way
    // to see the console output of the application, so IsPrintToConsoleEnabled() changes nothing here
    const std::string msg_str(msg);
    __android_log_write(ANDROID_LOG_INFO, Android::g_log_tag.c_str(), msg_str.c_str()); // NOSONAR - Android log API
    TracyMessage(msg.data(), msg.size());
}

std::string GetExecutableDir()
{
    META_FUNCTION_TASK();
    return Android::g_data_dir;
}

std::string GetExecutableFileName()
{
    META_FUNCTION_TASK();
    return Android::g_package_name;
}

std::string GetResourceDir()
{
    META_FUNCTION_TASK();
    // All Methane Kit application resources (shaders, fonts, textures and icons) are embedded
    // in the application binary, so the data directory is used only for the files written in runtime
    return Android::g_data_dir;
}

} // namespace Methane::Platform
