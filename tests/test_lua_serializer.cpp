#include <sstream>
#include <cmath>
#include <iomanip>
#include <limits>
#include <deque>
#include <list>
#include <forward_list>
#include <set>
#include <map>
#include <unordered_set>
#include <unordered_map>
#include <stack>
#include <queue>
#include <iostream>
#include <atomic>

#include <doctest.h>
#include "lua_serializer.hpp"
#include "test_cfg_lua.h"

using namespace std;

TEST_CASE("Wide strings preserve native bytes in values and map keys")
{
	using namespace gz_cfgio;
	auto round_trip = [](const auto& value) {
		std::ostringstream os;
		os << serialize_to_lua(value);
		const auto source = "v = " + os.str();
		auto node = LuaCfgIo::LoadBuffer(source.data(), source.size()).At("v");
		std::decay_t<decltype(value)> copy;
		REQUIRE_EQ(node.GetTo(copy), RetCode::OK);
		CHECK(copy == value);
	};

	const std::wstring key(L"a\0\u4e2d", 3);
	round_trip(key);
	round_trip(std::u16string(u"\u4e2d\0b", 3));
	round_trip(std::u32string(U"\U0001F600"));
	round_trip(std::map<std::wstring, std::wstring>{{key, L""}, {L"a", key}});

	std::ostringstream os;
	os << "v = {[" << serialize_to_lua(key) << "] = 42}";
	const auto source = os.str();
	auto node = LuaCfgIo::LoadBuffer(source.data(), source.size()).At("v");
	std::map<std::wstring, int> values;
	REQUIRE_EQ(node.GetTo(values), RetCode::OK);
	REQUIRE_EQ(values.size(), 1u);
	CHECK(values.begin()->first == key);
	CHECK_EQ(values.begin()->second, 42);
}

TEST_CASE("Wide character array output respects the array bound")
{
	using namespace gz_cfgio;
	const wchar_t data[2] = {L'A', L'B'};
	std::ostringstream os;
	os << serialize_to_lua(data);
	const auto source = "v = " + os.str();
	auto node = LuaCfgIo::LoadBuffer(source.data(), source.size()).At("v");
	wchar_t copy[3] = {};
	REQUIRE_EQ(node.GetTo(copy), RetCode::OK);
	CHECK(std::wstring(copy, 2) == L"AB");
}

TEST_CASE("Incomplete wide characters leave destinations unchanged")
{
	using namespace gz_cfgio;
	if (sizeof(wchar_t) == 1)
		return;
	const char source[] = "v = 'abcde' t = {a = 1, b = 2}";
	auto cfg = LuaCfgIo::LoadBuffer(source, sizeof(source) - 1);
	auto node = cfg.At("v");
	std::wstring value = L"original";
	CHECK_EQ(node.GetTo(value), RetCode::TypeError);
	CHECK(value == L"original");
	wchar_t buffer[1] = {L'X'};
	CHECK_EQ(node.GetTo(buffer), RetCode::TypeError);
	CHECK(buffer[0] == L'X');
	std::map<std::wstring, int> values{{L"original", 42}};
	const auto original = values;
	CHECK_EQ(cfg.At("t").GetTo(values), RetCode::TypeError);
	CHECK(values == original);
}

TEST_CASE("C++ and Lua numeric output use the same literals")
{
	using namespace gz_cfgio;
	auto check = [](auto value, const std::string& expected) {
		std::ostringstream cpp;
		cpp << std::fixed << std::setprecision(2) << serialize_to_lua(value);
		REQUIRE_EQ(cpp.str(), expected);

		auto source = "v = " + cpp.str();
		auto node = LuaCfgIo::LoadBuffer(source.data(), source.size()).At("v");
		REQUIRE(node.Good());
		decltype(value) copy{};
		REQUIRE_EQ(node.GetTo(copy), RetCode::OK);
		if (std::isnan(value))
			CHECK(std::isnan(copy));
		else
			CHECK_EQ(copy, value);

		std::ostringstream lua;
		lua << std::fixed << std::setprecision(2);
		node.OutputLuaValue(lua);
		CHECK_EQ(lua.str(), cpp.str());
	};

	check(LUA_MININTEGER, "(-" + std::to_string(LUA_MAXINTEGER) + "-1)");
	check(42, "42");
	check(1.5f, "1.50");
	check(std::numeric_limits<double>::quiet_NaN(), "(0/0)");
	check(std::numeric_limits<float>::infinity(), "(1/0)");
	check(-std::numeric_limits<double>::infinity(), "(-1/0)");

	enum class Code : uint8_t { A = 65 };
	std::ostringstream os;
	os << serialize_to_lua(Code::A) << ' ' << serialize_to_lua(UINT64_MAX);
	CHECK_EQ(os.str(), "65 18446744073709551615");
}

TEST_CASE("lua output test for scalar and C array")
{
	using namespace gz_cfgio;
	{
		bool b = true;
		std::ostringstream os;
		OutputIndent indent = { 2, 2 };
		os << serialize_to_lua(b, "b").SetIndent(&indent);
		CHECK_EQ(os.str(), "  b = true");
	}
	{
		char c = 'A';
		std::ostringstream os;
		os << serialize_to_lua(c);
		CHECK_EQ(os.str(), "65");
	}
	{
		int i = 123;
		std::ostringstream os;
		os << serialize_to_lua(i);
		CHECK_EQ(os.str(), "123");
	}
	{
		double d = 3.14159;
		std::ostringstream os;
		os << serialize_to_lua(d);
		CHECK_EQ(os.str(), "3.14159");
	}
	{
		std::string s = "hello lua";
		std::ostringstream os;
		os << serialize_to_lua(s);
		CHECK_EQ(os.str(), "\"hello lua\"");
	}
	{
		int arr[3] = { 1, 2, 3 };
		std::ostringstream os;
		os << serialize_to_lua(arr);
		CHECK_EQ(os.str(), "{\n1, 2, 3\n}");
	}
	{
		char sza[] = "Hello";
		std::ostringstream os;
		os << serialize_to_lua(sza);
		CHECK_EQ(os.str(), "\"Hello\"");
	}
	{
		const char* sz = "Hello";
		std::ostringstream os;
		os << serialize_to_lua(sz);
		CHECK_EQ(os.str(), "\"Hello\"");
	}
	{
		char sz[] = "mutable";
		char* p = sz;
		std::ostringstream os;
		os << serialize_to_lua(p);
		CHECK_EQ(os.str(), "\"mutable\"");
	}
	{
		const char* sz = nullptr;
		std::ostringstream os;
		os << serialize_to_lua(sz, "sz");
		CHECK_EQ(os.str(), "sz = nil");
	}
	{
		std::string s("x\0y", 3);
		std::ostringstream os;
		os << serialize_to_lua(s);
		CHECK_EQ(os.str(), "\"x\\x00y\"");
	}
}

TEST_CASE("test lua output stl")
{
	using namespace gz_cfgio;
	{
		std::pair<int, double> p = { 42, 2.71828 };
		std::ostringstream os;
		os << serialize_to_lua(p);
		CHECK_EQ(os.str(), "{\n42, 2.71828\n}");
	}
	{
		std::tuple<int, double, std::string> t = { 7, 1.61803, "tuple" };
		std::ostringstream os;
		os << serialize_to_lua(t);
		CHECK_EQ(os.str(), "{\n7,\n1.61803,\n\"tuple\"\n}");
	}
	{
		std::array<float, 4> arr = { 0.1f, 0.2f, 0.3f, 0.4f };
		std::ostringstream os;
		os << serialize_to_lua(arr);
		CHECK_EQ(os.str(), "{\n0.1, 0.2, 0.3, 0.4\n}");
	}
	{
		std::vector<std::string> vec = { "one", "two", "three" };
		std::ostringstream os;
		os << serialize_to_lua(vec);
		CHECK_EQ(os.str(), "{\n\"one\",\n\"two\",\n\"three\"\n}");
	}

	{
		std::deque<int> dq = { 1, 2, 3 };
		std::ostringstream os;
		os << serialize_to_lua(dq);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("1"), std::string::npos);
		CHECK_NE(s.find("2"), std::string::npos);
		CHECK_NE(s.find("3"), std::string::npos);
	}

	{
		std::list<int> li = { 4, 5, 6 };
		std::ostringstream os;
		os << serialize_to_lua(li);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("4"), std::string::npos);
		CHECK_NE(s.find("5"), std::string::npos);
		CHECK_NE(s.find("6"), std::string::npos);
	}

	{
		std::forward_list<int> fl = { 7, 8, 9 };
		std::ostringstream os;
		os << serialize_to_lua(fl);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("7"), std::string::npos);
		CHECK_NE(s.find("8"), std::string::npos);
		CHECK_NE(s.find("9"), std::string::npos);
	}

	{
		std::set<int> st = { 10, 11, 12 };
		std::ostringstream os;
		os << serialize_to_lua(st);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("10"), std::string::npos);
		CHECK_NE(s.find("11"), std::string::npos);
		CHECK_NE(s.find("12"), std::string::npos);
	}

	{
		std::multiset<int> mst = { 13, 13, 14 };
		std::ostringstream os;
		os << serialize_to_lua(mst);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("13"), std::string::npos);
		CHECK_NE(s.find("14"), std::string::npos);
	}

	{
		std::unordered_set<int> ust = { 15, 16, 17 };
		std::ostringstream os;
		os << serialize_to_lua(ust);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("15"), std::string::npos);
		CHECK_NE(s.find("16"), std::string::npos);
		CHECK_NE(s.find("17"), std::string::npos);
	}

	{
		std::unordered_multiset<int> umst = { 18, 18, 19 };
		std::ostringstream os;
		os << serialize_to_lua(umst);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("18"), std::string::npos);
		CHECK_NE(s.find("19"), std::string::npos);
	}

	{
		std::map<int, int> m = { {1,4},{2,5} };
		std::ostringstream os;
		os << serialize_to_lua(m);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		// map output may use forms like "{ {1,4}, {2,5} }" or "{ [1]=4, [2]=5 }"
		CHECK_NE(s.find("1"), std::string::npos);
		CHECK_NE(s.find("4"), std::string::npos);
		CHECK_NE(s.find("2"), std::string::npos);
		CHECK_NE(s.find("5"), std::string::npos);
	}

	{
		std::multimap<int, int> mm = { {1,4},{2,5},{2,55} };
		std::ostringstream os;
		os << serialize_to_lua(mm);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("1"), std::string::npos);
		CHECK_NE(s.find("4"), std::string::npos);
		CHECK_NE(s.find("2"), std::string::npos);
		CHECK_NE(s.find("5"), std::string::npos);
		CHECK_NE(s.find("55"), std::string::npos);
	}

	{
		std::unordered_map<int, int> um = { {3,6},{4,7} };
		std::ostringstream os;
		os << serialize_to_lua(um);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("3"), std::string::npos);
		CHECK_NE(s.find("6"), std::string::npos);
		CHECK_NE(s.find("4"), std::string::npos);
		CHECK_NE(s.find("7"), std::string::npos);
	}

	{
		std::unordered_multimap<int, int> umm = { {5,8},{5,88} };
		std::ostringstream os;
		os << serialize_to_lua(umm);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("5"), std::string::npos);
		CHECK_NE(s.find("8"), std::string::npos);
		CHECK_NE(s.find("88"), std::string::npos);
	}

	{
		// stack, queue, priority_queue - check that elements are represented
		std::stack<int> stk;
		stk.push(1); stk.push(2); stk.push(3);
		std::ostringstream os;
		os << serialize_to_lua(stk);
		CHECK_EQ(os.str(), "{\n1, 2, 3\n}");
	}

	{
		std::queue<int> q;
		q.push(4); q.push(5); q.push(6);
		std::ostringstream os;
		os << serialize_to_lua(q);
		CHECK_EQ(os.str(), "{\n4, 5, 6\n}");
	}
	{
		std::priority_queue<int> pq;
		pq.push(9); pq.push(7); pq.push(8);
		std::ostringstream os;
		os << serialize_to_lua(pq);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		auto pos9 = s.find("9");
		auto pos7 = s.find("7");
		auto pos8 = s.find("8");
		CHECK_NE(pos9, std::string::npos);
		CHECK_NE(pos7, std::string::npos);
		CHECK_NE(pos8, std::string::npos);
		CHECK((pos9 < pos8 && pos9 < pos7) == true); // 9 should come before 8
	}
}

enum class ECStrTest{
	a,
	b,
};
GZCFGIO_DEFINE_ENUMSTR(ECStrTest, {
	{ECStrTest::a, "a"},
})

enum class ECBigValue : unsigned long long {
	big = 4294967296ULL,
};

TEST_CASE("test enum")
{
	using namespace test_luacfgio;
	using namespace gz_cfgio;
	{
		std::ostringstream os;
		os << serialize_to_lua(ECStrTest::a);
		CHECK_EQ(os.str(), "\"a\"");
	}
	{
		std::ostringstream os;
		os << serialize_to_lua(ECStrTest::b);
		CHECK_EQ(os.str(), "1");
	}
	{
		std::ostringstream os;
		os << serialize_to_lua(ECBigValue::big);
		CHECK_EQ(os.str(), "4294967296");
	}
}

TEST_CASE("test struct")
{
	using namespace test_luacfgio;
	using namespace gz_cfgio;
	InnerType0 t = { 1, 2.34 };
	std::ostringstream os;
	os << serialize_to_lua(t).OnlyChildren();
	CHECK_EQ(os.str(), "iia = 1\niib = 2.34\n");
}

TEST_CASE("test Alltype")
{
	const char* expected = 
R"(uch=0x40
ch=0x40
a = 1
b = 1.23456
c = 1.23
d = "alltypes's d"
e = 99
f = {
ia = 2,
ib = 2.34567,
ic = {
iia = 3,
iib = 3.45678,
},
}
g = 1
sz = "chararraytest00"
darr = {1.23, 3.14, 5.67}
p = {1, {iia = 3, iib = 3.45678}}
t = {1, 1.23456, "tuple"}
vec = {3, 4, 5}
ec = 1
arr = {4, 5, 6}
li = {7, 8, 9}
deq = {10, 11, 12}
st = {16, 17, 18}
mst = {16, 16, 17, 18}
ust = {19, 20, 21}
umst = {19, 20, 20, 21}
stk = {22, 23, 24}
que = {25, 26, 27}
pque = {30, 28, 29}
flist = {13, 14, 15}
m = {{1, 4}, {2, 5}, {3, 6}}
mm = {{1, 4}, {2, 5}, {2, 55}, {3, 6}}
um = {{1, 4}, {2, 5}, {3, 6}}
umm = {{1, 4}, {2, 5}, {2, 55}, {3, 6}}
m_s = {{"a", 4}, {"b", 5}, {"c", 6}}
mm_s = {{"a", 4}, {"b", 5}, {"c", 6}}
um_s = {{"a", 4}, {"b", 5}, {"c", 6}}
umm_s = {{"a", 4}, {"b", 5}, {"c", 6}}
)";
	
	using namespace test_luacfgio;
	using namespace gz_cfgio;
	AllTypes t;
    auto cfg = LuaCfgIo::LoadBuffer(expected, strlen(expected));
    REQUIRE_EQ(cfg.Good(), true);
    REQUIRE_EQ(cfg.GetTo(t), RetCode::OK);
	std::ostringstream os;
	os << serialize_to_lua(t).OnlyChildren();
	auto cfg_out = LuaCfgIo::LoadBuffer(os.str().c_str(), os.str().length());
	AllTypes t_reload;
    REQUIRE_EQ(cfg_out.Good(), true);
    REQUIRE_EQ(cfg_out.GetTo(t_reload), RetCode::OK);
	REQUIRE_EQ(t, t_reload);
	OutputIndent indent = { 0, 2 };
	std::cout << serialize_to_lua(t, "alltype_example").SetIndent(&indent) << std::endl;
}

TEST_CASE("test unique_ptr")
{
	using namespace test_luacfgio;
	using namespace gz_cfgio;
	auto make_inner = [](int iia, double iib) {
		auto ptr = std::make_unique<InnerType0>();
		ptr->iia = iia;
		ptr->iib = iib;
		return ptr;
	};

	{
		std::unique_ptr<InnerType0> t_ptr = make_inner(1, 2.34);
		std::ostringstream os;
		os << serialize_to_lua(t_ptr, "ptr");
		CHECK_EQ(os.str(), "ptr = {\niia = 1,\niib = 2.34,\n}");
	}
	{
		const std::unique_ptr<InnerType0> t_ptr = make_inner(3, 4.56);
		std::ostringstream os;
		os << serialize_to_lua(t_ptr, "ptr");
		CHECK_EQ(os.str(), "ptr = {\niia = 3,\niib = 4.56,\n}");
	}
	{
		std::unique_ptr<InnerType0> t_ptr = make_inner(1, 2.34);
		std::ostringstream os;
		OutputIndent indent = { 2, 2 };
		os << serialize_to_lua(t_ptr, "ptr").SetIndent(&indent);
		CHECK_EQ(os.str(), "  ptr = {\n    iia = 1,\n    iib = 2.34,\n  }");
	}
	{
		std::unique_ptr<InnerType0> t_ptr;
		std::ostringstream os;
		os << serialize_to_lua(t_ptr, "ptr");
		CHECK_EQ(os.str(), "ptr = nil");
	}
	{
		UniquePtrTypes t;
		t.ptr = make_inner(5, 6.78);
		t.pi = std::make_unique<int>(9);

		std::ostringstream os;
		os << serialize_to_lua(t).OnlyChildren();
		CHECK_EQ(os.str(), "ptr = {\niia = 5,\niib = 6.78,\n}\npi = 9\nempty = nil\n");
	}
}

TEST_CASE("test atomic")
{
	using namespace test_luacfgio;
	using namespace gz_cfgio;

	{
		std::atomic<int> ai(123);
		std::ostringstream os;
		os << serialize_to_lua(ai);
		CHECK_EQ(os.str(), "123");
	}
	{
		const std::atomic<int> ai(456);
		std::ostringstream os;
		os << serialize_to_lua(ai, "ai");
		CHECK_EQ(os.str(), "ai = 456");
	}
	{
		std::atomic<double> ad(3.25);
		std::ostringstream os;
		os << serialize_to_lua(ad);
		CHECK_EQ(os.str(), "3.25");
	}
	{
		std::atomic<bool> ab(true);
		std::ostringstream os;
		os << serialize_to_lua(ab, "ab");
		CHECK_EQ(os.str(), "ab = true");
	}
	{
		AtomicTypes t;
		t.ai.store(-7);
		t.ad.store(8.25);
		t.ach.store('A');

		std::ostringstream os;
		os << serialize_to_lua(t).OnlyChildren();
		CHECK_EQ(os.str(), "ai = -7\nad = 8.25\nach = 65\n");
	}
}
