/**
 * @file cfg_with_lua.hpp
 * @author Gavin Zhao (gzmove), gzmove@outlook.com
 * @brief A configuration handler with Lua as back end
 * @license MIT
 */

#ifndef INCLUDE_GZ_CFGIO_CFG_AS_LUA_H_
#define INCLUDE_GZ_CFGIO_CFG_AS_LUA_H_

#include <cstring>
#include <cstdint>
#include <cassert>
#include <functional>
#include <tuple>
#include <vector>
#include <stack>
#include <array>
#include <algorithm>
#include <iostream>

#include <lua.hpp>

#include "type_check.h"
#include "common_macro.h"

namespace {
    int dump_func(lua_State* L, const void* p, size_t sz, void* ud)
    {
        std::cout << std::string((const char*)p, sz) << std::endl;
        return 0;
    }
}
namespace gz_cfgio{
 
    typedef std::function<void(const std::string&)> LuaErrorHandler_t;

    template <typename ValueTypeStack = std::stack<LuaValueType, std::vector<LuaValueType>>>
    class LuaCfgBase{
    public:
        static LuaCfgBase CreateEmptyCfg(LuaErrorHandler_t error_handler = nullptr)
        {
            lua_State *L = luaL_newstate();
            return LuaCfgBase(L);
        }

        static LuaCfgBase LoadFile(const std::string& filepath, LuaErrorHandler_t error_handler = nullptr)
        {
            lua_State *L = luaL_newstate();
            luaL_openlibs(L);

            if (luaL_loadfilex(L, filepath.c_str(), nullptr) != LUA_OK || lua_pcall(L, 0, 0, 0) != LUA_OK)
            {
                if (error_handler)
                    error_handler("Load file \"" + filepath + "\" failed, " + lua_tostring(L, -1));
                // lua_pop(L, 1);
                lua_close(L);
                return LuaCfgBase();
            }

            return LuaCfgBase(L);
        }

        static LuaCfgBase LoadBuffer(const char *buf, size_t len, LuaErrorHandler_t error_handler = nullptr)
        {
            lua_State *L = luaL_newstate();
            luaL_openlibs(L);
            if (luaL_loadbuffer(L, buf, len, "ignore") != LUA_OK || lua_pcall(L, 0, /*LUA_MULTRET*/ 0, 0) != LUA_OK)
            {
                if (error_handler)
                    error_handler(std::string("Load buffer failed : ") + lua_tostring(L, -1));
                lua_close(L);
                return LuaCfgBase();
            }
            return LuaCfgBase(L);
        }

    public:
        LuaCfgBase(){}

        LuaCfgBase(LuaCfgBase&& cfg) noexcept
        {
            m_error_cb = std::move(cfg.m_error_cb);
            m_type_stack = std::move(cfg.m_type_stack);
            L_ = cfg.L_;
            cfg.L_ = nullptr;
        }

        LuaCfgBase& operator=(LuaCfgBase&& cfg) noexcept
        {
            Close();
            m_error_cb = std::move(cfg.m_error_cb);
            m_type_stack = std::move(cfg.m_type_stack);
            L_ = cfg.L_;
            cfg.L_ = nullptr;
            return *this;
        }

        virtual ~LuaCfgBase() noexcept {
            Close();
        }

        /*
        template <typename T>
        explicit LuaCfgBase(T& t){
            *this = t.ToLua();
        }
            */

        /**
         * for string type
         */
        template <typename C, typename T, typename A, 
            std::enable_if_t<
                !detail::has_from_lua<std::basic_string<C, T, A>, LuaCfgBase>::value,
                bool
            > = true
        >
        RetCode GetTo(std::basic_string<C, T, A>& data)
        {
            return GetString(data);
        }

        /**
         * for floating point type
         */
        template <typename T, 
            std::enable_if_t<
                !detail::has_from_lua<T, LuaCfgBase>::value
                    && std::is_floating_point<T>::value,
                bool
            > = true
        >
        RetCode GetTo(T& data)
        {
            lua_Number temp_data;
            RetCode ret = GetNumber(temp_data);
            if(ret == RetCode::OK)
                data = static_cast<T>(temp_data);
            return ret;
        }

        /**
         * for integer type, and, enums without enum_map defined
         */
        template <typename T,
            std::enable_if_t<
                !detail::has_from_lua<T, LuaCfgBase>::value 
                    && (std::is_integral<T>::value 
                        || (std::is_enum<T>::value && !detail::has_enum_map<T>::value)
                    ), 
                bool
            > = true
        >
        RetCode GetTo(T& data)
        {
            lua_Integer temp_data;
            RetCode ret = GetInteger(temp_data);
            if(ret == RetCode::OK)
                data = static_cast<T>(temp_data);
            return ret;
        }

        /**
         * for enum type with enum_map defined
         */
        template <typename T,
            std::enable_if_t<
                !detail::has_from_lua<T, LuaCfgBase>::value
                    && std::is_enum<T>::value
                    && detail::has_enum_map<T>::value,
                bool
            > = true
        >
        RetCode GetTo(T& data)
        {
            RetCode ret = RetCode::OK;
            if(lua_isinteger(L_, -1))
            {
                lua_Integer temp_data;
                temp_data = lua_tointeger(L_, -1);
                data = static_cast<T>(temp_data);
            }
            else if(CurrentType() == LuaValueType::String) //instead of lua_isstring() for the same reason in GetTo<string>
            {
                size_t len;
                const char* temp = lua_tolstring(L_, -1, &len);
                std::string temp_str(temp, len);
                ret = enum_map(data, temp_str, EnumStrQuery::Str2Enum);
                if(ret != RetCode::OK)
                    ret = RetCode::NotMatch;
            }
            else if(lua_isnil(L_, -1))
                ret = RetCode::NotFound;
            else
                ret = RetCode::TypeError;

            DoDisgardTop();
            return ret;
        }

        /**
         * for the types which have defined specific from_lua function
         */
        template <typename T,
            std::enable_if_t<
                detail::has_from_lua<T, LuaCfgBase>::value,
                bool
            > = true
        >
        RetCode GetTo(T& data)
        {
            RetCode ret = from_lua(data, *this);
            if(m_type_stack.top() == LuaValueType::Table)
                DoDisgardTop();
            return ret;
        }

        /**
         * for array
         */
        template <typename T, size_t N,
            std::enable_if_t<
                !detail::has_from_lua<T[N], LuaCfgBase>::value,
                bool
            > = true
        >
        RetCode GetTo(T(&arr)[N])
        {
            auto ret = RetCode::OK;
            switch (CurrentType())
            {
            case LuaValueType::String:
                if(std::is_integral<T>::value)
                {
                    size_t len;
                    const char *temp = lua_tolstring(L_, -1, &len);
                    len = len > (N * sizeof(arr[0])) ? (N * sizeof(arr[0])) : len;
                    memcpy(arr, temp, len);
                    len = (len + sizeof(arr[0]) - 1) / sizeof(arr[0]);
                    if(len < N)
                        arr[len] = 0;
                }
                else
                    ret = RetCode::TypeError;
                break;
            case LuaValueType::Table:
                ret = FillArrayInplaceFromTable(arr, [](size_t){ return N; });
                break;
            case LuaValueType::Nil:
                ret = RetCode::NotFound;
                break;
            default:
                ret = RetCode::TypeError;
                break;
            }
            DoDisgardTop();
            return ret;
        }

        template <typename T, size_t N,
            std::enable_if_t<
                !detail::has_from_lua<std::array<T, N>, LuaCfgBase>::value,
                bool
            > = true
        >
        RetCode GetTo(std::array<T, N>& arr)
        {
            return GetArrayInplace(arr, [](size_t){ return N; });
        }

        /**
		 * for std::pair
         */
        template <typename first_type, typename second_type,
            std::enable_if_t<
                !detail::has_from_lua<std::pair<first_type, second_type>, LuaCfgBase>::value,
                bool
			> = true
        >
        RetCode GetTo(std::pair<first_type, second_type>& p)
        {
            return GetPair(p);
		}

        /**
		 * for std::tuple
         */
        template <typename... Args,
            std::enable_if_t<
                !detail::has_from_lua<std::tuple<Args...>, LuaCfgBase>::value,
			    bool
			> = true
        >
        RetCode GetTo(std::tuple<Args...>& t)
        {
			return GetTuple(t);
        }

        template <typename C,
            std::enable_if_t<
                detail::has_insert_const_iterator_hint<C>::value,
			    bool
			> = true
        >
        RetCode GetToContainerWithInsert(C& c, detail::priority_tag<0>)
        {
            return GetSimpleContainer(c, [](C& c, typename C::value_type&& v) { c.insert(c.end(), v); });
		}

        template <typename C,
            std::enable_if_t<
                detail::has_insert_rvalue<C>::value,
			    bool
			> = true
        >
        RetCode GetToContainerWithInsert(C& c, detail::priority_tag<1>)
        {
            return GetSimpleContainer(c, [](C& c, typename C::value_type&& v) { c.insert(v); });
		}

        /**
		 * for containers with insert method
         */
        template <typename T,
            std::enable_if_t<
                !detail::has_from_lua<T, LuaCfgBase>::value
			        && detail::has_insert<T>::value
                    && !detail::is_std_map_like<T>::value,
                bool
			> = true
        >
        RetCode GetTo(T& c)
        {
			return GetToContainerWithInsert(c, detail::priority_tag<1>{});
		}

        /**
		 * for containers with push method
         */
        template <typename T,
            std::enable_if_t<
                !detail::has_from_lua<T, LuaCfgBase>::value
			        && !detail::has_insert<T>::value
			        && detail::has_push<T>::value,
                bool
			> = true
        >
        RetCode GetTo(T& c)
        {
			return GetSimpleContainer(c, [](T& c, typename T::value_type&& v) { c.push(v); });
        }

        /**
		 * for forward_list with insert_after method
         */
        template <typename T,
            std::enable_if_t<
                !detail::has_from_lua<T, LuaCfgBase>::value
			        && !detail::has_insert<T>::value
			        && !detail::has_push<T>::value
			        && detail::has_insert_after<T>::value,
                bool
			> = true
        >
        RetCode GetTo(T& c)
        {
			auto it = c.end();
            bool it_init = false;
			return GetSimpleContainer(c, [&it, &it_init](T& c, typename T::value_type&& v) { 
                if(it_init == false){
                    it = c.before_begin();
                    it_init = true;
				}
                it = c.insert_after(it, v); 
                }
            );
		}

        /**
		 * for map-like containers
         */
        template <typename T,
            std::enable_if_t<
                !detail::has_from_lua<T, LuaCfgBase>::value
                    && detail::is_std_map_like<T>::value,
			    bool
            > = true
        >
        RetCode GetTo(T& m)
        {
            return GetMapContainer(m);
		}

        template <typename T,
            std::enable_if_t < std::is_default_constructible<T>::value,
            bool> = true
        > 
		auto Get() -> decltype(std::declval<LuaCfgBase>().GetTo(std::declval<T&>()), T())
        {
            T data;
            auto ret = GetTo(data);
            if(ret != RetCode::OK)
                Error(std::string("get data failed : ") + rc_to_str(ret));
            return data;
        }

        template <typename T>
        operator T()
        {
            return Get<T>();
        }

        /*
        template <typename T,
			std::enable_if_t<!std::is_default_constructible<T>::value, bool> = true
        >
        operator T()
        {
            #error("Type is not default constructible, cannot use operator T(), try GetTo instead");
			return T();
        }
        */

        size_t CurrentSize() noexcept
        {
            if(CurrentType() == LuaValueType::Table)
                return luaL_len(L_, -1);
            return 0;
		}

        LuaCfgBase& At(const char* name)
        {
            switch(m_type_stack.top())
            {
            case LuaValueType::ROOT:
                m_type_stack.push(GetGlobal2Stack(name));
                break;
            case LuaValueType::Table:
                m_type_stack.push(GetTableEntry2Stack(name));
                break;
            default:
                throw std::invalid_argument(std::string(name) + " is not a global variable or table entry : " + std::to_string(static_cast<int>(m_type_stack.top())));
                break;
            }
            #if DEBUG
            m_last_entry = name;
            #endif
            return *this;
        }

        LuaCfgBase& At(int i)
        {
            switch(m_type_stack.top())
            {
            case LuaValueType::Table:
                m_type_stack.push(GetTableEntry2Stack(i));
                break;
            default:
                throw std::invalid_argument("Index is only accessable in table! current type : " + std::to_string(static_cast<int>(m_type_stack.top())));
                break;
            }
            return *this;
        }

        LuaCfgBase& operator[](const char* name)
        {
            switch(m_type_stack.top())
            {
            case LuaValueType::ROOT:
                m_type_stack.push(GetGlobal2Stack(name));
                break;
            case LuaValueType::Table:
                m_type_stack.push(GetTableEntry2Stack(name));
                break;
            default:
                throw std::invalid_argument(std::string(name) + " is not a table entry");
                break;
            }
            return *this;
        }

        LuaValueType CurrentType()
        {
            return m_type_stack.empty() ? LuaValueType::NONE : m_type_stack.top();
        }

        int CurrentDataCountInStack() noexcept{
            return L_ ? lua_gettop(L_) : 0;
        }

        void DisgardCurrent() noexcept {
            if(CurrentDataCountInStack() > 0)
            {
                DoDisgardTop();
            }
        }

        void Close() noexcept
        {
            if(L_){
                lua_close(L_);
                L_ = nullptr;
            }
            if(!m_type_stack.empty())
                m_type_stack = ValueTypeStack();
        }

        void SetErrorCb(const LuaErrorHandler_t& func) { m_error_cb = func; }

        RetCode GetInteger(lua_Integer& data)
        {
            RetCode ret = RetCode::OK;
            if(lua_isinteger(L_, -1))
                data = lua_tointeger(L_, -1);
            else if(lua_isnil(L_, -1))
                ret = RetCode::NotFound;
            else
                ret = RetCode::TypeError;

            DoDisgardTop();
            return ret;
        }

        RetCode GetNumber(lua_Number& data)
        {
            auto ret = RetCode::OK;
            if(lua_isnumber(L_, -1))
                data = lua_tonumber(L_, -1);
            else if(lua_isnil(L_, -1))
                ret = RetCode::NotFound;
            else
                ret = RetCode::TypeError;

            DoDisgardTop();
            return ret;
        }

        template<typename C, typename T, typename A>
        RetCode GetString(std::basic_string<C, T, A>& data)
        {
            auto ret = RetCode::OK;
            //for Number can be trade as string, (lua_isstring return true), identify type by CurrentType() instead of lua_isstring
            if(CurrentType() == LuaValueType::String)
            {
                size_t len;
                const char* temp = lua_tolstring(L_, -1, &len);
                len = len / sizeof(typename std::basic_string<C, T, A>::value_type);
                data.assign(reinterpret_cast<const typename std::basic_string<C, T, A>::value_type*>(temp), len);
            }
            else if(lua_isnil(L_, -1))
                ret = RetCode::NotFound;
            else
                ret = RetCode::TypeError;

            DoDisgardTop();
            return ret;
        }

        #if DEBUG
        const std::string& LastEntryName()
        {
            return m_last_entry;
        }
        #endif

    protected:
        void DoDisgardTop() noexcept {
            lua_pop(L_, 1);
            m_type_stack.pop();
        }

        LuaValueType GetTableEntry2Stack(int i)
        {
            if(lua_checkstack(L_, 1))
            {
                lua_pushinteger(L_, i);
                return static_cast<LuaValueType>(lua_gettable(L_, -2));
            }
            else
                throw std::bad_alloc();
        }

        LuaValueType GetTableEntry2Stack(const char* key_name)
        {
            if(lua_checkstack(L_, 1))
            {
                lua_pushstring(L_, key_name);
                return static_cast<LuaValueType>(lua_gettable(L_, -2));
            }
            else
                throw std::bad_alloc();
        }

        LuaValueType GetGlobal2Stack(const char* name)
        {
            if (lua_checkstack(L_, 1))
                return static_cast<LuaValueType>(lua_getglobal(L_, name));
            else
                throw std::bad_alloc();
        }

		////////////////////////////////////////////////////////////////////
		//template function for container filling from table

        template<typename T, typename DO_FUN, typename OP>
        RetCode CommonGetTableFlow(T& data, DO_FUN fill_fun, OP op)
        {
            RetCode ret;
            
            switch(CurrentType())
            {
            case LuaValueType::Table:
                ret = fill_fun(data, op);
                break;
            case LuaValueType::Nil:
                ret = RetCode::NotFound;
                break;
            default:
                ret = RetCode::TypeError;
                break;
            }
            DoDisgardTop();
            return ret;
        }

        /**
         * @param len_fix input table length, and return real need length
         */
        template<typename ARRAY>
        RetCode FillArrayInplaceFromTable(ARRAY& arr, std::function<size_t(size_t)> len_fix)
        {
            RetCode ret = RetCode::OK;
            size_t len = luaL_len(L_, -1);
            size_t need_len = len_fix(len);
            for (int i = 0; i < std::min(len, need_len); i++)
            {
                // the index in lua table is started from 1
                RetCode temp_ret = At(i + 1).GetTo(arr[i]);
                if (temp_ret != RetCode::OK)
                {
                    if(temp_ret != RetCode::NotFound)//not found is not an Error in non strict situation
                        return temp_ret;
                    ret = RetCode::NotFound;
                }
            }
            if(need_len > len)
                return RetCode::NotFound;
            return ret;
        }

        template <typename T>
        RetCode GetArrayInplace(T& arr, std::function<size_t(size_t)> len_fix)
        {
            using namespace std::placeholders;
            return CommonGetTableFlow(arr, std::bind(&LuaCfgBase::FillArrayInplaceFromTable<T>, this, _1, _2), len_fix);
		}

		template <typename T, typename OP>
        RetCode FillSimpleContainerFromTable(T& container, OP op)
        {
            if (lua_checkstack(L_, 2))
            {
                T c_temp;
			    lua_pushnil(L_);  // first key
                while(lua_next(L_, -2) != 0)
                {
					m_type_stack.push(static_cast<LuaValueType>(lua_type(L_, -1)));
				    typename T::value_type val;
                    auto ret = GetTo(val);
                    if (ret != RetCode::OK)
                    {
						lua_pop(L_, 1);//pop the key
                        return ret;
                    }
					op(c_temp, std::move(val));
				}
				container = std::move(c_temp);
                return RetCode::OK;
            }
			return RetCode::BadAlloc;
        }

        /**
		 * for containers with insert/push/insert_after method
         */
		template <typename T, typename OP>
        RetCode GetSimpleContainer(T& c, OP op)
        {
            using namespace std::placeholders;
            return CommonGetTableFlow(c, std::bind(&LuaCfgBase::FillSimpleContainerFromTable<T, OP>, this, _1, _2), op);
        }

        /**
		 * pair only support table with two elements.
		 * two formats of table are supported : {<first_value>, <second_value>} {first = <first_value>, second = <second_value>}
         */
		template <typename first_type, typename second_type>
        RetCode FillPairFromTable(std::pair<first_type, second_type>& p)
        {
			//check {"first" = ..., "second" = ...} format first
            if(At("first").CurrentType() != LuaValueType::Nil)
            {
                auto ret = GetTo(p.first);
                if (ret != RetCode::OK)
                    return ret;
                return At("second").GetTo(p.second);
			}
            DoDisgardTop();
			//check {..., ...} format
            if (lua_checkstack(L_, 2))
            {
                std::function<RetCode()> get_fun[] = {
                    [this, &p]()->RetCode { return GetTo(p.first); },
                    [this, &p]()->RetCode { return GetTo(p.second); },
                };
                
			    lua_pushnil(L_);  // first key
                for (int i = 0; i < 2; i++)
                {
                    if (lua_next(L_, -2) == 0)
                        return RetCode::NotFound; //element not found
                    m_type_stack.push(static_cast<LuaValueType>(lua_type(L_, -1)));
                    auto ret = get_fun[i]();
                    if (ret != RetCode::OK)
                    {
                        lua_pop(L_, 1);//pop the key;
                        return ret;
                    }
                }
                lua_pop(L_, 1);//pop the last key;

                return RetCode::OK;
            }
			return RetCode::BadAlloc;
        }

		template <typename first_type, typename second_type>
        RetCode GetPair(std::pair<first_type, second_type>& c)
        {
            using namespace std::placeholders;
            return CommonGetTableFlow(c, std::bind(&LuaCfgBase::FillPairFromTable<first_type, second_type>, this, _1), nullptr);
        }

        template <typename T, size_t N>
        void DoFillTupleElem(T& t, RetCode& ret)
        {
            if(ret != RetCode::OK)
				return;

            if (lua_next(L_, -2) != 0)
            {
                m_type_stack.push(static_cast<LuaValueType>(lua_type(L_, -1)));
                auto& val = std::get<N>(t);
                ret = GetTo(val);
                //in the RetCode::OK case, the key should be popped too 
                //since the last lua_next will not be called, which wound return 0 and pop the key
				//we deal with all the pop case(OK & other except 'NotFound') after all this function return
				if (ret != RetCode::OK)
                    return;
            }
            else
			    ret = RetCode::NotFound;
		}

        /**
		 * for the empty tuple
         */
		template <size_t... Idx>
        RetCode FillTupleFromTable(std::tuple<>& t, std::index_sequence<Idx...>)
        {
			return RetCode::OK;
        }

		template <typename T, size_t... Idx>
        RetCode FillTupleFromTable(T& t, std::index_sequence<Idx...>)
        {
			if (lua_checkstack(L_, 2))
			{
				T t_temp;
				lua_pushnil(L_);  // first key
                //auto ret = FillTupleElem(t_temp, std::index_sequence_for<Args...>{});
			    RetCode ret = RetCode::OK;
                auto dummy = {0, (DoFillTupleElem<T, Idx>(t_temp, ret), 0) ...};
                if (ret != RetCode::NotFound)
                    lua_pop(L_, 1);
                if (ret != RetCode::OK)
                    return ret;
				t = std::move(t_temp);
				return RetCode::OK;
			}
			return RetCode::BadAlloc;
        }

		template <typename ...Args>
        RetCode GetTuple(std::tuple<Args...>& t)
        {
            using namespace std::placeholders;
            return CommonGetTableFlow(t,
                [this](std::tuple<Args...>& t, void*) { return FillTupleFromTable(t, std::index_sequence_for<Args...>{}); },
                nullptr
            );
		}

        template <typename T>
        RetCode FillMapFromTable(T& container, detail::priority_tag<0>)
        {
            if (lua_checkstack(L_, 2))
            {
				//try the other format : {{<key>, <value>}, {{<key>, <value>}}}
			    lua_pushnil(L_);  // first key
                while(lua_next(L_, -2) != 0)
                {
					std::pair<typename T::key_type, typename T::mapped_type> temp_pair;
					m_type_stack.push(static_cast<LuaValueType>(lua_type(L_, -1)));
                    auto ret = GetTo(temp_pair);
                    if (ret != RetCode::OK)
                    {
						lua_pop(L_, 1);//pop the key
                        return ret;
                    }
					container.insert(temp_pair);
				}
                return RetCode::OK;
            }
			return RetCode::BadAlloc;
        }

		template <typename T,
			std::enable_if_t<detail::is_str_key_pair<typename T::value_type>::value, bool> = true
        >
        RetCode FillMapFromTable(T& container, detail::priority_tag<1>)
        {
            auto lua_native_str_key_format = [this, &container]()->RetCode {
                if (lua_checkstack(L_, 2))
                {
                    lua_pushnil(L_);  // first key
                    while (lua_next(L_, -2) != 0)
                    {
                        if (lua_type(L_, -2) != LUA_TSTRING)//check key type
                        {
                            lua_pop(L_, 2);
                            return RetCode::TypeError;
                        }
                        typename T::key_type key;
                        typename T::mapped_type val;

                        m_type_stack.push(static_cast<LuaValueType>(lua_type(L_, -1)));
                        auto ret = GetTo(val);
                        if (ret != RetCode::OK)
                        {
                            lua_pop(L_, 1);//pop the key
                            return ret;
                        }
                        size_t len;
                        const char* temp = lua_tolstring(L_, -1, &len);
                        len = len / sizeof(typename T::key_type::value_type);
                        key.assign(reinterpret_cast<const typename T::key_type::value_type *>(temp), len);
                        container.insert({ std::move(key), std::move(val) });
                    }
                    return RetCode::OK;
                }
                return RetCode::BadAlloc;
            };

            if (lua_native_str_key_format() != RetCode::OK)
                return FillMapFromTable(container, detail::priority_tag<0>{});
            return RetCode::OK;
        }

		template <typename T>
        RetCode GetMapContainer(T& c)
        {
            using namespace std::placeholders;
            T c_temp;
            auto ret = CommonGetTableFlow(c_temp, [this](T& c, void*) {return FillMapFromTable(c, detail::priority_tag<1>{}); }, nullptr);
            if(ret == RetCode::OK)
				c = std::move(c_temp);
            return ret;
        }

		//template function for container filling from table end
		//////////////////////////////////////////////////////////////////////

        /*
        template <typename T, typename OP,
            std::enable_if_t <
			    detail::couldFillInplace<T>::value,
                bool
            > = true
        >
        RetCode FillSimpleContainerInplace(T& container, OP op)
        {
			int table_len = luaL_len(L_, -1);
			container.resize(table_len);
			for (int i = 0; i < table_len; i++)
			{
				auto temp_ret = At(i+1).GetTo(container[i]);
				if (temp_ret != RetCode::OK && temp_ret != RetCode::NotFound)//not found will be ignored
                    return temp_ret;
			}
			return RetCode::OK;
        }

		template <typename T>
        RetCode GetSimpleContainerInplace(T& c)
        {
            using namespace std::placeholders;
            return CommonGetTableFlow(c, std::bind(&LuaCfgBase::FillSimpleContainerInplace<T, void*>, this, _1, _2), nullptr);
        }
        */

        /*
        bool GetGlobal(const char* name, lua_Integer& data)
        {
            GetGlobal2Stack(name);
            return GetInteger(data);
        }

        bool GetGlobal(const char* name, lua_Number& data)
        {
            GetGlobal2Stack(name);
            return GetNumber(data);
        }

        bool GetGlobal(const char* name, std::string& data)
        {
            GetGlobal2Stack(name);
            return GetString(data);
        }

        bool GetTable(const char* name, lua_Integer& data)
        {
            GetTableEntry2Stack(name);
            return GetInteger(data);
        }

        bool GetTable(const char* name, lua_Number& data)
        {
            GetTableEntry2Stack(name);
            return GetNumber(data);
        }

        bool GetTable(const char* name, std::string& data)
        {
            GetTableEntry2Stack(name);
            return GetString(data);
        }
        bool GetTableEntry2Stack(const std::string& name, int type)
        {
            lua_pushstring(L_, name.c_str());
            if(lua_gettable(L_, -2) != type)
            {
                Error("get table entry \"" + name + "\" failed: get " + lua_typename(L_, lua_type(L_, -1)));
                lua_pop(L_, 1);
                return false;
            }
            return true;
        }

        LuaCfgBase& GetGlobalTable(const char* name)
        {
            if(GetGlobal2Stack(name) != LuaValueType::Table)
            {
                Error(std::string("type Error! get type : ") + lua_typename(L_, lua_type(L_, -1)));
                lua_pop(L_, 1);
                return *this;
            }
            m_type_stack.push(LuaValueType::Table);
            return *this;
        }

        bool GetGlobal2Stack(const std::string& name, int type)
        {
            if(lua_getglobal(L_, name.c_str()) != type)
            {
                Error("get global \"" + name + "\" failed: get " + lua_typename(L_, lua_type(L_, -1)));
                lua_pop(L_, 1);
                return false;
            }
            return true;
        }
        */

    private:
        LuaErrorHandler_t m_error_cb = [](const std::string& err){
                std::cout << "Error : " << err << std::endl;
            };

        void Error(const std::string& err) { if(m_error_cb) m_error_cb(err); }

    private:
        friend class LuaHandler;
        LuaCfgBase(lua_State* l) : L_(l){
            m_type_stack.push(LuaValueType::ROOT);
        }
        LuaCfgBase(const LuaCfgBase&) = delete;
        LuaCfgBase& operator=(const LuaCfgBase&) = delete;

    private:
        lua_State *L_ = nullptr;
        ValueTypeStack m_type_stack;
#if DEBUG
        std::string m_last_entry;
#endif
    };
}

namespace gz_cfgio{//namespace begin

    template <typename >
    struct isLuaCfgBase : std::false_type{};

    template <typename T>
    struct isLuaCfgBase<LuaCfgBase<T>> : std::true_type{};

    using LuaCfg = LuaCfgBase<>;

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

    /**
     * for types which have to access the nonpublic members, this should be define inside the TYPE
     * the assignment will terminate when an Error occurs
     * same as GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP_INTRUSIVE(TYPE, GZCFGIOLUA_GROUP_STRICT(...))
     */
#define GZCFGIOLUA_DEFINE_BRIDGE_INTRUSIVE(TYPE, ...) \
    template<typename Cfg, typename std::enable_if_t<gz_cfgio::isLuaCfgBase<Cfg>::value, bool> = false> \
    friend gz_cfgio::RetCode from_lua(TYPE& d, Cfg& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK; GZ_LOOP_CALL(GZCFGIOLUA_FromLuaFunc, __VA_ARGS__) return ret;}

    /**
     * for types which only access the public members
     * the assignment will terminate when an Error occurs
     * same as GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP(TYPE, GZCFGIOLUA_GROUP_STRICT(...))
     */
#define GZCFGIOLUA_DEFINE_BRIDGE(TYPE, ...) \
    template<typename Cfg, typename std::enable_if_t<gz_cfgio::isLuaCfgBase<Cfg>::value, bool> = false> \
    gz_cfgio::RetCode from_lua(TYPE& d, Cfg& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK; GZ_LOOP_CALL(GZCFGIOLUA_FromLuaFunc, __VA_ARGS__) return ret;}

    /**
     * for types which have to access the nonpublic members, this should be define inside the TYPE
     * for the GZCFGIOLUA_GROUP_STRICT group, the assignment would terminate when an Error have occured
     * for the GZCFGIOLUA_GROUP_NONSTRICT group, the assignment errors would be ignored
     */
#define GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP_INTRUSIVE(TYPE, ...) \
    template<typename Cfg, typename std::enable_if_t<gz_cfgio::isLuaCfgBase<Cfg>::value, bool> = false> \
    friend gz_cfgio::RetCode from_lua(TYPE& d, Cfg& cfg){gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK;  __VA_ARGS__ return ret;}

#define GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP(TYPE, ...) \
    template<typename Cfg, typename std::enable_if_t<gz_cfgio::isLuaCfgBase<Cfg>::value, bool> = false> \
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

#endif //INCLUDE_GZ_CFGIO_CFG_AS_LUA_H_
