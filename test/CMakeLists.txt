cmake_minimum_required(VERSION 3.12)

if(PKG_CONFIG_FOUND)
    pkg_search_module(GTEST gtest)
    if(NOT GTEST_FOUND)
        message(FATAL_ERROR "gtest was not found!")
    endif()
endif()

add_executable(test_cfg_lua test_cfg_lua.cpp)
target_include_directories(test_cfg_lua PUBLIC ${CMAKE_SOURCE_DIR}/src ${GTEST_INCLUDE_DIRS})
target_link_directories(test_cfg_lua PUBLIC ${GTEST_LIBRARY_DIRS})
target_link_libraries(test_cfg_lua PRIVATE gz_cfgio_common_features lua_depend_in gtest gtest_main)

add_test(NAME cfg_lua_unit_test COMMAND test_cfg_lua)