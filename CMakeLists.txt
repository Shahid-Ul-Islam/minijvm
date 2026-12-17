cmake_minimum_required(VERSION 3.20)
project(minijvm VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

option(MINIJVM_WERROR "Treat compiler warnings as errors" ON)
option(MINIJVM_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_library(minijvm_warnings INTERFACE)
target_compile_options(minijvm_warnings INTERFACE -Wall -Wextra)
if(MINIJVM_WERROR)
  target_compile_options(minijvm_warnings INTERFACE -Werror)
endif()

if(MINIJVM_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

# ---------------------------------------------------------------- minilib
# minijvm's own small Java standard library, compiled as a patch of java.base
# so javac accepts the java.lang package. The VM never reads the JDK's classes.
find_program(JAVAC javac HINTS "$ENV{JAVA_HOME}/bin" "$ENV{HOME}/.local/jdk-21/bin" REQUIRED)
execute_process(COMMAND "${JAVAC}" -version OUTPUT_VARIABLE JAVAC_VERSION ERROR_VARIABLE JAVAC_VERSION
                OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_STRIP_TRAILING_WHITESPACE)
if(NOT JAVAC_VERSION MATCHES "javac ([0-9]+)" OR CMAKE_MATCH_1 LESS 21)
  message(FATAL_ERROR "minijvm needs JDK 21 or newer, but ${JAVAC} reports '${JAVAC_VERSION}'. "
                      "Set JAVA_HOME to a JDK 21 (or pass -DJAVAC=/path/to/jdk-21/bin/javac).")
endif()
# Resolve symlinks such as /usr/bin/javac -> /etc/alternatives/javac -> /usr/lib/jvm/<jdk>/bin/javac.
get_filename_component(JDK_BIN "${JAVAC}" REALPATH)
get_filename_component(JDK_BIN "${JDK_BIN}" DIRECTORY)
get_filename_component(JDK_HOME "${JDK_BIN}" DIRECTORY)
file(GLOB_RECURSE MINILIB_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/minilib/*.java")
set(MINILIB_DIR "${CMAKE_BINARY_DIR}/minilib")
add_custom_command(
  OUTPUT "${MINILIB_DIR}/.stamp"
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${MINILIB_DIR}"
  COMMAND "${JAVAC}" -nowarn -XDstringConcat=inline
          --patch-module "java.base=${CMAKE_SOURCE_DIR}/minilib"
          -d "${MINILIB_DIR}" ${MINILIB_SOURCES}
  COMMAND "${CMAKE_COMMAND}" -E touch "${MINILIB_DIR}/.stamp"
  DEPENDS ${MINILIB_SOURCES}
  COMMENT "Compiling minilib with javac"
  VERBATIM)
add_custom_target(minilib ALL DEPENDS "${MINILIB_DIR}/.stamp")

# ---------------------------------------------------------------- the VM
add_library(minijvm_core STATIC
  src/classfile/constant_pool.cpp
  src/classfile/descriptor.cpp
  src/classfile/opcodes.cpp
  src/classfile/parser.cpp
  src/heap/heap.cpp
  src/interp/interpreter.cpp
  src/interp/natives.cpp
  src/runtime/class.cpp
  src/runtime/vm.cpp
  src/util/error.cpp
)
target_include_directories(minijvm_core PUBLIC src)
target_compile_definitions(minijvm_core PUBLIC MINIJVM_DEFAULT_MINILIB="${MINILIB_DIR}")
add_dependencies(minijvm_core minilib)
target_link_libraries(minijvm_core PRIVATE minijvm_warnings)

add_executable(minijvm src/main.cpp)
target_link_libraries(minijvm PRIVATE minijvm_core minijvm_warnings)

# ---------------------------------------------------------------- unit tests
add_executable(minijvm_tests
  tests/unit/test_main.cpp
  tests/unit/test_interpreter.cpp
  tests/unit/test_parser.cpp
  tests/unit/test_runtime.cpp
)
target_include_directories(minijvm_tests SYSTEM PRIVATE third_party/doctest)
target_link_libraries(minijvm_tests PRIVATE minijvm_core minijvm_warnings)

enable_testing()
add_test(NAME unit COMMAND minijvm_tests)
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME programs
           COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tests/difftest.py"
                   --minijvm "$<TARGET_FILE:minijvm>" --java-home "${JDK_HOME}"
                   "${CMAKE_SOURCE_DIR}/tests/programs")
  add_test(NAME generated
           COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tests/difftest.py"
                   --minijvm "$<TARGET_FILE:minijvm>" --java-home "${JDK_HOME}"
                   --generate 300 --seed 1)
endif()
