# Methane Platform Apple

Modules shared by all Apple platforms, plus the two platform sub-groups.
This group is added to the build by [Platform/CMakeLists.txt](../CMakeLists.txt) when `APPLE` is set;
[Apple/CMakeLists.txt](CMakeLists.txt) then adds `MacOS` or `iOS` on top of the shared modules,
based on `APPLE_MACOS`.

| Module / Group     | CMake Target              | Content                                           |
|--------------------|---------------------------|---------------------------------------------------|
| [Utils](Utils)     | MethanePlatformUtilsApple | Utilities and type conversions shared by all Apple platforms |
| [MacOS](MacOS)     | *see [MacOS/README.md](MacOS/README.md)* | AppKit application, view and keyboard  |
| [iOS](iOS)         | *see [iOS/README.md](iOS/README.md)*     | UIKit application and view (iOS and tvOS) |

`APPLE_IOS` and `APPLE_TVOS` are set in [MethaneGlobalOptions.cmake](/CMake/MethaneGlobalOptions.cmake)
and exposed as compile definitions by [MethaneBuildOptions.cmake](/CMake/MethaneBuildOptions.cmake);
tvOS reuses the `iOS` group unchanged.

## Objective-C++ conventions

Apple platform code is Objective-C++ and follows the repository conventions:

- Headers that contain Objective-C constructs use the `.hh` extension, sources use `.mm`.
  `.hh` is mapped to Objective-C++ for GitHub language detection in [.gitattributes](/.gitattributes).
- Every Objective-C++ source is compiled with `-fobjc-arc`, and `AppViewMetal.mm` additionally with
  `-fobjc-weak`.
- Precompiled headers are disabled for these translation units (`SKIP_PRECOMPILE_HEADERS ON`), since
  the shared C++ PCH cannot be reused from an Objective-C++ compilation.
- Public headers guard their Objective-C parts with `#ifdef __OBJC__` and fall back to `void`
  aliases, so plain C++ translation units can still include them.

## Utils

[Utils](Utils) implements the platform-independent functions declared in
[`Methane/Platform/Utils.h`](../Base/Utils/Include/Methane/Platform/Utils.h) and adds the `NSString`
conversions in [`Types.hh`](Utils/Include/Methane/Platform/Apple/Types.hh).
`Methane/Platform/Apple/Utils.hh` itself declares no Apple-only API.

`PrintToDebugOutput` writes through `NSLog`, which goes to the *system* log rather than to the
terminal — this is why `--print_debug_messages_to_console` exists; with it, the same messages go to
`std::cout` instead.

> **Namespace gotcha:** these helpers live in namespace **`Methane::MacOS`** — not
> `Methane::Platform::Apple`, and not `Methane::Platform::MacOS`. That name predates the platform
> grouping and is shared by the iOS build too. Because `Methane::Platform::MacOS` now exists as the
> macOS *application* namespace, an unqualified `MacOS::ConvertToNsString(...)` inside
> `Methane::Platform::MacOS` resolves to the wrong namespace, and in a file with both
> `using namespace Methane;` and `using namespace Methane::Platform;` the name `MacOS` is outright
> ambiguous. Always write `Methane::MacOS::ConvertToNsString` in full.

Links the `Foundation` framework.
