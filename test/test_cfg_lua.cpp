#include "cfg_with_lua.hpp"
#include <gtest/gtest.h>

namespace test_cfg_lua{

    using namespace std;
    using namespace gz_cfgio;
    TEST(CfgLuaContentTestA, Loadbuf)
    {
        const char* buf = R"(
            a = 1
            b = 2.0
            c = 'string'
        )";
        auto cfg = gz_cfgio::LuaCfg::LoadBuffer(buf, strlen(buf));
        EXPECT_EQ(cfg.CurrentType(), LuaValueType::ROOT);

        buf = R"(
            a 33
            b 44
        )";

        auto cfg1 = gz_cfgio::LuaCfg::LoadBuffer(buf, strlen(buf), nullptr);
        EXPECT_EQ(cfg1.CurrentType(), LuaValueType::Error);
    }

    class MacroTest
    {
    public:
        MacroTest(){}
        MacroTest(int a, double b, float c, const string& d)
            : inta(a)
            , doubleb(b)
            , floatc(c)
            , stringd(d)
        {}

        bool operator==(const MacroTest& r)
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
        GZ_CFGIO_LUA_DEFINE_BRIDGE_intrusive(MacroTest, inta, doubleb, floatc, stringd);
    };

    class CfgLuaContentTest: public testing::Test{
    protected:
        void SetUp() override
        {
            const char *buf = R"(
                inta = 123
                doubleb = 3.1415926
                floatc = 3.14
                stringd = 'abc'
            )";

            cfg = LuaCfg::LoadBuffer(buf, strlen(buf));
        }

        LuaCfg cfg;
    };

    TEST_F(CfgLuaContentTest, MacroTestA)
    {
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        MacroTest t = cfg;
        ASSERT_TRUE(t == MacroTest(123, 3.1415926, 3.14, "abc"));
    }

    class MacroTest2
    {
    public:
        int inta;
        double doubleb;
        float floatc;
        string stringd;
    };

    GZ_CFGIO_LUA_DEFINE_BRIDGE(MacroTest2, inta, doubleb, floatc, stringd);
    
    TEST_F(CfgLuaContentTest, MacroTestB)
    {
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        MacroTest2 t = cfg;
        EXPECT_EQ(t.inta, 123);
        EXPECT_DOUBLE_EQ(t.doubleb, 3.1415926);
        EXPECT_FLOAT_EQ(t.floatc, 3.14);
        EXPECT_EQ(t.stringd, "abc");
    }

    class CfgLuaEnumFromTest: public testing::Test{
    protected:
        void SetUp()override{
            const char* buf = "etest = 1 \n eteststr = 'etest_5'";
            cfg = LuaCfg::LoadBuffer(buf, strlen(buf), error_h);
        }

        LuaCfg cfg;
        LuaErrorHandler_t error_h = [](const string& str){cout << str << endl;};
    };

    enum ETest{
        etest_0,
        etest_1,
        etest_2,
    };

    enum ETestStr{
        etest_3,
        etest_4,
        etest_5,
    };

    GZ_CFGIO_LUA_DEFINE_ENUMSTR(ETestStr, {
        {etest_3, "etest_3"},
        {etest_4, "etest_4"},
        {etest_5, "etest_5"}
    })

    TEST_F(CfgLuaEnumFromTest, EnumTest)
    {
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        ETest etest;
        cfg.at("etest").get_to(etest);
        EXPECT_EQ(etest, etest_1);
    }

    TEST_F(CfgLuaEnumFromTest, EnumStrTest)
    {
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        ETestStr etest;
        cfg.at("eteststr").get_to(etest);
        EXPECT_EQ(etest, etest_5);
    }
}