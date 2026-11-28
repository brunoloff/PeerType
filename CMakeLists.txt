cmake_minimum_required(VERSION 3.25)
# The release version lives in VERSION alone.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" peertype_version LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
project(PeerType VERSION ${peertype_version} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# One shared Ninja pool for compiling and linking keeps builds from saturating the host, unless
# CMAKE_BUILD_PARALLEL_LEVEL asks for more.
set(peertype_heavy_jobs 1)
if(DEFINED ENV{CMAKE_BUILD_PARALLEL_LEVEL})
    set(peertype_heavy_jobs "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}")
endif()
set_property(GLOBAL APPEND PROPERTY JOB_POOLS peertype_heavy=${peertype_heavy_jobs})
set(CMAKE_JOB_POOL_COMPILE peertype_heavy)
set(CMAKE_JOB_POOL_LINK peertype_heavy)

option(PEERTYPE_BUILD_DEPENDENCIES "Download and build only the dependencies; see deps/" OFF)
if(PEERTYPE_BUILD_DEPENDENCIES)
    add_subdirectory(deps)
    return()
endif()

include(CTest)
include(GNUInstallDirs)

option(PEERTYPE_WERROR "Treat compiler warnings as errors in PeerType targets" ON)
set(peertype_warning_flags -Wall -Wextra -Wpedantic)
if(PEERTYPE_WERROR)
    list(APPEND peertype_warning_flags -Werror)
endif()

include(cmake/P2pdcSource.cmake)
# Build only the p2pdc library here; its own tests and tools belong to its repository.
set(peertype_build_testing ${BUILD_TESTING})
set(BUILD_TESTING OFF)
add_subdirectory("${p2pdc_SOURCE_DIR}" p2pdc EXCLUDE_FROM_ALL)
set(BUILD_TESTING ${peertype_build_testing})

# Yrs (the Rust port of Yjs) through its C interface holds a live session's text. The header
# and library must come from the same Yrs build; see deps/.
find_path(PEERTYPE_YRS_INCLUDE_DIR libyrs.h)
find_library(PEERTYPE_YRS_LIBRARY NAMES yrs)
if(NOT PEERTYPE_YRS_INCLUDE_DIR OR NOT PEERTYPE_YRS_LIBRARY)
    message(FATAL_ERROR "Yrs not found. Build the dependencies as in docs/BUILDING.md, or set "
        "PEERTYPE_YRS_INCLUDE_DIR and PEERTYPE_YRS_LIBRARY.")
endif()
add_library(peertype_yrs UNKNOWN IMPORTED)
set_target_properties(peertype_yrs PROPERTIES
    IMPORTED_LOCATION "${PEERTYPE_YRS_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${PEERTYPE_YRS_INCLUDE_DIR}")

include(cmake/TypstEngine.cmake)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.5)

add_subdirectory(src)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
