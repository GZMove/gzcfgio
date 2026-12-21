#pragma once

#include <memory>
#include <cmath>
#include <cstring>
#include <functional>
#include <utility>
#include <limits>

#include "lua_cfg_nomad.h"
#include "gz_type_check.h"

// By default, GetInteger accepts only Lua integers.
// Set GZCFGIO_STRICT_INTEGER to 0 to also accept floats and numeric strings
// that lua_tointegerx can convert to lua_Integer (e.g. 1.0 and "42").
// Fractional values such as 1.5 return RetCode::TypeError without truncation.
// In both modes, integers outside the target C++ type's range return RetCode::OutOfRange.
#ifndef GZCFGIO_STRICT_INTEGER
#define GZCFGIO_STRICT_INTEGER 1
#endif

namespace gz_cfgio {
    // Specialize for a non-default-constructible T with T operator()(const LuaCfgIo&).
    // Use Get<Args>() on the same node to record conversion errors in ErrorCode().
    template <typename T>
    struct LuaCfgIoFactory;

    class LuaCfgIo {
    public:
        /**
         * @brief Create a configuration without executing a Lua script.
         * @param[out] error_info Optional destination for a failure message.
         * @param extra_init Optional callback invoked once after the base, package, and string
         *        libraries are loaded. Use it to register additional libraries, functions, or
         *        globals. The Lua state is borrowed for the call and must stay open.
         *        Return true to continue or false to fail initialization. The stack top is
         *        restored after success. C++ exceptions from the callback propagate.
         * @return The root configuration on success, or an invalid object on failure.
         */
        static LuaCfgIo New(std::string *error_info = nullptr, std::function<bool(lua_State* const L_)> extra_init = nullptr);

        /**
         * @brief Load and execute a Lua configuration file.
         * @param file_path Path to the configuration file.
         * @param[out] error_info Optional destination for a failure message.
         * @param extra_init Optional callback with the same contract as New(). It runs before
         *        the file's directory is prepended to package.path and before the file is loaded.
         * @return The root configuration on success, or an invalid object on failure.
         */
        static LuaCfgIo LoadFile(const std::string& file_path, std::string *error_info = nullptr, std::function<bool(lua_State* const L_)> extra_init = nullptr);

        /**
         * @brief Load and execute a Lua configuration from a buffer.
         * @param buf Buffer containing the Lua configuration.
         * @param len Number of bytes in the buffer.
         * @param[out] error_info Optional destination for a failure message.
         * @param extra_init Optional callback with the same contract as New(). It runs before
         *        the buffer is loaded.
         * @return The root configuration on success, or an invalid object on failure.
         */
        static LuaCfgIo LoadBuffer(const char* buf, size_t len, std::string *error_info = nullptr, std::function<bool(lua_State* const L_)> extra_init = nullptr);

        LuaCfgIo() = default;
		LuaCfgIo(const LuaCfgIo& other) = delete;
        LuaCfgIo(LuaCfgIo&& other) noexcept;
        LuaCfgIo& operator=(const LuaCfgIo& other) = delete;
        LuaCfgIo& operator=(LuaCfgIo&& other) noexcept;

        ~LuaCfgIo() noexcept
        {
            Release();
        }

        void Release() noexcept;

        /**
         * @brief Get a node by path from the current node, the path is a string whose syntax structure is similar to the way Lua accesses table members
         * for example :
         * @code{.lua}
         * global_var = {a = {b = {[1] = {["2a"] = "value"}}}, b = "value2"}
         * @endcode
         * @code {.cpp}
         * const char* buf = R"(
         * global_var = {a = {b = {[1] = {["2a"] = "value"}}}}
         * )";
         * size_t len = strlen(buf);
         * LuaCfgIo cfg = LuaCfgIo::LoadBuffer(buf, len);
         * LuaCfgIo a = cfg.At("global_var").At("a");
         * //Suppose the current node(which is the caller LuaCfgIo object) is `a`, if you want get the node "value", 
         * //you could use AtPath("b[1]['2a']") or AtPath("b[1].\"2a\"") or AtPath("['b'][1]['2a']")
         * auto value_node = a.AtPath("b[1]['2a']");
         * //one can also get the node "value2" by using AtPath("/global_var.b");
         * //if the path starts with '/', addressing starts from the global root.
         * auto value2_node = cfg.AtPath("/global_var.b");
         * @endcode
         * Numeric keys must be exact int64_t values. Decimal fractions and exponents
         * are accepted when the result is integral (e.g. [1.0] or [1.53e3]).
         * Plain integer keys also support hexadecimal and octal notation.
         * @param path the path of the child node, which is very similar to the way Lua accesses table members
         * @return the child node
         */
        LuaCfgIo AtPath(const std::string& path) const;
        LuaCfgIo At(int64_t index) const;

        template <typename T,
            std::enable_if_t<std::is_unsigned<T>::value, bool> = true
        >
        LuaCfgIo At(T index) const
        {
            if(!Good())
                return LuaCfgIo(error_code_);

            if (index > std::numeric_limits<int64_t>::max())
                return LuaCfgIo(RetCode::OutOfRange);

            return At(static_cast<int64_t>(index));
        }

        LuaCfgIo At(const std::string& name) const;

        // Reject floating-point keys before they can convert to an integer index.
        template <typename T, std::enable_if_t<std::is_floating_point<T>::value, int> = 0>
        LuaCfgIo At(T) const = delete;

        bool Good() const noexcept
        {
            return error_code_ == RetCode::OK;
        }

        RetCode ErrorCode() const noexcept
        {
            return error_code_;
        }

        LuaValueType LuaType() const noexcept
        {
            return type_;
		}
        /**
         * for the types which have defined specific from_lua function
         */
        template <typename T,
            std::enable_if_t<
            detail::has_from_lua<T>::value,
            bool
            > = true
        >
        RetCode GetTo(T& data) const
        {
            if(type_ == LuaValueType::NONE || type_ == LuaValueType::Nil)
				return error_code_ == RetCode::OK ? RetCode::NotFound : error_code_;
            return from_lua(data, *this);
        }

        template <typename T,
            std::enable_if_t<
            !detail::has_from_lua<T>::value,
            bool
            > = true
        >
        RetCode GetTo(T& data) const
        {
            if(type_ == LuaValueType::NONE || type_ == LuaValueType::Nil)
				return error_code_ == RetCode::OK ? RetCode::NotFound : error_code_;
			return GetToImpl(data);
        }

        template <typename T,
            std::enable_if_t < std::is_default_constructible<T>::value, bool> = true
        >
        auto Get() const -> decltype(std::declval<LuaCfgIo>().GetTo(std::declval<T&>()), T())
        {
            T data{};
            auto ret = GetTo(data);
            if (ret != RetCode::OK)
				error_code_ = ret;
            return data;
        }

        template <typename T,
            std::enable_if_t<!std::is_default_constructible<T>::value, bool> = true
        >
        auto Get() const
            -> std::enable_if_t<std::is_same<decltype(LuaCfgIoFactory<T>{}(*this)), T>::value, T>
        {
            return LuaCfgIoFactory<T>{}(*this);
        }

        template <typename T>
        operator T() const
        {
            return Get<T>();
        }

        /**
         * @brief Write the current value as Lua source.
         * @note The caller controls numeric formatting, including precision and integer base.
         * For float round trips, use the classic locale, std::defaultfloat, std::showpoint
         * and std::setprecision(std::numeric_limits<lua_Number>::max_digits10).
         * @throws std::length_error If serialization would expand more than 64 nested tables.
         * @throws std::runtime_error If the required Lua stack space cannot be reserved.
         * @note The Lua stack is restored on C++ exceptions. The stream may contain partial output.
         */
        template <typename OStream>
        void OutputLuaValue(OStream& os, const char* indent_unit = nullptr) const
        {
            if (!Good() || lua_nomad_ == nullptr || node_ == nullptr)
            {
                os << "nil";
                return;
            }
        
            lua_nomad_->OutputLuaValue(os, node_, indent_unit);
        }

    private:
        LuaCfgIo(std::shared_ptr<detail::LuaCfgNomad> p, detail::LuaValueNode* node);
        LuaCfgIo(RetCode err_code);

        LuaCfgIo AtImpl(const detail::LuaKey& key, int stack_index = 0) const;
        LuaCfgIo CreateOrphanFromStack(int stack_index) const;

        template <typename Integer,
            std::enable_if_t<
                std::is_integral<Integer>::value,
                bool
            > = true
        >
        RetCode GetInteger(Integer & data) const
        {
            auto L = lua_nomad_->L();
            auto const stack_index = node_->stack_index;
            #if GZCFGIO_STRICT_INTEGER
            if (lua_isinteger(L, stack_index))
            {
                auto read_int = lua_tointeger(L, stack_index);
            #else
            if (lua_isnumber(L, stack_index))
            {
                int success = 0;
                auto read_int = lua_tointegerx(L, stack_index, &success);
                if(!success)
                    return RetCode::TypeError;
            #endif
                using Limits = std::numeric_limits<Integer>;
                if (Limits::is_signed)
                {
                    if (read_int < Limits::min() || read_int > Limits::max())
                        return RetCode::OutOfRange;
                }
                else
                {
                    if (read_int < 0 ||
                        static_cast<uint64_t>(read_int) > Limits::max())
                        return RetCode::OutOfRange;
                }
                data = static_cast<Integer>(read_int);
                return RetCode::OK;
            }
            //else if (lua_isnil(L, stack_index_))
             //   return RetCode::NotFound;
            else
            {
                return RetCode::TypeError;
            }
        }

        template <typename Enum,
            std::enable_if_t<
                std::is_enum<Enum>::value,
                bool
            > = true
        >
        RetCode GetInteger(Enum& data) const
        {
            using Underlying = std::underlying_type_t<Enum>;
            Underlying value;
            auto rc = GetInteger(value);
            if(rc == RetCode::OK)
                data = static_cast<Enum>(value);
            return rc;
        }

        template <typename Float,
            std::enable_if_t<
                std::is_floating_point<Float>::value,
                bool
            > = true
        > 
        RetCode GetNumber(Float& data) const
        {
            auto L = lua_nomad_->L();
            auto const stack_index = node_->stack_index;
            if (lua_isnumber(L, stack_index))
            {
                auto value = lua_tonumber(L, stack_index);
                using Limits = std::numeric_limits<Float>;

                // Preserving NaN and signed infinities requires IEEE 754 support
                // in both lua_Number and Float. Only finite values are range-checked.
                if (std::isfinite(value) &&
                    (value < Limits::lowest() || value > Limits::max()))
                    return RetCode::OutOfRange;

                data = static_cast<Float>(value);
                return RetCode::OK;
            }
            //else if (lua_isnil(L, stack_index_))
             //   return RetCode::NotFound;
            else
                return RetCode::TypeError;
        }

        template<typename C, typename T, typename A>
        RetCode GetString(std::basic_string<C, T, A>& data) const
        {
            auto L = lua_nomad_->L();
            //for Number can be trade as string, (lua_isstring return true), identify type by CurrentType() instead of lua_isstring
            switch (type_)
            {
            case LuaValueType::String:
            {
                size_t len;
                const char* temp = lua_tolstring(L, node_->stack_index, &len);
                len = len / sizeof(typename std::basic_string<C, T, A>::value_type);
                data.assign(reinterpret_cast<const typename std::basic_string<C, T, A>::value_type*>(temp), len);
                return RetCode::OK;
            }
            //case LuaValueType::Nil://lua_isnil(L, index)
             //   return RetCode::NotFound;
            default:
                return RetCode::TypeError;
            }
        }
        
        //////////////////////////////////////////////////////////////////////
		//GetToImpl implementations
        /**
         * for string type
         */
        template <typename C, typename T, typename A>
        RetCode GetToImpl(std::basic_string<C, T, A>& data) const
        {
            return GetString(data);
        }

        /**
         * for floating point type
         */
        template <typename T,
            std::enable_if_t<
                std::is_floating_point<T>::value,
                bool
            > = true
        >
        RetCode GetToImpl(T& data) const
        {
			return GetNumber(data);
        }

        RetCode GetToImpl(bool& data) const
        {
            if (type_ != LuaValueType::Boolean)
                return GetInteger(data);

            data = lua_toboolean(lua_nomad_->L(), node_->stack_index) != 0;
            return RetCode::OK;
        }

        /**
         * for integer type, and, enums without enum_map defined
         */
        template <typename T,
            std::enable_if_t<
                std::is_integral<T>::value
                    || (std::is_enum<T>::value && !detail::has_enum_map<T>::value),
                bool
            > = true
        >
        RetCode GetToImpl(T& data) const
        {
			return GetInteger(data);
        }

        /**
         * for enum type with enum_map defined
         */
        template <typename T,
            std::enable_if_t<
                detail::has_enum_map<T>::value,
                bool
            > = true
        >
        RetCode GetToImpl(T& data) const
        {
            switch (type_)
            {
            case LuaValueType::Number:
                return GetInteger(data);
			case LuaValueType::String:
            {
                std::string temp;
                auto ret = GetString(temp);
                if (ret == RetCode::OK)
                {
                    const char* temp_str = temp.c_str();
                    if(enum_map(data, temp_str, EnumStrQuery::Str2Enum) != RetCode::OK)
                        return RetCode::NotMatch;
                    return RetCode::OK;
                }
                return ret;
            }
            default:
				return RetCode::TypeError;
            }
        }

        /**
		 * for normal C-style array
         */
        template <typename T, size_t N>
        RetCode GetToCArray(T(&arr)[N], detail::priority_tag<0>) const
        {
			if (type_ == LuaValueType::Table)
            {
                return FillArrayInplaceFromTable(arr, [](size_t) { return N; });
            }
            return RetCode::TypeError;
        }

        /**
		 * for character C-style array
         */
        template <typename T, size_t N,
			std::enable_if_t<detail::is_character<T>, bool> = true
        >
        RetCode GetToCArray(T(&arr)[N], detail::priority_tag<1>) const
        {
            auto L = lua_nomad_->L();
            if (type_ == LuaValueType::String)
            {
                size_t len;
                const char* temp = lua_tolstring(L, node_->stack_index, &len);
                len = len > (N * sizeof(arr[0])) ? (N * sizeof(arr[0])) : len;
                memcpy(arr, temp, len);
                len = (len + sizeof(arr[0]) - 1) / sizeof(arr[0]);
                if (len < N)
                    arr[len] = 0;
				return RetCode::OK;
            }

			return GetToCArray(arr, detail::priority_tag<0>{});
        }

        /**
         * for array
         */
        template <typename T, size_t N>
        RetCode GetToImpl(T(&arr)[N]) const
        {
			return GetToCArray(arr, detail::priority_tag<1>{});
        }

        template <typename T, size_t N>
        RetCode GetToImpl(std::array<T, N>& arr) const
        {
            //return GetArrayInplace(arr, [](size_t) { return N; });
            using namespace std::placeholders;
            return CommonGetTableFlow(arr, std::bind(&LuaCfgIo::FillArrayInplaceFromTable<std::array<T, N>>, this, _1, _2), [](size_t) { return N; });
        }

        /**
         * for std::pair
         */
        template <typename first_type, typename second_type>
        RetCode GetToImpl(std::pair<first_type, second_type>& p) const
        {
            //GetPair(p);
            using namespace std::placeholders;
            return CommonGetTableFlow(p, std::bind(&LuaCfgIo::FillPairFromTable<first_type, second_type>, this, _1), nullptr);
        }

        /**
         * for std::tuple
         */
        template <typename... Args>
        RetCode GetToImpl(std::tuple<Args...>& t) const
        {
            //GetTuple(t);
            using namespace std::placeholders;
            return CommonGetTableFlow(t,
                [this](std::tuple<Args...>& t, void*) { return FillTupleFromTable(t, std::index_sequence_for<Args...>{}); },
                nullptr
            );
        }

        template <typename C,
            std::enable_if_t<
            detail::has_insert_const_iterator_hint<C>::value,
            bool
            > = true
        >
        RetCode GetToContainerWithInsert(C& c, detail::priority_tag<0>) const
        {
            return GetSimpleContainer(c, [](C& c, typename C::value_type&& v) { c.insert(c.end(), std::forward<typename C::value_type>(v)); });
        }

        template <typename C,
            std::enable_if_t<
            detail::has_insert_rvalue<C>::value,
            bool
            > = true
        >
        RetCode GetToContainerWithInsert(C& c, detail::priority_tag<1>) const
        {
            return GetSimpleContainer(c, [](C& c, typename C::value_type&& v) { c.insert(std::forward<typename C::value_type>(v)); });
        }

        /**
         * for containers with insert method
         */
        template <typename T,
            std::enable_if_t<
            detail::has_insert<T>::value && !detail::is_std_map_like<T>::value,
            bool
            > = true
        >
        RetCode GetToImpl(T& c) const
        {
            return GetToContainerWithInsert(c, detail::priority_tag<1>{});
        }

        /**
         * for containers with push method
         */
        template <typename T,
            std::enable_if_t<
            !detail::has_insert<T>::value&& detail::has_push<T>::value,
            bool
            > = true
        >
        RetCode GetToImpl(T& c) const
        {
            return GetSimpleContainer(c, [](T& c, typename T::value_type&& v) { c.push(std::forward<typename T::value_type>(v)); });
        }

        /**
         * for forward_list with insert_after method
         */
        template <typename T,
            std::enable_if_t<
            !detail::has_insert<T>::value
            && !detail::has_push<T>::value
            && detail::has_insert_after<T>::value,
            bool
            > = true
        >
        RetCode GetToImpl(T& c) const
        {
            auto it = c.end();
            bool it_init = false;
            return GetSimpleContainer(c, [&it, &it_init](T& c, typename T::value_type&& v) {
                if (it_init == false) {
                    it = c.before_begin();
                    it_init = true;
                }
                it = c.insert_after(it, std::forward<typename T::value_type>(v));
                }
            );
        }

        /**
         * for map-like containers
         */
        template <typename T,
            std::enable_if_t<
            detail::is_std_map_like<T>::value,
            bool
            > = true
        >
        RetCode GetToImpl(T& m) const
        {
            return GetMapContainer(m);
        }

        template<typename T, typename DO_FUN, typename OP>
        RetCode CommonGetTableFlow(T& data, DO_FUN fill_fun, OP op) const
        {
            RetCode ret;

            switch (type_)
            {
            case LuaValueType::Table:
                ret = fill_fun(data, op);
                break;
                /*
            case LUA_TNIL:
                ret = RetCode::NotFound;
                break;
                */
            default:
                ret = RetCode::TypeError;
                break;
            }
            return ret;
        }

        template<typename ARRAY>
        RetCode FillArrayInplaceFromTable(ARRAY& arr, std::function<size_t(size_t)> len_fix) const
        {
            auto L = lua_nomad_->L();
            RetCode ret = RetCode::OK;
            size_t len = luaL_len(L, node_->stack_index);
            size_t need_len = len_fix(len);
            for (int i = 0; i < int(std::min(len, need_len)); i++)
            {
                // the index in lua table is started from 1
                RetCode temp_ret = At(i + 1).GetTo(arr[i]);
                if (temp_ret != RetCode::OK)
                {
                    if (temp_ret != RetCode::NotFound)//not found is not an Error in non strict situation
                        return temp_ret;
                    ret = RetCode::NotFound;
                }
            }
            if (need_len > len)
                return RetCode::NotFound;
            return ret;
        }

        /**
         * pair only support table with two elements.
         * two formats of table are supported : {<first_value>, <second_value>} {first = <first_value>, second = <second_value>}
         */
        template <typename first_type, typename second_type>
        RetCode FillPairFromTable(std::pair<first_type, second_type>& p) const
        {
            auto L = lua_nomad_->L();
            //check {"first" = ..., "second" = ...} format first
            LuaCfgIo child = At("first");
            if (child.Good())
            {
                auto ret = child.GetTo(p.first);
                if (ret != RetCode::OK)
                    return ret;
                return At("second").GetTo(p.second);
            }

			//check {..., ...} format
            /*
            auto ret = At(1).GetTo(p.first);
            if (ret == RetCode::OK)
                return At(2).GetTo(p.second);
            return ret;
            */
            if (lua_checkstack(L, 2))
            {
                std::function<RetCode(LuaCfgIo&&)> get_fun[] = {
                    [this, &p](LuaCfgIo&& cfgio)->RetCode { return cfgio.GetTo(p.first); },
                    [this, &p](LuaCfgIo&& cfgio)->RetCode { return cfgio.GetTo(p.second); },
                };

                lua_pushnil(L);  // first key
                LuaCfgIo key_keeper = CreateOrphanFromStack(lua_gettop(L));
                for (int i = 0; i < 2; i++)
                {
                    if (lua_next(L, node_->stack_index) == 0)
                        return RetCode::NotFound; //element not found
                    //lua_nomad_->GetChild
					int stack_top = lua_gettop(L);
					auto ret = get_fun[i](CreateOrphanFromStack(stack_top));
                    if (ret != RetCode::OK)
                        return ret;
					//lua_settop(L, stack_top - 1);//pop the value in case of stack_top was not referenced by AtImpl
                }
                //lua_pop(L, 1);//pop the last key;

                return RetCode::OK;
            }
            return RetCode::BadAlloc;
        }

        template <typename T, size_t N>
        void DoFillTupleElem(T& t, RetCode& ret) const
        {
            if (ret != RetCode::OK)
                return;

            auto L = lua_nomad_->L();
            if (lua_next(L, node_->stack_index) != 0)
            {
                auto& val = std::get<N>(t);
				int stack_top = lua_gettop(L);
				ret = CreateOrphanFromStack(stack_top).GetTo(val);
                if (ret != RetCode::OK)
                    return;
				lua_settop(L, stack_top - 1);//pop the value in case of stack_top was not referenced by AtImpl
            }
            else
                ret = RetCode::NotFound;
        }

        /**
         * for the empty tuple
         */
        template <size_t... Idx>
        RetCode FillTupleFromTable(std::tuple<>& t, std::index_sequence<Idx...>) const
        {
            return RetCode::OK;
        }

        template <typename T, size_t... Idx>
        RetCode FillTupleFromTable(T& t, std::index_sequence<Idx...>) const
        {
            auto L = lua_nomad_->L();
            if (lua_checkstack(L, 2))
            {
                //T t_temp;
				int stack_top_backup = lua_gettop(L);
                lua_pushnil(L);  // first key
                LuaCfgIo key_keeper = CreateOrphanFromStack(lua_gettop(L));
                //auto ret = FillTupleElem(t_temp, std::index_sequence_for<Args...>{});
                RetCode ret = RetCode::OK;
                auto dummy = { 0, (DoFillTupleElem<T, Idx>(t, ret), 0) ... };
                key_keeper.Release();
				lua_settop(L, stack_top_backup);//pop all the keys and values
                if (ret != RetCode::OK)
                    return ret;
                //t = std::move(t_temp);
                return RetCode::OK;
            }
            return RetCode::BadAlloc;
        }

        template <typename T, typename OP>
        RetCode FillSimpleContainerFromTable(T& container, OP op) const
        {
            auto L = lua_nomad_->L();
            if (lua_checkstack(L, 2))
            {
                //T c_temp;
                container = T{};
				auto const stack_index = node_->stack_index;
                lua_pushnil(L);  // first key
                LuaCfgIo key_keeper = CreateOrphanFromStack(lua_gettop(L));
                while (lua_next(L, stack_index) != 0)
                {
                    typename T::value_type val;
					int stack_top = lua_gettop(L);
					auto ret = CreateOrphanFromStack(stack_top).GetTo(val);
                    if (ret != RetCode::OK)
                    {
						//lua_settop(L, stack_top_backup);
                        return ret;
                    }
					//lua_settop(L, stack_top - 1);//pop the value in case of stack_top was not referenced by AtImpl
                    op(container, std::move(val));
                }
                //container = std::move(c_temp);
                return RetCode::OK;
            }
            return RetCode::BadAlloc;
        }

        /**
         * for containers with insert/push/insert_after method
         */
        template <typename T, typename OP>
        RetCode GetSimpleContainer(T& c, OP op) const
        {
            using namespace std::placeholders;
            return CommonGetTableFlow(c, std::bind(&LuaCfgIo::FillSimpleContainerFromTable<T, OP>, this, _1, _2), op);
        }

        template <typename T>
        RetCode FillMapFromTable(T& container, detail::priority_tag<0>) const
        {
            auto L = lua_nomad_->L();
            if (lua_checkstack(L, 2))
            {
                //try the other format : {{<key>, <value>}, {{<key>, <value>}}}
				//int stack_top_backup = lua_gettop(L);
				auto const stack_index = node_->stack_index;
                lua_pushnil(L);  // first key
                LuaCfgIo key_keeper = CreateOrphanFromStack(lua_gettop(L));
                while (lua_next(L, stack_index) != 0)
                {
                    std::pair<typename T::key_type, typename T::mapped_type> temp_pair;
					int stack_top = lua_gettop(L);
					auto ret = CreateOrphanFromStack(stack_top).GetTo(temp_pair);
                    if (ret != RetCode::OK)
                    {
						//lua_settop(L, stack_top_backup);
                        return ret;
                    }
					//lua_settop(L, stack_top - 1);//pop the value in case of stack_top was not referenced by AtImpl
                    container.insert(std::move(temp_pair));
                }
                return RetCode::OK;
            }
            return RetCode::BadAlloc;
        }

        template <typename T,
            std::enable_if_t<detail::is_str_key_pair<typename T::value_type>::value, bool> = true
        >
        RetCode FillMapFromTable(T& container, detail::priority_tag<1>) const
        {
            auto lua_native_str_key_format = [this, &container]()->RetCode {
                auto L = lua_nomad_->L();
                if (lua_checkstack(L, 2))
                {
					int stack_top_backup = lua_gettop(L);
					auto const stack_index = node_->stack_index;
                    lua_pushnil(L);  // first key
                    LuaCfgIo key_keeper = CreateOrphanFromStack(lua_gettop(L));
                    while (lua_next(L, stack_index) != 0)
                    {
                        if (lua_type(L, -2) != LUA_TSTRING)//check key type
                        {
							lua_settop(L, stack_top_backup);
                            return RetCode::TypeError;
                        }
                        typename T::key_type key;
                        typename T::mapped_type val;

						int stack_top = lua_gettop(L);
						auto ret = CreateOrphanFromStack(stack_top).GetTo(val);
                        if (ret != RetCode::OK)
                        {
							//lua_settop(L, stack_top_backup);
                            return ret;
                        }
						//lua_settop(L, stack_top - 1);//pop the value in case of stack_top was not referenced by AtImpl
                        size_t len;
                        const char* temp = lua_tolstring(L, -1, &len);
                        len = len / sizeof(typename T::key_type::value_type);
                        key.assign(reinterpret_cast<const typename T::key_type::value_type*>(temp), len);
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
        RetCode GetMapContainer(T& c) const
        {
            using namespace std::placeholders;
            T c_temp;
            auto ret = CommonGetTableFlow(c_temp, [this](T& c, void*) {return FillMapFromTable(c, detail::priority_tag<1>{}); }, nullptr);
            if (ret == RetCode::OK)
                c = std::move(c_temp);
            return ret;
        }

        template <typename T,
            std::enable_if_t<std::is_default_constructible<T>::value, bool> = true
        >
        RetCode GetToImpl(std::unique_ptr<T>& data) const
        {
			auto temp = std::make_unique<T>();
			auto ret = GetTo(*temp);
			if (ret == RetCode::OK)
				data = std::move(temp);
			return ret;
		}

        template <typename T,
            std::enable_if_t<!std::is_default_constructible<T>::value, bool> = true
        >
        RetCode GetToImpl(std::unique_ptr<T>& data) const
        {
            if (!Good())
                return ErrorCode();

            auto value = Get<T>();
            auto ret = ErrorCode();
            if (ret == RetCode::OK)
                data = std::make_unique<T>(std::move(value));
            return ret;
        }

        template <typename T>
        RetCode GetToImpl(std::atomic<T>& data) const
        {
            T temp;
            auto ret = GetTo(temp);
            if(ret == RetCode::OK)
                data.store(temp);
			return ret;
		}

        /**
		 * get a string from lua number or lua string,
         * the difference between this function and lua_tostring is that this function will not change the type in lua stack
         */
        std::string LuaValueToString(int stack_index) const;

    private:
        std::shared_ptr<detail::LuaCfgNomad> lua_nomad_;
        detail::LuaValueNode* node_ = nullptr;
        mutable RetCode error_code_ = RetCode::Invalid;
		LuaValueType type_ = LuaValueType::NONE;
		//lua_State* L = nullptr; //cache the lua_State pointer
		//int stack_index_ = 0; //cache the stack index

#ifdef GZ_CFGIO_LUACFGIO_ENABLE_TEST 
		friend class ::LuaCfgIoTestHelper;
#endif
    };

}// namespace gz_cfgio
