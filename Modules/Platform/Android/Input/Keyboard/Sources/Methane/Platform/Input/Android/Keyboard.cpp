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

FILE: Methane/Platform/Input/Android/Keyboard.cpp
Android platform specific types and implementation of Keyboard abstractions.

Android key events are delivered by a hardware or an on-screen keyboard
attached to the device, as well as by the host keyboard of the emulator.

******************************************************************************/

#include <Methane/Platform/Input/Android/Keyboard.h>
#include <Methane/Platform/Input/Keyboard.h>

#include <Methane/Instrumentation.h>

#include <android/input.h>
#include <android/keycodes.h>

namespace Methane::Platform::Input::Keyboard
{

Key KeyConverter::GetKeyByNativeCode(const NativeKey& native_key) noexcept
{
    META_FUNCTION_TASK();
    switch (native_key.code) // NOSONAR - long switch
    {
    using enum Key;
    case AKEYCODE_0:                 return Num0;
    case AKEYCODE_1:                 return Num1;
    case AKEYCODE_2:                 return Num2;
    case AKEYCODE_3:                 return Num3;
    case AKEYCODE_4:                 return Num4;
    case AKEYCODE_5:                 return Num5;
    case AKEYCODE_6:                 return Num6;
    case AKEYCODE_7:                 return Num7;
    case AKEYCODE_8:                 return Num8;
    case AKEYCODE_9:                 return Num9;

    case AKEYCODE_A:                 return A;
    case AKEYCODE_B:                 return B;
    case AKEYCODE_C:                 return C;
    case AKEYCODE_D:                 return D;
    case AKEYCODE_E:                 return E;
    case AKEYCODE_F:                 return F;
    case AKEYCODE_G:                 return G;
    case AKEYCODE_H:                 return H;
    case AKEYCODE_I:                 return I;
    case AKEYCODE_J:                 return J;
    case AKEYCODE_K:                 return K;
    case AKEYCODE_L:                 return L;
    case AKEYCODE_M:                 return M;
    case AKEYCODE_N:                 return N;
    case AKEYCODE_O:                 return O;
    case AKEYCODE_P:                 return P;
    case AKEYCODE_Q:                 return Q;
    case AKEYCODE_R:                 return R;
    case AKEYCODE_S:                 return S;
    case AKEYCODE_T:                 return T;
    case AKEYCODE_U:                 return U;
    case AKEYCODE_V:                 return V;
    case AKEYCODE_W:                 return W;
    case AKEYCODE_X:                 return X;
    case AKEYCODE_Y:                 return Y;
    case AKEYCODE_Z:                 return Z;

    case AKEYCODE_APOSTROPHE:        return Apostrophe;
    case AKEYCODE_BACKSLASH:         return BackSlash;
    case AKEYCODE_COMMA:             return Comma;
    case AKEYCODE_EQUALS:            return Equal;
    case AKEYCODE_GRAVE:             return GraveAccent;
    case AKEYCODE_SEMICOLON:         return Semicolon;
    case AKEYCODE_SLASH:             return Slash;
    case AKEYCODE_MINUS:             return Minus;
    case AKEYCODE_PERIOD:            return Period;
    case AKEYCODE_LEFT_BRACKET:      return LeftBracket;
    case AKEYCODE_RIGHT_BRACKET:     return RightBracket;

    case AKEYCODE_DEL:               return Backspace;
    case AKEYCODE_FORWARD_DEL:       return Delete;
    case AKEYCODE_MOVE_HOME:         return Home;
    case AKEYCODE_MOVE_END:          return End;
    case AKEYCODE_PAGE_UP:           return PageUp;
    case AKEYCODE_PAGE_DOWN:         return PageDown;
    case AKEYCODE_ENTER:             return Enter;
    // NOTE: hardware "Back" button is translated to Escape, which closes Methane Kit applications
    case AKEYCODE_BACK:
    case AKEYCODE_ESCAPE:            return Escape;

    case AKEYCODE_INSERT:            return Insert;
    case AKEYCODE_MENU:              return Menu;
    case AKEYCODE_BREAK:             return Pause;
    case AKEYCODE_SPACE:             return Space;
    case AKEYCODE_TAB:               return Tab;
    case AKEYCODE_SCROLL_LOCK:       return ScrollLock;
    case AKEYCODE_CAPS_LOCK:         return CapsLock;
    case AKEYCODE_NUM_LOCK:          return NumLock;
    case AKEYCODE_SYSRQ:             return PrintScreen;

    case AKEYCODE_F1:                return F1;
    case AKEYCODE_F2:                return F2;
    case AKEYCODE_F3:                return F3;
    case AKEYCODE_F4:                return F4;
    case AKEYCODE_F5:                return F5;
    case AKEYCODE_F6:                return F6;
    case AKEYCODE_F7:                return F7;
    case AKEYCODE_F8:                return F8;
    case AKEYCODE_F9:                return F9;
    case AKEYCODE_F10:               return F10;
    case AKEYCODE_F11:               return F11;
    case AKEYCODE_F12:               return F12;

    case AKEYCODE_SHIFT_LEFT:        return LeftShift;
    case AKEYCODE_SHIFT_RIGHT:       return RightShift;
    case AKEYCODE_CTRL_LEFT:         return LeftControl;
    case AKEYCODE_CTRL_RIGHT:        return RightControl;
    case AKEYCODE_ALT_LEFT:          return LeftAlt;
    case AKEYCODE_ALT_RIGHT:         return RightAlt;
    case AKEYCODE_META_LEFT:         return LeftSuper;
    case AKEYCODE_META_RIGHT:        return RightSuper;

    case AKEYCODE_DPAD_LEFT:         return Left;
    case AKEYCODE_DPAD_RIGHT:        return Right;
    case AKEYCODE_DPAD_UP:           return Up;
    case AKEYCODE_DPAD_DOWN:         return Down;

    case AKEYCODE_NUMPAD_ENTER:      return KeyPadEnter;
    case AKEYCODE_NUMPAD_ADD:        return KeyPadAdd;
    case AKEYCODE_NUMPAD_SUBTRACT:   return KeyPadSubtract;
    case AKEYCODE_NUMPAD_MULTIPLY:   return KeyPadMultiply;
    case AKEYCODE_NUMPAD_DIVIDE:     return KeyPadDivide;
    case AKEYCODE_NUMPAD_DOT:        return KeyPadDecimal;
    case AKEYCODE_NUMPAD_EQUALS:     return KeyPadEqual;
    case AKEYCODE_NUMPAD_0:          return KeyPad0;
    case AKEYCODE_NUMPAD_1:          return KeyPad1;
    case AKEYCODE_NUMPAD_2:          return KeyPad2;
    case AKEYCODE_NUMPAD_3:          return KeyPad3;
    case AKEYCODE_NUMPAD_4:          return KeyPad4;
    case AKEYCODE_NUMPAD_5:          return KeyPad5;
    case AKEYCODE_NUMPAD_6:          return KeyPad6;
    case AKEYCODE_NUMPAD_7:          return KeyPad7;
    case AKEYCODE_NUMPAD_8:          return KeyPad8;
    case AKEYCODE_NUMPAD_9:          return KeyPad9;

    default:                         return Unknown;
    }
}

ModifierMask KeyConverter::GetModifiersByNativeCode(const NativeKey& native_key) noexcept
{
    META_FUNCTION_TASK();
    ModifierMask modifiers_mask;

    using enum Keyboard::Modifier;
    if (native_key.meta_state & AMETA_SHIFT_ON)
        modifiers_mask.SetBitOn(Shift);

    if (native_key.meta_state & AMETA_CTRL_ON)
        modifiers_mask.SetBitOn(Control);

    if (native_key.meta_state & AMETA_ALT_ON)
        modifiers_mask.SetBitOn(Alt);

    if (native_key.meta_state & AMETA_META_ON)
        modifiers_mask.SetBitOn(Super);

    if (native_key.meta_state & AMETA_CAPS_LOCK_ON)
        modifiers_mask.SetBitOn(CapsLock);

    if (native_key.meta_state & AMETA_NUM_LOCK_ON)
        modifiers_mask.SetBitOn(NumLock);

    return modifiers_mask;
}

KeyConverter::KeyConverter(const NativeKey& native_key)
    : m_key(GetKeyByNativeCode(native_key))
    , m_modifiers(GetModifiersByNativeCode(native_key))
{ }

} // namespace Methane::Platform::Input::Keyboard
