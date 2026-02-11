#ifndef CFGIO_LUA_CFG_PIVOT_H_
#define CFGIO_LUA_CFG_PIVOT_H_

#define _HAS_ITERATOR_DEBUGGING 0

#include <map>
#include <stack>
#include <string>
#include <functional>
#include <lua.hpp>

#include "enum_def.h"
#include "type_check.h"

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
			lua_State* const L() noexcept { return L_; }
			LuaValueNode* Root() noexcept { return &global_parent_; }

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

        private:
            LuaCfgNomad(lua_State* L) noexcept;

        private:
            LuaValueNode global_parent_;
            std::stack<LuaValueNode> lua_sync_stack_;
            lua_State* const L_ = nullptr;
        };

	}// namespace detail
}// namespace gz_cfgio
#endif  // CFGIO_LUA_CFG_PIVOT_H_