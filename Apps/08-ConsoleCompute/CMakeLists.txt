if(APPLE_IOS OR APPLE_TVOS OR ANDROID)
    # Console applications are not supported on iOS / tvOS / Android
    return()
endif()

set(TARGET MethaneConsoleCompute)

include(MethaneShaders)
include(MethaneModules)

add_executable(${TARGET}
    ConsoleApp.h
    ConsoleApp.cpp
    ConsoleComputeApp.h
    ConsoleComputeApp.cpp
    Shaders/GameOfLifeRules.h
)

target_link_libraries(${TARGET}
    PRIVATE
        MethaneKit
        ftxui::component # FTXUI
)

add_methane_shaders_source(
    TARGET ${TARGET}
    SOURCE Shaders/GameOfLife.hlsl
    VERSION 6_0
    TYPES
        comp=MainCS
)

add_methane_shaders_library(${TARGET})

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Apps
)

get_target_property(METHANE_PREREQUISITE_MODULES MethaneKit PREREQUISITE_MODULES)
add_prerequisite_binaries(${TARGET} "${METHANE_PREREQUISITE_MODULES}" "$<TARGET_FILE_DIR:${TARGET}>" TRUE)

if(METHANE_GFX_API EQUAL METHANE_GFX_METAL)
    get_target_property(TARGET_METAL_LIBRARIES ${TARGET} METAL_LIBRARIES)
    install(
        FILES ${TARGET_METAL_LIBRARIES}
        DESTINATION Apps
    )
endif()

install(
    TARGETS ${TARGET}
    RUNTIME
    DESTINATION Apps
    COMPONENT Runtime
)
