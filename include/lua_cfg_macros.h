#pragma once

#include <algorithm>
#include <type_traits>
#include <utility>

#include "gz_common_macro.h"
#include "lua_cfg_io.h"
#include "lua_serializer.hpp"

namespace gz_cfgio {
namespace detail {

template<typename T>
struct lua_cfg_nonstrict_temp_type {
    using type = typename std::remove_cv<typename std::remove_reference<T>::type>::type;
};

template<typename Cfg, typename Dst>
typename std::enable_if<std::is_assignable<Dst&, typename lua_cfg_nonstrict_temp_type<Dst>::type&>::value, void>::type
from_lua_func_nonstrict_impl(const Cfg& cfg, const char* m, Dst& dst)
{
    typename lua_cfg_nonstrict_temp_type<Dst>::type temp;
    if(cfg.At(m).GetTo(temp) == gz_cfgio::RetCode::OK)
        dst = std::move(temp);
}

template<typename Cfg, typename Dst>
typename std::enable_if<!std::is_assignable<Dst&, typename lua_cfg_nonstrict_temp_type<Dst>::type&>::value, void>::type
from_lua_func_nonstrict_impl(const Cfg& cfg, const char* m, Dst& dst)
{
    cfg.At(m).GetTo(dst);
}

} // namespace detail
} // namespace gz_cfgio

#define GZCFGIOLUA_FromLuaFunc(m) \
        ret = cfg.At(#m).GetTo(d.m);      \
        if(ret != gz_cfgio::RetCode::OK)        \
            return ret;

#define GZCFGIOLUA_FromLuaFuncNonStrict(m) \
    gz_cfgio::detail::from_lua_func_nonstrict_impl(cfg, #m, d.m);

#define GZCFGIOLUA_GROUP_STRICT(...) \
    GZ_LOOP_CALL(GZCFGIOLUA_FromLuaFunc, __VA_ARGS__)

#define GZCFGIOLUA_GROUP_NONSTRICT(...) \
    GZ_LOOP_CALL(GZCFGIOLUA_FromLuaFuncNonStrict, __VA_ARGS__)

#define GZCFGIOLUA_TO_LUA_STREAM(m) \
        os << GZCFGIOLUA_CHILD_OUTPUT(output, m) << output.Separator();

#define GZCFGIOLUA_DEFINE_OUTPUT_FUNC_INTRUSIVE(TYPE, ...) \
    template <typename OStream, typename Oper> \
    friend void ostream_output_impl(OStream& os, const gz_cfgio::LuaOutputHelper<TYPE, Oper>& output) { \
        GZ_LOOP_CALL(GZCFGIOLUA_TO_LUA_STREAM, __VA_ARGS__) \
	}

#define GZCFGIOLUA_DEFINE_OUTPUT_FUNC(TYPE, ...) \
    template <typename OStream, typename Oper> \
    void ostream_output_impl(OStream& os, const gz_cfgio::LuaOutputHelper<TYPE, Oper>& output) { \
        GZ_LOOP_CALL(GZCFGIOLUA_TO_LUA_STREAM, __VA_ARGS__) \
	}

    /**
     * for types that have to access the nonpublic members, this should be define inside the TYPE
     * the assignment will terminate when an Error occurs
     * same as GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP_INTRUSIVE(TYPE, GZCFGIOLUA_GROUP_STRICT(...))
     */
#define GZCFGIOLUA_DEFINE_BRIDGE_INTRUSIVE(TYPE, ...) \
    friend inline gz_cfgio::RetCode from_lua(TYPE& d, const gz_cfgio::LuaCfgIo& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK; GZ_LOOP_CALL(GZCFGIOLUA_FromLuaFunc, __VA_ARGS__) return ret;} \
    GZCFGIOLUA_DEFINE_OUTPUT_FUNC_INTRUSIVE(TYPE, __VA_ARGS__)

    /**
     * for types that only access the public members
     * the assignment will terminate when an Error occurs
     * same as GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP(TYPE, GZCFGIOLUA_GROUP_STRICT(...))
     */
#define GZCFGIOLUA_DEFINE_BRIDGE(TYPE, ...) \
    inline gz_cfgio::RetCode from_lua(TYPE& d, const gz_cfgio::LuaCfgIo& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK; GZ_LOOP_CALL(GZCFGIOLUA_FromLuaFunc, __VA_ARGS__) return ret;} \
    GZCFGIOLUA_DEFINE_OUTPUT_FUNC(TYPE, __VA_ARGS__)

    /**
     * for types that have to access the nonpublic members, this should be define inside the TYPE
     * for the GZCFGIOLUA_GROUP_STRICT group, the assignment would terminate when an Error have occured
     * for the GZCFGIOLUA_GROUP_NONSTRICT group, the assignment errors would be ignored
     */
#define GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP_INTRUSIVE(TYPE, ...) \
    friend inline gz_cfgio::RetCode from_lua(TYPE& d, const gz_cfgio::LuaCfgIo& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK;  __VA_ARGS__ return ret;}

#define GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP(TYPE, ...) \
    inline gz_cfgio::RetCode from_lua(TYPE& d, const gz_cfgio::LuaCfgIo& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK;  __VA_ARGS__ return ret;}


#define GZCFGIO_DEFINE_ENUMSTR(ETYPE, ...) \
    inline gz_cfgio::RetCode enum_map(ETYPE& e, const char*& s, gz_cfgio::EnumStrQuery dir) { \
        static_assert(std::is_enum<ETYPE>::value, #ETYPE " should be an enum when you define this function!");       \
        static const std::pair<ETYPE, const char*> maps[] = __VA_ARGS__;    \
        if(dir == gz_cfgio::EnumStrQuery::Str2Enum) { \
            auto it = std::find_if(std::begin(maps), std::end(maps), [s](const std::pair<ETYPE, const char*>& i)->bool{ return strcmp(s, i.second) == 0;}); \
            if(it != std::end(maps)) { e = it->first; return gz_cfgio::RetCode::OK; }  \
            else return gz_cfgio::RetCode::NotFound;    \
        } else {   \
            auto it = std::find_if(std::begin(maps), std::end(maps), [e](const std::pair<ETYPE, const char*>& i)->bool{ return e == i.first;}); \
            if(it != std::end(maps)) { s = it->second; return gz_cfgio::RetCode::OK; }  \
            else return gz_cfgio::RetCode::NotFound;    \
        }  \
    }
