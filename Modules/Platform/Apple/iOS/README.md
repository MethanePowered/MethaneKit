# Methane Platform iOS

iOS **and tvOS** implementation of the [Platform modules](../../README.md), in namespace
`Methane::Platform::iOS`, built on **UIKit**. Added to the build by
[Apple/CMakeLists.txt](../CMakeLists.txt) when `APPLE` is set and `APPLE_MACOS` is not, alongside the
shared [Apple](../README.md) modules. tvOS reuses this group unchanged — `APPLE_IOS` and
`APPLE_TVOS` only differ in the SDK and deployment target chosen by
[MethaneGlobalOptions.cmake](/CMake/MethaneGlobalOptions.cmake).

| Module             | CMake Target              | Content                                  |
|--------------------|---------------------------|------------------------------------------|
| [App](App)         | MethanePlatformAppIOS     | `iOS::App` UIKit application             |
| [AppView](AppView) | MethanePlatformAppViewIOS | `AppViewMetal` view and `AppEnvironment` |

Linked frameworks: `UIKit`, `Metal`, `QuartzCore`.

## App

[`iOS::App`](App/Include/Methane/Platform/iOS/App.hh) derives from [`Base::App`](../../Base/App) and,
like the macOS implementation, relies on a **singleton** `App::GetInstance()` so that UIKit-constructed
delegates can reach it. Two Objective-C classes in
[App/Sources](App/Sources/Methane/Platform/iOS):

| Class               | Role                                                                      |
|---------------------|---------------------------------------------------------------------------|
| `AppDelegate`       | `UIApplicationDelegate`: creates the `UIWindow` and the view controller   |
| `AppViewController` | `UIViewController<MetalAppViewDelegate>`: drives drawing and touch input  |

Alerts are shown with `UIAlertController` instead of the `NSAlert` used on macOS.

## No keyboard module

There is deliberately **no `Input/Keyboard` module here**: iOS and tvOS have no native key-event
translation in Methane. Consequently:

- [`Impl/Input/Keyboard`](../../Impl/Input/Keyboard) links only
  [`MethanePlatformInputKeyboardBase`](../../Base/Input/Keyboard) on these platforms, with no
  platform target behind it.
- `Keyboard::NativeKey` is left undefined, so `Keyboard::KeyConverter`'s native-key constructor and
  its `GetKeyByNativeCode` / `GetModifiersByNativeCode` statics are not available. The
  platform-independent parts of `Keyboard::Key`, `Keyboard::State` and the action controllers still
  build and link, which is what the shared application and UI code needs.

## Touch input

`AppViewController` maps touches onto the platform-independent mouse abstraction by touch count:

| Touches | Mouse button          |
|---------|-----------------------|
| 1       | `Mouse::Button::Left`   |
| 2       | `Mouse::Button::Right`  |
| 3       | `Mouse::Button::Middle` |

More than three simultaneous touches are not supported and raise an unexpected-value check.

## AppView and scaling

`AppViewMetal` is a `UIView` backed by a `CAMetalLayer`, and `AppEnvironment` carries a
`NativeViewController` (`UIViewController<MetalAppViewDelegate>`), mirroring the macOS design.

`GetContentScalingFactor()` returns `UIScreen.nativeScale` — note this is the *native* scale, not
`UIScreen.scale`, so it reflects the physical panel rather than the logical rendering scale.
`GetFontResolutionDpi()` returns `72 * scaling factor`.

Applications are always full-screen on these platforms, so `SetFullScreen()` only keeps the base
class bookkeeping in step and changes nothing on screen.
