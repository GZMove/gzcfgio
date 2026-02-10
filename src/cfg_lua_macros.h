#pragma once

#ifndef GZ_CFGIO_SRC_CFG_LUA_MACROS_H_
#define GZ_CFGIO_SRC_CFG_LUA_MACROS_H_

#include "common_macro.h"
//#include "cfg_with_lua.hpp"
#include "lua_cfg_io.h"
#include "cfg_lua_output.hpp"

namespace gz_cfgio{//namespace begin

    template <typename >
    struct isLuaCfgIo : std::false_type{};

    template <>
    struct isLuaCfgIo<LuaCfgIo> : std::true_type{};

    //using LuaCfg = LuaCfgBase<>;

}//namespace gz_cfgio end

#define GZCFGIOLUA_FromLuaFunc(m) \
        ret = cfg.At(#m).GetTo(d.m);      \
        if(ret != gz_cfgio::RetCode::OK)        \
            return ret;

#define GZCFGIOLUA_FromLuaFuncNonStrict(m) \
    do{ decltype(d.m) temp; \
    if(cfg.At(#m).GetTo(temp) == gz_cfgio::RetCode::OK) \
        d.m = temp; \
    }while(false);

#define GZCFGIOLUA_GROUP_STRICT(...) \
    GZ_LOOP_CALL(GZCFGIOLUA_FromLuaFunc, __VA_ARGS__)

#define GZCFGIOLUA_GROUP_NONSTRICT(...) \
    GZ_LOOP_CALL(GZCFGIOLUA_FromLuaFuncNonStrict, __VA_ARGS__)

#define GZCFGIOLUA_TO_LUA_STREAM(m) \
        os <<  #m" = " << gz_cfgio::lua_output_as_child(output.ContentTag().content.m) << ",\n";

#define GZCFGIOLUA_DEFINE_OUTPUT_FUNC_INTRUSIVE(TYPE, ...) \
	template <typename OStream, typename Oper> \
	friend OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputHelper<TYPE, Oper>& output) { \
		output.BeforeContent(os); \
        if(!output.IsOnlyChildren()) os << '{'; \
        GZ_LOOP_CALL(GZCFGIOLUA_TO_LUA_STREAM, __VA_ARGS__) \
        if(!output.IsOnlyChildren()) os << '}'; \
		output.AfterContent(os); \
		return os; \
	}

#define GZCFGIOLUA_DEFINE_OUTPUT_FUNC(TYPE, ...) \
	template <typename OStream, typename Oper> \
	inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputHelper<TYPE, Oper>& output) { \
		output.BeforeContent(os); \
        if(!output.IsOnlyChildren()) os << "{\n"; \
        GZ_LOOP_CALL(GZCFGIOLUA_TO_LUA_STREAM, __VA_ARGS__) \
        if(!output.IsOnlyChildren()) os << '}'; \
		output.AfterContent(os); \
		return os; \
	}

    /**
     * for types that have to access the nonpublic members, this should be define inside the TYPE
     * the assignment will terminate when an Error occurs
     * same as GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP_INTRUSIVE(TYPE, GZCFGIOLUA_GROUP_STRICT(...))
     */
#define GZCFGIOLUA_DEFINE_BRIDGE_INTRUSIVE(TYPE, ...) \
    template<typename Cfg, typename std::enable_if_t<gz_cfgio::isLuaCfgIo<Cfg>::value, bool> = false> \
    friend gz_cfgio::RetCode from_lua(TYPE& d, Cfg& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK; GZ_LOOP_CALL(GZCFGIOLUA_FromLuaFunc, __VA_ARGS__) return ret;} \
    GZCFGIOLUA_DEFINE_OUTPUT_FUNC_INTRUSIVE(TYPE, __VA_ARGS__)

    /**
     * for types that only access the public members
     * the assignment will terminate when an Error occurs
     * same as GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP(TYPE, GZCFGIOLUA_GROUP_STRICT(...))
     */
#define GZCFGIOLUA_DEFINE_BRIDGE(TYPE, ...) \
    template<typename Cfg, typename std::enable_if_t<gz_cfgio::isLuaCfgIo<Cfg>::value, bool> = false> \
    gz_cfgio::RetCode from_lua(TYPE& d, Cfg& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK; GZ_LOOP_CALL(GZCFGIOLUA_FromLuaFunc, __VA_ARGS__) return ret;} \
    GZCFGIOLUA_DEFINE_OUTPUT_FUNC(TYPE, __VA_ARGS__)

    /**
     * for types that have to access the nonpublic members, this should be define inside the TYPE
     * for the GZCFGIOLUA_GROUP_STRICT group, the assignment would terminate when an Error have occured
     * for the GZCFGIOLUA_GROUP_NONSTRICT group, the assignment errors would be ignored
     */
#define GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP_INTRUSIVE(TYPE, ...) \
    template<typename Cfg, typename std::enable_if_t<gz_cfgio::isLuaCfgIo<Cfg>::value, bool> = false> \
    friend gz_cfgio::RetCode from_lua(TYPE& d, Cfg& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK;  __VA_ARGS__ return ret;}

#define GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP(TYPE, ...) \
    template<typename Cfg, typename std::enable_if_t<gz_cfgio::isLuaCfgIo<Cfg>::value, bool> = false> \
    gz_cfgio::RetCode from_lua(TYPE& d, Cfg& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK;  __VA_ARGS__ return ret;}


#define GZCFGIOLUA_DEFINE_ENUMSTR(ETYPE, ...) \
    inline gz_cfgio::RetCode enum_map(ETYPE& e, std::string& s, gz_cfgio::EnumStrQuery dir) { \
        static_assert(std::is_enum<ETYPE>::value, #ETYPE " should be an enum when you define this function!");       \
        static const std::pair<ETYPE, const char*> maps[] = __VA_ARGS__;    \
        if(dir == gz_cfgio::EnumStrQuery::Str2Enum) { \
            auto it = std::find_if(std::begin(maps), std::end(maps), [s](const std::pair<ETYPE, const char*>& i)->bool{ return s == i.second;}); \
            if(it != std::end(maps)) { e = it->first; return gz_cfgio::RetCode::OK; }  \
            else return gz_cfgio::RetCode::NotFound;    \
        } else {   \
            auto it = std::find_if(std::begin(maps), std::end(maps), [e](const std::pair<ETYPE, const char*>& i)->bool{ return e == i.first;}); \
            if(it != std::end(maps)) { s = it->second; return gz_cfgio::RetCode::OK; }  \
            else return gz_cfgio::RetCode::NotFound;    \
        }  \
    }

#endif //GZ_CFGIO_SRC_CFG_LUA_MACROS_H_
