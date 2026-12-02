# Methane Platform Linux

Linux implementation of the [Platform modules](../README.md), in namespace `Methane::Platform::Linux`.
This group is added to the build by [Platform/CMakeLists.txt](../CMakeLists.txt) when the target is
neither Windows nor Apple. Linux always uses the Vulkan RHI backend.

| Module                           | CMake Target                      | Content                                         |
|----------------------------------|-----------------------------------|-------------------------------------------------|
| [App](App)                       | MethanePlatformAppLinux           | `Linux::App` XCB windowed application           |
| [AppView](AppView)               | MethanePlatformAppViewLinux       | `AppEnvironment` with the XCB/X11 handles       |
| [Input/Keyboard](Input/Keyboard) | MethanePlatformInputKeyboardLinux | `Keyboard::NativeKey` and its key translation   |
| [Utils](Utils)                   | MethanePlatformUtilsLinux         | Linux implementation of the platform utilities  |

## Windowing with XCB

The window is created and driven with **XCB** rather than Xlib, because XCB's explicit request/reply
model suits the single-threaded render loop better. An Xlib `Display*` is nevertheless kept in
`AppEnvironment` alongside the XCB handles, since some Vulkan loaders and drivers still expect it.

`AppEnvironment` holds the `xcb_connection_t*`, the `xcb_window_t`, the `_XDisplay*`, the
`xcb_screen_t*` and the primary screen rectangle. The primary monitor geometry is queried through
`xcb_randr`, so the window can be sized as a ratio of the actual monitor rather than of the whole
X screen, which may span several monitors.

Linked X libraries: `X11::X11`, `X11::X11_xcb`, `X11::xcb`, `X11::xcb_randr`, `X11::xcb_sync`.

## App implementation details

[`Linux::App`](App/Include/Methane/Platform/Linux/App.h) derives from [`Base::App`](../Base/App) and
runs its own XCB event loop. Points worth knowing:

- **`XcbUtils`** ([header](App/Sources/Methane/Platform/Linux/XcbUtils.h)) collects the low-level
  helpers: interning atoms, setting string and atom window properties, filling `WMSizeHints`, and
  translating XCB key/button/motion events into Methane input events.
- **Resize synchronisation** uses the `_NET_WM_SYNC_REQUEST` protocol with an `xcb_sync` counter, so
  the compositor waits for the application to finish a frame before showing the resized window. This
  is what keeps live resizing from tearing or lagging behind the pointer.
- **`MessageBox`** ([header](App/Sources/Methane/Platform/Linux/MessageBox.h)) is drawn by hand with
  XCB and runs a nested event loop. X11 has no native message dialog, so alerts cannot be delegated
  to the system the way they are on Windows and macOS.
- **Window icon** is published as `_NET_WM_ICON` from images decoded with STB, which is why the
  module links `STB`.
- Full-screen switching is a `_NET_WM_STATE` / `_NET_WM_STATE_FULLSCREEN` client message to the
  window manager, so the result depends on the WM honouring it.

## Input/Keyboard

`Keyboard::NativeKey` holds an X11 `KeySym` plus the event state flags. `Keyboard::KeyConverter`
maps keysyms (`X11/keysym.h`) to platform-independent `Keyboard::Key` values. The module needs the
`xcb` and `X11` include paths for this translation.

## Utils

`Methane/Platform/Linux/Utils.h` declares no Linux-only API — unlike Windows, this group only
implements the platform-independent functions declared in
[`Methane/Platform/Utils.h`](../Base/Utils/Include/Methane/Platform/Utils.h):

- `GetExecutableDir()` / `GetExecutableFileName()` resolve `/proc/self/exe` with `readlink`.
- `PrintToDebugOutput` has no platform debug channel to write to and is effectively a no-op; use
  `--print_debug_messages_to_console` to see debug output on Linux.
