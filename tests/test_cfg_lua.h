#pragma once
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
#include <atomic>
#include <cstring>
#include <cmath>

#include "lua_cfg_macros.h"

namespace test_luacfgio{
	using namespace std;

	struct InnerType0 {
		int iia;
		double iib;

		bool operator==(const InnerType0& other) const {
			return iia == other.iia && std::abs(iib - other.iib) < 1e-9;
		}

		bool operator!=(const InnerType0& other) const {
			return !(*this == other);
		}
	};

	struct InnerType {
		int ia;
		double ib;
		InnerType0 ic;

		bool operator==(const InnerType& other) const {
			return ia == other.ia && std::abs(ib - other.ib) < 1e-9 && ic == other.ic;
		}

		bool operator!=(const InnerType& other) const {
			return !(*this == other);
		}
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
		uint8_t uch;
		char ch;
		int a;
		double b;
		float c;
		string d;
		char e;
		InnerType f;
		EInner g;
		char sz[16];
		double darr[3];
		std::pair<int, InnerType0> p;
		std::tuple<int, double, string> t;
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

		bool operator==(const AllTypes& other) const {
			if (uch != other.uch) return false;
			if (ch != other.ch) return false;
			if (a != other.a) return false;
			if (std::abs(b - other.b) >= 1e-9) return false;
			if (std::abs(c - other.c) >= 1e-6f) return false;
			if (d != other.d) return false;
			if (e != other.e) return false;
			if (!(f == other.f)) return false;
			if (g != other.g) return false;
			if (memcmp(sz, other.sz, sizeof(sz)) != 0) return false;
			for (int i = 0; i < 3; i++) {
				if (std::abs(darr[i] - other.darr[i]) >= 1e-9) return false;
			}
			if (vec != other.vec) return false;
			if (ec != other.ec) return false;
			if (arr != other.arr) return false;
			if (li != other.li) return false;
			if (deq != other.deq) return false;
			if (st != other.st) return false;
			if (mst != other.mst) return false;
			if (ust != other.ust) return false;
			if (umst != other.umst) return false;
			{ stack<int> t1 = stk; stack<int> t2 = other.stk; while (!t1.empty() && !t2.empty()) { if (t1.top() != t2.top()) return false; t1.pop(); t2.pop(); } if (!t1.empty() || !t2.empty()) return false; }
			{ queue<int> t1 = que; queue<int> t2 = other.que; while (!t1.empty() && !t2.empty()) { if (t1.front() != t2.front()) return false; t1.pop(); t2.pop(); } if (!t1.empty() || !t2.empty()) return false; }
			{ priority_queue<int> t1 = pque; priority_queue<int> t2 = other.pque; while (!t1.empty() && !t2.empty()) { if (t1.top() != t2.top()) return false; t1.pop(); t2.pop(); } if (!t1.empty() || !t2.empty()) return false; }
			if (flist != other.flist) return false;
			if (m != other.m) return false;
			if (mm != other.mm) return false;
			if (um != other.um) return false;
			if (umm != other.umm) return false;
			if (m_s != other.m_s) return false;
			if (mm_s != other.mm_s) return false;
			if (um_s != other.um_s) return false;
			if (umm_s != other.umm_s) return false;
			if (p != other.p) return false;
			if (t != other.t) return false;
			return true;
		}

		bool operator!=(const AllTypes& other) const {
			return !(*this == other);
		}
	};

	struct AtomicTypes {
		std::atomic<int> ai;
		std::atomic<double> ad;
		std::atomic<char> ach;

		AtomicTypes()
			: ai(0)
			, ad(0.0)
			, ach(0)
		{
		}

		bool operator==(const AtomicTypes& other) const {
			return ai.load() == other.ai.load()
				&& std::abs(ad.load() - other.ad.load()) < 1e-9
				&& ach.load() == other.ach.load();
		}
	};

	struct UniquePtrTypes {
		std::unique_ptr<InnerType0> ptr;
		std::unique_ptr<int> pi;
		std::unique_ptr<InnerType0> empty;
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

	GZCFGIOLUA_DEFINE_BRIDGE(AllTypes, uch, ch, a, b, c, d, e, f, g, sz, darr, p, t, vec, ec, arr, li, deq, st,
		mst, ust, umst, stk, que, pque, flist, m, mm, um, umm, m_s, mm_s, um_s, umm_s)

	GZCFGIOLUA_DEFINE_BRIDGE(AtomicTypes, ai, ad, ach)

	GZCFGIOLUA_DEFINE_BRIDGE(UniquePtrTypes, ptr, pi, empty)

}
