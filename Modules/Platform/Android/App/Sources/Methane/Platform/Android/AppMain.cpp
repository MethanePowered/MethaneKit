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

FILE: Methane/Platform/Android/AppMain.cpp
Android Native Activity application entry point.

Android Native Activity applications are started by the Android Native App Glue,
which calls android_main() in a dedicated thread instead of the standard main()
entry point function. This implementation of android_main() passes the Native
Activity application instance to Methane::Platform::Android::App and calls the
cross-platform application entry point function, which is defined as main() in
the application sources and is renamed to MethaneAppMain() by the
"main=MethaneAppMain" compile definition added to the application target by
the add_methane_application() CMake function. This way the same application
sources are built for all platforms with no Android-specific code in them.

******************************************************************************/

#include <Methane/Platform/Android/App.h>
#include <Methane/Platform/Android/Utils.h>
#include <Methane/Instrumentation.h>

#include <android/native_activity.h>
#include <android_native_app_glue.h>

#include <string>

// Cross-platform application entry point function, which is defined as main() in the application sources
int MethaneAppMain(int argc, const char* argv[]); // NOSONAR - declaration of the application entry point

extern "C" void android_main(android_app* native_app_ptr) // NOSONAR - Native Activity entry point called by the Android Native App Glue
{
    META_FUNCTION_TASK();
    Methane::Platform::Android::App::SetNativeApp(native_app_ptr);

    // Command line arguments are not passed to Android applications, but the application entry point
    // is parsing them with CLI11, which requires the program name to be passed as the first argument.
    // The null pointer after it terminates the argument vector the way a portable main() expects it.
    const std::string process_name = Methane::Platform::Android::GetProcessName();
    const char* arg_values[] = { process_name.empty() ? "MethaneApp" : process_name.c_str(), nullptr }; // NOSONAR - non-const array is required by the entry point signature

    MethaneAppMain(1, arg_values);

    // The activity is finished by Methane::Platform::Android::App::Close() during the normal shutdown,
    // but the entry point can also return before the event loop is started, for example when the command
    // line arguments are invalid, in which case the activity would stay visible and unresponsive
    if (!native_app_ptr->destroyRequested)
    {
        ANativeActivity_finish(native_app_ptr->activity);
    }

    Methane::Platform::Android::App::SetNativeApp(nullptr);
}
