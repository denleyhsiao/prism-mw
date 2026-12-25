cmake_minimum_required(VERSION 3.20)

project(
  prism_mw
  VERSION 2.0.0
  DESCRIPTION "Modern C++23 implementation of Prism-MW Style-Aware Architectural Middleware"
  LANGUAGES CXX
)

# Prefer C++23 (latest widely supported C++ standard; falls back cleanly to compiler's c++2b/c++23 flag)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(PRISM_MW_BUILD_TESTS "Build Prism-MW unit and integration tests" ON)
option(PRISM_MW_BUILD_EXAMPLES "Build Prism-MW runnable example applications" ON)

find_package(Threads REQUIRED)

add_library(prism_mw
  src/prism_mw/address.cpp
  src/prism_mw/event.cpp
  src/prism_mw/fifo_scheduler.cpp
  src/prism_mw/edf_scheduler.cpp
  src/prism_mw/round_robin_dispatcher.cpp
  src/prism_mw/monitor.cpp
  src/prism_mw/scaffold.cpp
  src/prism_mw/brick.cpp
  src/prism_mw/port.cpp
  src/prism_mw/component.cpp
  src/prism_mw/connector.cpp
  src/prism_mw/architecture.cpp
  src/prism_mw/extensible.cpp
  src/prism_mw/socket_distribution.cpp
)

add_library(prism_mw::prism_mw ALIAS prism_mw)

target_include_directories(prism_mw
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(prism_mw
  PUBLIC
    Threads::Threads
)

if(MSVC)
  target_compile_options(prism_mw PRIVATE /W4 /permissive-)
else()
  target_compile_options(prism_mw PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(PRISM_MW_BUILD_EXAMPLES)
  add_subdirectory(example)
endif()

if(PRISM_MW_BUILD_TESTS)
  enable_testing()
  add_subdirectory(test)
endif()
