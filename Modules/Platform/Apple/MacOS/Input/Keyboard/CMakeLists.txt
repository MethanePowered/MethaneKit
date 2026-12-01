set(TARGET MethanePlatformInputKeyboardMacOS)

list(APPEND HEADERS
    Include/Methane/Platform/Input/MacOS/Keyboard.h
)

list(APPEND SOURCES
    Sources/Methane/Platform/Input/MacOS/Keyboard.mm
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        MethanePlatformInputKeyboardBase
        "-framework AppKit"
    PRIVATE
        MethaneBuildOptions
        MethaneCommonPrecompiledHeaders
        MethanePrimitives
        MethaneInstrumentation
        magic_enum
)

if(METHANE_PRECOMPILED_HEADERS_ENABLED)
    target_precompile_headers(${TARGET} REUSE_FROM MethaneCommonPrecompiledHeaders)
endif()

target_include_directories(${TARGET}
    PRIVATE
        Sources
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
        FOLDER Modules/Platform/Apple/MacOS/Input
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION include/Methane/Platform/Input/MacOS
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
