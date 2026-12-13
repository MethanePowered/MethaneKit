#!/bin/bash
# CI helper script to install Android cross-compilation build prerequisites.
# Android NDK and SDK are pre-installed on GitHub Actions runners and are located
# via the ANDROID_NDK_ROOT and ANDROID_HOME environment variables, so only the
# Ninja generator and the 7-Zip archiver are installed here.
set -e
sudo apt update
sudo apt install -y ninja-build p7zip-full
cmake --version
ninja --version
echo "ANDROID_NDK_ROOT: ${ANDROID_NDK_ROOT}"
echo "ANDROID_HOME: ${ANDROID_HOME}"
echo "Android SDK build-tools versions:"
ls -1 "${ANDROID_HOME}/build-tools" 2>/dev/null || echo "  not found, APK packaging will be disabled"
echo "Android SDK platforms:"
ls -1 "${ANDROID_HOME}/platforms" 2>/dev/null || echo "  not found, APK packaging will be disabled"
