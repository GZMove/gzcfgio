/**
 * @file type_check.h
 * @author Gavin Zhao (gzmove), gzmove@outlook.com
 * @brief helper type definitions for cfg_io
 * @license MIT
 */

#pragma once
#include <lua.hpp>
namespace gz_cfgio {//namespace begin

	enum class RetCode {
		OK = 0,
		NotFound,
		TypeError,
		NotMatch,
		BadAlloc,
		ParamError,
	};

	inline const char* rc_to_str(RetCode rc)
	{
		static const char* maps[] = {
			/*[static_cast<int>(RetCode::OK)] = */"OK",
			/*[static_cast<int>(RetCode::NotFound)] = */ "Not Found",
			/*[static_cast<int>(RetCode::TypeError)] = */ "Type Error",
			/*[static_cast<int>(RetCode::NotMatch)] = */ "Not Match",
			/*[static_cast<int>(RetCode::BadAlloc)] = */ "Bad Alloc",
			/*[static_cast<int>(RetCode::ParamError)] = */ "Parameter(s) Error",
		};
		int i = static_cast<int>(rc);
		if (i > 0 && i < int(sizeof(maps) / sizeof(maps[0])))
			return maps[static_cast<int>(rc)];
		return "Invalid Return Code";
	}

	enum class EnumStrQuery {
		Enum2Str,
		Str2Enum,
	};

	enum class LuaValueType{
		NONE = LUA_TNONE,
		Nil = LUA_TNIL,
		Boolean = LUA_TBOOLEAN,
		Lightuserdata = LUA_TLIGHTUSERDATA,
		Number = LUA_TNUMBER,
		String = LUA_TSTRING,
		Table = LUA_TTABLE,
		Function = LUA_TFUNCTION,
		Userdata = LUA_TUSERDATA,
		Thread = LUA_TTHREAD,
		ROOT = -2,
	};
}
