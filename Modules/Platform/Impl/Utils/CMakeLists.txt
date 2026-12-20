set(TARGET MethanePlatformUtils)

if(WIN32)
    set(PLATFORM_UTILS_TARGET MethanePlatformUtilsWindows)
elseif(APPLE)
    set(PLATFORM_UTILS_TARGET MethanePlatformUtilsApple)
elseif(ANDROID)
    set(PLATFORM_UTILS_TARGET MethanePlatformUtilsAndroid)
else() # Linux
    set(PLATFORM_UTILS_TARGET MethanePlatformUtilsLinux)
endif()

add_library(${TARGET} INTERFACE)

target_link_libraries(${TARGET}
    INTERFACE
        MethanePlatformUtilsBase
        ${PLATFORM_UTILS_TARGET}
)

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Impl
)
