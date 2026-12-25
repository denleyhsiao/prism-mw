cmake_minimum_required(VERSION 3.20)

project(
  prism-mw
  VERSION 2.0.0
  DESCRIPTION "Modern C++23 implementation of Prism-MW Style-Aware Architectural Middleware"
  HOMEPAGE_URL "https://github.com/denleyhsiao/prism-mw"
  LANGUAGES CXX
)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(PRISM_MW_IS_TOP_LEVEL ON)
else()
  set(PRISM_MW_IS_TOP_LEVEL OFF)
endif()

# Decoupled options: core library has zero third-party dependencies.
# Tests default to OFF so library users never need GoogleTest installed.
option(PRISM_MW_BUILD_SHARED "Build prism-mw as a shared library" OFF)
option(PRISM_MW_BUILD_EXAMPLES "Build runnable prism-mw example applications" ${PRISM_MW_IS_TOP_LEVEL})
option(PRISM_MW_BUILD_TESTS "Build prism-mw unit and integration tests" OFF)
option(PRISM_MW_INSTALL "Generate install and package targets for prism-mw" ${PRISM_MW_IS_TOP_LEVEL})
option(PRISM_MW_INSTALL_EXAMPLES "Include compiled example binaries in install/package output" OFF)

find_package(Threads REQUIRED)

if(PRISM_MW_BUILD_SHARED)
  set(PRISM_MW_LIB_TYPE SHARED)
else()
  set(PRISM_MW_LIB_TYPE STATIC)
endif()

add_library(prism-mw ${PRISM_MW_LIB_TYPE}
  src/address.cpp
  src/event.cpp
  src/fifo_scheduler.cpp
  src/edf_scheduler.cpp
  src/round_robin_dispatcher.cpp
  src/monitor.cpp
  src/scaffold.cpp
  src/brick.cpp
  src/port.cpp
  src/component.cpp
  src/connector.cpp
  src/architecture.cpp
  src/extensible.cpp
  src/socket_distribution.cpp
)

add_library(prism-mw::prism-mw ALIAS prism-mw)

target_compile_features(prism-mw PUBLIC cxx_std_23)

set_target_properties(prism-mw PROPERTIES
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}
  EXPORT_NAME prism-mw
  CXX_EXTENSIONS OFF
  WINDOWS_EXPORT_ALL_SYMBOLS ON
)

include(GNUInstallDirs)

target_include_directories(prism-mw
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(prism-mw
  PUBLIC
    Threads::Threads
)

if(WIN32)
  target_link_libraries(prism-mw PRIVATE ws2_32)
endif()

if(MSVC)
  target_compile_options(prism-mw PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(prism-mw PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(PRISM_MW_INSTALL)
  include(CMakePackageConfigHelpers)

  install(
    TARGETS prism-mw
    EXPORT prism-mwTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  )

  install(
    DIRECTORY include/prism-mw
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  )

  install(
    FILES README.md LICENSE
    DESTINATION ${CMAKE_INSTALL_DOCDIR}
  )

  set(PRISM_MW_CMAKE_CONFIG_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/prism-mw")

  configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/prism-mwConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/prism-mwConfig.cmake"
    INSTALL_DESTINATION "${PRISM_MW_CMAKE_CONFIG_DIR}"
  )

  write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/prism-mwConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
  )

  install(
    EXPORT prism-mwTargets
    FILE prism-mwTargets.cmake
    NAMESPACE prism-mw::
    DESTINATION "${PRISM_MW_CMAKE_CONFIG_DIR}"
  )

  install(
    FILES
      "${CMAKE_CURRENT_BINARY_DIR}/prism-mwConfig.cmake"
      "${CMAKE_CURRENT_BINARY_DIR}/prism-mwConfigVersion.cmake"
    DESTINATION "${PRISM_MW_CMAKE_CONFIG_DIR}"
  )

  set(CPACK_PACKAGE_NAME "prism-mw")
  set(CPACK_PACKAGE_VENDOR "Prism-MW")
  set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
  set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
  set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
  set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
  set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
  if(WIN32)
    set(CPACK_GENERATOR "ZIP")
  else()
    set(CPACK_GENERATOR "TGZ")
  endif()
  include(CPack)
endif()

if(PRISM_MW_BUILD_EXAMPLES)
  add_subdirectory(example)
endif()

if(PRISM_MW_BUILD_TESTS)
  enable_testing()
  add_subdirectory(test)
endif()
