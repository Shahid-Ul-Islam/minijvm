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

# ---------------------------------------------------------------- the VM
add_library(minijvm_core STATIC
  src/classfile/constant_pool.cpp
  src/classfile/descriptor.cpp
  src/classfile/opcodes.cpp
  src/classfile/parser.cpp
  src/util/error.cpp
)
target_include_directories(minijvm_core PUBLIC src)
target_link_libraries(minijvm_core PRIVATE minijvm_warnings)

add_executable(minijvm src/main.cpp)
target_link_libraries(minijvm PRIVATE minijvm_core minijvm_warnings)

# ---------------------------------------------------------------- unit tests
add_executable(minijvm_tests
  tests/unit/test_main.cpp
  tests/unit/test_parser.cpp
)
target_include_directories(minijvm_tests SYSTEM PRIVATE third_party/doctest)
target_link_libraries(minijvm_tests PRIVATE minijvm_core minijvm_warnings)

enable_testing()
add_test(NAME unit COMMAND minijvm_tests)
