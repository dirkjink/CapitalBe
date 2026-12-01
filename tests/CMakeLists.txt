# Unit and UI tests of the data model with NewGUI's test kit (headless
# platform), and the fuzz targets in regression mode. Labelled "capitalbe",
# which the test presets select, as NewGUI registers its own tests in the same
# build tree.

find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

# Fuzz targets (docs/newgui-port.md, section "Fuzzing"): one
# fuzz/<Name>Fuzz.cpp per target. The file name is the convention the Fuzz
# workflow relies on as well, so there is no list to keep in sync.
file(GLOB fuzzTargetSources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/fuzz/*Fuzz.cpp")

file(GLOB testSources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_executable(capitalbe_tests ${testSources} fuzz/FuzzRegressionTest.cpp ${fuzzTargetSources})
target_link_libraries(capitalbe_tests PRIVATE capitalbe_core ngui::testkit_main)
target_compile_features(capitalbe_tests PRIVATE cxx_std_23)
target_compile_definitions(capitalbe_tests PRIVATE
    CAPITALBE_FUZZ_CORPUS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fuzz/corpus")
if(NOT MSVC)
    target_compile_options(capitalbe_tests PRIVATE -Wall -Wextra -Wno-multichar)
endif()
gtest_discover_tests(capitalbe_tests
    PROPERTIES LABELS capitalbe
    DISCOVERY_TIMEOUT 60)

# libFuzzer executables, one per target: capitalbe_fuzz_<Name>. The list goes
# to fuzz-targets.txt in the build directory.
if(CAPITALBE_FUZZING)
    set(fuzzTargetNames)
    foreach(source IN LISTS fuzzTargetSources)
        get_filename_component(name "${source}" NAME_WE)
        string(REGEX REPLACE "Fuzz$" "" name "${name}")
        add_executable(capitalbe_fuzz_${name} "${source}" fuzz/LibFuzzerMain.cpp)
        target_link_libraries(capitalbe_fuzz_${name} PRIVATE capitalbe_core)
        target_compile_features(capitalbe_fuzz_${name} PRIVATE cxx_std_23)
        target_compile_options(capitalbe_fuzz_${name} PRIVATE -Wall -Wextra -Wno-multichar
            ${CAPITALBE_SANITIZERS})
        if(CAPITALBE_WARNINGS_AS_ERRORS)
            target_compile_options(capitalbe_fuzz_${name} PRIVATE -Werror)
        endif()
        target_link_options(capitalbe_fuzz_${name} PRIVATE -fsanitize=fuzzer ${CAPITALBE_SANITIZERS})
        list(APPEND fuzzTargetNames ${name})
    endforeach()
    list(JOIN fuzzTargetNames "\n" fuzzTargetList)
    file(WRITE "${PROJECT_BINARY_DIR}/fuzz-targets.txt" "${fuzzTargetList}")
endif()
