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

FILE: Methane/Platform/Input/Android/Keyboard.h
Android platform specific types and implementation of Keyboard abstractions.

******************************************************************************/

#pragma once

#include <cstdint>

namespace Methane::Platform::Input::Keyboard
{

struct NativeKey
{
    using KeyCode   = int32_t; // AKEYCODE_* value returned by AKeyEvent_getKeyCode()
    using MetaState = int32_t; // AMETA_*    mask  returned by AKeyEvent_getMetaState()

    KeyCode   code;
    MetaState meta_state;
};

} // namespace Methane::Platform::Input::Keyboard
