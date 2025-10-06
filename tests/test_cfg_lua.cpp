#include <fstream>
#define DEBUG 1
#include <cfg_with_lua.hpp>
#include <deque>
#include <forward_list>
#include <stack>
#include <queue>
#include <set>
#include <map>
#include <unordered_set>
#include <unordered_map>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

namespace test_cfg_lua{

    using namespace std;
    using namespace gz_cfgio;
    const auto err_handler = [](const string& err){ cout << err << endl; };

    TEST_CASE("Load buffer test")
    {
        const char* buf = R"(a = 1; b = 2.0; c = 'string'; d = {1.1, 1.2, nil, 1.4, a=1, 1.6})";
        auto cfg = gz_cfgio::LuaCfg::LoadBuffer(buf, strlen(buf));
        CHECK_EQ(cfg.CurrentType(), LuaValueType::ROOT);
		cfg.at("d");
		cout << "size : " << cfg.CurrentSize() << endl;

        buf = R"(
            a 33
            b 44
        )";

        auto cfg1 = gz_cfgio::LuaCfg::LoadBuffer(buf, strlen(buf), err_handler);
        CHECK_EQ(cfg1.CurrentType(), LuaValueType::NONE);

        //todo binary buffer
    }

    TEST_CASE("LoadFile test")
    {
        const char* buf = "a = 1\n b = 2.0\n --this is a comment\n c = 'string'";
        const char* lua_file = "./test.lua";
        ofstream ofs(lua_file);
        ofs.write(buf, strlen(buf));
        ofs.close();

        auto cfg = gz_cfgio::LuaCfg::LoadFile(lua_file);
        CHECK_EQ(cfg.CurrentType(), LuaValueType::ROOT);

        buf = R"(
            a 33
            b 44
        )";
        const char* lua_file_err = "./test_err.lua";
        ofstream ofs1(lua_file_err);
        ofs1.write(buf, strlen(buf));
        ofs1.close();
        auto cfg1 = gz_cfgio::LuaCfg::LoadFile(lua_file_err, err_handler);
        CHECK_EQ(cfg1.CurrentType(), LuaValueType::NONE);
    }

    TEST_CASE("EmptyCfg")
    {
        auto cfg = LuaCfg::CreateEmptyCfg(err_handler);
        cfg.at("aaa");
        REQUIRE_EQ(cfg.CurrentType(), LuaValueType::Nil);
        cfg.DisgardCurrent();
        REQUIRE_EQ(cfg.CurrentType(), LuaValueType::ROOT);
        //TODO insert sth.
    }

    TEST_CASE("ConstructEtc")
    {
        LuaCfg cfg;
        CHECK_EQ(cfg.CurrentType(), LuaValueType::NONE);

        lua_State* L = nullptr;
        //not allowed
        //LuaCfg cfg1(cfg);
        //LuaCfg cfg2 = cfg;
        //LuaCfg cfg3(L);

        LuaCfg cfg4(std::move(cfg));
        CHECK_EQ(cfg4.CurrentType(), LuaValueType::NONE);

        cfg4 = LuaCfg::CreateEmptyCfg();
        CHECK_EQ(cfg4.CurrentType(), LuaValueType::ROOT);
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
        list<int> li;
        deque<int> deq;
        set<int> st;
		multiset<int> mst;
        unordered_set<int> ust;
		unordered_multiset<int> umst;
		stack<int> stk;
		queue<int> que;
		priority_queue<int> pque;
		forward_list<int> flist;
        map<int, int> m;
		multimap<int, int> mm;
		unordered_map<int, int> um;
		unordered_multimap<int, int> umm;
        
        map<string, int> m_s;
		multimap<string, int> mm_s;
		unordered_map<string, int> um_s;
		unordered_multimap<string, int> umm_s;
    };

    GZCFGIOLUA_DEFINE_BRIDGE(AllTypes, a, b, c, d, e, f, g, sz, darr, vec, ec, arr, li, deq, st, 
        mst, ust, umst, stk, que, pque, flist, m, mm, um, umm, m_s, mm_s, um_s, umm_s)

    ////////////////////////////////////////////////////////
    // Test from
    TEST_CASE("fromlua test") {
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
        vec = {3, 4, nil, 0x10}
        ec = 1;
        arr = {4, 5, 6}; li = {7, 8, 9}
        deq = {10, 11, 12}
        flist = {13, 14, nil, 15}
        st = {16, 17, 18}
        mst = {16, 17, 18, nil, 16}
        ust = {19, 20, 20, 21}
        umst = {19, 20, 20, 21}
        stk = {22, 23, 24}
        que = {25, 26, 27}
        pque = {28, 29, 30}
        m = { [1]=4, [2]=5, [3]=6 }
        mm = { [1]=4, [2]=5, [3]=6 }
        um = { [1]=4, [2]=5, [3]=6 }
        umm = { [1]=4, [2]=5, [3]=6 }
        m_s = { a=4, b=5, c=6 }
        mm_s = { a=4, b=5, c=6 }
        um_s = { a=4, b=5, c=6 }
        umm_s = { a=4, b=5, c=6 }
        )";

        auto cfg = LuaCfg::LoadBuffer(buf, strlen(buf), err_handler);
        REQUIRE_NE(cfg.CurrentType(), LuaValueType::NONE);

        SUBCASE("At and stack check")
        {
            REQUIRE_EQ(cfg.at("a").CurrentType(), LuaValueType::Number);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 1);
            cfg.DisgardCurrent();
            REQUIRE_EQ(cfg.at("b").CurrentType(), LuaValueType::Number);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 1);
            cfg.DisgardCurrent();
            REQUIRE_EQ(cfg.at("d").CurrentType(), LuaValueType::String);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 1);
            cfg.DisgardCurrent();
            REQUIRE_EQ(cfg.at("f").CurrentType(), LuaValueType::Table);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 1);
            REQUIRE_EQ(cfg.at("ia").CurrentType(), LuaValueType::Number);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 2);
            cfg.DisgardCurrent();
            cfg.DisgardCurrent();
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.CurrentType(), LuaValueType::ROOT);

            AllTypes at;
            REQUIRE_EQ(cfg.at("a").get_to(at.a), RetCode::OK);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(at.a, 1);
        }
        SUBCASE("GetTo and stack check")
        {
            AllTypes at;
            REQUIRE_EQ(cfg.at("a").get_to(at.a), RetCode::OK);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.at("b").get_to(at.b), RetCode::OK);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.at("d").get_to(at.d), RetCode::OK);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.at("f").get_to(at.f), RetCode::OK);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.CurrentType(), LuaValueType::ROOT);
            //integer
            int i;
            REQUIRE_EQ(cfg.at("h").get_to(i), RetCode::NotFound);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.at("d").get_to(i), RetCode::TypeError);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.at("f").get_to(i), RetCode::TypeError);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            //float
            double d;
            REQUIRE_EQ(cfg.at("h").get_to(d), RetCode::NotFound);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.at("e").get_to(d), RetCode::OK);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.at("d").get_to(d), RetCode::TypeError);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.at("f").get_to(d), RetCode::TypeError);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            //string
            string s;
            REQUIRE_EQ(cfg.at("h").get_to(s), RetCode::NotFound);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.at("b").get_to(s), RetCode::TypeError);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
            REQUIRE_EQ(cfg.at("f").get_to(s), RetCode::TypeError);
            REQUIRE_EQ(cfg.CurrentDataCountInStack(), 0);
		}
        //#alltypes
        SUBCASE("All type test")
        {
            AllTypes alltest;
            auto ret = cfg.get_to(alltest);
            REQUIRE_MESSAGE(ret == RetCode::OK, cfg.LastEntryName(), " : ", rc_to_str(ret));

            CHECK_EQ(alltest.a, 1);
            CHECK(alltest.b == doctest::Approx(1.23456));
            CHECK(alltest.c == doctest::Approx(1.23));
            CHECK(alltest.d == "alltypes's d");
            CHECK_EQ(alltest.e, 0x6a);
            CHECK_EQ(alltest.f.ia, 2);
            CHECK(alltest.f.ib == doctest::Approx(2.34567));
            CHECK_EQ(alltest.f.ic.iia, 3);
            CHECK(alltest.f.ic.iib == doctest::Approx(3.45678));
            CHECK_EQ(cfg.CurrentType(), LuaValueType::ROOT);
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
			REQUIRE_EQ(alltest.mm.size(), 3);
			CHECK_EQ(alltest.mm.count(1), 1);
			CHECK_EQ(alltest.mm.count(2), 1);
			CHECK_EQ(alltest.mm.count(3), 1);
			CHECK_EQ(alltest.mm.find(1)->second, 4);
			CHECK_EQ(alltest.mm.find(2)->second, 5);
			CHECK_EQ(alltest.mm.find(3)->second, 6);

			// std::unordered_map<int, int>
			REQUIRE_EQ(alltest.um.size(), 3);
			CHECK_EQ(alltest.um.at(1), 4);
			CHECK_EQ(alltest.um.at(2), 5);
			CHECK_EQ(alltest.um.at(3), 6);

			// std::unordered_multimap<int, int>
			REQUIRE_EQ(alltest.umm.size(), 3);
			CHECK_EQ(alltest.umm.count(1), 1);
			CHECK_EQ(alltest.umm.count(2), 1);
			CHECK_EQ(alltest.umm.count(3), 1);
			CHECK_EQ(alltest.umm.find(1)->second, 4);
			CHECK_EQ(alltest.umm.find(2)->second, 5);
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
            CHECK_EQ(alltest.umm_s.find("c")->second, 6);        }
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
        GZCFGIOLUA_DEFINE_BRIDGE_intrusive(MacroTest, inta, doubleb, floatc, stringd)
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

    TEST_CASE("MacroTest standalone")
    {
        const char* buf = R"(
                inta = 123
                doubleb = 3.1415926
                floatc = 3.14
                stringd = 'abc'
            )";

        auto  cfg = LuaCfg::LoadBuffer(buf, strlen(buf));
        REQUIRE_EQ(cfg.CurrentType(), LuaValueType::ROOT);

        SUBCASE("Macro test A")
        {
            MacroTest t = cfg;
            REQUIRE(t == MacroTest(123, 3.1415926, 3.14, "abc"));
        }
        SUBCASE("Macro test B")
        {
            REQUIRE_EQ(cfg.CurrentType(), LuaValueType::ROOT);
            MacroTest2 t = cfg;
            CHECK_EQ(t.inta, 123);
            CHECK(t.doubleb == doctest::Approx(3.1415926));
            CHECK(t.floatc == doctest::Approx(3.14));
            CHECK_EQ(t.stringd, "abc");
        }

        SUBCASE("Macro test C")
        {
            REQUIRE_EQ(cfg.CurrentType(), LuaValueType::ROOT);
            const char* s = "do not be found";
            MacroTest3 t{ 1, 1.23, 5.667, s };
            CHECK_EQ(RetCode::OK, cfg.get_to(t));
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

            cfg = LuaCfg::LoadBuffer(buf, strlen(buf));
            t = MacroTest3{ 1, 1.23, 5.667, s };
            CHECK_EQ(RetCode::TypeError, cfg.get_to(t));

            buf = R"(
            inta = 123
            doubleb = 3.1415926
            floatcc = 3.14
            stringdd = 'abc'
        )";

            cfg = LuaCfg::LoadBuffer(buf, strlen(buf));
            t = MacroTest3{ 1, 1.23, 5.667, s };
            CHECK_EQ(RetCode::OK, cfg.get_to(t));
            CHECK_EQ(t.inta, 123);
            CHECK(t.doubleb == doctest::Approx(3.1415926));
            CHECK(doctest::Approx(3.14) == t.floatcc);
            CHECK(t.stringdd == "abc");
        }
    }
    
    /////////////////////////////////////////////////////////////////
    //Enum Test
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

    TEST_CASE("Enum test")
    {
        const char* buf = "etest = 1 \n eteststr = 'etest_5' test0='nomatch' testdouble=1.123";
        auto cfg = LuaCfg::LoadBuffer(buf, strlen(buf), [](const string& str){cout << str << endl;});
        SUBCASE("normal enum")
        {
            REQUIRE_EQ(cfg.CurrentType(), LuaValueType::ROOT);
            ETest etest;
            cfg.at("etest").get_to(etest);
            CHECK_EQ(etest, etest_1);
        }

        SUBCASE("EnumStrTest")
        {
            REQUIRE_EQ(cfg.CurrentType(), LuaValueType::ROOT);
            ETestStr etest;
            auto ret = cfg.at("eteststr").get_to(etest);
            CHECK_EQ(ret, RetCode::OK);
            CHECK_EQ(etest, etest_5);

            ret = cfg.at("test0").get_to(etest);
            CHECK_EQ(ret, RetCode::NotMatch);

            ret = cfg.at("test1").get_to(etest);
            CHECK_EQ(ret, RetCode::NotFound);

            ret = cfg.at("testdouble").get_to(etest);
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
		auto cfg = LuaCfg::LoadBuffer("a_ = 42", strlen("a_ = 42"));
        NonDefaultConT t = cfg;
		CHECK_EQ(t.a_, 42);
    }
}

