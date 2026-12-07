######################
##### UNIT TESTS #####
######################

# Every cpp file under tests/. The framework and project code come from the sim_projects library,
# and test_main.cpp has the main() for the tests
file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

add_executable(unit_tests ${TEST_SOURCES})

target_include_directories(unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(unit_tests
  PRIVATE
    sim_projects
    sim_compile_options
    GTest::gtest
    GTest::gmock
    Eigen3::Eigen)

add_test(NAME unit_tests COMMAND unit_tests)
