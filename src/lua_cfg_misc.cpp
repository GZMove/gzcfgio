#include "lua_cfg_misc.h"
#include <cctype>
#include <algorithm>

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

    static constexpr const char* reserved_words[] = {
        "and", "break", "do", "else", "elseif",
        "end", "false", "for", "function", "if",
        "in", "local", "nil", "not", "or",
        "repeat", "return", "then", "true", "until",
        "while", "goto"
    };
    if(std::find_if(std::begin(reserved_words), std::end(reserved_words), [s, len](const char* word){
        return strncmp(s, word, len) == 0 && word[len] == '\0';
    }) == std::end(reserved_words))
        return true;
    return false;
}

} // namespace detail
} // namespace gz_cfgio