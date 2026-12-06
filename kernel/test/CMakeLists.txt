#
#  ReSyndicated - a modernized game engine and full map/mission editor for the
#  classic Bullfrog game, Syndicate. ReSyndicated is forked off the open source
#  project, FreeSynd.
#
#   Copyright (C) 2023-2026  Benoit Blancard <benblan@users.sourceforge.net>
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

add_library(rs_kernel_test_support STATIC
    testcase.cpp
    testcase.h)

target_include_directories(rs_kernel_test_support PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(rs_kernel_test_support PUBLIC
    TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    GAME_DATA_DIR="${CMAKE_SOURCE_DIR}/data")

target_link_libraries(rs_kernel_test_support PUBLIC
    ReSyndicated::Kernel
    ReSyndicated::Engine
    ReSyndicated::Utils)

add_executable(test-kernel
    mapobjecttest.cpp
    weaponholdertest.cpp
    weapontest.cpp
    squadtest.cpp
    vehicletest.cpp
    objectivedesctest.cpp
    pedtest.cpp
    pedactiontest.cpp
    missiontest.cpp
    timetest.cpp
    ipatest.cpp
    maptest.cpp
    triadtest.cpp
    aitacticstest.cpp)

target_link_libraries(test-kernel PRIVATE Catch2::Catch2WithMain rs_kernel_test_support)
add_dependencies(test-kernel bundle_resynd_data)

if (MSVC)
    target_compile_options(test-kernel PRIVATE /EHsc)
endif ()

# catch_discover_tests(test-kernel)
add_test(test-kernel test-kernel)
set_tests_properties(test-kernel PROPERTIES TIMEOUT 120)