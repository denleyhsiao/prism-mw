add_executable(prism_static_demo static_demo.cpp)
target_link_libraries(prism_static_demo PRIVATE prism_mw::prism_mw)

add_executable(prism_border_demo border_demo.cpp)
target_link_libraries(prism_border_demo PRIVATE prism_mw::prism_mw)

add_executable(prism_style_demo client_server_style_demo.cpp)
target_link_libraries(prism_style_demo PRIVATE prism_mw::prism_mw)
