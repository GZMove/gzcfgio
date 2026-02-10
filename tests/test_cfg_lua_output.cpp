#pragma once

#define _HAS_ITERATOR_DEBUGGING 0
#include <sstream>
#include <deque>
#include <list>
#include <forward_list>
#include <set>
#include <map>
#include <unordered_set>
#include <unordered_map>
#include <stack>
#include <queue>

#include <doctest.h>
//#include "cfg_with_lua.hpp"
#include "enum_def.h"
#include "cfg_lua_output.hpp"
#include "test_cfg_lua.h"

using namespace std;
TEST_CASE("lua output test for scalar and C array")
{
	using namespace gz_cfgio;
	{
		bool b = true;
		std::ostringstream os;
		OutputIndent indent = { 2, 2 };
		os << lua_output(b, "b").SetIndent(&indent);
		CHECK_EQ(os.str(), "  b = true");
	}
	{
		char c = 'A';
		std::ostringstream os;
		os << lua_output(c);
		CHECK_EQ(os.str(), "65");
	}
	{
		int i = 123;
		std::ostringstream os;
		os << lua_output(i);
		CHECK_EQ(os.str(), "123");
	}
	{
		double d = 3.14159;
		std::ostringstream os;
		os << lua_output(d);
		CHECK_EQ(os.str(), "3.14159");
	}
	{
		std::string s = "hello lua";
		std::ostringstream os;
		os << lua_output(s);
		CHECK_EQ(os.str(), "\"hello lua\"");
	}
	{
		int arr[3] = { 1, 2, 3 };
		std::ostringstream os;
		os << lua_output(arr);
		CHECK_EQ(os.str(), "{1, 2, 3}");
	}
	{
		char sza[] = "Hello";
		std::ostringstream os;
		os << lua_output(sza);
		CHECK_EQ(os.str(), "\"Hello\"");
	}
	{
		const char* sz = "Hello";
		std::ostringstream os;
		os << lua_output(sz);
		CHECK_EQ(os.str(), "\"Hello\"");
	}
}

TEST_CASE("test lua output stl")
{
	using namespace gz_cfgio;
	{
		std::pair<int, double> p = { 42, 2.71828 };
		std::ostringstream os;
		os << lua_output(p);
		CHECK_EQ(os.str(), "{42, 2.71828}");
	}
	{
		std::tuple<int, double, std::string> t = { 7, 1.61803, "tuple" };
		std::ostringstream os;
		os << lua_output(t);
		CHECK_EQ(os.str(), "{7, 1.61803, \"tuple\"}");
	}
	{
		std::array<float, 4> arr = { 0.1f, 0.2f, 0.3f, 0.4f };
		std::ostringstream os;
		os << lua_output(arr);
		CHECK_EQ(os.str(), "{0.1, 0.2, 0.3, 0.4}");
	}
	{
		std::vector<std::string> vec = { "one", "two", "three" };
		std::ostringstream os;
		os << lua_output(vec);
		CHECK_EQ(os.str(), "{\"one\", \"two\", \"three\"}");
	}

	{
		std::deque<int> dq = { 1, 2, 3 };
		std::ostringstream os;
		os << lua_output(dq);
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
		os << lua_output(li);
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
		os << lua_output(fl);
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
		os << lua_output(st);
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
		os << lua_output(mst);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("13"), std::string::npos);
		CHECK_NE(s.find("14"), std::string::npos);
	}

	{
		std::unordered_set<int> ust = { 15, 16, 17 };
		std::ostringstream os;
		os << lua_output(ust);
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
		os << lua_output(umst);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("18"), std::string::npos);
		CHECK_NE(s.find("19"), std::string::npos);
	}

	{
		std::map<int, int> m = { {1,4},{2,5} };
		std::ostringstream os;
		os << lua_output(m);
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
		os << lua_output(mm);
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
		os << lua_output(um);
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
		os << lua_output(umm);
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
		os << lua_output(stk);
		CHECK_EQ(os.str(), "{1, 2, 3}");
	}

	{
		std::queue<int> q;
		q.push(4); q.push(5); q.push(6);
		std::ostringstream os;
		os << lua_output(q);
		CHECK_EQ(os.str(), "{4, 5, 6}");
	}
	{
		std::priority_queue<int> pq;
		pq.push(9); pq.push(7); pq.push(8);
		std::ostringstream os;
		os << lua_output(pq);
		auto s = os.str();
		CHECK_EQ(s.front(), '{');
		CHECK_EQ(s[1], '9');
		CHECK_EQ(s.back(), '}');
		CHECK_NE(s.find("7"), std::string::npos);
		CHECK_NE(s.find("8"), std::string::npos);
	}
}

TEST_CASE("test struct")
{
	using namespace test_luacfgio;
	using namespace gz_cfgio;
	InnerType0 t = { 1, 2.34 };
	std::ostringstream os;
	os << lua_output(t).OnlyChildren();
	CHECK_EQ(os.str(), "iia = 1,\niib = 2.34,\n");
}
