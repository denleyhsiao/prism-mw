find_package(GTest REQUIRED)

add_executable(prism_mw_tests
  core_types_test.cpp
  scheduler_dispatcher_test.cpp
  architecture_style_test.cpp
)

if(TARGET GTest::gtest_main)
  target_link_libraries(prism_mw_tests
    PRIVATE
      prism_mw::prism_mw
      GTest::gtest
      GTest::gtest_main
  )
else()
  target_include_directories(prism_mw_tests PRIVATE ${GTEST_INCLUDE_DIRS})
  target_link_libraries(prism_mw_tests
    PRIVATE
      prism_mw::prism_mw
      ${GTEST_BOTH_LIBRARIES}
  )
endif()

include(GoogleTest)
add_test(NAME prism_mw_tests COMMAND prism_mw_tests)
