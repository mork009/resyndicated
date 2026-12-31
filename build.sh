#!/usr/bin/env bash
#
#  ReSyndicated - a modernized game engine and full map/mission editor for the
#  classic Bullfrog game, Syndicate. ReSyndicated is forked off the open source
#  project, FreeSynd.
#
#   Copyright (C) 2026  mork009 <mork009resynd@gmail.com>
#
#   This program is free software: you can redistribute it and/or
#  modify it under the terms of the GNU General Public License as
#  published by the Free Software Foundation, either version 3 of the
#  License, or (at your option) any later version.
#
#   This program is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
#  See the GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#  along with this program. If not, see <https://www.gnu.org/licenses/>.
#

set -euo pipefail

ARG1="${1:-}"
ARG2="${2:-}"
BUILD_TYPE="debug"
DO_CONFIGURE=0
DO_PACKAGE=0
CONFIGURE_ONLY=0

case "${ARG1,,}" in
    package)
        BUILD_TYPE="release"
        DO_PACKAGE=1
        ;;
    release)
        BUILD_TYPE="release"
        ;;
    debug)
        BUILD_TYPE="debug"
        ;;
    configure|--configure)
        DO_CONFIGURE=1
        CONFIGURE_ONLY=1
        ;;
    "")
        ;;
    *)
        echo "Usage: ./build.sh [debug|release|package] [--configure]" >&2
        echo "       ./build.sh configure [debug|release|package]" >&2
        exit 1
        ;;
esac

case "${ARG2,,}" in
    package)
        BUILD_TYPE="release"
        DO_PACKAGE=1
        CONFIGURE_ONLY=0
        ;;
    release)
        BUILD_TYPE="release"
        ;;
    debug)
        BUILD_TYPE="debug"
        ;;
    configure|--configure)
        DO_CONFIGURE=1
        ;;
    "")
        ;;
    *)
        echo "Usage: ./build.sh [debug|release|package] [--configure]" >&2
        echo "       ./build.sh configure [debug|release|package]" >&2
        exit 1
        ;;
esac

OS="$(uname -s)"
case "${OS}" in
    Linux)
        if [[ "${BUILD_TYPE}" == "release" ]]; then
            PRESET="linux-release"
            BUILD_DIR="build/linux-release"
        else
            PRESET="linux-debug"
            BUILD_DIR="build/linux-debug"
        fi

        echo "========================================================"
        echo "Building ReSyndicated [${BUILD_TYPE}] with preset [${PRESET}]"
        echo "========================================================"

        if [[ "${DO_CONFIGURE}" -eq 1 || ! -f "${BUILD_DIR}/build.ninja" ]]; then
            cmake --preset "${PRESET}"
            if [[ "${CONFIGURE_ONLY}" -eq 1 ]]; then
                exit 0
            fi
        fi

        cmake --build --preset "${PRESET}"

        if [[ "${DO_PACKAGE}" -eq 1 ]]; then
            echo "========================================================"
            echo "Packaging ReSyndicated Linux Release Archive"
            echo "========================================================"
            cmake --build --preset "${PRESET}" --target package
        fi
        ;;

    Darwin)
        if [[ "${BUILD_TYPE}" == "release" ]]; then
            CMAKE_BUILD_TYPE="Release"
            BUILD_DIR="build/macos-release"
        else
            CMAKE_BUILD_TYPE="Debug"
            BUILD_DIR="build/macos-debug"
        fi

        echo "========================================================"
        echo "Building ReSyndicated [${BUILD_TYPE}] for macOS (${BUILD_DIR})"
        echo "========================================================"

        if [[ "${DO_CONFIGURE}" -eq 1 || ! -f "${BUILD_DIR}/build.ninja" ]]; then
            cmake -S . -B "${BUILD_DIR}" -G Ninja -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
            if [[ "${CONFIGURE_ONLY}" -eq 1 ]]; then
                exit 0
            fi
        fi

        cmake --build "${BUILD_DIR}"

        if [[ "${DO_PACKAGE}" -eq 1 ]]; then
            echo "========================================================"
            echo "macOS app bundle built at: ${BUILD_DIR}/game/ReSyndicated.app"
            echo "Note: standalone dylibbundler ZIP packaging is handled in .github/workflows/release.yml."
            echo "========================================================"
        fi
        ;;

    *)
        echo "[ERROR] Unsupported platform '${OS}'. Use build.bat on Windows." >&2
        exit 1
        ;;
esac
