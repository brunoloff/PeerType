find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(peertype_doc_tests yrs_codec_test.cpp project_doc_test.cpp attribution_test.cpp)
target_link_libraries(peertype_doc_tests PRIVATE peertype_doc GTest::gtest_main)
target_compile_options(peertype_doc_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
gtest_discover_tests(peertype_doc_tests)

add_executable(peertype_git_tests git_test.cpp)
target_link_libraries(peertype_git_tests PRIVATE peertype_git GTest::gtest_main)
target_compile_options(peertype_git_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
gtest_discover_tests(peertype_git_tests)

find_package(Qt6 REQUIRED COMPONENTS Test)
add_executable(peertype_typst_tests typst_world_test.cpp inspect_test.cpp)
target_link_libraries(peertype_typst_tests PRIVATE peertype_typst Qt6::Test GTest::gtest)
target_compile_options(peertype_typst_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
gtest_discover_tests(peertype_typst_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(peertype_project_tests project_test.cpp)
target_link_libraries(peertype_project_tests PRIVATE peertype_project Qt6::Test GTest::gtest)
target_compile_options(peertype_project_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
gtest_discover_tests(peertype_project_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# The session test runs its own DHT node, so it uses OpenDHT (and msgpack, header-only) directly.
find_library(PEERTYPE_OPENDHT_LIBRARY NAMES opendht REQUIRED)
find_path(PEERTYPE_MSGPACK_INCLUDE_DIR msgpack.hpp REQUIRED)
add_executable(peertype_session_tests session_test.cpp)
# msgpack (header-only) without Boost, which it otherwise needs for its byte-order checks.
target_compile_definitions(peertype_session_tests PRIVATE MSGPACK_NO_BOOST)
target_include_directories(peertype_session_tests SYSTEM PRIVATE "${SODIUM_INCLUDE_DIR}"
    "${PEERTYPE_MSGPACK_INCLUDE_DIR}")
target_link_libraries(peertype_session_tests PRIVATE peertype_session Qt6::Test GTest::gtest
    "${SODIUM_LIBRARY}" "${PEERTYPE_OPENDHT_LIBRARY}")
target_compile_options(peertype_session_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
gtest_discover_tests(peertype_session_tests PROPERTIES TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(peertype_publish_tests publish_test.cpp commit_diff_test.cpp)
target_link_libraries(peertype_publish_tests PRIVATE peertype_project GTest::gtest_main)
target_compile_options(peertype_publish_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
gtest_discover_tests(peertype_publish_tests)

add_executable(peertype_text_tests text_test.cpp authorship_test.cpp labels_test.cpp file_tree_test.cpp)
target_link_libraries(peertype_text_tests PRIVATE peertype_project GTest::gtest_main)
target_compile_options(peertype_text_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
gtest_discover_tests(peertype_text_tests)

add_executable(peertype_update_tests release_test.cpp)
target_link_libraries(peertype_update_tests PRIVATE peertype_update GTest::gtest_main)
target_compile_options(peertype_update_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
gtest_discover_tests(peertype_update_tests)

add_executable(peertype_ui_tests page_images_test.cpp page_carets_test.cpp typst_highlighter_test.cpp updater_test.cpp)
target_link_libraries(peertype_ui_tests PRIVATE peertype_ui Qt6::Test GTest::gtest)
target_compile_options(peertype_ui_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
gtest_discover_tests(peertype_ui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# QML components that stand alone, tested with Qt's qmltestrunner.
find_program(PEERTYPE_QMLTESTRUNNER qmltestrunner HINTS "${QT6_INSTALL_PREFIX}/bin" REQUIRED)
add_test(NAME qml_tests COMMAND "${PEERTYPE_QMLTESTRUNNER}" -input "${CMAKE_CURRENT_SOURCE_DIR}/qml")
set_tests_properties(qml_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# The whole app under Qt Quick Test (tests/app): the real main window against projects made for
# each test, driven by keys and clicks.
find_package(Qt6 REQUIRED COMPONENTS QuickTest)
add_executable(peertype_app_tests app/app_test_main.cpp app/app_fixture.cpp app/app_fixture.hpp)
target_link_libraries(peertype_app_tests PRIVATE peertype_ui peertype_uiplugin peertype_session
    Qt6::QuickTest Qt6::Quick Qt6::QuickControls2)
target_compile_definitions(peertype_app_tests PRIVATE
    QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app"
    PEERTYPE_APP_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/app/data")
target_compile_options(peertype_app_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)
add_test(NAME app_tests COMMAND peertype_app_tests)
set_tests_properties(app_tests PROPERTIES TIMEOUT 900
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=")

# The app itself, started as a user would, in screenshot mode (tests/screenshot_test.cmake).
add_test(NAME app_screenshot COMMAND "${CMAKE_COMMAND}" -DAPP=$<TARGET_FILE:peertype>
    -DWORK=${CMAKE_CURRENT_BINARY_DIR}/screenshot_work -P "${CMAKE_CURRENT_SOURCE_DIR}/screenshot_test.cmake")
set_tests_properties(app_screenshot PROPERTIES TIMEOUT 90)
