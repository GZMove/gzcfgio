#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <cstring>
#include <cstdio>
#include <type_traits>
#include "gz_lua.h"

namespace gz_cfgio {
    namespace detail {

        std::string get_parent_dir(const std::string& file_path);

        bool is_lua_identifier(const char* s, size_t len);

        template <typename OStream, typename Integer>
        void output_lua_integer(OStream& os, Integer value)
        {
            // Lua parses the positive literal before applying unary minus.
            if (std::is_signed<Integer>::value && static_cast<std::intmax_t>(value) == LUA_MININTEGER)
                os << "(-" << LUA_MAXINTEGER << "-1)";
            else
                os << value;
        }

        template <typename OStream, typename Float>
        void output_lua_float(OStream& os, Float value)
        {
            if (std::isnan(value))
                os << "(0/0)";
            else if (std::isinf(value))
                os << (value > 0 ? "(1/0)" : "(-1/0)");
            else
                os << value;
        }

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
