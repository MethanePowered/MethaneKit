set(TARGET MethanePlatformInputKeyboard)

# NOTE: iOS and tvOS have no native keyboard event translation implementation
if(WIN32)
    set(PLATFORM_KEYBOARD_TARGET MethanePlatformInputKeyboardWindows)
elseif(APPLE_MACOS)
    set(PLATFORM_KEYBOARD_TARGET MethanePlatformInputKeyboardMacOS)
elseif(ANDROID)
    set(PLATFORM_KEYBOARD_TARGET MethanePlatformInputKeyboardAndroid)
elseif(NOT APPLE)
    set(PLATFORM_KEYBOARD_TARGET MethanePlatformInputKeyboardLinux)
endif()

add_library(${TARGET} INTERFACE)

target_link_libraries(${TARGET}
    INTERFACE
        MethanePlatformInputKeyboardBase
        ${PLATFORM_KEYBOARD_TARGET}
)

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Impl
)
