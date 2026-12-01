set(TARGET MethanePlatformAppIOS)

list(APPEND HEADERS
    Include/Methane/Platform/iOS/App.hh
    Sources/Methane/Platform/iOS/AppDelegate.hh
    Sources/Methane/Platform/iOS/AppViewController.hh
)

list(APPEND SOURCES
    Sources/Methane/Platform/iOS/App.mm
    Sources/Methane/Platform/iOS/AppDelegate.mm
    Sources/Methane/Platform/iOS/AppViewController.mm
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        MethanePlatformAppBase
        MethanePlatformAppViewIOS
        "-framework UIKit"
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
        Sources/Methane/Platform/iOS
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
        FOLDER Modules/Platform/Apple/iOS
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION include/Methane/Platform/iOS
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
