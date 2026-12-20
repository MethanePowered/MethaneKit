#!/bin/bash
# Install all Methane Android applications from the build directory to a connected device
# or emulator, so that they can be started by hand from the launcher afterwards.
#
# Usage: InstallApplications.sh [OPTIONS] BUILD_DIR
#   BUILD_DIR is either a CMake build directory (Build/Output/<PRESET>/Build),
#   an install directory or any parent directory containing built Methane APK packages.
#
# Applications are searched as "Methane*.apk" packages under the BUILD_DIR/Apps sub-directory,
# or under the whole BUILD_DIR when no "Apps" sub-directory is present. The intermediate packages
# of the APK packaging steps, which are kept in the "Apk" sub-directories, are skipped: only the
# final signed package of every application is installed.
#
# Unlike Build/Android/CI/RunApplicationsTest.sh, which runs every application and verifies its
# output, this script only installs the packages and never starts an emulator of its own: an
# emulator installed to and then shut down again would leave nothing behind. Start the emulator
# first, or connect a device with USB debugging enabled, and run this script afterwards.

set -o pipefail

SCRIPT_NAME=$(basename "$0")

# ---------------------------------------------------------------------------
# Default settings
# ---------------------------------------------------------------------------

BUILD_DIR=""
CONFIG_NAME=""
DEVICE_SERIAL=""
BOOT_TIMEOUT_SECONDS=300
LIST_ONLY=false
REINSTALL=false
VERBOSE=false
USE_COLOR=auto
INCLUDE_PATTERNS=()
EXCLUDE_PATTERNS=()

# Package identifier prefix of a Methane application, see METHANE_ANDROID_PACKAGE_PREFIX
# in CMake/MethaneAndroidPackaging.cmake
PACKAGE_PREFIX="com.methanepowered"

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

Installs all Methane Android applications found in BUILD_DIR to a connected device or emulator.
A device or an already started emulator is required: this script starts none of its own.

Options:
  -c, --config CONFIG       Build configuration sub-directory to select packages from
                            in multi-config generator builds (Debug, Release, RelWithDebInfo, ...)
  -s, --serial SERIAL       Serial number of the device to install to (adb -s), the only
                            connected device is used by default
  -i, --include PATTERN     Install only the applications matching this pattern, repeatable
  -x, --exclude PATTERN     Skip the applications matching this pattern, repeatable
  -r, --reinstall           Uninstall every package before installing it, which also drops the
                            data and the granted permissions of a previously installed version
      --boot-timeout SEC    Seconds to wait for the device to finish booting (default: $BOOT_TIMEOUT_SECONDS)
  -l, --list                List the application packages which would be installed and exit
  -v, --verbose             Print more details of what the script is doing
      --color WHEN          Colorize the output: auto (default), always or never
  -h, --help                Print this help message and exit

Examples:
  $SCRIPT_NAME -c Debug Build/Output/Ninja-And-Sim-VK-Default/Build
  $SCRIPT_NAME -c Release -i MethaneHelloTriangle Build/Output/Ninja-And-VK-Default/Build
EOF
}

parse_command_line() {
    while [ $# -ne 0 ]; do
        case "$1" in
            -c|--config)        CONFIG_NAME="$2"; shift ;;
            -s|--serial)        DEVICE_SERIAL="$2"; shift ;;
            -i|--include)       INCLUDE_PATTERNS[${#INCLUDE_PATTERNS[@]}]="$2"; shift ;;
            -x|--exclude)       EXCLUDE_PATTERNS[${#EXCLUDE_PATTERNS[@]}]="$2"; shift ;;
            -r|--reinstall)     REINSTALL=true ;;
            --boot-timeout)     BOOT_TIMEOUT_SECONDS="$2"; shift ;;
            -l|--list)          LIST_ONLY=true ;;
            -v|--verbose)       VERBOSE=true ;;
            --color)            USE_COLOR="$2"; shift ;;
            -h|--help)          print_usage; exit 0 ;;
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
    if ! echo "$BOOT_TIMEOUT_SECONDS" | grep -qE '^[0-9]+$'; then
        echo "Invalid boot timeout value: $BOOT_TIMEOUT_SECONDS (integer number of seconds is expected)" >&2
        exit 2
    fi

    BUILD_DIR=$(cd "$BUILD_DIR" && pwd)
}

# ---------------------------------------------------------------------------
# Android SDK tools and device
# ---------------------------------------------------------------------------

ADB=""
AAPT2=""
DEVICE_NAME=""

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
    # sub-directory, when it is not given in the environment, to find aapt2 there
    if [ -z "$sdk_dir" ]; then
        local adb_dir
        adb_dir=$(cd "$(dirname "$ADB")" && pwd -P)
        if [ "$(basename "$adb_dir")" == "platform-tools" ]; then
            sdk_dir=$(dirname "$adb_dir")
        fi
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
}

adb_run() { # $@ - adb arguments
    if [ -n "$DEVICE_SERIAL" ]; then
        "$ADB" -s "$DEVICE_SERIAL" "$@"
    else
        "$ADB" "$@"
    fi
}

wait_for_device_boot() {
    local waited=0
    while [ "$waited" -lt "$BOOT_TIMEOUT_SECONDS" ]; do
        if [ "$(adb_run shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" == "1" ]; then
            return 0
        fi
        sleep 1
        waited=$((waited + 1))
    done
    return 1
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
            local booting_emulators
            booting_emulators=$("$ADB" devices | awk 'NR > 1 && $1 ~ /^emulator-/ { print $1 }')
            if [ "$(echo "$booting_emulators" | grep -c .)" -eq 1 ]; then
                DEVICE_SERIAL="$booting_emulators"
            else
                echo "No Android device or emulator is connected: start an emulator or connect a device with USB debugging enabled." >&2
                echo "An emulator is started with: \$ANDROID_HOME/emulator/emulator -avd <AVD> -gpu host -no-snapshot -no-audio -no-boot-anim" >&2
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
# Application packages discovery
# ---------------------------------------------------------------------------

APP_NAMES=()
APP_PATHS=()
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
# Installation
# ---------------------------------------------------------------------------

RESULT_NAMES=()
RESULT_STATES=()
RESULT_DETAILS=()

add_result() { # $1 - app name, $2 - state, $3 - details
    RESULT_NAMES[${#RESULT_NAMES[@]}]="$1"
    RESULT_STATES[${#RESULT_STATES[@]}]="$2"
    RESULT_DETAILS[${#RESULT_DETAILS[@]}]="$3"
}

install_application() { # $1 - app name, $2 - package path, $3 - package id
    local app_name="$1"
    local apk_path="$2"
    local package_id="$3"
    local install_output

    print_info "--- $app_name ($package_id)"
    print_verbose "Installing $apk_path"

    if [ "$REINSTALL" == true ]; then
        print_verbose "Uninstalling the previously installed $package_id."
        adb_run uninstall "$package_id" >/dev/null 2>&1
    fi

    if ! install_output=$(adb_run install -r -d "$apk_path" 2>&1); then
        # Every build tree generates a debug key store of its own, so a package which is already
        # installed from another build tree is signed with another key and can not be replaced:
        # it is uninstalled and the installation is repeated instead of failing.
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

    print_pass "  INSTALLED: $app_name"
    add_result "$app_name" "INSTALLED" ""
    return 0
}

# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

parse_command_line "$@"
init_colors
find_sdk_tools
discover_applications

if [ ${#APP_PATHS[@]} -eq 0 ]; then
    echo "No Methane application packages were found in $BUILD_DIR" >&2
    echo "Build the Android applications first, for example with:" >&2
    echo "  cmake --build --preset Ninja-And-Sim-VK-Debug" >&2
    exit 1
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

connect_device

print_header "Installing ${#APP_PATHS[@]} Methane applications on Android"
echo " * Build directory:  $BUILD_DIR"
echo " * Device:           $DEVICE_SERIAL - $DEVICE_NAME"
echo "============================================================================="

FAILED_COUNT=0
app_index=0
while [ $app_index -lt ${#APP_PATHS[@]} ]; do
    if ! install_application "${APP_NAMES[$app_index]}" "${APP_PATHS[$app_index]}" "${APP_PACKAGES[$app_index]}"; then
        FAILED_COUNT=$((FAILED_COUNT + 1))
    fi
    app_index=$((app_index + 1))
done

INSTALLED_COUNT=$((${#APP_PATHS[@]} - FAILED_COUNT))

print_header "Applications installation summary"
app_index=0
while [ $app_index -lt ${#RESULT_NAMES[@]} ]; do
    result_line=$(printf " %-40s %s" "${RESULT_NAMES[$app_index]}" "${RESULT_STATES[$app_index]}")
    if [ -n "${RESULT_DETAILS[$app_index]}" ]; then
        result_line="$result_line - ${RESULT_DETAILS[$app_index]}"
    fi
    case "${RESULT_STATES[$app_index]}" in
        INSTALLED) print_pass "$result_line" ;;
        *)         print_fail "$result_line" ;;
    esac
    app_index=$((app_index + 1))
done
echo "-----------------------------------------------------------------------------"
echo " Total: ${#APP_PATHS[@]}, installed: $INSTALLED_COUNT, failed: $FAILED_COUNT"
echo " Start the installed applications from the launcher of the device."
echo "============================================================================="

if [ $FAILED_COUNT -ne 0 ]; then
    exit 1
fi
exit 0
