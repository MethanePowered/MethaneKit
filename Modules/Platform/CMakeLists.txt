# Platform-independent module layers:
add_subdirectory(Interfaces)
add_subdirectory(Base)

# Platform-specific module layer (only one is added depending on the target platform):
if(WIN32)
    add_subdirectory(Windows)
elseif(APPLE)
    add_subdirectory(Apple)
elseif(ANDROID)
    # NOTE: Android is checked before the Linux fallback below,
    #       because the Android NDK CMake toolchain also defines UNIX
    add_subdirectory(Android)
else() # Linux
    add_subdirectory(Linux)
endif()

# Final implementation layer binding platform-independent and platform-specific modules together:
add_subdirectory(Impl)
