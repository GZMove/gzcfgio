#include <assert.h>

#include "lua_cfg_io.h"

using namespace std;
using namespace gz_cfgio;
using namespace gz_cfgio::detail;

LuaCfgIo LuaCfgIo::New(std::string* error_info)
{
    shared_ptr<LuaCfgNomad> p(detail::LuaCfgNomad::Create(error_info));
    return LuaCfgIo(p, LuaTreeNodeHandle(ChildrenIterator()));
}

LuaCfgIo LuaCfgIo::LoadFile(const std::string& file_path, std::string* error_info)
{
    shared_ptr<LuaCfgNomad> p(detail::LuaCfgNomad::LoadFile(file_path, error_info));
    return LuaCfgIo(p, LuaTreeNodeHandle(ChildrenIterator()));
}

LuaCfgIo LuaCfgIo::LoadBuffer(const char* buf, size_t len, std::string* error_info)
{
    shared_ptr<LuaCfgNomad> p(detail::LuaCfgNomad::LoadBuffer(buf, len, error_info));
    return LuaCfgIo(p, LuaTreeNodeHandle(ChildrenIterator()));
}

LuaCfgIo::LuaCfgIo(LuaCfgIo&& other) noexcept
    : lua_nomad_(std::move(other.lua_nomad_))
    , node_(std::move(other.node_))
    , error_code_(other.error_code_)
	, type_(other.type_)
	//, L(other.L)
	//, stack_index_(other.stack_index_)
{
    other.type_ = LuaValueType::NONE;
    other.error_code_ = RetCode::ParamError;
}

LuaCfgIo& LuaCfgIo::operator=(LuaCfgIo&& other)
{
    Release();
	lua_nomad_ = std::move(other.lua_nomad_);
	node_ = std::move(other.node_);
	error_code_ = other.error_code_;
	type_ = other.type_;
	//L = other.L;
	//stack_index_ = other.stack_index_;
    other.type_ = LuaValueType::NONE;
    other.error_code_ = RetCode::ParamError;
    return *this;
}

LuaCfgIo::LuaCfgIo(std::shared_ptr<detail::LuaCfgNomad> p, detail::LuaTreeNodeHandle&& node)
    : lua_nomad_(p)
    , node_(node)
    , error_code_(RetCode::ParamError)
	//, L(p ? p->L() : nullptr)
	//, stack_index_(node_ ? node_->stack_index : 0)
{
    if (p)
    {
        p->AddRef(node_);
        error_code_ = RetCode::OK;
	    type_ = node ? static_cast<LuaValueType>(node->type) : LuaValueType::ROOT;
    }
}

LuaCfgIo::LuaCfgIo(RetCode err_code)
    : error_code_(err_code)
{
}


void LuaCfgIo::Release() noexcept
{
    if (lua_nomad_)
    {
        lua_nomad_->Release(node_);
        lua_nomad_.reset();
    }
    error_code_ = RetCode::ParamError;
}

LuaCfgIo LuaCfgIo::AtImpl(const char* name, int stack_index)
{
    LuaTreeNodeHandle n;
    auto ret = lua_nomad_->GetChild(node_, name, n, stack_index);
    if (ret != RetCode::OK)
        return LuaCfgIo(ret);
    return LuaCfgIo(lua_nomad_, std::move(n));
}

LuaCfgIo LuaCfgIo::At(const char* name)
{
	return AtImpl(name);
}

LuaCfgIo LuaCfgIo::At(int index)
{
    return At(std::to_string(index).c_str());
}

LuaCfgIo LuaCfgIo::operator[](const char* name)
{
    assert(lua_nomad_);
    LuaTreeNodeHandle n;
    auto ret = lua_nomad_->GetChild(node_, name, n);
    switch (ret)
    {
    case RetCode::NotFound:
        n = lua_nomad_->NewKey(name);
    case RetCode::OK:
        return LuaCfgIo(lua_nomad_, std::move(n));
    default:
        return LuaCfgIo(ret);
    }
}

LuaCfgIo LuaCfgIo::CreateOrphanFromStack(int stack_index)
{
    assert(lua_nomad_);
    LuaTreeNodeHandle n;
    auto ret = lua_nomad_->CreateAnOrphan(n, stack_index);
    if (ret != RetCode::OK)
        return LuaCfgIo(ret);
    return LuaCfgIo(lua_nomad_, std::move(n));
}

std::string LuaCfgIo::LuaValueToString(int stack_index)
{
    auto L = lua_nomad_->L();
	auto type = lua_type(L, stack_index);
    switch (type)
    {
    case LUA_TNUMBER:
		if (lua_isinteger(L, stack_index))
            return std::to_string(lua_tointeger(L, stack_index));
        else
            return std::to_string(lua_tonumber(L, stack_index));
	case LUA_TSTRING:
		return std::string(lua_tostring(L, stack_index));
    default:
		return std::string();
    }
}
