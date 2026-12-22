#pragma once

#include <atomic>
#include <cstddef>
#include <cstring>
#include <memory>
#include <ostream>
#include <tuple>
#include <type_traits>
#include <utility>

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

	namespace detail {
		template<typename CharT>
		size_t char_sequence_length(const CharT* str, size_t limit)
		{
			size_t len = 0;
			while (len < limit && str[len] != std::remove_cv_t<CharT>{})
				++len;
			return len;
		}

		template <typename OStream, typename CharT>
		void output_lua_char_sequence(OStream& os, const CharT* str, size_t limit = std::string::npos)
		{
			if (str == nullptr)
			{
				os << "nil";
				return;
			}

			output_lua_string(
				os,
				reinterpret_cast<const char*>(str),
				char_sequence_length(str, limit) * sizeof(CharT)
			);
		}
	}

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
			||detail::is_unique_ptr<T>::value
			||detail::is_atomic<T>::value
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
		static constexpr bool NeedIndent(){ return true; }
	};

	template <typename T>
	struct LuaOutputArrayElementTraits<T,
		std::enable_if_t<
			(std::is_scalar<T>::value || detail::is_atomic<T>::value) /*scalar type will be put in a line*/
			&& !detail::is_char_ptr<T>::value /*exclude char* ... */
			&& !detail::has_enum_map<T>::value /*exclude enum which has string map*/
			, void
		>
	>
	{
		static constexpr const char* Separator(){ return ", "; }
		static constexpr bool NeedIndent(){ return false; }
	};

	template <typename T, typename = void>
	class LuaOutputOper {
	public:
		LuaOutputOper(const char* name) noexcept
			: name_(name)
		{
		}

		template<typename ParentT>
		LuaOutputOper(const ParentT& p, const char* name) noexcept
			: name_(name)
		{
			SetIndent(p.GetIndent());
		}

		void SetIndent(OutputIndent* indent) noexcept
		{
			indent_ = indent;
		}

		OutputIndent* GetIndent() const noexcept
		{
			return indent_;
		}

		void OnlyChildren() noexcept
		{
			flag_ |= kLuaOutputOnlyChildren;
		}

		bool IsOnlyChildren() const noexcept {
			return (flag_ & kLuaOutputOnlyChildren) != 0;
		}

		template <typename OStream>
		void BeforeContent(OStream& os) const
		{
			if (!IsOnlyChildren())
			{
				Indent(os);
				OutputName(os);
#ifdef __cpp_if_constexpr
				if constexpr (LuaOutputHeadEnd<T>::Head())
#else
				if (LuaOutputHeadEnd<T>::Head())
#endif
				{
					os << LuaOutputHeadEnd<T>::Head();
				}
			}
			IncreaseIndent();
		}

		template <typename OStream>
		void AfterContent(OStream& os) const
		{
			RestoreIndent();
			if(!IsOnlyChildren())
			{
#ifdef __cpp_if_constexpr
				if constexpr (LuaOutputHeadEnd<T>::End())
#else
				if (LuaOutputHeadEnd<T>::End())
#endif
				{
					Indent(os);
					os << LuaOutputHeadEnd<T>::End();
				}
			}
		}

		const char* Separator() const noexcept {
			if(IsOnlyChildren())//for data structures with only children, the children will be treated as global variables, so the separator is a new line
				return "\n";
			return ",\n";
		}

	private:
		template <typename OStream>
		void Indent(OStream& os) const
		{
			if (GetIndent())
			{
				for (int i = 0; i < GetIndent()->start; ++i)
					os << ' ';
			}
		}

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

		const char* const name_;
		OutputIndent* indent_ = nullptr;
		unsigned flag_ = kLuaOutputFlagNone;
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

		const char* Separator() const noexcept
		{
			return oper_.Separator();
		}
	private:
		const T& data_;
		Oper oper_;
	};

	template <typename OStream>
	inline void output_lua_indent(OStream& os, const OutputIndent* indent)
	{
		if (indent)
		{
			for (int i = 0; i < indent->start; ++i)
				os << ' ';
		}
	}

	inline void increase_lua_indent(OutputIndent* indent) noexcept
	{
		if (indent)
			indent->start += indent->step;
	}

	inline void restore_lua_indent(OutputIndent* indent) noexcept
	{
		if (indent)
			indent->start -= indent->step;
	}

	template <typename OStream, typename T, typename Oper,
		std::enable_if_t<detail::has_ostream_output_impl<OStream, gz_cfgio::LuaOutputHelper<T, Oper>>::value, bool> = true
	>
	void output_lua_content(OStream& os, const LuaOutputHelper<T, Oper>& output)
	{
		ostream_output_impl(os, output);
	}

	template <typename OStream, typename T, typename Oper,
		std::enable_if_t<!detail::has_ostream_output_impl<OStream, gz_cfgio::LuaOutputHelper<T, Oper>>::value, bool> = true
	>
	void output_lua_content(OStream& os, const LuaOutputHelper<T, Oper>& output)
	{
		os << LuaOutputTag<T>{output.Data()};
	}

	template <typename T>
	auto serialize_to_lua(const T& content, const char* name = nullptr)
		-> LuaOutputHelper<std::remove_cv_t<T>>
	{
    	return LuaOutputHelper<std::remove_cv_t<T>>(content, name);
	}

	template <typename T, typename ParentHelperT>
	auto lua_output_as_child(const T& content, const ParentHelperT& p, const char* name = nullptr)
		-> LuaOutputHelper<std::remove_cv_t<T>>
	{
		return LuaOutputHelper<std::remove_cv_t<T>>(content, p, name);
	}

#define GZCFGIOLUA_CHILD_OUTPUT(parent_helper, child) \
    gz_cfgio::lua_output_as_child(parent_helper.Data().child, parent_helper, #child)

#define GZCFGIOLUA_CHILD_OUTPUT_NONAME(parent_helper, child) \
    gz_cfgio::lua_output_as_child(parent_helper.Data().child, parent_helper)

	/**
	 * unique_ptr specialization, output nil or the pointed value
	 */
	template <typename OStream, typename Oper, typename T, typename Deleter>
	void ostream_output_impl(OStream& os, const gz_cfgio::LuaOutputHelper<std::unique_ptr<T, Deleter>, Oper>& output) {
		if (!output.Data())
		{
			os << "nil";
			return;
		}

		using Element = std::remove_cv_t<T>;
		auto indent = output.GetIndent();
		restore_lua_indent(indent);
#ifdef __cpp_if_constexpr
		if constexpr (LuaOutputHeadEnd<Element>::Head())
#else
		if (LuaOutputHeadEnd<Element>::Head())
#endif
		{
			os << LuaOutputHeadEnd<Element>::Head();
		}
		increase_lua_indent(indent);

		auto content_helper = LuaOutputHelper<Element>(*output.Data(), nullptr);
		content_helper.SetIndent(indent);
		output_lua_content(os, content_helper);

		restore_lua_indent(indent);
#ifdef __cpp_if_constexpr
		if constexpr (LuaOutputHeadEnd<Element>::End())
#else
		if (LuaOutputHeadEnd<Element>::End())
#endif
		{
			output_lua_indent(os, indent);
			os << LuaOutputHeadEnd<Element>::End();
		}
		increase_lua_indent(indent);
	}

	/**
	 * atomic specialization, output the currently loaded value
	 */
	template <typename OStream, typename T>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<std::atomic<T>>& output) {
		auto temp = output.content.load();
		os << LuaOutputTag<T>{temp};
		return os;
	}

	/**
	 * bool specialization
	 */
	template <typename OStream>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<bool>& output) {
		os << (output.content ? "true" : "false");
		return os;
	}

	template <typename OStream, typename T,
		std::enable_if_t<std::is_integral<T>::value && !std::is_same<T, bool>::value, bool> = true
	>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<T>& output) {
		// Promote characters to numbers without changing other integer widths.
		using Number = std::conditional_t<detail::is_character<T>, decltype(+output.content), T>;
		detail::output_lua_integer(os, static_cast<Number>(output.content));
		return os;
	}

	template <typename OStream, typename T,
		std::enable_if_t<std::is_floating_point<T>::value, bool> = true
	>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<T>& output) {
		detail::output_lua_float(os, output.content);
		return os;
	}

	template <typename OStream, typename T,
		std::enable_if_t<std::is_scalar<T>::value
			&& !std::is_enum<T>::value
			&& !std::is_arithmetic<T>::value,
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
	inline OStream& output_enum(OStream& os, const E_TYPE& data, detail::priority_tag<0>)
	{
		using Enum = std::remove_cv_t<E_TYPE>;
		detail::output_lua_integer(os, +static_cast<std::underlying_type_t<Enum>>(data));
		return os;
	}

	/**
	 * enum types specialization, if there is a enum-to-string map defined, the string will be output, otherwise the integral value will be output
	 */
	template <typename OStream, typename E_TYPE,
		std::enable_if_t<detail::has_enum_map<std::remove_cv_t<E_TYPE>>::value, bool> = true
	>
	inline OStream& output_enum(OStream& os, const E_TYPE& data, detail::priority_tag<1>)
	{
		const char* str_temp = nullptr;
		auto enum_value = data;
        if(enum_map(enum_value, str_temp, EnumStrQuery::Enum2Str) == RetCode::OK)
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
		detail::output_lua_string(
			os,
			reinterpret_cast<const char*>(output.content.data()),
			output.content.size() * sizeof(typename T::value_type)
		);
		return os;
	}

	/**
	 * C array specialization(not character arrays), output as table
	 */
	template <typename OStream, typename Oper, typename T, size_t N,
		std::enable_if_t<!detail::is_character<T>, bool> = true
	>
	void ostream_output_impl(OStream& os, const gz_cfgio::LuaOutputHelper<T[N], Oper>& output) {
#ifdef __cpp_if_constexpr
		if constexpr (N > 0)
#else
		if (N > 0)
#endif
			os << lua_output_as_child(output.Data()[0], output);

		for(size_t i = 1; i < N; ++i) {
			auto content_helper = lua_output_as_child(output.Data()[i], output);
#ifdef __cpp_if_constexpr
			if constexpr (!LuaOutputArrayElementTraits<T>::NeedIndent())
#else
			if (!LuaOutputArrayElementTraits<T>::NeedIndent())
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
		detail::output_lua_char_sequence(os, output.content, N);
		return os;
	}

	/**
	 * character pointer specialization, output as string
	 */
	template <typename OStream, typename T,
		std::enable_if_t<detail::is_character<T>, bool> = true
	>
	inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputTag<T*>& output) {
		detail::output_lua_char_sequence(os, output.content);
		return os;
	}

	/**
	 * std::pair specialization
	 */
	template <typename OStream, typename Oper, typename T1, typename T2>
	void ostream_output_impl(OStream& os, const gz_cfgio::LuaOutputHelper<std::pair<T1, T2>, Oper>& output) {
		constexpr bool need_indent = LuaOutputArrayElementTraits<T1>::NeedIndent()
			|| LuaOutputArrayElementTraits<T2>::NeedIndent();
		os << GZCFGIOLUA_CHILD_OUTPUT_NONAME(output, first);
#ifdef __cpp_if_constexpr
		if constexpr (need_indent)
#else
		if(need_indent)
#endif
			os << ",\n" << GZCFGIOLUA_CHILD_OUTPUT_NONAME(output, second) << "\n";
		else
			os << ", " << lua_output_as_child(output.Data().second, output).SetIndent(nullptr) << "\n";
	}

	template <typename OStream, typename Oper, typename T, size_t...Idx>
	void output_tuple_impl(OStream& os, const gz_cfgio::LuaOutputHelper<T, Oper>& output, std::index_sequence<Idx...>) {
		int dummy[] = { 0, ((void)(os << (Idx ? ",\n" : "") << lua_output_as_child(std::get<Idx>(output.Data()), output)), 0) ... };
		(void)dummy;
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
			if constexpr (!LuaOutputArrayElementTraits<typename std::remove_cv_t<T>::value_type>::NeedIndent())
#else
			if (!LuaOutputArrayElementTraits<typename std::remove_cv_t<T>::value_type>::NeedIndent())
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
		struct ContainerExposer : T{
			using T::c;

			ContainerExposer(const ContainerExposer&) = delete;
			ContainerExposer& operator=(const ContainerExposer&) = delete;
			~ContainerExposer() = delete;
		};

		constexpr auto member_container = &ContainerExposer::c;
		ostream_output_impl(os, lua_output_as_child(output.Data().*member_container, output));
	}

	template <typename OStream, typename T, typename Oper>
	OStream& operator<<(OStream& os, const LuaOutputHelper<T, Oper>& output)
	{
		output.BeforeContent(os);
		output_lua_content(os, output);
		output.AfterContent(os);
		return os;
	}
}
