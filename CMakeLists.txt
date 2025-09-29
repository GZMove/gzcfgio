cmake_minimum_required(VERSION 3.27)

project(GZCfgIO)

# find dependent libs
include(FindPkgConfig)

# get lua config
if(PKG_CONFIG_FOUND)
    pkg_search_module(LUA lua)
    if(NOT LUA_FOUND)
        message(FATAL_ERROR "lua lib was not found!")
    endif()
endif()

add_library(lua_depend_in INTERFACE)
target_include_directories(lua_depend_in INTERFACE ${LUA_INCLUDE_DIRS})
target_link_directories(lua_depend_in INTERFACE ${LUA_LIBRARY_DIRS})
target_link_libraries(lua_depend_in INTERFACE ${LUA_LIBRARIES})

# set common feature
add_library(gz_cfgio_common_features INTERFACE)

#check whether this project is the main project
if (CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(MAIN_PROJECT ON)
else()
    set(MAIN_PROJECT OFF)
endif()

#build test when this is the main project
if(MAIN_PROJECT)
    option(gzcfgio_build_test "build the test cases" on)
    target_compile_features(gz_cfgio_common_features INTERFACE cxx_std_14)
endif()

if(gzcfgio_build_test)
    include(CTest)
    enable_testing()
    add_subdirectory(test)
endif()
