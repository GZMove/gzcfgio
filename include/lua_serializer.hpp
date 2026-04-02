#pragma once

#include <ostream>

#include "gz_type_check.h"
#include "lua_cfg_misc.h"

namespace gz_cfgio {
	enum {
		kLuaOutputFlagNone = 0,
		kLuaOutputOnlyChildren = 1 << 0,
	};

	struct OutputIndent {
		int start = 0;
		const int step = 0;
	};

	template <typename T>
	struct LuaOutputTag {
		const T& content;
	};

	template <typename T, typename = void>
	struct LuaOutputHeadEnd{
		static constexpr const char* Head(){ return "{\n"; }
		static constexpr const char* End(){ return "}"; }
	};

	template <typename T>
	struct LuaOutputHeadEnd<T,
		std::enable_if_t<
			std::is_scalar<T>::value /*scalar types do not have head and end*/
			||detail::is_std_string<T>::value /*quotation marks are treated as the content of a string*/
			||detail::is_char_array<T>::value /*character arrays are treated as a string*/
			, void
		>
	>
	{
		static constexpr const char* Head(){ return nullptr; }
		static constexpr const char* End(){ return nullptr; }
	};

	template <typename T, typename = void>
	struct LuaOutputArrayElementTraits{
		static constexpr const char* Separator(){ return ",\n"; }
		static constexpr bool NeedIntend(){ return true; }
	};

	template <typename T>
	struct LuaOutputArrayElementTraits<T,
		std::enable_if_t<
			std::is_scalar<T>::value /*scalar type will be put in a line*/
			&& !detail::is_char_ptr<T>::value /*exclude char* ... */
			&& !detail::has_enum_map<T>::value /*exclude enum which has string map*/
			, void
		>
	>
	{
		static constexpr const char* Separator(){ return ", "; }
		static constexpr bool NeedIntend(){ return false; }
	};

	//template <typename T>
	class LuaOutputOperBase{
	public:
		LuaOutputOperBase(const char* name) noexcept
			: name_(name)
		{
		}

		void SetIndent(OutputIndent* indent) const noexcept
		{
			indent_ = indent;
		}

		OutputIndent* GetIndent() const noexcept
		{
			return indent_;
		}

		template <typename OStream>
		void Indent(OStream& os) const
		{
			if (GetIndent())
			{
				for (int i = 0; i < GetIndent()->start; ++i)
					os << ' ';
			}
		}

	protected:
		template <typename OStream>
		void OutputName(OStream& os) const
		{
			if (name_)
				os << name_ << " = ";
		}
		
		void IncreaseIndent() const noexcept
		{
			if (indent_)
			{
				indent_->start += indent_->step;
			}
		}

		void RestoreIndent() const noexcept
		{
			if (indent_)
			{
				indent_->start -= indent_->step;
			}
		}

	protected:
		const char* const name_;
		mutable OutputIndent* indent_ = nullptr;
	};

	template <typename T, typename = void>
	class LuaOutputOper : public LuaOutputOperBase{
	public:
		using LuaOutputOperBase::LuaOutputOperBase;

		void OnlyChildren()
		{
			flag_ |= kLuaOutputOnlyChildren;
		}

		bool IsOnlyChildren() const {
			return flag_ & kLuaOutputOnlyChildren;
		}

		template <typename OStream>
		void BeforeContent(OStream& os) const
		{
			if (!IsOnlyChildren())
			{
				this->Indent(os);
				this->OutputName(os);
#ifdef __cpp_if_constexpr
				if constexpr (LuaOutputHeadEnd<T>::Head())
#else
				if (LuaOutputHeadEnd<T>::Head())
#endif
				{
					os << LuaOutputHeadEnd<T>::Head();
				}
			}
			this->IncreaseIndent();
		}

		template <typename OStream>
		void AfterContent(OStream& os) const
		{
			this->RestoreIndent();
			if(!IsOnlyChildren())
			{
#ifdef __cpp_if_constexpr
				if constexpr (LuaOutputHeadEnd<T>::End())
#else
				if (LuaOutputHeadEnd<T>::End())
#endif
				{
					this->Indent(os);
					os << LuaOutputHeadEnd<T>::End();
				}
			}
		}

		const char* const Separator() const {
			if(IsOnlyChildren())//for data structures with only children, the children will be treated as global variables, so the separator is a new line
				return "\n";
			return ",\n";
		}

	private:
		unsigned flag_ = kLuaOutputFlagNone;
	};

	template <typename T>
	class LuaOutputOperNotRoot : public LuaOutputOperBase {
	public:
		using LuaOutputOperBase::LuaOutputOperBase;

		template<typename ParentT>
		LuaOutputOperNotRoot(const ParentT& p, const char* name) noexcept
			: LuaOutputOperBase(name)
		{
			this->SetIndent(p.GetIndent());
		}

		void OnlyChildren() = delete;

		constexpr bool IsOnlyChildren() const {
			return false;
		};

		template <typename OStream>
		inline void BeforeContent(OStream& os) const
		{
			this->Indent(os);
			this->OutputName(os);
#ifdef __cpp_if_constexpr
			if constexpr (LuaOutputHeadEnd<T>::Head())
#else
			if (LuaOutputHeadEnd<T>::Head())
#endif
			{
				os << LuaOutputHeadEnd<T>::Head();
			}
			this->IncreaseIndent();
		}

		template <typename OStream>
		inline void AfterContent(OStream& os) const
		{
			this->RestoreIndent();
#ifdef __cpp_if_constexpr
			if constexpr (LuaOutputHeadEnd<T>::End())
#else
			if (LuaOutputHeadEnd<T>::End())
#endif
			{
				this->Indent(os);
				os << LuaOutputHeadEnd<T>::End();
			}
		}

		constexpr const char* Separator() const {
			return ",\n";
		}
	};

	template <typename T>
	class LuaOutputOper<T,
		std::enable_if_t <
		std::is_scalar<T>::value
		|| std::is_array<T>::value
		|| detail::is_std_pair<T>::value
		|| detail::is_std_tuple<T>::value
		|| detail::has_iterator<T>::value
		|| detail::has_container<T>::value,
		void
		>
	> : public LuaOutputOperNotRoot<T> {
	public:
		using LuaOutputOperNotRoot<T>::LuaOutputOperNotRoot;
	};

	template <typename T, typename Oper = LuaOutputOper<T>>
	class LuaOutputHelper{
	public:
		explicit LuaOutputHelper(const T& content, const char* name)
			: data_(content)
			, oper_(name)
		{
		}

		template<typename ParentContent, typename ParentOper>
		LuaOutputHelper(const T& content, const LuaOutputHelper<ParentContent, ParentOper>& p, const char* name)
			: data_(content)
			, oper_(p, name)
		{
		}

		LuaOutputHelper& SetIndent(OutputIndent* indent) noexcept
		{
			oper_.SetIndent(indent);
			return *this;
		}

		OutputIndent* GetIndent() const noexcept
		{
			return oper_.GetIndent();
		}

		LuaOutputHelper& OnlyChildren() noexcept
		{
			oper_.OnlyChildren();
			return *this;
		}

		bool IsOnlyChildren() const noexcept
		{
			return oper_.IsOnlyChildren();
		}

		template <typename OStream>
		void BeforeContent(OStream& os) const
		{
			oper_.BeforeContent(os);
		}

		template <typename OStream>
		void AfterContent(OStream& os) const
		{
			oper_.AfterContent(os);
		}

		const T& Data() const noexcept
		{
			return data_;
		}

		const char* const Separator() const
		{
			return oper_.Separator();
		}
	private:
		const T& data_;
		Oper oper_;
	};

	// common type
	template <typename T>
	auto serialize_to_lua(const T& content, const char* name = nullptr) 
    	-> std::enable_if_t<!detail::is_unique_ptr<std::remove_cv_t<T>>::value, 
                        LuaOutputHelper<std::remove_cv_t<T>>>
	{
    	return LuaOutputHelper<std::remove_cv_t<T>>(content, name);
	}

	// unique_ptr
	template <typename T, typename Deleter>
	auto serialize_to_lua(std::unique_ptr<T, Deleter>& content, const char* name = nullptr) 
    	-> LuaOutputHelper<std::remove_cv_t<T>>
	{
    	return LuaOutputHelper<std::remove_cv_t<T>>(*content, name);
	}

	template <typename T, typename ParentHelperT>
	auto lua_output_as_child(T& content, const ParentHelperT& p, const char* name = nullptr)
	{
		return LuaOutputHelper<std::remove_cv_t<T>, LuaOutputOperNotRoot<std::remove_cv_t<T>>>(content, p, name);
	}

#define GZCFGIOLUA_CHILD_OUTPUT(parent_helper, child) \
    gz_cfgio::lua_output_as_child(parent_helper.Data().child, parent_helper, #child)

#define GZCFGIOLUA_CHILD_OUTPUT_NONAME(parent_helper, child) \
    gz_cfgio::lua_output_as_child(parent_helper.Data().child, parent_helper)

	/**
	 * bool specialization
	 */
	template <typename OStream>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<bool>& output) {
		os << (output.content ? "true" : "false");
		return os;
	}

	/**
	 * character specialization, output as integral value
	 */
	template <typename OStream, typename T,
		std::enable_if_t<detail::is_character<T>, bool> = true
	>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<T>& output) {
		os << int(output.content);
		return os;
	}

	/**
	 * scalar types (exclude enum)specialization
	 */
	template <typename OStream, typename T,
		std::enable_if_t<std::is_scalar<T>::value
			&& !std::is_enum<T>::value
			&& !detail::is_character<T>,
			bool
		> = true
	>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<T>& output) {
		os << output.content;
		return os;
	}

	/**
	 * enum types specialization, output as integral value
	 */
	template <typename OStream, typename E_TYPE>
	inline OStream& output_enum(OStream& os, E_TYPE& data, detail::priority_tag<0>)
	{
		os << static_cast<int>(data);
		return os;
	}

	/**
	 * enum types specialization, if there is a enum-to-string map defined, the string will be output, otherwise the integral value will be output
	 */
	template <typename OStream, typename E_TYPE,
		std::enable_if_t<detail::has_enum_map<std::remove_cv_t<E_TYPE>>::value, bool> = true
	>
	inline OStream& output_enum(OStream& os, E_TYPE& data, detail::priority_tag<1>)
	{
		const char* str_temp = nullptr;
        if(enum_map(const_cast<std::remove_cv_t<E_TYPE> &>(data), str_temp, EnumStrQuery::Enum2Str) == RetCode::OK)
		{
			detail::output_lua_string(os, str_temp, strlen(str_temp));
			return os;
		}
		return output_enum(os, data, detail::priority_tag<0>{});
	}

	/**
	 * enum types specialization
	 */
	template <typename OStream, typename T,
		std::enable_if_t< std::is_enum<T>::value, bool > = true
	>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<T>& output) {
		return output_enum(os, output.content, detail::priority_tag<1>{});
	}

	/**
	 * std::string specialization
	 */
	template <typename OStream, typename T,
		std::enable_if_t<detail::is_std_string<T>::value, bool> = true
	>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<T>& output) {
		detail::output_lua_string(os, output.content.c_str(), output.content.size());
		return os;
	}

	/**
	 * C array specialization(not character arrays), output as table
	 */
	template <typename OStream, typename Oper, typename T, size_t N,
		std::enable_if_t<!detail::is_character<T>, bool> = true
	>
	//OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputTag<T[N]>& output) {
	void ostream_output_impl(OStream& os, const gz_cfgio::LuaOutputHelper<T[N], Oper>& output) {
		//os << "{";
#ifdef __cpp_if_constexpr
		if constexpr (N > 0)
#else
		if (N > 0)
#endif
			os << lua_output_as_child(output.Data()[0], output);

		for(size_t i = 1; i < N; ++i) {
			auto content_helper = lua_output_as_child(output.Data()[i], output);
#ifdef __cpp_if_constexpr
			if constexpr (!LuaOutputArrayElementTraits<T>::NeedIntend())
#else
			if (!LuaOutputArrayElementTraits<T>::NeedIntend())
#endif
				content_helper.SetIndent(nullptr);
			os << LuaOutputArrayElementTraits<T>::Separator() << content_helper;
		}
		os << "\n";
	}

	/**
	 * character array specialization, output as string
	 */
	template <typename OStream, typename T, size_t N,
		std::enable_if_t<detail::is_character<T>, bool> = true
	>
	inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputTag<T[N]>& output) {
		detail::output_lua_string(os, output.content, strlen(output.content));
		return os;
	}

	/**
	 * character pointer specialization, output as string
	 */
	template <typename OStream, typename T,
		std::enable_if_t<detail::is_character<T>, bool> = true
	>
	inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputTag<const T*>& output) {
		detail::output_lua_string(os, output.content, strlen(output.content));
		return os;
	}

	/**
	 * std::pair specialization
	 */
	template <typename OStream, typename Oper, typename T1, typename T2>
	void ostream_output_impl(OStream& os, const gz_cfgio::LuaOutputHelper<std::pair<T1, T2>, Oper>& output) {
		constexpr bool need_intent = LuaOutputArrayElementTraits<T1>::NeedIntend()
			|| LuaOutputArrayElementTraits<T2>::NeedIntend(); 
		os << GZCFGIOLUA_CHILD_OUTPUT_NONAME(output, first);
#ifdef __cpp_if_constexpr
		if constexpr (need_intent)
#else
		if(need_intent)
#endif
			os << ",\n" << GZCFGIOLUA_CHILD_OUTPUT_NONAME(output, second) << "\n";
		else
			os << ", " << lua_output_as_child(output.Data().second, output).SetIndent(nullptr) << "\n";
	}

	template <typename OStream, typename Oper, typename T, size_t...Idx>
	void output_tuple_impl(OStream& os, const gz_cfgio::LuaOutputHelper<T, Oper>& output, std::index_sequence<Idx...>) {
		auto dummy = { 0, (os << (Idx ? ",\n" : "") << lua_output_as_child(std::get<Idx>(output.Data()), output), 0) ... };
	}

	template <typename OStream, typename Oper, typename... Args>
	void ostream_output_impl(OStream& os, const gz_cfgio::LuaOutputHelper<std::tuple<Args...>, Oper>& output) {
		output_tuple_impl(os, output, std::index_sequence_for<Args...>{});
		os << "\n";
	}

	/**
	 * for types with iterators
	 */
	template <typename OStream, typename Oper, typename T,
		std::enable_if_t<
			!detail::is_std_string<T>::value
			&& detail::has_iterator<T>::value,
			bool
		> = true
	>
	void ostream_output_impl(OStream& os, const gz_cfgio::LuaOutputHelper<T, Oper>& output) {
		const auto & content = output.Data();
		auto it = content.begin();
		if(it != content.end()) {
			os << lua_output_as_child(*it, output);
			++it;
		}
		for(; it != content.end(); ++it) {
			auto content_helper = lua_output_as_child(*it, output);
			#ifdef __cpp_if_constexpr
			if constexpr (!LuaOutputArrayElementTraits<typename std::remove_cv_t<T>::value_type>::NeedIntend())
			#else
			if (!LuaOutputArrayElementTraits<typename std::remove_cv_t<T>::value_type>::NeedIntend())
			#endif
				content_helper.SetIndent(nullptr);
			os << LuaOutputArrayElementTraits<typename std::remove_cv_t<T>::value_type>::Separator() << content_helper;
		}
		os << "\n";
	}

	/**
	 * for adaptors like stack, queue, priority_queue
	 */
	template <typename OStream, typename Oper, typename T,
		std::enable_if_t<
			detail::has_container<T>::value,
			bool
		> = true
	>
	void ostream_output_impl(OStream& os, const gz_cfgio::LuaOutputHelper<T, Oper>& output) {
		struct _Container_exposer : T{
			using T::c;

			_Container_exposer(const _Container_exposer&) = delete;
			_Container_exposer& operator=(const _Container_exposer&) = delete;
			~_Container_exposer() = delete;
		};

		constexpr auto _Mem_cont_ptr = &_Container_exposer::c;
		ostream_output_impl(os, lua_output_as_child(output.Data().*_Mem_cont_ptr, output));
	}

	template <typename OStream, typename T, typename Oper,
		std::enable_if_t<detail::has_ostream_output_impl<OStream, gz_cfgio::LuaOutputHelper<T, Oper>>::value, bool> = true
	>
	OStream& operator<<(OStream& os, const LuaOutputHelper<T, Oper>& output)
	{
		output.BeforeContent(os);
		ostream_output_impl(os, output);
		output.AfterContent(os);
		return os;
	}

	template <typename OStream, typename T, typename Oper,
		std::enable_if_t<!detail::has_ostream_output_impl<OStream, gz_cfgio::LuaOutputHelper<T, Oper>>::value, bool> = true
	>
	OStream& operator<<(OStream& os, const LuaOutputHelper<T, Oper>& output)
	{
		output.BeforeContent(os);
		os << LuaOutputTag<T>{output.Data()};
		output.AfterContent(os);
		return os;
	}
}