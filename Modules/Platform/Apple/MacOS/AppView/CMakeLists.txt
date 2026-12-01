set(TARGET MethanePlatformAppViewMacOS)

list(APPEND HEADERS
    Include/Methane/Platform/MacOS/AppEnvironment.hh
    Include/Methane/Platform/MacOS/AppViewMetal.hh
)

list(APPEND SOURCES
    Sources/Methane/Platform/MacOS/AppViewMetal.mm
)

add_library(${TARGET} STATIC
    ${HEADERS}
    ${SOURCES}
)

target_link_libraries(${TARGET}
    PUBLIC
        "-framework AppKit"
        "-framework Metal"
        "-framework QuartzCore"
    PRIVATE
        MethaneBuildOptions
        MethaneInstrumentation
        MethaneDataTypes
)

target_compile_definitions(${TARGET}
    PRIVATE
        $<$<BOOL:${METHANE_GPU_INSTRUMENTATION_ENABLED}>:METHANE_GPU_INSTRUMENTATION_ENABLED>
)

target_include_directories(${TARGET}
    PRIVATE
        Sources
    PUBLIC
        Include
)

# Disable precompiled headers, enable ARC and weak Objective-C references:
set_source_files_properties(
    ${SOURCES}
    PROPERTIES
        COMPILE_FLAGS "-fobjc-arc -fobjc-weak"
        SKIP_PRECOMPILE_HEADERS ON
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${HEADERS} ${SOURCES})

set_target_properties(${TARGET}
    PROPERTIES
        FOLDER Modules/Platform/Apple/MacOS
        PUBLIC_HEADER "${HEADERS}"
)

install(TARGETS ${TARGET}
    PUBLIC_HEADER
        DESTINATION include/Methane/Platform/MacOS
        COMPONENT Development
    ARCHIVE
        DESTINATION lib
        COMPONENT Development
)
