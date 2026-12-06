######################
##### UNIT TESTS #####
######################

# Links all the cpp files in the tests/, sim_framework/, and projects/ directories. The root
# main.cpp is left out because test_main.cpp has the main() for the tests
file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${PROJECT_SOURCE_DIR}/sim_framework/**/*.cpp"
    "${PROJECT_SOURCE_DIR}/projects/**/*.cpp"
)

add_executable(unit_tests ${TEST_SOURCES})

target_include_directories(unit_tests
    PRIVATE
      ${PROJECT_SOURCE_DIR}
      ${CMAKE_CURRENT_SOURCE_DIR}
    SYSTEM
      ${PROJECT_SOURCE_DIR}/external/eigen
      ${PROJECT_SOURCE_DIR}/external/google_test/gmock/include
      ${PROJECT_SOURCE_DIR}/external/google_test/gtest/include
)

target_link_libraries(unit_tests
    PRIVATE
    ${PROJECT_SOURCE_DIR}/external/google_test/lib/libgtest.a
    ${PROJECT_SOURCE_DIR}/external/google_test/lib/libgmock.a
    yaml-cpp
    hdf5_cpp  
    hdf5) 

add_test(NAME unit_tests COMMAND unit_tests)