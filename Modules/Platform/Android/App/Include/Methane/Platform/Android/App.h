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

FILE: Methane/Platform/Android/App.h
Android application implementation based on the Native Activity C/C++ API,
which is used via the Android Native App Glue shipped with the Android NDK,
so that neither Java code nor a Gradle project is required to run the app.

******************************************************************************/

#pragma once

#include <Methane/Platform/Base/App.h>
#include <Methane/Platform/AppEnvironment.h>
#include <Methane/Platform/Input/Mouse.h>

#include <cstdint>

struct android_app;
struct AInputEvent;

namespace Methane::Platform::Android
{

class App : public Base::App // NOSONAR - this class requires destructor
{
public:
    // Native Activity application instance is passed by android_main() before the
    // application instance is constructed, because it is the only way for the application
    // entry point function to reach the Native Activity it is running in.
    static void SetNativeApp(android_app* native_app_ptr) noexcept;
    [[nodiscard]] static android_app* GetNativeApp() noexcept;
    [[nodiscard]] static App* GetInstance() noexcept;

    explicit App(const Settings& settings);
    ~App() override;

    // Base::App interface
    int      Run(const RunArgs& args) override;
    void     Alert(const Message& msg, bool deferred = false) override;
    void     SetWindowTitle(const std::string& title_text) override;
    bool     SetFullScreen(bool is_full_screen) override;
    float    GetContentScalingFactor() const override;
    uint32_t GetFontResolutionDpi() const override;
    void     Close() override;

protected:
    // Base::App interface
    void ShowAlert(const Message& msg) override;

private:
    // Native Activity application callbacks called from the application thread
    // while the pending events are polled in Run()
    static void    OnAppCommand(android_app* native_app_ptr, int32_t cmd);
    static int32_t OnInputEvent(android_app* native_app_ptr, AInputEvent* input_event_ptr);

    void HandleAppCommand(int32_t cmd);
    bool HandleInputEvent(const AInputEvent& input_event);
    bool HandleMotionEvent(const AInputEvent& input_event);
    bool HandleKeyEvent(const AInputEvent& input_event);

    void InitWindow();
    void TerminateWindow();
    void ResizeWindow();
    void ResizeView(const Data::FrameSize& frame_size);
    void UpdateDisplayDensity();
    void UpdateTouchMouseButton(uint32_t touches_count, Input::Mouse::ButtonState button_state);

    [[nodiscard]] bool IsReadyToRender() const noexcept;
    [[nodiscard]] bool IsViewResizeRequired() const noexcept;
    [[nodiscard]] bool IsWindowResizeRequired() const noexcept;
    [[nodiscard]] int  GetPollTimeoutMs() const;

    AppEnvironment       m_env{ };
    bool                 m_is_context_initialized = false;
    bool                 m_is_app_initialized     = false;
    bool                 m_is_window_active       = false;
    bool                 m_is_paused              = false;
    bool                 m_has_focus              = false;
    float                m_content_scaling_factor = 1.F;
    uint32_t             m_font_resolution_dpi    = 160U;
    Input::Mouse::Button m_pressed_mouse_button   = Input::Mouse::Button::Unknown;

    // Re-applying the view size is retried a limited number of times after every window event,
    // so that a resize which keeps failing can not spin the event processing loop in Run()
    bool                 m_is_window_resize_required   = false;
    uint32_t             m_window_resize_attempts_left = 0U;

    // A view resize which has failed with an error other than AppViewResizeRequiredError leaves the
    // render context partially resized, so that rendering and resizing are stopped until the exit
    bool                 m_has_resize_failed           = false;

    static App*         s_instance_ptr;    // NOSONAR - static instance is required by the Native Activity callbacks
    static android_app* s_native_app_ptr;  // NOSONAR - static instance is required by the application entry point
};

} // namespace Methane::Platform::Android
