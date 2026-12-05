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

FILE: Methane/Android/Instrumentation.cpp
Android implementation of the platform specific instrumentation functions.

******************************************************************************/

#include <pthread.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <string_view>

namespace Methane
{

void SetThreadName(std::string_view name)
{
    // NOTE: Bionic limits the thread name to 16 bytes including the terminating null character
    //       and std::string_view is not required to be null-terminated, so that the name is
    //       always copied to a zero-initialized buffer of that size before it is set.
    constexpr size_t max_thread_name_size = 16U;
    std::array<char, max_thread_name_size> thread_name{ };

    // NOTE: the copy is skipped for an empty name, because the data pointer of a default constructed
    //       std::string_view is null, which memcpy does not accept even with a zero size
    if (const size_t name_length = std::min(name.length(), max_thread_name_size - 1U);
        name_length)
    {
        std::memcpy(thread_name.data(), name.data(), name_length);
    }

    pthread_setname_np(pthread_self(), thread_name.data());
}

} // namespace Methane
