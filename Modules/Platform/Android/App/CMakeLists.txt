set(TARGET MethanePlatformAppAndroid)

include(MethaneModules)

get_module_dirs("Methane/Platform")

list(APPEND HEADERS
    ${INCLUDE_PLATFORM_OS_DIR}/App.h
)

list(APPEND SOURCES
    ${SOURCES_PLATFORM_OS_DIR}/App.cpp
    ${SOURCES_PLATFORM_OS_DIR}/AppMain.cpp
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        MethanePlatformAppBase
        MethanePlatformAppViewAndroid
        MethanePlatformInputKeyboardAndroid
    PRIVATE
        MethaneBuildOptions
        MethaneCommonPrecompiledHeaders
        MethanePlatformUtilsAndroid
        MethaneDataProvider
        fmt
        # Android Native Activity C/C++ API and its event loop glue
        AndroidNativeAppGlue
        android
        log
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
