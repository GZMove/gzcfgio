#include "lua_cfg_nomad.h"

#include <memory>

#include "lua_cfg_misc.h"

using namespace gz_cfgio;
using namespace gz_cfgio::detail;

LuaCfgNomad* LuaCfgNomad::Create(std::string* error_info, std::function<bool(lua_State* const L_)> extra_init)
{
    lua_State* L = luaL_newstate();
    if (!L) {
        if (error_info) {
            *error_info = "Failed to create Lua state";
        }
        return nullptr;
    }

    // Create a new LuaCfgNomad instance
    std::unique_ptr<LuaCfgNomad> pivot;
    try {
        pivot.reset(new LuaCfgNomad(L));
    }
    catch (...)
    {
        if (error_info) {
            *error_info = "Failed to create LuaCfgNomad instance";
        }
        lua_close(L);
        return nullptr;
    }

    int top = lua_gettop(L);
    // Open the base, module-loading, and string libraries for config scripts.
    // luaL_requiref leaves the loaded module on the stack.
    luaL_requiref(L, "_G", luaopen_base, 1);
    luaL_requiref(L, LUA_LOADLIBNAME, luaopen_package, 1);
    luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
    lua_settop(L, top);

    if(extra_init && !extra_init(L))
    {
        if (error_info) {
            *error_info = "Extra init failed";
        }
        return nullptr;
    }
    lua_settop(L, top);

    return pivot.release();
}

bool LuaCfgNomad::PrependScriptDirToPackagePath(const std::string& file_path, std::string* error_info)
{
    std::string dir = get_parent_dir(file_path);

    for (char& c : dir) {
        if (c == '\\') {
            c = '/';
        }
    }

    if (!dir.empty() && dir.back() != '/') {
        dir.push_back('/');
    }

    const std::string local_patterns = dir + "?.lua;" + dir + "?/init.lua;";

    lua_getglobal(L_, "package");
    if (!lua_istable(L_, -1)) {
        lua_pop(L_, 1);
        if (error_info) {
            *error_info = "Lua global 'package' is not a table";
        }
        return false;
    }

    lua_getfield(L_, -1, "path");
    const char* old_path_ptr = lua_tostring(L_, -1);
    const std::string old_path = old_path_ptr ? old_path_ptr : "";
    lua_pop(L_, 1); // pop old package.path value

    const std::string new_path = local_patterns + old_path;
    lua_pushlstring(L_, new_path.c_str(), new_path.size());
    lua_setfield(L_, -2, "path");
    lua_pop(L_, 1); // pop package table
    return true;
}

LuaCfgNomad* LuaCfgNomad::LoadFile(const std::string file_path, std::string* error_info, std::function<bool(lua_State* const L_)> extra_init)
{
    auto pivot = Create(error_info, std::move(extra_init));
    if (!pivot)
        return nullptr;

    if (!pivot->PrependScriptDirToPackagePath(file_path, error_info)) {
        delete pivot;
        return nullptr;
    }

    if (luaL_loadfilex(pivot->L_, file_path.c_str(), nullptr) != LUA_OK) {
        if (error_info) {
            *error_info = lua_tostring(pivot->L_, -1);
        }
        delete pivot;
        return nullptr;
    }

    if (lua_pcall(pivot->L_, 0, 0, 0) != LUA_OK) {
        if (error_info) {
            *error_info = lua_tostring(pivot->L_, -1);
        }
        delete pivot;
        return nullptr;
    }

    return pivot;
}

LuaCfgNomad* LuaCfgNomad::LoadBuffer(const char* buf, size_t len, std::string* error_info, std::function<bool(lua_State* const L_)> extra_init)
{
    auto pivot = Create(error_info, std::move(extra_init));
    if (!pivot)
        return nullptr;

    if (luaL_loadbuffer(pivot->L_, buf, len, "cfg_lua_buffer") != LUA_OK) {
        if (error_info) {
            *error_info = lua_tostring(pivot->L_, -1);
        }
        delete pivot;
        return nullptr;
    }

    if (lua_pcall(pivot->L_, 0, 0, 0) != LUA_OK) {
        if (error_info) {
            *error_info = lua_tostring(pivot->L_, -1);
        }
        delete pivot;
        return nullptr;
    }

    return pivot;
}

LuaCfgNomad::LuaCfgNomad(lua_State* L) noexcept
    : L_(L)
    , global_parent_(0)
{
}

LuaCfgNomad::~LuaCfgNomad() noexcept
{
    if (L_) {
        lua_close(L_);
    }
}

void LuaCfgNomad::AddRef(LuaValueNode* node) noexcept
{
    if (node)
    {
        ++node->ref_count;
    }
}

void LuaCfgNomad::Release(LuaValueNode*& node) noexcept
{
    node && --node->ref_count;
	node = nullptr;
    while (lua_sync_stack_.size() && lua_sync_stack_.top().ref_count <= 0)
    {
        const int stack_index = lua_sync_stack_.top().stack_index;
        lua_settop(L_, stack_index - 1);
        lua_sync_stack_.pop();
    }
}

RetCode LuaCfgNomad::GetChild(LuaValueNode* parent, const LuaKey& key, LuaValueNode* &child, int stack_index)
{
    if (parent != &global_parent_ && !lua_istable(L_, parent->stack_index))
        return RetCode::TypeError;

    auto child_iter = parent->children.find(key);
    if (child_iter != parent->children.end())
    {
        child = child_iter->second;
        return RetCode::OK;
    }
    
    bool new_lua_stack = stack_index <= 0;
	if (stack_index <= 0) //if stack index is not provided, try to get it from lua stack
    {
        if (lua_checkstack(L_, 2))
        {
            int type = LUA_TNIL;
            if (parent == &global_parent_)
            {
                if(!key.IsString())
                    return RetCode::ParamError;
                lua_pushglobaltable(L_);
                lua_pushlstring(L_, key.StringValue().data(), key.StringValue().size());
                type = lua_gettable(L_, -2);
                lua_remove(L_, -2);
            }
            else
            {
                if (key.IsInteger())
                    lua_pushinteger(L_, key.IntegerValue());
                else
                    lua_pushlstring(L_, key.StringValue().c_str(), key.StringValue().size());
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
	else if (stack_index < lua_sync_stack_.top().stack_index) //if stack index is provided, check if it's valid
		return RetCode::ParamError;
    /*
    else
		type = lua_type(L_, stack_index);
    */

	lua_sync_stack_.emplace(stack_index);
	auto ret_pair = parent->children.insert({ key, &lua_sync_stack_.top()});
    if (!ret_pair.second)
    {
        if(new_lua_stack)
			lua_pop(L_, 1);
		lua_sync_stack_.pop();
        return RetCode::ParamError;
    }
    child = &lua_sync_stack_.top();
	child->SetParentInfo(parent, ret_pair.first);

    return RetCode::OK;
}

RetCode LuaCfgNomad::CreateOrphanFromLuaStack(LuaValueNode*& ret_node, int stack_index)
{
    //stack_index must be greater than the top of the stack
	if (stack_index < lua_sync_stack_.top().stack_index)
        return RetCode::ParamError;

	lua_sync_stack_.emplace(stack_index);

    int64_t name = static_cast<int64_t>(global_parent_.children.size());
    while (global_parent_.children.find(LuaKey(name)) != global_parent_.children.end()){
        ++name;
    }

	auto ret_pair = global_parent_.children.insert({ LuaKey(name), &lua_sync_stack_.top() });
    if (!ret_pair.second)
    {
		lua_sync_stack_.pop();
        return RetCode::ParamError;
    }
    ret_node = &lua_sync_stack_.top();
	ret_node->SetParentInfo(&global_parent_, ret_pair.first);

    return RetCode::OK;
}
