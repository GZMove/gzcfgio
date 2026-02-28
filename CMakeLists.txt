cmake_minimum_required(VERSION 3.14)

project(gzcfgio LANGUAGES CXX)

if(NOT DEFINED LUA_INCLUDE_DIR)
    # Create empty cache variables to facilitate user's setting after the package search failure
    set(LUA_INCLUDE_DIR "" CACHE PATH "lua include dir")
    set(LUA_LIBRARY_DIR "" CACHE PATH "lua library dir")
    set(LUA_LIBRARY "" CACHE STRING "lua library which should be linked")
endif()

if(NOT EXISTS ${LUA_INCLUDE_DIR}/lua.hpp)
    message(STATUS "Lua include directory not found, try pkg search")
    # find dependent libs
    include(FindPkgConfig)
    # get lua config
    if(PKG_CONFIG_FOUND)
        pkg_search_module(PKG_LUA lua)
        if(PKG_LUA_FOUND)
            set(LUA_INCLUDE_DIR ${PKG_LUA_INCLUDE_DIRS} CACHE PATH "lua include dir" FORCE)
            set(LUA_LIBRARY_DIR ${PKG_LUA_LIBRARY_DIRS} CACHE PATH "lua library dir" FORCE)
            set(LUA_LIBRARY ${PKG_LUA_LIBRARIES} CACHE STRING "lua library which would be linked" FORCE)
        endif()
    endif()
endif()

if(NOT EXISTS ${LUA_INCLUDE_DIR}/lua.hpp)
    message(FATAL_ERROR "Lua include directory not found : \"${LUA_INCLUDE_DIR}\" \nPlease set LUA_INCLUDE_DIR, LUA_LIBRARY_DIR and LUA_LIBRARY correctly!")
endif()

option(BUILD_SHARED_LIBS "Build shared libraries" ON)
option(BUILD_STATIC_LIBS "Build static libraries" OFF)

add_library(lua_depend_in INTERFACE)
target_include_directories(lua_depend_in INTERFACE ${LUA_INCLUDE_DIR})
target_link_directories(lua_depend_in INTERFACE ${LUA_LIBRARY_DIR})
target_link_libraries(lua_depend_in INTERFACE ${LUA_LIBRARY})

# set common feature
add_library(gz_cfgio_common_features INTERFACE)
target_include_directories(gz_cfgio_common_features INTERFACE "${CMAKE_SOURCE_DIR}/include")

#check whether this project is the main project
if (CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(MAIN_PROJECT ON)
else()
    set(MAIN_PROJECT OFF)
endif()

# lib name
set(GZCFGIO_LIB_NAME gzcfgio)

# source files
set(SOURCES
    "src/lua_cfg_nomad.cpp"
    "src/lua_cfg_io.cpp"
)

#headers
set(HEADERS
    "include/gz_common_macro.h"
    "include/gz_enum_def.h"
    "include/gz_type_check.h"
    "include/lua_serializer.hpp"
    "include/lua_cfg_nomad.h"
    "include/lua_cfg_io.h"
)

set(CMAKE_POSITION_INDEPENDENT_CODE ON)

add_library(gzcfgio_obj OBJECT ${SOURCES})
target_include_directories(gzcfgio_obj PUBLIC ${LUA_INCLUDE_DIR} PUBLIC "${CMAKE_SOURCE_DIR}/include")
#target_compile_features(gzcfgio_obj PRIVATE c_position_independent_code cxx_position_independent_code)
if(MSVC)
    target_compile_definitions(gzcfgio_obj PRIVATE GZ_LIBRARY_EXPORTS)
endif()

if(BUILD_SHARED_LIBS)
    # create shared library
    add_library(${GZCFGIO_LIB_NAME}_shared SHARED $<TARGET_OBJECTS:gzcfgio_obj>)
    set_target_properties(${GZCFGIO_LIB_NAME}_shared PROPERTIES OUTPUT_NAME ${GZCFGIO_LIB_NAME})
    target_link_libraries(${GZCFGIO_LIB_NAME}_shared PUBLIC lua_depend_in)
    set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
    install(TARGETS ${GZCFGIO_LIB_NAME}_shared LIBRARY DESTINATION "lib")
elseif(BUILD_STATIC_LIBS)
    # create shared library
    add_library(${GZCFGIO_LIB_NAME}_static STATIC $<TARGET_OBJECTS:gzcfgio_obj>)
    set_target_properties(${GZCFGIO_LIB_NAME}_static PROPERTIES OUTPUT_NAME ${GZCFGIO_LIB_NAME})
    target_link_libraries(${GZCFGIO_LIB_NAME}_static PUBLIC lua_depend_in)

    install(TARGETS ${GZCFGIO_LIB_NAME}_static LIBRARY DESTINATION "lib")
endif()

# installation rules
install(FILES ${HEADERS} DESTINATION include/gzcfgio)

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
