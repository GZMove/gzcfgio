#ifndef CFGIO_LUA_CFG_PIVOT_H_
#define CFGIO_LUA_CFG_PIVOT_H_

#define _HAS_ITERATOR_DEBUGGING 0

#include <map>
#include <string>
#include <functional>
#include <lua.hpp>

#include "enum_def.h"
#include "type_check.h"


namespace gz_cfgio {
	namespace detail {

        struct LuaTreeNode;
        typedef std::map<std::string, LuaTreeNode> ChildrenContainer;
        typedef ChildrenContainer::iterator ChildrenIterator;

        struct LuaTreeNode {
            ChildrenIterator parent;
            int stack_index = 0; //index in lua stack
            int ref_count = 0; //reference count
            ChildrenContainer children;
            ChildrenIterator stack_prev; //previous node in stack order
            int type;

            // Constructor
            LuaTreeNode(const ChildrenIterator& p, int t, int idx = -1)
                : parent(p), type(t), stack_index(idx), ref_count(0), stack_prev(children.end()) {
            }
        };

        //typedef LuaTreeNode* LuaTreeNodeHandle;
        class LuaTreeNodeHandle {
        public:
			LuaTreeNodeHandle() = default;
            LuaTreeNodeHandle(const ChildrenIterator& iter) : iter_(iter) {}

            operator bool() const { return iter_ != ChildrenIterator(); }
            LuaTreeNode* operator->() { return &(iter_->second); }
            const LuaTreeNode* operator->() const { return &(iter_->second); }
            explicit operator LuaTreeNode* () { return operator bool() ? &iter_->second : nullptr; }
            explicit operator ChildrenIterator() { return iter_; }
            bool operator==(const LuaTreeNodeHandle& other) const { return iter_ == other.iter_; }

            void Reset() { iter_ = ChildrenIterator(); }
            //void SetIter(ChildrenIterator iter) { iter_ = iter; }
            int GetStackIndex() const
            {
                return operator bool() ? iter_->second.stack_index : 0;
			}

        private:
            ChildrenIterator iter_;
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

            void AddRef(LuaTreeNodeHandle& node) noexcept;

            /**
             * @brief Release a LuaTreeNode reference
             */
            void Release(LuaTreeNodeHandle& node) noexcept;
			lua_State* const L() noexcept { return L_; }

            RetCode GetChild(LuaTreeNodeHandle parent, const char* name, LuaTreeNodeHandle& child, int stack_index = 0);
            RetCode CreateAnOrphan(LuaTreeNodeHandle& ret_node, int stack_index);

            LuaTreeNodeHandle NewKey(const char* name);

        private:
            LuaCfgNomad(lua_State* L) noexcept;
            void InsertStackOrder(LuaTreeNodeHandle& n);

        private:
            ChildrenContainer global_;
            LuaTreeNodeHandle stack_top_;
            lua_State* const L_ = nullptr;
        };

	}// namespace detail
}// namespace gz_cfgio
#endif  // CFGIO_LUA_CFG_PIVOT_H_