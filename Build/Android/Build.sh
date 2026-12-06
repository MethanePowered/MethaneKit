#!/bin/bash
# Build Methane Kit applications for Android with the Android NDK CMake toolchain.
# Neither Java code nor a Gradle project is used: applications are built as native shared
# libraries which are run by the Android Native Activity and are packaged to APK with the
# Android SDK command line tools (aapt2, zipalign and apksigner).
#
# Run Build.sh with optional arguments:
#   --abi ABI            - Android ABI to build for (arm64-v8a by default, armeabi-v7a, x86_64, x86)
#   --api-level LEVEL    - Android API level to build for (28 by default, which is the minimum one)
#   --target-sdk VERSION - Android target SDK version written to the application manifest (34 by default)
#   --debug              - Debug build instead of the Release build used by default
#   --ndk PATH           - Android NDK path (taken from ANDROID_NDK_ROOT environment variable by default)
#   --sdk PATH           - Android SDK path (taken from ANDROID_SDK_ROOT or ANDROID_HOME by default,
#                          or from the Android NDK path, when the NDK is installed inside the SDK)
#   --no-apk             - build application native libraries only, without APK packaging
#   --install            - install the built APK packages to the connected device with "adb install"
#
# Examples:
#   ./Build/Android/Build.sh --debug
#   ./Build/Android/Build.sh --abi x86_64 --install

set -o errexit
set -o pipefail

SCRIPT_DIR=$( cd "$( dirname "${BASH_SOURCE[0]}" )" >/dev/null 2>&1 && pwd )
SOURCE_DIR=$SCRIPT_DIR/../..
OUTPUT_DIR=$SCRIPT_DIR/../Output

ANDROID_ABI="arm64-v8a"
ANDROID_API_LEVEL="28"
ANDROID_TARGET_SDK="34"
BUILD_TYPE="Release"
APK_ENABLED="ON"
INSTALL_APK=false

while [ $# -ne 0 ]
do
    arg="$1"
    case "$arg" in
        --abi)
            ANDROID_ABI="$2"
            shift
            ;;
        --api-level)
            ANDROID_API_LEVEL="$2"
            shift
            ;;
        --target-sdk)
            ANDROID_TARGET_SDK="$2"
            shift
            ;;
        --debug)
            BUILD_TYPE="Debug"
            ;;
        --ndk)
            ANDROID_NDK_ROOT="$2"
            shift
            ;;
        --sdk)
            ANDROID_SDK_ROOT="$2"
            shift
            ;;
        --no-apk)
            APK_ENABLED="OFF"
            ;;
        --install)
            INSTALL_APK=true
            ;;
        *)
            echo "Unknown argument: $arg" && exit 1
            ;;
    esac
    shift
done

if [ -z "$ANDROID_NDK_ROOT" ]; then
    echo "Error: Android NDK path is unknown, set ANDROID_NDK_ROOT environment variable or use --ndk argument." 1>&2
    exit 1
fi

ANDROID_TOOLCHAIN_FILE="$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake"
if [ ! -f "$ANDROID_TOOLCHAIN_FILE" ]; then
    echo "Error: Android NDK CMake toolchain file was not found: $ANDROID_TOOLCHAIN_FILE" 1>&2
    exit 1
fi

BUILD_NAME="Android-$ANDROID_ABI-VK-$BUILD_TYPE"
BUILD_DIR="$OUTPUT_DIR/$BUILD_NAME/Build"
INSTALL_DIR="$OUTPUT_DIR/$BUILD_NAME/Install"

echo "----------"
echo "Configuring Methane Kit for Android $ANDROID_ABI (API level $ANDROID_API_LEVEL), $BUILD_TYPE build"
echo "----------"

CMAKE_FLAGS=(
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE"
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_TOOLCHAIN_FILE"
    -DCMAKE_INSTALL_PREFIX="$INSTALL_DIR"
    -DANDROID_ABI="$ANDROID_ABI"
    -DANDROID_PLATFORM="android-$ANDROID_API_LEVEL"
    -DANDROID_STL=c++_static
    -DMETHANE_ANDROID_TARGET_SDK_VERSION="$ANDROID_TARGET_SDK"
    -DMETHANE_ANDROID_APK_ENABLED="$APK_ENABLED"
    -DMETHANE_GFX_VULKAN_ENABLED=ON
    -DMETHANE_APPS_BUILD_ENABLED=ON
    -DMETHANE_TESTS_BUILD_ENABLED=OFF
)

if [ -n "$ANDROID_SDK_ROOT" ]; then
    CMAKE_FLAGS+=(-DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT")
fi

mkdir -p "$BUILD_DIR"
cmake -S "$SOURCE_DIR" -B "$BUILD_DIR" -G Ninja "${CMAKE_FLAGS[@]}"

echo "----------"
echo "Building Methane Kit for Android $ANDROID_ABI"
echo "----------"

cmake --build "$BUILD_DIR" --parallel

echo "----------"
echo "Installing Methane Kit for Android $ANDROID_ABI to $INSTALL_DIR"
echo "----------"

cmake --install "$BUILD_DIR"

if [ "$INSTALL_APK" = true ]; then
    if ! command -v adb >/dev/null 2>&1; then
        echo "Error: 'adb' was not found in PATH, APK packages can not be installed to the device." 1>&2
        exit 1
    fi

    echo "----------"
    echo "Installing APK packages to the connected Android device"
    echo "----------"

    APK_COUNT=0
    while IFS= read -r -d '' APK_PATH
    do
        echo "Installing $APK_PATH"
        adb install -r "$APK_PATH"
        APK_COUNT=$((APK_COUNT + 1))
    done < <(find "$BUILD_DIR/Apps" -name "*.apk" -not -name "*-base.apk" \
                                    -not -name "*-unaligned.apk" -not -name "*-aligned.apk" -print0)

    if [ "$APK_COUNT" -eq 0 ]; then
        echo "Warning: no APK packages were found in $BUILD_DIR/Apps" 1>&2
    fi
fi

echo "Done."
