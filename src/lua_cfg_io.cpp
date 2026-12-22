#include <assert.h>
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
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

bool parse_integer_key(const std::string& path, size_t& pos, int64_t& value)
{
    const char* begin = path.c_str() + pos;
    const char* digits = begin;
    if (*digits == '+' || *digits == '-')
        ++digits;

    const char* marker = digits;
    while (*marker >= '0' && *marker <= '9')
        ++marker;

    char* end = nullptr;
    if (*marker != '.' && *marker != 'e' && *marker != 'E')
    {
        // Keep base detection for ordinary integer keys (including hex and octal).
        errno = 0;
        value = std::strtoll(begin, &end, 0);
        if (end == begin || errno != 0)
            return false;
        pos += end - begin;
        return true;
    }

    // Treat both sides of the decimal point as a single sequence of digits.
    const size_t whole = marker - digits;
    size_t count = whole;
    if (*marker == '.')
    {
        const char* fraction = ++marker;
        while (*marker >= '0' && *marker <= '9')
            ++marker;
        count += marker - fraction;
    }
    if (count == 0)
        return false;
    auto digit = [digits, whole](size_t i) { return digits[i < whole ? i : i + 1]; };

    size_t first = 0;
    while (first < count && digit(first) == '0')
        ++first;

    long long exponent = 0;
    if (*marker == 'e' || *marker == 'E')
    {
        ++marker;
        const char* start = marker;
        if (*marker == '+' || *marker == '-')
            ++marker;
        if (*marker < '0' || *marker > '9')
            return false;
        errno = 0;
        exponent = std::strtoll(start, &end, 10);
        if (errno != 0 && first != count)
            return false;
        marker = end;
    }
    pos += marker - begin;
    if (first == count)
    {
        value = 0;
        return true;
    }

    // The shifted point must follow the last nonzero digit and leave at
    // most 19 integer digits. Check the exponent before adding it.
    size_t last = count;
    while (digit(last - 1) == '0')
        --last;
    constexpr int max_digits = std::numeric_limits<int64_t>::digits10 + 1;
    const auto before = static_cast<long long>(whole) - static_cast<long long>(first);
    const auto significant = static_cast<long long>(last - first);
    if (significant > max_digits || exponent < significant - before || exponent > max_digits - before)
        return false;

    std::string decimal;
    if (*begin == '-')
        decimal += '-';
    for (size_t i = first; i < last; ++i)
        decimal += digit(i);
    decimal.append(static_cast<size_t>(before + exponent - significant), '0');

    errno = 0;
    value = std::strtoll(decimal.c_str(), nullptr, 10);
    return errno == 0;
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
        int64_t value;
        if (!parse_integer_key(path, pos, value))
            return false;
        out = LuaKey(value);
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
    , node_(std::exchange(other.node_, nullptr))
    , node_status_(std::exchange(other.node_status_, RetCode::Invalid))
    , last_conversion_code_(std::exchange(other.last_conversion_code_, RetCode::OK))
    , type_(std::exchange(other.type_, LuaValueType::NONE))
{
}

LuaCfgIo& LuaCfgIo::operator=(LuaCfgIo&& other) noexcept
{
    if (this != &other)
    {
        Release();
        lua_nomad_ = std::move(other.lua_nomad_);
        node_ = std::exchange(other.node_, nullptr);
        node_status_ = std::exchange(other.node_status_, RetCode::Invalid);
        last_conversion_code_ = std::exchange(other.last_conversion_code_, RetCode::OK);
        type_ = std::exchange(other.type_, LuaValueType::NONE);
    }
    return *this;
}

LuaCfgIo::LuaCfgIo(std::shared_ptr<detail::LuaCfgNomad> p, detail::LuaValueNode* node)
    : lua_nomad_(p)
    , node_(node)
    , node_status_(RetCode::Invalid)
	//, L(p ? p->L() : nullptr)
	//, stack_index_(node_ ? node_->stack_index : 0)
{
    if (p)
    {
        p->AddRef(node_);
        node_status_ = RetCode::OK;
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
    : node_status_(err_code)
{
}


void LuaCfgIo::Release() noexcept
{
    if (lua_nomad_)
    {
        lua_nomad_->Release(node_);
        lua_nomad_.reset();
    }
    node_status_ = RetCode::Invalid;
    last_conversion_code_ = RetCode::OK;
    type_ = LuaValueType::NONE;
}

LuaCfgIo LuaCfgIo::AtImpl(const detail::LuaKey& key, int stack_index) const
{
    if(!Good())
        return LuaCfgIo(node_status_);
    LuaValueNode* n;
    auto ret = lua_nomad_->GetChild(node_, key, n, stack_index);
    if (ret != RetCode::OK)
        return LuaCfgIo(ret);
    return LuaCfgIo(lua_nomad_, n);
}

LuaCfgIo LuaCfgIo::AtPath(const std::string& path) const
{
    if(!Good())
        return LuaCfgIo(node_status_);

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

RetCode LuaCfgIo::CollectSequenceIndices(std::vector<lua_Integer>& indices) const
{
    auto L = lua_nomad_->L();
    if (!lua_checkstack(L, 2))
        return RetCode::BadAlloc;

    // A sparse table can contain entries beyond its Lua length. Enumerate
    // actual positions only, then read their values in ascending index order.
    struct RestoreStackTop
    {
        lua_State* state;
        int top;
        ~RestoreStackTop() noexcept { lua_settop(state, top); }
    } restore{L, lua_gettop(L)};

    lua_pushnil(L);
    while (lua_next(L, node_->stack_index))
    {
        if (lua_isinteger(L, -2))
        {
            auto index = lua_tointeger(L, -2);
            if (index > 0)
                indices.push_back(index);
        }
        lua_pop(L, 1);
    }
    if (!std::is_sorted(indices.begin(), indices.end()))
        std::sort(indices.begin(), indices.end());
    return RetCode::OK;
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
