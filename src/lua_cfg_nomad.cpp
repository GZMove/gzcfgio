
#include "lua_cfg_nomad.h"

using namespace gz_cfgio;
using namespace gz_cfgio::detail;

LuaCfgNomad* LuaCfgNomad::Create(std::string* error_info)
{
    lua_State* L = luaL_newstate();
    if (!L) {
        if (error_info) {
            *error_info = "Failed to create Lua state";
        }
        return nullptr;
    }

    // Create a new LuaCfgNomad instance
    LuaCfgNomad* pivot = nullptr;
    try {
        pivot = new LuaCfgNomad(L);
    }
    catch (...)
    {
        if (error_info) {
            *error_info = "Failed to create LuaCfgNomad instance";
        }
        lua_close(L);
        return nullptr;
    }

    // Initialize the Lua state
    luaL_openlibs(L);

    return pivot;
}

LuaCfgNomad* LuaCfgNomad::LoadFile(const std::string file_path, std::string* error_info)
{
    auto pivot = Create(error_info);
    if (!pivot)
        return nullptr;

    if (luaL_loadfilex(pivot->L_, file_path.c_str(), nullptr) != LUA_OK) {
        if (error_info) {
            *error_info = std::string("Failed to load Lua file: ") + lua_tostring(pivot->L_, -1);
        }
        delete pivot;
        return nullptr;
    }

    if (lua_pcall(pivot->L_, 0, 0, 0) != LUA_OK) {
        if (error_info) {
            *error_info = std::string("Failed to execute Lua file: ") + lua_tostring(pivot->L_, -1);
        }
        delete pivot;
        return nullptr;
    }

    return pivot;
}

LuaCfgNomad* LuaCfgNomad::LoadBuffer(const char* buf, size_t len, std::string* error_info)
{
    auto pivot = Create(error_info);
    if (!pivot)
        return nullptr;

    if (luaL_loadbuffer(pivot->L_, buf, len, "cfg_lua_buffer") != LUA_OK) {
        if (error_info) {
            *error_info = std::string("Failed to load Lua buffer: ") + lua_tostring(pivot->L_, -1);
        }
        delete pivot;
        return nullptr;
    }

    if (lua_pcall(pivot->L_, 0, 0, 0) != LUA_OK) {
        if (error_info) {
            *error_info = std::string("Failed to execute Lua buffer: ") + lua_tostring(pivot->L_, -1);
        }
        delete pivot;
        return nullptr;
    }

    return pivot;
}

LuaCfgNomad::LuaCfgNomad(lua_State* L) noexcept
    : L_(L)
{
}

LuaCfgNomad::~LuaCfgNomad()
{
    if (L_) {
        lua_close(L_);
    }
}

void LuaCfgNomad::AddRef(LuaTreeNodeHandle& node) noexcept
{
    if (node)
    {
        ++node->ref_count;
    }
}

void LuaCfgNomad::Release(LuaTreeNodeHandle& node) noexcept
{
    //not root && reference count decrease to zero && is top of stack
    if (node && --node->ref_count <= 0 && (LuaTreeNode*)stack_top_ == (LuaTreeNode*)node)
    {
        do
        {
            if( lua_gettop(L_) > stack_top_->stack_index)
				lua_settop(L_, stack_top_->stack_index);
            //lua_remove(L_, stack_top_->stack_index);
			lua_pop(L_, 1);
            auto temp = stack_top_;
            stack_top_ = stack_top_->stack_prev;
            do {
                if (!temp->children.empty())
                    break;
                auto parent = temp->parent;
                if(LuaTreeNodeHandle(parent))
				    parent->second.children.erase((ChildrenIterator)temp);
                else
				    global_.erase((ChildrenIterator)temp);
                temp = parent;
            } while (temp && temp->ref_count <= 0 && temp != stack_top_);
        } while (stack_top_ && stack_top_->ref_count <= 0);
    }
    node.Reset();

    if(lua_gettop(L_) - stack_top_.GetStackIndex())
		lua_settop(L_, stack_top_.GetStackIndex());
}

RetCode LuaCfgNomad::GetChild(LuaTreeNodeHandle parent, const char* name, LuaTreeNodeHandle& child, int stack_index)
{
    auto children_set = parent ? &parent->children : &global_;
    auto child_iter = children_set->find(name);
    if (child_iter != children_set->end())
    {
        child = child_iter;
        return RetCode::OK;
    }
    
    int type = LUA_TNIL;
	if (stack_index <= 0) //if stack index is not provided, try to get it from lua stack
    {
        if (lua_checkstack(L_, 1))
        {
            if (!parent)
            {
                type = lua_getglobal(L_, name);
            }
            else
            {
                if (name[0] >= '0' && name[0] <= '9')
                    lua_pushinteger(L_, atoi(name));
                else
                    lua_pushstring(L_, name);
                type = lua_gettable(L_, parent->stack_index);
            }
            if (type == LUA_TNIL)
            {
                lua_pop(L_, 1);
                return RetCode::NotFound;
            }
			stack_index = lua_gettop(L_);
        }
        else
			return RetCode::BadAlloc;
    }
    else
    {
		type = lua_type(L_, stack_index);
    }

    auto ret_pair = children_set->emplace(std::piecewise_construct, std::forward_as_tuple(name),
        std::forward_as_tuple((ChildrenIterator)parent, type, stack_index));
    if (!ret_pair.second)
        return RetCode::ParamError;
    child = ret_pair.first;
    InsertStackOrder(child);

    return RetCode::OK;
}

RetCode LuaCfgNomad::CreateAnOrphan(LuaTreeNodeHandle& ret_node, int stack_index)
{
    int type = lua_type(L_, stack_index);

    auto size = global_.size();
    std::string name = std::to_string(size);
    while (global_.find(name) != global_.end())
        name = std::to_string(++size);

    auto ret_pair = global_.emplace(std::piecewise_construct, std::forward_as_tuple(name.c_str()),
        std::forward_as_tuple(ChildrenIterator(), type, stack_index));
    if (!ret_pair.second)
        return RetCode::ParamError;
    ret_node = ret_pair.first;

    InsertStackOrder(ret_node);

    return RetCode::OK;
}

void LuaCfgNomad::InsertStackOrder(LuaTreeNodeHandle& n)
{
    int stack_index = n->stack_index;
    if (!stack_top_ || stack_index > stack_top_->stack_index)
    {
        n->stack_prev = (ChildrenIterator)stack_top_;
        stack_top_ = n;
    }
    else
    {
        auto temp = stack_top_;
        while (LuaTreeNodeHandle(temp->stack_prev) && stack_index < temp->stack_prev->second.stack_index)
            temp = temp->stack_prev;
        n->stack_prev = temp->stack_prev;
        temp->stack_prev = (ChildrenIterator)n;
    }
}

LuaTreeNodeHandle LuaCfgNomad::NewKey(const char* name)
{
    throw "Not implemented yet";
}

