# Downloads and builds what PeerType links, at pinned versions, into CMAKE_INSTALL_PREFIX:
# p2p-discovery-connect's dependencies and Yrs. Qt and Rust come from tools/setup.sh; the Typst
# crate (engine/) is built with the app itself. Use the "deps" preset.
cmake_minimum_required(VERSION 3.25)
project(peertype_dependencies LANGUAGES C CXX)

include(ExternalProject)
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/P2pdcSource.cmake")

set(prefix "${CMAKE_INSTALL_PREFIX}")
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    message(FATAL_ERROR "Set CMAKE_INSTALL_PREFIX to the folder that receives the dependencies")
endif()
set(rust_environment ${CMAKE_COMMAND} -E env RUSTUP_TOOLCHAIN=1.96.1)

ExternalProject_Add(p2pdc_dependencies
    SOURCE_DIR "${p2pdc_SOURCE_DIR}"
    CMAKE_ARGS -DP2PDC_BUILD_DEPENDENCIES=ON -DCMAKE_BUILD_TYPE=Release
        -DCMAKE_INSTALL_PREFIX=${prefix}
    INSTALL_COMMAND "")

# Linux records a library by its SONAME, which Yrs leaves out; without one, programs would
# record the library's path in this build tree instead.
set(yrs_command build)
set(yrs_soname)
if(NOT APPLE)
    set(yrs_command rustc)
    set(yrs_soname --crate-type cdylib -- -C link-arg=-Wl,-soname,libyrs.so)
endif()
set(yrs_library <BINARY_DIR>/release/${CMAKE_SHARED_LIBRARY_PREFIX}yrs${CMAKE_SHARED_LIBRARY_SUFFIX})
set(yrs_finish)
if(APPLE) # macOS finds a library by the name recorded inside it
    set(yrs_finish COMMAND install_name_tool -id ${prefix}/lib/libyrs.dylib ${prefix}/lib/libyrs.dylib)
endif()

ExternalProject_Add(yrs
    GIT_REPOSITORY https://github.com/y-crdt/y-crdt.git
    GIT_TAG 23b7f5693bbf9e7d26340c521ee8647f79bdfba2 # v0.28.0
    UPDATE_DISCONNECTED TRUE
    CONFIGURE_COMMAND ""
    BUILD_COMMAND ${rust_environment} CARGO_TARGET_DIR=<BINARY_DIR>
        cargo ${yrs_command} --manifest-path <SOURCE_DIR>/Cargo.toml --package yffi --locked --release
        ${yrs_soname}
    INSTALL_COMMAND ${CMAKE_COMMAND} -E make_directory ${prefix}/include ${prefix}/lib
        COMMAND ${CMAKE_COMMAND} -E copy <SOURCE_DIR>/tests-ffi/include/libyrs.h ${prefix}/include
        COMMAND ${CMAKE_COMMAND} -E copy ${yrs_library} ${prefix}/lib
        ${yrs_finish})
