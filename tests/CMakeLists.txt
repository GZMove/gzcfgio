cmake_minimum_required(VERSION 3.10)

if (NOT GZCFGIO_LIB_NAME)
    message(FATAL_ERROR "Please Run cmake from this top-level project.")
endif()

set(TESTS_SRC
    test_luacfgio.cpp
    test_lua_serializer.cpp
)

if(BUILD_STATIC_LIBS)
    add_executable(test_cfg_lua_static ${TESTS_SRC})
    target_include_directories(test_cfg_lua_static PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/thirdparty/doctest)
    target_link_libraries(test_cfg_lua_static PUBLIC ${GZCFGIO_LIB_NAME}_static gz_cfgio_common_features lua_depend_in)
    add_test(NAME cfg_lua_unit_test_static COMMAND test_cfg_lua_static)
endif()

if(BUILD_SHARED_LIBS)
    add_executable(test_cfg_lua_shared ${TESTS_SRC})
    target_include_directories(test_cfg_lua_shared PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/thirdparty/doctest)
    target_link_libraries(test_cfg_lua_shared PUBLIC ${GZCFGIO_LIB_NAME}_shared gz_cfgio_common_features lua_depend_in)
    add_test(NAME cfg_lua_unit_test_shared COMMAND test_cfg_lua_shared)
endif()

