set(TARGET MethanePlatformAppBase)

include(MethaneModules)

get_module_dirs("Methane/Platform")

list(APPEND HEADERS
    ${INCLUDE_DIR}/Base/App.h
)

list(APPEND SOURCES
    ${SOURCES_DIR}/Base/App.cpp
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        CLI11
        MethanePrimitives
        MethaneInstrumentation
        MethaneDataTypes
        MethanePlatformAppInterface
        MethanePlatformAppView
        MethanePlatformInputActionControllers
    PRIVATE
        MethaneBuildOptions
        MethaneCommonPrecompiledHeaders
        MethanePlatformUtils
        MethaneDataProvider
        TaskFlow
        fmt
        nowide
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

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${HEADERS} ${SOURCES})

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Base
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION ${INSTALL_INCLUDE_DIR}/Base
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
