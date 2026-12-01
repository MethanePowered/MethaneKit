set(TARGET MethanePlatformAppViewWindows)

list(APPEND HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/Include/Methane/Platform/Windows/AppEnvironment.h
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
        DESTINATION include/Methane/Platform/Windows
        COMPONENT Development
)
