# Methane Platform

Code of these modules is located in `Methane::Platform` namespace.

Platform modules are grouped by platform support, similar to [Graphics RHI](../Graphics/RHI) modules:

| Group                                   | Namespace                    | Content                                                         |
|-----------------------------------------|------------------------------|-----------------------------------------------------------------|
| [Interfaces](Interfaces)                | `Methane::Platform`          | Public interfaces and settings structures with no implementation |
| [Base](Base/README.md)                  | `Methane::Platform[::Base]`  | All platform-independent implementations                         |
| [Windows](Windows/README.md)            | `Methane::Platform::Windows` | Windows-specific implementations                                 |
| [Linux](Linux/README.md)                | `Methane::Platform::Linux`   | Linux-specific implementations                                   |
| [Android](Android/README.md)            | `Methane::Platform::Android` | Android-specific implementations                                 |
| [Apple](Apple/README.md)                | `Methane::Platform::Apple`   | Implementations shared by all Apple platforms                    |
| [Apple/MacOS](Apple/MacOS/README.md)    | `Methane::Platform::MacOS`   | MacOS-specific implementations                                   |
| [Apple/iOS](Apple/iOS/README.md)        | `Methane::Platform::iOS`     | iOS / tvOS-specific implementations                              |
| [Impl](Impl)                            | `Methane::Platform`          | Final implementation modules binding the groups above together   |

Exactly one platform group is added to the build by [CMakeLists.txt](CMakeLists.txt), chosen by the target platform;
on Apple platforms [Apple/CMakeLists.txt](Apple/CMakeLists.txt) additionally picks `MacOS` or `iOS` on top of the
shared `Apple` modules. Each platform group has its own README with the details of that implementation.

Within `Base`, a module which has platform counterparts carries a `Base` target suffix and sits behind an
`Impl` facade that other domains link instead of it: `MethanePlatformApp`, `MethanePlatformAppView`,
`MethanePlatformInputKeyboard` and `MethanePlatformUtils`. A module which is fully platform-independent has
no counterpart, no suffix and no facade, and is linked directly: `MethanePlatformAppController`,
`MethanePlatformInputMouse`, `MethanePlatformInputControllers` and `MethanePlatformInputActionControllers`.

## Modules

### App

Application platform-abstraction class and platform-specific implementations —
see [Platform App description](Impl/App/README.md) for details.

| Module                                   | CMake Target                 |
|------------------------------------------|------------------------------|
| [Interfaces/App](Interfaces/App)         | MethanePlatformAppInterface  |
| [Base/App](Base/App)                     | MethanePlatformAppBase       |
| [Base/AppController](Base/AppController) | MethanePlatformAppController |
| [Windows/App](Windows/App)               | MethanePlatformAppWindows    |
| [Linux/App](Linux/App)                   | MethanePlatformAppLinux      |
| [Android/App](Android/App)               | MethanePlatformAppAndroid    |
| [Apple/MacOS/App](Apple/MacOS/App)       | MethanePlatformAppMacOS      |
| [Apple/iOS/App](Apple/iOS/App)           | MethanePlatformAppIOS        |
| [Impl/App](Impl/App)                     | MethanePlatformApp           |

### AppView

Application view and environment platform-abstraction classes.

| Module                                       | CMake Target                  |
|----------------------------------------------|-------------------------------|
| [Windows/AppView](Windows/AppView)           | MethanePlatformAppViewWindows |
| [Linux/AppView](Linux/AppView)               | MethanePlatformAppViewLinux   |
| [Android/AppView](Android/AppView)           | MethanePlatformAppViewAndroid |
| [Apple/MacOS/AppView](Apple/MacOS/AppView)   | MethanePlatformAppViewMacOS   |
| [Apple/iOS/AppView](Apple/iOS/AppView)       | MethanePlatformAppViewIOS     |
| [Impl/AppView](Impl/AppView)                 | MethanePlatformAppView        |

### Input

Application input with mouse and keyboard and platform-specific handling implementations.

| Module                                                              | CMake Target                          |
|---------------------------------------------------------------------|---------------------------------------|
| [Base/Input/Keyboard](Base/Input/Keyboard)                          | MethanePlatformInputKeyboardBase      |
| [Windows/Input/Keyboard](Windows/Input/Keyboard)                    | MethanePlatformInputKeyboardWindows   |
| [Linux/Input/Keyboard](Linux/Input/Keyboard)                        | MethanePlatformInputKeyboardLinux     |
| [Android/Input/Keyboard](Android/Input/Keyboard)                    | MethanePlatformInputKeyboardAndroid   |
| [Apple/MacOS/Input/Keyboard](Apple/MacOS/Input/Keyboard)            | MethanePlatformInputKeyboardMacOS     |
| [Impl/Input/Keyboard](Impl/Input/Keyboard)                          | MethanePlatformInputKeyboard          |
| [Base/Input/Mouse](Base/Input/Mouse)                                | MethanePlatformInputMouse             |
| [Base/Input/Controllers](Base/Input/Controllers)                    | MethanePlatformInputControllers       |
| [Base/Input/ActionControllers](Base/Input/ActionControllers)         | MethanePlatformInputActionControllers |

The platform-specific `Keyboard::NativeKey` structure is defined in the
`<Methane/Platform/Input/<Platform>/Keyboard.h>` header of the platform group, while the
platform-independent `Keyboard::Key`, `Keyboard::KeyConverter` and `Keyboard::State` classes
are defined in `<Methane/Platform/Input/Keyboard.h>` of the `Base` group.
iOS and tvOS have no native keyboard event translation implementation.
On Android key events are translated from the `AKEYCODE_*` codes delivered by the Native Activity
input queue, with the hardware Back button mapped to the `Escape` key to close the application.

### Utils

Platform utilities.

| Module                         | CMake Target                |
|--------------------------------|-----------------------------|
| [Base/Utils](Base/Utils)       | MethanePlatformUtilsBase    |
| [Windows/Utils](Windows/Utils) | MethanePlatformUtilsWindows |
| [Linux/Utils](Linux/Utils)     | MethanePlatformUtilsLinux   |
| [Android/Utils](Android/Utils) | MethanePlatformUtilsAndroid |
| [Apple/Utils](Apple/Utils)     | MethanePlatformUtilsApple   |
| [Impl/Utils](Impl/Utils)       | MethanePlatformUtils        |

Platform-independent functions are declared in `<Methane/Platform/Utils.h>` of the `Base` group,
while platform-specific ones are declared in `<Methane/Platform/<Platform>/Utils.h>` of the platform group.
Only Windows actually adds such functions; see the per-platform READMEs.

## Intra-Domain Modules Dependencies

`Platform/...` in the graph below stands for the single platform group added to the build.

```mermaid
graph TD;
    subgraph Utils
        utils_base([Base/Utils])
        utils_os([Platform/Utils])
        utils_impl([Impl/Utils])
    end

    subgraph Input
        key_base([Base/Input/Keyboard])
        key_os([Platform/Input/Keyboard])
        key_impl([Impl/Input/Keyboard])
        mouse([Base/Input/Mouse])
        cont([Base/Input/Controllers])
        action([Base/Input/ActionControllers])
    end

    subgraph AppView
        view_os([Platform/AppView])
        view_impl([Impl/AppView])
    end

    subgraph App
        app_iface([Interfaces/App])
        app_base([Base/App])
        app_os([Platform/App])
        app_ctrl([Base/AppController])
        app_impl([Impl/App])
    end

    utils_base-->utils_os
    utils_base-->utils_impl
    utils_os-->utils_impl

    utils_impl-->key_base
    key_base-->key_os
    key_base-->key_impl
    key_os-->key_impl

    key_impl-->cont
    mouse-->cont
    cont-->action

    view_os-->view_impl

    app_iface-->app_base
    action-->app_base
    view_impl-->app_base
    utils_impl-->app_base
    app_base-->app_os
    app_base-->app_ctrl
    app_os-->app_impl
    app_ctrl-->app_impl
```

## Cross-Domain Modules Dependencies

```mermaid
graph TD;
    subgraph Data
        data_type([Types])
        data_prov([Provider])
    end

    subgraph Platform
        pal_util([Impl/Utils])
        pal_key([Impl/Input/Keyboard])
        pal_mouse([Base/Input/Mouse])
        pal_cont([Base/Input/Controllers])
        pal_action([Base/Input/ActionControllers])
        pal_view([Impl/AppView])
        pal_app([Impl/App])
    end

    pal_util-->pal_key
    pal_key-->pal_cont
    pal_mouse-->pal_cont
    pal_cont-->pal_action
    pal_action-->pal_app
    pal_view-->pal_app
    pal_util-->pal_app

    data_type-.->pal_key
    data_type-.->pal_mouse
    data_type-.->pal_view
    data_prov-.->pal_app
    data_type-.->pal_app
```

## Unit Tests Coverage

See [Platform Tests description](/Tests/Platform/README.md) for details on unit tests coverage.
