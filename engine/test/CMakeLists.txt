#
#  ReSyndicated - a modernized game engine and full map/mission editor for the
#  classic Bullfrog game, Syndicate. ReSyndicated is forked off the open source
#  project, FreeSynd.
#
#   Copyright (C) 2023-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

add_executable(test-engine
    testcase.cpp
    animationplayertest.cpp)

target_link_libraries(test-engine PRIVATE Catch2::Catch2WithMain ReSyndicated::Utils ReSyndicated::Engine)

if(LINUX)
    # Tests a private header of the SDL backend
    target_sources(test-engine PRIVATE linuxmenutest.cpp)
    target_include_directories(test-engine PRIVATE ${ReSyndicated_SOURCE_DIR}/engine/src)
    target_link_libraries(test-engine PRIVATE ReSyndicated::Engine::Sdl)
endif()

# catch_discover_tests(test-kernel)
add_test(test-engine test-engine)