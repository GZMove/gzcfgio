cmake_minimum_required(VERSION 3.27)

add_executable(test_cfg_lua test_cfg_lua.cpp test_cfg_lua_output.cpp "test_cfg_lua.h")
target_include_directories(test_cfg_lua PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/thirdparty/doctest)
target_link_libraries(test_cfg_lua PUBLIC gz_cfgio_common_features PUBLIC lua_depend_in)

add_test(NAME cfg_lua_unit_test COMMAND test_cfg_lua)