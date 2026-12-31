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

cmake_minimum_required (VERSION 3.28)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/version.txt" RESYND_VERSION_RAW)
string(STRIP "${RESYND_VERSION_RAW}" RESYND_VERSION)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/version.txt")

project(
  ReSyndicated
  VERSION ${RESYND_VERSION}
  DESCRIPTION "ReSyndicated - a modernized game engine and full map/mission editor for the classic Bullfrog game, Syndicate."
  HOMEPAGE_URL "https://github.com/mork009/resyndicated/"
  LANGUAGES CXX)

if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20 CACHE STRING "The C++ standard to use")
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  message(STATUS "Setting build type to 'Debug' as none was specified.")
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Choose the type of build." FORCE)

  # Set the possible values of build type for cmake-gui, ccmake
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "RelWithDebInfo")
endif ()

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/version.h.in ${CMAKE_CURRENT_SOURCE_DIR}/game/version.h)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/version.h.in ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/rs-utils/version.h)

# Search the bundled libs directory when using MSVC.
if(WIN32)
    list(PREPEND CMAKE_PREFIX_PATH
        "${CMAKE_SOURCE_DIR}/extern/sdl3"
        "${CMAKE_SOURCE_DIR}/extern/SDL3_image")
endif()

#################################
# Compilation flags management
#################################

if (MSVC)
	# Add extra definitions just for MSVC.
	add_definitions (-D_CONSOLE -D_CRT_SECURE_NO_WARNINGS)
	add_compile_options(/utf-8 /EHsc)
	# Override default flags for release builds.
	set (CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} /O2 /Oi /Ot /GL")
	set (CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /O2 /Oi /Ot /GL")
	set (CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /LTCG")
endif ()

if(LINUX)
    # Build position independent executables, which not all distributions do by default
    include(CheckPIESupported)
    check_pie_supported()
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()

include(cmake/CompilerWarnings.cmake)

add_library(resynd_warnings INTERFACE)

set_project_warnings(resynd_warnings)

#################################
# Installation management
#################################

# RS_DATA_DIR controls the location of the ReSyndicated data
if (NOT RS_DATA_DIR)
    SET(RS_DATA_DIR "${CMAKE_INSTALL_PREFIX}")
endif (NOT RS_DATA_DIR)

#################################
# Specify the project's components
#################################

# Docs only available if this is the main app
find_package(Doxygen)
if(Doxygen_FOUND)
    add_subdirectory(docs)
else()
    message(STATUS "Doxygen not found, not building docs")
endif()

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    include(CTest)
    if(BUILD_TESTING)
        find_package(Catch2 3 REQUIRED)
        include(Catch)
    endif()
endif()

option(ENABLE_TRACY "Enable Tracy profiler instrumentation" OFF)

if(ENABLE_TRACY)
    find_package(Tracy REQUIRED)
    message(STATUS "Tracy profiler enabled")
endif()



# Build the sources in these subdirectory.
set(RESYND_DATA_SUBDIRS cursors lang ref resources)
add_subdirectory (data)
add_subdirectory (utils)
add_subdirectory (engine)
add_subdirectory (kernel)
add_subdirectory (game)
if(WIN32)
    add_subdirectory(editor)
elseif(APPLE)
    add_subdirectory(editor/macos editor)
endif()

#################################
# For all packaging instructions
# Only in Release mode
#################################
if((WIN32 OR LINUX) AND CMAKE_BUILD_TYPE STREQUAL "Release")
    include(Packing)
endif()
