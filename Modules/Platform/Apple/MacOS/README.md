# Methane Platform MacOS

MacOS implementation of the [Platform modules](../../README.md), in namespace
`Methane::Platform::MacOS`, built on **AppKit**. Added to the build by
[Apple/CMakeLists.txt](../CMakeLists.txt) when `APPLE_MACOS` is set, alongside the shared
[Apple](../README.md) modules.

| Module                           | CMake Target                      | Content                                       |
|----------------------------------|-----------------------------------|-----------------------------------------------|
| [App](App)                       | MethanePlatformAppMacOS           | `MacOS::App` AppKit windowed application      |
| [AppView](AppView)               | MethanePlatformAppViewMacOS       | `AppViewMetal` view and `AppEnvironment`      |
| [Input/Keyboard](Input/Keyboard) | MethanePlatformInputKeyboardMacOS | `Keyboard::NativeKey` and its key translation |

Linked frameworks: `AppKit`, `Metal`, `QuartzCore`.

## App

[`MacOS::App`](App/Include/Methane/Platform/MacOS/App.hh) derives from [`Base::App`](../../Base/App)
and owns the AppKit object graph, which is split across several Objective-C classes in
[App/Sources](App/Sources/Methane/Platform/MacOS):

| Class                | Role                                                                     |
|----------------------|--------------------------------------------------------------------------|
| `AppDelegate`        | `NSApplicationDelegate`: creates the `NSWindow` and the view controller  |
| `WindowDelegate`     | `NSWindowDelegate`: window resize, move, focus and close events          |
| `AppViewController`  | `NSViewController<MetalAppViewDelegate>`: drives drawing and input events |

Because AppKit delegates are constructed by the framework and receive no user pointer, `MacOS::App`
exposes a **singleton** `App::GetInstance()` so the delegates can reach the application instance.

`METHANE_RENDER_APP` is defined privately for this target and gates the `AppDelegate.hh` import in
the otherwise public `App.hh`, which keeps the delegate out of the installed public header set.

## AppView

`AppViewMetal` is an `NSView` backed by a `CAMetalLayer`; `Metal::RenderContext` draws into its
drawables, and `AppEnvironment` carries a `NativeViewController`
(`NSViewController<MetalAppViewDelegate>`) rather than a raw window handle. The `MetalAppViewDelegate`
protocol is what lets the RHI layer hand frames back to the view and react to drawable size changes.

`AppViewMetal.mm` is compiled with `-fobjc-weak` in addition to ARC, as it holds weak references to
its delegate.

## Input/Keyboard

`Keyboard::NativeKey` holds the `NSEvent` `keyCode` (`uint16_t`) and `modifierFlags` (`uint64_t`).
Note that MacOS is the **only** Apple platform with a keyboard module — see
[iOS/README.md](../iOS/README.md).

`Input::Keyboard::OS::g_key_left_ctrl` maps to `Key::LeftSuper` on Apple platforms, so the
Command key takes the role Control plays elsewhere (for example in the `LCtrl/LCmd + Q` shortcut of
[`Platform::AppController`](../../Base/AppController)).

## Scaling

`GetContentScalingFactor()` returns `NSWindow.backingScaleFactor` and `GetFontResolutionDpi()`
returns `72 * scaling factor`, since macOS expresses type in points at 72 dpi.
