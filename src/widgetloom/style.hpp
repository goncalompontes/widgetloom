#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "widgetloom/named_enum.hpp"
#include "widgetloom/response.hpp"

namespace nv::egui {

struct Color32 {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;

    [[nodiscard]] static constexpr Color32 from_rgb(std::uint8_t red, std::uint8_t green,
                                                    std::uint8_t blue) noexcept {
        return {red, green, blue};
    }
    static const Color32 red;
    friend bool operator==(Color32, Color32) noexcept = default;
};

inline constexpr Color32 Color32::red{255, 0, 0, 255};

namespace style {

struct Stroke {
    float width = 0;
    Color32 color{};
    friend bool operator==(Stroke, Stroke) noexcept = default;
};

using CornerRadius = float;

struct Margin {
    float left = 0;
    float right = 0;
    float top = 0;
    float bottom = 0;

    [[nodiscard]] static constexpr Margin same(float value) noexcept {
        return {value, value, value, value};
    }
    [[nodiscard]] constexpr Vec2 symmetric() const noexcept {
        return {(left + right) * 0.5F, (top + bottom) * 0.5F};
    }
    friend bool operator==(Margin, Margin) noexcept = default;
};

struct Shadow {
    Vec2 offset{};
    float blur = 0;
    float spread = 0;
    Color32 color{0, 0, 0, 0};
    friend bool operator==(const Shadow& a, const Shadow& b) noexcept {
        return a.offset.x == b.offset.x && a.offset.y == b.offset.y && a.blur == b.blur &&
               a.spread == b.spread && a.color == b.color;
    }
};

struct ScrollStyle {
    float bar_width = 14;
    bool floating = false;
};

struct Spacing {
    Vec2 item_spacing{8, 4};
    Vec2 button_padding{4, 3};
    Margin window_margin = Margin::same(8);
    Margin menu_margin = Margin::same(8);
    float indent = 21;
    Vec2 interact_size{};
    float slider_width = 0;
    float combo_width = 0;
    float text_edit_width = 0;
    ScrollStyle scroll{};
};

struct WidgetVisuals {
    Color32 bg_fill{};
    Color32 weak_bg_fill{0, 0, 0, 0};
    Stroke bg_stroke{};
    CornerRadius corner_radius = 0;
    Stroke fg_stroke{1, {255, 255, 255, 255}};
    [[nodiscard]] Color32 text_color() const noexcept { return fg_stroke.color; }
    friend bool operator==(const WidgetVisuals&, const WidgetVisuals&) noexcept = default;
};

struct Widgets {
    WidgetVisuals noninteractive;
    WidgetVisuals inactive;
    WidgetVisuals hovered;
    WidgetVisuals active;
    WidgetVisuals open;
    [[nodiscard]] const WidgetVisuals& style(const Response& response) const noexcept {
        if (!response.enabled() || !response.sense().interactive())
            return noninteractive;
        if (response.imgui_active() || response.has_focus() || response.clicked())
            return active;
        return response.hovered() ? hovered : inactive;
    }
    friend bool operator==(const Widgets&, const Widgets&) noexcept = default;
};

struct Selection {
    Color32 bg_fill{60, 100, 155, 128};
    Stroke stroke{1, {255, 255, 255, 255}};
    friend bool operator==(const Selection&, const Selection&) noexcept = default;
};

struct Visuals {
    bool dark_mode = true;
    std::optional<Color32> override_text_color;
    Widgets widgets{};
    Selection selection{};
    Color32 window_fill{15, 15, 15, 240};
    Stroke window_stroke{1, {110, 110, 128, 128}};
    CornerRadius window_corner_radius = 0;
    Shadow window_shadow{};
    Color32 panel_fill{15, 15, 15, 255};
    Color32 extreme_bg_color{25, 25, 25, 255};
    Color32 faint_bg_color{255, 255, 255, 15};
    Color32 hyperlink_color{66, 150, 250, 255};
    Color32 warn_fg_color{255, 189, 75, 255};
    Color32 error_fg_color{255, 88, 88, 255};
    bool striped = false;
    float disabled_alpha = 0.6F;
    Shadow popup_shadow{};

    [[nodiscard]] Color32 text_color() const noexcept {
        return override_text_color.value_or(noninteractive().text_color());
    }
    [[nodiscard]] const WidgetVisuals& noninteractive() const noexcept {
        return widgets.noninteractive;
    }
    [[nodiscard]] static Visuals dark() noexcept;
    [[nodiscard]] static Visuals light() noexcept;
};

enum class TextStyle { body, heading, small };
enum class WrapMode { extend, wrap };
enum class ThemePreference { system, light, dark, count };
enum class Theme { light, dark, count };

struct Style {
    Spacing spacing{};
    Visuals visuals{};
    std::optional<TextStyle> override_text_style;
    WrapMode wrap_mode = WrapMode::extend;
    float animation_time = 0.18F;
    std::array<float, 3> text_scales{1.0F, 1.25F, 0.85F};

    [[nodiscard]] const WidgetVisuals& interact(const Response& response) const noexcept {
        return visuals.widgets.style(response);
    }
    [[nodiscard]] const WidgetVisuals& noninteractive() const noexcept {
        return visuals.noninteractive();
    }
    [[nodiscard]] static Style dark() noexcept;
    [[nodiscard]] static Style light() noexcept;
};

} // namespace style

using style::CornerRadius;
using style::Margin;
using style::Shadow;
using style::Spacing;
using style::Stroke;
using style::Style;
using style::TextStyle;
using style::Theme;
using style::ThemePreference;
using style::Visuals;
using style::Widgets;
using style::WidgetVisuals;

template <> struct EnumNames<ThemePreference> {
    static constexpr std::array<const char*, 3> names{"system", "light", "dark"};
};

template <> struct EnumNames<Theme> {
    static constexpr std::array<const char*, 2> names{"light", "dark"};
};

struct ImguiScalarStyle {
    float width = 0.0f;
    const char* format = nullptr;
    imgui_fork::ImGuiSliderFlags flags = 0;
    std::string_view prefix{};
    std::string_view suffix{};
};

namespace detail {

[[nodiscard]] imgui_fork::ImVec4 native_color(Color32 color) noexcept;
[[nodiscard]] imgui_fork::ImGuiWindowShadow native_shadow(const Shadow& shadow) noexcept;
[[nodiscard]] Style style_from_native(const imgui_fork::ImGuiStyle& native) noexcept;
void apply_style(imgui_fork::ImGuiStyle& native, const Style& style,
                 const Style* previous = nullptr) noexcept;

// Created at callback entry and restored after all nested drawing has unwound.
class StyleScope {
  public:
    StyleScope(imgui_fork::ImGuiStyle& native, const Style& style) noexcept
        : native_(native), backup_(native), initial_(style), style_(style), applied_(style) {}
    StyleScope(const StyleScope&) = delete;
    StyleScope& operator=(const StyleScope&) = delete;
    ~StyleScope() {
        if (disabled_)
            imgui_fork::ImGui::EndDisabled();
        if (edited_)
            native_ = backup_;
    }

    [[nodiscard]] const Style& style() const noexcept { return style_; }
    [[nodiscard]] const Style& initial_style() const noexcept { return initial_; }
    void disable() noexcept {
        if (!disabled_) {
            imgui_fork::ImGui::BeginDisabled();
            disabled_ = true;
        }
    }
    [[nodiscard]] Style& edit() noexcept {
        edited_ = true;
        return style_;
    }
    void sync() noexcept {
        if (edited_) {
            apply_style(native_, style_, &applied_);
            applied_ = style_;
        }
    }

  private:
    imgui_fork::ImGuiStyle& native_;
    imgui_fork::ImGuiStyle backup_;
    Style initial_;
    Style style_;
    Style applied_;
    bool edited_ = false;
    bool disabled_ = false;
};

} // namespace detail
} // namespace nv::egui
