# A port's view (tests/CMakeLists.txt: build_python_port): BozoEngine's PyPy becomes the port's own Python 3, even one
# the port named (-DPython3_EXECUTABLE), as SC3's packs and scripts find it after add_subdirectory(BozoEngine).
cmake_minimum_required(VERSION 3.20)
project(bozo_build_python_port_test NONE)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../build_python engine)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
message(STATUS "port python: ${Python3_EXECUTABLE}")
