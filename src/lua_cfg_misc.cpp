#include "lua_cfg_misc.h"
#include <cctype>

namespace gz_cfgio {
    namespace detail {

std::string get_parent_dir(const std::string& file_path)
{
    const size_t pos = file_path.find_last_of("/\\");
    if (pos == std::string::npos) {
        return ".";
    }
    if (pos == 0) {
        return file_path.substr(0, 1);
    }
    return file_path.substr(0, pos);
}

bool is_lua_identifier(const char* s, size_t len)
{
    if (!s || len == 0)
        return false;
    const unsigned char first = static_cast<unsigned char>(s[0]);
    if (!(std::isalpha(first) || first == '_'))
        return false;
    for (size_t i = 1; i < len; ++i)
    {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (!(std::isalnum(c) || c == '_'))
            return false;
    }
    return true;
}

} // namespace detail
} // namespace gz_cfgio