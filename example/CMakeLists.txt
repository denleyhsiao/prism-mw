cmake_minimum_required(VERSION 3.20)

# Supports both integrated build (via root CMakeLists.txt) and standalone build
# against an installed prism-mw SDK (`cmake -S example -B build-example -DCMAKE_PREFIX_PATH=...`).
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  project(prism-mw-examples LANGUAGES CXX)
  set(CMAKE_CXX_STANDARD 23)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  find_package(prism-mw CONFIG REQUIRED)
endif()

add_executable(prism-mw-static-demo static_demo.cpp)
target_link_libraries(prism-mw-static-demo PRIVATE prism-mw::prism-mw)

add_executable(prism-mw-border-demo border_demo.cpp)
target_link_libraries(prism-mw-border-demo PRIVATE prism-mw::prism-mw)

add_executable(prism-mw-style-demo client_server_style_demo.cpp)
target_link_libraries(prism-mw-style-demo PRIVATE prism-mw::prism-mw)

if(PRISM_MW_INSTALL AND PRISM_MW_INSTALL_EXAMPLES)
  include(GNUInstallDirs)
  install(
    TARGETS prism-mw-static-demo prism-mw-border-demo prism-mw-style-demo
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  )
endif()
