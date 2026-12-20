# Methane Kit Build Instructions 

- [Prerequisites](#prerequisites)
- [Fetch Sources](#fetch-sources)
  - [First time initialization](#first-time-initialization)
  - [Update sources to latest revision](#update-sources-to-latest-revision)
- [Building from Sources](#building-from-sources)
  - [Windows Build with Visual Studio](#windows-build-with-visual-studio)
  - [Linux Build with Unix Makefiles](#linux-build-with-unix-makefiles)
  - [MacOS Build with XCode](#macos-build-with-xcode)
  - [iOS and tvOS Build with XCode](#ios-and-tvos-build-with-xcode)
  - [Android Build with Android NDK](#android-build-with-android-ndk)
- [CMake Generator](#cmake-generator)
  - [CMake Options](#cmake-options)
  - [CMake Presets](#cMake-presets)

## Prerequisites

- **Common**
  - [CMake](https://cmake.org/download/) 3.18 or later
  - [Git](https://git-scm.com/downloads) (is required to fetch external dependent repositories using CPM)
- **Windows**
  - Windows 10 RS5 (build 1809) or later
  - Visual Studio 2022/2026 with MSVC v143 or later
  - Windows 10 SDK (latest)
  - Visual C++ ATL Support (required by DXC)
- **Linux**
  - Ubuntu 20.04 or later
  - GCC 9 or later
  - X11, XCB, LCov (optional for code coverage) libraries
  ```console
  sudo apt-get update && sudo apt-get install build-essential git cmake lcov xcb libx11-dev libx11-xcb-dev libxcb-sync-dev libxcb-randr0-dev
  ```
- **MacOS**
  - MacOS Sequoia 15.6 or later
  - XCode 26 or later with Command-Line Tools
  - Download Metal Toolchain
  ```bash
  xcodebuild -downloadComponent MetalToolchain
  ```
- **iOS / tvOS**
  - All MacOS prerequisites from above
  - iOS or tvOS simulator for running app in virtual environment
  - iOS or tvOS device with Apple Development Certificate (can be created with Apple ID from Xcode)
- **Android** (cross-compiled from Windows, Linux or MacOS build host)
  - [Android NDK](https://developer.android.com/ndk/downloads) r26 or later, with the `ANDROID_NDK_ROOT`
    environment variable set to its installation path
  - Android SDK with `build-tools` and `platforms` packages, which are required to package APK.
    It is located with the `ANDROID_SDK_ROOT` or `ANDROID_HOME` environment variable,
    or is derived from the NDK path when the NDK is installed inside the SDK:
  ```console
  sdkmanager "platform-tools" "build-tools;34.0.0" "platforms;android-34"
  ```
  - Java Development Kit (JDK) with `java`, `keytool` and `jar` tools, which are required to generate
    the debug signing key store, to zip the APK package and to run the `apksigner` tool from the Android SDK
    build tools. The JDK is looked up in `JAVA_HOME`, then on MacOS with `/usr/libexec/java_home`,
    then in the Java runtime bundled with Android Studio, and finally in `PATH` (except on MacOS,
    where `/usr/bin/java` is only a stub when no JDK is installed).
    APK packaging is disabled with a warning when any of these tools is missing.
  - Android 9 (API level 28) or later device or emulator with Vulkan 1.1 support
  
## Fetch Sources

### Notes
- Since v0.6, Methane Kit does not use Git submodules anymore and uses [CPM.cmake](https://github.com/cpm-cmake/CPM.cmake)
  to fetch dependent repositories during the CMake configuration stage. Therefore, it is possible to acquire sources
  with the `git clone` command or to download them as a ZIP archive using the `Code > Download ZIP` button.
- All [External](/Externals) dependencies are fetched to the `Build/Output/ExternalsCache/...` directory,
  which can be changed by adding `-DCPM_SOURCE_CACHE=<cache_path>` to the CMake configuration command.
- Consider enabling [paths longer than 260 symbols in Windows](https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation?tabs=powershell)
  to allow CMake to generate build subdirectories normally. Long paths can be enabled with this command run from an Administrator PowerShell terminal:
```powershell
New-ItemProperty -Path "HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem" -Name "LongPathsEnabled" -Value 1 -PropertyType DWORD -Force
```

### First time initialization

```console
git clone https://github.com/MethanePowered/MethaneKit.git
cd MethaneKit
```

### Update sources to latest revision

```console
cd MethaneKit
git pull
```

## Building from Sources

### <img src="https://github.com/MethanePowered/MethaneKit/blob/master/Docs/Images/Platforms/Windows.png" width=24 valign="middle"> Windows Build with Visual Studio

Start Command Prompt, go to `MethaneKit` root directory and either start auxiliary build script
or build with CMake command line to generate Visual Studio 2026 solution:

```console
set OUTPUT_DIR=Build\Output\VisualStudio\Win64-DX
cmake -S . -B %OUTPUT_DIR%\Build -G "Visual Studio 18 2026" -A x64 -DCMAKE_INSTALL_PREFIX="%cd%\%OUTPUT_DIR%\Install"
cmake --build %OUTPUT_DIR%\Build --config Release --target install
```

[Methane Graphics RHI](/Modules/Graphics/RHI) is built using **DirectX 12** graphics API by default on Windows.
Vulkan graphics API can be used instead by adding cmake generator option `-DMETHANE_GFX_VULKAN_ENABLED:BOOL=ON`.
Auxiliary build script [Build/Windows/Build.bat](/Build/Windows/Build.bat) can make it more simple for you:

```console
./Build/Windows/Build.bat [--vs2022] [--win32] [--debug] [--vulkan] [--graphviz] [--tracy] [--itt] [--cpu_profile] [--gpu_profile] [--logs] [--analyze SONAR_TOKEN]
```

Alternatively root [CMakeLists.txt](/CMakeLists.txt) can be opened directly in Visual Studio or 
[any other IDE with native CMake support](/README.md#development-environments) and [built using CMake presets](#cmake-presets).

Run built applications from the installation directory `Build\Output\VisualStudio\Win64-DX\Install\Apps`

### <img src="https://github.com/MethanePowered/MethaneKit/blob/master/Docs/Images/Platforms/Linux.png" valign="middle"> Linux Build with Unix Makefiles

Start Terminal, go to `MethaneKit` root directory, generate Unix Makefiles and build them with CMake command line:

```console
OUTPUT_DIR=Build/Output/Linux
cmake -S . -B $OUTPUT_DIR/Build -G "Unix Makefiles" -DCMAKE_INSTALL_PREFIX="$(pwd)/$OUTPUT_DIR/Install"
cmake --build $OUTPUT_DIR/Build --config Release --target install --parallel 8
```

[Methane Graphics RHI](/Modules/Graphics/RHI) is built using **Vulkan** graphics API on Linux.
Auxiliary build script [Build/Unix/Build.sh](/Build/Unix/Build.sh) can make it more simple for you:

```console
./Build/Unix/Build.sh [--debug] [--graphviz] [--analyze SONAR_TOKEN]
```

Alternatively root [CMakeLists.txt](/CMakeLists.txt) can be opened directly in
[any IDE with native CMake support](/README.md#development-environments) and [built using CMake presets](#cmake-presets).

Run built applications from the installation directory `Build/Output/Linux/Install/Apps`.
Note that in Ubuntu Linux even GUI applications should be started from "Terminal" app,
because of `noexec` permission set on user's home directory by security reasons.

### <img src="https://github.com/MethanePowered/MethaneKit/blob/master/Docs/Images/Platforms/MacOS.png" width=24 valign="middle"> MacOS Build with XCode

Start Terminal, go to `MethaneKit` root directory, generate XCode workspace and build it with CMake command line:

```console
OUTPUT_DIR=Build/Output/XCode/macOS
cmake -S . -B $OUTPUT_DIR/Build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_INSTALL_PREFIX="$(pwd)/$OUTPUT_DIR/Install"
cmake --build $OUTPUT_DIR/Build --config Release --target install
```

Note that starting with XCode 12 and Clang 12 build architectures have to be specified explicitly
using CMake generator command line option `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` to build the fat binary.
This option should be omitted with earlier versions of Clang on macOS.

Auxiliary build script [Build/Unix/Build.sh](/Build/Unix/Build.sh) can make it more simple for you:

```console
./Build/Unix/Build.sh [--debug] [--graphviz] [--vulkan VULKAN_SDK_PATH] [--analyze SONAR_TOKEN]
```

Alternatively root [CMakeLists.txt](/CMakeLists.txt) can be opened directly in Visual Studio or 
[any other IDE with native CMake support](/README.md#development-environments) and [built using CMake presets](#cmake-presets).

[Methane Graphics RHI](/Modules/Graphics/RHI) is built using **Metal** graphics API on MacOS by default.
Vulkan graphics API can be used instead by adding cmake generator option `-DMETHANE_GFX_VULKAN_ENABLED:BOOL=ON` or
by running `Build/Unix/Build.sh --vulkan`, but it requires Vulkan SDK installation with MoltenVK driver implementation
on top of Metal.

Run built applications from the installation directory `Build/Output/XCode/Install/Apps`.

### <img src="https://github.com/MethanePowered/MethaneKit/blob/master/Docs/Images/Platforms/iOS.png" width=24 valign="middle"> iOS and tvOS Build with XCode

Start Terminal, go to `MethaneKit` root directory, generate XCode workspace and build it with CMake command line:

```console
OUTPUT_DIR=Build/Output/XCode/iOS
cmake -S . -B $OUTPUT_DIR/Build -G Xcode -DCMAKE_TOOLCHAIN_FILE="Externals/iOS-Toolchain.cmake" -DPLATFORM=[SIMULATORARM64|OS64|SIMULATOR_TVOS|TVOS] -DDEPLOYMENT_TARGET=16.0 -DENABLE_ARC:BOOL=ON [-DAPPLE_DEVELOPMENT_TEAM=12345X6ABC] -DCMAKE_INSTALL_PREFIX="$(pwd)/$OUTPUT_DIR/Install"
cmake --build $OUTPUT_DIR/Build --config Release --target install -- -allowProvisioningUpdates
```

Please pay attention to correctly setting the following options:
- `CMAKE_TOOLCHAIN_FILE` should be set to [Externals/iOS-Toolchain.cmake](/Externals/iOS-Toolchain.cmake) for iOS/tvOS build
- `PLATFORM` defines Apple target platform where application will run:
  - `OS64` - build for 64-bit iOS device: iPhone or iPad
  - `TVOS` - build for tvOS device
  - `SIMULATORARM64` or `SIMULATOR64` - build for iOS simulator with Arm64 or x64 architecture (depending on your Mac CPU)
  - `SIMULATOR_TVOS` - build for tvOS simulator
- `DEPLOYMENT_TARGET` defines minimum version of the target platform
- `APPLE_DEVELOPMENT_TEAM` defines development team identifier used for code signing,
which is required to build for running on physical device (not required for simulator build).
This identifier depends on your signing preferences in Xcode and should look like this `12345X6ABC`.
It can be found inside the pre-configured for signing `.xcodeproj` file contents (which can be opened with VSCode)
by searching for the value of parameter named `DEVELOPMENT_TEAM`.
- `ENABLE_ARC` set to `ON` to enable automatic reference counting in Apple Clang build.
- Note that `cmake --build` command contains extra argument `-allowProvisioningUpdates` passed to the underlying 
`xcodebuild` command line tool, which allows Xcode to update or add missing provisioning profiles for code signing.

Auxiliary build script [Build/Unix/Build.sh](/Build/Unix/Build.sh) can make it more simple for you:

```console
./Build/Unix/Build.sh --apple-platform [SIMULATORARM64|OS64|SIMULATOR_TVOS|TVOS] [--apple-dev-team 12345X6ABC] [--apple-deploy-target 16.0] [--debug]
```

Please open generated Xcode workspace, select application schema and run it on iOS / tvOS device or simulator from the Xcode IDE.

### Android Build with Android NDK

Android applications are built with the CMake toolchain file shipped with the
[Android NDK](https://developer.android.com/ndk/downloads) and are run by the
[Android Native Activity](https://developer.android.com/ndk/reference/group/native-activity)
using the [Android Native App Glue](https://developer.android.com/ndk/samples/sample_na),
so that neither Java code nor a Gradle project is required.
Every tutorial application is built as a native shared library `lib<AppName>.so`, which is packaged
to `<AppName>.apk` with the Android SDK command line tools `aapt2`, `zipalign` and `apksigner`.

Start Terminal, go to `MethaneKit` root directory and build with the CMake command line:

```console
OUTPUT_DIR=Build/Output/Android
cmake -S . -B $OUTPUT_DIR/Build -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake" \
      -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static \
      -DCMAKE_INSTALL_PREFIX="$(pwd)/$OUTPUT_DIR/Install"
cmake --build $OUTPUT_DIR/Build --target install --parallel 8
```

Please pay attention to correctly setting the following options:
- `CMAKE_TOOLCHAIN_FILE` should be set to the `build/cmake/android.toolchain.cmake` file of the Android NDK
- `ANDROID_ABI` defines the target ABI: `arm64-v8a` (devices) or `x86_64` (emulator). The 32-bit ABIs
  `armeabi-v7a` and `x86` are not supported, because [HLSL++](https://github.com/redorav/hlslpp) does
  not implement double precision vectors for them, while Methane graphics types, such as `Viewport`,
  are based on those vectors
- `ANDROID_PLATFORM` defines the minimum Android API level, which can not be lower than `android-28`,
  because [Methane Graphics RHI](/Modules/Graphics/RHI) creates a Vulkan 1.1 instance, which is
  available since Android 9 (API level 28)
- `ANDROID_STL` should be set to `c++_static`, because the application is packaged as a single shared
  library and the shared C++ runtime library would have to be added to the APK package manually
- `METHANE_GFX_VULKAN_ENABLED` is forcibly enabled, because **Vulkan** is the only graphics API
  supported on Android
- `METHANE_TESTS_BUILD_ENABLED` is disabled by default, because cross-compiled test executables can
  not be run on the build host, which is required to register Catch2 test cases in CTest

Auxiliary build script [Build/Android/Build.sh](/Build/Android/Build.sh) can make it more simple for you,
including installation of the built APK packages to the connected device:

```console
./Build/Android/Build.sh [--abi arm64-v8a] [--api-level 28] [--target-sdk 34] [--debug] [--no-apk] [--install]
```

Built APK packages can be installed and run on a device or emulator with the Android SDK platform tools:

```console
adb install -r Build/Output/Android/Install/Apps/MethaneHelloTriangle.apk
adb shell am start -n com.methanepowered.methanehellotriangle/android.app.NativeActivity
adb logcat -s "Methane Hello Triangle"
```

The log tag of an application is its name as it is passed to `Graphics::CombinedAppSettings`,
which is `Methane Hello Triangle` for the tutorial above, and not the name of its CMake target.
Packages which were built but not installed with the `install` target are in the
`<build-dir>/Apps/<tutorial>/<configuration>` directory.

Note that Methane Kit applications have no window title and no message dialogs on Android, so that
the heads-up display is shown in the application user interface and all messages, including errors,
are written to the Android log, which can be read with `adb logcat` as shown above.
Multiple touches are translated to mouse buttons the same way as it is done on iOS:
one touch acts as the left mouse button, two touches as the right one and three touches as the middle one.

## CMake Generator

### CMake Options

Build options listed in table below can be used in cmake generator command line:

```console
cmake -G [Generator] ... -D[BUILD_OPTION_NAME]:BOOL=[ON|OFF]
```

| Build Option Name                                            | Initial Value                     | Default Preset                    | Profiling Preset                 | Description                                                                                  |
|--------------------------------------------------------------|-----------------------------------|-----------------------------------|----------------------------------|----------------------------------------------------------------------------------------------|
| <sub>METHANE_GFX_VULKAN_ENABLED</sub>                        | <sub><b>OFF</b></sub>             | <sub><b>...</b></sub>             | <sub><b>...</b></sub>            | <sub>Enable Vulkan graphics API instead of platform native API</sub>                         |
| <sub>METHANE_APPS_BUILD_ENABLED</sub>                        | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>             | <sub>Enable applications build</sub>                                                         |
| <sub>METHANE_TESTS_BUILD_ENABLED</sub>                       | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>              | <sub><b>OFF</b></sub>            | <sub>Enable tests build</sub>                                                                |
| <sub>METHANE_RHI_PIMPL_INLINE_ENABLED</sub>                  | <sub><b>ON (in Release)</b></sub> | <sub><b>ON (in Release)</b></sub> | <sub><b>ON</b></sub>             | <sub>Enable RHI PIMPL implementation inlining</sub>                                          |
| <sub>METHANE_PRECOMPILED_HEADERS_ENABLED</sub>               | <sub><b>ON (not Apple)</b></sub>  | <sub><b>ON (not Apple)</b></sub>  | <sub><b>ON (not Apple)</b></sub> | <sub>Enable precompiled headers</sub>                                                        |
| <sub>METHANE_CHECKS_ENABLED</sub>                            | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>             | <sub>Enable runtime checks of input arguments</sub>                                          |
| <sub>METHANE_RUN_TESTS_DURING_BUILD</sub>                    | <sub><b>ON</b></sub>              | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>          | <sub>Enable test auto-run after module build</sub>                                           |
| <sub>METHANE_UNITY_BUILD_ENABLED</sub>                       | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>             | <sub>Enable unity build speedup for some modules</sub>                                       |
| <sub>METHANE_CODE_COVERAGE_ENABLED</sub>                     | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>          | <sub>Enable code coverage data collection with GCC and Clang</sub>                           |
| <sub>METHANE_SHADERS_CODEVIEW_ENABLED</sub>                  | <sub><em>OFF</em></sub>           | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>             | <sub>Enable shaders code symbols viewing in debug tools</sub>                                |
| <sub>METHANE_OPEN_IMAGE_IO_ENABLED</sub>                     | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>          | <sub>Enable using OpenImageIO library for images loading</sub>                               |
| <sub>METHANE_COMMAND_DEBUG_GROUPS_ENABLED</sub>              | <sub><em>OFF</em></sub>           | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>             | <sub>Enable command list debug groups with frame markup</sub>                                |
| <sub>METHANE_LOGGING_ENABLED</sub>                           | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>          | <sub>Enable debug logging</sub>                                                              |
| <sub>METHANE_ANDROID_VALIDATION_LAYERS_ENABLED</sub>         | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>          | <sub>Enable packaging of the Khronos Vulkan validation layers to the Debug Android APK packages</sub> |
| <sub>METHANE_SCOPE_TIMERS_ENABLED</sub>                      | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><b>ON</b></sub>             | <sub>Enable low-overhead profiling with scope-timers</sub>                                   |
| <sub>METHANE_ITT_INSTRUMENTATION_ENABLED</sub>               | <sub><em>OFF</em></sub>           | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>             | <sub>Enable ITT instrumentation for trace capture with Intel GPA or VTune</sub>              |
| <sub>METHANE_ITT_METADATA_ENABLED</sub>                      | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><b>ON</b></sub>             | <sub>Enable ITT metadata for tasks and events like function source locations</sub>           |
| <sub>METHANE_GPU_INSTRUMENTATION_ENABLED</sub>               | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><b>ON</b></sub>             | <sub>Enable GPU instrumentation to collect command list execution timings</sub>              |
| <sub>METHANE_TRACY_PROFILING_ENABLED</sub>                   | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><b>ON</b></sub>             | <sub>Enable realtime profiling with Tracy</sub>                                              |
| <sub>METHANE_TRACY_PROFILING_ON_DEMAND</sub>                 | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><b>ON</b></sub>             | <sub>Enable Tracy data collection on demand, after client connection</sub>                   |
| <sub>METHANE_MEMORY_SANITIZER_ENABLED</sub>                  | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><b>OFF</b></sub>            | <sub>Enable memory address sanitizer in compiler and linker</sub>                            |
| <sub>METHANE_APPLE_CODE_SIGNING_ENABLED</sub>                | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><b>OFF</b></sub>            | <sub>Enable code signing on Apple platforms (requires APPLE_DEVELOPMENT_TEAM)</sub>          |
| <sub>METHANE_METAL_FRAMES_SYNC_WITH_DISPATCH_SEMAPHORE</sub> | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>          | <sub>Enable Metal frame synchronization with dispatch semaphore instead of fence</sub>       |
| <sub>METHANE_METAL_SHADER_CONVERTER_ENABLED</sub>            | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>           | <sub><em>OFF</em></sub>          | <sub>Enable Metal Shader Converter instead of SPIRV-Cross (Experimental)</sub>               |
| <sub>METHANE_METAL_ARGUMENT_BUFFERS_ENABLED</sub>            | <sub><em>ON</em></sub>            | <sub><em>ON</em></sub>            | <sub><em>ON</em></sub>           | <sub>Enable Metal Argument Buffers for shader bindings with SPIRV-Cross (Experimental)</sub> |
| <sub>METHANE_ANDROID_APK_ENABLED</sub>                       | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>              | <sub><b>ON</b></sub>             | <sub>Enable Android APK packaging with the Android SDK build tools</sub>                     |

Android APK packaging is additionally configured with the following string options:

| Build Option Name                              | Default Value                          | Description                                                                                                               |
|------------------------------------------------|----------------------------------------|---------------------------------------------------------------------------------------------------------------------------|
| <sub>METHANE_ANDROID_TARGET_SDK_VERSION</sub>  | <sub>34</sub>                          | <sub>Android target SDK version written to the application manifest</sub>                                                  |
| <sub>METHANE_ANDROID_PACKAGE_PREFIX</sub>      | <sub>com.methanepowered</sub>          | <sub>Prefix of the Android application package identifier</sub>                                                            |
| <sub>METHANE_ANDROID_KEYSTORE</sub>            | <sub>`~/.android/debug.keystore`</sub> | <sub>Key store used to sign APK packages; a debug key store is generated in the build directory when it does not exist</sub> |
| <sub>METHANE_ANDROID_KEYSTORE_PASS</sub>       | <sub>android</sub>                     | <sub>Password of the key store used to sign APK packages</sub>                                                              |
| <sub>METHANE_ANDROID_KEY_ALIAS</sub>           | <sub>androiddebugkey</sub>             | <sub>Alias of the key used to sign APK packages</sub>                                                                      |
| <sub>METHANE_ANDROID_KEY_PASS</sub>            | <sub>android</sub>                     | <sub>Password of the key used to sign APK packages</sub>                                                                   |

APK packaging is skipped with a warning when the Android SDK build tools are not found,
in which case only the application native libraries are built.

### CMake Presets

[CMake Presets](/CMakePresets.json) can be used to configure and build project with a set of predefined options (CMake 3.20 is required):
```console
cmake --preset [ConfigPresetName]
cmake --build --preset [BuildPresetName] --target install
```

Configure preset names `[ConfigPresetName]` can be listed with `cmake --list-presets` and are constructed according to the next schema using compatible kets according to preset matrix:
```console
[ConfigPresetName] = [VS2022|VS2026|Xcode|Make|Ninja]-[Win64|Win32|Win|Lin|Mac|iOS|tvOS|And]-[Sim]-[DX|VK|MTL]-[Default|Profile|Scan]
```

| Presets Matrix | VS2022|VS2026 | Xcode     | Make      | Ninja   |   
|----------------|---------------|-----------|-----------|---------|
| Win64          | DX / VK       | -         | -         | -       |
| Win32          | DX / VK       | -         | -         | -       |
| Win            | -             | -         | -         | DX / VK |
| Lin            | -             | -         | VK        | VK      |
| Mac            | -             | MTL       | -         | MTL     |
| iOS [-Sim]     | -             | MTL       | -         | -       |
| tvOS [-Sim]    | -             | MTL       | -         | -       |
| And [-Sim]     | -             | -         | -         | VK      |

Android presets require the `ANDROID_NDK_ROOT` environment variable to be set to the Android NDK
installation path and build for the `arm64-v8a` (`And`) and `x86_64` emulator (`And-Sim`) ABIs:

```console
cmake --preset Ninja-And-VK-Default
cmake --build --preset Ninja-And-VK-Release
```

Build preset names `[BuildPresetName]` can be listed with `cmake --list-presets build` and are constructed according to the same schema, but `Default` suffix should be replaced with `Debug` or `Release` configuration name. Only compatible configure and build presets can be used together either with the same name, or with `Debug` or `Release` instead of `Default`. `Ninja` presets should be used from 
"x64/x86 Native Tools Command Prompt for VS2026" command line environment on Windows or directly from Visual Studio.

[GitHub Actions](https://github.com/MethanePowered/MethaneKit/actions) CI builds are configured with these CMake presets.
CMake presets can be also used in [VS2026 and VS Code](https://devblogs.microsoft.com/cppblog/cmake-presets-integration-in-visual-studio-and-visual-studio-code/)
to reproduce CI builds on the development system with a few configuration options in IDE UI.
