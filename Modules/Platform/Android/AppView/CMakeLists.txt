set(TARGET MethanePlatformAppViewAndroid)

include(MethaneModules)

get_module_dirs("Methane/Platform")

list(APPEND HEADERS
    ${INCLUDE_PLATFORM_OS_DIR}/AppEnvironment.h
)

list(APPEND SOURCES
    ${SOURCES_PLATFORM_OS_DIR}/AppEnvironment.cpp
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        MethaneDataTypes
        # Android Native App Glue is required to get the native window
        # of the Native Activity application instance kept in the environment
        AndroidNativeAppGlue
    PRIVATE
        MethaneBuildOptions
        MethaneInstrumentation
)

target_include_directories(${TARGET}
    PRIVATE
        Sources
    PUBLIC
        Include
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${HEADERS} ${SOURCES})

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Android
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
