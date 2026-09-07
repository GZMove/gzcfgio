#pragma once

#include <type_traits>
#include <memory>
#include <string>
#include <map>
#include <unordered_map>
#include <atomic>

#include "gz_enum_def.h"
#include "gz_common_macro.h"

namespace gz_cfgio {//namespace begin
    class LuaCfgIo;
    namespace detail {
#ifdef __cpp_lib_void_t
        using std::void_t;
#else
		template< class... >
		using void_t = void;
#endif

#ifdef __cpp_lib_logical_traits
        using std::disjunction;
#else
		template<typename...>
		struct disjunction : std::false_type {};

		template<typename B1>
		struct disjunction<B1> : B1 {};

		template<typename B1, typename... Bn>
		struct disjunction<B1, Bn...>
			: std::conditional_t<bool(B1::value), B1, disjunction<Bn...>> {
		};
#endif
        /**
         * from mscv stl
         */
		template <typename Ty, typename ... Types>
		constexpr bool is_any_of_v = // true if and only if Ty is in Types
			disjunction<std::is_same<Ty, Types>...>::value;

        template<typename T>
        constexpr bool is_character = is_any_of_v< std::remove_cv_t<T>, char, signed char, unsigned char,
#ifdef __cpp_char8_t
			char8_t,
#endif
			wchar_t, char16_t, char32_t
        >;

		template<typename T>
		struct is_std_string : std::false_type {};

		template<typename CharT, typename Traits, typename Alloc>
		struct is_std_string<std::basic_string<CharT, Traits, Alloc>> : std::true_type {};

        template<typename T, typename = void>
        struct is_char_array : std::false_type {};

        template<typename CharT, size_t N>
        struct is_char_array<CharT[N], std::enable_if_t<is_character<CharT>, void>> : std::true_type {};

        template<typename T, typename = void>
        struct is_char_ptr: std::false_type {};

        template<typename CharT>
        struct is_char_ptr<CharT*, std::enable_if_t<is_character<CharT>, void>> : std::true_type {};

        template<typename T>
        struct is_std_pair : std::false_type {};

        template<typename T1, typename T2>
        struct is_std_pair<std::pair<T1, T2>> : std::true_type {};

        template<typename T>
        struct is_std_tuple : std::false_type {};

        template <typename... Args>
        struct is_std_tuple<std::tuple<Args...>> : std::true_type {};

		template<typename T>
		struct is_std_map_like : std::false_type {};

		template<typename... Args>
		struct is_std_map_like<std::map<Args...>> : std::true_type {};

		template<typename... Args>
		struct is_std_map_like<std::multimap<Args...>> : std::true_type {};

		template<typename... Args>
		struct is_std_map_like<std::unordered_map<Args...>> : std::true_type {};

		template<typename... Args>
		struct is_std_map_like<std::unordered_multimap<Args...>> : std::true_type {};

        template <typename T, typename = void>
        struct has_from_lua : std::false_type {};

        template <typename DataT>
        struct has_from_lua<DataT,
            std::enable_if_t<
                std::is_same<
                    RetCode,
                    decltype(from_lua(std::declval<DataT&>(), std::declval<const gz_cfgio::LuaCfgIo&>()))
                >::value,
            void
            >
        > : std::true_type {
        };

		template <typename T, typename = void>
		struct has_iterator : std::false_type {};

        template <typename T>
        struct has_iterator<T,
            void_t<typename T::const_iterator>
        > : std::true_type {
        };

		template <typename T, typename = void>
		struct has_container : std::false_type {};

        template <typename T>
        struct has_container <T,
            void_t<typename T::container_type>
        > : std::true_type {
        };

        template <typename E, typename = void>
        struct has_enum_map : std::false_type {};

        template <typename E>
        struct has_enum_map<E,
            std::enable_if_t<
                std::is_enum<E>::value &&
                std::is_same<
                    RetCode,
                    decltype(enum_map(std::declval<E&>(), std::declval<const char*&>(), std::declval<EnumStrQuery>()))
                >::value,
            void
            >
        > : std::true_type {
        };

        template <typename OStream, typename Output, typename = void>
        struct has_ostream_output_impl : std::false_type {};

        template <typename OStream, typename Output>
        struct has_ostream_output_impl<OStream, Output,
            void_t<decltype(ostream_output_impl(std::declval<OStream&>(), std::declval<const Output&>()))>
        > : std::true_type {};

		// insert(value_type&&)
		template <typename C, typename = void>
		struct has_insert_rvalue : std::false_type {};

		template <typename C>
		struct has_insert_rvalue<C, 
            void_t<
			    decltype(std::declval<C&>().insert(std::declval<typename C::value_type&&>()))
			>
        > : std::true_type {};

        template <typename Container, typename = void>
        struct has_insert_const_iterator_hint : std::false_type {};

        template <typename C>
        struct has_insert_const_iterator_hint<C,
            void_t<decltype(std::declval<C&>().insert(std::declval<C&>().end(), std::declval<typename C::value_type>()))>
        > : std::true_type {
        };

		template <typename C>
		struct has_insert : std::integral_constant<bool,
			has_insert_rvalue<C>::value
			|| has_insert_const_iterator_hint<C>::value
		> {};

        template <typename Container, typename = void>
        struct has_push : std::false_type {};

        template <typename Container>
        struct has_push<Container,
            void_t<decltype(std::declval<Container>().push(std::declval<typename Container::value_type>()))>
        > : std::true_type {
        };

        template <typename Container, typename = void>
        struct has_insert_after : std::false_type {};

        template <typename C>
        struct has_insert_after<C,
            std::enable_if_t<
                std::is_same<typename C::iterator,
                    decltype(std::declval<C>().insert_after(std::declval<C>().before_begin(), std::declval<typename C::value_type>()))
                >::value,
            void
            >
        > : std::true_type {
        };

        template <typename T, typename = void>
        struct is_str_key_pair : std::false_type {};

		template <typename T>
        struct is_str_key_pair<T,
            std::enable_if_t<
                is_std_string<std::remove_cv_t<typename T::first_type>>::value,
			    void_t<typename T::second_type>
			>
        > : std::true_type {};

        template<typename T>
        struct is_unique_ptr : std::false_type {};
    
        template<typename T, typename Deleter>
        struct is_unique_ptr<std::unique_ptr<T, Deleter>> : std::true_type {};

        template<typename T>
        struct is_atomic : std::false_type {};

        template<typename T>
        struct is_atomic<std::atomic<T>> : std::true_type {};
        
		template<unsigned N> struct priority_tag : priority_tag < N - 1 > {};
		template<> struct priority_tag<0> {};
    }
}
