# Methane Platform Windows

Windows implementation of the [Platform modules](../README.md), in namespace `Methane::Platform::Windows`.
This group is added to the build by [Platform/CMakeLists.txt](../CMakeLists.txt) when `WIN32` is set.

| Module                                           | CMake Target                        | Content                                             |
|--------------------------------------------------|-------------------------------------|-----------------------------------------------------|
| [App](App)                                       | MethanePlatformAppWindows           | `Windows::App` Win32 windowed application           |
| [AppView](AppView)                               | MethanePlatformAppViewWindows        | `AppEnvironment` with the native window handle      |
| [Input/Keyboard](Input/Keyboard)                 | MethanePlatformInputKeyboardWindows | `Keyboard::NativeKey` and its key translation       |
| [Utils](Utils)                                   | MethanePlatformUtilsWindows         | Windows-specific utility functions                  |

## App

[`Windows::App`](App/Include/Methane/Platform/Windows/App.h) derives from
[`Base::App`](../Base/App) and drives a classic Win32 window:

- The window is registered under the `MethaneWindowClass` class name and takes its icon from the
  `IDI_APP_ICON` resource embedded by [MethaneResources.cmake](/CMake/MethaneResources.cmake).
- `WindowProc` is a static callback, as Win32 requires; it recovers the `App` instance from the
  window's `GWLP_USERDATA` slot and forwards each message to the matching `OnWindow*` method.
- Alerts are deferred through a custom `WM_ALERT` (`WM_USER + 1`) message rather than shown from
  inside a message handler, which would otherwise re-enter the message loop from an unexpected state.
- Full-screen switching saves the window rectangle and style, then restores them when leaving.
- `ConsoleStreams` attaches `stdout`/`stderr` to the parent console. Methane applications are built
  as GUI-subsystem executables, so without this the `--print_debug_messages_to_console` output would
  go nowhere when the application is started from a terminal.

DPI handling uses two different sources: `GetContentScalingFactor()` asks `Shcore` for
`GetScaleFactorForMonitor` of the monitor the window is on, while `GetFontResolutionDpi()` reads
`LOGPIXELSY` through `GetDeviceCaps`. The module therefore links the `Shcore` library.

## AppView

`AppEnvironment` carries a single `HWND window_handle`, which the DirectX and Vulkan RHI backends use
to create a swap chain or a `VkSurfaceKHR` respectively.

## Input/Keyboard

`Keyboard::NativeKey` holds the raw `WPARAM` and `LPARAM` of a `WM_KEYDOWN` / `WM_KEYUP` /
`WM_SYSKEYDOWN` / `WM_SYSKEYUP` message, which `Keyboard::KeyConverter` turns into a
platform-independent `Keyboard::Key` and modifier mask. Extended-key and left/right modifier
disambiguation is done from the `LPARAM` bits.

## Utils

Besides the platform-independent functions declared in
[`Methane/Platform/Utils.h`](../Base/Utils/Include/Methane/Platform/Utils.h) — where
`PrintToDebugOutput` maps to `OutputDebugString` — this module declares two Windows-only functions in
[`Methane/Platform/Windows/Utils.h`](Utils/Include/Methane/Platform/Windows/Utils.h):

- `GetDesktopResolution(width, height)` — used to size the main window from a ratio of the desktop.
- `IsDeveloperModeEnabled()` — read from the registry; the DirectX backend requires Developer Mode to
  call `ID3D12Device::SetStablePowerState`, which it does only in GPU-instrumented builds.
