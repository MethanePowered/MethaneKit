set(TARGET MethanePlatformInputKeyboardLinux)

list(APPEND HEADERS
    Include/Methane/Platform/Input/Linux/Keyboard.h
)

list(APPEND SOURCES
    Sources/Methane/Platform/Input/Linux/Keyboard.cpp
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        MethanePlatformInputKeyboardBase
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
        ${X11_xcb_INCLUDE_PATH}
        ${X11_X11_INCLUDE_PATH}
    PUBLIC
        Include
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${HEADERS} ${SOURCES})

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Linux/Input
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION include/Methane/Platform/Input/Linux
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
