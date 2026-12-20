# Methane Platform Android

Android implementation of the [Platform modules](../README.md), in namespace `Methane::Platform::Android`.
This group is added to the build by [Platform/CMakeLists.txt](../CMakeLists.txt) when the Android NDK
toolchain is used, which is checked before the Linux fallback because the NDK toolchain also defines
`UNIX`. Android always uses the Vulkan RHI backend.

| Module                           | CMake Target                        | Content                                          |
|----------------------------------|-------------------------------------|--------------------------------------------------|
| [App](App)                       | MethanePlatformAppAndroid           | `Android::App` Native Activity application       |
| [AppView](AppView)               | MethanePlatformAppViewAndroid       | `AppEnvironment` with the Native Activity handle |
| [Input/Keyboard](Input/Keyboard) | MethanePlatformInputKeyboardAndroid | `Keyboard::NativeKey` and its key translation    |
| [Utils](Utils)                   | MethanePlatformUtilsAndroid         | Android implementation of the platform utilities |

## Native Activity without Java

The application runs as an [Android Native Activity](https://developer.android.com/ndk/reference/group/native-activity),
so neither Java sources nor a Gradle project are needed: the whole application is the native shared
library referenced from `AndroidManifest.xml` by the `android.app.lib_name` meta-data. The activity
life-cycle and the input queue are delivered to the native code by the
[Android Native App Glue](../../../Externals/AndroidNativeAppGlue.cmake) static library, built from
the sources shipped with the NDK, which runs the application on its own thread and exposes it as an
`android_app` instance.

[`AppMain.cpp`](App/Sources/Methane/Platform/Android/AppMain.cpp) implements the `android_main()`
entry point of the glue. It stores the `android_app` instance with `Android::App::SetNativeApp()`
and calls `MethaneAppMain()`, which is the application's own `main()` function: tutorial sources are
kept platform-independent by compiling them with `-Dmain=MethaneAppMain` (see
[MethaneApplications.cmake](../../../CMake/MethaneApplications.cmake)), the same approach SDL takes.
The package name read from `/proc/self/cmdline` is passed as the single command-line argument, so
that the command-line parser always has a valid `argv[0]`.

## AppView

`AppEnvironment` deliberately stores only the `android_app*` and resolves the `ANativeWindow*`,
the `AAssetManager*` and the window size on demand. Android destroys the native window every time
the application goes to the background and creates a new one when it returns to the foreground, so
a stored window pointer would dangle in the environment copy kept by the render context. Resolving
it on demand keeps that copy valid for the whole application life-cycle and lets the Vulkan surface
be re-created for the new window after resume — see
[Vulkan/Android/PlatformExt.cpp](../../Graphics/RHI/Vulkan/Sources/Methane/Graphics/Vulkan/Android/PlatformExt.cpp),
which creates the surface with the `VK_KHR_android_surface` extension.

Four properties of that surface differ from the desktop platforms and are handled in
[Vulkan/RenderContext.cpp](../../Graphics/RHI/Vulkan/Sources/Methane/Graphics/Vulkan/RenderContext.cpp):

- **Surface format**: the Vulkan implementation of Android enumerates the formats of a window surface
  itself and offers only the RGBA ones, so that `RGBA8Unorm` is the default screen color format of a
  render context on Android, while the other platforms default to `BGRA8Unorm`.
- **Pre-transform**: Android reports the rotation of the display as the current transform of the
  window surface, and a swap-chain created with that transform tells the presentation engine that the
  application has rotated the rendered content itself. Methane renders in the coordinates of the
  application view, so the swap-chain is created with the identity transform whenever the surface
  supports it and the presentation engine performs the rotation.
- **Composite alpha**: Methane presents opaque frames, but an Android window surface supports the
  inherit mode alone, which leaves the blending to the window system, where the Native Activity window
  is opaque anyway, so that the first supported mode is taken instead of failing on the opaque one.
- **Surface capabilities are sampled once**: Android reads the geometry and the display transform of
  the native window when the window surface is created and keeps reporting them as the capabilities
  of that surface. After the display is rotated, the application view is resized to the new size
  while the existing surface still reports the extent and the transform of the previous orientation,
  so a swap-chain created from it would get images of that orientation, which the frame buffer
  textures and the render passes of the new frame size would then be created for. That breaks the
  requirement for a frame buffer to be no larger than its attachments
  (`VUID-VkFramebufferCreateInfo-pAttachments-00882`) and hangs the GPU — the Android emulator aborts
  with `Encountered device lost`. `RenderContext::Resize()` therefore re-creates the surface for the
  very same window whenever its extent does not match the size the view is being resized to, which
  samples the window anew and is a no-op on the platforms reporting the geometry of a window as the
  capabilities of its surface change.

## App implementation details

[`Android::App`](App/Include/Methane/Platform/Android/App.h) derives from [`Base::App`](../Base/App)
and runs the Native Activity event loop in `Run()`. Points worth knowing:

- **Event loop** polls the glue looper with `ALooper_pollOnce()`, blocking indefinitely while there
  is nothing to do and not blocking at all while there is a frame to render, a deferred message to
  write to the log or an application view size to re-apply. Rendering therefore resumes as soon as
  the window is created and stops completely while the application is in the background.
- **Window life-cycle** is driven by the `APP_CMD_INIT_WINDOW` / `APP_CMD_TERM_WINDOW` commands: the
  graphics context is initialized on the first window and the environment is re-read on each
  following one, while `APP_CMD_WINDOW_RESIZED` and `APP_CMD_CONFIG_CHANGED` resize the frame
  buffers, which also covers device rotation.
- **Input events** are translated from the `AInputEvent` queue. Touch events are mapped to mouse
  events, with the number of touches which are down selecting the button — one finger acts as the
  left button, two as the right and three as the middle — so the existing camera and application
  controllers work unchanged. The Back button closes the application when it is released.
- **Alerts** are written to the Android log instead of a dialog box, because showing a dialog would
  require Java code; an alert of `Message::Type::Error` closes the application, as there is no way
  for the user to dismiss it.
- **`Close()`** calls `ANativeActivity_finish()`, which asks the system to finish the activity and
  makes the event loop exit on the following `destroyRequested` flag.
- **Full-screen** is the only mode the window supports: `SetFullScreen()` just forwards to the base
  implementation, which updates the stored application setting and releases the pressed keys only
  when the requested mode differs from the stored one, and returns `false` without changing anything
  when it does not, while the window keeps covering the whole screen either way. The content scaling
  factor and the font resolution are taken from the display density reported in the activity
  configuration.

## Input/Keyboard

`Keyboard::NativeKey` holds the `AKEYCODE_*` key code and the `AMETA_*` meta-state mask of the key
event. `Keyboard::KeyConverter` maps them to the platform-independent `Keyboard::Key` and
`Keyboard::ModifierMask` values. `AKEYCODE_BACK` is mapped to `Keyboard::Key::Escape`, and because no
application action is bound to that key, `Android::App` closes the application itself when the
hardware or gesture Back button is released.

## Utils

An Android application has no executable file and no resource directory which could be found from
the process itself, as it is packaged in the APK and run by the Native Activity. `Android::App`
therefore takes these locations from the `ANativeActivity` instance and passes them to
`SetApplicationDataDir()` and `SetApplicationPackageName()`, which back the platform-independent
functions declared in [`Methane/Platform/Utils.h`](../Base/Utils/Include/Methane/Platform/Utils.h):

- `GetExecutableDir()` and `GetResourceDir()` return the internal data directory of the application.
- `GetExecutableFileName()` returns the name of the application package.
- `PrintToDebugOutput()` writes to the Android log with `__android_log_write()`, so messages are
  visible in `adb logcat`. The log tag is set to the application name by `Android::App` and
  defaults to `MethaneKit`; `SetLogTag()` can change it.

## Build and packaging

See the [Android Build with Android NDK](../../../Build/README.md#android-build-with-android-ndk)
section of the build instructions for the NDK prerequisites, the CMake presets and the
[Build/Android/Build.sh](../../../Build/Android/Build.sh) script. Applications are built as shared
libraries and packaged to a signed APK by
[MethaneAndroidPackaging.cmake](../../../CMake/MethaneAndroidPackaging.cmake) with the `aapt2`,
`zipalign` and `apksigner` tools of the Android SDK build-tools, again without Gradle.

The launcher icon of every package is the Methane logo, kept as the Android resource directory
[Resources/Icons/Android/res](../../../Resources/Icons/Android/res), which `aapt2 compile --dir`
turns into a flat archive and `aapt2 link -R` adds to the package with its resource table. It
declares an [adaptive icon](https://developer.android.com/develop/ui/views/launch/icon_design_adaptive)
in `mipmap-anydpi-v26`, used by Android 8 (API 26) and later, which is every device Methane runs
on, since it requires Android 9 (API 28). The foreground layer holds the logo inside the central
72dp safe zone of the 108dp layer, so that no part of it is cut off whatever icon shape the
launcher masks it to, over the white background layer declared in `values/ic_launcher_colors.xml`.
The `mipmap-<density>/ic_launcher.png` bitmaps of 48 to 192 dp remain as the legacy icon. All of
them are scaled from [Docs/Images/Logo/MethaneLogo.png](../../../Docs/Images/Logo/MethaneLogo.png).

## Running applications in the emulator

[Build/Android/CI/InstallApplications.sh](../../../Build/Android/CI/InstallApplications.sh) installs
every application built in a CMake build directory on a connected device or emulator, so that they can
be started by hand from the launcher afterwards, and nothing more. It requires a device or an already
started emulator, since an emulator installed to and then shut down again would leave nothing behind:

```console
./Build/Android/CI/InstallApplications.sh -c Debug Build/Output/Ninja-And-Sim-VK-Default/Build
```

Both scripts share the search of the application packages in a build directory, the Android SDK tools
and device discovery and the installation itself, which are kept in
[Build/Android/CI/ApplicationsCommon.sh](../../../Build/Android/CI/ApplicationsCommon.sh) and sourced
by each of them, so that both take the same build directory, the same `-c` configuration and the same
`-i` and `-x` application filters.

[Build/Android/CI/RunApplicationsTest.sh](../../../Build/Android/CI/RunApplicationsTest.sh) installs
and runs every application built in a CMake build directory on a connected device or emulator one by
one, and verifies that none of them exits early, crashes or writes a Vulkan error to the Android log.
Run `RunApplicationsTest.sh --help` for the options, including `--validation-layer-app`, which turns
on the Khronos validation layers of a separately installed layer package for every tested application.

When no device is connected, the script starts an emulator for the test run itself and shuts it down
when the run is over. It uses the AVD given with `--avd`, or the first AVD whose ABI matches the tested
packages: an Apple Silicon host has only `arm64-v8a` emulator images, so test the `Ninja-And-VK` presets
there rather than the `x86_64` `Ninja-And-Sim-VK` ones. `--keep-emulator` leaves the emulator running
for the following runs, `--emulator-args "-no-window"` starts it without a window, and `--no-emulator`
fails the run instead. The emulator is started in the host rendering mode, with crash reports turned off,
because the emulator otherwise stops before booting to ask about sending the report of its last crash:

```console
$ANDROID_HOME/emulator/emulator -avd <AVD> -gpu host -no-snapshot -no-audio -no-boot-anim -crash-report-mode never
```

The software rendering mode (`-gpu swiftshader_indirect`) runs the applications, but is no more
dependable than the host one: they initialize Vulkan and render on it, far more slowly, and the
emulator crash described below takes them down there too. Its
`Goldfish GFXStream (SwiftShader Device (Subzero))` physical device exposes a single queue family,
`{ Graphics | Compute | Transfer }` with a `queueCount` of 2, while the default
[DeviceCaps](../../Graphics/RHI/Interface/Include/Methane/Graphics/RHI/IDevice.h) ask for one render,
one transfer and one compute queue. `Device::ReserveQueueFamily()` shares the queues of a family
between the command list types when it has fewer of them than requested, which is what this device
and the mobile GPUs exposing one queue family need, since the Vulkan specification guarantees a queue
family with graphics and compute support but never more than one queue in it. The host rendering mode
needs no sharing, because gfxstream passes the queue families of the host GPU through — six of them
for an NVIDIA GPU, with eight queues in the compute family alone.

Note that the emulator itself crashes under the applications which render continuously. With emulator
`37.3.10.0` and the `Medium_Phone_API_37.0` image, only
[01-HelloTriangle](../../../Apps/01-HelloTriangle) — the one tutorial with no animations — ran through
a whole test period; every other application took the whole emulator process down with it within a few
seconds, leaving no device and no crash report. The fault is in the emulator, not in the applications:
running the emulator under a debugger catches the segmentation fault in its own host renderer thread,

```
Thread "RenderThread" received signal SIGSEGV, Segmentation fault.
#0  0x00007fffd522aaa4 in ?? () from <sdk>/emulator/lib64/libgfxstream_backend.so
#3  gfxstream::host::RenderThread::main() () from <sdk>/emulator/lib64/libgfxstream_backend.so
#4  gfxstream::base::Thread::thread_main(void*) () from <sdk>/emulator/lib64/libgfxstream_backend.so
```

while the applications write no native crash report of their own, the Khronos validation layers running
inside them report nothing, and the same layers loaded into the emulator process report nothing about
the Vulkan commands gfxstream forwards to the host. It reproduces on both an NVIDIA and an AMD host GPU
and is not avoided by `-feature -VulkanQueueSubmitWithCommands`. It is reported upstream as
[google/gfxstream#255](https://github.com/google/gfxstream/issues/255). So a physical device is the
dependable target for a full run, and the emulator is useful mostly for start-up, surface and
validation checks.

To check the Vulkan API use of the applications, configure with
`METHANE_ANDROID_VALIDATION_LAYERS_ENABLED=ON`, which downloads the `android-binaries` archive of a
[Vulkan-ValidationLayers release](https://github.com/KhronosGroup/Vulkan-ValidationLayers/releases)
and adds `libVkLayer_khronos_validation.so` of the target ABI to the `lib/<abi>` directory of every
`Debug` APK package, next to the native library of the application itself:

```console
cmake --preset Ninja-And-Sim-VK-Default -DMETHANE_ANDROID_VALIDATION_LAYERS_ENABLED=ON
cmake --build --preset Ninja-And-Sim-VK-Debug
```

The Vulkan loader of Android enumerates the layers of a debuggable application from that directory,
and Methane enables `VK_LAYER_KHRONOS_validation` by itself whenever the loader reports it available,
reporting its messages through the debug utils messenger to the Android log, so that no system setting
and no layer package of its own are needed. Neither the NDK nor the SDK ships the layer for Android;
set `METHANE_ANDROID_VALIDATION_LAYERS_DIR` to use an already downloaded copy, and
`METHANE_ANDROID_VALIDATION_LAYERS_VERSION` to pick another release. The layer is added to the `Debug`
packages alone, because only a build with no `NDEBUG` defined asks the loader for it.

Alternatively, name a separately installed layer package with the `--validation-layer-app` option of
the test script, which turns the layers on through the GPU debug layers settings of the system. Those
settings apply to debuggable applications only, which is what a `Debug` build produces.
