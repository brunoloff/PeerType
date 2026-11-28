# The session's text in Yrs, and attributing it to authors (docs/design.md).
add_library(peertype_doc STATIC doc/yrs_codec.cpp doc/project_doc.cpp doc/project_doc_meta.cpp
    doc/attribution.cpp)
target_include_directories(peertype_doc PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(peertype_doc PUBLIC Qt6::Core PRIVATE peertype_yrs)
target_compile_options(peertype_doc PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)

# Reading texts: line diffs, conflict blocks, outlines and search.
add_library(peertype_text STATIC text/line_diff.cpp text/conflicts.cpp text/outline.cpp
    text/bibtex.cpp text/labels.cpp)
target_include_directories(peertype_text PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(peertype_text PUBLIC Qt6::Core)
target_compile_options(peertype_text PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)

# git through its plumbing commands (docs/design.md, "Committing").
add_library(peertype_git STATIC git/git.cpp git/git_objects.cpp git/git_history.cpp)
target_include_directories(peertype_git PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(peertype_git PUBLIC Qt6::Core)
target_compile_options(peertype_git PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)

# The Typst engine (engine/, Rust) for C++, and compiling on a thread of its own.
add_library(peertype_typst STATIC typst/typst_world.cpp typst/compiler.cpp typst/formatting.cpp
    typst/inspect.cpp)
target_include_directories(peertype_typst PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(peertype_typst PUBLIC Qt6::Core Qt6::Gui PRIVATE peertype_typst_engine)
target_compile_options(peertype_typst PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)

# An open project: its folder, document and compiler.
add_library(peertype_project STATIC project/folder_files.cpp project/project.cpp project/project_disk.cpp
    project/publish.cpp project/authorship.cpp project/history.cpp project/commit_diff.cpp project/file_tree.cpp project/settings_store.cpp
    project/project_authors.cpp)
target_include_directories(peertype_project PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(peertype_project PUBLIC peertype_doc peertype_git peertype_typst peertype_text Qt6::Core)
target_compile_options(peertype_project PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)

# Live sessions over p2pdc: this device's identity, peers and the scribe.
# Updating the AppImage from the project's GitHub releases.
add_library(peertype_update STATIC update/release.cpp)
target_include_directories(peertype_update PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(peertype_update PUBLIC Qt6::Core)
target_compile_options(peertype_update PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)

add_library(peertype_session STATIC session/identity.cpp session/mesh.cpp session/mesh_config.cpp
    session/mesh_discovery.cpp session/mesh_parts.cpp session/messages.cpp
    session/live_session.cpp session/live_session_view.cpp session/session_codes.cpp
    session/scribe.cpp session/scribe_commits.cpp session/scribe_merge.cpp
    session/scribe_status.cpp)
target_include_directories(peertype_session PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(peertype_session SYSTEM PRIVATE "${SODIUM_INCLUDE_DIR}")
target_link_libraries(peertype_session PUBLIC peertype_project p2pdc::p2pdc Qt6::Core Qt6::Qml
    PRIVATE "${SODIUM_LIBRARY}")
target_compile_options(peertype_session PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)

add_subdirectory(ui)

qt_add_executable(peertype app/main.cpp)
target_link_libraries(peertype PRIVATE peertype_ui peertype_uiplugin peertype_session Qt6::Gui
    Qt6::Quick Qt6::QuickControls2)
target_compile_options(peertype PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
set_target_properties(peertype PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
target_compile_definitions(peertype PRIVATE PEERTYPE_VERSION="${PROJECT_VERSION}")
install(TARGETS peertype RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES "${CMAKE_SOURCE_DIR}/deploy/linux/io.github.brunoloff.PeerType.desktop"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
# The app's icon in the sizes desktops ask for (deploy/icons: peertype.svg, and
# peertype-small.svg simplified for 16 to 32 px): built in for the window, and installed in the
# hicolor theme under the app's id, which the desktop file and the window name.
set(peertype_icon_sizes 16 22 24 32 48 64 128 256 512)
set(peertype_icon_files "${CMAKE_SOURCE_DIR}/deploy/icons/peertype.svg")
foreach(size IN LISTS peertype_icon_sizes)
    list(APPEND peertype_icon_files "${CMAKE_SOURCE_DIR}/deploy/icons/peertype-${size}.png")
    install(FILES "${CMAKE_SOURCE_DIR}/deploy/icons/peertype-${size}.png"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
        RENAME io.github.brunoloff.PeerType.png)
endforeach()
install(FILES "${CMAKE_SOURCE_DIR}/deploy/icons/peertype.svg"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME io.github.brunoloff.PeerType.svg)
qt_add_resources(peertype "peertype_icons" PREFIX "/icons" BASE "${CMAKE_SOURCE_DIR}/deploy/icons"
    FILES ${peertype_icon_files})
