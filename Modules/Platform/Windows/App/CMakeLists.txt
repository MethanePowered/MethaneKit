set(TARGET MethanePlatformAppWindows)

list(APPEND HEADERS
    Include/Methane/Platform/Windows/App.h
)

list(APPEND SOURCES
    Sources/Methane/Platform/Windows/App.cpp
    Sources/Methane/Platform/Windows/ConsoleStreams.h
    Sources/Methane/Platform/Windows/ConsoleStreams.cpp
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        MethanePlatformAppBase
        MethanePlatformAppViewWindows
        MethanePlatformInputKeyboardWindows
    PRIVATE
        MethaneBuildOptions
        MethaneCommonPrecompiledHeaders
        MethanePlatformUtilsWindows
        MethaneDataProvider
        fmt
        nowide
        Shcore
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
        Sources/Methane/Platform/Windows
    PUBLIC
        Include
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${HEADERS} ${SOURCES})

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Windows
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION include/Methane/Platform/Windows
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
