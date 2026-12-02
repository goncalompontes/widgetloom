#pragma once

#include <concepts>
#include <functional>
#include <optional>
#include <string_view>
#include <type_traits>

#include "widgetloom_imgui/imgui.h"
#include "sus/option/option.h"

namespace nv::imgui_fork {
struct ImGuiWindow;
}

namespace nv::egui {

class Context;

namespace ui {
class Ui;
}
using ui::Ui;

using Pos2 = imgui_fork::ImVec2;
using Vec2 = imgui_fork::ImVec2;

struct Rect {
    Pos2 min{};
    Pos2 max{};
};

class Sense {
  public:
    [[nodiscard]] static constexpr Sense hover() noexcept { return {}; }
    [[nodiscard]] static constexpr Sense click() noexcept { return {true, false}; }
    [[nodiscard]] static constexpr Sense drag() noexcept { return {false, true}; }
    [[nodiscard]] static constexpr Sense click_and_drag() noexcept { return {true, true}; }

    [[nodiscard]] constexpr bool senses_click() const noexcept { return click_; }
    [[nodiscard]] constexpr bool senses_drag() const noexcept { return drag_; }
    [[nodiscard]] constexpr bool interactive() const noexcept { return click_ || drag_; }
    friend constexpr Sense operator|(Sense a, Sense b) noexcept {
        return {a.click_ || b.click_, a.drag_ || b.drag_};
    }

  private:
    constexpr Sense(bool click = false, bool drag = false) noexcept : click_(click), drag_(drag) {}
    bool click_, drag_;
};

namespace response {

template <typename T> struct InnerResponse;

class [[nodiscard]] Response {
  public:
    Rect rect{};

    [[nodiscard]] bool clicked() const noexcept { return clicked_; }
    [[nodiscard]] imgui_fork::ImGuiID imgui_id() const noexcept { return id_; }
    [[nodiscard]] Sense sense() const noexcept { return sense_; }
    [[nodiscard]] bool hovered() const noexcept { return hovered_; }
    [[nodiscard]] bool changed() const noexcept { return changed_; }
    [[nodiscard]] bool secondary_clicked() const noexcept { return secondary_; }
    [[nodiscard]] bool double_clicked() const noexcept { return double_; }
    [[nodiscard]] bool contains_pointer() const noexcept { return contains_; }
    [[nodiscard]] bool drag_started() const noexcept { return drag_started_; }
    [[nodiscard]] bool dragged() const noexcept { return dragged_; }
    [[nodiscard]] bool drag_stopped() const noexcept { return drag_stopped_; }
    [[nodiscard]] Vec2 drag_delta() const noexcept { return drag_delta_; }
    [[nodiscard]] Vec2 total_drag_delta() const noexcept { return total_drag_delta_; }
    [[nodiscard]] bool enabled() const noexcept { return enabled_; }
    [[nodiscard]] bool visible() const noexcept { return visible_; }
    [[nodiscard]] bool gained_focus() const noexcept { return gained_focus_; }
    [[nodiscard]] bool lost_focus() const noexcept { return lost_focus_; }
    [[nodiscard]] bool has_focus() const noexcept { return focused_; }
    [[nodiscard]] bool imgui_active() const noexcept { return active_; }
    [[nodiscard]] bool imgui_edited() const noexcept { return edited_; }

    [[nodiscard]] Response on_hover_text(std::string_view text) const noexcept;
    [[nodiscard]] Response on_disabled_hover_text(std::string_view text) const noexcept;

    template <typename Fn>
        requires std::invocable<Fn&, Ui&>
    [[nodiscard]] Response on_hover_ui(Fn&& body) const;

    template <typename Fn>
        requires std::invocable<Fn&, Ui&>
    [[nodiscard]] auto context_menu(Fn&& body) const -> std::optional<InnerResponse<void>>;

    void request_focus() const noexcept;
    void surrender_focus() const noexcept;
    [[nodiscard]] Response highlight() const noexcept;
    [[nodiscard]] Response interact(Sense sense) const noexcept;

    friend Response operator|(Response a, const Response& b) noexcept;

  private:
    friend class nv::egui::ui::Ui;
    [[nodiscard]] static Response capture(sus::Option<bool> pressed, bool changed, Sense sense,
                                          Context* owner) noexcept;
    [[nodiscard]] bool live() const noexcept;
    [[nodiscard]] bool latest() const noexcept;
    [[nodiscard]] Response tooltip(std::string_view text) const noexcept;

    imgui_fork::ImGuiContext* context_ = nullptr;
    imgui_fork::ImGuiWindow* window_ = nullptr;
    Context* owner_ = nullptr;
    int frame_ = -1;
    imgui_fork::ImGuiID id_ = 0;
    Sense sense_ = Sense::hover();
    Vec2 drag_delta_{}, total_drag_delta_{};
    bool has_rect_ = false;
    bool single_item_ = false;
    bool secondary_ = false, double_ = false, contains_ = false, hovered_disabled_ = false;
    bool drag_started_ = false, dragged_ = false, drag_stopped_ = false;
    bool enabled_ = false, visible_ = false, gained_focus_ = false, lost_focus_ = false;
    bool clicked_ = false;
    bool hovered_ = false;
    bool active_ = false;
    bool changed_ = false;
    bool edited_ = false;
    bool focused_ = false;
};

template <typename T> struct [[nodiscard]] InnerResponse {
    T inner;
    Response response;
};

template <> struct [[nodiscard]] InnerResponse<void> {
    Response response;
};

} // namespace response

using response::InnerResponse;
using response::Response;

namespace detail {

template <typename Draw, typename Snapshot>
    requires std::invocable<Draw&> && std::invocable<Snapshot&>
[[nodiscard]] auto respond(Draw draw,
                           Snapshot snapshot) noexcept(std::is_nothrow_invocable_v<Draw&> &&
                                                       std::is_nothrow_invocable_v<Snapshot&>)
    -> InnerResponse<std::invoke_result_t<Draw&>> {
    if constexpr (std::is_void_v<std::invoke_result_t<Draw&>>) {
        std::invoke(draw);
        return {std::invoke(snapshot)};
    } else {
        return {std::invoke(draw), std::invoke(snapshot)};
    }
}

} // namespace detail
} // namespace nv::egui
