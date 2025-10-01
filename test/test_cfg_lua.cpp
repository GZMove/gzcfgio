#include <fstream>
#define DEBUG 1
#include "cfg_with_lua.hpp"
#include <gtest/gtest.h>

namespace test_cfg_lua{

    using namespace std;
    using namespace gz_cfgio;
    const auto err_handler = [](const string& err){ cout << err << endl; };

    TEST(CfgLuaTestLoad, LoadBuf)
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

        auto cfg1 = gz_cfgio::LuaCfg::LoadBuffer(buf, strlen(buf), err_handler);
        EXPECT_EQ(cfg1.CurrentType(), LuaValueType::NONE);

        //todo binary buffer
    }

    TEST(CfgLuaTestLoad, LoadFile)
    {
        const char* buf = "a = 1\n b = 2.0\n --this is a comment\n c = 'string'";
        const char* lua_file = "./test.lua";
        ofstream ofs(lua_file);
        ofs.write(buf, strlen(buf));
        ofs.close();

        auto cfg = gz_cfgio::LuaCfg::LoadFile(lua_file);
        EXPECT_EQ(cfg.CurrentType(), LuaValueType::ROOT);

        buf = R"(
            a 33
            b 44
        )";
        const char* lua_file_err = "./test_err.lua";
        ofstream ofs1(lua_file_err);
        ofs1.write(buf, strlen(buf));
        ofs1.close();
        auto cfg1 = gz_cfgio::LuaCfg::LoadFile(lua_file_err, err_handler);
        EXPECT_EQ(cfg1.CurrentType(), LuaValueType::NONE);
    }

    TEST(CfgLuaTestLoad, EmptyCfg)
    {
        auto cfg = LuaCfg::CreateEmptyCfg(err_handler);
        cfg.at("aaa");
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::Nil);
        cfg.DisgardCurrent();
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        //TODO insert sth.
    }

    TEST(LuaCfgTest, ConstructEtc)
    {
        LuaCfg cfg;
        EXPECT_EQ(cfg.CurrentType(), LuaValueType::NONE);

        lua_State* L = nullptr;
        //not allowed
        //LuaCfg cfg1(cfg);
        //LuaCfg cfg2 = cfg;
        //LuaCfg cfg3(L);

        LuaCfg cfg4(std::move(cfg));
        EXPECT_EQ(cfg4.CurrentType(), LuaValueType::NONE);

        cfg4 = LuaCfg::CreateEmptyCfg();
        EXPECT_EQ(cfg4.CurrentType(), LuaValueType::ROOT);
    }

    struct InnerType0{
        int iia;
        double iib;
    };
    GZCFGIOLUA_DEFINE_BRIDGE(InnerType0, iia, iib);
    struct InnerType{
        int ia;
        double ib;
        InnerType0 ic;
    };

    GZCFGIOLUA_DEFINE_BRIDGE(InnerType, ia, ib, ic);

    enum EInner{
        ei_0,
        ei_1,
    };
    enum class ECTest{
        ec_0,
        ec_1,
    };
    struct AllTypes{
        int a;
        double b;
        float c;
        string d;
        char e;
        InnerType f;
        EInner g;
        char sz[16];
        double darr[3];
        vector<int> vec;
        ECTest ec;
        array<int, 3> arr;
        //todo array type
    };

    GZCFGIOLUA_DEFINE_BRIDGE(AllTypes, a, b, c, d, e, f, g, sz, darr, vec, ec, arr);

    ////////////////////////////////////////////////////////
    // Test from
    class LuaCfgTestFrom : public testing::Test{
    protected:
        void SetUp() override{
        const char* buf = R"(a = 1 b=1.23456 c=1.23 d="alltypes's d" e=0x6a
        f={
            ia=2,
            ib=2.34567,
            ic={
                iia = 3,
                iib = 3.45678
            }
        }
        g = 1
        sz = 'chararraytest00'
        darr = {1.23, 3.14, 5.67};
        vec = {3, 4, 0x10}
        ec = 1;
        arr = {4, 5, 6}
        )";

        cfg = LuaCfg::LoadBuffer(buf, strlen(buf), err_handler);
        ASSERT_NE(cfg.CurrentType(), LuaValueType::NONE);
        }

        LuaCfg cfg;
    };
    //at() && stack check
    TEST_F(LuaCfgTestFrom, At)
    {
        ASSERT_EQ(cfg.at("a").CurrentType(), LuaValueType::Number);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 1);
        cfg.DisgardCurrent();
        ASSERT_EQ(cfg.at("b").CurrentType(), LuaValueType::Number);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 1);
        cfg.DisgardCurrent();
        ASSERT_EQ(cfg.at("d").CurrentType(), LuaValueType::String);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 1);
        cfg.DisgardCurrent();
        ASSERT_EQ(cfg.at("f").CurrentType(), LuaValueType::Table);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 1);
        ASSERT_EQ(cfg.at("ia").CurrentType(), LuaValueType::Number);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 2);
        cfg.DisgardCurrent();
        cfg.DisgardCurrent();
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        
        AllTypes at;
        ASSERT_EQ(cfg.at("a").get_to(at.a), RetCode::OK);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(at.a, 1);
    }

    // [] && stack check
    TEST_F(LuaCfgTestFrom, Operator0)
    {

    }

    //get_to && stack check
    TEST_F(LuaCfgTestFrom, GetTo)
    {
        AllTypes at;
        ASSERT_EQ(cfg.at("a").get_to(at.a), RetCode::OK);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.at("b").get_to(at.b), RetCode::OK);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.at("d").get_to(at.d), RetCode::OK);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.at("f").get_to(at.f), RetCode::OK);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);

        //integer
        int i;
        ASSERT_EQ(cfg.at("h").get_to(i), RetCode::NotFound);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.at("d").get_to(i), RetCode::TypeError);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.at("f").get_to(i), RetCode::TypeError);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);

        //float
        double d;
        ASSERT_EQ(cfg.at("h").get_to(d), RetCode::NotFound);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.at("e").get_to(d), RetCode::OK);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.at("d").get_to(d), RetCode::TypeError);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.at("f").get_to(d), RetCode::TypeError);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);

        //string
        string s;
        ASSERT_EQ(cfg.at("h").get_to(s), RetCode::NotFound);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.at("b").get_to(s), RetCode::TypeError);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
        ASSERT_EQ(cfg.at("f").get_to(s), RetCode::TypeError);
        ASSERT_EQ(cfg.CurrentDataCountInStack(), 0);
    }

    //= && stack check
    TEST_F(LuaCfgTestFrom, Operator1)
    {

    }

    TEST_F(LuaCfgTestFrom, alltypes)
    {
        AllTypes alltest;
        auto ret = cfg.get_to(alltest);
        if(ret != RetCode::OK)
        {
            cout << cfg.LastEntryName() << " : " << rc_to_str(ret) << endl;
        }
        ASSERT_EQ(ret, RetCode::OK);

        EXPECT_EQ(alltest.a, 1);
        EXPECT_DOUBLE_EQ(alltest.b, 1.23456);
        EXPECT_FLOAT_EQ(alltest.c, 1.23);
        EXPECT_TRUE(alltest.d == "alltypes's d");
        EXPECT_EQ(alltest.e, 0x6a);
        EXPECT_EQ(alltest.f.ia, 2);
        EXPECT_DOUBLE_EQ(alltest.f.ib, 2.34567);
        EXPECT_EQ(alltest.f.ic.iia, 3);
        EXPECT_DOUBLE_EQ(alltest.f.ic.iib, 3.45678);
        EXPECT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        EXPECT_TRUE(alltest.sz == string("chararraytest00"));
        EXPECT_DOUBLE_EQ(alltest.darr[0], 1.23);
        EXPECT_DOUBLE_EQ(alltest.darr[1], 3.14);
        EXPECT_DOUBLE_EQ(alltest.darr[2], 5.67);
        ASSERT_EQ(alltest.vec.size(), 3);
        EXPECT_EQ(alltest.vec[0], 3);
        EXPECT_EQ(alltest.vec[1], 4);
        EXPECT_EQ(alltest.vec[2], 0x10);
        EXPECT_EQ(alltest.ec, ECTest::ec_1);
        EXPECT_EQ(alltest.arr[0], 4);
        EXPECT_EQ(alltest.arr[1], 5);
        EXPECT_EQ(alltest.arr[2], 6);
    }

    //////////////////////////////////////////////////
    //macro test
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
        GZCFGIOLUA_DEFINE_BRIDGE_intrusive(MacroTest, inta, doubleb, floatc, stringd)
    };

    class CfgLuaTestMacro: public testing::Test{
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

    TEST_F(CfgLuaTestMacro, MacroTestA)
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

    GZCFGIOLUA_DEFINE_BRIDGE(MacroTest2, inta, doubleb, floatc, stringd)

    TEST_F(CfgLuaTestMacro, MacroTestB)
    {
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        MacroTest2 t = cfg;
        EXPECT_EQ(t.inta, 123);
        EXPECT_DOUBLE_EQ(t.doubleb, 3.1415926);
        EXPECT_FLOAT_EQ(t.floatc, 3.14);
        EXPECT_EQ(t.stringd, "abc");
    }

    class MacroTest3
    {
    public:
        int inta;
        double doubleb;
        float floatcc;
        string stringdd;
    };

    GZCFGIOLUA_DEFINE_BRIDGE_WITH_GROUP(MacroTest3, GZCFGIOLUA_GROUP_STRICT(inta, doubleb) GZCFGIOLUA_GROUP_NONSTRICT(floatcc, stringdd))

    TEST_F(CfgLuaTestMacro, MacroTestC)
    {
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        const char* s = "do not be found";
        MacroTest3 t{1, 1.23, 5.667, s};
        EXPECT_EQ(RetCode::OK, cfg.get_to(t));
        EXPECT_EQ(t.inta, 123);
        EXPECT_DOUBLE_EQ(t.doubleb, 3.1415926);
        EXPECT_FLOAT_EQ(5.667, t.floatcc);
        EXPECT_TRUE(t.stringdd == s);

        const char *buf = R"(
            inta = 123.445
            doubleb = 3.1415926
            floatc = 3.14
            stringd = 'abc'
        )";

        cfg = LuaCfg::LoadBuffer(buf, strlen(buf));
        t = MacroTest3{1, 1.23, 5.667, s};
        EXPECT_EQ(RetCode::TypeError, cfg.get_to(t));
        
        buf = R"(
            inta = 123
            doubleb = 3.1415926
            floatcc = 3.14
            stringdd = 'abc'
        )";

        cfg = LuaCfg::LoadBuffer(buf, strlen(buf));
        t = MacroTest3{1, 1.23, 5.667, s};
        EXPECT_EQ(RetCode::OK, cfg.get_to(t));
        EXPECT_EQ(t.inta, 123);
        EXPECT_DOUBLE_EQ(t.doubleb, 3.1415926);
        EXPECT_FLOAT_EQ(3.14, t.floatcc);
        EXPECT_TRUE(t.stringdd == "abc");
    }
    
    /////////////////////////////////////////////////////////////////
    //Enum Test
    class CfgLuaTestEnum: public testing::Test{
    protected:
        void SetUp()override{
            const char* buf = "etest = 1 \n eteststr = 'etest_5' test0='nomatch' testdouble=1.123";
            cfg = LuaCfg::LoadBuffer(buf, strlen(buf), [](const string& str){cout << str << endl;});
        }

        LuaCfg cfg;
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

    GZCFGIOLUA_DEFINE_ENUMSTR(ETestStr, {
        {etest_3, "etest_3"},
        {etest_4, "etest_4"},
        {etest_5, "etest_5"}
    })

    TEST_F(CfgLuaTestEnum, EnumTest)
    {
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        ETest etest;
        cfg.at("etest").get_to(etest);
        EXPECT_EQ(etest, etest_1);
    }

    TEST_F(CfgLuaTestEnum, EnumStrTest)
    {
        ASSERT_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        ETestStr etest;
        auto ret = cfg.at("eteststr").get_to(etest);
        EXPECT_EQ(ret, RetCode::OK);
        EXPECT_EQ(etest, etest_5);

        ret = cfg.at("test0").get_to(etest);
        EXPECT_EQ(ret, RetCode::NotMatch);

        ret = cfg.at("test1").get_to(etest);
        EXPECT_EQ(ret, RetCode::NotFound);

        ret = cfg.at("testdouble").get_to(etest);
        EXPECT_EQ(ret, RetCode::TypeError);
    }
}
