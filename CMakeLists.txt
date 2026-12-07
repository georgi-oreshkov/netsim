cmake_minimum_required(VERSION 3.21)
project(netsim VERSION 0.1 DESCRIPTION "Network topology editor and simulator (PE course project)" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # build/compile_commands.json for clangd / IDEs

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)   # Debug keeps assert() on in the tests
endif()

option(NETSIM_TSAN "Build with ThreadSanitizer (finds data races in the simulator thread)" OFF)
option(NETSIM_BUILD_TESTS "Build the core tests" ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Sql)
find_package(Threads REQUIRED)
qt_standard_project_setup()   # turns on AUTOMOC/AUTOUIC

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

if(NETSIM_TSAN)
  add_compile_options(-fsanitize=thread -g -O1)
  add_link_options(-fsanitize=thread)
endif()

add_subdirectory(src)

if(NETSIM_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
