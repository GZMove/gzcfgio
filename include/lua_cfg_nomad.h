#pragma once

#include <set>
#include <map>
#include <stack>
#include <string>
#include <lua.hpp>

#include "gz_enum_def.h"
#include "lua_cfg_misc.h"

namespace gz_cfgio {
	namespace detail {

        struct LuaValueNode;
        class LuaCfgNomad;

        struct LuaValueNode {
            int stack_index = 0; //index in lua stack
            int ref_count = 0; //reference count
            std::map<std::string, LuaValueNode*> children;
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
			std::map<std::string, LuaValueNode*>::iterator self_iter;
            void SetParentInfo(LuaValueNode* p, std::map<std::string, LuaValueNode*>::iterator iter)
            {
                parent = p;
                self_iter = iter;
			}
			friend class LuaCfgNomad;
        };

        class LuaCfgNomad {
        public:
            /**
             * @brief Create an empty LuaCfgNomad with a lua state.
             */
            static LuaCfgNomad* Create(std::string *error_info = nullptr);

            /**
             * @brief Load a Lua file
             */
            static LuaCfgNomad* LoadFile(const std::string file_path, std::string *error_info = nullptr);

            /**
             * @brief Load a Lua buffer
             */
            static LuaCfgNomad* LoadBuffer(const char* buf, size_t len, std::string *error_info = nullptr);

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
			 * @param name the key (integer key will be convert to string) of the child node
			 * @param [out] child the child node pointer, which will be set to nullptr if any error happens
			 * @param stack_index the stack index in lua stack, if it's greater than 0, the function will use the specified stack node as the child's value,
			 *                    try to get the node from the stack index instead of from the parent node, otherwise, this parameter will be ignored.
			 *                    ensure the value in stack_index is newly pushed to lua stack and is not released yet.
             */
            RetCode GetChild(LuaValueNode* parent, const char* name, LuaValueNode*& child, int stack_index = 0);
            RetCode CreateOrphanFromLuaStack(LuaValueNode*& ret_node, int stack_index);

            RetCode NewKey(const char* name, LuaValueNode*& n);

            template <typename OStream>
            void OutputLuaValue(OStream& os, LuaValueNode* node, const char* indent_unit = nullptr) const
            {
                std::set<const void*> visited;
                if (node->stack_index == 0)
                {
                    lua_pushglobaltable(L_);
                    OutputLuaValueImpl(os, -1, visited, indent_unit, 0);
                    lua_pop(L_, 1);
                }
                else
                {
                    OutputLuaValueImpl(os, node->stack_index, visited, indent_unit, 0);
                }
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
                        os << lua_tointeger(L_, stack_index);
                    }
                    else
                    {
                        os << lua_tonumber(L_, stack_index);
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