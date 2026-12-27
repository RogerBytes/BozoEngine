# bozo-fastcode: the C++ bozo-recomp generated, to an object file, in seconds (docs/fast-code.md).
add_executable(bozo-fastcode main.cpp object.cpp pieces.cpp translate.cpp)
target_link_libraries(bozo-fastcode PRIVATE bozo_runtime_headers)
target_compile_options(bozo-fastcode PRIVATE -Wall -Wextra)
if(MINGW)
  target_link_options(bozo-fastcode PRIVATE -static)
else()
  find_package(Threads REQUIRED)
  target_link_libraries(bozo-fastcode PRIVATE Threads::Threads)
endif()

# The pieces need GCC (registers of their own through all of a function) and an x86-64 PC.
option(BOZO_FAST_CODE "Make the recompiled game code from pieces compiled once (off: the C++ compiler compiles all of it)" ON)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT CMAKE_CROSSCOMPILING AND
   CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
  set(BOZO_FAST_CODE_WORKS ON CACHE INTERNAL "")
else()
  set(BOZO_FAST_CODE_WORKS OFF CACHE INTERNAL "")
endif()
file(GLOB bozo_piece_headers CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/runtime/include/bozo/*.h)
set(BOZO_PIECE_HEADERS ${bozo_piece_headers} CACHE INTERNAL "")

# bozo_add_game_code(<target> [BUSY <file>] <sources...>): add_library(<target> STATIC <sources...>) for bozo-recomp's
# output. The
# generated files (<prefix>_NNN.cpp, <prefix>_table.cpp, or a file that includes them) go through bozo-fastcode, any
# other through the compiler. BUSY lists the functions the game spends its time in (addresses, one per line): the
# compiler makes those, its code is faster. The target's include directories and definitions apply as usual. BOZO_FAST_CODE=OFF, or a
# compiler or PC it is not made for: all of them through the compiler.
function(bozo_add_game_code target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "BUSY" "")
  if(NOT BOZO_FAST_CODE OR NOT BOZO_FAST_CODE_WORKS)
    add_library(${target} STATIC ${arg_UNPARSED_ARGUMENTS})
    return()
  endif()
  set(generated)
  set(others)
  set(dirs)
  foreach(source IN LISTS arg_UNPARSED_ARGUMENTS)
    get_filename_component(path ${source} ABSOLUTE)
    string(FIND ${path} ${CMAKE_BINARY_DIR}/ built)
    if(built EQUAL 0 AND source MATCHES "_([0-9]+|table)\\.cpp$")
      list(APPEND generated ${path})
      get_filename_component(dir ${path} DIRECTORY)
      list(APPEND dirs ${dir})
    else()
      list(APPEND others ${source})
    endif()
  endforeach()
  if(NOT generated)
    add_library(${target} STATIC ${arg_UNPARSED_ARGUMENTS})
    return()
  endif()
  list(REMOVE_DUPLICATES dirs)
  set(busy)
  if(arg_BUSY)
    get_filename_component(arg_BUSY ${arg_BUSY} ABSOLUTE)
    set(busy --busy ${arg_BUSY})
  endif()
  set(out ${CMAKE_CURRENT_BINARY_DIR}/${target}_fast)
  string(REPLACE ";" "\n" list "${generated}")
  file(GENERATE OUTPUT ${out}/sources.txt CONTENT "${list}\n")
  set(objects ${out}/code.o ${out}/pieces_a0.o ${out}/pieces_a1.o)
  set(includes "$<REMOVE_DUPLICATES:$<TARGET_PROPERTY:${target},INCLUDE_DIRECTORIES>>")
  set(defines "$<REMOVE_DUPLICATES:$<TARGET_PROPERTY:${target},COMPILE_DEFINITIONS>>")
  add_custom_command(OUTPUT ${objects} ${out}/rest.cpp
    COMMAND bozo-fastcode --compiler ${CMAKE_CXX_COMPILER} --out ${out} "$<$<BOOL:${includes}>:-I$<JOIN:${includes},;-I>>"
            "$<$<BOOL:${defines}>:-D$<JOIN:${defines},;-D>>" ${busy} --list ${out}/sources.txt
    DEPENDS bozo-fastcode ${generated} ${out}/sources.txt ${arg_BUSY} ${BOZO_PIECE_HEADERS}
    COMMENT "Making ${target}'s code from pieces"
    COMMAND_EXPAND_LISTS VERBATIM)
  set_source_files_properties(${objects} PROPERTIES EXTERNAL_OBJECT ON GENERATED ON)
  add_library(${target} STATIC ${objects} ${out}/rest.cpp ${others})
  target_include_directories(${target} PRIVATE ${dirs})
endfunction()
