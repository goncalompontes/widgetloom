#include "widgetloom/style.hpp"

#include <algorithm>
#include <cmath>

namespace nv::egui {
namespace {

namespace native = imgui_fork;

[[nodiscard]] Color32 rgba(native::ImVec4 color) noexcept {
    const auto byte = [](float value) noexcept {
        if (!std::isfinite(value))
            return std::uint8_t{0};
        return static_cast<std::uint8_t>(std::round(std::clamp(value, 0.0F, 1.0F) * 255.0F));
    };
    return {byte(color.x), byte(color.y), byte(color.z), byte(color.w)};
}

[[nodiscard]] bool same(Vec2 a, Vec2 b) noexcept { return a.x == b.x && a.y == b.y; }

[[nodiscard]] native::ImGuiWidgetVisual visual(const style::WidgetVisuals& state,
                                               std::optional<Color32> text) noexcept {
    using detail::native_color;
    return {native_color(state.bg_fill),
            native_color(state.weak_bg_fill),
            native_color(state.bg_stroke.color),
            native_color(text.value_or(state.fg_stroke.color)),
            state.corner_radius,
            state.bg_stroke.width,
            state.fg_stroke.width};
}

void apply_spacing(native::ImGuiStyle& out, const style::Spacing& s,
                   const style::Spacing* prev) noexcept {
    if (!prev || !same(s.item_spacing, prev->item_spacing))
        out.ItemSpacing = s.item_spacing;
    if (!prev || !same(s.button_padding, prev->button_padding))
        out.FramePadding = s.button_padding;
    if (!prev || s.window_margin != prev->window_margin)
        out.WindowPadding = s.window_margin.symmetric();
    if (!prev || s.indent != prev->indent)
        out.IndentSpacing = s.indent;
    if (!prev || s.scroll.bar_width != prev->scroll.bar_width)
        out.ScrollbarSize = s.scroll.bar_width;
}

void apply_widgets(native::ImGuiStyle& out, const Visuals& v) noexcept {
    out.UseWidgetVisuals = true;
    out.WidgetVisuals[0] = visual(v.widgets.inactive, v.override_text_color);
    out.WidgetVisuals[1] = visual(v.widgets.hovered, v.override_text_color);
    out.WidgetVisuals[2] = visual(v.widgets.active, v.override_text_color);
    out.WidgetVisuals[3] = visual(v.widgets.open, v.override_text_color);
    out.Colors[native::ImGuiCol_Button] = out.WidgetVisuals[0].Fill;
    out.Colors[native::ImGuiCol_ButtonHovered] = out.WidgetVisuals[1].Fill;
    out.Colors[native::ImGuiCol_ButtonActive] = out.WidgetVisuals[2].Fill;
    out.Colors[native::ImGuiCol_FrameBg] = detail::native_color(v.extreme_bg_color);
    out.Colors[native::ImGuiCol_FrameBgHovered] = out.WidgetVisuals[1].Fill;
    out.Colors[native::ImGuiCol_FrameBgActive] = out.WidgetVisuals[2].Fill;
    out.FrameRounding = v.widgets.inactive.corner_radius;
    out.FrameBorderSize = v.widgets.inactive.bg_stroke.width;
}

void apply_visuals(native::ImGuiStyle& out, const Visuals& v, const Visuals* prev) noexcept {
    using detail::native_color;
    const bool changed_widgets = !prev || v.widgets != prev->widgets;
    const bool changed_text = !prev || v.override_text_color != prev->override_text_color;
    if (changed_widgets || (out.UseWidgetVisuals && changed_text)) {
        apply_widgets(out, v);
    }
    if (changed_widgets || changed_text)
        out.Colors[native::ImGuiCol_Text] = native_color(v.text_color());
    if (!prev || v.disabled_alpha != prev->disabled_alpha)
        out.DisabledAlpha = v.disabled_alpha;
    if (!prev || v.window_fill != prev->window_fill)
        out.Colors[native::ImGuiCol_WindowBg] = native_color(v.window_fill);
    if (!prev || v.window_stroke != prev->window_stroke) {
        out.WindowBorderSize = v.window_stroke.width;
        out.Colors[native::ImGuiCol_Border] = native_color(v.window_stroke.color);
    }
    if (!prev || v.window_corner_radius != prev->window_corner_radius)
        out.WindowRounding = v.window_corner_radius;
    if (!prev || v.window_shadow != prev->window_shadow)
        out.WindowShadow = detail::native_shadow(v.window_shadow);
    if (!prev || v.panel_fill != prev->panel_fill)
        out.Colors[native::ImGuiCol_ChildBg] = native_color(v.panel_fill);
    if (!prev || v.selection != prev->selection) {
        out.Colors[native::ImGuiCol_TextSelectedBg] = native_color(v.selection.bg_fill);
        out.Colors[native::ImGuiCol_CheckMark] = native_color(v.selection.stroke.color);
        out.Colors[native::ImGuiCol_NavCursor] = native_color(v.selection.stroke.color);
        out.SelectionStrokeWidth = v.selection.stroke.width;
    }
    if (!prev || v.extreme_bg_color != prev->extreme_bg_color)
        out.Colors[native::ImGuiCol_FrameBg] = native_color(v.extreme_bg_color);
    if (!prev || v.faint_bg_color != prev->faint_bg_color)
        out.Colors[native::ImGuiCol_TableRowBgAlt] = native_color(v.faint_bg_color);
    if (!prev || v.hyperlink_color != prev->hyperlink_color)
        out.Colors[native::ImGuiCol_TextLink] = native_color(v.hyperlink_color);
}

} // namespace

namespace detail {

native::ImVec4 native_color(Color32 color) noexcept {
    constexpr float kScale = 1.0F / 255.0F;
    return {color.r * kScale, color.g * kScale, color.b * kScale, color.a * kScale};
}

native::ImGuiWindowShadow native_shadow(const Shadow& shadow) noexcept {
    return {shadow.offset, shadow.blur, shadow.spread, native_color(shadow.color)};
}

Style style_from_native(const native::ImGuiStyle& source) noexcept {
    using namespace native;
    Style result;
    auto& s = result.spacing;
    auto& v = result.visuals;
    s.item_spacing = source.ItemSpacing;
    s.button_padding = source.FramePadding;
    s.window_margin = {source.WindowPadding.x, source.WindowPadding.x, source.WindowPadding.y,
                       source.WindowPadding.y};
    s.menu_margin = {source.WindowPadding.x, source.WindowPadding.x, source.WindowPadding.y,
                     source.WindowPadding.y};
    s.indent = source.IndentSpacing;
    s.scroll.bar_width = source.ScrollbarSize;
    const auto* colors = source.Colors;
    v.window_fill = rgba(colors[ImGuiCol_WindowBg]);
    v.panel_fill = v.window_fill;
    v.dark_mode = v.window_fill.r + v.window_fill.g + v.window_fill.b < 384;
    v.window_stroke = {source.WindowBorderSize, rgba(colors[ImGuiCol_Border])};
    v.window_corner_radius = source.WindowRounding;
    v.disabled_alpha = source.DisabledAlpha;
    const auto& shadow = source.WindowShadow;
    v.window_shadow = {shadow.Offset, shadow.Blur, shadow.Spread, rgba(shadow.Color)};
    v.extreme_bg_color = rgba(colors[ImGuiCol_FrameBg]);
    v.faint_bg_color = rgba(colors[ImGuiCol_TableRowBgAlt]);
    v.selection = {rgba(colors[ImGuiCol_TextSelectedBg]),
                   {source.SelectionStrokeWidth, rgba(colors[ImGuiCol_CheckMark])}};
    v.hyperlink_color = rgba(colors[ImGuiCol_TextLink]);
    const auto from_color = [&source, colors](ImGuiCol color) noexcept {
        return style::WidgetVisuals{rgba(colors[color]),
                                    {0, 0, 0, 0},
                                    {source.FrameBorderSize, rgba(colors[ImGuiCol_Border])},
                                    source.FrameRounding,
                                    {1, rgba(colors[ImGuiCol_Text])}};
    };
    v.widgets = {from_color(ImGuiCol_WindowBg), from_color(ImGuiCol_Button),
                 from_color(ImGuiCol_ButtonHovered), from_color(ImGuiCol_ButtonActive),
                 from_color(ImGuiCol_HeaderActive)};
    return result;
}

void apply_style(native::ImGuiStyle& native, const Style& style, const Style* previous) noexcept {
    apply_spacing(native, style.spacing, previous ? &previous->spacing : nullptr);
    apply_visuals(native, style.visuals, previous ? &previous->visuals : nullptr);
}

} // namespace detail

Style Style::dark() noexcept {
    native::ImGuiStyle palette;
    native::ImGui::StyleColorsDark(&palette);
    return detail::style_from_native(palette);
}

Style Style::light() noexcept {
    native::ImGuiStyle palette;
    native::ImGui::StyleColorsLight(&palette);
    auto result = detail::style_from_native(palette);
    result.visuals.dark_mode = false;
    result.visuals.warn_fg_color = {125, 75, 0, 255};
    result.visuals.error_fg_color = {160, 14, 20, 255};
    return result;
}

Visuals Visuals::dark() noexcept { return Style::dark().visuals; }

Visuals Visuals::light() noexcept { return Style::light().visuals; }

} // namespace nv::egui
