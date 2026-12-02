#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

#include "widgetloom_imgui/imgui.h"

#include "widgetloom/named_enum.hpp"
#include "widgetloom/response.hpp"

namespace nv::egui {

namespace ImGui = imgui_fork::ImGui;

namespace widgets {

template <typename W>
concept Widget = requires(W&& widget, Ui& ui) {
    { std::forward<W>(widget).draw(ui) } -> std::same_as<Response>;
};

} // namespace widgets

using widgets::Widget;

template <typename Fn, typename View = Ui>
concept Container = std::invocable<Fn&, View&> && !Widget<Fn> && !Widget<Fn&>;

template <typename Fn, typename View = Ui> using ContainerResult = std::invoke_result_t<Fn&, View&>;

template <typename T>
concept SliderScalar =
    std::same_as<T, float> || std::same_as<T, double> ||
    (std::integral<T> && std::same_as<T, std::remove_cv_t<T>> && !std::same_as<T, bool> &&
     (sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8));

template <typename T>
concept DragScalar = SliderScalar<T> && std::is_trivially_copyable_v<T>;

namespace detail {

template <SliderScalar T> consteval imgui_fork::ImGuiDataType scalar_data_type() {
    if constexpr (std::same_as<T, float>) {
        return imgui_fork::ImGuiDataType_Float;
    } else if constexpr (std::same_as<T, double>) {
        return imgui_fork::ImGuiDataType_Double;
    } else {
        constexpr std::array<imgui_fork::ImGuiDataType, 9> signed_types{
            0,
            imgui_fork::ImGuiDataType_S8,
            imgui_fork::ImGuiDataType_S16,
            0,
            imgui_fork::ImGuiDataType_S32,
            0,
            0,
            0,
            imgui_fork::ImGuiDataType_S64};
        return signed_types[sizeof(T)] + (std::is_unsigned_v<T> ? 1 : 0);
    }
}

// imgui_fork::ImGui dereferences void* as its exact typedef, including long long on LP64.
template <SliderScalar T>
using NativeScalar =
    std::tuple_element_t<scalar_data_type<T>(),
                         std::tuple<imgui_fork::ImS8, imgui_fork::ImU8, imgui_fork::ImS16,
                                    imgui_fork::ImU16, imgui_fork::ImS32, imgui_fork::ImU32,
                                    imgui_fork::ImS64, imgui_fork::ImU64, float, double>>;

} // namespace detail

} // namespace nv::egui
