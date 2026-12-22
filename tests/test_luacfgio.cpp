
#define GZ_CFGIO_LUACFGIO_ENABLE_TEST 1
class LuaCfgIoTestHelper;
#include "test_cfg_lua.h"

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <fstream>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <atomic>

class LuaCfgIoTestHelper {
public:
	LuaCfgIoTestHelper(const gz_cfgio::LuaCfgIo& cfg) : cfg_(cfg) {}
    int StackIndex()
    {
        return cfg_.node_->stack_index;
	}

    int StackTop()
	{
		return lua_gettop(cfg_.lua_nomad_->L());
	}

    bool IsInteger() const
    {
        return lua_isinteger(cfg_.lua_nomad_->L(), cfg_.node_->stack_index);
    }

    lua_Number Number() const
    {
        return lua_tonumber(cfg_.lua_nomad_->L(), cfg_.node_->stack_index);
    }

private:
    const gz_cfgio::LuaCfgIo& cfg_;
};

namespace test_luacfgio {
    template <typename T>
    using AtResult = decltype(std::declval<const gz_cfgio::LuaCfgIo&>().At(std::declval<T>()));

    template <typename T>
    using SubscriptResult = decltype(std::declval<gz_cfgio::LuaCfgIo&>()[std::declval<T>()]);

    template <template <typename> class Lookup, typename T, typename = void>
    struct AcceptsKey : std::false_type {};

    template <template <typename> class Lookup, typename T>
    struct AcceptsKey<Lookup, T, gz_cfgio::detail::void_t<Lookup<T>>> : std::true_type {};

    template <typename T>
    constexpr bool rejects_key = !AcceptsKey<AtResult, T>::value && !AcceptsKey<SubscriptResult, T>::value;

    static_assert(rejects_key<float>, "float keys must not truncate");
    static_assert(rejects_key<double>, "double keys must not truncate");
    static_assert(rejects_key<long double>, "long double keys must not truncate");
    //static_assert(AcceptsKey<AtResult, int>::value && AcceptsKey<SubscriptResult, int>::value, "integer keys");
    //static_assert(AcceptsKey<AtResult, const char*>::value && AcceptsKey<SubscriptResult, const char*>::value, "string keys");

    struct NonDefaultValue {
        explicit NonDefaultValue(int value) : value(value) {}
        NonDefaultValue(const NonDefaultValue&) = delete;
        NonDefaultValue(NonDefaultValue&&) = default;

        int value;
    };

    struct NonDefaultValueArgs {
        int value;
    };

    inline gz_cfgio::RetCode from_lua(NonDefaultValueArgs& args, const gz_cfgio::LuaCfgIo& cfg)
    {
        return cfg.At("value").GetTo(args.value);
    }
}

template <>
struct gz_cfgio::LuaCfgIoFactory<test_luacfgio::NonDefaultValue> {
    test_luacfgio::NonDefaultValue operator()(const gz_cfgio::LuaCfgIo& cfg) const
    {
        return test_luacfgio::NonDefaultValue(cfg.Get<test_luacfgio::NonDefaultValueArgs>().value);
    }
};

namespace test_luacfgio {
    using namespace std;
    using namespace gz_cfgio;

    TEST_CASE("LuaKey assignment preserves the active union member")
    {
        using gz_cfgio::detail::LuaKey;
        const LuaKey keys[] = {
            LuaKey(int64_t(-7)), LuaKey(int64_t(42)), LuaKey("short"), LuaKey(std::string(128, 'x'))
        };
        for (const auto& initial : keys)
        {
            for (const auto& expected : keys)
            {
                LuaKey copy(initial);
                copy = expected;
                CHECK(copy == expected);

                LuaKey source(expected);
                LuaKey moved(initial);
                moved = std::move(source);
                CHECK(moved == expected);
                source = initial;
                CHECK(source == initial);
                CHECK(moved == expected);
            }

            LuaKey key(initial);
            auto& alias = key;
            key = alias;
            CHECK(key == initial);
            key = std::move(alias);
            CHECK(key == initial);
        }
    }

    TEST_CASE("Load buffer test")
    {
        const char* buf = R"(a = 1; b = 2.0; c = 'string'; d = {1.1, 1.2, nil, 1.4, a=1, 1.6})";
        auto cfg = gz_cfgio::LuaCfgIo::LoadBuffer(buf, strlen(buf));
        CHECK_EQ(cfg.Good(), true);

        string err_info;
        auto cfg1 = gz_cfgio::LuaCfgIo::LoadBuffer(buf, strlen(buf), &err_info);
        CHECK_EQ(cfg1.Good(), true);
        CHECK_EQ(err_info.empty(), true);

        buf = R"(a = 1; b = 2.0; c = 'string'; d = {1.1, 1.2, nil, 1.4, a=1, 1.6)";
        auto cfg3 = gz_cfgio::LuaCfgIo::LoadBuffer(buf, strlen(buf), &err_info);
        CHECK_EQ(cfg3.Good(), false);
        CHECK_EQ(err_info.empty(), false);

		//move constructor and move assignment
        auto cfg4(std::move(cfg));
		CHECK_EQ(cfg4.Good(), true);
		CHECK_EQ(cfg.Good(), false);

		cfg = std::move(cfg1);
		CHECK_EQ(cfg.Good(), true);
		CHECK_EQ(cfg1.Good(), false);
        //todo binary buffer
    }

    TEST_CASE("LoadFile test")
    {
        const char* buf = "a = 1\n b = 2.0\n --this is a comment\n c = 'string' \nd = a";
        const char* lua_file = "./test.lua";
        ofstream ofs(lua_file);
        ofs.write(buf, strlen(buf));
        ofs.close();

        auto cfg = gz_cfgio::LuaCfgIo::LoadFile(lua_file);
        CHECK_EQ(cfg.Good(), true);
        int d = cfg.At("d");
        CHECK_EQ(d, 1);
        const char* lua_file_err = "./test_err.lua";
        ofstream ofs1(lua_file_err);
        buf = R"(
            a 33
            b 44
        )";
        ofs1.write(buf, strlen(buf));
        ofs1.close();
        string err_info;
        cfg = gz_cfgio::LuaCfgIo::LoadFile(lua_file_err, &err_info);
        CHECK_EQ(cfg.Good(), false);
        CHECK_EQ(err_info.empty(), false);
    }

    TEST_CASE("EmptyCfg")
    {
		string err_info;
        auto cfg = LuaCfgIo::New(&err_info);
        CHECK_EQ(cfg.Good(), true);
        CHECK_EQ(cfg.At("aaa").ErrorCode(), RetCode::NotFound);
        //TODO insert sth.
    }

    TEST_CASE("GetNumber accepts IEEE 754 special values and rejects finite overflow")
    {
        const char* buf = R"(
            pos = 1/0; neg = -1/0; nan_value = 0/0
            large = 1e40; small = -1e40; tiny = 1e-50
        )";
        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE(cfg.Good());
        float value = 0;
        REQUIRE_EQ(cfg.At("pos").GetTo(value), RetCode::OK);
        CHECK_EQ(value, std::numeric_limits<float>::infinity());
        REQUIRE_EQ(cfg.At("neg").GetTo(value), RetCode::OK);
        CHECK_EQ(value, -std::numeric_limits<float>::infinity());
        REQUIRE_EQ(cfg.At("nan_value").GetTo(value), RetCode::OK);
        CHECK(std::isnan(value));

        if (std::numeric_limits<lua_Number>::max_exponent > std::numeric_limits<float>::max_exponent)
        {
            value = 42;
            CHECK_EQ(cfg.At("large").GetTo(value), RetCode::OutOfRange);
            CHECK_EQ(value, 42);
            CHECK_EQ(cfg.At("small").GetTo(value), RetCode::OutOfRange);
            CHECK_EQ(value, 42);
            REQUIRE_EQ(cfg.At("tiny").GetTo(value), RetCode::OK);
            CHECK_EQ(value, 0);
        }
    }

    TEST_CASE("bool reads Lua booleans and falls back to integer conversion")
    {
        const char* buf = R"(
            enabled = true; disabled = false; zero = 0; one = 1
            negative = -1; two = 2; text = "false"; fraction = 0.5
            decimal = 1.0; numeric_string = "1"
        )";
        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE(cfg.Good());
        auto check = [&](const char* key, RetCode expected, bool result) {
            INFO(key);
            bool value = expected == RetCode::OK ? !result : result;
            CHECK_EQ(cfg.At(key).GetTo(value), expected);
            CHECK_EQ(value, result);
        };
        check("enabled", RetCode::OK, true);
        check("disabled", RetCode::OK, false);
        check("zero", RetCode::OK, false);
        check("one", RetCode::OK, true);
        check("negative", RetCode::OutOfRange, false);
        check("two", RetCode::OutOfRange, false);
        check("text", RetCode::TypeError, true);
        check("fraction", RetCode::TypeError, true);
        check("missing", RetCode::NotFound, true);
#if GZCFGIO_STRICT_INTEGER
        check("decimal", RetCode::TypeError, false);
        check("numeric_string", RetCode::TypeError, false);
#else
        check("decimal", RetCode::OK, true);
        check("numeric_string", RetCode::OK, true);
#endif
    }

    TEST_CASE("Positional reads follow Lua indices regardless of table traversal order")
    {
        const char* buf = R"(
            reversed = { [2]=22, [1]=11 }
            sparse = { [1000000000]=33, [1]=11, [4]=22, [0]=99, [-1]=88,
                       [1.5]=77, ["2"]="metadata", tag="ignore" }
            nested = { [2]={[2]=44, [1]=33}, [1]=reversed }
            bad = { [4]="bad", [1]=11 }
            named = { first=5, second=6, [1]=7, [2]=8 }
            labels = { a=1, b=2 }
        )";
        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE(cfg.Good());

        SUBCASE("pair and tuple require each position")
        {
            std::pair<int, int> pair;
            std::tuple<int, int> tuple;
            REQUIRE_EQ(cfg.At("reversed").GetTo(pair), RetCode::OK);
            CHECK_EQ(pair.first, 11);
            CHECK_EQ(pair.second, 22);
            REQUIRE_EQ(cfg.At("reversed").GetTo(tuple), RetCode::OK);
            CHECK_EQ(std::get<0>(tuple), 11);
            CHECK_EQ(std::get<1>(tuple), 22);
            CHECK_EQ(cfg.At("sparse").GetTo(pair), RetCode::NotFound);
            CHECK_EQ(cfg.At("sparse").GetTo(tuple), RetCode::NotFound);
            REQUIRE_EQ(cfg.At("named").GetTo(pair), RetCode::OK);
            CHECK_EQ(pair.first, 5);
            CHECK_EQ(pair.second, 6);
        }

        SUBCASE("sequences skip holes and non-sequence fields")
        {
            const std::vector<int> expected{11, 22, 33};
            auto check = [&](auto& seq) {
                REQUIRE_EQ(cfg.At("sparse").GetTo(seq), RetCode::OK);
                CHECK(std::vector<int>(seq.begin(), seq.end()) == expected);
            };
            std::vector<int> vec;
            std::list<int> list;
            std::deque<int> deque;
            std::forward_list<int> forward;
            check(vec);
            check(list);
            check(deque);
            check(forward);
            CHECK_EQ(cfg.At("bad").GetTo(vec), RetCode::TypeError);
            std::set<int> items;
            REQUIRE_EQ(cfg.At("labels").GetTo(items), RetCode::OK);
            CHECK_EQ(items.size(), 2);
        }

        SUBCASE("adaptors push in index order")
        {
            std::queue<int> queue;
            std::stack<int> stack;
            REQUIRE_EQ(cfg.At("reversed").GetTo(queue), RetCode::OK);
            REQUIRE_EQ(cfg.At("reversed").GetTo(stack), RetCode::OK);
            REQUIRE_EQ(queue.size(), 2);
            REQUIRE_EQ(stack.size(), 2);
            CHECK_EQ(queue.front(), 11);
            CHECK_EQ(stack.top(), 22);
        }

        SUBCASE("nested sequences preserve live nodes")
        {
            auto held = cfg.AtPath("/nested[2][1]");
            std::vector<std::vector<int>> result;
            REQUIRE_EQ(cfg.At("nested").GetTo(result), RetCode::OK);
            const std::vector<std::vector<int>> expected{{11, 22}, {33, 44}};
            CHECK(result == expected);
            CHECK_EQ(held.Get<int>(), 33);
        }
        CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
    }

    TEST_CASE("AtPath exact decimal exponents")
    {
        const char* buf = R"(
            keys = {
                [1530] = 9, [1] = 10,
                [14] = 8, [0] = 1, [80] = 2, [-12] = 3,
                [9007199254740992] = 4, [9007199254740993] = 5,
                [9223372036854775807] = 6, [-9223372036854775807 - 1] = 7
            }
        )";
        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE(cfg.Good());
        auto check_key = [&](const char* key, int expected) {
            INFO(key);
            int value = 0;
            REQUIRE_EQ(cfg.AtPath(string("/keys[") + key + "]").GetTo(value), RetCode::OK);
            CHECK_EQ(value, expected);
        };
        check_key("0e999999999999999999999999", 1);
        check_key(" +008E+01 ", 2);
        check_key("-1200e-2", 3);
        check_key("9007199254740993e0", 5);
        check_key("9223372036854775807e0", 6);
        check_key("-92233720368547758080e-1", 7);
        check_key("0x0e", 8);
        check_key("1.53e3", 9);
        check_key("1.0", 10);
        check_key("0.001e3", 10);
        check_key("-.1200E+2", 3);
        check_key("800.00e-1", 2);
        check_key("80.", 2);
        check_key("-0.000", 1);
        check_key("9.007199254740993e15", 5);
        check_key("9.223372036854775807e18", 6);
        check_key("-9.223372036854775808e18", 7);

        for (const char* key : {
            ".", ".e1", "1..0", "1.0e+", "1.5", "1.53e1", "0.001e2",
            "9.223372036854775808e18", "-9.223372036854775809e18",
            "9007199254740993.0000000000000001", "1.0e-9223372036854775808",
            "9223372036854775808e0", "-9223372036854775809e0",
            "922337203685477581e1", "-922337203685477581e1",
            "90071992547409921e-1", "1e19", "1e-1",
            "1e999999999999999999999999", "1e-999999999999999999999999",
            "e2", "1e", "0e+", "1e-", "1e 2", "1e--1", "1e2x"
        })
        {
            INFO(key);
            CHECK_EQ(cfg.AtPath(string("/keys[") + key + "]").ErrorCode(), RetCode::ParamError);
        }
    }

    TEST_CASE("At and AtPath honor __index on globals and nested tables")
    {
        const char* buf = R"(
            local defaults = {port = 8080, [1] = 42}
            local settings = setmetatable({}, {__index = defaults})
            setmetatable(_G, {__index = function(_, key)
                if key == "settings" then return settings end
            end})
            _G["a\0b"] = 7
        )";
        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE(cfg.Good());
        CHECK_EQ(cfg.At("settings").At("port").Get<int>(), 8080);
        CHECK_EQ(cfg.AtPath("/settings[1]").Get<int>(), 42);
        CHECK_EQ(cfg.AtPath("/settings.missing").ErrorCode(), RetCode::NotFound);
        CHECK_EQ(cfg.At("missing").ErrorCode(), RetCode::NotFound);
        CHECK_EQ(cfg.At(std::string("a\0b", 3)).Get<int>(), 7);
        CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
    }

    TEST_CASE("AtPath test")
    {
        const char* buf = R"(
            global_var = {
                a = {
                    b = {
                        [1] = { ["2a"] = "value", ["sp key"] = "space-value" },
                    }
                },
                b = "value2"
            }
            number_fmt_table = {
                [0x10] = { kind = "hex", value = 16 },
                [1e2] = { kind = "sci", value = 100 },
                [-2] = { tag = "neg-two" }
            }
            strange_key = {
                ["k.v"] = { ["q\"uote"] = 7 }
            }
        )";

        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE_EQ(cfg.Good(), true);

        SUBCASE("relative and global addressing")
        {
            auto a = cfg.At("global_var").At("a");
            REQUIRE_EQ(a.Good(), true);

            string value;
            CHECK_EQ(a.AtPath("b[1]['2a']").GetTo(value), RetCode::OK);
            CHECK_EQ(a.AtPath(".b[1]['2a']").GetTo(value), RetCode::OK);
            CHECK_EQ(value, "value");

            CHECK_EQ(a.AtPath("['b'][1][\"sp key\"]").GetTo(value), RetCode::OK);
            CHECK_EQ(value, "space-value");

            string value2;
            CHECK_EQ(a.AtPath("/global_var.b").GetTo(value2), RetCode::OK);
            CHECK_EQ(value2, "value2");

            CHECK_EQ(cfg.AtPath("/['global_var']['a']['b'][1]['2a']").GetTo(value), RetCode::OK);
            CHECK_EQ(value, "value");
        }

        SUBCASE("numeric key formats")
        {
            int v = 0;
            CHECK_EQ(cfg.AtPath("/number_fmt_table[0x10].value").GetTo(v), RetCode::OK);
            CHECK_EQ(v, 16);

            string kind;
            CHECK_EQ(cfg.AtPath("/number_fmt_table[0x10].kind").GetTo(kind), RetCode::OK);
            CHECK_EQ(kind, "hex");

            CHECK_EQ(cfg.AtPath("/number_fmt_table[1e2].value").GetTo(v), RetCode::OK);
            CHECK_EQ(v, 100);

            string tag;
            CHECK_EQ(cfg.AtPath("/number_fmt_table[-2].tag").GetTo(tag), RetCode::OK);
            CHECK_EQ(tag, "neg-two");
        }

        SUBCASE("quoted keys and escaping")
        {
            int q = 0;
            CHECK_EQ(cfg.AtPath("/strange_key['k.v'][\"q\\\"uote\"]").GetTo(q), RetCode::OK);
            CHECK_EQ(q, 7);
        }

        SUBCASE("not found and error propagation")
        {
            CHECK_EQ(cfg.AtPath("/global_var.a.b[2]").ErrorCode(), RetCode::NotFound);
            CHECK_EQ(cfg.AtPath("/missing.any").ErrorCode(), RetCode::NotFound);

            auto invalid_root = cfg.At("missing");
            CHECK_EQ(invalid_root.Good(), false);
            CHECK_EQ(invalid_root.AtPath(".x").ErrorCode(), RetCode::NotFound);
        }

        SUBCASE("invalid path syntax")
        {
            CHECK_EQ(cfg.AtPath("").ErrorCode(), RetCode::ParamError);
            CHECK_EQ(cfg.AtPath(".").ErrorCode(), RetCode::ParamError);
            CHECK_EQ(cfg.AtPath("/").LuaType(), LuaValueType::ROOT);
            CHECK_EQ(cfg.AtPath("/global_var..b").ErrorCode(), RetCode::ParamError);
            CHECK_EQ(cfg.AtPath("/global_var.a.b[1e-2]").ErrorCode(), RetCode::ParamError);
            CHECK_EQ(cfg.AtPath("/global_var.a.b[]").ErrorCode(), RetCode::ParamError);
            CHECK_EQ(cfg.AtPath("/global_var.a.b[abc]").ErrorCode(), RetCode::ParamError);
            CHECK_EQ(cfg.AtPath("/global_var.a.b[1").ErrorCode(), RetCode::ParamError);
            CHECK_EQ(cfg.AtPath("/global_var.a.b[1]['2a'").ErrorCode(), RetCode::ParamError);
        }

        SUBCASE("stack remains balanced")
        {
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            {
                auto node = cfg.AtPath("/global_var.a.b[1]['2a']");
                REQUIRE_EQ(node.Good(), true);
                CHECK_GT(LuaCfgIoTestHelper(node).StackTop(), 0);
            }
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
        }
    }

    TEST_CASE("OutputLuaValue test")
    {
        const char* buf = R"(
            i = 123
            b = true
            s = "hello"
            t = {1, 2, {3, 4}}
            named = {foo = 1}
        )";

        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE_EQ(cfg.Good(), true);

        SUBCASE("simple values")
        {
            std::ostringstream os;
            cfg.At("i").OutputLuaValue(os);
            CHECK_EQ(os.str(), "123");

            os.str("");
            os.clear();
            cfg.At("b").OutputLuaValue(os);
            CHECK_EQ(os.str(), "true");

            os.str("");
            os.clear();
            cfg.At("s").OutputLuaValue(os);
            CHECK_EQ(os.str(), "\"hello\"");

            os.str("");
            os.clear();
            cfg.At("missing").OutputLuaValue(os);
            CHECK_EQ(os.str(), "nil");
        }

        SUBCASE("compact table output")
        {
            std::ostringstream os;
            cfg.At("t").OutputLuaValue(os);
            CHECK_EQ(os.str(), "{[1] = 1, [2] = 2, [3] = {[1] = 3, [2] = 4}}");

            os.str("");
            os.clear();
            cfg.At("named").OutputLuaValue(os);
            CHECK_EQ(os.str(), "{foo = 1}");
        }

        SUBCASE("indented table output")
        {
            std::ostringstream os;
            cfg.At("t").OutputLuaValue(os, "  ");
            CHECK_EQ(
                os.str(),
                "{\n"
                "  [1] = 1,\n"
                "  [2] = 2,\n"
                "  [3] = {\n"
                "    [1] = 3,\n"
                "    [2] = 4\n"
                "  }\n"
                "}"
            );

            os.str("");
            os.clear();
            cfg.At("named").OutputLuaValue(os, "  ");
            CHECK_EQ(
                os.str(),
                "{\n"
                "  foo = 1\n"
                "}"
            );
        }

        SUBCASE("string escaping output")
        {
            const char* esc_buf = R"(
                esc = "line1\nline2\t\"q\"\\end\r"
                ctrl = "A" .. string.char(1) .. "B"
            )";
            auto esc_cfg = LuaCfgIo::LoadBuffer(esc_buf, strlen(esc_buf));
            REQUIRE_EQ(esc_cfg.Good(), true);

            std::ostringstream os;
            esc_cfg.At("esc").OutputLuaValue(os);
            CHECK_EQ(os.str(), "\"line1\\nline2\\t\\\"q\\\"\\\\end\\r\"");

            os.str("");
            os.clear();
            esc_cfg.At("ctrl").OutputLuaValue(os);
            CHECK_EQ(os.str(), "\"A\\x01B\"");
        }
    }

    TEST_CASE("OutputLuaValue uses the caller's numeric formatting")
    {
        const char* buf = "f = 1.23456; i = 26";
        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE(cfg.Good());
        std::ostringstream os;
        os << std::fixed << std::setprecision(2) << std::hex << std::showbase;
        cfg.At("f").OutputLuaValue(os);
        os << ' ';
        cfg.At("i").OutputLuaValue(os);
        CHECK_EQ(os.str(), "1.23 0x1a");
        CHECK_EQ(os.precision(), 2);
        CHECK((os.flags() & std::ios::floatfield) == std::ios::fixed);
        CHECK((os.flags() & std::ios::basefield) == std::ios::hex);
    }

    TEST_CASE("OutputLuaValue round-trips Lua floats with caller-specified precision")
    {
        const char* buf = R"(
            values = {0.1, 1.234567891234567, 1.0, -0.0, 1e-20, 1e20, 0/0, 1/0, -1/0}
        )";
        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        auto values = cfg.At("values");
        REQUIRE(values.Good());
        for (int i = 1; i <= 9; ++i)
        {
            INFO(i);
            auto original = values.At(i);
            std::ostringstream os;
            os << std::showpoint << std::setprecision(std::numeric_limits<lua_Number>::max_digits10);
            original.OutputLuaValue(os);

            const auto source = "v = " + os.str();
            INFO(source);
            auto copy = LuaCfgIo::LoadBuffer(source.c_str(), source.size()).At("v");
            REQUIRE(copy.Good());
            REQUIRE_EQ(copy.LuaType(), LuaValueType::Number);
            CHECK_FALSE(LuaCfgIoTestHelper(copy).IsInteger());
            const auto expected = LuaCfgIoTestHelper(original).Number();
            lua_Number actual = 0;
            REQUIRE_EQ(copy.GetTo(actual), RetCode::OK);
            if (std::isnan(expected))
                CHECK(std::isnan(actual));
            else
            {
                CHECK_EQ(actual, expected);
                CHECK_EQ(std::signbit(actual), std::signbit(expected));
            }
        }
    }

    TEST_CASE("OutputLuaValue bounds table nesting and restores the Lua stack")
    {
        const char* script = R"(
            local function nested_table(levels)
                local root = {}
                local current = root
                for i = 2, levels do
                    current.child = {}
                    current = current.child
                end
                current.leaf = 42
                return root
            end
            within_limit = nested_table(64)
            beyond_limit = nested_table(65)
            marker = 123
        )";
        auto cfg = LuaCfgIo::LoadBuffer(script, strlen(script));
        REQUIRE(cfg.Good());
        auto within_limit = cfg.At("within_limit");
        auto beyond_limit = cfg.At("beyond_limit");
        REQUIRE(within_limit.Good());
        REQUIRE(beyond_limit.Good());

        const int top = LuaCfgIoTestHelper(cfg).StackTop();
        std::ostringstream os;
        CHECK_NOTHROW(within_limit.OutputLuaValue(os));
        CHECK_NE(os.str().find("leaf = 42"), std::string::npos);
        CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), top);

        CHECK_THROWS_AS(beyond_limit.OutputLuaValue(os), std::length_error);
        CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), top);
        CHECK_THROWS_AS(cfg.OutputLuaValue(os), std::length_error);
        CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), top);
        CHECK_EQ(cfg.At("marker").Get<int>(), 123);
    }

    TEST_CASE("lua_cfg_misc helpers test")
    {
        SUBCASE("get_parent_dir")
        {
            CHECK_EQ(detail::get_parent_dir("config.lua"), ".");
            CHECK_EQ(detail::get_parent_dir("/a/b/config.lua"), "/a/b");
            CHECK_EQ(detail::get_parent_dir("/config.lua"), "/");
            CHECK_EQ(detail::get_parent_dir("C:\\foo\\bar\\cfg.lua"), "C:\\foo\\bar");
        }

        SUBCASE("is_lua_identifier")
        {
            CHECK_EQ(detail::is_lua_identifier("abc", 3), true);
            CHECK_EQ(detail::is_lua_identifier("_name9", 6), true);
            CHECK_EQ(detail::is_lua_identifier("9abc", 4), false);
            CHECK_EQ(detail::is_lua_identifier("a-b", 3), false);
            CHECK_EQ(detail::is_lua_identifier("", 0), false);
            CHECK_EQ(detail::is_lua_identifier(nullptr, 0), false);
        }

        SUBCASE("output_lua_string")
        {
            std::ostringstream os;
            const char src[] = {'A', '\n', '\t', '\"', '\\', '\r', 0x01, 'B'};
            detail::output_lua_string(os, src, sizeof(src));
            CHECK_EQ(os.str(), "\"A\\n\\t\\\"\\\\\\r\\x01B\"");

            os.str("");
            os.clear();
            const char with_zero[] = {'x', '\0', 'y'};
            detail::output_lua_string(os, with_zero, sizeof(with_zero));
            CHECK_EQ(os.str(), "\"x\\x00y\"");
        }
    }

    TEST_CASE("std::atomic fromlua test")
    {
        const char* buf = R"(
            ai = 42
            ad = 3.5
            ach = 0x40
            invalid = "not an integer"
            atomic_types = {
                ai = -7,
                ad = 8.25,
                ach = 65
            }
        )";

        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE_EQ(cfg.Good(), true);

        SUBCASE("scalar atomic values")
        {
            std::atomic<int> ai(0);
            CHECK_EQ(cfg.At("ai").GetTo(ai), RetCode::OK);
            CHECK_EQ(ai.load(), 42);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);

            std::atomic<double> ad(0.0);
            CHECK_EQ(cfg.At("ad").GetTo(ad), RetCode::OK);
            CHECK(ad.load() == doctest::Approx(3.5));
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);

            std::atomic<char> ach(0);
            CHECK_EQ(cfg.At("ach").GetTo(ach), RetCode::OK);
            CHECK_EQ(ach.load(), 0x40);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
        }

        SUBCASE("error keeps old value")
        {
            std::atomic<int> value(99);
            CHECK_EQ(cfg.At("invalid").GetTo(value), RetCode::TypeError);
            CHECK_EQ(value.load(), 99);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);

            CHECK_EQ(cfg.At("missing").GetTo(value), RetCode::NotFound);
            CHECK_EQ(value.load(), 99);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
        }

        SUBCASE("bridge atomic members")
        {
            AtomicTypes t;
            CHECK_EQ(cfg.At("atomic_types").GetTo(t), RetCode::OK);
            CHECK_EQ(t.ai.load(), -7);
            CHECK(t.ad.load() == doctest::Approx(8.25));
            CHECK_EQ(t.ach.load(), 'A');
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
        }
    }

    ////////////////////////////////////////////////////////
    // Test from
    TEST_CASE("fromlua test") {
        const char* buf = R"(uch = 255 ch = 0x40 a = 1 b=1.23456 c=1.23 d="alltypes's d" e=0x6a
        f={
            ia=2,
            ib=2.34567,
            ic={
                iia = 3,
                iib = 3.45678
            }
        }
        f_err0 = {
            ia=2,
            ib=2.34567,
            ic={
                iia = 3,
                iib = 'err'
            }
        }
        f_err1 = {
            ia=2,
            ib=2.34567,
            ic={
                iib = 3.45678,
            }
        }
        g = 1
        sz = 'chararraytest00'
        darr = {1.23, 3.14, 5.67};
        darr_err0 = {1.23, 3.14};
        darr_err1 = {1.23, 3.14, 'abc'};
        p = { first=1, second={iia = 3, iib = 3.45678} }
        t = {1, 1.23456, 'tuple'}
        vec = {3, 4, nil, 0x10}
        vec0 = {}
        ec = 1;
        arr = {4, 5, 6};
        arr_err0 = {4, 5}
        li = {7, 8, 9}
        f_table = {1.1, 2.2, 3.3}
        deq = {10, 11, 12}
        flist = {13, 14, nil, 15}
        st = {16, 17, 18}
        mst = {16, 17, 18, nil, 16}
        ust = {19, 20, 20, 21}
        umst = {19, 20, 20, 21}
        stk = {22, 23, 24}
        que = {25, 26, 27}
        pque = {28, 29, 30}
        m = { {1,4}, {2,5}, {3,6} }
        mm = { {1,4}, {2,5}, {3,6}, {2, 55} }
        um = { {1,4}, {2,5}, {3,6} }
        umm = { {1,4}, {2,5}, {3,6}, {2, 55} }
        m_s = { a=4, b=5, c=6 }
        mm_s = { a=4, b=5, c=6 }
        um_s = { a=4, b=5, c=6 }
        umm_s = { a=4, b=5, c=6 }
        p0 = { first=100, second=200 }
        p1 = {300, 400}
        p_err0 = {300}
        p_err1 = {first=300, 400}
        t0 = {1, 2.2, 'three'}
        t1 = {1, 2.2, 'three', 2, 3}
        t_err0 = {1, 2.2}
        t_err1 = {1, 'err', 'three'}
        m_s1 = { {'a',7}, {'b',8}, {'c',9} }
        m_err = { {1,4}, {2,'err'}, {3,6} }
        m_err1 = { a = 1, b = 'err', c = 3 }
        m_err2 = { a = 1, 2, c = 3 }
        empty = {}
        )";

        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE_EQ(cfg.Good(), true);

        SUBCASE("At and stack check")
        {
            {
                auto temp = cfg.At("a");
                REQUIRE_EQ(temp.LuaType(), LuaValueType::Number);
                CHECK_EQ(LuaCfgIoTestHelper(temp).StackIndex(), 1);
                CHECK_EQ(LuaCfgIoTestHelper(temp).StackTop(), 1);
            }
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            REQUIRE_EQ(cfg.At("b").LuaType(), LuaValueType::Number);
            {
                auto temp = cfg.At("d");
                REQUIRE_EQ(temp.LuaType(), LuaValueType::String);
                CHECK_EQ(LuaCfgIoTestHelper(temp).StackIndex(), 1);
                CHECK_EQ(LuaCfgIoTestHelper(temp).StackTop(), 1);
            }
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            {
                auto temp = cfg.At("f");
                REQUIRE_EQ(temp.LuaType(), LuaValueType::Table);
                CHECK_EQ(LuaCfgIoTestHelper(temp).StackIndex(), 1);
                CHECK_EQ(LuaCfgIoTestHelper(temp).StackTop(), 1);
                REQUIRE_EQ(temp.At("ia").LuaType(), LuaValueType::Number);
            }
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            REQUIRE_EQ(cfg.LuaType(), LuaValueType::ROOT);

            AllTypes at;
            REQUIRE_EQ(cfg.At("a").GetTo(at.a), RetCode::OK);
            REQUIRE_EQ(at.a, 1);
        }
        SUBCASE("GetTo and stack check")
        {
            AllTypes at;
            {
				auto temp = cfg.At("a");
                CHECK_EQ(temp.GetTo(at.a), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 1);
                CHECK_EQ(at.a, 1);

				auto temp1 = cfg.At("b");
                CHECK_EQ(temp1.GetTo(at.b), RetCode::OK);
                CHECK(doctest::Approx(at.b) == 1.23456f);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);

				auto temp2 = cfg.At("d");
                CHECK_EQ(temp2.GetTo(at.d), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 3);
                
				temp = cfg.At("f");
                CHECK_EQ(temp.GetTo(at.f), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 4);
                CHECK_EQ(cfg.LuaType(), LuaValueType::ROOT);
            }
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            //integer
            int i;
            CHECK_EQ(cfg.At("h").GetTo(i), RetCode::NotFound);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            CHECK_EQ(cfg.At("d").GetTo(i), RetCode::TypeError);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            CHECK_EQ(cfg.At("f").GetTo(i), RetCode::TypeError);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            //float
            double d;
            CHECK_EQ(cfg.At("h").GetTo(d), RetCode::NotFound);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            CHECK_EQ(cfg.At("e").GetTo(d), RetCode::OK);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            CHECK_EQ(cfg.At("d").GetTo(d), RetCode::TypeError);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            CHECK_EQ(cfg.At("f").GetTo(d), RetCode::TypeError);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            //string
            string s;
            CHECK_EQ(cfg.At("h").GetTo(s), RetCode::NotFound);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            CHECK_EQ(cfg.At("b").GetTo(s), RetCode::TypeError);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
            CHECK_EQ(cfg.At("f").GetTo(s), RetCode::TypeError);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);

            //struct
            {
                InnerType it;
                auto temp = cfg.At("f");
                CHECK_EQ(temp.GetTo(it), RetCode::OK);
                int stack_top = LuaCfgIoTestHelper(cfg).StackTop();
                CHECK_GT(stack_top, 0);
                CHECK_EQ(cfg.At("f_err0").GetTo(it), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), stack_top);
                CHECK_EQ(cfg.At("f_err1").GetTo(it), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), stack_top);
            }
            {
                //char[]
                char sz[16];
                auto temp = cfg.At("sz");
                CHECK_EQ(temp.GetTo(sz), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 1);
                CHECK_EQ(strcmp(sz, "chararraytest00"), 0);
                CHECK_EQ(cfg.At("b").GetTo(sz), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 1);
                CHECK_EQ(cfg.At("arr").GetTo(sz), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 1);
                CHECK(sz[0] == 4);
                CHECK(sz[1] == 5);
                CHECK(sz[2] == 6);
                CHECK_EQ(cfg.At("non").GetTo(sz), RetCode::NotFound);
                CHECK_EQ(cfg.At("empty").GetTo(sz), RetCode::NotFound);//elements not found
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 1);
            }

            {
                //std::array
				auto temp = cfg.At("arr").At(1);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                int temp_int;
				CHECK_EQ(temp.GetTo(temp_int), RetCode::OK);
                CHECK(temp_int == 4);
                std::array<int, 3> arr;
                CHECK_EQ(cfg.At("arr").GetTo(arr), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK(arr[0] == 4);
                CHECK(arr[1] == 5);
                CHECK(arr[2] == 6);
                CHECK_EQ(cfg.At("arr_err").GetTo(arr), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("b").GetTo(arr), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("arr_err0").GetTo(arr), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("empty").GetTo(arr), RetCode::NotFound);//elements not found
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
            }

            {
				auto temp = cfg.At("darr").At(2);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                double temp_d;
				CHECK_EQ(temp.GetTo(temp_d), RetCode::OK);
                CHECK(doctest::Approx(3.14) == temp_d);
                //double[]
                double darr[3];
                CHECK_EQ(cfg.At("darr").GetTo(darr), RetCode::OK);
                CHECK(doctest::Approx(1.23) == darr[0]);
                CHECK(doctest::Approx(3.14) == darr[1]);
                CHECK(doctest::Approx(5.67) == darr[2]);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("darr_err1").GetTo(darr), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("darr_err0").GetTo(darr), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("empty").GetTo(darr), RetCode::NotFound);//elements not found
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
            }

            {
				auto temp = cfg.At("p0").At(1);
                CHECK_EQ(temp.Good(), false);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
				temp = cfg.At("p0").At("first");
                CHECK_EQ(temp.Good(), true);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                //std::pair
                pair<int, int> p;
                CHECK_EQ(cfg.At("p0").GetTo(p), RetCode::OK);
                CHECK(p.first == 100);
                CHECK(p.second == 200);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("p1").GetTo(p), RetCode::OK);
                CHECK(p.first == 300);
                CHECK(p.second == 400);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("p_err0").GetTo(p), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("p_err1").GetTo(p), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
            }

            {
				auto temp = cfg.At("t0").At(3);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                //std::tuple
                std::tuple<int, double, string> t;
                CHECK_EQ(cfg.At("t0").GetTo(t), RetCode::OK);
                CHECK(std::get<0>(t) == 1);
                CHECK(doctest::Approx(2.2) == std::get<1>(t));
                CHECK(std::get<2>(t) == "three");
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("t1").GetTo(t), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("t_err0").GetTo(t), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("t_err1").GetTo(t), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("empty").GetTo(t), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                std::tuple<> t_empty;
                CHECK_EQ(cfg.At("empty").GetTo(t_empty), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
            }

            {
				auto temp = cfg.At("vec").At(1);
				auto temp1 = cfg.At("vec").At(2);
				auto temp2 = cfg.At("vec").At(3);
                //std::vector
                std::vector<int> vec;
                CHECK_EQ(cfg.At("vec").GetTo(vec), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 3);
                CHECK_EQ(vec.size(), 3);
                CHECK(vec[0] == 3);
                CHECK(vec[1] == 4);
                CHECK(vec[2] == 0x10);
                CHECK_EQ(cfg.At("vec0").GetTo(vec), RetCode::OK);
                CHECK_EQ(vec.size(), 0);
                CHECK_EQ(cfg.At("f_table").GetTo(vec), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 3);
                CHECK_EQ(cfg.At("non").GetTo(vec), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 3);
                CHECK_EQ(cfg.At("empty").GetTo(vec), RetCode::OK);
                CHECK_EQ(vec.size(), 0);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 3);
            }

            {
                //std::stack
                std::stack<int> stk;
                CHECK_EQ(cfg.At("stk").GetTo(stk), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
                CHECK_EQ(stk.size(), 3);
                CHECK_EQ(stk.top(), 24);
                stk.pop();
                CHECK_EQ(stk.top(), 23);
                stk.pop();
                CHECK_EQ(stk.top(), 22);
                stk.pop();
                CHECK_EQ(stk.size(), 0);
				auto temp = cfg.At("stk").At(3);
                CHECK_EQ(cfg.At("stk").GetTo(stk), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(stk.size(), 3);
                CHECK_EQ(stk.top(), 24);
                stk.pop();
                CHECK_EQ(stk.top(), 23);
                stk.pop();
                CHECK_EQ(stk.top(), 22);
                stk.pop();
                CHECK_EQ(stk.size(), 0);
                CHECK_EQ(cfg.At("f_table").GetTo(stk), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("non").GetTo(stk), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("empty").GetTo(stk), RetCode::OK);
                CHECK_EQ(stk.size(), 0);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
            }

            {
                //map
                std::map<int, int> m_i;
                CHECK_EQ(cfg.At("m").GetTo(m_i), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
                CHECK_EQ(m_i.size(), 3);
                CHECK_EQ(m_i.at(1), 4);
                CHECK_EQ(m_i.at(2), 5);
                CHECK_EQ(m_i.at(3), 6);
                CHECK_EQ(cfg.At("empty").GetTo(m_i), RetCode::OK);
                CHECK_EQ(m_i.size(), 0);
				auto temp = cfg.At("m").At(1);
                CHECK_EQ(cfg.At("m").GetTo(m_i), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(m_i.size(), 3);
                CHECK_EQ(m_i.at(1), 4);
                CHECK_EQ(m_i.at(2), 5);
                CHECK_EQ(m_i.at(3), 6);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
            }

            {
                std::map<string, int> m;
                CHECK_EQ(cfg.At("m_s").GetTo(m), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
                CHECK_EQ(m.size(), 3);
                CHECK_EQ(m.at("a"), 4);
                CHECK_EQ(m.at("b"), 5);
                CHECK_EQ(m.at("c"), 6);
				auto temp = cfg.At("m_s").At("a");
                CHECK_EQ(cfg.At("m_s").GetTo(m), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(m.size(), 3);
                CHECK_EQ(m.at("a"), 4);
                CHECK_EQ(m.at("b"), 5);
                CHECK_EQ(m.at("c"), 6);
                CHECK_EQ(cfg.At("m_s1").GetTo(m), RetCode::OK);
                CHECK_EQ(m.size(), 3);
                CHECK_EQ(m.at("a"), 7);
                CHECK_EQ(m.at("b"), 8);
                CHECK_EQ(m.at("c"), 9);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("m_err").GetTo(m), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("m_err1").GetTo(m), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("m_err2").GetTo(m), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("non").GetTo(m), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
                CHECK_EQ(cfg.At("empty").GetTo(m), RetCode::OK);
                CHECK_EQ(m.size(), 0);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
            }

            {
                //forward_list
                std::forward_list<int> flist;
                CHECK_EQ(cfg.At("flist").GetTo(flist), RetCode::OK);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
                {
                    std::vector<int> flist_vec(flist.begin(), flist.end());
                    CHECK_EQ(flist_vec.size(), 3);
                    CHECK_EQ(flist_vec[0], 13);
                    CHECK_EQ(flist_vec[1], 14);
                    CHECK_EQ(flist_vec[2], 15);
                }
                CHECK_EQ(cfg.At("f_table").GetTo(flist), RetCode::TypeError);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
                CHECK_EQ(cfg.At("non").GetTo(flist), RetCode::NotFound);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
                CHECK_EQ(cfg.At("empty").GetTo(flist), RetCode::OK);
                CHECK_EQ(flist.begin(), flist.end());
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
				auto temp = cfg.At("flist").At(1);
                CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 2);
            }

            //int
            int ii;
            CHECK_EQ(cfg.At("a").GetTo(ii), RetCode::OK);
            CHECK_EQ(ii, 1);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);

            //const cfg
            const LuaCfgIo cfg_const = cfg.At("f");
            InnerType it;
            CHECK_EQ(cfg_const.GetTo(it), RetCode::OK);
            CHECK_EQ(it.ia, 2);
            CHECK(it.ib == doctest::Approx(2.34567));
            CHECK_EQ(it.ic.iia, 3);
            CHECK(it.ic.iib == doctest::Approx(3.45678));
        }
        //#alltypes
        SUBCASE("All type test")
        {
            AllTypes alltest;
            auto ret = cfg.GetTo(alltest);
            REQUIRE_MESSAGE(ret == RetCode::OK, " : ", string(rc_to_str(ret)));

            CHECK_EQ(alltest.uch, 255);
            CHECK_EQ(alltest.ch, 0x40);
            CHECK_EQ(alltest.a, 1);
            CHECK(alltest.b == doctest::Approx(1.23456));
            CHECK(alltest.c == doctest::Approx(1.23));
            CHECK(alltest.d == "alltypes's d");
            CHECK_EQ(alltest.e, 0x6a);
            CHECK_EQ(alltest.f.ia, 2);
            CHECK(alltest.f.ib == doctest::Approx(2.34567));
            CHECK_EQ(alltest.f.ic.iia, 3);
            CHECK(alltest.f.ic.iib == doctest::Approx(3.45678));
            CHECK_EQ(cfg.LuaType(), LuaValueType::ROOT);
            CHECK(alltest.sz == string("chararraytest00"));
            CHECK(alltest.darr[0] == doctest::Approx(1.23));
            CHECK(alltest.darr[1] == doctest::Approx(3.14));
            CHECK(alltest.darr[2] == doctest::Approx(5.67));
            REQUIRE_EQ(alltest.vec.size(), 3);
            CHECK_EQ(alltest.vec[0], 3);
            CHECK_EQ(alltest.vec[1], 4);
            CHECK_EQ(alltest.vec[2], 0x10);
            CHECK_EQ(alltest.ec, ECTest::ec_1);
            CHECK_EQ(alltest.arr[0], 4);
            CHECK_EQ(alltest.arr[1], 5);
            CHECK_EQ(alltest.arr[2], 6);
            REQUIRE_EQ(alltest.li.size(), 3);
            auto it = alltest.li.begin();
            CHECK_EQ(*(it++), 7);
            CHECK_EQ(*(it++), 8);
            CHECK_EQ(*it, 9);

            // deque<int>
            REQUIRE_EQ(alltest.deq.size(), 3);
            CHECK_EQ(alltest.deq[0], 10);
            CHECK_EQ(alltest.deq[1], 11);
            CHECK_EQ(alltest.deq[2], 12);

            // set<int>
            REQUIRE_EQ(alltest.st.size(), 3);
            CHECK(alltest.st.count(16));
            CHECK(alltest.st.count(17));
            CHECK(alltest.st.count(18));

            // multiset<int>
            REQUIRE_EQ(alltest.mst.size(), 4);
            CHECK_EQ(alltest.mst.count(16), 2);
            CHECK_EQ(alltest.mst.count(17), 1);
            CHECK_EQ(alltest.mst.count(18), 1);

            // unordered_set<int>
            REQUIRE_EQ(alltest.ust.size(), 3);
            CHECK(alltest.ust.count(19));
            CHECK(alltest.ust.count(20));
            CHECK(alltest.ust.count(21));

            // unordered_multiset<int>
            REQUIRE_EQ(alltest.umst.size(), 4);
            CHECK_EQ(alltest.umst.count(19), 1);
            CHECK_EQ(alltest.umst.count(20), 2);
            CHECK_EQ(alltest.umst.count(21), 1);

            // stack<int>
            {
                std::vector<int> stk_vec;
                auto stk_copy = alltest.stk;
                while (!stk_copy.empty()) {
                    stk_vec.push_back(stk_copy.top());
                    stk_copy.pop();
                }
                REQUIRE_EQ(stk_vec.size(), 3);
                // 注意stack是后进先出，Lua表顺序会反转
                CHECK_EQ(stk_vec[0], 24);
                CHECK_EQ(stk_vec[1], 23);
                CHECK_EQ(stk_vec[2], 22);
            }

            // queue<int>
            {
                std::vector<int> que_vec;
                auto que_copy = alltest.que;
                while (!que_copy.empty()) {
                    que_vec.push_back(que_copy.front());
                    que_copy.pop();
                }
                REQUIRE_EQ(que_vec.size(), 3);
                CHECK_EQ(que_vec[0], 25);
                CHECK_EQ(que_vec[1], 26);
                CHECK_EQ(que_vec[2], 27);
            }

            // priority_queue<int>
            {
                std::vector<int> pque_vec;
                auto pque_copy = alltest.pque;
                while (!pque_copy.empty()) {
                    pque_vec.push_back(pque_copy.top());
                    pque_copy.pop();
                }
                REQUIRE_EQ(pque_vec.size(), 3);
                // priority_queue是最大堆，顺序为从大到小
                CHECK_EQ(pque_vec[0], 30);
                CHECK_EQ(pque_vec[1], 29);
                CHECK_EQ(pque_vec[2], 28);
            }

            // forward_list<int>
            {
                std::vector<int> flist_vec(alltest.flist.begin(), alltest.flist.end());
                REQUIRE_EQ(flist_vec.size(), 3);
                CHECK_EQ(flist_vec[0], 13);
                CHECK_EQ(flist_vec[1], 14);
                CHECK_EQ(flist_vec[2], 15);
            }

            // std::map<int, int>
            REQUIRE_EQ(alltest.m.size(), 3);
            CHECK_EQ(alltest.m.at(1), 4);
            CHECK_EQ(alltest.m.at(2), 5);
            CHECK_EQ(alltest.m.at(3), 6);

            // std::multimap<int, int>
            REQUIRE_EQ(alltest.mm.size(), 4);
            CHECK_EQ(alltest.mm.count(1), 1);
            CHECK_EQ(alltest.mm.count(2), 2);
            CHECK_EQ(alltest.mm.count(3), 1);
            {
                auto range = alltest.mm.equal_range(2);
                std::vector<int> vals;
                for (auto it = range.first; it != range.second; ++it)
                    vals.push_back(it->second);
                REQUIRE_EQ(vals.size(), 2);
                bool situation = (vals[0] == 5 && vals[1] == 55) || (vals[0] == 55 && vals[1] == 5);
                CHECK(situation);
            }
            CHECK_EQ(alltest.mm.find(1)->second, 4);
            CHECK_EQ(alltest.mm.find(3)->second, 6);

            // std::unordered_map<int, int>
            REQUIRE_EQ(alltest.um.size(), 3);
            CHECK_EQ(alltest.um.at(1), 4);
            CHECK_EQ(alltest.um.at(2), 5);
            CHECK_EQ(alltest.um.at(3), 6);

            // std::unordered_multimap<int, int>
            REQUIRE_EQ(alltest.umm.size(), 4);
            CHECK_EQ(alltest.umm.count(1), 1);
            CHECK_EQ(alltest.umm.count(2), 2);
            CHECK_EQ(alltest.umm.count(3), 1);
            {
                auto range = alltest.umm.equal_range(2);
                std::vector<int> vals;
                for (auto it = range.first; it != range.second; ++it)
                    vals.push_back(it->second);
                REQUIRE_EQ(vals.size(), 2);
                CHECK(std::find(vals.begin(), vals.end(), 5) != vals.end());
                CHECK(std::find(vals.begin(), vals.end(), 55) != vals.end());
            }
            CHECK_EQ(alltest.umm.find(1)->second, 4);
            CHECK_EQ(alltest.umm.find(3)->second, 6);

            // std::map<string, int>
            REQUIRE_EQ(alltest.m_s.size(), 3);
            CHECK_EQ(alltest.m_s.at("a"), 4);
            CHECK_EQ(alltest.m_s.at("b"), 5);
            CHECK_EQ(alltest.m_s.at("c"), 6);

            // std::multimap<string, int>
            REQUIRE_EQ(alltest.mm_s.size(), 3);
            CHECK_EQ(alltest.mm_s.count("a"), 1);
            CHECK_EQ(alltest.mm_s.count("b"), 1);
            CHECK_EQ(alltest.mm_s.count("c"), 1);
            CHECK_EQ(alltest.mm_s.find("a")->second, 4);
            CHECK_EQ(alltest.mm_s.find("b")->second, 5);
            CHECK_EQ(alltest.mm_s.find("c")->second, 6);

            // std::unordered_map<string, int>
            REQUIRE_EQ(alltest.um_s.size(), 3);
            CHECK_EQ(alltest.um_s.at("a"), 4);
            CHECK_EQ(alltest.um_s.at("b"), 5);
            CHECK_EQ(alltest.um_s.at("c"), 6);

            // std::unordered_multimap<string, int>
            REQUIRE_EQ(alltest.umm_s.size(), 3);
            CHECK_EQ(alltest.umm_s.count("a"), 1);
            CHECK_EQ(alltest.umm_s.count("b"), 1);
            CHECK_EQ(alltest.umm_s.count("c"), 1);
            CHECK_EQ(alltest.umm_s.find("a")->second, 4);
            CHECK_EQ(alltest.umm_s.find("b")->second, 5);
            CHECK_EQ(alltest.umm_s.find("c")->second, 6);

            //std::uniqe_ptr
            {
                std::unique_ptr<InnerType> uptr;
                CHECK_EQ(cfg.At("f").GetTo(uptr), RetCode::OK);
				auto& f = *uptr;
                CHECK_EQ(f.ia, 2);
                CHECK(f.ib == doctest::Approx(2.34567));
                CHECK_EQ(f.ic.iia, 3);
                CHECK(f.ic.iib == doctest::Approx(3.45678));

                auto old_ptr = uptr.get();
                CHECK_EQ(cfg.At("f_err0").GetTo(uptr), RetCode::TypeError);
                CHECK_EQ(uptr.get(), old_ptr);
                CHECK_EQ(uptr->ia, 2);
                CHECK(uptr->ib == doctest::Approx(2.34567));
                CHECK_EQ(uptr->ic.iia, 3);
                CHECK(uptr->ic.iib == doctest::Approx(3.45678));

                CHECK_EQ(cfg.At("non").GetTo(uptr), RetCode::NotFound);
                CHECK_EQ(uptr.get(), old_ptr);
            }
        }
    }

    TEST_CASE("Conversion results are independent of node status")
    {
        const char buf[] = "number = 256; values = {11, 22}";
        auto cfg = LuaCfgIo::LoadBuffer(buf, sizeof(buf) - 1);
        REQUIRE(cfg.Good());

        SUBCASE("scalar retries and implicit conversions")
        {
            const auto node = cfg.At("number");
            CHECK_EQ(node.LastConversionCode(), RetCode::OK);
            node.Get<std::string>();
            CHECK(node.Good());
            CHECK_EQ(node.ErrorCode(), RetCode::OK);
            CHECK_EQ(node.LastConversionCode(), RetCode::TypeError);
            CHECK_EQ(node.Get<int>(), 256);
            CHECK_EQ(node.LastConversionCode(), RetCode::OK);

            uint8_t small = 5;
            CHECK_EQ(node.GetTo(small), RetCode::OutOfRange);
            CHECK_EQ(small, 5);
            CHECK_EQ(node.LastConversionCode(), RetCode::OutOfRange);
            std::ostringstream os;
            node.OutputLuaValue(os);
            CHECK_EQ(os.str(), "256");
            CHECK_EQ(node.LastConversionCode(), RetCode::OutOfRange);
            const int value = node;
            CHECK_EQ(value, 256);
            CHECK_EQ(node.LastConversionCode(), RetCode::OK);
        }

        SUBCASE("failed conversion does not block child lookups or sequence reads")
        {
            const auto node = cfg.At("values");
            node.Get<int>();
            CHECK_EQ(node.At(1).Get<int>(), 11);
            CHECK_EQ(node.At(2u).Get<int>(), 22);
            CHECK_EQ(node.AtPath("[2]").Get<int>(), 22);
            CHECK_EQ(node.LastConversionCode(), RetCode::TypeError);
            std::vector<int> values;
            REQUIRE_EQ(node.GetTo(values), RetCode::OK);
            const std::vector<int> expected{11, 22};
            CHECK(values == expected);
            CHECK_EQ(node.LastConversionCode(), RetCode::OK);
        }

        SUBCASE("lookup failures survive conversion attempts")
        {
            auto missing = cfg.At("missing");
            missing.Get<int>();
            CHECK_FALSE(missing.Good());
            CHECK_EQ(missing.ErrorCode(), RetCode::NotFound);
            CHECK_EQ(missing.LastConversionCode(), RetCode::NotFound);
            CHECK_EQ(missing.At(1).ErrorCode(), RetCode::NotFound);
        }

        SUBCASE("moves transfer both statuses and release resets them")
        {
            auto node = cfg.At("number");
            node.Get<uint8_t>();
            auto moved = std::move(node);
            CHECK_EQ(node.ErrorCode(), RetCode::Invalid);
            CHECK_EQ(moved.LastConversionCode(), RetCode::OutOfRange);
            auto target = cfg.At("missing");
            target = std::move(moved);
            CHECK(target.Good());
            CHECK_EQ(target.LastConversionCode(), RetCode::OutOfRange);
            target.Release();
            CHECK_EQ(target.ErrorCode(), RetCode::Invalid);
            CHECK_EQ(target.LastConversionCode(), RetCode::OK);
            int value = 7;
            CHECK_EQ(target.GetTo(value), RetCode::Invalid);
            CHECK_EQ(value, 7);
        }
        CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
    }

    TEST_CASE("read a non-default-constructible type")
    {
        const char buf[] = "item = { value = 42 }; wrong_type = { value = {} }; empty = {}";
        const auto cfg = LuaCfgIo::LoadBuffer(buf, sizeof(buf) - 1);
        REQUIRE(cfg.Good());

        const auto node = cfg.At("item");
        node.Get<int>();
        CHECK_EQ(node.LastConversionCode(), RetCode::TypeError);
        CHECK_EQ(node.Get<NonDefaultValue>().value, 42);
        CHECK_EQ(node.LastConversionCode(), RetCode::OK);
        CHECK_EQ(node.ErrorCode(), RetCode::OK);

        std::unique_ptr<NonDefaultValue> ptr;
        REQUIRE_EQ(node.GetTo(ptr), RetCode::OK);
        REQUIRE(ptr);
        CHECK_EQ(ptr->value, 42);

        const auto bad_node = cfg.At("wrong_type");
        const auto* old_ptr = ptr.get();
        CHECK_EQ(bad_node.GetTo(ptr), RetCode::TypeError);
        CHECK_EQ(bad_node.ErrorCode(), RetCode::OK);
        CHECK_EQ(bad_node.LastConversionCode(), RetCode::TypeError);
        CHECK(bad_node.At("value").Good());
        CHECK_EQ(ptr.get(), old_ptr);

        CHECK_EQ(cfg.At("empty").GetTo(ptr), RetCode::NotFound);
        CHECK_EQ(ptr.get(), old_ptr);
        CHECK_EQ(cfg.At("missing").GetTo(ptr), RetCode::NotFound);
        CHECK_EQ(ptr.get(), old_ptr);
    }

    TEST_CASE("const type test")
    {
        const char* buf = "i = 1;"
            "e = 1;"
            "f = 2.13;"
            "s = 'string';"
            "ca = { 3, 4, 5 };"
            "p = { 3, 4.56 };"
            "t = { 3, 4.56, 'inner string' };"
            "arr = { 3, 4, 5};"
            "vec = { 6, 7, 8 };"
            "set = { 9, 10, 11 };"
            "m = { {'a', 1}, {'b', 2} };"
            "stk = {12, 13, 14};"
            "fl = {15, 16, 17};";

        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE_EQ(cfg.Good(), true);

        // integer
        const int i = cfg.At("i");
        CHECK_EQ(i, 1);

        // enum
        const EInner e = cfg.At("e");
        CHECK_EQ(e, EInner::ei_1);

        // floating
        const float f = cfg.At("f");
        CHECK(doctest::Approx(f) == 2.13f);

        // string
        const string s = cfg.At("s");
        CHECK_EQ(s, "string");

        // std::pair
        const pair<int, double> p = cfg.At("p");
        CHECK_EQ(p.first, 3);
        CHECK(doctest::Approx(p.second) == 4.56);

        //std::tuple
        const tuple<int, double, string> t = cfg.At("t");
        CHECK_EQ(get<0>(t), 3);
        CHECK(doctest::Approx(get<1>(t)) == 4.56);
        CHECK_EQ(get<2>(t), "inner string");

        // std::array
        const array<int, 3> arr = cfg.At("arr");
        CHECK_EQ(arr[0], 3);
        CHECK_EQ(arr[1], 4);
        CHECK_EQ(arr[2], 5);

        // std::vector
        const vector<int> vec = cfg.At("vec");
        REQUIRE_EQ(vec.size(), 3);
        CHECK_EQ(vec[0], 6);
        CHECK_EQ(vec[1], 7);
        CHECK_EQ(vec[2], 8);

        // std::set
        const set<int> st = cfg.At("set");
        REQUIRE_EQ(st.size(), 3);
        CHECK(st.count(9));
        CHECK(st.count(10));
        CHECK(st.count(11));

        // std::map
        const map<string, int> m = cfg.At("m");
        REQUIRE_EQ(m.size(), 2);
        CHECK_EQ(m.at("a"), 1);
        CHECK_EQ(m.at("b"), 2);

        // std::stack
        const stack<int> stk = cfg.At("stk");
        {
            std::vector<int> stk_vec;
            auto stk_copy = stk;
            while (!stk_copy.empty()) {
                stk_vec.push_back(stk_copy.top());
                stk_copy.pop();
            }
            REQUIRE_EQ(stk_vec.size(), 3);
            CHECK_EQ(stk_vec[0], 14);
            CHECK_EQ(stk_vec[1], 13);
            CHECK_EQ(stk_vec[2], 12);
        }

        // std::forward_list
        const forward_list<int> fl = cfg.At("fl");
        {
            std::vector<int> fl_vec(fl.begin(), fl.end());
            REQUIRE_EQ(fl_vec.size(), 3);
            CHECK_EQ(fl_vec[0], 15);
            CHECK_EQ(fl_vec[1], 16);
            CHECK_EQ(fl_vec[2], 17);
        }
    }

    //////////////////////////////////////////////////
    //macro test
    class MacroTest
    {
    public:
        MacroTest() {}
        MacroTest(int a, double b, float c, const string& d)
            : inta(a)
            , doubleb(b)
            , floatc(c)
            , stringd(d)
        {
        }

        bool operator==(const MacroTest& r) const
        {
            return inta == r.inta &&
                abs(doubleb - r.doubleb) < 10e-5 &&
                abs(floatc - r.floatc) < 10e-5 &&
                stringd == r.stringd;
        }

    private:
        int inta;
        double doubleb;
        float floatc;
        string stringd;

    public:
        GZCFGIOLUA_DEFINE_BRIDGE_INTRUSIVE(MacroTest, inta, doubleb, floatc, stringd)
    };

    class MacroTest2
    {
    public:
        int inta;
        double doubleb;
        float floatc;
        string stringd;
    };

    GZCFGIOLUA_DEFINE_BRIDGE(MacroTest2, inta, doubleb, floatc, stringd)

        class MacroTest3
    {
    public:
        int inta;
        double doubleb;
        float floatcc;
        string stringdd;
    };

    GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP(MacroTest3, GZCFGIOLUA_GROUP_STRICT(inta, doubleb) GZCFGIOLUA_GROUP_NONSTRICT(floatcc, stringdd))

    class MacroTestNonStrictRef
    {
    public:
        int inta = 0;
        int& refb;

        MacroTestNonStrictRef(int& rb)
            : refb(rb)
        {}
    };

    GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP(
        MacroTestNonStrictRef,
        GZCFGIOLUA_GROUP_STRICT(inta)
        GZCFGIOLUA_GROUP_NONSTRICT(refb))

    class MacroTestNonStrictCArray
    {
    public:
        int inta = 0;
        int iarr[3] = { 1, 2, 3 };
    };

    GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP(
        MacroTestNonStrictCArray,
        GZCFGIOLUA_GROUP_STRICT(inta)
        GZCFGIOLUA_GROUP_NONSTRICT(iarr))

        TEST_CASE("MacroTest standalone")
    {
        const char* buf = R"(
                inta = 123
                doubleb = 3.1415926
                floatc = 3.14
                stringd = 'abc'
            )";

        auto  cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
        REQUIRE_EQ(cfg.LuaType(), LuaValueType::ROOT);

        SUBCASE("Macro test A")
        {
            MacroTest t = cfg;
            REQUIRE(t == MacroTest(123, 3.1415926, (float)3.14, "abc"));
        }
        SUBCASE("Macro test B")
        {
            REQUIRE_EQ(cfg.LuaType(), LuaValueType::ROOT);
            MacroTest2 t = cfg;
            CHECK_EQ(t.inta, 123);
            CHECK(t.doubleb == doctest::Approx(3.1415926));
            CHECK(t.floatc == doctest::Approx(3.14));
            CHECK_EQ(t.stringd, "abc");
        }

        SUBCASE("Macro test C")
        {
            REQUIRE_EQ(cfg.LuaType(), LuaValueType::ROOT);
            const char* s = "do not be found";
            MacroTest3 t{ 1, 1.23, (float)5.667, s };
            CHECK_EQ(RetCode::OK, cfg.GetTo(t));
            CHECK_EQ(t.inta, 123);
            CHECK(t.doubleb == doctest::Approx(3.1415926));
            CHECK(doctest::Approx(5.667) == t.floatcc);
            CHECK(t.stringdd == s);

            const char* buf = R"(
            inta = 123.445
            doubleb = 3.1415926
            floatc = 3.14
            stringd = 'abc'
        )";

            cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
            t = MacroTest3{ 1, 1.23, (float)5.667, s };
            CHECK_EQ(RetCode::TypeError, cfg.GetTo(t));

            buf = R"(
            inta = 123
            doubleb = 3.1415926
            floatcc = 3.14
            stringdd = 'abc'
        )";

            cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
            t = MacroTest3{ 1, 1.23, float(5.667), s };
            CHECK_EQ(RetCode::OK, cfg.GetTo(t));
            CHECK_EQ(t.inta, 123);
            CHECK(t.doubleb == doctest::Approx(3.1415926));
            CHECK(doctest::Approx(3.14) == t.floatcc);
            CHECK(t.stringdd == "abc");
        }

        SUBCASE("Macro test D non-strict reference")
        {
            int ref_target = 1;
            MacroTestNonStrictRef t(ref_target);
            const char* buf = R"(
                inta = 7
                refb = 456
            )";
            cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
            CHECK_EQ(RetCode::OK, cfg.GetTo(t));
            CHECK_EQ(t.inta, 7);
            CHECK_EQ(ref_target, 456);
        }

        SUBCASE("Macro test E non-strict C array")
        {
            MacroTestNonStrictCArray t;
            const char* buf = R"(
                inta = 42
            )";
            cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
            CHECK_EQ(RetCode::OK, cfg.GetTo(t));
            CHECK_EQ(t.inta, 42);
            CHECK_EQ(t.iarr[0], 1);
            CHECK_EQ(t.iarr[1], 2);
            CHECK_EQ(t.iarr[2], 3);

            buf = R"(
                inta = 10
                iarr = { 7, 8, 9 }
            )";
            cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
            t = MacroTestNonStrictCArray{};
            CHECK_EQ(RetCode::OK, cfg.GetTo(t));
            CHECK_EQ(t.inta, 10);
            CHECK_EQ(t.iarr[0], 7);
            CHECK_EQ(t.iarr[1], 8);
            CHECK_EQ(t.iarr[2], 9);

            buf = R"(
                inta = 1
                iarr = 'not a table'
            )";
            cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
            t = MacroTestNonStrictCArray{};
            CHECK_EQ(RetCode::OK, cfg.GetTo(t));
            CHECK_EQ(t.inta, 1);
            CHECK_EQ(t.iarr[0], 1);
            CHECK_EQ(t.iarr[1], 2);
            CHECK_EQ(t.iarr[2], 3);
        }
    }

    /////////////////////////////////////////////////////////////////
    //Enum Test
    enum ETest {
        etest_0,
        etest_1,
        etest_2,
    };

    enum ETestStr {
        etest_3,
        etest_4,
        etest_5,
    };

    GZCFGIO_DEFINE_ENUMSTR(ETestStr, {
        {etest_3, "etest_3"},
        {etest_4, "etest_4"},
        {etest_5, "etest_5"}
        })

    TEST_CASE("Map conversion preserves the original value error")
    {
        const char buf[] = R"(
            limits = {a = 256}
            pairs = {{"a", 256}}
            invalid_enum = {a = "unknown"}
            missing_field = {a = {"fake", {value = 123}}}
            numeric_name = {["1"] = 42}
            mixed = {a = 1, {"b", 2}}
        )";
        auto cfg = LuaCfgIo::LoadBuffer(buf, sizeof(buf) - 1);
        REQUIRE(cfg.Good());

        auto check = [&](const char* name, auto& target, RetCode expected) {
            INFO(std::string(name));
            auto node = cfg.At(name);
            REQUIRE(node.Good());
            auto top = LuaCfgIoTestHelper(cfg).StackTop();
            CHECK_EQ(node.GetTo(target), expected);
            CHECK_EQ(node.LastConversionCode(), expected);
            CHECK_EQ(node.ErrorCode(), RetCode::OK);
            CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), top);
        };
        std::map<std::string, uint8_t> limits{{"old", 7}};
        check("limits", limits, RetCode::OutOfRange);
        check("pairs", limits, RetCode::OutOfRange);
        check("mixed", limits, RetCode::TypeError);
        REQUIRE_EQ(limits.size(), 1);
        CHECK_EQ(limits.at("old"), 7);
        std::unordered_map<std::string, ETestStr> enums;
        check("invalid_enum", enums, RetCode::NotMatch);
        std::multimap<std::string, NonDefaultValueArgs> objects;
        check("missing_field", objects, RetCode::NotFound);
        CHECK(objects.empty());
        check("numeric_name", limits, RetCode::OK);
        CHECK_EQ(limits.at("1"), 42);
        CHECK_EQ(LuaCfgIoTestHelper(cfg).StackTop(), 0);
    }

    TEST_CASE("Enum test")
    {
        const char* buf = "etest = 1 \n eteststr = 'etest_5' test0='nomatch' testdouble=1.123";
        auto cfg = LuaCfgIo::LoadBuffer(buf, strlen(buf));
		REQUIRE_EQ(cfg.Good(), true);
        SUBCASE("normal enum")
        {
            REQUIRE_EQ(cfg.LuaType(), LuaValueType::ROOT);
            ETest etest;
            cfg.At("etest").GetTo(etest);
            CHECK_EQ(etest, etest_1);
        }

        SUBCASE("EnumStrTest")
        {
            REQUIRE_EQ(cfg.LuaType(), LuaValueType::ROOT);
            ETestStr etest;
            auto ret = cfg.At("eteststr").GetTo(etest);
            CHECK_EQ(ret, RetCode::OK);
            CHECK_EQ(etest, etest_5);

            ret = cfg.At("test0").GetTo(etest);
            CHECK_EQ(ret, RetCode::NotMatch);

            ret = cfg.At("test1").GetTo(etest);
            CHECK_EQ(ret, RetCode::NotFound);

            ret = cfg.At("testdouble").GetTo(etest);
            CHECK_EQ(ret, RetCode::TypeError);
        }
    }
    //////////////////////////////////////////////////////////////////////////
    //operator T() test
    class NonDefaultConT {
    public:
        NonDefaultConT() = default;
        //NonDefaultConT(int a) : a_(a) {}
        int a_;
    };

    GZCFGIOLUA_DEFINE_BRIDGE(NonDefaultConT, a_)

    TEST_CASE("operator T test")
    {
        auto cfg = LuaCfgIo::LoadBuffer("a_ = 42", strlen("a_ = 42"));
        NonDefaultConT t = cfg;
        CHECK_EQ(t.a_, 42);
    }
}
