#[[****************************************************************************

Copyright 2026 Evgeny Gorodetskiy

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

*******************************************************************************

FILE: MethaneAndroidPackaging.cmake
Packaging of Methane Kit Native Activity applications to Android APK packages with
the Android SDK command line tools (aapt2, zipalign and apksigner) only, without
Java code and Gradle projects:

    cmake --build --preset Ninja-And-VK-Debug --target MethaneHelloTriangleApk
    adb install -r <build-dir>/Apps/01-HelloTriangle/Debug/MethaneHelloTriangle.apk

Packaging requires the Android SDK with build-tools and platform JAR installed and
is skipped with a warning when they are not found, in which case only the application
native library is built.

*****************************************************************************]]

include(MethaneUtils)

option(METHANE_ANDROID_APK_ENABLED "Enable Android APK packaging with the Android SDK build tools" ON)

set(METHANE_ANDROID_TARGET_SDK_VERSION "34" CACHE STRING "Android target SDK version used to package APK")
set(METHANE_ANDROID_PACKAGE_PREFIX "com.methanepowered" CACHE STRING "Prefix of the Android application package identifier")
set(METHANE_ANDROID_KEYSTORE "" CACHE STRING "Path of the key store used to sign Android APK packages (debug key store is used by default)")
set(METHANE_ANDROID_KEYSTORE_PASS "android" CACHE STRING "Password of the key store used to sign Android APK packages")
set(METHANE_ANDROID_KEY_ALIAS "androiddebugkey" CACHE STRING "Alias of the key used to sign Android APK packages")
set(METHANE_ANDROID_KEY_PASS "android" CACHE STRING "Password of the key used to sign Android APK packages")

function(get_android_sdk_dir OUT_ANDROID_SDK_DIR)
    foreach(SDK_DIR_VALUE "${ANDROID_SDK_ROOT}" "$ENV{ANDROID_SDK_ROOT}" "$ENV{ANDROID_HOME}")
        if (SDK_DIR_VALUE AND IS_DIRECTORY "${SDK_DIR_VALUE}")
            set(${OUT_ANDROID_SDK_DIR} "${SDK_DIR_VALUE}" PARENT_SCOPE)
            return()
        endif()
    endforeach()

    # Android NDK is installed in the "<sdk>/ndk/<version>" sub-directory of the Android SDK,
    # so that the SDK location is derived from the NDK location used for the build
    if (CMAKE_ANDROID_NDK)
        get_filename_component(NDK_PARENT_DIR "${CMAKE_ANDROID_NDK}" DIRECTORY)
        get_filename_component(NDK_PARENT_NAME "${NDK_PARENT_DIR}" NAME)
        if (NDK_PARENT_NAME STREQUAL "ndk")
            get_filename_component(SDK_DIR_VALUE "${NDK_PARENT_DIR}" DIRECTORY)
            if (IS_DIRECTORY "${SDK_DIR_VALUE}")
                set(${OUT_ANDROID_SDK_DIR} "${SDK_DIR_VALUE}" PARENT_SCOPE)
                return()
            endif()
        endif()
    endif()

    set(${OUT_ANDROID_SDK_DIR} "" PARENT_SCOPE)
endfunction()

function(get_android_build_tools_dir ANDROID_SDK_DIR OUT_BUILD_TOOLS_DIR)
    file(GLOB BUILD_TOOLS_DIRS "${ANDROID_SDK_DIR}/build-tools/*")
    list(SORT BUILD_TOOLS_DIRS COMPARE NATURAL ORDER DESCENDING)
    foreach(BUILD_TOOLS_DIR_VALUE ${BUILD_TOOLS_DIRS})
        if (IS_DIRECTORY "${BUILD_TOOLS_DIR_VALUE}" AND
            (EXISTS "${BUILD_TOOLS_DIR_VALUE}/aapt2" OR EXISTS "${BUILD_TOOLS_DIR_VALUE}/aapt2.exe"))
            set(${OUT_BUILD_TOOLS_DIR} "${BUILD_TOOLS_DIR_VALUE}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    set(${OUT_BUILD_TOOLS_DIR} "" PARENT_SCOPE)
endfunction()

function(get_android_platform_jar ANDROID_SDK_DIR OUT_PLATFORM_JAR)
    set(PLATFORM_JAR_VALUE "${ANDROID_SDK_DIR}/platforms/android-${METHANE_ANDROID_TARGET_SDK_VERSION}/android.jar")
    if (EXISTS "${PLATFORM_JAR_VALUE}")
        set(${OUT_PLATFORM_JAR} "${PLATFORM_JAR_VALUE}" PARENT_SCOPE)
        return()
    endif()

    # Fall back to the latest installed platform when the target one is not installed
    file(GLOB PLATFORM_DIRS "${ANDROID_SDK_DIR}/platforms/android-*")
    list(SORT PLATFORM_DIRS COMPARE NATURAL ORDER DESCENDING)
    foreach(PLATFORM_DIR ${PLATFORM_DIRS})
        if (EXISTS "${PLATFORM_DIR}/android.jar")
            set(${OUT_PLATFORM_JAR} "${PLATFORM_DIR}/android.jar" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    set(${OUT_PLATFORM_JAR} "" PARENT_SCOPE)
endfunction()

# Returns the "bin" directory of the Java Development Kit, which runs the "jar", "keytool" and "apksigner"
# tools used for APK packaging, looking for it in the following order:
#   1. JAVA_HOME environment variable;
#   2. "/usr/libexec/java_home" on MacOS, which reports the installed JDK;
#   3. Java runtime bundled with Android Studio, which is often the only JDK on the Android developer host.
# An empty result means that the Java tools should be looked up in PATH. On MacOS the PATH lookup is
# not done: "/usr/bin/java", "/usr/bin/jar" and "/usr/bin/keytool" are always present there, but they
# are only stubs which fail with "Unable to locate a Java Runtime" error when no JDK is installed.
function(get_java_bin_dir OUT_JAVA_BIN_DIR)
    set(JAVA_HOME_DIRS "$ENV{JAVA_HOME}")

    if (CMAKE_HOST_APPLE AND EXISTS "/usr/libexec/java_home")
        execute_process(
            COMMAND "/usr/libexec/java_home"
            RESULT_VARIABLE JAVA_HOME_RESULT
            OUTPUT_VARIABLE JAVA_HOME_OUTPUT
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        if (JAVA_HOME_RESULT EQUAL 0)
            list(APPEND JAVA_HOME_DIRS "${JAVA_HOME_OUTPUT}")
        endif()
    endif()

    if (CMAKE_HOST_APPLE)
        list(APPEND JAVA_HOME_DIRS
            "/Applications/Android Studio.app/Contents/jbr/Contents/Home"
            "$ENV{HOME}/Applications/Android Studio.app/Contents/jbr/Contents/Home")
    elseif (CMAKE_HOST_WIN32)
        list(APPEND JAVA_HOME_DIRS
            "$ENV{ProgramFiles}/Android/Android Studio/jbr"
            "$ENV{LOCALAPPDATA}/Programs/Android Studio/jbr")
    else()
        list(APPEND JAVA_HOME_DIRS
            "/opt/android-studio/jbr"
            "/usr/local/android-studio/jbr"
            "$ENV{HOME}/android-studio/jbr")
    endif()

    foreach(JAVA_HOME_DIR ${JAVA_HOME_DIRS})
        if (JAVA_HOME_DIR AND (EXISTS "${JAVA_HOME_DIR}/bin/java" OR EXISTS "${JAVA_HOME_DIR}/bin/java.exe"))
            set(${OUT_JAVA_BIN_DIR} "${JAVA_HOME_DIR}/bin" PARENT_SCOPE)
            return()
        endif()
    endforeach()

    set(${OUT_JAVA_BIN_DIR} "" PARENT_SCOPE)
endfunction()

# Finds the Java Development Kit tool by name, storing its path to the cache variable OUT_VAR
function(find_java_tool OUT_VAR JAVA_BIN_DIR TOOL_NAME)
    # NOTE: the tool is looked up again on each configure run, so that a tool found before,
    #       like the MacOS stub in "/usr/bin", is not kept in the cache after a JDK is installed
    unset(${OUT_VAR} CACHE)
    if (JAVA_BIN_DIR)
        find_program(${OUT_VAR} NAMES ${TOOL_NAME} PATHS "${JAVA_BIN_DIR}" NO_DEFAULT_PATH)
    elseif (NOT CMAKE_HOST_APPLE)
        find_program(${OUT_VAR} NAMES ${TOOL_NAME})
    endif()
endfunction()

# Finds the Android SDK tools required for APK packaging and sets the following variables
# in the parent scope, leaving METHANE_ANDROID_PACKAGING_FOUND false when any of them is missing:
#   METHANE_ANDROID_PACKAGING_FOUND, METHANE_AAPT2, METHANE_ZIPALIGN, METHANE_APKSIGNER_JAR,
#   METHANE_JAVA, METHANE_JAR, METHANE_KEYTOOL, METHANE_ANDROID_JAR
function(find_android_packaging_tools)
    set(METHANE_ANDROID_PACKAGING_FOUND FALSE PARENT_SCOPE)

    get_android_sdk_dir(ANDROID_SDK_DIR)
    if (NOT ANDROID_SDK_DIR)
        message(WARNING "METHANE Android APK packaging is disabled: Android SDK was not found, "
                        "set ANDROID_SDK_ROOT environment variable or -DANDROID_SDK_ROOT=<path> CMake option")
        return()
    endif()

    get_android_build_tools_dir("${ANDROID_SDK_DIR}" ANDROID_BUILD_TOOLS_DIR)
    if (NOT ANDROID_BUILD_TOOLS_DIR)
        message(WARNING "METHANE Android APK packaging is disabled: Android SDK build-tools were not found "
                        "in '${ANDROID_SDK_DIR}/build-tools', install them with 'sdkmanager \"build-tools;34.0.0\"'")
        return()
    endif()

    get_android_platform_jar("${ANDROID_SDK_DIR}" ANDROID_JAR)
    if (NOT ANDROID_JAR)
        message(WARNING "METHANE Android APK packaging is disabled: Android platform JAR was not found "
                        "in '${ANDROID_SDK_DIR}/platforms', install it with "
                        "'sdkmanager \"platforms;android-${METHANE_ANDROID_TARGET_SDK_VERSION}\"'")
        return()
    endif()

    find_program(METHANE_AAPT2 NAMES aapt2 PATHS "${ANDROID_BUILD_TOOLS_DIR}" NO_DEFAULT_PATH)
    find_program(METHANE_ZIPALIGN NAMES zipalign PATHS "${ANDROID_BUILD_TOOLS_DIR}" NO_DEFAULT_PATH)
    # NOTE: apksigner is run from its JAR with the "java" tool found below instead of its launcher script,
    #       which runs "java" from PATH and so fails when the JDK is not in PATH, like the Android Studio one.
    #       It is not looked up with find_file(), which the Android NDK toolchain re-roots to the NDK sysroot.
    set(APKSIGNER_JAR "${ANDROID_BUILD_TOOLS_DIR}/lib/apksigner.jar")
    if (EXISTS "${APKSIGNER_JAR}")
        set(METHANE_APKSIGNER_JAR "${APKSIGNER_JAR}" CACHE INTERNAL "Path of the apksigner JAR of the Android SDK build tools")
    else()
        unset(METHANE_APKSIGNER_JAR CACHE)
    endif()

    if (NOT METHANE_AAPT2 OR NOT METHANE_ZIPALIGN OR NOT METHANE_APKSIGNER_JAR)
        message(WARNING "METHANE Android APK packaging is disabled: aapt2, zipalign or apksigner.jar was not found "
                        "in '${ANDROID_BUILD_TOOLS_DIR}'")
        return()
    endif()

    # The Java Development Kit is required by apksigner and keytool anyway, and its "jar" tool is the only
    # one available everywhere which can zip the package with uncompressed entries (see MethaneAndroidApk.cmake)
    get_java_bin_dir(JAVA_BIN_DIR)
    find_java_tool(METHANE_JAVA    "${JAVA_BIN_DIR}" java)
    find_java_tool(METHANE_JAR     "${JAVA_BIN_DIR}" jar)
    find_java_tool(METHANE_KEYTOOL "${JAVA_BIN_DIR}" keytool)
    if (NOT METHANE_JAVA OR NOT METHANE_JAR)
        message(WARNING "METHANE Android APK packaging is disabled: 'java' and 'jar' tools of the Java Development Kit "
                        "were not found in JAVA_HOME, Android Studio or PATH")
        return()
    endif()

    set(METHANE_ANDROID_SDK_DIR "${ANDROID_SDK_DIR}" PARENT_SCOPE)
    set(METHANE_ANDROID_JAR "${ANDROID_JAR}" PARENT_SCOPE)
    set(METHANE_ANDROID_PACKAGING_FOUND TRUE PARENT_SCOPE)

    message(STATUS "METHANE Android SDK build tools.................. ${ANDROID_BUILD_TOOLS_DIR}")
    message(STATUS "METHANE Android platform JAR..................... ${ANDROID_JAR}")
    get_filename_component(JAVA_TOOLS_DIR "${METHANE_JAVA}" DIRECTORY)
    message(STATUS "METHANE Java Development Kit tools............... ${JAVA_TOOLS_DIR}")
endfunction()

# Returns the key store used to sign APK packages, generating a debug key store
# in the build directory when neither configured nor default one exists
function(get_android_keystore OUT_KEYSTORE)
    if (METHANE_ANDROID_KEYSTORE)
        # NOTE: an explicitly selected key store is never silently replaced with the debug one,
        #       which would sign the packages with a different key than the one asked for
        if (NOT EXISTS "${METHANE_ANDROID_KEYSTORE}")
            message(FATAL_ERROR "METHANE_ANDROID_KEYSTORE is set to '${METHANE_ANDROID_KEYSTORE}', "
                                "but no such key store file exists")
        endif()
        set(${OUT_KEYSTORE} "${METHANE_ANDROID_KEYSTORE}" PARENT_SCOPE)
        return()
    endif()

    if (CMAKE_HOST_WIN32)
        set(DEFAULT_KEYSTORE "$ENV{USERPROFILE}/.android/debug.keystore")
    else()
        set(DEFAULT_KEYSTORE "$ENV{HOME}/.android/debug.keystore")
    endif()

    if (EXISTS "${DEFAULT_KEYSTORE}")
        set(${OUT_KEYSTORE} "${DEFAULT_KEYSTORE}" PARENT_SCOPE)
        return()
    endif()

    # Generate a debug key store in the build directory, the same way as Android Studio does it
    set(GENERATED_KEYSTORE "${CMAKE_BINARY_DIR}/Android/debug.keystore")
    if (NOT EXISTS "${GENERATED_KEYSTORE}")
        if (NOT METHANE_KEYTOOL)
            message(WARNING "METHANE Android APK signing key store was not found and can not be generated: "
                            "'keytool' of the Java Development Kit was not found in JAVA_HOME, Android Studio or PATH")
            set(${OUT_KEYSTORE} "" PARENT_SCOPE)
            return()
        endif()

        get_filename_component(GENERATED_KEYSTORE_DIR "${GENERATED_KEYSTORE}" DIRECTORY)
        file(MAKE_DIRECTORY "${GENERATED_KEYSTORE_DIR}")
        execute_process(
            COMMAND "${METHANE_KEYTOOL}" -genkeypair -keystore "${GENERATED_KEYSTORE}"
                    -storepass "${METHANE_ANDROID_KEYSTORE_PASS}" -keypass "${METHANE_ANDROID_KEY_PASS}"
                    -alias "${METHANE_ANDROID_KEY_ALIAS}" -keyalg RSA -keysize 2048 -validity 10000
                    -dname "CN=Methane Kit Debug, O=MethanePowered, C=US"
            RESULT_VARIABLE KEYTOOL_RESULT
            OUTPUT_QUIET
            ERROR_VARIABLE  KEYTOOL_ERROR
        )
        if (NOT KEYTOOL_RESULT EQUAL 0)
            message(WARNING "METHANE Android APK signing key store generation has failed: ${KEYTOOL_ERROR}")
            set(${OUT_KEYSTORE} "" PARENT_SCOPE)
            return()
        endif()
        message(STATUS "METHANE Android APK debug key store generated.... ${GENERATED_KEYSTORE}")
    endif()

    set(${OUT_KEYSTORE} "${GENERATED_KEYSTORE}" PARENT_SCOPE)
endfunction()

#[[
Adds the "<TARGET>Apk" build target which packages the native library of the Methane Kit
application TARGET to a signed APK package, ready to be installed with "adb install".

    add_methane_android_package(TARGET <target> NAME <app name> INSTALL_DIR <dir>
                                VERSION <version> BUILD_NUMBER <number>)
]]
function(add_methane_android_package)
    set(ARGS_SINGLE_VALUE TARGET NAME INSTALL_DIR VERSION BUILD_NUMBER)
    cmake_parse_arguments(APK "" "${ARGS_SINGLE_VALUE}" "" ${ARGN})
    send_cmake_parse_errors("add_methane_android_package" "APK" "${APK_KEYWORDS_MISSING_VALUES}"
                            "${APK_UNPARSED_ARGUMENTS}" "TARGET;NAME")

    if (NOT METHANE_ANDROID_APK_ENABLED)
        return()
    endif()

    # NOTE: the lookup result is kept in a global property instead of the CMake cache, so that it is reused
    #       by all application targets of the current configure run, but is not persisted to the following
    #       runs, which would otherwise keep the APK targets disabled after the SDK tools are installed
    get_property(IS_PACKAGING_LOOKUP_DONE GLOBAL PROPERTY METHANE_ANDROID_PACKAGING_LOOKUP_DONE)
    if (NOT IS_PACKAGING_LOOKUP_DONE)
        find_android_packaging_tools()
        set_property(GLOBAL PROPERTY METHANE_ANDROID_PACKAGING_LOOKUP_DONE TRUE)
        set_property(GLOBAL PROPERTY METHANE_ANDROID_PACKAGING_FOUND ${METHANE_ANDROID_PACKAGING_FOUND})
        set_property(GLOBAL PROPERTY METHANE_ANDROID_JAR "${METHANE_ANDROID_JAR}")
    endif()

    get_property(METHANE_ANDROID_PACKAGING_FOUND GLOBAL PROPERTY METHANE_ANDROID_PACKAGING_FOUND)
    if (NOT METHANE_ANDROID_PACKAGING_FOUND)
        return()
    endif()
    get_property(METHANE_ANDROID_JAR GLOBAL PROPERTY METHANE_ANDROID_JAR)

    get_android_keystore(APK_KEYSTORE)
    if (NOT APK_KEYSTORE)
        message(WARNING "METHANE Android APK package '${APK_TARGET}' is not built: no signing key store is available")
        return()
    endif()

    # NOTE: package paths are per-configuration, because the multi-config generators used by the Android
    #       presets build all configurations in one build directory, and because the manifest generated
    #       below differs between them
    set(APK_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/${APK_TARGET}/Apk")
    set(APK_CONFIG_DIR "${APK_BUILD_DIR}/$<CONFIG>")
    set(APK_MANIFEST_TEMPLATE_PATH "${APK_BUILD_DIR}/AndroidManifest.xml.gen")
    set(APK_MANIFEST_PATH "${APK_CONFIG_DIR}/AndroidManifest.xml")
    set(APK_BASE_PATH "${APK_CONFIG_DIR}/${APK_TARGET}-base.apk")
    set(APK_RES_DIR "${METHANE_KIT_SOURCE_DIR}/Resources/Icons/Android/res")
    set(APK_RES_ZIP_PATH "${APK_CONFIG_DIR}/${APK_TARGET}-res.zip")
    set(APK_UNALIGNED_PATH "${APK_CONFIG_DIR}/${APK_TARGET}-unaligned.apk")
    set(APK_ALIGNED_PATH "${APK_CONFIG_DIR}/${APK_TARGET}-aligned.apk")
    set(APK_SIGNED_DIR "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
    set(APK_SIGNED_PATH "${APK_SIGNED_DIR}/${APK_TARGET}.apk")

    # Configure the application manifest, which declares the Native Activity
    # and the name of the native library loaded by it
    string(TOLOWER "${APK_TARGET}" APK_TARGET_LOWERCASE)
    set(METHANE_APP_NAME "${APK_NAME}")
    set(METHANE_ANDROID_LIB_NAME "${APK_TARGET}")
    set(METHANE_ANDROID_PACKAGE_ID "${METHANE_ANDROID_PACKAGE_PREFIX}.${APK_TARGET_LOWERCASE}")
    set(METHANE_ANDROID_MIN_SDK_VERSION "${METHANE_ANDROID_MIN_API_LEVEL}")
    if (ANDROID_PLATFORM_LEVEL AND ANDROID_PLATFORM_LEVEL GREATER METHANE_ANDROID_MIN_SDK_VERSION)
        set(METHANE_ANDROID_MIN_SDK_VERSION "${ANDROID_PLATFORM_LEVEL}")
    endif()
    # NOTE: the build number is used as the version code of the package, which Android compares to
    #       decide whether an installed package is being upgraded, and which has to be a positive
    #       integer, so that the first version is used when no build number is given to the function.
    if (NOT APK_BUILD_NUMBER)
        set(APK_BUILD_NUMBER 1)
    endif()
    set(METHANE_ANDROID_VERSION_CODE "${APK_BUILD_NUMBER}")
    set(METHANE_APP_LONG_VERSION "${APK_VERSION}")
    # NOTE: the configuration is known at build time only with the multi-config generators used by the
    #       Android presets, so that the debuggable flag is a generator expression which is evaluated by
    #       file(GENERATE) below into a separate manifest for every configuration
    set(METHANE_ANDROID_DEBUGGABLE "$<IF:$<CONFIG:Debug>,true,false>")

    # NOTE: the Tracy profiling client listens for the connection of the profiler on a TCP socket, which
    #       Android lets an application open only when it holds the INTERNET permission, so that the
    #       permission is declared in the manifest of the profiling builds alone and no other build of an
    #       application asks for the network access it does not use.
    if (METHANE_TRACY_PROFILING_ENABLED)
        set(METHANE_ANDROID_PERMISSIONS
            "\n    <!-- Required by the Tracy profiling client to listen for the connection of the profiler -->\n    <uses-permission android:name=\"android.permission.INTERNET\" />")
    else()
        set(METHANE_ANDROID_PERMISSIONS "")
    endif()

    configure_file("${METHANE_KIT_SOURCE_DIR}/Resources/Configs/Android/AndroidManifest.xml.in"
                   "${APK_MANIFEST_TEMPLATE_PATH}" @ONLY)
    file(GENERATE OUTPUT "${APK_MANIFEST_PATH}" INPUT "${APK_MANIFEST_TEMPLATE_PATH}")

    add_custom_command(OUTPUT "${APK_SIGNED_PATH}"
        COMMENT "Packaging Android APK of application ${APK_TARGET}"
        # NOTE: the key store is a dependency, so that the package is re-signed after it is replaced
        DEPENDS "${APK_MANIFEST_PATH}" "${APK_KEYSTORE}" "$<TARGET_FILE:${APK_TARGET}>"
        # 0. Create the output directories of the package, which aapt2 does not create itself
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${APK_CONFIG_DIR}" "${APK_SIGNED_DIR}"
        # 1. Compile the launcher icon resources to the intermediate flat archive, which is the
        #    only form in which "aapt2 link" takes resources, with one entry per resource file
        COMMAND "${METHANE_AAPT2}" compile
                --dir "${APK_RES_DIR}"
                -o "${APK_RES_ZIP_PATH}"
        # 2. Compile the application manifest to the binary XML inside the base package
        #    and add the compiled resources with the resource table referencing them
        COMMAND "${METHANE_AAPT2}" link
                --manifest "${APK_MANIFEST_PATH}"
                -I "${METHANE_ANDROID_JAR}"
                --min-sdk-version "${METHANE_ANDROID_MIN_SDK_VERSION}"
                --target-sdk-version "${METHANE_ANDROID_TARGET_SDK_VERSION}"
                -R "${APK_RES_ZIP_PATH}"
                --auto-add-overlay
                -o "${APK_BASE_PATH}"
        # 3. Add the application native library to the "lib/<abi>" directory of the package
        COMMAND "${CMAKE_COMMAND}"
                "-DAPK_BASE_PATH=${APK_BASE_PATH}"
                "-DAPK_OUT_PATH=${APK_UNALIGNED_PATH}"
                "-DAPK_STAGE_DIR=${APK_CONFIG_DIR}/Stage"
                "-DNATIVE_LIB_PATH=$<TARGET_FILE:${APK_TARGET}>"
                "-DANDROID_ABI=${ANDROID_ABI}"
                # NOTE: Methane enables the Khronos validation layer by itself whenever the Vulkan loader
                #       reports it available, which it does for a layer packaged in the APK of a debuggable
                #       application, and only a build with no NDEBUG defined asks for it, so that the layer
                #       is added to the package of the Debug configuration alone.
                "-DEXTRA_LIB_PATHS=$<$<CONFIG:Debug>:${METHANE_ANDROID_VALIDATION_LAYER_LIB_PATH}>"
                "-DJAR_TOOL=${METHANE_JAR}"
                "-DSTRIP_TOOL=${CMAKE_STRIP}"
                -P "${METHANE_KIT_SOURCE_DIR}/CMake/MethaneAndroidApk.cmake"
        # 4. Align the package entries, which is required before signing
        COMMAND "${METHANE_ZIPALIGN}" -f 4 "${APK_UNALIGNED_PATH}" "${APK_ALIGNED_PATH}"
        # 5. Sign the package, otherwise it can not be installed on the device
        COMMAND "${METHANE_JAVA}" -jar "${METHANE_APKSIGNER_JAR}" sign
                --ks "${APK_KEYSTORE}"
                --ks-pass "pass:${METHANE_ANDROID_KEYSTORE_PASS}"
                --ks-key-alias "${METHANE_ANDROID_KEY_ALIAS}"
                --key-pass "pass:${METHANE_ANDROID_KEY_PASS}"
                --out "${APK_SIGNED_PATH}"
                "${APK_ALIGNED_PATH}"
        VERBATIM
    )

    add_custom_target(${APK_TARGET}Apk ALL
        DEPENDS "${APK_SIGNED_PATH}"
        SOURCES "${METHANE_KIT_SOURCE_DIR}/Resources/Configs/Android/AndroidManifest.xml.in"
    )

    add_dependencies(${APK_TARGET}Apk ${APK_TARGET})

    set_target_properties(${APK_TARGET}Apk
        PROPERTIES
            FOLDER "Build/${APK_TARGET}/Apk"
    )

    if (APK_INSTALL_DIR)
        install(FILES "${APK_SIGNED_PATH}"
            DESTINATION ${APK_INSTALL_DIR}
            COMPONENT Runtime
        )
    endif()
endfunction()
