/******************************************************************************

Copyright 2022-2025 Evgeny Gorodetskiy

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

FILE: Methane/Platform/IApp.cpp
Platform application settings implementation.

******************************************************************************/

#include <Methane/Platform/IApp.h>
#include <Methane/Instrumentation.h>

namespace Methane::Platform
{

AppSettings& AppSettings::SetName(std::string&& new_name) noexcept
{
    META_FUNCTION_TASK();
    name = std::move(new_name);
    return *this;
}

AppSettings& AppSettings::SetSize(Data::FloatSize&& new_size) noexcept
{
    META_FUNCTION_TASK();
    size = std::move(new_size);
    return *this;
}

AppSettings& AppSettings::SetMinSize(Data::FrameSize&& new_min_size) noexcept
{
    META_FUNCTION_TASK();
    min_size = std::move(new_min_size);
    return *this;
}

AppSettings& AppSettings::SetFullScreen(bool new_full_screen) noexcept
{
    META_FUNCTION_TASK();
    is_full_screen = new_full_screen;
    return *this;
}

AppSettings& AppSettings::SetIconProvider(Data::IProvider* new_icon_provider) noexcept
{
    META_FUNCTION_TASK();
    icon_provider_ptr = new_icon_provider;
    return *this;
}

} // namespace Methane::Platform
