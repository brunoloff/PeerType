# Builds the Typst engine (engine/, a Rust crate) as a static library with Cargo, as part of the
# build, and offers it as the target peertype_typst_engine. Cargo decides itself what to rebuild.
set(peertype_engine_dir "${CMAKE_CURRENT_SOURCE_DIR}/engine")
# One Cargo target folder for every build folder: the engine is large to build.
set(peertype_engine_target_dir "${peertype_engine_dir}/target")
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(peertype_engine_profile debug)
    set(peertype_engine_profile_flag)
else()
    set(peertype_engine_profile release)
    set(peertype_engine_profile_flag --release)
endif()
set(peertype_engine_library
    "${peertype_engine_target_dir}/${peertype_engine_profile}/${CMAKE_STATIC_LIBRARY_PREFIX}peertype_typst${CMAKE_STATIC_LIBRARY_SUFFIX}")

find_program(PEERTYPE_CARGO cargo REQUIRED)
add_custom_target(peertype_typst_cargo
    COMMAND ${CMAKE_COMMAND} -E env RUSTUP_TOOLCHAIN=1.96.1 CARGO_TARGET_DIR=${peertype_engine_target_dir}
        ${PEERTYPE_CARGO} build --locked --manifest-path ${peertype_engine_dir}/Cargo.toml
        --lib ${peertype_engine_profile_flag}
    BYPRODUCTS "${peertype_engine_library}"
    WORKING_DIRECTORY "${peertype_engine_dir}"
    USES_TERMINAL
    COMMENT "Building the Typst engine with Cargo")

add_library(peertype_typst_engine STATIC IMPORTED GLOBAL)
set_target_properties(peertype_typst_engine PROPERTIES
    IMPORTED_LOCATION "${peertype_engine_library}"
    INTERFACE_INCLUDE_DIRECTORIES "${peertype_engine_dir}/include")
# What Rust's standard library and the engine's dependencies need from the system, as
# `cargo rustc --crate-type staticlib -- --print native-static-libs` lists it: OpenSSL for
# package downloads (native-tls), and on Linux -lgcc_s -lutil -lrt -lpthread -lm -ldl -lc.
find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
set_property(TARGET peertype_typst_engine APPEND PROPERTY INTERFACE_LINK_LIBRARIES
    OpenSSL::SSL OpenSSL::Crypto Threads::Threads ${CMAKE_DL_LIBS})
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Unwinding (panics are caught at the C interface), and glibc's split-out libraries.
    set_property(TARGET peertype_typst_engine APPEND PROPERTY INTERFACE_LINK_LIBRARIES
        gcc_s util rt m)
endif()
add_dependencies(peertype_typst_engine peertype_typst_cargo)
