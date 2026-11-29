# Methane Platform

Code of these modules is located in `Methane::Platform` namespace.

Platform modules are grouped by platform support, similar to [Graphics RHI](../Graphics/RHI) modules:

| Group                        | Namespace                    | Content                                                         |
|------------------------------|------------------------------|-----------------------------------------------------------------|
| [Interfaces](Interfaces)     | `Methane::Platform`          | Public interfaces and settings structures with no implementation |
| [Base](Base)                 | `Methane::Platform::Base`    | Platform-independent base implementations used by all platforms  |
| [Common](Common)             | `Methane::Platform`          | Fully platform-independent implementations                       |
| [Windows](Windows)           | `Methane::Platform::Windows` | Windows-specific implementations                                 |
| [Linux](Linux)               | `Methane::Platform::Linux`   | Linux-specific implementations                                   |
| [Apple](Apple)               | `Methane::Platform::Apple`   | Implementations shared by all Apple platforms                    |
| [Apple/MacOS](Apple/MacOS)   | `Methane::Platform::MacOS`   | MacOS-specific implementations                                   |
| [Apple/iOS](Apple/iOS)       | `Methane::Platform::iOS`     | iOS / tvOS-specific implementations                              |
| [Impl](Impl)                 | `Methane::Platform`          | Final implementation modules binding the groups above together   |

Exactly one platform group is added to the build by [CMakeLists.txt](CMakeLists.txt), chosen by the target platform;
on Apple platforms [Apple/CMakeLists.txt](Apple/CMakeLists.txt) additionally picks `MacOS` or `iOS` on top of the
shared `Apple` modules.

Where a module has an `Impl` facade target, other domains link that facade rather than the `Base` or
platform targets behind it: `MethanePlatformApp`, `MethanePlatformAppView`,
`MethanePlatformInputKeyboard` and `MethanePlatformUtils`. Modules which are fully platform-independent
have no facade and are linked directly from the `Common` group: `MethanePlatformInputMouse`,
`MethanePlatformInputControllers` and `MethanePlatformInputActionControllers`.

## Modules

### App

Application platform-abstraction class and platform-specific implementations —
see [Platform App description](Impl/App/README.md) for details.

| Module                                   | CMake Target                |
|------------------------------------------|-----------------------------|
| [Interfaces/App](Interfaces/App)         | MethanePlatformAppInterface |
| [Base/App](Base/App)                     | MethanePlatformAppBase      |
| [Common/App](Common/App)                 | MethanePlatformAppCommon    |
| [Windows/App](Windows/App)               | MethanePlatformAppWindows   |
| [Linux/App](Linux/App)                   | MethanePlatformAppLinux     |
| [Apple/MacOS/App](Apple/MacOS/App)       | MethanePlatformAppMacOS     |
| [Apple/iOS/App](Apple/iOS/App)           | MethanePlatformAppIOS       |
| [Impl/App](Impl/App)                     | MethanePlatformApp          |

### AppView

Application view and environment platform-abstraction classes.

| Module                                       | CMake Target                  |
|----------------------------------------------|-------------------------------|
| [Windows/AppView](Windows/AppView)           | MethanePlatformAppViewWindows |
| [Linux/AppView](Linux/AppView)               | MethanePlatformAppViewLinux   |
| [Apple/MacOS/AppView](Apple/MacOS/AppView)   | MethanePlatformAppViewMacOS   |
| [Apple/iOS/AppView](Apple/iOS/AppView)       | MethanePlatformAppViewIOS     |
| [Impl/AppView](Impl/AppView)                 | MethanePlatformAppView        |

### Input

Application input with mouse and keyboard and platform-specific handling implementations.

| Module                                                          | CMake Target                          |
|-----------------------------------------------------------------|---------------------------------------|
| [Base/Input/Keyboard](Base/Input/Keyboard)                      | MethanePlatformInputKeyboardBase      |
| [Windows/Input/Keyboard](Windows/Input/Keyboard)                | MethanePlatformInputKeyboardWindows   |
| [Linux/Input/Keyboard](Linux/Input/Keyboard)                    | MethanePlatformInputKeyboardLinux     |
| [Apple/MacOS/Input/Keyboard](Apple/MacOS/Input/Keyboard)        | MethanePlatformInputKeyboardMacOS     |
| [Impl/Input/Keyboard](Impl/Input/Keyboard)                      | MethanePlatformInputKeyboard          |
| [Common/Input/Mouse](Common/Input/Mouse)                        | MethanePlatformInputMouse             |
| [Common/Input/Controllers](Common/Input/Controllers)            | MethanePlatformInputControllers       |
| [Common/Input/ActionControllers](Common/Input/ActionControllers) | MethanePlatformInputActionControllers |

The platform-specific `Keyboard::NativeKey` structure is defined in the
`<Methane/Platform/Input/<Platform>/Keyboard.h>` header of the platform group, while the
platform-independent `Keyboard::Key`, `Keyboard::KeyConverter` and `Keyboard::State` classes
are defined in `<Methane/Platform/Input/Keyboard.h>` of the `Base` group.
iOS and tvOS have no native keyboard event translation implementation.

### Utils

Platform utilities.

| Module                         | CMake Target                |
|--------------------------------|-----------------------------|
| [Base/Utils](Base/Utils)       | MethanePlatformUtilsBase    |
| [Windows/Utils](Windows/Utils) | MethanePlatformUtilsWindows |
| [Linux/Utils](Linux/Utils)     | MethanePlatformUtilsLinux   |
| [Apple/Utils](Apple/Utils)     | MethanePlatformUtilsApple   |
| [Impl/Utils](Impl/Utils)       | MethanePlatformUtils        |

Platform-independent functions are declared in `<Methane/Platform/Utils.h>` of the `Base` group,
while platform-specific ones are declared in `<Methane/Platform/<Platform>/Utils.h>` of the platform group.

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
        mouse([Common/Input/Mouse])
        cont([Common/Input/Controllers])
        action([Common/Input/ActionControllers])
    end

    subgraph AppView
        view_os([Platform/AppView])
        view_impl([Impl/AppView])
    end

    subgraph App
        app_iface([Interfaces/App])
        app_base([Base/App])
        app_os([Platform/App])
        app_common([Common/App])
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
    app_base-->app_common
    app_os-->app_impl
    app_common-->app_impl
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
        pal_mouse([Common/Input/Mouse])
        pal_cont([Common/Input/Controllers])
        pal_action([Common/Input/ActionControllers])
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
