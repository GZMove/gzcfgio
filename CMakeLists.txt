cmake_minimum_required(VERSION 3.27)

project(GZCfgIO)

# find dependent libs
include(FindPkgConfig)

set(LUA_INCLUDE_DIR "" CACHE PATH "lua include dir")
set(LUA_LIBRARY_DIR "" CACHE PATH "lua library dir")
set(LUA_LIBRARY "" CACHE STRING "lua library which would be linked")

# get lua config
if(PKG_CONFIG_FOUND)
    pkg_search_module(PKG_LUA lua)
    if(PKG_LUA_FOUND)
        set(LUA_INCLUDE_DIR ${PKG_LUA_INCLUDE_DIRS} CACHE PATH "lua include dir" FORCE)
        set(LUA_LIBRARY_DIR ${PKG_LUA_LIBRARY_DIRS} CACHE PATH "lua library dir" FORCE)
        set(LUA_LIBRARY ${PKG_LUA_LIBRARIES} CACHE STRING "lua library which would be linked" FORCE)
    endif()
endif()

add_library(lua_depend_in INTERFACE)
target_include_directories(lua_depend_in INTERFACE ${LUA_INCLUDE_DIR})
target_link_directories(lua_depend_in INTERFACE ${LUA_LIBRARY_DIR})
target_link_libraries(lua_depend_in INTERFACE ${LUA_LIBRARY})

# set common feature
add_library(gz_cfgio_common_features INTERFACE)

#check whether this project is the main project
if (CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(MAIN_PROJECT ON)
else()
    set(MAIN_PROJECT OFF)
endif()

add_library(luacfgio
    "src/lua_cfg_nomad.cpp"
    "src/lua_cfg_io.cpp")

target_link_libraries(luacfgio PUBLIC lua_depend_in)

#build test when this is the main project
if(MAIN_PROJECT)
    option(gzcfgio_build_test "build the test cases" on)
    #target_compile_features(gz_cfgio_common_features INTERFACE cxx_std_14)
    set(CMAKE_CXX_STANDARD 14)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if("${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
        target_compile_definitions(gz_cfgio_common_features INTERFACE DEBUG=1)
    endif()
endif()

if(gzcfgio_build_test)
    include(CTest)
    enable_testing()
    add_subdirectory(tests)
endif()
