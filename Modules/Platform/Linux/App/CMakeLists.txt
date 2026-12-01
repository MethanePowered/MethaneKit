set(TARGET MethanePlatformAppLinux)

list(APPEND HEADERS
    Include/Methane/Platform/Linux/App.h
)

list(APPEND SOURCES
    Sources/Methane/Platform/Linux/App.cpp
    Sources/Methane/Platform/Linux/MessageBox.h
    Sources/Methane/Platform/Linux/MessageBox.cpp
    Sources/Methane/Platform/Linux/XcbUtils.h
    Sources/Methane/Platform/Linux/XcbUtils.cpp
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        MethanePlatformAppBase
        MethanePlatformAppViewLinux
        MethanePlatformInputKeyboardLinux
    PRIVATE
        MethaneBuildOptions
        MethaneCommonPrecompiledHeaders
        MethanePlatformUtilsLinux
        MethaneDataProvider
        fmt
        nowide
        X11::X11
        X11::X11_xcb
        X11::xcb
        X11::xcb_randr
        X11::xcb_sync
        STB
)

target_compile_definitions(${TARGET}
    PRIVATE
        METHANE_RENDER_APP
)

if(METHANE_PRECOMPILED_HEADERS_ENABLED)
    target_precompile_headers(${TARGET} REUSE_FROM MethaneCommonPrecompiledHeaders)
endif()

target_include_directories(${TARGET}
    PRIVATE
        Sources
        Sources/Methane/Platform/Linux
    PUBLIC
        Include
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${HEADERS} ${SOURCES})

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Linux
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION include/Methane/Platform/Linux
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
