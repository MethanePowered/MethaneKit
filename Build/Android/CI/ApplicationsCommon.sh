# Common functionality of the Methane Android application scripts, shared by InstallApplications.sh
# and RunApplicationsTest.sh of this directory: the Android SDK tools and device discovery, the
# search of the application packages in a build directory and their installation.
#
# This file is sourced by those scripts and is not executable by itself. A script sourcing it:
#   - sources it before its own default settings, so that it can override the defaults below;
#   - calls parse_common_option() from its own command line parsing for the options it does not
#     handle itself, and validate_common_arguments() when the parsing is over;
#   - defines print_usage(), which parse_common_option() calls for "--help";
#   - defines start_emulator(), when it sets START_EMULATOR to true, which connect_device() calls
#     when no device is connected (RunApplicationsTest.sh does, InstallApplications.sh does not).

# ---------------------------------------------------------------------------
# Default settings, which a sourcing script can override
# ---------------------------------------------------------------------------

BUILD_DIR=""
CONFIG_NAME=""
DEVICE_SERIAL=""
BOOT_TIMEOUT_SECONDS=300
LIST_ONLY=false
REINSTALL=false
START_EMULATOR=false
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

# ---------------------------------------------------------------------------
# Command line
# ---------------------------------------------------------------------------

# Handles the options which every application script takes, so that all of them take the same
# build directory, the same configuration and the same application filters. The number of the
# arguments it consumed is returned in PARSED_OPTION_ARGS, 1 for a flag and 2 for an option with
# a value, and 1 is returned when the option is not one of these, which the sourcing script
# reports as an unknown option.
parse_common_option() { # $1 - option, $2 - its value, if any
    PARSED_OPTION_ARGS=2
    case "$1" in
        -c|--config)   CONFIG_NAME="$2" ;;
        -s|--serial)   DEVICE_SERIAL="$2" ;;
        -i|--include)  INCLUDE_PATTERNS[${#INCLUDE_PATTERNS[@]}]="$2" ;;
        -x|--exclude)  EXCLUDE_PATTERNS[${#EXCLUDE_PATTERNS[@]}]="$2" ;;
        --boot-timeout) BOOT_TIMEOUT_SECONDS="$2" ;;
        --color)       USE_COLOR="$2" ;;
        *)
            PARSED_OPTION_ARGS=1
            case "$1" in
                -l|--list)     LIST_ONLY=true ;;
                -v|--verbose)  VERBOSE=true ;;
                -h|--help)     print_usage; exit 0 ;;
                *)             return 1 ;;
            esac
            ;;
    esac
    return 0
}

# Verifies the arguments taken by parse_common_option() and makes the build directory absolute,
# so that the package paths printed by the script do not depend on the current directory
validate_common_arguments() {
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
# Installation and results
# ---------------------------------------------------------------------------

RESULT_NAMES=()
RESULT_STATES=()
RESULT_DETAILS=()

add_result() { # $1 - app name, $2 - state, $3 - details
    RESULT_NAMES[${#RESULT_NAMES[@]}]="$1"
    RESULT_STATES[${#RESULT_STATES[@]}]="$2"
    RESULT_DETAILS[${#RESULT_DETAILS[@]}]="$3"
}

# Installs one application package, recording a failure in the results and returning 1 when it
# can not be installed. The package is replaced, so that it can be installed again from a
# previous run, and is uninstalled first when REINSTALL is set to true.
install_application_package() { # $1 - app name, $2 - package path, $3 - package id
    local app_name="$1"
    local apk_path="$2"
    local package_id="$3"
    local install_output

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
    return 0
}

print_applications_list() {
    print_header "Found ${#APP_PATHS[@]} Methane application packages in $BUILD_DIR"
    local app_index=0
    while [ $app_index -lt ${#APP_PATHS[@]} ]; do
        echo " - ${APP_NAMES[$app_index]} (${APP_PACKAGES[$app_index]}): ${APP_PATHS[$app_index]}"
        app_index=$((app_index + 1))
    done
}

print_results_summary() {
    local app_index=0
    local result_line
    while [ $app_index -lt ${#RESULT_NAMES[@]} ]; do
        result_line=$(printf " %-40s %s" "${RESULT_NAMES[$app_index]}" "${RESULT_STATES[$app_index]}")
        if [ -n "${RESULT_DETAILS[$app_index]}" ]; then
            result_line="$result_line - ${RESULT_DETAILS[$app_index]}"
        fi
        case "${RESULT_STATES[$app_index]}" in
            PASSED|INSTALLED) print_pass "$result_line" ;;
            WARNING|SKIPPED)  print_warn "$result_line" ;;
            *)                print_fail "$result_line" ;;
        esac
        app_index=$((app_index + 1))
    done
}
