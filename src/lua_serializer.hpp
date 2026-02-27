#pragma once

#include <ostream>

#include "type_check.h"

namespace gz_cfgio {
	enum {
		kLuaOutputFlagNone = 0,
		kLuaOutputOnlyChildren = 1 << 0,
	};

	struct OutputIndent {
		unsigned start = 0;
		const unsigned step = 0;
	};

	template <typename T>
	struct LuaOutputTag {
		const T& content;
	};

	template <typename T>
	class LuaOutputOperBase{
	public:
		LuaOutputOperBase(const char* name) noexcept
			: name_(name)
		{
		}

		void SetIndent(OutputIndent* indent) noexcept
		{
			if(indent && indent->step > 0)
				indent_ = indent;
		}

		OutputIndent* GetIndent() const noexcept
		{
			return indent_;
		}

		void IncreaseIndent() noexcept
		{
			if (indent_)
			{
				indent_->start += indent_->step;
			}
		}

		void RestoreIndent() noexcept
		{
			if (indent_)
			{
				indent_->start -= indent_->step;
			}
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
		
	protected:
		const char* const name_;
		OutputIndent* indent_ = nullptr;
	};

	template <typename T, typename = void>
	class LuaOutputOper : public LuaOutputOperBase<T>{
	public:
		using LuaOutputOperBase<T>::LuaOutputOperBase;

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
			}
		}

		template <typename OStream>
		void AfterContent(OStream& os) const
		{
		}

	private:
		unsigned flag_ = kLuaOutputFlagNone;
	};

	template <typename T>
	class LuaOutputOperNotRoot : public LuaOutputOperBase<T> {
	public:
		using LuaOutputOperBase<T>::LuaOutputOperBase;

		void OnlyChildren() = delete;

		constexpr bool IsOnlyChildren() const {
			return false;
		};

		template <typename OStream>
		inline void BeforeContent(OStream& os) const
		{
			this->Indent(os);
			this->OutputName(os);
		}

		template <typename OStream>
		inline void AfterContent(OStream& os) const
		{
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
		explicit LuaOutputHelper(const T& content, const char* name = nullptr)
			: oper_(name)
			, content_tag_({ content })
		{
		}

		LuaOutputHelper& SetIndent(OutputIndent* indent) noexcept
		{
			oper_.SetIndent(indent);
			return *this;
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

		void IncreaseIndent() noexcept
		{
			oper_.IncreaseIndent();
		}

		void RestoreIndent() noexcept
		{
			oper_.RestoreIndent();
		}

		const LuaOutputTag<T>& ContentTag() const {
			return content_tag_;
		}

	private:
		LuaOutputTag<T> content_tag_;
		Oper oper_;
	};

	// common type
	template <typename T>
	auto serialize_to_lua(T& content, const char* name = nullptr) 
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

	template <typename T>
	inline auto lua_output_as_child(T& content, const char* name = nullptr)
	{
		return LuaOutputHelper<std::remove_cv_t<T>, LuaOutputOperNotRoot<std::remove_cv_t<T>>>(content, name);
	}

	template <typename OStream, typename T, typename Oper>
	inline OStream& operator<<(OStream& os, const LuaOutputHelper<T, Oper>& output)
	{
		output.BeforeContent(os);
		os << output.ContentTag();
		output.AfterContent(os);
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

	template <typename OStream>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<char>& output) {
		os << int(output.content);
		return os;
	}

	/**
	 * scalar types specialization
	 */
	template <typename OStream, typename T,
		std::enable_if_t< std::is_scalar<T>::value, bool> = true
	>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<T>& output) {
		os << output.content;
		return os;
	}

	/**
	 * std::string specialization
	 */
	template <typename OStream, typename T,
		std::enable_if_t<detail::is_std_string<T>::value, bool> = true
	>
	inline OStream& operator<<(OStream& os, const LuaOutputTag<T>& output) {
		os << "\"" << output.content << "\"";
		return os;
	}

	template <typename OStream, typename T, size_t N,
		std::enable_if_t<!detail::is_character<T>, bool> = true
	>
	inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputTag<T[N]>& output) {
		os << "{";
#ifdef __cpp_if_constexpr
		if constexpr (N > 0)
#else
		if(N > 0)
#endif
			os << lua_output_as_child(output.content[0]);
		for(size_t i = 1; i < N; ++i) {
			os << ", " << lua_output_as_child(output.content[i]);
		}
		os << "}";
		return os;
	}

	template <typename OStream, typename T, size_t N,
		std::enable_if_t<detail::is_character<T>, bool> = true
	>
	inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputTag<T[N]>& output) {
		os << "\"" << output.content << "\"";
		return os;
	}

	template <typename OStream, typename T,
		std::enable_if_t<detail::is_character<T>, bool> = true
	>
	inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputTag<const T*>& output) {
		os << "\"" << output.content << "\"";
		return os;
	}

	/**
	 * std::pair specialization
	 */
	template <typename OStream, typename T1, typename T2>
	inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputTag<std::pair<T1, T2>>& output) {
		os << "{" << lua_output_as_child(output.content.first) << ", " << lua_output_as_child(output.content.second) << "}";
		return os;
	}

	template <typename OStream, typename T, size_t...Idx>
	inline OStream& output_tuple_impl(OStream& os, const gz_cfgio::LuaOutputTag<T>& output, std::index_sequence<Idx...>) {
		auto dummy = { 0, (os << (Idx ? ", " : "") << lua_output_as_child(std::get<Idx>(output.content)), 0) ... };
		return os;
	}

	template <typename OStream, typename... Args>
	inline OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputTag<std::tuple<Args...>>& output) {
		std::forward<OStream>(os) << "{";
		output_tuple_impl(os, output, std::index_sequence_for<Args...>{});
		os << "}";
		return os;
	}

	/**
	 * for types with iterators
	 */
	template <typename OStream, typename T,
		std::enable_if_t<
			!detail::is_std_string<T>::value
			&& detail::has_iterator<T>::value,
			bool
		> = true
	>
	OStream& operator<<(OStream& os, const gz_cfgio::LuaOutputTag<T>& output) {
		os << "{";
		auto it = output.content.begin();
		if(it != output.content.end()) {
			os << lua_output_as_child(*it);
			++it;
		}
		for(; it != output.content.end(); ++it) {
			os << ", " << lua_output_as_child(*it);
		}
		os << "}";
		return os;
	}

	/**
	 * for adaptors like stack, queue, priority_queue
	 */
	template <typename OStream, typename T,
		std::enable_if_t<
			detail::has_container<T>::value,
			bool
		> = true
	>
	OStream& operator<<(OStream& os, const LuaOutputTag<T>& output) {
		struct _Container_exposer : T{
			using T::c;

			_Container_exposer(const _Container_exposer&) = delete;
			_Container_exposer& operator=(const _Container_exposer&) = delete;
			~_Container_exposer() = delete;
		};

		constexpr auto _Mem_cont_ptr = &_Container_exposer::c;
		os << lua_output_as_child(output.content.*_Mem_cont_ptr);

		return os;
	}
}