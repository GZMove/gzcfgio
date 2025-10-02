cmake_minimum_required(VERSION 3.12)

add_executable(test_cfg_lua test_cfg_lua.cpp)
target_include_directories(test_cfg_lua PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/thirdparty/doctest)
target_link_libraries(test_cfg_lua PRIVATE gz_cfgio_common_features lua_depend_in)

add_test(NAME cfg_lua_unit_test COMMAND test_cfg_lua)