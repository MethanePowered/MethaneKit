# Methane Platform Base

All **platform-independent** implementations of the [Platform modules](../README.md).
This group is always added to the build, on every platform.

| Module                                       | CMake Target                          | Namespace                            |
|----------------------------------------------|---------------------------------------|--------------------------------------|
| [App](App)                                   | MethanePlatformAppBase                | `Methane::Platform::Base`            |
| [AppController](AppController)               | MethanePlatformAppController          | `Methane::Platform`                  |
| [Input/Keyboard](Input/Keyboard)             | MethanePlatformInputKeyboardBase      | `Methane::Platform::Input::Keyboard` |
| [Input/Mouse](Input/Mouse)                   | MethanePlatformInputMouse             | `Methane::Platform::Input::Mouse`    |
| [Input/Controllers](Input/Controllers)       | MethanePlatformInputControllers       | `Methane::Platform::Input`           |
| [Input/ActionControllers](Input/ActionControllers) | MethanePlatformInputActionControllers | `Methane::Platform::Input`      |
| [Utils](Utils)                               | MethanePlatformUtilsBase              | `Methane::Platform`                  |

## Two kinds of module in this group

The `Base` group holds every platform-independent implementation, but not all of them play the same role:

- **Modules with platform counterparts** — `App`, `Input/Keyboard` and `Utils` — carry a `Base` target
  suffix. Each has a matching module in every platform group, and an
  [`Impl`](../Impl) facade target that binds the two together. Other domains link the facade
  (`MethanePlatformApp`, `MethanePlatformInputKeyboard`, `MethanePlatformUtils`), never these targets
  directly.
- **Fully platform-independent modules** — `AppController`, `Input/Mouse`, `Input/Controllers` and
  `Input/ActionControllers` — have no platform counterpart, so they carry no suffix and need no facade.
  They are linked directly by name from other domains.

Only `App` puts its code in a nested `Methane::Platform::Base` namespace, because `Base::App` and the
platform `App` classes would otherwise collide. The other modules define types whose names are already
unique (`AppController`, `Keyboard::Key`, `Mouse::Button`, `Input::State`, …) and stay in their natural
namespace, so their public include paths are unchanged by the grouping.

## Base/App

[`Base::App`](App/Include/Methane/Platform/Base/App.h) implements everything about a windowed
application that does not need the native API: settings parsing, the update/render loop, resize and
full-screen bookkeeping, input state dispatch, alerts, help text and the shared
[Taskflow](/Externals/TaskFlow.cmake) executor. It derives from both
[`Platform::IApp`](../Interfaces/App) and `CLI::App`, the latter giving every Methane application its
command-line parsing for free.

Error handling is centralised here: `ExecuteWithErrorHandling` wraps context initialisation, app
initialisation, input processing and rendering, converting exceptions into deferred user alerts. In
`_DEBUG` builds the wrapper deliberately does **not** catch, so a debugger breaks at the throw site.

Platform implementations derive from `Base::App` and override `GetView()`, `SetWindowTitle()`,
`GetContentScalingFactor()`, `GetFontResolutionDpi()`, `Run()` and `Close()`, plus `ShowAlert()` to
use the native dialog.

## Base/Input/Keyboard

This module declares the whole keyboard abstraction — `Keyboard::Key`, `Keyboard::ModifierMask`,
`Keyboard::State`, `Keyboard::StateChange` and `Keyboard::KeyConverter` — while the native key
representation lives in the platform groups.

`Keyboard.h` only **forward-declares** `struct NativeKey`, which is what lets this module compile
with no knowledge of any platform. Two consequences worth knowing:

- Code that constructs a `NativeKey` must include
  `<Methane/Platform/Input/<Platform>/Keyboard.h>` itself; the shared header does not pull it in.
- `KeyConverter`'s native-key constructor and its `GetKeyByNativeCode` / `GetModifiersByNativeCode`
  statics are implemented **in the platform modules, not here**, so that this target never references
  a symbol the platform group owns. Defining that constructor here previously made `Base` and the
  platform module mutually dependent, which GNU `ld` rejects even though the MSVC linker tolerates it.

`Keyboard::OS::g_key_left_ctrl` resolves to `Key::LeftSuper` on Apple platforms and `Key::LeftControl`
elsewhere, which is how one shortcut definition serves both the Control and Command conventions.

## Base/Utils

`Methane/Platform/Utils.h` declares the functions every platform implements —
`PrintToDebugOutput`, `GetExecutableDir`, `GetExecutableFileName`, `GetResourceDir` — and this module
implements only the genuinely shared ones (`SplitString` and the print-to-console flag). It therefore
has unresolved symbols on its own; they are satisfied by the platform `Utils` module, which the
[`Impl/Utils`](../Impl/Utils) facade links alongside it.

Like the keyboard header, `Utils.h` carries no platform dispatch include: platform-specific functions
are declared in `<Methane/Platform/<Platform>/Utils.h>` and included directly where needed.
