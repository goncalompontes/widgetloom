#pragma once

#include <array>
#include <functional>
#include <optional>

#include "sus/option/option.h"
#include "widgetloom/containers.hpp"

namespace nv::egui::containers {

class Frame {
  public:
    [[nodiscard]] static Frame none() noexcept { return {}; }
    [[nodiscard]] static Frame group(const Style& style) noexcept {
        const auto& w = style.visuals.widgets.inactive;
        return none()
            .fill(style.visuals.faint_bg_color)
            .stroke(w.bg_stroke)
            .corner_radius(w.corner_radius)
            .inner_margin(Margin::same(8));
    }

    Frame& id_salt(const char* id) noexcept {
        id_ = id;
        return *this;
    }
    Frame& fill(Color32 color) noexcept {
        fill_ = color;
        return *this;
    }
    Frame& stroke(Stroke stroke) noexcept {
        stroke_ = stroke;
        return *this;
    }
    Frame& corner_radius(CornerRadius radius) noexcept {
        radius_ = radius;
        return *this;
    }
    Frame& inner_margin(Margin margin) noexcept {
        inner_ = margin;
        return *this;
    }
    Frame& outer_margin(Margin margin) noexcept {
        outer_ = margin;
        return *this;
    }
    Frame& shadow(Shadow shadow) noexcept {
        shadow_ = shadow;
        return *this;
    }

    template <Container Fn>
    auto show(Ui& parent, Fn&& body) const -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        std::optional<InnerResponse<ContainerResult<Fn>>> result;
        const auto group = parent.vertical([this, &body, &result](Ui& region) {
            const auto size = place_margin(region);
            {
                auto& native = ImGui::GetStyle();
                const auto restore =
                    nv::make_scope_exit([&native, before = native]() noexcept { native = before; });
                decorate(native);
                const auto scope = region.begin_child(
                    id_, {
                             .size = size,
                             .flags = imgui_fork::ImGuiChildFlags_Borders |
                                      imgui_fork::ImGuiChildFlags_AlwaysUseWindowPadding |
                                      imgui_fork::ImGuiChildFlags_AutoResizeY |
                                      imgui_fork::ImGuiChildFlags_AlwaysAutoResize,
                             .window_flags = imgui_fork::ImGuiWindowFlags_NoScrollbar |
                                             imgui_fork::ImGuiWindowFlags_NoScrollWithMouse,
                         });
                result = Ui::show_window_region(scope, body, region.context(), &region.style());
            }
            if (result)
                finish_margin(result->response.rect);
        });
        if (result)
            result->response = group.response;
        return result;
    }

  private:
    void decorate(imgui_fork::ImGuiStyle& native) const noexcept;
    [[nodiscard]] Vec2 place_margin(Ui& region) const noexcept;
    void finish_margin(Rect bounds) const noexcept;

    const char* id_ = "##egui_frame";
    Color32 fill_{0, 0, 0, 0};
    Stroke stroke_{};
    CornerRadius radius_ = 0;
    Margin inner_{};
    Margin outer_{};
    Shadow shadow_{};
};

class Panel {
  public:
    enum class Edge { left, right, top, bottom, central };

    Panel(const char* id, Edge edge) noexcept : id_(id), edge_(edge) {}
    Panel& resizable(bool enabled) noexcept {
        resizable_ = enabled;
        return *this;
    }
    Panel& exact_width(float size) noexcept {
        exact_.insert(size);
        return *this;
    }
    Panel& min_width(float size) noexcept {
        min_ = size;
        return *this;
    }
    Panel& max_width(float size) noexcept {
        max_ = size;
        return *this;
    }
    Panel& default_width(float size) noexcept {
        default_.insert(size);
        return *this;
    }
    Panel& exact_height(float size) noexcept { return exact_width(size); }
    Panel& min_height(float size) noexcept { return min_width(size); }
    Panel& max_height(float size) noexcept { return max_width(size); }
    Panel& default_height(float size) noexcept { return default_width(size); }
    Panel& show_separator_line(bool enabled) noexcept {
        separator_ = enabled;
        return *this;
    }

    template <Container Fn>
    auto show(Context& ctx, Fn&& body) const -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        const auto allocated = allocate(ctx);
        if (allocated.is_none())
            return std::nullopt;
        const auto& allocation = allocated.as_value();

        auto& native = ImGui::GetStyle();
        const auto restore =
            nv::make_scope_exit([&native, before = native]() noexcept { native = before; });
        decorate(ctx, allocation);
        const auto name = window_name(allocation.id);
        return Window::new_(name.data())
            .imgui_flags(flags())
            .show(ctx, [this, &ctx, &allocation, &body](Ui& ui) -> decltype(auto) {
                const auto edge = nv::make_scope_exit(
                    [this, &ctx, &allocation]() noexcept { draw_edge(ctx, allocation); });
                return std::invoke(body, ui);
            });
    }

  private:
    struct Allocation {
        Rect bounds;
        NativeId id;
        float size;
    };

    [[nodiscard]] sus::Option<Allocation> allocate(Context&) const noexcept;
    void decorate(const Context&, const Allocation&) const noexcept;
    void draw_edge(Context&, const Allocation&) const noexcept;
    [[nodiscard]] std::array<char, 48> window_name(NativeId) const noexcept;
    [[nodiscard]] static imgui_fork::ImGuiWindowFlags flags() noexcept;
    [[nodiscard]] bool horizontal_axis() const noexcept;
    [[nodiscard]] bool positive_edge() const noexcept;
    [[nodiscard]] bool can_resize() const noexcept;
    [[nodiscard]] unsigned domain() const noexcept;
    [[nodiscard]] float default_size() const noexcept;

    const char* id_;
    Edge edge_;
    sus::Option<float> exact_;
    sus::Option<float> default_;
    float min_ = 0;
    float max_ = 100000;
    bool resizable_ = true;
    bool separator_ = true;
};

struct SidePanel {
    [[nodiscard]] static Panel left(const char* id) noexcept { return {id, Panel::Edge::left}; }
    [[nodiscard]] static Panel right(const char* id) noexcept { return {id, Panel::Edge::right}; }
};

struct TopBottomPanel {
    [[nodiscard]] static Panel top(const char* id) noexcept { return {id, Panel::Edge::top}; }
    [[nodiscard]] static Panel bottom(const char* id) noexcept { return {id, Panel::Edge::bottom}; }
};

struct CentralPanel {
    [[nodiscard]] static Panel default_() noexcept { return {"central", Panel::Edge::central}; }
};

} // namespace nv::egui::containers

namespace nv::egui {

using containers::CentralPanel;
using containers::Frame;
using containers::Panel;
using containers::SidePanel;
using containers::TopBottomPanel;

} // namespace nv::egui
