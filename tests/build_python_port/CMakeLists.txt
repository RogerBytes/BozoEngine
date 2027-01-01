# A port's view (tests/CMakeLists.txt: build_python_port*): BozoEngine's PyPy becomes the port's own Python 3 when nobody
# chose one; a choice of the user's or the port's (Python3_EXECUTABLE as a cache entry or a normal variable set before
# add_subdirectory(BozoEngine), Python3_ROOT_DIR, Python3_FIND_IMPLEMENTATIONS) is kept, as SC3's packs and scripts find
# it after add_subdirectory(BozoEngine).
cmake_minimum_required(VERSION 3.20)
project(bozo_build_python_port_test NONE)
if(BOZO_TEST_PORT_SETS)
  set(Python3_EXECUTABLE "${BOZO_TEST_PORT_SETS}") # the port's own choice, a normal variable
endif()
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../build_python engine)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
message(STATUS "port python: ${Python3_EXECUTABLE}")
