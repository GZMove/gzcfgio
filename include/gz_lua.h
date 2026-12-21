#pragma once

#include <lua.hpp>

#if !defined(LUA_VERSION_NUM) || LUA_VERSION_NUM < 503
#error "gzcfgio requires Lua 5.3 or later"
#endif
