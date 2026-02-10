#pragma once
#define _HAS_ITERATOR_DEBUGGING 0
#include <vector>
#include <string>
#include <list>
#include <deque>
#include <set>
#include <unordered_set>
#include <map>
#include <unordered_map>
#include <stack>
#include <queue>
#include <array>
#include <forward_list>

#include "cfg_lua_macros.h"

namespace test_luacfgio{
	using namespace std;

	struct InnerType0 {
		int iia;
		double iib;
	};

	struct InnerType {
		int ia;
		double ib;
		InnerType0 ic;
	};

	enum EInner {
		ei_0,
		ei_1,
	};
	enum class ECTest {
		ec_0,
		ec_1,
	};
	struct AllTypes {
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

	GZCFGIOLUA_DEFINE_BRIDGE(InnerType0, iia, iib);
	/*
	template<typename Cfg, typename std::enable_if_t<gz_cfgio::isLuaCfgIo<Cfg>::value, bool> = false> gz_cfgio::RetCode from_lua(InnerType0& d, Cfg& cfg) {
		gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK; ret = cfg.At("iia").GetTo(d.iia); if (ret != gz_cfgio::RetCode::OK) return ret; ret = cfg.At("iib").GetTo(d.iib); if (ret != gz_cfgio::RetCode::OK) return ret; return ret;
	}
	template <typename OStream, typename Oper> inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputHelper<InnerType0, Oper>& output) {
		output.BeforeContent(os); if (!output.IsOnlyChildren()) os << "{\n"; os << "iia"" = " << gz_cfgio::lua_output_as_child(output.ContentTag().content.iia) << ",\n"; os << "iib"" = " << gz_cfgio::lua_output_as_child(output.ContentTag().content.iib) << ",\n"; if (!output.IsOnlyChildren()) os << '}'; output.AfterContent(os); return os;
	};
	*/
	/*
	template<typename Cfg, typename std::enable_if_t<gz_cfgio::isLuaCfgIo<Cfg>::value, bool> = false> gz_cfgio::RetCode from_lua(InnerType0& d, Cfg& cfg) {
		gz_cfgio::RetCode ret = gz_cfgio::RetCode::OK; ret = cfg.At("iia").GetTo(d.iia); if (ret != gz_cfgio::RetCode::OK) return ret; ret = cfg.At("iib").GetTo(d.iib); if (ret != gz_cfgio::RetCode::OK) return ret; return ret;
	}
	template <typename OStream, typename Oper>
	inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputHelper<InnerType0, Oper>& output) {
		output.BeforeContent(os);
		if (!output.IsOnlyChildren())
			os << "{\n";
		os << "iia" << " = " << lua_output_as_child(output.iia) << ",\n";
		os << "iib" << " = " << lua_output_as_child(output.iib) << ",\n";
		if (!output.IsOnlyChildren())
			os << '}';
		output.AfterContent(os);
		return os;
	}*/

	GZCFGIOLUA_DEFINE_BRIDGE(InnerType, ia, ib, ic);

	GZCFGIOLUA_DEFINE_BRIDGE(AllTypes, a, b, c, d, e, f, g, sz, darr, vec, ec, arr, li, deq, st,
		mst, ust, umst, stk, que, pque, flist, m, mm, um, umm, m_s, mm_s, um_s, umm_s)

}
