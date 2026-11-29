set(TARGET MethanePlatformUtilsApple)

include(MethaneModules)

get_module_dirs("Methane/Platform")

list(APPEND HEADERS
    ${INCLUDE_PLATFORM_DIR}/Types.hh
    ${INCLUDE_PLATFORM_DIR}/Utils.hh
)

list(APPEND SOURCES
    ${SOURCES_PLATFORM_DIR}/Utils.mm
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        MethanePlatformUtilsBase
        "-framework Foundation"
    PRIVATE
        MethaneBuildOptions
        MethaneCommonPrecompiledHeaders
        MethaneInstrumentation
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
        FOLDER Modules/Platform/Apple
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION ${INSTALL_INCLUDE_DIR}/${PLATFORM_DIR}
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
