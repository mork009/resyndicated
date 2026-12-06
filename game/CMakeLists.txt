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

include_directories (${CMAKE_CURRENT_SOURCE_DIR})

find_package(SDL3 REQUIRED CONFIG)

set(GAME_CORE_SOURCES
	app.cpp
	core/gamesession.cpp
	core/gamecontroller.cpp
	menus/agentselectorrenderer.cpp
	menus/maprenderer.cpp
	menus/minimaprenderer.cpp
	menus/briefmenu.cpp
	menus/confmenu.cpp
	menus/debriefmenu.cpp
	menus/gameplaymenu.cpp
	menus/loadingmenu.cpp
	menus/loadsavemenu.cpp
	menus/mainmenu.cpp
	menus/mapmenu.cpp
	menus/gamemenufactory.cpp
	menus/researchmenu.cpp
	menus/selectmenu.cpp
	menus/squadselection.cpp
)

set(HEADERS
    version.h
	app.h
	core/gamesession.h
	core/gamecontroller.h
	menus/agentselectorrenderer.h
	menus/maprenderer.h
	menus/minimaprenderer.h
	menus/briefmenu.h
	menus/confmenu.h
	menus/debriefmenu.h
	menus/gameplaymenu.h
	menus/loadingmenu.h
	menus/loadsavemenu.h
	menus/mainmenu.h
	menus/mapmenu.h
	menus/gamemenufactory.h
	menus/gamemenuid.h
	menus/researchmenu.h
	menus/selectmenu.h
	menus/squadselection.h
)

source_group(Menus REGULAR_EXPRESSION menus/*)
source_group(Core REGULAR_EXPRESSION core/*)

add_library(rs_game_core STATIC ${GAME_CORE_SOURCES} ${HEADERS})
target_include_directories(rs_game_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(rs_game_core
	PUBLIC ReSyndicated::Utils ReSyndicated::Engine ReSyndicated::Kernel SDL3::SDL3
	PRIVATE resynd_warnings)

if(ENABLE_TRACY)
	target_link_libraries(rs_game_core PRIVATE Tracy::TracyClient)
	target_compile_definitions(rs_game_core PRIVATE TRACY_ENABLE)
endif()

add_executable(resynd_game WIN32 resynd.cpp)
if(APPLE)
    set_target_properties(resynd_game PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME ReSyndicated
        MACOSX_BUNDLE_BUNDLE_NAME ReSyndicated
        MACOSX_BUNDLE_GUI_IDENTIFIER org.resyndicated.game
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
    foreach(subdir IN LISTS RESYND_DATA_SUBDIRS)
        file(GLOB resources CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/data/${subdir}/*")
        set_source_files_properties(${resources} PROPERTIES
            MACOSX_PACKAGE_LOCATION "Resources/data/${subdir}")
        target_sources(resynd_game PRIVATE ${resources})
    endforeach()
elseif(WIN32)
    target_sources(resynd_game PRIVATE resynd.rc)
    set_source_files_properties(resynd.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/logo.ico")
endif()

target_link_libraries (resynd_game PRIVATE resynd_warnings rs_game_core)
add_dependencies (resynd_game bundle_resynd_data)

install (TARGETS resynd_game DESTINATION .)

if(BUILD_TESTING)
    add_subdirectory(test)
endif()