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

FILE: Methane/Platform/Base/App.cpp
Base application interface and platform-independent implementation.

******************************************************************************/

#include <Methane/Platform/Base/App.h>
#include <Methane/Platform/Utils.h>
#include <Methane/Platform/Logger.h>
#include <Methane/Platform/Input/Controller.h>
#include <Methane/ScopeTimer.h>
#include <Methane/Instrumentation.h>
#include <Methane/Checks.hpp>
#include <Methane/Version.h>

#include <CLI/CLI.hpp>
#include <taskflow/core/async.hpp>
#include <taskflow/core/executor.hpp>

#include <sstream>
#include <vector>
#include <string_view>
#include <cstdlib>

namespace Methane::Platform::Base
{

static bool WriteControllerHeaderToHelpStream(std::stringstream& help_stream, const Input::Controller& controller, bool is_first_controller)
{
    if (!is_first_controller)
        help_stream << std::endl;

    if (!controller.GetControllerName().empty())
    {
        if (!is_first_controller)
            help_stream << std::endl;

        help_stream << controller.GetControllerName();
        return true;
    }

    return false;
}

static void WriteKeyDescriptionToHelpStream(std::stringstream& help_stream, std::string_view single_offset, std::string_view controller_offset,
                                            bool first_line, bool& header_present, const Input::IHelpProvider::KeyDescription& key_description)
{
    if (key_description.first.empty())
    {
        help_stream << std::endl << std::endl << controller_offset << key_description.second << ":";
        header_present = true;
        return;
    }

    if (first_line && !header_present)
    {
        help_stream << std::endl;
    }
    help_stream << std::endl << controller_offset;
    if (header_present)
    {
        help_stream << single_offset;
    }
    help_stream << key_description.first;
    if (!key_description.second.empty())
    {
        help_stream << " - " << key_description.second;
    }
}

template<typename ScalarType>
static CLI::Option& AddRectSizeOption(CLI::App &app, const std::string& name, Data::RectSize<ScalarType>& rect_size, const std::string& description = "", bool defaulted = false)
{
    META_FUNCTION_TASK();
    CLI::callback_t parse_fn = [&rect_size](CLI::results_t res)
    {
        if (std::array<ScalarType, 2> dimensions{{ ScalarType{}, ScalarType{} }};
            CLI::detail::lexical_cast(res[0], dimensions[0]) &&
            CLI::detail::lexical_cast(res[1], dimensions[1]))
        {
            rect_size.SetWidth(dimensions[0]);
            rect_size.SetHeight(dimensions[1]);
            return true;
        }
        return false;
    };

    CLI::Option* option_ptr = app.add_option(name, parse_fn, description, defaulted);
    META_CHECK_NOT_NULL(option_ptr);

    option_ptr->type_name("[W H]");
    option_ptr->type_size(2);
    if(defaulted)
    {
        option_ptr->default_str(fmt::format("{} {}", rect_size.GetWidth(), rect_size.GetHeight()));
    }
    return *option_ptr;
}

App::App(const App::Settings& settings)
    : CLI::App(settings.name, GetExecutableFileName())
    , m_settings(settings)
{
    META_THREAD_NAME("Main Thread");
    META_FUNCTION_TASK();
    META_SCOPE_TIMERS_INITIALIZE(Methane::Platform::Logger);

    AddRectSizeOption(*this, "-w,--wnd-size", m_settings.size, "Window size in pixels or as ratio of desktop size", true);
    add_option("-f,--full-screen", m_settings.is_full_screen, "Full-screen mode");
    add_flag("--print_debug_messages_to_console", m_print_debug_messages_to_console,
             "Print debug messages, including graphics API validation errors and warnings, "
             "to console output instead of platform debug output");

#ifdef __APPLE__
    // When application is opened on MacOS with its Bundle,
    // OS adds an additional command-line option which looks like "-psn_0_23004655" which should be allowed
    allow_extras();
#endif
}

App::~App()
{
    META_FUNCTION_TASK();
    if (m_parallel_executor_ptr)
        m_parallel_executor_ptr->wait_for_all();
}

int App::Run(const RunArgs& args)
{
    META_FUNCTION_TASK();
    try
    {
        parse(args.cmd_arg_count, args.cmd_arg_values);
    }
    catch (const CLI::CallForHelp&)
    {
        std::cout << help(); // NOSONAR
        return 1;
    }
    catch (const CLI::ParseError& e)
    {
        std::cerr << "Failed to parse command line:" << std::endl; // NOSONAR
        return exit(e);
    }

    // Redirection of the debug output to console has to be enabled before graphics API is initialized
    SetPrintToConsoleEnabled(m_print_debug_messages_to_console);
    return 0;
}

void App::Init()
{
    META_FUNCTION_TASK();
    m_initialized = true;
}

void App::ChangeWindowBounds(const Data::FrameRect& window_bounds)
{
    META_FUNCTION_TASK();
    m_window_bounds = window_bounds;
}

void App::StartResizing()
{
    META_FUNCTION_TASK();
    META_CHECK_FALSE(m_is_resizing);
    m_is_resizing = true;

    META_LOG("\n========================== START RESIZING ==========================");
}

void App::EndResizing()
{
    META_FUNCTION_TASK();
    META_CHECK_TRUE(m_is_resizing);
    m_is_resizing = false;

    META_LOG("\n========================== END RESIZING ==========================");
}

bool App::Resize(const Data::FrameSize& frame_size, bool is_minimized)
{
    META_FUNCTION_TASK();
    const bool is_resizing = !is_minimized && m_frame_size != frame_size;

    m_is_resize_required_to_render = false;
    m_is_minimized = is_minimized;
    if (!m_is_minimized)
    {
        m_frame_size = frame_size;
    }

    // Resizing is stopped after an error the same way as rendering is stopped in UpdateAndRender():
    // Init() sets m_initialized before the derived application has finished its own initialization,
    // so an Init() interrupted by an exception leaves partially constructed application state, which
    // the platform apps would otherwise keep resizing until the error alert terminates the process.
    return m_initialized && is_resizing && !HasError();
}

void App::Alert(const Message& msg, bool deferred)
{
    META_FUNCTION_TASK();
    if (!deferred)
        return;

    m_deferred_message_ptr.reset(new Message(msg));
}

void App::ShowAlert(const Message&)
{
    META_FUNCTION_TASK();

    // Message box interrupts message loop so that application looses all key release events
    // We assume that user has released all previously pressed keys and simulate these events
    m_input_state.ReleaseAllKeys();
}

bool App::HasError() const noexcept
{
    META_FUNCTION_TASK();
    return m_deferred_message_ptr ? m_deferred_message_ptr->type == Message::Type::Error : false;
}

tf::Executor& App::GetParallelExecutor() const
{
    META_FUNCTION_TASK();
    if (!m_parallel_executor_ptr)
        m_parallel_executor_ptr = std::make_unique<tf::Executor>();

    return *m_parallel_executor_ptr;
}

bool App::SetFullScreen(bool is_full_screen)
{
    META_FUNCTION_TASK();
    if (m_settings.is_full_screen == is_full_screen)
        return false;

    m_settings.is_full_screen = is_full_screen;
    m_input_state.ReleaseAllKeys();

    return true;
}

bool App::SetKeyboardFocus(bool has_keyboard_focus)
{
    META_FUNCTION_TASK();
    if (m_has_keyboard_focus == has_keyboard_focus)
        return false;

    m_has_keyboard_focus = has_keyboard_focus;
    m_input_state.ReleaseAllKeys();

    return true;
}

std::string App::GetControlsHelp() const
{
    META_FUNCTION_TASK();
    std::stringstream help_stream;
    std::string single_offset = "    ";
    bool is_first_controller  = true;

    for (const Ptr<Input::Controller>& controller_ptr : GetInputState().GetControllers())
    {
        META_CHECK_NOT_NULL(controller_ptr);
        if (!controller_ptr)
            continue;

        const Input::IHelpProvider::HelpLines help_lines = controller_ptr->GetHelp();
        if (help_lines.empty())
            continue;

        const std::string controller_offset = WriteControllerHeaderToHelpStream(help_stream, *controller_ptr, is_first_controller) ? single_offset : "";
        is_first_controller = false;

        bool first_line = true;
        bool header_present = false;
        for (const Input::IHelpProvider::KeyDescription& key_description : help_lines)
        {
            WriteKeyDescriptionToHelpStream(help_stream, single_offset, controller_offset, first_line, header_present, key_description);
            first_line  = false;
        }
    }

    if (!is_first_controller)
    {
        help_stream << std::endl;
    }
    help_stream << std::endl << "Powered by " << METHANE_PRODUCT_NAME <<" v" METHANE_VERSION_STR
                << std::endl << METHANE_PRODUCT_URL;
    return help_stream.str();
}

void App::ShowControlsHelp()
{
    META_FUNCTION_TASK();
    Alert({
        App::Message::Type::Information,
        "Application Controls Help",
        GetControlsHelp()
    });
}

void App::ShowCommandLineHelp()
{
    META_FUNCTION_TASK();
    Alert({
        App::Message::Type::Information,
        "Application Command-Line Help",
        GetCommandLineHelp()
    });
}

const App::Message& App::GetDeferredMessage() const
{
    META_FUNCTION_TASK();
    META_CHECK_NOT_NULL(m_deferred_message_ptr);
    return *m_deferred_message_ptr;
}

bool App::UpdateAndRender()
{
    META_FUNCTION_TASK();
    if (HasError() || m_is_resize_required_to_render)
        return false;

    Update();

    try
    {
        Render();
    }
    catch(const AppViewResizeRequiredError&)
    {
        // Prevent further rendering until next Resize event.
        // This is a fix for dirty X11/NVidia Vulkan error vk::OutOfDateKHRError:
        // see https://github.com/MethanePowered/MethaneKit/issues/105
        m_is_resize_required_to_render = true;
    }
    return true;
}

} // namespace Methane::Platform::Base
