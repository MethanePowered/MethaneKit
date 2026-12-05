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

FILE: Methane/Platform/Base/App.h
Base application interface and platform-independent implementation.

******************************************************************************/

#pragma once

#include <Methane/Platform/IApp.h>

#include <Methane/Platform/AppView.h>
#include <Methane/Platform/Input/State.h>
#include <Methane/Memory.hpp>
#include <Methane/Instrumentation.h>

#include <CLI/App.hpp>

#include <fmt/format.h>
#include <string_view>

namespace tf // NOSONAR
{
// TaskFlow Executor class forward declaration from <taskflow/core/executor.hpp>
class Executor;
}

namespace Methane::Platform::Base
{

class App // NOSONAR
    : public CLI::App
    , public IApp
{
public:
    explicit App(const Settings& settings);
    ~App() override;

    App(const App&) = delete;
    App(App&&) = delete;

    App& operator=(const App&) = delete;
    App& operator=(App&&) = delete;

    // IApp overrides
    int  Run(const RunArgs& args) override;
    void Init() override;
    void ChangeWindowBounds(const Data::FrameRect& window_bounds) override;
    void StartResizing() override;
    void EndResizing() override;
    bool Resize(const Data::FrameSize& frame_size, bool is_minimized) override;
    void Alert(const Message& msg, bool deferred = false) override;
    bool SetFullScreen(bool is_full_screen) override;
    bool SetKeyboardFocus(bool has_keyboard_focus) override;
    void ShowControlsHelp() override;
    void ShowCommandLineHelp() override;
    void ShowParameters() override { /* no parameters are displayed by default, but can be overridden */ }

    bool InitContextWithErrorHandling(const Platform::AppEnvironment& env, const Data::FrameSize& frame_size)
    { return ExecuteWithErrorHandling("Render Context Initialization", true, *this, &App::InitContext, env, frame_size); }

    bool InitWithErrorHandling()            { return ExecuteWithErrorHandling("Application Initialization", true, *this, &App::Init); }
    bool UpdateAndRenderWithErrorHandling() { return ExecuteWithErrorHandling("Application Rendering", false, *this, &App::UpdateAndRender); }

    template<typename FuncType, typename... ArgTypes>
    void ProcessInputWithErrorHandling(FuncType&& func_ptr, ArgTypes&&... args)
    { ExecuteWithErrorHandling("Application Input", false, m_input_state, std::forward<FuncType>(func_ptr), std::forward<ArgTypes>(args)...); }

    tf::Executor&           GetParallelExecutor() const;
    const Settings&         GetPlatformAppSettings() const noexcept { return m_settings; }
    const Input::State&     GetInputState() const noexcept          { return m_input_state; }
    const Data::FrameSize&  GetFrameSize() const noexcept           { return m_frame_size; }
    bool                    IsMinimized() const noexcept            { return m_is_minimized; }
    bool                    IsResizing() const noexcept             { return m_is_resizing; }
    bool                    HasKeyboardFocus() const noexcept       { return m_has_keyboard_focus; }
    bool                    HasError() const noexcept;

protected:
    // App interface
    virtual AppView GetView() const = 0;
    virtual void ShowAlert(const Message& msg);

    std::string GetControlsHelp() const;
    std::string GetCommandLineHelp() const { return CLI::App::help(); }

    void AddInputControllers(const Ptrs<Input::Controller>& controllers) { m_input_state.AddControllers(controllers); }
    void Deinitialize() { m_initialized = false; }
    bool IsResizeRequiredToRender() const noexcept { return m_is_resize_required_to_render; }

    // Discards the stored frame size, so that the next Resize() call is carried out down to the
    // graphics render context even when the frame size has not changed. Resize() stores the frame
    // size before the render context is resized, which is why re-applying a resize that has failed
    // would otherwise be skipped as a no-op, leaving the render context unresized.
    void DiscardFrameSize() noexcept { m_frame_size = {}; }

    bool HasDeferredMessage() const noexcept { return !!m_deferred_message_ptr; }
    const Message& GetDeferredMessage() const;
    void ResetDeferredMessage() noexcept { m_deferred_message_ptr.reset(); }

    template<typename ScalarType>
    static ScalarType GetScaledSize(float scaled_size, ScalarType full_size)
    {
        return static_cast<ScalarType>(scaled_size < 1.F ? scaled_size * static_cast<float>(full_size) : scaled_size);
    }

    template<typename ObjectType, typename FuncType, typename... ArgTypes>
    bool ExecuteWithErrorHandling(std::string_view stage_name, bool is_error_deferred, ObjectType& obj, FuncType&& func_ptr, ArgTypes&&... args)
#ifdef _DEBUG
        const
#endif
    {
        // We do not catch exceptions in Debug build to let them be handled by the Debugger
#ifndef _DEBUG
        try
        {
#else
        META_UNUSED(stage_name);
        META_UNUSED(is_error_deferred);
#endif
            (obj.*std::forward<FuncType>(func_ptr))(std::forward<ArgTypes>(args)...);
#ifndef _DEBUG
        }
        catch (const std::exception& e) // NOSONAR - general exception type is caught intentionally here
        {
            Alert({ Message::Type::Error, fmt::format("{} Error", stage_name), e.what() }, is_error_deferred);
            return false;
        }
        catch (...) // NOSONAR - all exception types are caught intentionally here
        {
            Alert({ Message::Type::Error, fmt::format("{} Error", stage_name), "Unknown exception occurred." }, is_error_deferred);
            return false;
        }
#endif
        return true;
    }

private:
    bool UpdateAndRender();

    Settings        m_settings;
    Data::FrameRect m_window_bounds;
    Data::FrameSize m_frame_size;
    Ptr<Message>    m_deferred_message_ptr;
    bool            m_is_minimized = false;
    bool            m_initialized = false;
    bool            m_is_resizing = false;
    bool            m_is_resize_required_to_render = false;
    bool            m_has_keyboard_focus = false;
    bool            m_print_debug_messages_to_console = false;
    Input::State    m_input_state;

    mutable UniquePtr<tf::Executor> m_parallel_executor_ptr;
};

} // namespace Methane::Platform::Base
