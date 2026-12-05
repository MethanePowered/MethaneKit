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

FILE: MethaneAndroidApk.cmake
CMake script (run with "cmake -P") which adds the native library of a Methane Kit
application to the APK package built by aapt2. The "aapt2 link" command can not add
native libraries itself, so that the package is unpacked, the library is put to the
"lib/<abi>" directory inside it and the package is zipped back.

The package is zipped back with the "jar" tool of the Java Development Kit using its "0"
option, which stores all entries without compression. This is required because Android 11
and later refuse to install a package of an application targeting API level 30 or later
when its "resources.arsc" entry is compressed, and neither "cmake -E tar --format=zip" nor
"file(ARCHIVE_CREATE)" can store selected ZIP entries without compression. Uncompressed
native libraries are also what Android recommends for a package which does not extract them.

Input variables:
    APK_BASE_PATH   - path of the APK package produced by "aapt2 link"
    APK_OUT_PATH    - path of the resulting unaligned and unsigned APK package
    APK_STAGE_DIR   - temporary directory used to unpack and repack the package
    NATIVE_LIB_PATH - path of the application native library to add to the package
    ANDROID_ABI     - Android ABI name used as a name of the library directory in the package
    JAR_TOOL        - path of the "jar" tool of the Java Development Kit used to zip the package

*****************************************************************************]]

foreach(ARG_NAME APK_BASE_PATH APK_OUT_PATH APK_STAGE_DIR NATIVE_LIB_PATH ANDROID_ABI JAR_TOOL)
    if (NOT DEFINED ${ARG_NAME})
        message(FATAL_ERROR "MethaneAndroidApk.cmake requires ${ARG_NAME} variable to be defined with -D${ARG_NAME}=<value>")
    endif()
endforeach()

if (NOT EXISTS "${APK_BASE_PATH}")
    message(FATAL_ERROR "Base APK package '${APK_BASE_PATH}' built with aapt2 does not exist")
endif()

if (NOT EXISTS "${NATIVE_LIB_PATH}")
    message(FATAL_ERROR "Application native library '${NATIVE_LIB_PATH}' does not exist")
endif()

# Unpack the package built by aapt2, which contains the binary AndroidManifest.xml and resources
file(REMOVE_RECURSE "${APK_STAGE_DIR}")
file(MAKE_DIRECTORY "${APK_STAGE_DIR}")
file(ARCHIVE_EXTRACT INPUT "${APK_BASE_PATH}" DESTINATION "${APK_STAGE_DIR}")

# Add the application native library, which is loaded by the Native Activity in runtime
file(MAKE_DIRECTORY "${APK_STAGE_DIR}/lib/${ANDROID_ABI}")
file(COPY "${NATIVE_LIB_PATH}" DESTINATION "${APK_STAGE_DIR}/lib/${ANDROID_ABI}")

# Collect top level entries of the package, which are added to the zip relative
# to the staging directory selected with the "-C" option of the "jar" tool below
file(GLOB APK_ENTRIES RELATIVE "${APK_STAGE_DIR}" "${APK_STAGE_DIR}/*")
if (NOT APK_ENTRIES)
    message(FATAL_ERROR "Base APK package '${APK_BASE_PATH}' contains no entries")
endif()

# Zip the package back with all entries stored without compression:
#   "c" creates the archive, "f" takes its path, "M" skips the JAR manifest which an APK has no use for,
#   "0" stores the entries without compression and each "-C" selects the directory of the entries after it
set(JAR_ENTRY_ARGS "")
foreach(APK_ENTRY ${APK_ENTRIES})
    list(APPEND JAR_ENTRY_ARGS -C "${APK_STAGE_DIR}" "${APK_ENTRY}")
endforeach()

file(REMOVE "${APK_OUT_PATH}")
execute_process(
    COMMAND "${JAR_TOOL}" cfM0 "${APK_OUT_PATH}" ${JAR_ENTRY_ARGS}
    RESULT_VARIABLE APK_ZIP_RESULT
    ERROR_VARIABLE  APK_ZIP_ERROR
)

if (NOT APK_ZIP_RESULT EQUAL 0)
    message(FATAL_ERROR "Failed to pack APK package '${APK_OUT_PATH}' with '${JAR_TOOL}': ${APK_ZIP_ERROR}")
endif()

if (NOT EXISTS "${APK_OUT_PATH}")
    message(FATAL_ERROR "APK package '${APK_OUT_PATH}' was not created by '${JAR_TOOL}'")
endif()
