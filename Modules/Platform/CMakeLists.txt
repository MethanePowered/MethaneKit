# Platform-independent module layers:
add_subdirectory(Interfaces)
add_subdirectory(Base)
add_subdirectory(Common)

# Platform-specific module layer (only one is added depending on the target platform):
if(WIN32)
    add_subdirectory(Windows)
elseif(APPLE)
    add_subdirectory(Apple)
    if(APPLE_MACOS)
        add_subdirectory(MacOS)
    else() # iOS / tvOS
        add_subdirectory(iOS)
    endif()
else() # Linux
    add_subdirectory(Linux)
endif()

# Final implementation layer binding platform-independent and platform-specific modules together:
add_subdirectory(Impl)
