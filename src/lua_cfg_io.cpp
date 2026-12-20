#include <assert.h>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cmath>
#include <limits>

#include "lua_cfg_io.h"

using namespace std;
using namespace gz_cfgio;
using namespace gz_cfgio::detail;

namespace {
bool is_path_separator(char ch)
{
    return ch == '.' || ch == '[' || ch == ']';
}

void skip_spaces(const std::string& path, size_t& pos)
{
    while (pos < path.size() && std::isspace(static_cast<unsigned char>(path[pos])))
        ++pos;
}

bool parse_quoted_string(const std::string& path, size_t& pos, detail::LuaKey& out)
{
    if (pos >= path.size())
        return false;

    const char quote = path[pos];
    /*
    if (quote != '"' && quote != '\'')
        return false;
        */

    ++pos;
    std::string out_str;
    while (pos < path.size())
    {
        if (path[pos] == '\\')
        {
            ++pos;
            if (pos >= path.size())
            {
                return false;
            }
            out_str.push_back(path[pos]);
            ++pos;
            continue;
        }

        if (path[pos] == quote)
        {
            ++pos;
            out = LuaKey(std::move(out_str));
            return true;
        }

        out_str.push_back(path[pos]);
        ++pos;
    }

    return false;
}

bool parse_unquoted_token(const std::string& path, size_t& pos, detail::LuaKey& out)
{
    const size_t begin = pos;
    while (pos < path.size() && !is_path_separator(path[pos]))
    {
        ++pos;
    }

    if (pos == begin)
    {
        return false;
    }

    out = LuaKey(path.substr(begin, pos - begin));
    return true;
}

bool parse_bracket_token(const std::string& path, size_t& pos, detail::LuaKey& out)
{
    if (pos >= path.size() || path[pos] != '[')
    {
        return false;
    }

    ++pos;
    skip_spaces(path, pos);
    if (pos >= path.size())
    {
        return false;
    }

    if (path[pos] == '"' || path[pos] == '\'')
    {
        if (!parse_quoted_string(path, pos, out))
            return false;
    }
    else
    {
        const size_t begin = pos;
        char* end = nullptr;
        errno = 0;
        int64_t value = strtoll(path.c_str() + begin, &end, 0);
        //strtoll failed
        if(end == path.c_str() + begin || errno != 0)
            return false;
        //there's no ']' after the number
        if(end - path.c_str() >= path.size())
            return false;

        //if scientific notation
        if(*end == 'e' || *end == 'E')
        {
            double double_value = strtod(path.c_str() + begin, &end);
            if(end == path.c_str() + begin || errno != 0)
                return false;
            if(double_value < static_cast<double>(std::numeric_limits<int64_t>::min()) || double_value > static_cast<double>(std::numeric_limits<int64_t>::max()))
                return false;
            double truncated = std::trunc(double_value);
            if(truncated != double_value)
                return false;
            value = static_cast<int64_t>(truncated);
        }

        out = LuaKey(value);
        pos = end - path.c_str();
    }

    skip_spaces(path, pos);
    if (pos >= path.size() || path[pos] != ']')
        return false;
    ++pos;
    return true;
}
} // namespace

LuaCfgIo LuaCfgIo::New(std::string* error_info, std::function<bool(lua_State* const L_)> extra_init)
{
    shared_ptr<LuaCfgNomad> p(detail::LuaCfgNomad::Create(error_info, std::move(extra_init)));
    return LuaCfgIo(p, p ? p->Root() : nullptr);
}

LuaCfgIo LuaCfgIo::LoadFile(const std::string& file_path, std::string* error_info, std::function<bool(lua_State* const L_)> extra_init)
{
    shared_ptr<LuaCfgNomad> p(detail::LuaCfgNomad::LoadFile(file_path, error_info, std::move(extra_init)));
    return LuaCfgIo(p, p ? p->Root() : nullptr);
}

LuaCfgIo LuaCfgIo::LoadBuffer(const char* buf, size_t len, std::string* error_info, std::function<bool(lua_State* const L_)> extra_init)
{
    shared_ptr<LuaCfgNomad> p(detail::LuaCfgNomad::LoadBuffer(buf, len, error_info, std::move(extra_init)));
    return LuaCfgIo(p, p ? p->Root() : nullptr);
}

LuaCfgIo::LuaCfgIo(LuaCfgIo&& other) noexcept
    : lua_nomad_(std::move(other.lua_nomad_))
    , node_(other.node_)
    , error_code_(other.error_code_)
	, type_(other.type_)
	//, L(other.L)
	//, stack_index_(other.stack_index_)
{
    other.type_ = LuaValueType::NONE;
    other.error_code_ = RetCode::Invalid;
}

LuaCfgIo& LuaCfgIo::operator=(LuaCfgIo&& other) noexcept
{
    Release();
	lua_nomad_ = std::move(other.lua_nomad_);
	node_ = other.node_;
	error_code_ = other.error_code_;
	type_ = other.type_;
	//L = other.L;
	//stack_index_ = other.stack_index_;
    other.type_ = LuaValueType::NONE;
    other.error_code_ = RetCode::Invalid;
    return *this;
}

LuaCfgIo::LuaCfgIo(std::shared_ptr<detail::LuaCfgNomad> p, detail::LuaValueNode* node)
    : lua_nomad_(p)
    , node_(node)
    , error_code_(RetCode::Invalid)
	//, L(p ? p->L() : nullptr)
	//, stack_index_(node_ ? node_->stack_index : 0)
{
    if (p)
    {
        p->AddRef(node_);
        error_code_ = RetCode::OK;
        if (node_)
        {
			if (node_->stack_index == 0)
            {
                type_ = LuaValueType::ROOT;
            } else {
                type_ = static_cast<LuaValueType>(lua_type(lua_nomad_->L(), node_->stack_index));
            }
        }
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
    error_code_ = RetCode::Invalid;
}

LuaCfgIo LuaCfgIo::AtImpl(const detail::LuaKey& key, int stack_index) const
{
    if(!Good())
        return LuaCfgIo(error_code_);
    LuaValueNode* n;
    auto ret = lua_nomad_->GetChild(node_, key, n, stack_index);
    if (ret != RetCode::OK)
        return LuaCfgIo(ret);
    return LuaCfgIo(lua_nomad_, n);
}

LuaCfgIo LuaCfgIo::AtPath(const std::string& path) const
{
    if(!Good())
        return LuaCfgIo(error_code_);

    if (path.empty())
    {
        return LuaCfgIo(RetCode::ParamError);
    }

    size_t pos = 0;
    const bool global_root = (path[0] == '/' && ++pos);
    LuaCfgIo current(lua_nomad_, global_root ? lua_nomad_->Root() : node_);

    while (pos < path.size())
    {
        detail::LuaKey key(int64_t(0));
        if (path[pos] == '.')
        {
            ++pos;
            //What follows the '.' must be a valid identifier.
            if (!parse_unquoted_token(path, pos, key))
            {
                return LuaCfgIo(RetCode::ParamError);
            }
        }
        else if (path[pos] == '[')
        {
            if (!parse_bracket_token(path, pos, key))
                return LuaCfgIo(RetCode::ParamError);
        }
        else
        {
            if (!parse_unquoted_token(path, pos, key))
                return LuaCfgIo(RetCode::ParamError);
        }

        current = current.AtImpl(key);
        if (!current.Good())
        {
            return current;
        }
    }

    return current;
}

LuaCfgIo LuaCfgIo::At(const std::string& name) const
{
    return AtImpl(LuaKey(name));
}

LuaCfgIo LuaCfgIo::At(int64_t index) const
{
    return AtImpl(LuaKey(index));
}

LuaCfgIo LuaCfgIo::operator[](const std::string& name)
{
    assert(lua_nomad_);
    LuaValueNode* n;
    auto ret = lua_nomad_->GetChild(node_, LuaKey(name), n);
    switch (ret)
    {
    case RetCode::NotFound:
        ret = lua_nomad_->NewKey(name, n);
    case RetCode::OK:
        return LuaCfgIo(lua_nomad_, n);
    default:
        return LuaCfgIo(ret);
    }
}

LuaCfgIo LuaCfgIo::CreateOrphanFromStack(int stack_index) const
{
    assert(lua_nomad_);
    LuaValueNode* n;
    auto ret = lua_nomad_->CreateOrphanFromLuaStack(n, stack_index);
    if (ret != RetCode::OK)
        return LuaCfgIo(ret);
    return LuaCfgIo(lua_nomad_, n);
}

std::string LuaCfgIo::LuaValueToString(int stack_index) const
{
    auto L = lua_nomad_->L();
	auto type = lua_type(L, stack_index);
    switch (type)
    {
    case LUA_TNUMBER:
		if (lua_isinteger(L, stack_index))
        {
            return std::to_string(lua_tointeger(L, stack_index));
        } else {
            return std::to_string(lua_tonumber(L, stack_index));
        }
	case LUA_TSTRING:
		return std::string(lua_tostring(L, stack_index));
    default:
		return std::string();
    }
}
