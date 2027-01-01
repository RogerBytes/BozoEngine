# The ports' build scripts (cmake/build_python.cmake), configured alone: BOZO_BUILD_PYTHON_EXE as chosen, and a script
# run as a build step by bozo_add_build_script (tests/CMakeLists.txt builds it).
cmake_minimum_required(VERSION 3.20)
project(bozo_build_python_test NONE)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/build_python.cmake)
message(STATUS "chosen: ${BOZO_BUILD_PYTHON_EXE}")
bozo_add_build_script(
  OUTPUT "${CMAKE_BINARY_DIR}/out dir/made.txt"
  SCRIPT ${CMAKE_CURRENT_LIST_DIR}/write.py
  ARGS "${CMAKE_BINARY_DIR}/out dir/made.txt" "an argument with spaces"
  COMMENT "Writing made.txt")
add_custom_target(made ALL DEPENDS "${CMAKE_BINARY_DIR}/out dir/made.txt")
