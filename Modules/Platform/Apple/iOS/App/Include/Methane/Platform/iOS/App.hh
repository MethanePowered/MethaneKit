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

FILE: Methane/Platform/iOS/App.hh
iOS application implementation.

******************************************************************************/

#pragma once

#include <Methane/Platform/Base/App.h>
#include <Methane/Platform/iOS/AppEnvironment.hh>

#ifndef __OBJC__

using UIWindow = void;

#endif

namespace Methane::Platform::iOS
{

class App : public Base::App
{
public:
    static App* GetInstance();
    
    explicit App(const Base::App::Settings& settings);

    // Base::App interface
    void InitContext(const Platform::AppEnvironment& env, const Data::FrameSize& frame_size) override;
    int  Run(const RunArgs& args) override;
    void Alert(const Message& msg, bool deferred = false) override;
    void SetWindowTitle(const std::string& title_text) override;
    bool SetFullScreen(bool is_full_screen) override;
    float GetContentScalingFactor() const override;
    uint32_t GetFontResolutionDpi() const override;
    void Close() override;

    void SetWindow(UIWindow* ns_window);
    bool SetFullScreenInternal(bool is_full_screen) { return Base::App::SetFullScreen(is_full_screen); }
    UIWindow* GetWindow() { return m_ns_window; }

protected:
    // Base::App interface
    void ShowAlert(const Message& msg) override;

private:
    UIWindow* m_ns_window = nullptr;

    static App* s_instance_ptr;
};

} // namespace Methane::Platform::iOS
