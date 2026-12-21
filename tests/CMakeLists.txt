if (NOT GZCFGIO_LIB_NAME)
    message(FATAL_ERROR "Please Run cmake from this top-level project.")
endif()

set(TESTS_SRC
    test_luacfgio.cpp
    test_lua_serializer.cpp
)

add_executable(test_cfg_lua ${TESTS_SRC})
target_include_directories(test_cfg_lua PRIVATE ${CMAKE_SOURCE_DIR}/thirdparty/doctest)
target_link_libraries(test_cfg_lua PRIVATE ${GZCFGIO_LIB_NAME} gz_cfgio_common_features lua_depend_in)
if(BUILD_SHARED_LIBS)
    target_link_libraries(test_cfg_lua PRIVATE ${CMAKE_DL_LIBS})
endif()
# Only copy on Windows when building shared libraries
if(WIN32 AND BUILD_SHARED_LIBS)
# Ensure the shared library is available next to the test executable at runtime
    add_custom_command(TARGET test_cfg_lua POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:${GZCFGIO_LIB_NAME}> $<TARGET_FILE_DIR:test_cfg_lua>)
endif()
add_test(NAME cfg_lua_unit_test COMMAND test_cfg_lua)

