set(TARGET MethanePlatformApp)

include(MethaneModules)

get_module_dirs("Methane/Platform")

if(WIN32)
    set(PLATFORM_APP_TARGET MethanePlatformAppWindows)
elseif(APPLE_MACOS)
    set(PLATFORM_APP_TARGET MethanePlatformAppMacOS)
elseif(APPLE)
    set(PLATFORM_APP_TARGET MethanePlatformAppIOS)
elseif(ANDROID)
    set(PLATFORM_APP_TARGET MethanePlatformAppAndroid)
else() # Linux
    set(PLATFORM_APP_TARGET MethanePlatformAppLinux)
endif()

list(APPEND HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/${INCLUDE_DIR}/App.h
)

add_library(${TARGET} INTERFACE)

target_sources(${TARGET}
    INTERFACE
        ${HEADERS}
)

target_include_directories(${TARGET}
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/Include
)

target_link_libraries(${TARGET}
    INTERFACE
        ${PLATFORM_APP_TARGET}
        MethanePlatformAppController
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${HEADERS})

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Impl
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION ${INSTALL_INCLUDE_DIR}
        COMPONENT Development
)
