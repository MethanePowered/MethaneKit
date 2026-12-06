set(TARGET MethanePlatformAppView)

include(MethaneModules)

get_module_dirs("Methane/Platform")

if(WIN32)
    set(PLATFORM_APP_VIEW_TARGET MethanePlatformAppViewWindows)
elseif(APPLE_MACOS)
    set(PLATFORM_APP_VIEW_TARGET MethanePlatformAppViewMacOS)
elseif(APPLE)
    set(PLATFORM_APP_VIEW_TARGET MethanePlatformAppViewIOS)
elseif(ANDROID)
    set(PLATFORM_APP_VIEW_TARGET MethanePlatformAppViewAndroid)
else() # Linux
    set(PLATFORM_APP_VIEW_TARGET MethanePlatformAppViewLinux)
endif()

list(APPEND HEADERS
    ${INCLUDE_DIR}/AppView.h
    ${INCLUDE_DIR}/AppEnvironment.h
)

list(APPEND SOURCES
    ${SOURCES_DIR}/AppView.cpp
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        ${PLATFORM_APP_VIEW_TARGET}
    PRIVATE
        MethaneBuildOptions
        MethaneInstrumentation
        MethaneDataTypes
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
        FOLDER Modules/Platform/Impl
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION ${INSTALL_INCLUDE_DIR}
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
