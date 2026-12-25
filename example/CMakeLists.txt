cmake_minimum_required(VERSION 3.20)

# Supports both integrated build (via root CMakeLists.txt) and standalone build
# against an installed prism_mw SDK (`cmake -S example -B build-example -DCMAKE_PREFIX_PATH=...`).
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  project(prism_mw_examples LANGUAGES CXX)
  set(CMAKE_CXX_STANDARD 23)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  find_package(prism_mw CONFIG REQUIRED)
endif()

add_executable(prism_static_demo static_demo.cpp)
target_link_libraries(prism_static_demo PRIVATE prism_mw::prism_mw)

add_executable(prism_border_demo border_demo.cpp)
target_link_libraries(prism_border_demo PRIVATE prism_mw::prism_mw)

add_executable(prism_style_demo client_server_style_demo.cpp)
target_link_libraries(prism_style_demo PRIVATE prism_mw::prism_mw)

if(PRISM_MW_INSTALL AND PRISM_MW_INSTALL_EXAMPLES)
  include(GNUInstallDirs)
  install(
    TARGETS prism_static_demo prism_border_demo prism_style_demo
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  )
endif()
