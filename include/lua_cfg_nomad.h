#pragma once

#include <set>
#include <map>
#include <stack>
#include <cstdint>
#include <string>
#include <utility>
#include <functional>
#include <stdexcept>
#include <cmath>
#include <lua.hpp>

#include "gz_enum_def.h"
#include "lua_cfg_misc.h"

namespace gz_cfgio {
	namespace detail {

        struct LuaValueNode;
        class LuaCfgNomad;

        class LuaKey{
        public:
            LuaKey(int64_t key_value)
                : key_type_(KeyType::Integer)
            {
                key_.integer_key = key_value;
            }

            LuaKey(const char* key_value)
                : key_type_(KeyType::String)
            {
                new (&key_.string_key) std::string(key_value);
            }

            LuaKey(const std::string& key_value)
                : key_type_(KeyType::String)
            {
                new (&key_.string_key) std::string(key_value);
            }

            LuaKey(const LuaKey& other)
                : key_type_(other.key_type_)
            {
                if (key_type_ == KeyType::Integer)
                    key_.integer_key = other.key_.integer_key;
                else
                    new (&key_.string_key) std::string(other.key_.string_key);
            }

            LuaKey(LuaKey&& other) noexcept
                : key_type_(other.key_type_)
            {
                if (key_type_ == KeyType::Integer)
                    key_.integer_key = other.key_.integer_key;
                else
                    new (&key_.string_key) std::string(std::move(other.key_.string_key));
            }

            LuaKey& operator=(const LuaKey& other)
            {
                if (this == &other)
                    return *this;

                this->~LuaKey();
                key_type_ = other.key_type_;
                if (key_type_ == KeyType::Integer)
                    key_.integer_key = other.key_.integer_key;
                else
                    new (&key_.string_key) std::string(other.key_.string_key);

                return *this;
            }

            LuaKey& operator=(LuaKey&& other) noexcept
            {
                if (this == &other)
                    return *this;

                this->~LuaKey();
                key_type_ = other.key_type_;
                if (key_type_ == KeyType::Integer)
                    key_.integer_key = other.key_.integer_key;
                else
                    new (&key_.string_key) std::string(std::move(other.key_.string_key));

                return *this;
            }

            ~LuaKey()
            {
                if (key_type_ == KeyType::String)
                    key_.string_key.~basic_string();
            }

            bool operator<(const LuaKey& other) const
            {
                if (key_type_ != other.key_type_)
                    return key_type_ < other.key_type_;

                if (key_type_ == KeyType::Integer)
                    return key_.integer_key < other.key_.integer_key;

                return key_.string_key < other.key_.string_key;
            }

            bool operator==(const LuaKey& other) const
            {
                if (key_type_ != other.key_type_)
                    return false;

                if (key_type_ == KeyType::Integer)
                    return key_.integer_key == other.key_.integer_key;

                return key_.string_key == other.key_.string_key;
            }

            bool IsInteger() const { return key_type_ == KeyType::Integer; }
            bool IsString() const { return key_type_ == KeyType::String; }
            int64_t IntegerValue() const { return key_.integer_key; }
            const std::string& StringValue() const { return key_.string_key; }
        private:
            enum class KeyType : uint8_t {
                Integer,
                //do not support number key, because of the precision issue
                //Number,
                String
            };

            union KeyStorage{
                int64_t integer_key;
                std::string string_key;
                KeyStorage() {}
                ~KeyStorage() {}
            } key_;
            KeyType key_type_;
        };

        struct LuaValueNode {
            int stack_index = 0; //index in lua stack
            int ref_count = 0; //reference count
            std::map<LuaKey, LuaValueNode*> children;
            //int type;

            // Constructor
            LuaValueNode(int idx)
                : stack_index(idx)
            {
            }

            ~LuaValueNode() noexcept
            {
				//delete self from parent's children map
                if(parent)
				    parent->children.erase(self_iter);
			}
        private:
			LuaValueNode* parent = nullptr;
			std::map<LuaKey, LuaValueNode*>::iterator self_iter;
            void SetParentInfo(LuaValueNode* p, std::map<LuaKey, LuaValueNode*>::iterator iter)
            {
                parent = p;
                self_iter = iter;
			}
			friend class LuaCfgNomad;
        };

        class LuaCfgNomad {
        public:
            /**
             * @brief Create a LuaCfgNomad with a new Lua state.
             * @param[out] error_info Optional destination for a failure message.
             * @param extra_init Optional callback invoked once after the default libraries
             *        are loaded. It borrows the state and must leave it open. Return true
             *        to continue or false to fail initialization. After success, the stack
             *        top is restored. C++ exceptions from the callback propagate.
             * @return An instance owned by the caller, or nullptr on failure.
             */
            static LuaCfgNomad* Create(std::string *error_info = nullptr, std::function<bool(lua_State* const L_)> extra_init = nullptr);

            /**
             * @brief Load and execute a Lua file in a new state.
             * @param file_path Path to the Lua file.
             * @param[out] error_info Optional destination for a failure message.
             * @param extra_init Optional callback with the same contract as Create(). It runs
             *        before the file's directory is prepended to package.path.
             * @return An instance owned by the caller, or nullptr on failure.
             */
            static LuaCfgNomad* LoadFile(const std::string file_path, std::string *error_info = nullptr, std::function<bool(lua_State* const L_)> extra_init = nullptr);

            /**
             * @brief Load and execute a Lua buffer in a new state.
             * @param buf Buffer containing the Lua configuration.
             * @param len Number of bytes in the buffer.
             * @param[out] error_info Optional destination for a failure message.
             * @param extra_init Optional callback with the same contract as Create(). It runs
             *        before the buffer is loaded.
             * @return An instance owned by the caller, or nullptr on failure.
             */
            static LuaCfgNomad* LoadBuffer(const char* buf, size_t len, std::string *error_info = nullptr, std::function<bool(lua_State* const L_)> extra_init = nullptr);

            virtual ~LuaCfgNomad() noexcept;

            void AddRef(LuaValueNode* node) noexcept;

            /**
             * @brief Release a LuaValueNode reference
             */
            void Release(LuaValueNode*& node) noexcept;
			lua_State* const L() const noexcept { return L_; }
			LuaValueNode* Root() noexcept { return &global_parent_; }
			const LuaValueNode* Root() const noexcept { return &global_parent_; }

            /**
			 * @brief Get a child node by name (or existed stack_index) from a parent node
			 * @param parent the parent node
			 * @param key the key of the child node
			 * @param [out] child the child node pointer, which will be set to nullptr if any error happens
			 * @param stack_index the stack index in lua stack, if it's greater than 0, the function will use the specified stack node as the child's value,
			 *                    try to get the node from the stack index instead of from the parent node, otherwise, this parameter will be ignored.
			 *                    ensure the value in stack_index is newly pushed to lua stack and is not released yet.
             */
            RetCode GetChild(LuaValueNode* parent, const LuaKey& key, LuaValueNode*& child, int stack_index = 0);
            RetCode CreateOrphanFromLuaStack(LuaValueNode*& ret_node, int stack_index);

            template <typename OStream>
            void OutputLuaValue(OStream& os, LuaValueNode* node, const char* indent_unit = nullptr) const
            {
                struct RestoreStackTop
                {
                    lua_State* state;
                    int top;
                    ~RestoreStackTop() noexcept { lua_settop(state, top); }
                } restore_stack{L_, lua_gettop(L_)};

                int stack_index = node->stack_index;
                if (stack_index == 0)
                {
                    if (!lua_checkstack(L_, 1))
                        throw std::runtime_error("OutputLuaValue could not reserve Lua stack space");
                    lua_pushglobaltable(L_);
                    stack_index = -1;
                }

                std::set<const void*> visited;
                OutputLuaValueImpl(os, stack_index, visited, indent_unit, 0);
            }

        private:
            LuaCfgNomad(lua_State* L) noexcept;
            bool PrependScriptDirToPackagePath(const std::string& file_path, std::string* error_info);

            template <typename OStream>
            static void OutputIndent(OStream& os, const char* indent_unit, int depth)
            {
                if (indent_unit == nullptr || indent_unit[0] == '\0' || depth <= 0)
                    return;
                for (int i = 0; i < depth; ++i)
                    os << indent_unit;
            }

            template <typename OStream>
            void OutputLuaValueImpl(
                OStream& os,
                int stack_index,
                std::set<const void*>& visited,
                const char* indent_unit,
                int depth
            ) const
            {
                const bool pretty = indent_unit != nullptr && indent_unit[0] != '\0';
                stack_index = lua_absindex(L_, stack_index);
                const int lua_type_id = lua_type(L_, stack_index);
                switch (lua_type_id)
                {
                case LUA_TNIL:
                    os << "nil";
                    break;
                case LUA_TBOOLEAN:
                    os << (lua_toboolean(L_, stack_index) ? "true" : "false");
                    break;
                case LUA_TNUMBER:
                    if (lua_isinteger(L_, stack_index))
                    {
                        auto value = lua_tointeger(L_, stack_index);
                        // Lua parses the positive literal before applying unary minus.
                        if (value == LUA_MININTEGER)
                            os << "(-" << LUA_MAXINTEGER << "-1)";
                        else
                            os << value;
                    }
                    else
                    {
                        auto value = lua_tonumber(L_, stack_index);
                        if (std::isnan(value))
                            os << "(0/0)";
                        else if (std::isinf(value))
                            os << (value > 0 ? "(1/0)" : "(-1/0)");
                        else
                            os << value;
                    }
                    break;
                case LUA_TSTRING:
                {
                    size_t len = 0;
                    const char* str = lua_tolstring(L_, stack_index, &len);
                    detail::output_lua_string(os, str, len);
                    break;
                }
                case LUA_TTABLE:
                {
                    const void* table_ptr = lua_topointer(L_, stack_index);
                    if (visited.find(table_ptr) != visited.end())
                    {
                        os << "{}";
                        break;
                    }

                    constexpr int max_table_depth = 64;
                    if (depth >= max_table_depth)
                        throw std::length_error("OutputLuaValue table nesting exceeds 64 levels");
                    // lua_next keeps the next key and its value on the stack.
                    if (!lua_checkstack(L_, 2))
                        throw std::runtime_error("OutputLuaValue could not reserve Lua stack space");

                    visited.insert(table_ptr);

                    os << "{";
                    bool first = true;
                    lua_pushnil(L_);
                    while (lua_next(L_, stack_index) != 0)
                    {
                        if (!first)
                        {
                            if (pretty)
                                os << ",\n";
                            else
                                os << ", ";
                        }
                        else if (pretty)
                        {
                            os << "\n";
                        }

                        if (pretty)
                            OutputIndent(os, indent_unit, depth + 1);
            
                        if (lua_type(L_, -2) == LUA_TSTRING)
                        {
                            size_t key_len = 0;
                            const char* key = lua_tolstring(L_, -2, &key_len);
                            if (is_lua_identifier(key, key_len))
                            {
                                os.write(key, static_cast<std::streamsize>(key_len));
                                os << " = ";
                            }
                            else
                            {
                                os << "[";
                                detail::output_lua_string(os, key, key_len);
                                os << "] = ";
                            }
                        }
                        else
                        {
                            os << "[";
                            OutputLuaValueImpl(os, -2, visited, indent_unit, depth + 1);
                            os << "] = ";
                        }
            
                        OutputLuaValueImpl(os, -1, visited, indent_unit, depth + 1);
                        lua_pop(L_, 1); // pop value, keep key for lua_next
                        first = false;
                    }

                    if (pretty && !first)
                    {
                        os << "\n";
                        OutputIndent(os, indent_unit, depth);
                    }
                    os << "}";
                    visited.erase(table_ptr);
                    break;
                }
                case LUA_TFUNCTION:
                    os << "function(...) end";
                    break;
                case LUA_TLIGHTUSERDATA:
                case LUA_TUSERDATA:
                case LUA_TTHREAD:
                default:
                    os << "nil";
                    break;
                }
            }

        private:
            lua_State* const L_ = nullptr;
            LuaValueNode global_parent_;
            std::stack<LuaValueNode> lua_sync_stack_;
        };

	}// namespace detail
}// namespace gz_cfgio
