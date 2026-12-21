cmake_minimum_required(VERSION 3.14)

project(gzcfgio LANGUAGES CXX)

include(GNUInstallDirs)
option(
    GZCFGIO_INSTALL_SO_WITH_X
    "Keep execute bits on installed shared libraries (.so)"
    ON
)
if(GZCFGIO_INSTALL_SO_WITH_X)
    set(CMAKE_INSTALL_SO_NO_EXE OFF)
else()
    set(CMAKE_INSTALL_SO_NO_EXE ON)
endif()

set(GZCFGIO_VERSION "0.1.0" CACHE STRING "gzcfgio version for CMake package config")
if(NOT DEFINED LUA_INCLUDE_DIR)
    # Create empty cache variables to facilitate user's setting after the package search failure
    set(LUA_INCLUDE_DIR "" CACHE PATH "lua include dir")
    set(LUA_LIBRARY_DIR "" CACHE PATH "lua library dir")
    set(LUA_LIBRARY "" CACHE STRING "lua library which should be linked")
else()
    get_filename_component(LUA_INCLUDE_DIR "${LUA_INCLUDE_DIR}" ABSOLUTE)
    get_filename_component(LUA_LIBRARY_DIR "${LUA_LIBRARY_DIR}" ABSOLUTE)
endif()

if(NOT EXISTS "${LUA_INCLUDE_DIR}/lua.hpp")
    message(STATUS "Lua include directory not found, try pkg search")
    # find dependent libs
    include(FindPkgConfig)
    # get lua config
    if(PKG_CONFIG_FOUND)
        pkg_search_module(PKG_LUA lua5.4>=5.3 lua5.3>=5.3 lua>=5.3)
        if(PKG_LUA_FOUND)
            set(LUA_INCLUDE_DIR ${PKG_LUA_INCLUDE_DIRS} CACHE PATH "lua include dir" FORCE)
            set(LUA_LIBRARY_DIR ${PKG_LUA_LIBRARY_DIRS} CACHE PATH "lua library dir" FORCE)
            set(LUA_LIBRARY ${PKG_LUA_LIBRARIES} CACHE STRING "lua library which would be linked" FORCE)
        endif()
    endif()
endif()

if(NOT EXISTS "${LUA_INCLUDE_DIR}/lua.hpp")
    message(FATAL_ERROR "gzcfgio requires Lua 5.3 or later with lua.hpp. Set LUA_INCLUDE_DIR, LUA_LIBRARY_DIR and LUA_LIBRARY.")
endif()

# Check the selected headers even when a toolchain supplies Lua without pkg-config.
include(CheckCXXSourceCompiles)
function(gzcfgio_check_lua_headers)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    set(CMAKE_REQUIRED_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/include" "${LUA_INCLUDE_DIR}")
    unset(GZCFGIO_LUA_HEADERS_OK CACHE)
    check_cxx_source_compiles("#include <gz_lua.h>" GZCFGIO_LUA_HEADERS_OK)
    if(NOT GZCFGIO_LUA_HEADERS_OK)
        message(FATAL_ERROR "gzcfgio requires Lua 5.3 or later. Check the Lua headers in ${LUA_INCLUDE_DIR}.")
    endif()
endfunction()
gzcfgio_check_lua_headers()

option(BUILD_SHARED_LIBS "Build shared libraries" ON)
option(BUILD_STATIC_LIBS "Build static libraries" OFF)
option(GZCFGIO_DEBUG "Build with debug symbols" OFF)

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
    "src/lua_cfg_misc.cpp"
)

#headers
set(HEADERS
    "include/gz_common_macro.h"
    "include/gz_lua.h"
    "include/gz_enum_def.h"
    "include/gz_type_check.h"
    "include/lua_serializer.hpp"
    "include/lua_cfg_nomad.h"
    "include/lua_cfg_io.h"
    "include/lua_cfg_macros.h"
    "include/lua_cfg_misc.h"
)

set(CMAKE_POSITION_INDEPENDENT_CODE ON)

add_library(gzcfgio_obj OBJECT ${SOURCES})
target_include_directories(gzcfgio_obj PUBLIC ${LUA_INCLUDE_DIR} PUBLIC "${CMAKE_SOURCE_DIR}/include")
#target_compile_features(gzcfgio_obj PRIVATE c_position_independent_code cxx_position_independent_code)
if(MSVC)
    target_compile_definitions(gzcfgio_obj PRIVATE GZ_LIBRARY_EXPORTS)
endif()
if(GZCFGIO_DEBUG)
    if(MSVC)
        target_compile_options(gzcfgio_obj PRIVATE /Zi)
    else()
        target_compile_options(gzcfgio_obj PRIVATE -g)
    endif()
    target_compile_definitions(gzcfgio_obj PRIVATE DEBUG=1)
endif()

if(BUILD_SHARED_LIBS)
    set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
    # create shared library
    add_library(${GZCFGIO_LIB_NAME} SHARED $<TARGET_OBJECTS:gzcfgio_obj>)
    target_link_libraries(${GZCFGIO_LIB_NAME} PUBLIC lua_depend_in)
elseif(BUILD_STATIC_LIBS)
    # create static library
    add_library(${GZCFGIO_LIB_NAME} STATIC $<TARGET_OBJECTS:gzcfgio_obj>)
    target_link_libraries(${GZCFGIO_LIB_NAME} PUBLIC lua_depend_in)
endif()

# installation rules
install(FILES ${HEADERS} DESTINATION include/gzcfgio)
install(
    TARGETS ${GZCFGIO_LIB_NAME}
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

# CMake package config (for `find_package(gzcfgio)`)
include(CMakePackageConfigHelpers)
set(_gzcfgio_cmake_install_dir "${CMAKE_INSTALL_LIBDIR}/cmake/gzcfgio")

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/gzcfgioConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/gzcfgioConfig.cmake"
    INSTALL_DESTINATION "${_gzcfgio_cmake_install_dir}"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/gzcfgioConfigVersion.cmake"
    VERSION "${GZCFGIO_VERSION}"
    COMPATIBILITY SameMajorVersion
)

install(
    FILES
        "${CMAKE_CURRENT_BINARY_DIR}/gzcfgioConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/gzcfgioConfigVersion.cmake"
    DESTINATION "${_gzcfgio_cmake_install_dir}"
)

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
