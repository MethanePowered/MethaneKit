#[[****************************************************************************

Copyright 2026 Evgeny Gorodetskiy

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

*******************************************************************************

FILE: AndroidNativeAppGlue.cmake
Android Native App Glue static library built from the sources shipped with the
Android NDK. It implements ANativeActivity_onCreate entry point of the Native
Activity, runs the application in a dedicated thread calling android_main()
and translates activity life-cycle callbacks and input events to the queues
polled from that thread, which makes a Java/Gradle application project
unnecessary for Methane Kit applications.

*****************************************************************************]]

if(TARGET AndroidNativeAppGlue)
    return()
endif()

if(CMAKE_ANDROID_NDK)
    set(ANDROID_NDK_DIR "${CMAKE_ANDROID_NDK}")
elseif(ANDROID_NDK)
    set(ANDROID_NDK_DIR "${ANDROID_NDK}")
else()
    message(FATAL_ERROR "Android NDK location is unknown: neither CMAKE_ANDROID_NDK nor ANDROID_NDK is set, "
                        "use Android NDK CMake toolchain file with -DCMAKE_TOOLCHAIN_FILE=<ndk>/build/cmake/android.toolchain.cmake")
endif()

set(NATIVE_APP_GLUE_DIR "${ANDROID_NDK_DIR}/sources/android/native_app_glue")
if(NOT EXISTS "${NATIVE_APP_GLUE_DIR}/android_native_app_glue.c")
    message(FATAL_ERROR "Android Native App Glue sources were not found in directory '${NATIVE_APP_GLUE_DIR}' "
                        "of the Android NDK '${ANDROID_NDK_DIR}'")
endif()

add_library(AndroidNativeAppGlue STATIC
    "${NATIVE_APP_GLUE_DIR}/android_native_app_glue.h"
    "${NATIVE_APP_GLUE_DIR}/android_native_app_glue.c"
)

target_include_directories(AndroidNativeAppGlue
    PUBLIC
        "${NATIVE_APP_GLUE_DIR}"
)

target_link_libraries(AndroidNativeAppGlue
    PUBLIC
        android
        log
)

# NOTE: MethaneBuildOptions is intentionally not linked here, because the NDK sources
#       are not compiled cleanly with the maximum warnings level and warnings as errors.
set_target_properties(AndroidNativeAppGlue
    PROPERTIES
        FOLDER Externals
        POSITION_INDEPENDENT_CODE ON
)
