#include "widgetloom/panels.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "imgui_internal.h"

namespace nv::egui::containers {

namespace native = imgui_fork;

void Frame::decorate(native::ImGuiStyle& style) const noexcept {
    style.Colors[native::ImGuiCol_ChildBg] = detail::native_color(fill_);
    style.Colors[native::ImGuiCol_Border] = detail::native_color(stroke_.color);
    style.ChildBorderSize = std::max(0.0F, stroke_.width);
    style.ChildRounding = std::max(0.0F, radius_);
    style.WindowPadding = inner_.symmetric();
    style.WindowShadow = detail::native_shadow(shadow_);
}

Vec2 Frame::place_margin(Ui& region) const noexcept {
    const auto start = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(
        {start.x + std::max(0.0F, outer_.left), start.y + std::max(0.0F, outer_.top)});
    return {std::max(1.0F, region.available_width() - std::max(0.0F, outer_.right)), 0};
}

void Frame::finish_margin(Rect bounds) const noexcept {
    if (outer_.right <= 0 && outer_.bottom <= 0)
        return;
    auto& style = ImGui::GetStyle();
    const auto restore = nv::make_scope_exit(
        [&style, spacing = style.ItemSpacing]() noexcept { style.ItemSpacing = spacing; });
    style.ItemSpacing = {};
    auto cursor = ImGui::GetCursorScreenPos();
    cursor.y = bounds.max.y;
    ImGui::SetCursorScreenPos(cursor);
    ImGui::Dummy(
        {std::max(0.0F, bounds.max.x + outer_.right - cursor.x), std::max(0.0F, outer_.bottom)});
}

namespace {

struct PanelResize {
    float size = -1;
    bool held = false;
    float start = 0;
    float mouse = 0;
};

[[nodiscard]] float clamp_size(float size, float min, float max, float available) noexcept {
    const float upper = std::min(std::max(0.0F, max), available);
    const float lower = std::clamp(min, 0.0F, upper);
    return std::clamp(std::isfinite(size) ? size : lower, lower, upper);
}

} // namespace

bool Panel::horizontal_axis() const noexcept { return edge_ == Edge::left || edge_ == Edge::right; }
bool Panel::positive_edge() const noexcept { return edge_ == Edge::left || edge_ == Edge::top; }
bool Panel::can_resize() const noexcept {
    return resizable_ && exact_.is_none() && edge_ != Edge::central;
}
unsigned Panel::domain() const noexcept { return 2U + static_cast<unsigned>(edge_); }
float Panel::default_size() const noexcept {
    return default_.unwrap_or(horizontal_axis() ? 180.0F : 32.0F);
}

native::ImGuiWindowFlags Panel::flags() noexcept {
    return native::ImGuiWindowFlags_NoTitleBar | native::ImGuiWindowFlags_NoResize |
           native::ImGuiWindowFlags_NoMove | native::ImGuiWindowFlags_NoCollapse |
           native::ImGuiWindowFlags_NoBringToFrontOnFocus |
           native::ImGuiWindowFlags_NoSavedSettings;
}

std::array<char, 48> Panel::window_name(NativeId id) const noexcept {
    std::array<char, 48> name{};
    std::snprintf(name.data(), name.size(), "##egui_panel_%u_%08X", domain(), id);
    return name;
}

sus::Option<Panel::Allocation> Panel::allocate(Context& ctx) const noexcept {
    if (ImGui::GetCurrentContext() != &ctx.native() || !ctx.native().WithinFrameScope) {
        return {};
    }
    ctx.begin_frame();
    if (ctx.central_used_)
        return {};

    const auto id = Context::hash_id(id_);
    const auto name = window_name(id);
    if (const auto* existing = ImGui::FindWindowByName(name.data());
        existing && existing->LastFrameActive == ctx.native().FrameCount) {
        return {};
    }
    auto& remaining = ctx.panel_remaining_;
    if (remaining.max.x <= remaining.min.x || remaining.max.y <= remaining.min.y)
        return {};
    if (edge_ == Edge::central) {
        ctx.central_used_ = true;
        return sus::some(Allocation{remaining, id, 0});
    }

    const bool x = horizontal_axis();
    const float available =
        x ? remaining.max.x - remaining.min.x : remaining.max.y - remaining.min.y;
    float size = clamp_size(exact_.unwrap_or(default_size()), min_, max_, available);
    if (can_resize()) {
        auto measure = [this, x, available, &size](PanelResize& state) noexcept {
            if (state.size < 0)
                state.size = default_size();
            if (state.held && (ImGui::IsMouseDown(0) || ImGui::IsMouseReleased(0))) {
                const auto mouse = ImGui::GetMousePos();
                const auto displacement = (x ? mouse.x : mouse.y) - state.mouse;
                if (std::isfinite(displacement) && std::abs(displacement) < 1000000.0F) {
                    state.size =
                        clamp_size(state.start + (positive_edge() ? displacement : -displacement),
                                   min_, max_, available);
                }
            }
            size = clamp_size(state.size, min_, max_, available);
        };
        (void)ctx.edit_state<PanelResize>(id, domain(), measure, StateLifetime::persistent);
    }
    if (size < 1)
        return {};

    Rect bounds = remaining;
    auto& near = x ? bounds.min.x : bounds.min.y;
    auto& far = x ? bounds.max.x : bounds.max.y;
    if (positive_edge()) {
        far = near + size;
        (x ? remaining.min.x : remaining.min.y) = far;
    } else {
        near = far - size;
        (x ? remaining.max.x : remaining.max.y) = near;
    }
    return sus::some(Allocation{bounds, id, size});
}

void Panel::decorate(const Context& ctx, const Allocation& a) const noexcept {
    auto& native_style = ImGui::GetStyle();
    native_style.Colors[native::ImGuiCol_WindowBg] =
        detail::native_color(ctx.style().visuals.panel_fill);
    native_style.WindowRounding = 0;
    native_style.WindowBorderSize = 0;
    native_style.WindowMinSize = {1, 1};
    native_style.WindowShadow = {};
    ImGui::SetNextWindowPos(a.bounds.min, native::ImGuiCond_Always);
    ImGui::SetNextWindowSize({a.bounds.max.x - a.bounds.min.x, a.bounds.max.y - a.bounds.min.y},
                             native::ImGuiCond_Always);
}

void Panel::draw_edge(Context& ctx, const Allocation& a) const noexcept {
    if (edge_ == Edge::central || (!can_resize() && !separator_))
        return;
    const bool x = horizontal_axis();
    const bool positive = positive_edge();
    const float edge = x ? (positive ? a.bounds.max.x : a.bounds.min.x)
                         : (positive ? a.bounds.max.y : a.bounds.min.y);
    native::ImRect grip(a.bounds.min, a.bounds.max);
    auto& near = x ? grip.Min.x : grip.Min.y;
    auto& far = x ? grip.Max.x : grip.Max.y;
    near = positive ? std::max(near, edge - 6) : edge;
    far = positive ? edge : std::min(far, edge + 6);

    ImGui::PushClipRect(a.bounds.min, a.bounds.max, false);
    const auto clip = nv::make_scope_exit([]() noexcept { ImGui::PopClipRect(); });
    bool hovered = false, held = false;
    if (can_resize()) {
        const auto id = ImGui::GetID("##egui_panel_resize");
        if (ImGui::ItemAdd(grip, id)) {
            (void)ImGui::ButtonBehavior(grip, id, &hovered, &held);
        }
        if (hovered || held) {
            ImGui::SetMouseCursor(x ? native::ImGuiMouseCursor_ResizeEW
                                    : native::ImGuiMouseCursor_ResizeNS);
        }
        auto update = [x, held, &a](PanelResize& state) noexcept {
            if (held && !state.held) {
                state.start = a.size;
                const auto mouse = ImGui::GetMousePos();
                state.mouse = x ? mouse.x : mouse.y;
            }
            state.held = held;
        };
        (void)ctx.edit_state<PanelResize>(a.id, domain(), update, StateLifetime::persistent);
    }
    if (separator_ || hovered || held) {
        const auto color = ImGui::GetColorU32(held      ? native::ImGuiCol_SeparatorActive
                                              : hovered ? native::ImGuiCol_SeparatorHovered
                                                        : native::ImGuiCol_Separator);
        const float line = edge + (positive ? -0.5F : 0.5F);
        const Pos2 start = x ? Pos2{line, grip.Min.y} : Pos2{grip.Min.x, line};
        const Pos2 end = x ? Pos2{line, grip.Max.y} : Pos2{grip.Max.x, line};
        ImGui::GetWindowDrawList()->AddLine(start, end, color);
    }
}

} // namespace nv::egui::containers
