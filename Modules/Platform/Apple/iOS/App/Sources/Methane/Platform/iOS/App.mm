/******************************************************************************

Copyright 2022 Evgeny Gorodetskiy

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

FILE: Methane/Platform/iOS/App.mm
iOS application implementation.

******************************************************************************/

#include <Methane/Platform/iOS/App.hh>
#include <Methane/Platform/Apple/Types.hh>
#include <Methane/Instrumentation.h>
#include <Methane/Checks.hpp>

#import "AppDelegate.hh"

namespace Methane::Platform::iOS
{

App* App::s_instance_ptr = nullptr;

static UIAlertActionStyle ConvertMessageTypeToNsAlertStyle(Base::App::Message::Type msg_type)
{
    META_FUNCTION_TASK();
    switch(msg_type)
    {
        case Base::App::Message::Type::Information: return UIAlertActionStyleDefault;
        case Base::App::Message::Type::Warning:     return UIAlertActionStyleCancel;
        case Base::App::Message::Type::Error:       return UIAlertActionStyleDestructive;
        default: META_UNEXPECTED_RETURN(msg_type, UIAlertActionStyleDestructive);
    }
}

App* App::GetInstance()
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
}

void App::InitContext(const Platform::AppEnvironment& /*env*/, const Data::FrameSize& /*frame_size*/)
{ }

int App::Run(const RunArgs& args)
{
    META_FUNCTION_TASK();
    const int base_return_code = Base::App::Run(args);
    if (base_return_code)
        return base_return_code;

    return UIApplicationMain(args.cmd_arg_count, const_cast<char* *>(args.cmd_arg_values), nil,
                             NSStringFromClass([AppDelegate class]));
}

void App::Alert(const Message& msg, bool deferred)
{
    META_FUNCTION_TASK();
    if (deferred)
    {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (!HasDeferredMessage())
                return;
            
            ShowAlert(GetDeferredMessage());
            ResetDeferredMessage();
        });
    }
    else
    {
        ShowAlert(msg);
    }

    Base::App::Alert(msg, deferred);
}

void App::SetWindowTitle(const std::string& title_text)
{
    META_FUNCTION_TASK();
    META_UNUSED(title_text);
}

void App::SetWindow(UIWindow* ns_window)
{
    META_FUNCTION_TASK();
    m_ns_window = ns_window;
}

void App::ShowAlert(const Message& msg)
{
    META_FUNCTION_TASK();
    
    AppDelegate* app_delegate = static_cast<AppDelegate*>([UIApplication sharedApplication].delegate);
    META_CHECK_NOT_NULL(app_delegate);

    [app_delegate alert: Methane::MacOS::ConvertToNsString(msg.title)
        withInformation: Methane::MacOS::ConvertToNsString(msg.information)
               andStyle: ConvertMessageTypeToNsAlertStyle(msg.type)];

    Base::App::ShowAlert(msg);
}

bool App::SetFullScreen(bool is_full_screen)
{
    META_FUNCTION_TASK();
    if (!Base::App::SetFullScreen(is_full_screen))
        return false;

    return true;
}

float App::GetContentScalingFactor() const
{
    META_FUNCTION_TASK();
    return static_cast<float>(m_ns_window.screen.nativeScale);
}

uint32_t App::GetFontResolutionDpi() const
{
    META_FUNCTION_TASK();
    return 72U * GetContentScalingFactor();
}

void App::Close()
{ }

} // namespace Methane::Platform::iOS
