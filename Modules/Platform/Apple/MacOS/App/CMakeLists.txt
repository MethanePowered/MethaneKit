set(TARGET MethanePlatformAppMacOS)

list(APPEND HEADERS
    Include/Methane/Platform/MacOS/App.hh
    Sources/Methane/Platform/MacOS/AppDelegate.hh
    Sources/Methane/Platform/MacOS/AppViewController.hh
    Sources/Methane/Platform/MacOS/WindowDelegate.hh
)

list(APPEND SOURCES
    Sources/Methane/Platform/MacOS/App.mm
    Sources/Methane/Platform/MacOS/AppDelegate.mm
    Sources/Methane/Platform/MacOS/AppViewController.mm
    Sources/Methane/Platform/MacOS/WindowDelegate.mm
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        MethanePlatformAppBase
        MethanePlatformAppViewMacOS
        MethanePlatformInputKeyboardMacOS
        "-framework AppKit"
    PRIVATE
        MethaneBuildOptions
        MethaneCommonPrecompiledHeaders
        MethanePlatformUtilsApple
        MethaneDataProvider
        fmt
        nowide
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
        Sources/Methane/Platform/MacOS
    PUBLIC
        Include
)

# Disable precompiled headers and enable ARC for Objective-C sources:
set_source_files_properties(
    ${SOURCES}
    PROPERTIES
        COMPILE_FLAGS -fobjc-arc
        SKIP_PRECOMPILE_HEADERS ON
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${HEADERS} ${SOURCES})

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Apple/MacOS
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION include/Methane/Platform/MacOS
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
