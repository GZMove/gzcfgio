#pragma once
#include "gz_lua.h"
namespace gz_cfgio {//namespace begin

	enum class RetCode {
		OK = 0,
		NotFound,
		TypeError,
		NotMatch,
		BadAlloc,
		ParamError,
		Invalid,
		OutOfRange,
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
			/*[static_cast<int>(RetCode::Invalid)] = */ "Invalid",
			/*[static_cast<int>(RetCode::OutOfRange)] = */ "OutOfRange",
		};
		int i = static_cast<int>(rc);
		if (i >= 0 && i < int(sizeof(maps) / sizeof(maps[0])))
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
