set(TARGET MethanePlatformAppMacOS)

include(MethaneModules)

get_module_dirs("Methane/Platform")

list(APPEND HEADERS
    ${INCLUDE_PLATFORM_OS_DIR}/App.hh
    ${SOURCES_PLATFORM_OS_DIR}/AppDelegate.hh
    ${SOURCES_PLATFORM_OS_DIR}/AppViewController.hh
    ${SOURCES_PLATFORM_OS_DIR}/WindowDelegate.hh
)

list(APPEND SOURCES
    ${SOURCES_PLATFORM_OS_DIR}/App.mm
    ${SOURCES_PLATFORM_OS_DIR}/AppDelegate.mm
    ${SOURCES_PLATFORM_OS_DIR}/AppViewController.mm
    ${SOURCES_PLATFORM_OS_DIR}/WindowDelegate.mm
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
        ${SOURCES_PLATFORM_OS_DIR}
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
        DESTINATION ${INSTALL_INCLUDE_DIR}/${PLATFORM_OS_DIR}
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
