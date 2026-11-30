# Unit tests of the data model and UI tests driven by NewGUI's test kit
# (headless platform). Labelled "capitalbe", which the test presets select,
# as NewGUI registers its own tests in the same build tree.

find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

file(GLOB testSources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_executable(capitalbe_tests ${testSources})
target_link_libraries(capitalbe_tests PRIVATE capitalbe_core ngui::testkit_main)
target_compile_features(capitalbe_tests PRIVATE cxx_std_23)
if(NOT MSVC)
    target_compile_options(capitalbe_tests PRIVATE -Wall -Wextra -Wno-multichar)
endif()
gtest_discover_tests(capitalbe_tests
    PROPERTIES LABELS capitalbe
    DISCOVERY_TIMEOUT 60)
