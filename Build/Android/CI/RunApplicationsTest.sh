#!/bin/bash
# Run all Methane Android applications one by one from the build directory in a connected device
# or emulator and verify that:
#   - application does not exit or crash during the test run period (10 seconds by default);
#   - application log does not contain Vulkan validation errors, assertion failures,
#     native crash reports or unhandled exception messages.
#
# Usage: RunApplicationsTest.sh [OPTIONS] BUILD_DIR
#   BUILD_DIR is either a CMake build directory (Build/Output/<PRESET>/Build),
#   an install directory or any parent directory containing built Methane APK packages.
#
# Applications are searched as "Methane*.apk" packages under the BUILD_DIR/Apps sub-directory,
# or under the whole BUILD_DIR when no "Apps" sub-directory is present. The intermediate packages
# of the APK packaging steps, which are kept in the "Apk" sub-directories, are skipped: only the
# final signed package of every application is installed and run.
#
# Note on Vulkan debug output:
#   Methane creates a VK_EXT_debug_utils messenger and prints every message it receives to the
#   platform debug output, which is the Android log, so the Vulkan debug output of an application
#   is captured by "adb logcat" together with the rest of its output (see DebugUtilsMessengerCallback
#   in Modules/Graphics/RHI/Vulkan/Sources/Methane/Graphics/Vulkan/System.cpp and PrintToDebugOutput
#   in Modules/Platform/Android/Utils/Sources/Methane/Platform/Android/Utils.cpp). Messages are
#   printed starting with their severity, so "Error ..." and "Warning ..." are matched below.
#
#   The Vulkan loader of Android finds the Khronos validation layer only when it is packaged in the
#   APK of the application or when it is enabled for the application with the GPU debug layers
#   settings of the system. Methane packages no layer, so validation is off unless the package of an
#   installed layer is given with --validation-layer-app, in which case the layers are enabled for
#   every tested application with the "settings put global gpu_debug_*" commands and are disabled
#   again when the test run is over. Without it only the messages of the Vulkan driver itself are
#   verified, which is still enough to detect a device lost, an out of memory or a failed swapchain.
#
# Note on the emulator start:
#   When no device is connected and no device serial is given, an Android emulator is started for the
#   test run with the AVD given by --avd, or with the first AVD whose ABI matches the tested packages,
#   and it is shut down when the run is over, unless --keep-emulator is given. An emulator which is
#   still booting is waited for instead of starting another one. Use --no-emulator to fail instead.
#
# Note on the GPU mode of the emulator:
#   The emulator must be started in the host rendering mode ("-gpu host"), which passes the Vulkan
#   commands of the guest to the Vulkan driver of the machine, as the emulator started by this script is:
#
#     $ANDROID_HOME/emulator/emulator -avd <AVD> -gpu host -no-snapshot -no-audio -no-boot-anim -crash-report-mode never
#
#   The software rendering mode ("-gpu swiftshader_indirect") can not run Methane applications at
#   all: its "Goldfish GFXStream (SwiftShader Device (Subzero))" physical device exposes no queue
#   family with compute support, which Methane requires of every device, so that no suitable device
#   is found and the application reports "Render Context Initialization Error" and renders nothing.
#   The application keeps its process alive after that, which is why the error patterns below match
#   the messages Methane reports itself.

set -o pipefail

SCRIPT_NAME=$(basename "$0")

# ---------------------------------------------------------------------------
# Default settings
# ---------------------------------------------------------------------------

BUILD_DIR=""
OUTPUT_DIR=""
CONFIG_NAME=""
DEVICE_SERIAL=""
TIMEOUT_SECONDS=10
BOOT_TIMEOUT_SECONDS=300
MAX_REPORTED_MATCHES=5
REPORTED_CONTEXT_LINES=4
FAIL_ON_WARNINGS=false
ALLOW_EARLY_EXIT=false
LIST_ONLY=false
VERBOSE=false
USE_COLOR=auto
KEEP_INSTALLED=false
VALIDATION_LAYER_APP=""
VALIDATION_LAYERS="VK_LAYER_KHRONOS_validation"
START_EMULATOR=true
KEEP_EMULATOR=false
EMULATOR_AVD=""
EMULATOR_ARGS=""

# Activity of the Native Activity application, which is declared in the manifest of every Methane APK
APP_ACTIVITY_NAME="android.app.NativeActivity"

# Package identifier prefix used by add_methane_application(), see METHANE_ANDROID_PACKAGE_PREFIX
PACKAGE_PREFIX="com.methanepowered"

INCLUDE_PATTERNS=()
EXCLUDE_PATTERNS=()
EXTRA_ERROR_PATTERNS=()
EXTRA_WARNING_PATTERNS=()
EXTRA_IGNORE_PATTERNS=()

# Error patterns matched (as extended regular expressions) in the application log.
# NOTE: patterns are matched by awk, so POSIX ERE syntax is used without GNU extensions.
ERROR_PATTERNS=(
    '^Error [{A-Za-z]'                 # Methane Vulkan debug-utils messenger message of Error severity
    # Message of Error type reported by Methane itself through Alert(), which is written to the log as
    # "<title>: <information>" with a title of "<stage> Error" built by ExecuteWithErrorHandling(), for
    # example "Render Context Initialization Error: ..." or "Application Rendering Error: ...". An Android
    # application keeps its process and its event loop alive after such a failure instead of exiting, so
    # that it is the only sign that the application has stopped rendering.
    '^[A-Z][A-Za-z]*( [A-Za-z]+)* Error: '
    'Validation Error'                # Khronos validation layer direct output
    'VALIDATION.*ERROR'
    'validation fail'
    'Validation Fail'
    '[Aa]ssertion fail'
    'Assert.*failed'
    'terminate called'
    'libc[+][+]abi'
    'Fatal signal'                    # Android native crash reported by libc to the log
    'signal [0-9]+ [(]SIG'            # Android native crash report (tombstone) header
    'Abort message'
    'FATAL EXCEPTION'                 # Android unhandled Java exception
    'AndroidRuntime: FATAL'
    'java[.]lang[.][A-Za-z]*Exception'
    'Unhandled exception'
    '[Ff]atal error'
    'AddressSanitizer'
    'LeakSanitizer'
    'ThreadSanitizer'
    'UndefinedBehaviorSanitizer'
    'runtime error:'
    'dlopen failed'                   # native library of the application is missing or is not loadable
    'cannot locate symbol'
    'CANNOT LINK EXECUTABLE'
    'Encountered device lost'         # Vulkan device lost reported by the emulator host renderer
    'DEVICE_LOST'
)

# Warning patterns are only reported, unless --fail-on-warnings is used.
WARNING_PATTERNS=(
    '^Warning [{A-Za-z]'               # Methane Vulkan debug-utils messenger message of Warning severity
    'Performance Warning'
    'WARNING:.*[Vv]alidation'
)

# Known harmless messages, which are excluded from error and warning matches.
# Patterns are matched against the whole multi-line message block, not only against its first line,
# because message severity is printed in the first line of the block and message text goes below it.
IGNORE_PATTERNS=(
    'loader_get_json'
    'terminator_CreateInstance'
    'Removing layer'
    'Failed to open JSON file'
    # Properties of the emulator graphics driver, which an application is not allowed to read
    'Access denied finding property'
    # Android framework messages printed for every application start, which report no failure
    'Not starting debugger'
    'Unable to open libc_malloc'
    'app_time_stats'
)

# Maximum number of lines in a multi-line message block used for ignore patterns matching
MESSAGE_BLOCK_LINES=32

# ---------------------------------------------------------------------------
# Output helpers
# ---------------------------------------------------------------------------

COLOR_RESET=''; COLOR_RED=''; COLOR_GREEN=''; COLOR_YELLOW=''; COLOR_BOLD=''

init_colors() {
    if [ "$USE_COLOR" == "never" ] || { [ "$USE_COLOR" == "auto" ] && [ ! -t 1 ]; }; then
        return
    fi
    COLOR_RESET=$'\033[0m'
    COLOR_RED=$'\033[31m'
    COLOR_GREEN=$'\033[32m'
    COLOR_YELLOW=$'\033[33m'
    COLOR_BOLD=$'\033[1m'
}

print_header() {
    echo "============================================================================="
    echo "$1"
    echo "============================================================================="
}

print_info()    { echo "$1"; }
print_verbose() { if [ "$VERBOSE" == true ]; then echo "  $1"; fi }
print_pass()    { echo "${COLOR_GREEN}$1${COLOR_RESET}"; }
print_warn()    { echo "${COLOR_YELLOW}$1${COLOR_RESET}"; }
print_fail()    { echo "${COLOR_RED}$1${COLOR_RESET}"; }

print_usage() {
    cat <<EOF
Usage: $SCRIPT_NAME [OPTIONS] BUILD_DIR

Installs all Methane Android applications found in BUILD_DIR to a connected device or emulator,
runs them one by one, keeps each of them running for a while and fails if an application exits
early, crashes or prints Vulkan validation errors to the Android log.

Options:
  -t, --timeout SECONDS     Run each application for that many seconds (default: $TIMEOUT_SECONDS)
  -c, --config CONFIG       Build configuration sub-directory to select packages from
                            in multi-config generator builds (Debug, Release, RelWithDebInfo, ...)
  -s, --serial SERIAL       Serial number of the device to run on (adb -s), the only
                            connected device is used by default
      --avd NAME            Android Virtual Device to start the emulator with, when no device is
                            connected (default: the first AVD with the ABI of the tested packages)
      --emulator-args ARGS  Additional arguments of the started emulator, like "-no-window"
      --no-emulator         Do not start an emulator when no device is connected, fail instead
      --keep-emulator       Do not shut down the started emulator when the test run is over
  -o, --output-dir DIR      Directory to write application logs to
                            (default: BUILD_DIR/AppsTestResults)
  -i, --include REGEX       Run only applications with names matching REGEX (repeatable)
  -x, --exclude REGEX       Skip applications with names matching REGEX (repeatable)
  -E, --error-pattern RE    Additional error pattern to search in the log (repeatable)
  -W, --warning-pattern RE  Additional warning pattern to search in the log (repeatable)
  -I, --ignore-pattern RE   Additional pattern of messages to ignore (repeatable)
      --validation-layer-app PACKAGE  Enable the Vulkan validation layers of that installed
                            package for every tested application with the GPU debug layers settings
      --validation-layers LAYERS  Colon separated layer names to enable with
                            --validation-layer-app (default: $VALIDATION_LAYERS)
      --fail-on-warnings    Treat validation warnings as errors
      --allow-early-exit    Do not fail when application exits before the timeout on its own
      --keep-installed      Do not uninstall the tested packages when the test run is over
      --boot-timeout SECONDS  Wait that long for the device to finish booting, 0 waits with no limit
                            (default: $BOOT_TIMEOUT_SECONDS)
      --context LINES       Number of log lines printed after each match (default: $REPORTED_CONTEXT_LINES)
      --max-matches COUNT   Maximum number of matches printed per application (default: $MAX_REPORTED_MATCHES)
  -l, --list                List discovered application packages and exit
  -v, --verbose             Print more details during the test run
      --color WHEN          Colored output: auto (default), always or never
  -h, --help                Print this help and exit

Exit codes: 0 - all applications passed, 1 - some applications failed,
            2 - command line or environment error, 3 - no applications found.

Examples:
  $SCRIPT_NAME Build/Output/Ninja-And-VK-Default/Build
  $SCRIPT_NAME --avd Medium_Phone_API_37.0 --emulator-args "-no-window" Build/Output/Ninja-And-VK-Default/Build
  $SCRIPT_NAME --timeout 30 -c Release Build/Output/Ninja-And-Sim-VK-Default/Build
  $SCRIPT_NAME -s emulator-5554 -x ConsoleCompute Build/Output/Ninja-And-VK-Profile/Build
EOF
}

# ---------------------------------------------------------------------------
# Command line parsing
# ---------------------------------------------------------------------------

parse_command_line() {
    while [ $# -ne 0 ]; do
        case "$1" in
            -t|--timeout)          TIMEOUT_SECONDS="$2"; shift ;;
            -c|--config)           CONFIG_NAME="$2"; shift ;;
            -s|--serial)           DEVICE_SERIAL="$2"; shift ;;
            --avd)                 EMULATOR_AVD="$2"; shift ;;
            --emulator-args)       EMULATOR_ARGS="$2"; shift ;;
            --no-emulator)         START_EMULATOR=false ;;
            --keep-emulator)       KEEP_EMULATOR=true ;;
            -o|--output-dir)       OUTPUT_DIR="$2"; shift ;;
            -i|--include)          INCLUDE_PATTERNS[${#INCLUDE_PATTERNS[@]}]="$2"; shift ;;
            -x|--exclude)          EXCLUDE_PATTERNS[${#EXCLUDE_PATTERNS[@]}]="$2"; shift ;;
            -E|--error-pattern)    EXTRA_ERROR_PATTERNS[${#EXTRA_ERROR_PATTERNS[@]}]="$2"; shift ;;
            -W|--warning-pattern)  EXTRA_WARNING_PATTERNS[${#EXTRA_WARNING_PATTERNS[@]}]="$2"; shift ;;
            -I|--ignore-pattern)   EXTRA_IGNORE_PATTERNS[${#EXTRA_IGNORE_PATTERNS[@]}]="$2"; shift ;;
            --validation-layer-app) VALIDATION_LAYER_APP="$2"; shift ;;
            --validation-layers)   VALIDATION_LAYERS="$2"; shift ;;
            --fail-on-warnings)    FAIL_ON_WARNINGS=true ;;
            --allow-early-exit)    ALLOW_EARLY_EXIT=true ;;
            --keep-installed)      KEEP_INSTALLED=true ;;
            --boot-timeout)        BOOT_TIMEOUT_SECONDS="$2"; shift ;;
            --context)             REPORTED_CONTEXT_LINES="$2"; shift ;;
            --max-matches)         MAX_REPORTED_MATCHES="$2"; shift ;;
            -l|--list)             LIST_ONLY=true ;;
            -v|--verbose)          VERBOSE=true ;;
            --color)               USE_COLOR="$2"; shift ;;
            -h|--help)             print_usage; exit 0 ;;
            -*)
                echo "Unknown option: $1" >&2
                echo "Run '$SCRIPT_NAME --help' for usage." >&2
                exit 2
                ;;
            *)
                if [ -n "$BUILD_DIR" ]; then
                    echo "Unexpected argument: $1 (build directory is already set to '$BUILD_DIR')" >&2
                    exit 2
                fi
                BUILD_DIR="$1"
                ;;
        esac
        shift
    done

    if [ -z "$BUILD_DIR" ]; then
        echo "Build directory argument is required!" >&2
        print_usage >&2
        exit 2
    fi
    if [ ! -d "$BUILD_DIR" ]; then
        echo "Build directory does not exist: $BUILD_DIR" >&2
        exit 2
    fi
    if ! echo "$TIMEOUT_SECONDS" | grep -qE '^[0-9]+$' || [ "$TIMEOUT_SECONDS" -lt 1 ]; then
        echo "Invalid timeout value: $TIMEOUT_SECONDS (positive integer number of seconds is expected)" >&2
        exit 2
    fi
    if ! echo "$BOOT_TIMEOUT_SECONDS" | grep -qE '^[0-9]+$'; then
        echo "Invalid boot timeout value: $BOOT_TIMEOUT_SECONDS (integer number of seconds is expected)" >&2
        exit 2
    fi
    if ! echo "$MAX_REPORTED_MATCHES" | grep -qE '^[0-9]+$'; then
        echo "Invalid maximum matches value: $MAX_REPORTED_MATCHES (integer number is expected)" >&2
        exit 2
    fi
    if ! echo "$REPORTED_CONTEXT_LINES" | grep -qE '^[0-9]+$'; then
        echo "Invalid context lines value: $REPORTED_CONTEXT_LINES (integer number is expected)" >&2
        exit 2
    fi

    BUILD_DIR=$(cd "$BUILD_DIR" && pwd)
    if [ -z "$OUTPUT_DIR" ]; then
        OUTPUT_DIR="$BUILD_DIR/AppsTestResults"
    fi
}

# ---------------------------------------------------------------------------
# Android SDK tools and device
# ---------------------------------------------------------------------------

ADB=""
AAPT2=""
EMULATOR=""
SDK_DIR=""
DEVICE_NAME=""
SLEEP_INTERVAL=0.25

find_sdk_tools() {
    local sdk_dir="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"

    if command -v adb >/dev/null 2>&1; then
        ADB=$(command -v adb)
    elif [ -n "$sdk_dir" ] && [ -x "$sdk_dir/platform-tools/adb" ]; then
        ADB="$sdk_dir/platform-tools/adb"
    else
        echo "The 'adb' tool is not found: add the platform-tools of the Android SDK to PATH" >&2
        echo "or set the ANDROID_HOME environment variable to the Android SDK directory." >&2
        exit 2
    fi
    print_verbose "Using adb: $ADB"

    # The Android SDK directory is derived from the location of adb in its "platform-tools"
    # sub-directory, when it is not given in the environment, to find the emulator there
    if [ -z "$sdk_dir" ]; then
        local adb_dir
        adb_dir=$(cd "$(dirname "$ADB")" && pwd -P)
        if [ "$(basename "$adb_dir")" == "platform-tools" ]; then
            sdk_dir=$(dirname "$adb_dir")
        fi
    fi
    SDK_DIR="$sdk_dir"

    if [ -n "$sdk_dir" ] && [ -x "$sdk_dir/emulator/emulator" ]; then
        EMULATOR="$sdk_dir/emulator/emulator"
    elif command -v emulator >/dev/null 2>&1; then
        EMULATOR=$(command -v emulator)
    fi
    if [ -n "$EMULATOR" ]; then
        print_verbose "Using emulator: $EMULATOR"
    fi

    # aapt2 is used to read the package identifier from an APK, which is derived
    # from the package name by get_package_id() when the tool is not available.
    if command -v aapt2 >/dev/null 2>&1; then
        AAPT2=$(command -v aapt2)
    elif [ -n "$sdk_dir" ] && [ -d "$sdk_dir/build-tools" ]; then
        AAPT2=$(find "$sdk_dir/build-tools" -maxdepth 2 -name aapt2 -type f 2>/dev/null | LC_ALL=C sort | tail -n 1)
    fi
    if [ -n "$AAPT2" ]; then
        print_verbose "Using aapt2: $AAPT2"
    else
        print_verbose "The 'aapt2' tool is not found, package identifiers are derived from the package names."
    fi

    # Fall back to 1 second polling interval if fractional sleep is not supported
    if ! sleep 0.05 >/dev/null 2>&1; then
        SLEEP_INTERVAL=1
    fi
}

adb_run() { # $@ - adb arguments
    if [ -n "$DEVICE_SERIAL" ]; then
        "$ADB" -s "$DEVICE_SERIAL" "$@"
    else
        "$ADB" "$@"
    fi
}

# ---------------------------------------------------------------------------
# Android emulator
# ---------------------------------------------------------------------------

EMULATOR_PID=""
EMULATOR_LOG_FILE=""

get_packages_abi() { # Prints the ABI of the native library in the first tested package, if it is known
    command -v unzip >/dev/null 2>&1 || return 0
    unzip -Z1 "${APP_PATHS[0]}" 2>/dev/null | sed -n 's|^lib/\([^/]*\)/lib.*\.so$|\1|p' | head -n 1
}

get_avd_abi() { # $1 - AVD name; prints the ABI of its system image, if it is known
    local avd_home="${ANDROID_AVD_HOME:-${ANDROID_USER_HOME:-$HOME/.android}/avd}"
    local avd_dir
    avd_dir=$(sed -n 's|^path=||p' "$avd_home/$1.ini" 2>/dev/null | tr -d '\r')
    if [ -z "$avd_dir" ]; then
        avd_dir="$avd_home/$1.avd"
    fi
    sed -n 's|^abi.type=||p' "$avd_dir/config.ini" 2>/dev/null | tr -d '\r'
}

select_emulator_avd() { # Prints the AVD name to start the emulator with
    if [ -n "$EMULATOR_AVD" ]; then
        echo "$EMULATOR_AVD"
        return 0
    fi

    local avd_names
    avd_names=$("$EMULATOR" -list-avds 2>/dev/null | grep -v '^INFO' | tr -d '\r')
    if [ -z "$avd_names" ]; then
        echo "No Android Virtual Device is found to start the emulator with: create one with Android Studio" >&2
        echo "or 'avdmanager create avd', or connect a device with USB debugging enabled." >&2
        return 1
    fi

    # An emulator can run only the packages of its own ABI: an x86_64 emulator image is not available
    # on an Apple Silicon host, for example, where the "Ninja-And-VK" arm64-v8a presets are to be tested
    local packages_abi
    packages_abi=$(get_packages_abi)
    local avd_name
    while IFS= read -r avd_name; do
        [ -n "$avd_name" ] || continue
        if [ -z "$packages_abi" ] || [ "$(get_avd_abi "$avd_name")" == "$packages_abi" ]; then
            echo "$avd_name"
            return 0
        fi
    done <<EOF
$avd_names
EOF

    echo "No Android Virtual Device with the $packages_abi ABI of the tested packages is found, available devices:" >&2
    while IFS= read -r avd_name; do
        [ -n "$avd_name" ] || continue
        echo "  $avd_name ($(get_avd_abi "$avd_name"))" >&2
    done <<EOF
$avd_names
EOF
    echo "Select one of them with --avd, or connect a device with USB debugging enabled." >&2
    return 1
}

start_emulator() {
    if [ -z "$EMULATOR" ]; then
        echo "The Android 'emulator' tool is not found: install it with 'sdkmanager emulator', set the ANDROID_HOME" >&2
        echo "environment variable to the Android SDK directory, or connect a device with USB debugging enabled." >&2
        exit 2
    fi

    local avd_name
    avd_name=$(select_emulator_avd) || exit 2

    # The console port of the emulator defines its serial number, so that the first port which is not
    # taken by another emulator is selected for it, and the started emulator is known to the adb
    local connected_serials
    connected_serials=$("$ADB" devices | awk 'NR > 1 && NF >= 2 { print $1 }')
    local port=5554
    while echo "$connected_serials" | grep -qx "emulator-$port"; do
        port=$((port + 2))
        if [ $port -gt 5682 ]; then
            echo "No free console port is left for the emulator." >&2
            exit 2
        fi
    done
    DEVICE_SERIAL="emulator-$port"
    EMULATOR_LOG_FILE="$OUTPUT_DIR/Emulator.log"

    print_info "Starting the emulator $DEVICE_SERIAL with the Android Virtual Device '$avd_name' ..."
    print_verbose "Emulator output is written to: $EMULATOR_LOG_FILE"
    # NOTE: the emulator ignores the interrupt signal of the terminal, which is sent to the whole process group,
    #       so that it is shut down by the cleanup on interruption, or is kept running with --keep-emulator.
    #       Crash reports are not asked about, because the emulator stops before booting to show a dialog
    #       asking to send the report of its previous crash, which it often has (see the GPU mode note above).
    # shellcheck disable=SC2086
    ( trap '' INT; exec "$EMULATOR" -avd "$avd_name" -port "$port" -gpu host -no-snapshot -no-audio -no-boot-anim \
        -crash-report-mode never -no-metrics $EMULATOR_ARGS ) >"$EMULATOR_LOG_FILE" 2>&1 &
    EMULATOR_PID=$!
}

stop_emulator() {
    if [ -z "$EMULATOR_PID" ]; then
        return
    fi
    local emulator_pid="$EMULATOR_PID"
    EMULATOR_PID=""
    if [ "$KEEP_EMULATOR" == true ]; then
        print_info "Emulator $DEVICE_SERIAL is kept running (PID $emulator_pid)."
        return
    fi

    print_info "Shutting down the emulator $DEVICE_SERIAL ..."
    "$ADB" -s "$DEVICE_SERIAL" emu kill >/dev/null 2>&1
    local wait_count=0
    while kill -0 "$emulator_pid" 2>/dev/null && [ $wait_count -lt 30 ]; do
        sleep 1
        wait_count=$((wait_count + 1))
    done
    if kill -0 "$emulator_pid" 2>/dev/null; then
        kill "$emulator_pid" 2>/dev/null
        wait_count=0
        while kill -0 "$emulator_pid" 2>/dev/null && [ $wait_count -lt 10 ]; do
            sleep 1
            wait_count=$((wait_count + 1))
        done
        kill -9 "$emulator_pid" 2>/dev/null
    fi
    # NOTE: the emulator often crashes while it is shut down, which is not a failure of the tested applications,
    #       so that the termination status, which the shell reports on its own error output, is not printed.
    { wait "$emulator_pid"; } 2>/dev/null
}

# ---------------------------------------------------------------------------
# Device connection
# ---------------------------------------------------------------------------

wait_for_device_boot() {
    local start_time=$SECONDS
    while true; do
        if [ "$(adb_run shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" == "1" ]; then
            return 0
        fi
        if [ -n "$EMULATOR_PID" ] && ! kill -0 "$EMULATOR_PID" 2>/dev/null; then
            { wait "$EMULATOR_PID"; } 2>/dev/null
            echo "Emulator $DEVICE_SERIAL exited before it finished booting, its output ends with:" >&2
            tail -n 20 "$EMULATOR_LOG_FILE" 2>/dev/null | sed 's/^/  | /' >&2
            EMULATOR_PID=""
            return 1
        fi
        if [ "$BOOT_TIMEOUT_SECONDS" -gt 0 ] && [ $((SECONDS - start_time)) -ge "$BOOT_TIMEOUT_SECONDS" ]; then
            echo "Device $DEVICE_SERIAL did not finish booting in $BOOT_TIMEOUT_SECONDS seconds." >&2
            return 1
        fi
        sleep 2
    done
}

connect_device() {
    local devices_count
    devices_count=$("$ADB" devices | awk 'NR > 1 && $2 == "device" { count++ } END { print count + 0 }')

    if [ -z "$DEVICE_SERIAL" ]; then
        if [ "$devices_count" -gt 1 ]; then
            echo "More than one Android device is connected, use --serial to select one of them:" >&2
            "$ADB" devices >&2
            exit 2
        fi
        if [ "$devices_count" -eq 1 ]; then
            DEVICE_SERIAL=$("$ADB" devices | awk 'NR > 1 && $2 == "device" { print $1; exit }')
        else
            # An emulator which is still booting is listed as an offline device, which is waited for
            # instead of starting another one, which would fail to run the same Android Virtual Device
            local booting_emulators
            booting_emulators=$("$ADB" devices | awk 'NR > 1 && $1 ~ /^emulator-/ { print $1 }')
            if [ "$(echo "$booting_emulators" | grep -c .)" -eq 1 ]; then
                DEVICE_SERIAL="$booting_emulators"
            elif [ "$START_EMULATOR" == true ]; then
                start_emulator
            else
                echo "No Android device or emulator is connected: start an emulator or connect a device with USB debugging enabled." >&2
                exit 2
            fi
        fi
    fi

    print_info "Waiting for the device $DEVICE_SERIAL to finish booting ..."
    if ! wait_for_device_boot; then
        echo "Device $DEVICE_SERIAL did not become ready." >&2
        exit 2
    fi

    DEVICE_NAME=$(adb_run shell getprop ro.product.model 2>/dev/null | tr -d '\r')
    local device_abi
    local device_release
    device_abi=$(adb_run shell getprop ro.product.cpu.abi 2>/dev/null | tr -d '\r')
    device_release=$(adb_run shell getprop ro.build.version.release 2>/dev/null | tr -d '\r')
    DEVICE_NAME="$DEVICE_NAME ($device_abi, Android $device_release)"
}

# ---------------------------------------------------------------------------
# Vulkan validation layers
# ---------------------------------------------------------------------------

VALIDATION_LAYERS_ENABLED=false

setup_validation_environment() {
    if [ -z "$VALIDATION_LAYER_APP" ]; then
        return
    fi
    # The Vulkan loader of Android loads the layers of the package given by "gpu_debug_layer_app"
    # into the application given by "gpu_debug_app", which is the only way to use a validation layer
    # which is not packaged into the application itself.
    print_info "Enabling Vulkan layers '$VALIDATION_LAYERS' from the package $VALIDATION_LAYER_APP ..."
    adb_run shell settings put global enable_gpu_debug_layers 1 >/dev/null 2>&1
    adb_run shell settings put global gpu_debug_layers "$VALIDATION_LAYERS" >/dev/null 2>&1
    adb_run shell settings put global gpu_debug_layer_app "$VALIDATION_LAYER_APP" >/dev/null 2>&1
    VALIDATION_LAYERS_ENABLED=true
}

set_validated_application() { # $1 - package identifier
    if [ "$VALIDATION_LAYERS_ENABLED" != true ]; then
        return
    fi
    adb_run shell settings put global gpu_debug_app "$1" >/dev/null 2>&1
}

reset_validation_environment() {
    if [ "$VALIDATION_LAYERS_ENABLED" != true ]; then
        return
    fi
    adb_run shell settings delete global gpu_debug_app >/dev/null 2>&1
    adb_run shell settings delete global gpu_debug_layers >/dev/null 2>&1
    adb_run shell settings delete global gpu_debug_layer_app >/dev/null 2>&1
    adb_run shell settings put global enable_gpu_debug_layers 0 >/dev/null 2>&1
    VALIDATION_LAYERS_ENABLED=false
}

# ---------------------------------------------------------------------------
# Applications discovery
# ---------------------------------------------------------------------------

APP_PATHS=()
APP_NAMES=()
APP_PACKAGES=()

matches_any_pattern() { # $1 - text, $2... - patterns
    local text="$1"
    shift
    local pattern
    for pattern in "$@"; do
        if echo "$text" | grep -qE "$pattern"; then
            return 0
        fi
    done
    return 1
}

get_app_name() { # $1 - package path
    local app_name
    app_name=$(basename "$1")
    echo "${app_name%.apk}"
}

get_package_id() { # $1 - package path, $2 - application name
    local package_id=""
    if [ -n "$AAPT2" ]; then
        package_id=$("$AAPT2" dump packagename "$1" 2>/dev/null | head -n 1 | tr -d '\r')
    fi
    if [ -z "$package_id" ]; then
        # Package identifier of a Methane application is made of the package prefix and of the
        # lower-case target name by add_methane_application(), see MethaneAndroidPackaging.cmake
        package_id="$PACKAGE_PREFIX.$(echo "$2" | tr '[:upper:]' '[:lower:]')"
    fi
    echo "$package_id"
}

find_application_files() { # $1 - search directory
    # Intermediate packages of the APK packaging steps are kept in the "Apk" sub-directories
    # of the build tree and are not signed, so only the final packages are taken.
    find "$1" -type f -name 'Methane*.apk' 2>/dev/null | grep -v '/Apk/' | LC_ALL=C sort
}

# NOTE: the selected path is returned through the standard output, so the messages printed by
#       this function go to the standard error and do not end up in the captured result.
select_app_by_config() { # $1 - app name, $2... - candidate paths of the same application
    local app_name="$1"
    shift
    local candidates=("$@")
    local selected=""
    local candidate

    if [ -n "$CONFIG_NAME" ]; then
        for candidate in "${candidates[@]}"; do
            case "$candidate" in
                */$CONFIG_NAME/*) selected="$candidate"; break ;;
            esac
        done
        if [ -z "$selected" ]; then
            print_verbose "No '$CONFIG_NAME' configuration package found for $app_name, using the most recently built one." >&2
        fi
    fi

    if [ -z "$selected" ]; then
        # Multiple configurations are built in the same directory: take the most recent one
        selected=$(ls -td "${candidates[@]}" 2>/dev/null | head -n 1)
        if [ ${#candidates[@]} -gt 1 ]; then
            print_verbose "Selected the most recently built package of $app_name: $selected" >&2
        fi
    fi
    echo "$selected"
}

discover_applications() {
    local search_dir="$BUILD_DIR"
    if [ -d "$BUILD_DIR/Apps" ]; then
        search_dir="$BUILD_DIR/Apps"
    fi
    print_verbose "Searching application packages in $search_dir"

    local found_files=()
    local file_path
    while IFS= read -r file_path; do
        [ -n "$file_path" ] || continue
        found_files[${#found_files[@]}]="$file_path"
    done <<EOF
$(find_application_files "$search_dir")
EOF

    if [ ${#found_files[@]} -eq 0 ]; then
        return
    fi

    local unique_names
    unique_names=$(for file_path in "${found_files[@]}"; do get_app_name "$file_path"; done | LC_ALL=C sort -u)

    local app_name
    while IFS= read -r app_name; do
        [ -n "$app_name" ] || continue
        if [ ${#INCLUDE_PATTERNS[@]} -gt 0 ] && ! matches_any_pattern "$app_name" "${INCLUDE_PATTERNS[@]}"; then
            print_verbose "Skipping $app_name: does not match include patterns."
            continue
        fi
        if [ ${#EXCLUDE_PATTERNS[@]} -gt 0 ] && matches_any_pattern "$app_name" "${EXCLUDE_PATTERNS[@]}"; then
            print_verbose "Skipping $app_name: matches exclude patterns."
            continue
        fi

        local candidates=()
        for file_path in "${found_files[@]}"; do
            if [ "$(get_app_name "$file_path")" == "$app_name" ]; then
                candidates[${#candidates[@]}]="$file_path"
            fi
        done

        local selected_path
        selected_path=$(select_app_by_config "$app_name" "${candidates[@]}")
        if [ ! -f "$selected_path" ]; then
            print_warn "WARNING: Skipping $app_name: package file is not found."
            continue
        fi

        APP_NAMES[${#APP_NAMES[@]}]="$app_name"
        APP_PATHS[${#APP_PATHS[@]}]="$selected_path"
        APP_PACKAGES[${#APP_PACKAGES[@]}]=$(get_package_id "$selected_path" "$app_name")
    done <<EOF
$unique_names
EOF
}

# ---------------------------------------------------------------------------
# Output analysis
# ---------------------------------------------------------------------------

ERROR_REGEX=""
WARNING_REGEX=""
IGNORE_REGEX=""

join_patterns() { # $@ - patterns
    local result=""
    local pattern
    for pattern in "$@"; do
        if [ -z "$result" ]; then
            result="($pattern)"
        else
            result="$result|($pattern)"
        fi
    done
    echo "$result"
}

build_match_regexps() {
    ERROR_REGEX=$(join_patterns "${ERROR_PATTERNS[@]}" ${EXTRA_ERROR_PATTERNS[@]+"${EXTRA_ERROR_PATTERNS[@]}"})
    WARNING_REGEX=$(join_patterns "${WARNING_PATTERNS[@]}" ${EXTRA_WARNING_PATTERNS[@]+"${EXTRA_WARNING_PATTERNS[@]}"})
    IGNORE_REGEX=$(join_patterns "${IGNORE_PATTERNS[@]}" ${EXTRA_IGNORE_PATTERNS[@]+"${EXTRA_IGNORE_PATTERNS[@]}"})
}

# Multi-line message block of the matched line is used for ignore patterns matching:
# debug messages are printed as a block of lines starting with severity and ending with an empty line.
AWK_MATCH_BLOCK_FUNCTIONS='
    function GetMessageBlock(first_index,   block, i) {
        block = lines[first_index]
        for (i = first_index + 1; i <= NR && i < first_index + max_block_lines; i++) {
            if (lines[i] == "")
                break
            block = block " " lines[i]
        }
        return block
    }
    function IsMatchedLine(line_index) {
        if (lines[line_index] !~ re)
            return 0
        if (ign != "" && GetMessageBlock(line_index) ~ ign)
            return 0
        return 1
    }
'

count_log_matches() { # $1 - log file, $2 - match regex
    LC_ALL=C awk -v re="$2" -v ign="$IGNORE_REGEX" -v max_block_lines="$MESSAGE_BLOCK_LINES" \
        "$AWK_MATCH_BLOCK_FUNCTIONS"'
        { lines[NR] = $0 }
        END {
            for (i = 1; i <= NR; i++) {
                if (IsMatchedLine(i))
                    matches_count++
            }
            print matches_count + 0
        }
    ' "$1" 2>/dev/null
}

print_log_matches() { # $1 - log file, $2 - match regex, $3 - message prefix
    LC_ALL=C awk -v re="$2" -v ign="$IGNORE_REGEX" -v prefix="$3" -v max_block_lines="$MESSAGE_BLOCK_LINES" \
                 -v max_matches="$MAX_REPORTED_MATCHES" -v context="$REPORTED_CONTEXT_LINES" \
        "$AWK_MATCH_BLOCK_FUNCTIONS"'
        { lines[NR] = $0 }
        END {
            for (i = 1; i <= NR; i++) {
                if (!IsMatchedLine(i))
                    continue
                total++
                if (total <= max_matches)
                    hits[total] = i
            }
            printed_line = 0
            for (i = 1; i <= total && i <= max_matches; i++) {
                first_line = hits[i]
                if (first_line <= printed_line)
                    first_line = printed_line + 1  # do not repeat lines printed as a previous match context
                else if (i > 1)
                    print "        ..."
                for (j = first_line; j <= hits[i] + context && j <= NR; j++)
                    printf("      %s %6d | %s\n", prefix, j, lines[j])
                if (hits[i] + context > printed_line)
                    printed_line = hits[i] + context
            }
            if (total > max_matches)
                printf("      %s ... and %d more match(es), see the full log.\n", prefix, total - max_matches)
        }
    ' "$1" 2>/dev/null
}

# ---------------------------------------------------------------------------
# Application run
# ---------------------------------------------------------------------------

LOGCAT_PID=""
CURRENT_PACKAGE=""
INSTALLED_PACKAGES=()

start_logcat_capture() { # $1 - raw log file
    adb_run logcat -c >/dev/null 2>&1
    adb_run logcat -v threadtime -b main -b crash >"$1" 2>&1 &
    LOGCAT_PID=$!
}

stop_logcat_capture() {
    if [ -n "$LOGCAT_PID" ] && kill -0 "$LOGCAT_PID" 2>/dev/null; then
        kill -TERM "$LOGCAT_PID" 2>/dev/null
        wait "$LOGCAT_PID" 2>/dev/null
    fi
    LOGCAT_PID=""
}

# Takes the lines logged by the process of the application out of the raw log and strips the
# "date time pid tid priority tag:" prefix of every line, so that the multi-line messages printed
# by Methane to the Android log are restored as they were written and can be matched by the
# patterns above, which expect the message severity at the beginning of a line.
filter_application_log() { # $1 - raw log file, $2 - application log file, $3 - process id, $4 - package id
    LC_ALL=C awk -v pid="$3" -v package="$4" '
        {
            line_pid = $3
            if (line_pid == pid) {
                # Strip the log header of the threadtime format: "MM-DD HH:MM:SS.mmm PID TID P Tag: "
                text = $0
                sub(/^[0-9]+-[0-9]+ +[0-9:.]+ +[0-9]+ +[0-9]+ +[A-Z] +[^:]*: ?/, "", text)
                print text
                next
            }
            # Native crash reports are written by the crash_dump process of the system, so the lines
            # naming the tested package are taken from it as well, with their log header left in place.
            if (package != "" && index($0, package) > 0 && $0 ~ /(DEBUG|AndroidRuntime|libc)/)
                print $0
        }
    ' "$1" >"$2" 2>/dev/null
}

is_device_available() {
    local state
    state=$(adb_run get-state 2>/dev/null | tr -d '\r')
    [ "$state" == "device" ]
}

get_application_pid() { # $1 - package id
    adb_run shell pidof "$1" 2>/dev/null | tr -d '\r' | awk '{ print $1 }'
}

get_application_exit_reason() { # $1 - package id
    adb_run shell dumpsys activity exit-info "$1" 2>/dev/null | tr -d '\r' | \
        awk '/ApplicationExitInfo #0:/ { found = 1 } found && /reason=/ { print; exit }' | \
        sed 's/^ *//'
}

wait_for_application_exit() { # $1 - package id, $2 - timeout in seconds; 0 - exited, 1 - still running
    local package_id="$1"
    local timeout_seconds="$2"
    local polls_count
    local poll_index=0

    polls_count=$(awk -v t="$timeout_seconds" -v i="$SLEEP_INTERVAL" 'BEGIN { printf("%d", t / i) }')
    while [ "$poll_index" -lt "$polls_count" ]; do
        if [ -z "$(get_application_pid "$package_id")" ]; then
            return 0
        fi
        sleep "$SLEEP_INTERVAL"
        poll_index=$((poll_index + 1))
    done
    return 1
}

DEVICE_LOST=false

RESULT_NAMES=()
RESULT_STATES=()
RESULT_DETAILS=()

add_result() { # $1 - app name, $2 - state, $3 - details
    RESULT_NAMES[${#RESULT_NAMES[@]}]="$1"
    RESULT_STATES[${#RESULT_STATES[@]}]="$2"
    RESULT_DETAILS[${#RESULT_DETAILS[@]}]="$3"
}

run_application() { # $1 - app name, $2 - package path, $3 - package id
    local app_name="$1"
    local apk_path="$2"
    local package_id="$3"
    local log_file="$OUTPUT_DIR/$app_name.log"
    local raw_log_file="$OUTPUT_DIR/$app_name.logcat.log"
    local failure_reasons=""
    local warning_details=""

    print_info "${COLOR_BOLD}--- $app_name${COLOR_RESET}"
    print_verbose "Package file: $apk_path"
    print_verbose "Package id:   $package_id"
    print_verbose "Log file:     $log_file"

    # The device can be lost while the applications are tested, for example when an emulator is
    # killed by a failure of its host renderer, so that every following test would fail to install
    # a package for a reason which has nothing to do with the application it tests.
    if ! is_device_available; then
        print_fail "  FAILED: $app_name - device $DEVICE_SERIAL is not available"
        add_result "$app_name" "FAILED" "device $DEVICE_SERIAL is not available"
        DEVICE_LOST=true
        return 1
    fi

    # Install the package, replacing the one which can be installed from a previous test run
    local install_output
    if ! install_output=$(adb_run install -r -d "$apk_path" 2>&1); then
        # Every build tree generates a debug key store of its own, so a package which is already
        # installed from another build tree is signed with another key and can not be replaced:
        # it is uninstalled and the installation is repeated instead of failing the test.
        # The same is done for a package installed with a higher version code, like the one built by CI
        # with its build number, which "-d" can not downgrade unless the installed package is debuggable.
        if echo "$install_output" | grep -qE 'INSTALL_FAILED_UPDATE_INCOMPATIBLE|INSTALL_FAILED_VERSION_DOWNGRADE'; then
            print_verbose "Package $package_id is installed with another signature or a higher version, uninstalling it."
            adb_run uninstall "$package_id" >/dev/null 2>&1
            install_output=$(adb_run install "$apk_path" 2>&1) || true
        fi
        if ! echo "$install_output" | grep -q '^Success'; then
            print_fail "  FAILED: $app_name - package installation failed"
            echo "$install_output" | sed 's/^/      | /'
            add_result "$app_name" "FAILED" "package installation failed"
            return 1
        fi
    fi
    INSTALLED_PACKAGES[${#INSTALLED_PACKAGES[@]}]="$package_id"
    CURRENT_PACKAGE="$package_id"
    set_validated_application "$package_id"

    adb_run shell am force-stop "$package_id" >/dev/null 2>&1
    start_logcat_capture "$raw_log_file"

    local start_output
    start_output=$(adb_run shell am start -n "$package_id/$APP_ACTIVITY_NAME" 2>&1 | tr -d '\r')
    if echo "$start_output" | grep -qE '^Error|Exception'; then
        stop_logcat_capture
        print_fail "  FAILED: $app_name - failed to start the activity"
        echo "$start_output" | sed 's/^/      | /'
        add_result "$app_name" "FAILED" "failed to start the activity"
        return 1
    fi

    # The process of the application is started asynchronously by the system
    local app_pid=""
    local wait_index=0
    while [ "$wait_index" -lt 40 ] && [ -z "$app_pid" ]; do
        app_pid=$(get_application_pid "$package_id")
        [ -n "$app_pid" ] && break
        sleep "$SLEEP_INTERVAL"
        wait_index=$((wait_index + 1))
    done

    local exited_early=false
    if [ -z "$app_pid" ]; then
        exited_early=true
        failure_reasons="process was not started or has exited immediately"
    else
        print_verbose "Application process id: $app_pid"
        if wait_for_application_exit "$package_id" "$TIMEOUT_SECONDS"; then
            exited_early=true
        fi
    fi

    adb_run shell am force-stop "$package_id" >/dev/null 2>&1
    # Let the log of the last moments of the application reach the host before the capture is stopped
    sleep 1
    stop_logcat_capture
    filter_application_log "$raw_log_file" "$log_file" "$app_pid" "$package_id"
    CURRENT_PACKAGE=""

    if [ "$exited_early" == true ] && [ -z "$failure_reasons" ]; then
        local exit_reason
        exit_reason=$(get_application_exit_reason "$package_id")
        if [ "$ALLOW_EARLY_EXIT" == true ]; then
            print_verbose "Application exited before the timeout, which is allowed. $exit_reason"
        else
            failure_reasons="exited before the $TIMEOUT_SECONDS seconds timeout"
            if [ -n "$exit_reason" ]; then
                failure_reasons="$failure_reasons ($exit_reason)"
            fi
        fi
    elif [ "$exited_early" != true ]; then
        print_verbose "Application was running for $TIMEOUT_SECONDS seconds and was stopped as expected."
    fi

    # Check the application log, which contains its Vulkan debug output
    local errors_count
    local warnings_count
    errors_count=$(count_log_matches "$log_file" "$ERROR_REGEX")
    warnings_count=$(count_log_matches "$log_file" "$WARNING_REGEX")
    [ -n "$errors_count" ]   || errors_count=0
    [ -n "$warnings_count" ] || warnings_count=0

    if [ "$errors_count" -gt 0 ]; then
        if [ -n "$failure_reasons" ]; then
            failure_reasons="$failure_reasons; "
        fi
        failure_reasons="${failure_reasons}${errors_count} error message(s) in the application log"
    fi
    if [ "$warnings_count" -gt 0 ]; then
        warning_details="${warnings_count} warning message(s) in the application log"
        if [ "$FAIL_ON_WARNINGS" == true ]; then
            if [ -n "$failure_reasons" ]; then
                failure_reasons="$failure_reasons; "
            fi
            failure_reasons="${failure_reasons}${warning_details}"
        fi
    fi

    if [ -n "$failure_reasons" ]; then
        print_fail "  FAILED: $app_name - $failure_reasons"
        if [ "$errors_count" -gt 0 ]; then
            print_fail "    Errors found in $log_file:"
            print_log_matches "$log_file" "$ERROR_REGEX" "E"
        fi
        if [ "$warnings_count" -gt 0 ]; then
            print_warn "    Warnings found in $log_file:"
            print_log_matches "$log_file" "$WARNING_REGEX" "W"
        fi
        if [ "$errors_count" -eq 0 ] && [ "$warnings_count" -eq 0 ]; then
            print_fail "    Last log lines from $log_file:"
            tail -n 10 "$log_file" 2>/dev/null | sed 's/^/      | /'
        fi
        add_result "$app_name" "FAILED" "$failure_reasons"
        return 1
    fi

    if [ "$warnings_count" -gt 0 ]; then
        print_warn "  PASSED with warnings: $app_name - $warning_details"
        print_log_matches "$log_file" "$WARNING_REGEX" "W"
        add_result "$app_name" "WARNING" "$warning_details"
        return 0
    fi

    print_pass "  PASSED: $app_name - was rendering for $TIMEOUT_SECONDS seconds without errors."
    add_result "$app_name" "PASSED" ""
    return 0
}

# ---------------------------------------------------------------------------
# Cleanup
# ---------------------------------------------------------------------------

cleanup() {
    stop_logcat_capture
    if [ -n "$CURRENT_PACKAGE" ]; then
        adb_run shell am force-stop "$CURRENT_PACKAGE" >/dev/null 2>&1
        CURRENT_PACKAGE=""
    fi
    reset_validation_environment
    if [ "$KEEP_INSTALLED" != true ] && [ ${#INSTALLED_PACKAGES[@]} -gt 0 ]; then
        local package_id
        for package_id in "${INSTALLED_PACKAGES[@]}"; do
            adb_run uninstall "$package_id" >/dev/null 2>&1
        done
        INSTALLED_PACKAGES=()
    fi
    stop_emulator
}

interrupt() {
    echo ""
    print_warn "Applications test run was interrupted."
    cleanup
    exit 2
}

# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

parse_command_line "$@"
init_colors
find_sdk_tools
build_match_regexps

if ! mkdir -p "$OUTPUT_DIR"; then
    echo "Failed to create output directory: $OUTPUT_DIR" >&2
    exit 2
fi
OUTPUT_DIR=$(cd "$OUTPUT_DIR" && pwd)

discover_applications

if [ ${#APP_PATHS[@]} -eq 0 ]; then
    echo "No Methane application packages were found in build directory: $BUILD_DIR" >&2
    exit 3
fi

if [ "$LIST_ONLY" == true ]; then
    print_header "Found ${#APP_PATHS[@]} Methane application packages in $BUILD_DIR"
    app_index=0
    while [ $app_index -lt ${#APP_PATHS[@]} ]; do
        echo " - ${APP_NAMES[$app_index]} (${APP_PACKAGES[$app_index]}): ${APP_PATHS[$app_index]}"
        app_index=$((app_index + 1))
    done
    exit 0
fi

trap interrupt INT TERM
trap cleanup EXIT

connect_device
setup_validation_environment

print_header "Testing ${#APP_PATHS[@]} Methane applications on Android"
echo " * Build directory:  $BUILD_DIR"
echo " * Logs directory:   $OUTPUT_DIR"
echo " * Device:           $DEVICE_SERIAL - $DEVICE_NAME"
echo " * Run time per app: $TIMEOUT_SECONDS seconds"
if [ "$VALIDATION_LAYERS_ENABLED" == true ]; then
    echo " * Vulkan layers:    $VALIDATION_LAYERS (from $VALIDATION_LAYER_APP)"
else
    print_warn " * WARNING: no Vulkan validation layer is enabled, so only the debug messages of the"
    print_warn "            Vulkan driver itself are verified (see --validation-layer-app)."
fi
echo "============================================================================="

FAILED_COUNT=0
WARNED_COUNT=0
app_index=0
while [ $app_index -lt ${#APP_PATHS[@]} ]; do
    if ! run_application "${APP_NAMES[$app_index]}" "${APP_PATHS[$app_index]}" "${APP_PACKAGES[$app_index]}"; then
        FAILED_COUNT=$((FAILED_COUNT + 1))
    elif [ "${RESULT_STATES[$((${#RESULT_STATES[@]} - 1))]}" == "WARNING" ]; then
        WARNED_COUNT=$((WARNED_COUNT + 1))
    fi
    app_index=$((app_index + 1))

    if [ "$DEVICE_LOST" == true ]; then
        print_fail "Device $DEVICE_SERIAL was lost, the remaining applications are not tested."
        while [ $app_index -lt ${#APP_PATHS[@]} ]; do
            add_result "${APP_NAMES[$app_index]}" "SKIPPED" "device was lost before this application was tested"
            app_index=$((app_index + 1))
        done
        break
    fi
done

SKIPPED_COUNT=0
app_index=0
while [ $app_index -lt ${#RESULT_STATES[@]} ]; do
    if [ "${RESULT_STATES[$app_index]}" == "SKIPPED" ]; then
        SKIPPED_COUNT=$((SKIPPED_COUNT + 1))
    fi
    app_index=$((app_index + 1))
done
PASSED_COUNT=$((${#APP_PATHS[@]} - FAILED_COUNT - SKIPPED_COUNT))

print_header "Applications test summary"
app_index=0
while [ $app_index -lt ${#RESULT_NAMES[@]} ]; do
    result_line=$(printf " %-40s %s" "${RESULT_NAMES[$app_index]}" "${RESULT_STATES[$app_index]}")
    if [ -n "${RESULT_DETAILS[$app_index]}" ]; then
        result_line="$result_line - ${RESULT_DETAILS[$app_index]}"
    fi
    case "${RESULT_STATES[$app_index]}" in
        PASSED)  print_pass "$result_line" ;;
        WARNING|SKIPPED) print_warn "$result_line" ;;
        *)       print_fail "$result_line" ;;
    esac
    app_index=$((app_index + 1))
done
echo "-----------------------------------------------------------------------------"
echo " Total: ${#APP_PATHS[@]}, passed: $PASSED_COUNT (with warnings: $WARNED_COUNT), failed: $FAILED_COUNT, skipped: $SKIPPED_COUNT"
echo " Application logs are written to: $OUTPUT_DIR"
echo "============================================================================="

if [ $FAILED_COUNT -ne 0 ] || [ $SKIPPED_COUNT -ne 0 ]; then
    exit 1
fi
exit 0
