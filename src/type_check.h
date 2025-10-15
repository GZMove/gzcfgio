/**
 * @file type_check.h
 * @author Gavin Zhao (gzmove), gzmove@outlook.com
 * @brief Type trait checkers
 * @license MIT
 */

#pragma once

#include <type_traits>
#include <string>
#include <map>
#include <unordered_map>

#include "enum_def.h"

namespace gz_cfgio {//namespace begin
    namespace detail {
		template<typename T>
		struct is_std_string : std::false_type {};

		template<typename CharT, typename Traits, typename Alloc>
		struct is_std_string<std::basic_string<CharT, Traits, Alloc>> : std::true_type {};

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

        template <typename T, typename LT, typename = void>
        struct has_from_lua : std::false_type {};

        template <typename DataT, typename LuaT>
        struct has_from_lua<DataT, LuaT,
            std::enable_if_t<
                std::is_same<
                    RetCode,
                    decltype(from_lua(std::declval<DataT&>(), std::declval<LuaT&>()))
                >::value,
            void
            >
        > : std::true_type {
        };

        template <typename E, typename = void>
        struct has_enum_map : std::false_type {};

        template <typename E>
        struct has_enum_map<E,
            std::enable_if_t<
                std::is_same<
                    RetCode,
                    decltype(enum_map(std::declval<E&>(), std::declval<std::string&>(), std::declval<EnumStrQuery>()))
                >::value,
            void
            >
        > : std::true_type {
        };

		// insert(value_type&&)
		template <typename C, typename = void>
		struct has_insert_rvalue : std::false_type {};

		template <typename C>
		struct has_insert_rvalue<C, 
            std::void_t<
			    decltype(std::declval<C&>().insert(std::declval<typename C::value_type&&>()))
			>
        > : std::true_type {};

        template <typename Container, typename = void>
        struct has_insert_const_iterator_hint : std::false_type {};

        template <typename C>
        struct has_insert_const_iterator_hint<C,
            std::void_t<decltype(std::declval<C&>().insert(std::declval<C&>().end(), std::declval<typename C::value_type>()))>
        > : std::true_type {
        };

		template <typename C>
		struct has_insert : std::bool_constant<
			has_insert_rvalue<C>::value
			|| has_insert_const_iterator_hint<C>::value
		> {};

        template <typename Container, typename = void>
        struct has_push : std::false_type {};

        template <typename Container>
        struct has_push<Container,
            std::void_t<decltype(std::declval<Container>().push(std::declval<typename Container::value_type>()))>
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
			    std::void_t<typename T::second_type>
			>
        > : std::true_type {};

		template<unsigned N> struct priority_tag : priority_tag < N - 1 > {};
		template<> struct priority_tag<0> {};
    }
}
