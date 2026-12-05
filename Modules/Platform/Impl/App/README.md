# Platform App

Platform abstraction of the windowed application with main purpose for graphics content rendering.
Graphics rendering infrastructure itself is split into derived class defined in a separate library.

Platform application modules are grouped by platform support, similar to [Graphics RHI](../../../Graphics/RHI):

```
Interfaces/App ──> Base/App ──> { Windows | Linux | Android | Apple/MacOS | Apple/iOS }/App ──> Impl/App
                                                                                Base/AppController ──┘
```

| Module                                         | CMake Target                | Description                                 |
|------------------------------------------------|-----------------------------|---------------------------------------------|
| [Interfaces/App](../../Interfaces/App)         | MethanePlatformAppInterface | `Platform::IApp` interface and app settings |
| [Base/App](../../Base/App)                     | MethanePlatformAppBase      | `Platform::Base::App` implementation        |
| [Windows/App](../../Windows/App)               | MethanePlatformAppWindows   | `Platform::Windows::App` implementation     |
| [Linux/App](../../Linux/App)                   | MethanePlatformAppLinux     | `Platform::Linux::App` implementation       |
| [Android/App](../../Android/App)               | MethanePlatformAppAndroid   | `Platform::Android::App` implementation     |
| [Apple/MacOS/App](../../Apple/MacOS/App)       | MethanePlatformAppMacOS     | `Platform::MacOS::App` implementation       |
| [Apple/iOS/App](../../Apple/iOS/App)           | MethanePlatformAppIOS       | `Platform::iOS::App` implementation         |
| [Base/AppController](../../Base/AppController) | MethanePlatformAppController | `Platform::AppController` implementation   |
| [Impl/App](.)                                  | MethanePlatformApp          | `Platform::App` final implementation alias  |

## Platform Application

### Platform::App

[Methane/Platform/App.h](Include/Methane/Platform/App.h) defines alias type `Platform::App` pointing
to one of the platform-specific implementations of the [Platform::Base::App](#platform-application-base-class) class:

- [Platform::Windows::App](../../Windows/App/Include/Methane/Platform/Windows/App.h) - Windows app implementation
- [Platform::Linux::App](../../Linux/App/Include/Methane/Platform/Linux/App.h) - Linux app implementation
- [Platform::Android::App](../../Android/App/Include/Methane/Platform/Android/App.h) - Android app implementation
- [Platform::MacOS::App](../../Apple/MacOS/App/Include/Methane/Platform/MacOS/App.hh) - MacOS app implementation
- [Platform::iOS::App](../../Apple/iOS/App/Include/Methane/Platform/iOS/App.hh) - iOS app implementation

`Platform::App` should be used as a base class for any windowed Methane application.

## Platform Application Interface

### Platform::IApp

[Methane/Platform/IApp.h](../../Interfaces/App/Include/Methane/Platform/IApp.h) declares the `Platform::IApp`
interface implemented by the application classes, along with the `Platform::AppSettings`, `Platform::AppRunArgs`
and `Platform::AppMessage` structures shared by all application layers.

## Platform Application Base Class

### Platform::Base::App

[Methane/Platform/Base/App.h](../../Base/App/Include/Methane/Platform/Base/App.h) contains the
platform-abstraction implementation of the application class with the following functionality:

- Initial application settings setup (see table below)
- Running application with a given command line arguments and parsing platform app settings from cmd arguments
- Live window resizing with frame re-render on resize iterations
- Switching window to full-screen mode
- Processing keyboard and mouse input via `Platform::Input::State`
- Adding [platform application controller](#platform-application-controller) to input state processor
- Setting title in window header
- Showing user alert in message box dialog
- Displaying application controls and command line help
- Shared parallel task execution engine with thread pool [Taskflow::Executor](../../../../Externals/TaskFlow.cmake)

The following settings are available in `Platform::AppSettings` structure:

| Setting           | Type               | Default Value | Cmd-Line Option  | Description                                                                                       |
|-------------------|--------------------|---------------|------------------|---------------------------------------------------------------------------------------------------|
| name              | `std::string`      | ""            |                  | Application name displayed in window header                                                        |
| size              | `Data::FloatSize`  | 0.8 x 0.8     | -w,--wnd-size    | Main window size (if a dimension < 1.0 it is a ratio of desktop size; else size in pixels/dots)    |
| min_size          | `Data::FrameSize`  | 640 x 480     |                  | Minimum main window size in pixels/dots limited for resizing                                       |
| is_full_screen    | `bool`             | false         | -f,--full-screen | Full-screen state of the main window                                                               |
| icon_provider_ptr | `Data::IProvider*` | nullptr       |                  | Provider of the window icon resources                                                              |

Additionally the `--print_debug_messages_to_console` flag redirects debug messages, including graphics API
validation errors and warnings, to the console output instead of the platform debug output.

## Platform Application Controller

### Platform::AppController

[Methane/Platform/AppController.h](../../Base/AppController/Include/Methane/Platform/AppController.h) implements
the following platform-independent actions:

| Action                 | Keyboard Shortcut   |
|------------------------|---------------------|
| Show controls help     | F1                  |
| Show command-line help | F2                  |
| Show parameters        | F3                  |
| Switch full-screen     | LCtrl + F             |
| Close application      | LCtrl/LCmd + Q        |
