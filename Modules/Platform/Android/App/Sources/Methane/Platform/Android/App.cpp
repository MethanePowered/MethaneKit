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

FILE: Methane/Platform/Android/App.cpp
Android application implementation.

******************************************************************************/

#include <Methane/Platform/Android/App.h>
#include <Methane/Platform/Android/Utils.h>
#include <Methane/Platform/Input/Keyboard.h>
#include <Methane/Platform/Input/Android/Keyboard.h>
#include <Methane/Platform/Input/IActionController.h>
#include <Methane/Instrumentation.h>
#include <Methane/Checks.hpp>

#include <android/configuration.h>
#include <android/input.h>
#include <android/log.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <android_native_app_glue.h>

#include <string>

namespace Methane::Platform::Input
{

// Methane Kit input is based on mouse events, so that multiple touches are translated to the mouse
// buttons the same way as it is done in the iOS application implementation: 1 touch is the left button,
// 2 touches are the right button and 3 touches are the middle button.
static Mouse::Button GetMouseButtonByTouchesCount(uint32_t touches_count) noexcept
{
    META_FUNCTION_TASK();
    switch(touches_count)
    {
    case 1U:  return Mouse::Button::Left;
    case 2U:  return Mouse::Button::Right;
    case 3U:  return Mouse::Button::Middle;
    default:  return Mouse::Button::Unknown;
    }
}

} // namespace Methane::Platform::Input

namespace Methane::Platform::Android
{

namespace pin = Methane::Platform::Input;

// Density of the "medium" screen used as a base of the content scaling factor calculation
static constexpr int32_t g_default_display_density = ACONFIGURATION_DENSITY_DEFAULT; // 160 dpi

App* App::s_instance_ptr = nullptr;
android_app* App::s_native_app_ptr = nullptr;

static android_LogPriority ConvertMessageTypeToLogPriority(Base::App::Message::Type msg_type)
{
    META_FUNCTION_TASK();
    switch(msg_type)
    {
    case Base::App::Message::Type::Information: return ANDROID_LOG_INFO;
    case Base::App::Message::Type::Warning:     return ANDROID_LOG_WARN;
    case Base::App::Message::Type::Error:       return ANDROID_LOG_ERROR;
    default: META_UNEXPECTED_RETURN(msg_type, ANDROID_LOG_ERROR);
    }
}

void App::SetNativeApp(android_app* native_app_ptr) noexcept
{
    META_FUNCTION_TASK();
    s_native_app_ptr = native_app_ptr;
}

android_app* App::GetNativeApp() noexcept
{
    META_FUNCTION_TASK();
    return s_native_app_ptr;
}

App* App::GetInstance() noexcept
{
    META_FUNCTION_TASK();
    return s_instance_ptr;
}

App::App(const Base::App::Settings& settings)
    : Base::App(settings)
{
    META_FUNCTION_TASK();
    META_CHECK_EQUAL_DESCR(s_instance_ptr, nullptr, "Application can have only one instance");
    s_instance_ptr = this;

    m_env.app_ptr = s_native_app_ptr;
    META_CHECK_NOT_NULL_DESCR(m_env.app_ptr, "Android Native Activity application was not set before the application construction, "
                                             "which is done by android_main() of the Platform Android App module");

    SetLogTag(settings.name);
    SetApplicationPackageName(GetProcessName());
    if (const ANativeActivity* const activity_ptr = m_env.app_ptr->activity;
        activity_ptr && activity_ptr->internalDataPath)
    {
        SetApplicationDataDir(activity_ptr->internalDataPath);
    }

    UpdateDisplayDensity();
}

App::~App()
{
    META_FUNCTION_TASK();
    if (m_env.app_ptr && m_env.app_ptr->userData == this)
    {
        m_env.app_ptr->userData    = nullptr;
        m_env.app_ptr->onAppCmd    = nullptr;
        m_env.app_ptr->onInputEvent = nullptr;
    }
    s_instance_ptr = nullptr;
}

int App::Run(const RunArgs& args)
{
    // Skip instrumentation META_FUNCTION_TASK() since this is the only root function running till application close
    if (const int base_return_code = Base::App::Run(args);
        base_return_code)
        return base_return_code;

    META_CHECK_NOT_NULL(m_env.app_ptr);
    m_env.app_ptr->userData     = this;
    m_env.app_ptr->onAppCmd     = App::OnAppCommand;
    m_env.app_ptr->onInputEvent = App::OnInputEvent;

    // Native Activity event processing loop: the window is created asynchronously by Android,
    // so that the render context and the application are initialized in response
    // to the APP_CMD_INIT_WINDOW command handled in HandleAppCommand().
    while (!m_env.app_ptr->destroyRequested)
    {
        android_poll_source* poll_source_ptr = nullptr;
        int poll_events = 0;

        // NOTE: poll timeout is evaluated on every iteration intentionally, because the application
        //       becomes ready to render while the polled events are processed below: pending events
        //       are polled without blocking while there is a frame to render, otherwise the thread
        //       is blocked until the next event arrives to save the device battery.
        while (ALooper_pollOnce(IsReadyToRender() ? 0 : -1, nullptr, &poll_events,
                                reinterpret_cast<void**>(&poll_source_ptr)) >= 0) // NOSONAR - Android C API uses void** output argument
        {
            if (poll_source_ptr)
            {
                poll_source_ptr->process(m_env.app_ptr, poll_source_ptr);
                poll_source_ptr = nullptr;
            }

            if (m_env.app_ptr->destroyRequested)
                return 0;
        }

        // If there's a deferred message, write it to the Android log for the current event loop iteration
        if (HasDeferredMessage())
        {
            ShowAlert(GetDeferredMessage());
            ResetDeferredMessage();
        }

        if (!IsReadyToRender())
            continue;

        if (IsResizing())
            EndResizing();

        UpdateAndRenderWithErrorHandling();
    }

    return 0;
}

void App::Alert(const Message& msg, bool deferred)
{
    META_FUNCTION_TASK();
    Base::App::Alert(msg, deferred);
    if (!deferred)
    {
        ShowAlert(msg);
    }
}

void App::ShowAlert(const Message& msg)
{
    META_FUNCTION_TASK();
    // NOTE: Android alert dialogs are provided by the Java UI framework only, which is intentionally
    //       not used by the Native Activity application, so that messages are written to the Android log
    //       and can be seen with "adb logcat" instead.
    __android_log_print(ConvertMessageTypeToLogPriority(msg.type), GetLogTag().data(), // NOSONAR - Android log API
                        "%s: %s", msg.title.c_str(), msg.information.c_str());

    Base::App::ShowAlert(msg);

    if (msg.type == Message::Type::Error)
    {
        Close();
    }
}

void App::SetWindowTitle(const std::string& title_text)
{
    META_FUNCTION_TASK();
    // Android applications have no window title, so that the title with the HUD information
    // is written to the Android log only when the debug logging is enabled
    META_UNUSED(title_text);
    META_LOG("{}", title_text);
}

bool App::SetFullScreen(bool is_full_screen)
{
    META_FUNCTION_TASK();
    // Android Native Activity window always occupies the whole screen,
    // so that only the application state is updated here
    return Base::App::SetFullScreen(is_full_screen);
}

float App::GetContentScalingFactor() const
{
    META_FUNCTION_TASK();
    return m_content_scaling_factor;
}

uint32_t App::GetFontResolutionDpi() const
{
    META_FUNCTION_TASK();
    return m_font_resolution_dpi;
}

void App::Close()
{
    META_FUNCTION_TASK();
    if (!m_env.app_ptr || !m_env.app_ptr->activity)
        return;

    // Finishing the Native Activity makes Android send the APP_CMD_DESTROY command,
    // which stops the event processing loop in Run()
    ANativeActivity_finish(m_env.app_ptr->activity);
}

bool App::IsReadyToRender() const noexcept
{
    return m_is_app_initialized && m_is_window_active && m_has_focus &&
           !IsMinimized() && !IsResizeRequiredToRender();
}

void App::OnAppCommand(android_app* native_app_ptr, int32_t cmd)
{
    META_FUNCTION_TASK();
    if (auto* const app_ptr = static_cast<App*>(native_app_ptr->userData))
    {
        app_ptr->HandleAppCommand(cmd);
    }
}

int32_t App::OnInputEvent(android_app* native_app_ptr, AInputEvent* input_event_ptr)
{
    META_FUNCTION_TASK();
    auto* const app_ptr = static_cast<App*>(native_app_ptr->userData);
    if (!app_ptr || !input_event_ptr)
        return 0;

    return app_ptr->HandleInputEvent(*input_event_ptr) ? 1 : 0;
}

void App::HandleAppCommand(int32_t cmd)
{
    META_FUNCTION_TASK();
    switch(cmd)
    {
    case APP_CMD_INIT_WINDOW:
        InitWindow();
        break;

    case APP_CMD_TERM_WINDOW:
        TerminateWindow();
        break;

    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_WINDOW_REDRAW_NEEDED:
    case APP_CMD_CONTENT_RECT_CHANGED:
        ResizeWindow();
        break;

    case APP_CMD_CONFIG_CHANGED:
        UpdateDisplayDensity();
        ResizeWindow();
        break;

    case APP_CMD_GAINED_FOCUS:
        m_has_focus = true;
        SetKeyboardFocus(true);
        break;

    case APP_CMD_LOST_FOCUS:
        m_has_focus = false;
        SetKeyboardFocus(false);
        break;

    case APP_CMD_PAUSE:
    case APP_CMD_STOP:
        m_has_focus = false;
        break;

    default:
        // Other Native Activity life-cycle commands require no handling
        break;
    }
}

void App::InitWindow()
{
    META_FUNCTION_TASK();
    const Data::FrameSize frame_size = m_env.GetNativeWindowSize();
    if (!frame_size.GetWidth() || !frame_size.GetHeight())
        return;

    m_is_window_active = true;
    ChangeWindowBounds(Data::FrameRect(Data::Point2I(0, 0), frame_size));

    if (!m_is_context_initialized)
    {
        // Initial window creation: render context and application are initialized for the first time
        m_is_context_initialized = InitContextWithErrorHandling(m_env, frame_size);
        if (m_is_context_initialized)
        {
            m_is_app_initialized = InitWithErrorHandling();
        }
        return;
    }

    // The window is re-created by Android every time the application returns to foreground.
    // Vulkan surface of the render context is bound to the previous window and is reported as lost
    // by the swapchain, in response to which it is re-created by the Vulkan RHI implementation from
    // the native window taken from the Native Activity application instance kept in the environment.
    Resize(frame_size, false);
}

void App::TerminateWindow()
{
    META_FUNCTION_TASK();
    m_is_window_active = false;

    if (!m_is_app_initialized)
        return;

    // Rendering is stopped while the window does not exist, which is signalled
    // to the application the same way as window minimization on other platforms
    Resize(GetFrameSize(), true);
}

void App::ResizeWindow()
{
    META_FUNCTION_TASK();
    if (!m_is_app_initialized || !m_is_window_active)
        return;

    const Data::FrameSize frame_size = m_env.GetNativeWindowSize();
    if (!frame_size.GetWidth() || !frame_size.GetHeight())
        return;

    ChangeWindowBounds(Data::FrameRect(Data::Point2I(0, 0), frame_size));
    Resize(frame_size, false);
}

void App::UpdateDisplayDensity()
{
    META_FUNCTION_TASK();
    if (!m_env.app_ptr || !m_env.app_ptr->config)
        return;

    // NOTE: density is reported as ACONFIGURATION_DENSITY_NONE (0) when it is unknown
    //       and as ACONFIGURATION_DENSITY_ANY when any density is accepted by the configuration
    const int32_t display_density = AConfiguration_getDensity(m_env.app_ptr->config);
    if (display_density <= 0 || display_density == ACONFIGURATION_DENSITY_ANY)
        return;

    m_font_resolution_dpi    = static_cast<uint32_t>(display_density);
    m_content_scaling_factor = static_cast<float>(display_density) / static_cast<float>(g_default_display_density);
}

bool App::HandleInputEvent(const AInputEvent& input_event)
{
    META_FUNCTION_TASK();
    switch(AInputEvent_getType(&input_event)) // NOSONAR - Android C API takes a pointer
    {
    case AINPUT_EVENT_TYPE_MOTION: return HandleMotionEvent(input_event);
    case AINPUT_EVENT_TYPE_KEY:    return HandleKeyEvent(input_event);
    default:                       return false;
    }
}

bool App::HandleMotionEvent(const AInputEvent& input_event)
{
    META_FUNCTION_TASK();
    const AInputEvent* const input_event_ptr = &input_event; // NOSONAR - Android C API takes a pointer
    const int32_t action = AMotionEvent_getAction(input_event_ptr) & AMOTION_EVENT_ACTION_MASK;
    const auto touches_count = static_cast<uint32_t>(AMotionEvent_getPointerCount(input_event_ptr));
    if (!touches_count)
        return false;

    // Touch position is reported in pixels of the native window, the same units
    // which are used for the mouse position by the Methane Kit input state
    const pin::Mouse::Position touch_position(static_cast<int32_t>(AMotionEvent_getX(input_event_ptr, 0U)),
                                              static_cast<int32_t>(AMotionEvent_getY(input_event_ptr, 0U)));

    switch(action)
    {
    case AMOTION_EVENT_ACTION_DOWN:
    case AMOTION_EVENT_ACTION_POINTER_DOWN:
        ProcessInputWithErrorHandling(&pin::IActionController::OnMouseInWindowChanged, true);
        ProcessInputWithErrorHandling(&pin::IActionController::OnMousePositionChanged, touch_position);
        UpdateTouchMouseButton(touches_count, pin::Mouse::ButtonState::Pressed);
        return true;

    case AMOTION_EVENT_ACTION_MOVE:
        ProcessInputWithErrorHandling(&pin::IActionController::OnMousePositionChanged, touch_position);
        return true;

    case AMOTION_EVENT_ACTION_UP:
    case AMOTION_EVENT_ACTION_POINTER_UP:
        ProcessInputWithErrorHandling(&pin::IActionController::OnMousePositionChanged, touch_position);
        UpdateTouchMouseButton(touches_count, pin::Mouse::ButtonState::Released);
        return true;

    case AMOTION_EVENT_ACTION_CANCEL:
        UpdateTouchMouseButton(touches_count, pin::Mouse::ButtonState::Released);
        ProcessInputWithErrorHandling(&pin::IActionController::OnMouseInWindowChanged, false);
        return true;

    default:
        return false;
    }
}

void App::UpdateTouchMouseButton(uint32_t touches_count, pin::Mouse::ButtonState button_state)
{
    META_FUNCTION_TASK();
    const pin::Mouse::Button touch_mouse_button = pin::GetMouseButtonByTouchesCount(touches_count);

    // Release the button pressed by the previous number of touches,
    // because the number of touches is changed by every new touch of the same gesture
    if (m_pressed_mouse_button != pin::Mouse::Button::Unknown &&
        m_pressed_mouse_button != touch_mouse_button)
    {
        ProcessInputWithErrorHandling(&pin::IActionController::OnMouseButtonChanged,
                                      m_pressed_mouse_button, pin::Mouse::ButtonState::Released);
        m_pressed_mouse_button = pin::Mouse::Button::Unknown;
    }

    if (touch_mouse_button == pin::Mouse::Button::Unknown)
        return;

    ProcessInputWithErrorHandling(&pin::IActionController::OnMouseButtonChanged, touch_mouse_button, button_state);
    m_pressed_mouse_button = button_state == pin::Mouse::ButtonState::Pressed
                           ? touch_mouse_button
                           : pin::Mouse::Button::Unknown;
}

bool App::HandleKeyEvent(const AInputEvent& input_event)
{
    META_FUNCTION_TASK();
    const AInputEvent* const input_event_ptr = &input_event; // NOSONAR - Android C API takes a pointer
    const int32_t key_action = AKeyEvent_getAction(input_event_ptr);
    if (key_action != AKEY_EVENT_ACTION_DOWN && key_action != AKEY_EVENT_ACTION_UP)
        return false;

    const pin::Keyboard::NativeKey native_key{
        AKeyEvent_getKeyCode(input_event_ptr),
        AKeyEvent_getMetaState(input_event_ptr)
    };

    const pin::Keyboard::KeyConverter key_converter(native_key);
    const pin::Keyboard::Key key = key_converter.GetKey();
    if (key == pin::Keyboard::Key::Unknown)
        return false;

    const auto key_state = key_action == AKEY_EVENT_ACTION_DOWN
                         ? pin::Keyboard::KeyState::Pressed
                         : pin::Keyboard::KeyState::Released;

    ProcessInputWithErrorHandling(&pin::IActionController::OnModifiersChanged, key_converter.GetModifiers());
    ProcessInputWithErrorHandling(&pin::IActionController::OnKeyboardChanged, key, key_state);
    return true;
}

} // namespace Methane::Platform::Android
