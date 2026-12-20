include(MethaneModules)

set(METHANE_ANDROID_VALIDATION_LAYERS_VERSION "1.4.363.1" CACHE STRING
    "Version of the Khronos Vulkan validation layers packaged to the Android APK packages")
set(METHANE_ANDROID_VALIDATION_LAYERS_DIR "" CACHE PATH
    "Directory with the Android binaries of the Khronos Vulkan validation layers, with one sub-directory per ABI, \
used instead of downloading them from the Vulkan-ValidationLayers releases")

set(VVL_VERSION "${METHANE_ANDROID_VALIDATION_LAYERS_VERSION}")

if (METHANE_ANDROID_VALIDATION_LAYERS_DIR)
    set(VVL_BINARIES_DIR "${METHANE_ANDROID_VALIDATION_LAYERS_DIR}")
else()
    # NOTE: neither the Android NDK nor the Android SDK ships the validation layers for Android, so that
    #       the "android-binaries" archive of the Vulkan-ValidationLayers release is downloaded instead.
    #       It contains the layer library of every Android ABI, which is around 30 MB per ABI.
    CPMAddPackage(
        NAME VulkanValidationLayersBinary
        URL "https://github.com/KhronosGroup/Vulkan-ValidationLayers/releases/download/vulkan-sdk-${VVL_VERSION}/android-binaries-${VVL_VERSION}.zip"
        VERSION ${VVL_VERSION}
        DOWNLOAD_ONLY YES
    )
    set(VVL_BINARIES_DIR "${VulkanValidationLayersBinary_SOURCE_DIR}")
endif()

# The archive keeps the libraries in a single top level directory named after itself, which the
# extraction of the package may or may not have stripped, so that both layouts are accepted here
if (NOT EXISTS "${VVL_BINARIES_DIR}/${ANDROID_ABI}" AND
    EXISTS "${VVL_BINARIES_DIR}/android-binaries-${VVL_VERSION}/${ANDROID_ABI}")
    set(VVL_BINARIES_DIR "${VVL_BINARIES_DIR}/android-binaries-${VVL_VERSION}")
endif()

set(VVL_LIB_PATH "${VVL_BINARIES_DIR}/${ANDROID_ABI}/libVkLayer_khronos_validation.so")
if (NOT EXISTS "${VVL_LIB_PATH}")
    message(FATAL_ERROR "METHANE Khronos Vulkan validation layer library of the '${ANDROID_ABI}' ABI was not found "
                        "in '${VVL_BINARIES_DIR}': set METHANE_ANDROID_VALIDATION_LAYERS_DIR to the directory with "
                        "the Android binaries of the validation layers or disable METHANE_ANDROID_VALIDATION_LAYERS_ENABLED")
endif()

message(STATUS "METHANE Khronos Vulkan validation layer '${VVL_LIB_PATH}' is packaged to the Debug APK packages")

# The path is used by add_methane_application_apk() in MethaneAndroidPackaging.cmake,
# which is called from the application directories outside of this scope
set(METHANE_ANDROID_VALIDATION_LAYER_LIB_PATH "${VVL_LIB_PATH}" CACHE INTERNAL
    "Path of the Khronos Vulkan validation layer library added to the Debug APK packages" FORCE)
