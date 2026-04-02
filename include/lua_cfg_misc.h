#pragma once

#include <string>
#include <cstring>
#include <cstdio>

namespace gz_cfgio {
    namespace detail {

        std::string get_parent_dir(const std::string& file_path);

        bool is_lua_identifier(const char* s, size_t len);

        template <typename OStream>
        void output_lua_string(OStream& os, const char* str, size_t len)
        {
            os << "\"";
            for (size_t i = 0; i < len; ++i)
            {
                const unsigned char c = static_cast<unsigned char>(str[i]);
                switch (c)
                {
                case '\\':
                    os << "\\\\";
                    break;
                case '\"':
                    os << "\\\"";
                    break;
                case '\n':
                    os << "\\n";
                    break;
                case '\r':
                    os << "\\r";
                    break;
                case '\t':
                    os << "\\t";
                    break;
                default:
                    if (c < 0x20 || c == 0x7F)
                    {
                        char buf[5] = {0};
                        std::snprintf(buf, sizeof(buf), "\\x%02X", static_cast<unsigned int>(c));
                        os << buf;
                    }
                    else
                    {
                        os << static_cast<char>(c);
                    }
                    break;
                }
            }
            os << "\"";
        }
    }
}