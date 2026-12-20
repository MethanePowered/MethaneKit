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
#
# The package discovery, the device connection and the installation itself are shared with that
# script, see ApplicationsCommon.sh of this directory.

set -o pipefail

SCRIPT_NAME=$(basename "$0")
SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)

# shellcheck source=ApplicationsCommon.sh
source "$SCRIPT_DIR/ApplicationsCommon.sh"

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
            -r|--reinstall) REINSTALL=true ;;
            -*)
                if parse_common_option "$@"; then
                    shift $((PARSED_OPTION_ARGS - 1))
                else
                    echo "Unknown option: $1" >&2
                    echo "Run '$SCRIPT_NAME --help' for usage." >&2
                    exit 2
                fi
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

    validate_common_arguments
}

install_application() { # $1 - app name, $2 - package path, $3 - package id
    local app_name="$1"

    print_info "--- $app_name ($3)"
    if ! install_application_package "$@"; then
        return 1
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
    print_applications_list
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
print_results_summary
echo "-----------------------------------------------------------------------------"
echo " Total: ${#APP_PATHS[@]}, installed: $INSTALLED_COUNT, failed: $FAILED_COUNT"
echo " Start the installed applications from the launcher of the device."
echo "============================================================================="

if [ $FAILED_COUNT -ne 0 ]; then
    exit 1
fi
exit 0
