#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

namespace nv::egui {

// Specialize with a static constexpr std::array<const char*, N> named "names".
template <typename E> struct EnumNames;

namespace detail {

template <typename E, std::size_t N>
consteval bool valid_enum_names(const std::array<const char*, N>& names) {
    if (N == 0 || static_cast<std::uintmax_t>(std::to_underlying(E::count)) != N) {
        return false;
    }
    for (const char* name : names) {
        if (name == nullptr || std::string_view(name).empty()) {
            return false;
        }
    }
    return true;
}

} // namespace detail

template <typename E>
concept NamedEnum = std::is_enum_v<E> && std::same_as<E, std::remove_cv_t<E>> && requires {
    typename std::integral_constant<E, E::count>;
    typename std::bool_constant<detail::valid_enum_names<E>(EnumNames<E>::names)>;
    requires detail::valid_enum_names<E>(EnumNames<E>::names);
};

} // namespace nv::egui
