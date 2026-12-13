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

FILE: Methane/Platform/AppEnvironment.h
Methane application environment.

******************************************************************************/

#pragma once

#if defined(_WIN32)

#include <Methane/Platform/Windows/AppEnvironment.h>

#elif defined(__APPLE__)

#ifdef APPLE_MACOS
#include <Methane/Platform/MacOS/AppEnvironment.hh>
#else
#include <Methane/Platform/iOS/AppEnvironment.hh>
#endif

#elif defined __ANDROID__

// NOTE: __ANDROID__ is checked before __linux__, because the Bionic C library of Android defines both
#include <Methane/Platform/Android/AppEnvironment.h>

#elif defined __linux__

#include <Methane/Platform/Linux/AppEnvironment.h>

#endif
