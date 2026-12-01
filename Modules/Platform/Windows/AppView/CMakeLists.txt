set(TARGET MethanePlatformAppViewWindows)

include(MethaneModules)

get_module_dirs("Methane/Platform")

list(APPEND HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/${INCLUDE_PLATFORM_OS_DIR}/AppEnvironment.h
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

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${HEADERS})

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Windows
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION ${INSTALL_INCLUDE_DIR}/${PLATFORM_OS_DIR}
        COMPONENT Development
)
