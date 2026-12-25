cmake_minimum_required(VERSION 3.20)

# Supports both integrated build (-DPRISM_MW_BUILD_TESTS=ON) and completely decoupled
# standalone build against an installed prism-mw package:
#   cmake -S test -B build-test -DCMAKE_PREFIX_PATH=/path/to/prism-mw-sdk
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  project(prism-mw-tests LANGUAGES CXX)
  set(CMAKE_CXX_STANDARD 23)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  enable_testing()
  find_package(prism-mw CONFIG REQUIRED)
endif()

option(PRISM_MW_FETCH_GTEST "Automatically fetch GoogleTest if not installed on system" ON)

find_package(GTest CONFIG QUIET)
if(NOT GTest_FOUND)
  find_package(GTest QUIET)
endif()

if(NOT GTest_FOUND)
  if(NOT PRISM_MW_FETCH_GTEST)
    message(FATAL_ERROR "GoogleTest not found. Install GTest or enable -DPRISM_MW_FETCH_GTEST=ON.")
  endif()
  include(FetchContent)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  )
  FetchContent_MakeAvailable(googletest)
endif()

add_executable(prism-mw-tests
  core_types_test.cpp
  scheduler_dispatcher_test.cpp
  architecture_style_test.cpp
)

if(TARGET GTest::gtest_main)
  target_link_libraries(prism-mw-tests
    PRIVATE
      prism-mw::prism-mw
      GTest::gtest
      GTest::gtest_main
  )
else()
  target_include_directories(prism-mw-tests PRIVATE ${GTEST_INCLUDE_DIRS})
  target_link_libraries(prism-mw-tests
    PRIVATE
      prism-mw::prism-mw
      ${GTEST_BOTH_LIBRARIES}
  )
endif()

if(MSVC)
  target_compile_options(prism-mw-tests PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(prism-mw-tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME prism-mw-tests COMMAND prism-mw-tests)
