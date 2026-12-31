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

BUILD_TYPE="${1:-debug}"
BUILD_TYPE="${BUILD_TYPE,,}"
FILTER="${2:-}"

if [[ "${BUILD_TYPE}" != "debug" && "${BUILD_TYPE}" != "release" ]]; then
    echo "Usage: ./test.sh [debug|release] [kernel-test-filter]" >&2
    exit 1
fi

OS="$(uname -s)"
case "${OS}" in
    Linux)
        BUILD_DIR="build/linux-${BUILD_TYPE}"
        ;;
    Darwin)
        BUILD_DIR="build/macos-${BUILD_TYPE}"
        ;;
    *)
        echo "[ERROR] Unsupported platform '${OS}'. Use test.bat on Windows." >&2
        exit 1
        ;;
esac

echo "========================================================"
echo "Running ReSyndicated Tests [${BUILD_TYPE}]"
echo "========================================================"

./build.sh "${BUILD_TYPE}"

if [[ -n "${FILTER}" ]]; then
    echo "Running specific test filter: ${FILTER}"
    "${BUILD_DIR}/kernel/test/test-kernel" "${FILTER}"
else
    ctest --test-dir "${BUILD_DIR}" --output-on-failure --timeout 120
fi
