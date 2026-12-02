#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

#include "widgetloom_imgui/imgui.h"
#include "sus/macros/lifetimebound.h"

#include "widgetloom/scope_exit.hpp"
#include "widgetloom/concepts.hpp"
#include "widgetloom/context.hpp"
#include "widgetloom/response.hpp"
#include "widgetloom/rich_text.hpp"
#include "widgetloom/scopes.hpp"
#include "widgetloom/style.hpp"

namespace nv::imgui_fork {
struct ImGuiTable;
struct ImGuiWindow;
} // namespace nv::imgui_fork

namespace nv::egui {
template <typename T> struct RangeInclusive {
    T min;
    T max;
};

namespace widgets {
class Slider;
class DragValue;
class Button;
class TextEdit;
} // namespace widgets
namespace containers {
class Window;
class ScrollArea;
class Grid;
class GridCells;
class Popup;
class Modal;
class ComboBox;
class ListBox;
class CollapsingHeader;
class Frame;
} // namespace containers

struct ImguiChildOptions {
    Vec2 size{};
    imgui_fork::ImGuiChildFlags flags = 0;
    imgui_fork::ImGuiWindowFlags window_flags = 0;
};

struct ImguiGridOptions {
    imgui_fork::ImGuiTableFlags flags = 0;
    Vec2 size{};
    float inner_width = 0.0f;
};

struct ImguiSelectionItem {
    const char* label;
    bool selected = false;
};

using SelectionItem = ImguiSelectionItem;

// A frame-local drawing surface using the same screen coordinates as Response::rect.
class Painter {
  public:
    void rect_filled(Rect rect, Color32 fill, CornerRadius radius = 0) const noexcept;
    void line_segment(Pos2 from, Pos2 to, Stroke stroke) const noexcept;
    void circle_filled(Pos2 center, float radius, Color32 fill) const noexcept;
    // Renderer-owned texture handle; lifetime extends through native RenderDrawData().
    void imgui_image(imgui_fork::ImTextureID texture, Rect rect) const noexcept;

  private:
    friend class ui::Ui;
    explicit Painter(imgui_fork::ImDrawList& draw) noexcept : draw_(&draw) {}

    imgui_fork::ImDrawList* draw_;
};

namespace ui {

// Borrowed view of the active frame and window.
class Ui {
  public:
    [[nodiscard]] const Style& style() const& noexcept sus_lifetimebound {
        return style_scope_->style();
    }
    [[nodiscard]] Style& style_mut() & noexcept sus_lifetimebound { return style_scope_->edit(); }
    void set_style(const Style& style) & noexcept { style_mut() = style; }
    void reset_style() & noexcept {
        set_style(owner_ ? owner_->style() : style_scope_->initial_style());
    }
    [[nodiscard]] const Visuals& visuals() const& noexcept sus_lifetimebound {
        return style().visuals;
    }
    [[nodiscard]] const Spacing& spacing() const& noexcept sus_lifetimebound {
        return style().spacing;
    }
    [[nodiscard]] Visuals& visuals_mut() & noexcept sus_lifetimebound {
        return style_mut().visuals;
    }
    [[nodiscard]] style::Spacing& spacing_mut() & noexcept sus_lifetimebound {
        return style_mut().spacing;
    }
    const Style& style() const&& = delete;
    const Visuals& visuals() const&& = delete;
    const Spacing& spacing() const&& = delete;
    Style& style_mut() && = delete;
    Visuals& visuals_mut() && = delete;
    style::Spacing& spacing_mut() && = delete;
    [[nodiscard]] Context* context() const noexcept { return owner_; }
    [[nodiscard]] bool is_enabled() const noexcept;
    void disable() & noexcept;

    template <Container Fn>
    auto horizontal(Fn&& body) const noexcept(std::is_nothrow_invocable_v<Fn&, Ui&>)
        -> InnerResponse<ContainerResult<Fn>> {
        return with_layout(true, body);
    }

    // Controls with hidden labels can share one visible label and a stable ID scope.
    // A positive label width aligns controls across rows and wraps longer labels.
    template <Container Fn>
    auto labeled_row(Id id, std::string_view text, Fn&& body, float label_width = 0) const
        noexcept(std::is_nothrow_invocable_v<Fn&, Ui&>) -> InnerResponse<ContainerResult<Fn>> {
        return horizontal(
            [&](Ui& row) noexcept(std::is_nothrow_invocable_v<Fn&, Ui&>) -> decltype(auto) {
                const auto scope = row.enter_id(id);
                row.draw_row_label(text, label_width);
                return std::invoke(body, row);
            });
    }

    template <Container Leading, Container Fn>
    auto labeled_row(Id id, std::string_view text, Leading&& leading, Fn&& body,
                     float label_width = 0) const -> InnerResponse<ContainerResult<Fn>> {
        return horizontal([&](Ui& row) -> decltype(auto) {
            const auto scope = row.enter_id(id);
            std::invoke(leading, row);
            row.draw_row_label(text, label_width);
            return std::invoke(body, row);
        });
    }

    template <Container Fn>
    auto vertical(Fn&& body) const noexcept(std::is_nothrow_invocable_v<Fn&, Ui&>)
        -> InnerResponse<ContainerResult<Fn>> {
        return with_layout(false, body);
    }

    template <Container Fn>
    auto group(Fn&& body) const noexcept(std::is_nothrow_invocable_v<Fn&, Ui&>)
        -> InnerResponse<ContainerResult<Fn>> {
        return vertical(body);
    }

    template <Container Fn>
    auto scope(Fn&& body) const noexcept(std::is_nothrow_invocable_v<Fn&, Ui&>)
        -> InnerResponse<ContainerResult<Fn>> {
        return with_layout(is_horizontal(), body);
    }

    template <Container Fn>
    auto scope_style(const Style& style, Fn&& body) const -> InnerResponse<ContainerResult<Fn>> {
        return scope([&style, &body](Ui& ui) -> decltype(auto) {
            ui.set_style(style);
            ui.check_frame();
            return std::invoke(body, ui);
        });
    }

    template <Container Fn>
    auto scope(const Style& style, Fn&& body) const -> InnerResponse<ContainerResult<Fn>> {
        return scope_style(style, body);
    }

    template <Container Fn>
    auto indent(Id id, Fn&& body) const -> InnerResponse<ContainerResult<Fn>> {
        return vertical([id, &body](Ui& ui) -> decltype(auto) {
            const auto salt = ui.enter_id(id);
            ImGui::Indent();
            const auto scope = nv::make_scope_exit([]() noexcept { ImGui::Unindent(); });
            return std::invoke(body, ui);
        });
    }

    template <Container Fn>
    void imgui_text_wrap(Fn&& body, float local_x = 0.0f) const
        noexcept(std::is_nothrow_invocable_v<Fn&, Ui&>) {
        check_frame();
        ImGui::PushTextWrapPos(local_x);
        const auto scope = nv::make_scope_exit([]() noexcept { ImGui::PopTextWrapPos(); });
        detail::StyleScope local(ImGui::GetStyle(), style());
        Ui ui(owner_, local);
        std::invoke(body, ui);
    }

    template <Container Fn>
    auto add_enabled_ui(bool enabled, Fn&& body) const -> InnerResponse<ContainerResult<Fn>> {
        const bool interactive = enabled && is_enabled();
        auto draw = [interactive, &body](Ui& ui) -> decltype(auto) {
            if (!interactive)
                ui.disable();
            return std::invoke(body, ui);
        };
        return with_layout(is_horizontal(), draw, interactive);
    }

    template <Widget W>
    [[nodiscard]] Response
    add_enabled(bool enabled, W&& widget) noexcept(noexcept(std::forward<W>(widget).draw(*this))) {
        check_frame();
        detail::StyleScope local(ImGui::GetStyle(), style());
        Ui ui(owner_, local);
        if (!enabled)
            ui.disable();
        return ui.add(std::forward<W>(widget));
    }

    template <Container Fn>
    auto collapsing(const char* label, Fn&& body) const
        -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        return show_collapsing(label, body, 0);
    }

    template <Container<containers::GridCells> Fn>
    auto columns(int count, Fn&& body) const
        -> std::optional<InnerResponse<ContainerResult<Fn, containers::GridCells>>>;

    template <Widget W>
    [[nodiscard]] Response add(W&& widget) noexcept(noexcept(std::forward<W>(widget).draw(*this))) {
        check_frame();
        return std::forward<W>(widget).draw(*this);
    }

    // Draw an inert widget, then give its bounds to a primary-pointer target.
    template <Container Fn>
        requires std::same_as<ContainerResult<Fn>, Response>
    [[nodiscard]] Response capture_primary_click(Id id, Fn&& draw) {
        if (!is_enabled())
            return std::invoke(draw, *this);
        const auto previous_hover = hovered_id();
        const auto inert = add_enabled_ui(false, draw).inner;
        return primary_click_target(id, inert, previous_hover);
    }

    template <typename Salt, Container Fn>
        requires(std::same_as<std::remove_cvref_t<Salt>, int> || std::convertible_to<Salt, Id>)
    auto push_id(Salt&& salt, Fn&& body) const -> InnerResponse<ContainerResult<Fn>> {
        return scope([&salt, &body](Ui& ui) -> decltype(auto) {
            const auto id = ui.enter_id(std::forward<Salt>(salt));
            return std::invoke(body, ui);
        });
    }

    void add_space(float amount = 0) const noexcept;
    Response separator() const noexcept;

    [[nodiscard]] Response label(std::string_view text) const noexcept;
    [[nodiscard]] Response label(const RichText& text) const noexcept;
    [[nodiscard]] Response label(std::span<const RichText> spans) const noexcept;
    [[nodiscard]] Response heading(std::string_view text) const noexcept;
    [[nodiscard]] Response small(std::string_view text) const noexcept;
    [[nodiscard]] Response colored_label(Color32 color, std::string_view text) const noexcept;
    [[nodiscard]] Response imgui_wrapped_label(std::string_view text,
                                               float local_x = 0.0f) const noexcept;

    [[nodiscard]] Response button(const char* label) const noexcept;
    [[nodiscard]] Response small_button(const char* label) const noexcept;
    [[nodiscard]] Response checkbox(bool& value, const char* label) const noexcept;
    [[nodiscard]] Response color_edit_button_srgba(Color32& color,
                                                   const char* label = "##color") const noexcept;
    [[nodiscard]] Response radio(bool selected, const char* text) const noexcept;
    [[nodiscard]] Response selectable_label(bool selected, const char* text) const noexcept;
    [[nodiscard]] Response imgui_selectable(bool selected, const char* text,
                                            imgui_fork::ImGuiSelectableFlags flags,
                                            Vec2 size = {}) const noexcept;

    template <std::equality_comparable T>
        requires std::is_copy_assignable_v<T>
    [[nodiscard]] Response radio_value(T& current, const T& value, const char* text) const
        noexcept(noexcept(static_cast<bool>(current == value)) &&
                 std::is_nothrow_copy_assignable_v<T>) {
        const bool selected = current == value;
        return update_choice(radio(selected, text), selected, current, value);
    }

    template <std::equality_comparable T>
        requires std::is_copy_assignable_v<T>
    [[nodiscard]] Response selectable_value(T& current, const T& value, const char* text) const
        noexcept(noexcept(static_cast<bool>(current == value)) &&
                 std::is_nothrow_copy_assignable_v<T>) {
        const bool selected = current == value;
        return update_choice(selectable_label(selected, text), selected, current, value);
    }

    [[nodiscard]] Response text_edit_singleline(std::span<char> text) const noexcept;
    [[nodiscard]] Response text_edit_multiline(std::span<char> text) const noexcept;

    [[nodiscard]] Response allocate_response(Id id, Vec2 size,
                                             Sense sense = Sense::hover()) const noexcept;
    [[nodiscard]] Painter painter() const noexcept;

    [[nodiscard]] Response
    imgui_multi_select(const char* id, std::span<ImguiSelectionItem> items,
                       imgui_fork::ImGuiMultiSelectFlags flags =
                           imgui_fork::ImGuiMultiSelectFlags_ScopeRect) const noexcept;

    [[nodiscard]] detail::StyleVarScope imgui_push_style_var(imgui_fork::ImGuiStyleVar var,
                                                             float value) const noexcept;
    [[nodiscard]] detail::StyleVarScope imgui_push_style_var(imgui_fork::ImGuiStyleVar var,
                                                             Vec2 value) const noexcept;
    [[nodiscard]] detail::StyleColorScope
    imgui_push_style_color(imgui_fork::ImGuiCol color, imgui_fork::ImVec4 value) const noexcept;
    [[nodiscard]] float available_width() const noexcept;
    [[nodiscard]] Vec2 available_size() const noexcept;
    [[nodiscard]] Pos2 imgui_cursor_pos() const noexcept;
    [[nodiscard]] bool
    imgui_is_window_hovered(imgui_fork::ImGuiHoveredFlags flags = 0) const noexcept;

  private:
    friend class nv::egui::response::Response;
    friend class widgets::Slider;
    friend class widgets::DragValue;
    friend class containers::Window;
    friend class containers::ScrollArea;
    friend class containers::Grid;
    friend class containers::Frame;
    friend class containers::GridCells;
    friend class containers::Popup;
    friend class containers::Modal;
    friend class containers::ComboBox;
    friend class containers::ListBox;
    friend class containers::CollapsingHeader;
    friend class widgets::Button;
    friend class widgets::TextEdit;
    Ui(Context* owner, detail::StyleScope& style) noexcept;

    template <Container Fn>
    auto with_layout(bool horizontal, Fn& body, bool enabled = true) const
        noexcept(std::is_nothrow_invocable_v<Fn&, Ui&>) -> InnerResponse<ContainerResult<Fn>> {
        check_frame();
        return detail::respond(
            [this, horizontal,
             &body]() noexcept(std::is_nothrow_invocable_v<Fn&, Ui&>) -> decltype(auto) {
                const detail::LayoutScope scope(horizontal);
                detail::StyleScope local(ImGui::GetStyle(), style());
                Ui ui(owner_, local);
                return std::invoke(body, ui);
            },
            [this, enabled]() noexcept {
                auto response = read_item();
                response.enabled_ &= enabled;
                return response;
            });
    }

    template <Container Fn>
    auto show_collapsing(const char* label, Fn& body, imgui_fork::ImGuiTreeNodeFlags flags) const
        -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        check_frame();
        const auto id = ImGui::GetID(label);
        const auto scope = begin_tree(label, flags);
        const float opacity =
            owner_ ? owner_->animate_collapsing(id, scope.visible(), style().animation_time) : 1.0F;
        if (!scope.visible()) {
            return std::nullopt;
        }
        return vertical([opacity, &body](Ui& child) -> decltype(auto) {
            const auto fade = child.imgui_push_style_var(imgui_fork::ImGuiStyleVar_Alpha,
                                                         ImGui::GetStyle().Alpha * opacity);
            return std::invoke(body, child);
        });
    }

    template <typename Scope, Container Fn>
    static auto show_window_region(const Scope& scope, Fn& body, Context* owner = nullptr,
                                   const Style* parent = nullptr)
        -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        if (!scope.visible()) {
            return std::nullopt;
        }
        auto& native = ImGui::GetStyle();
        detail::StyleScope local(native, parent  ? *parent
                                         : owner ? owner->style()
                                                 : detail::style_from_native(native));
        Ui ui(owner, local);
        return detail::respond([&ui, &body]() -> decltype(auto) { return std::invoke(body, ui); },
                               [] { return read_window(); });
    }

    template <typename T>
    static Response update_choice(Response response, bool selected, T& current,
                                  const T& value) noexcept(std::is_nothrow_copy_assignable_v<T>) {
        if (response.clicked() && !selected) {
            current = value;
            response.changed_ = true;
        }
        return response;
    }

    using WindowScope = detail::Region<ImGui::End, true>;
    using ChildScope = detail::Region<ImGui::EndChild, true>;
    using TreeScope = detail::Region<ImGui::TreePop>;
    using TableScope = detail::Region<ImGui::EndTable>;
    using PopupScope = detail::Region<ImGui::EndPopup>;
    using ComboScope = detail::Region<ImGui::EndCombo>;
    using ListBoxScope = detail::Region<ImGui::EndListBox>;

    [[nodiscard]] static WindowScope begin_window(NativeContext& ctx, const char* title, bool* open,
                                                  imgui_fork::ImGuiWindowFlags flags) noexcept;
    [[nodiscard]] ChildScope begin_child(const char* id, ImguiChildOptions options) const noexcept;
    [[nodiscard]] TreeScope begin_tree(const char* label,
                                       imgui_fork::ImGuiTreeNodeFlags flags) const noexcept;
    [[nodiscard]] TableScope begin_table(const char* id, int count,
                                         ImguiGridOptions options) const noexcept;
    [[nodiscard]] PopupScope begin_popup(const char* id, imgui_fork::ImGuiWindowFlags flags,
                                         float width) const noexcept;
    [[nodiscard]] PopupScope begin_popup(const Response& anchor, imgui_fork::ImGuiWindowFlags flags,
                                         float width) const noexcept;
    [[nodiscard]] PopupScope begin_modal(const char* title, bool* open,
                                         imgui_fork::ImGuiWindowFlags flags) const noexcept;
    [[nodiscard]] ComboScope begin_combo(const char* label, const char* preview,
                                         imgui_fork::ImGuiComboFlags flags,
                                         float width) const noexcept;
    [[nodiscard]] ListBoxScope begin_list_box(const char* label, Vec2 size) const noexcept;
    [[nodiscard]] detail::IdScope enter_id(int salt) const noexcept;
    [[nodiscard]] detail::IdScope enter_id(Id salt) const noexcept;

    struct ScalarBounds {
        const void* min = nullptr;
        const void* max = nullptr;
    };

    struct ComboChoice {
        Response response;
        std::size_t index;
    };

    void check_frame() const noexcept;
    [[nodiscard]] bool is_horizontal() const noexcept;
    [[nodiscard]] Response read_item(sus::Option<bool> pressed = {}, bool changed = false,
                                     Sense sense = Sense::click()) const noexcept;
    [[nodiscard]] NativeId hovered_id() const noexcept;
    [[nodiscard]] Response primary_click_target(Id id, const Response& inert,
                                                NativeId previous_hover) const noexcept;
    [[nodiscard]] static Response read_window() noexcept;
    [[nodiscard]] Response styled_label(std::string_view text, TextStyle style,
                                        std::optional<float> wrap_at = {}) const noexcept;
    void draw_row_label(std::string_view text, float width) const noexcept;
    [[nodiscard]] Response draw_button(const char* label, Vec2 size) const noexcept;
    [[nodiscard]] Response draw_text_edit(std::span<char> buffer, const char* id,
                                          imgui_fork::ImGuiInputTextFlags flags,
                                          bool multiline) const noexcept;
    [[nodiscard]] Response draw_slider(const char* label, imgui_fork::ImGuiDataType type,
                                       void* value, ScalarBounds bounds,
                                       ImguiScalarStyle style) const noexcept;
    [[nodiscard]] Response draw_drag(const char* label, imgui_fork::ImGuiDataType type, void* value,
                                     ScalarBounds bounds, float speed,
                                     ImguiScalarStyle style) const noexcept;
    [[nodiscard]] ComboChoice draw_combo(const char* label, std::span<const char* const> labels,
                                         std::size_t index, imgui_fork::ImGuiComboFlags flags,
                                         float width) const noexcept;
    [[nodiscard]] Response draw_multi_combo(const char* label, std::span<SelectionItem> items,
                                            imgui_fork::ImGuiComboFlags flags,
                                            float width) const noexcept;

    Context* owner_;
    detail::StyleScope* style_scope_;
    NativeContext* context_;
    imgui_fork::ImGuiWindow* window_;
    [[maybe_unused]] int frame_;
};

} // namespace ui

namespace response {

template <typename Fn>
    requires std::invocable<Fn&, Ui&>
Response Response::on_hover_ui(Fn&& body) const {
    if (hovered_ && live()) {
        const detail::Region<ImGui::EndTooltip> scope(ImGui::BeginTooltip());
        if (scope.visible()) {
            auto& style = ImGui::GetStyle();
            detail::StyleScope local(style, detail::style_from_native(style));
            Ui contents(owner_, local);
            std::invoke(body, contents);
        }
    }
    return *this;
}

template <typename Fn>
    requires std::invocable<Fn&, Ui&>
auto Response::context_menu(Fn&& body) const -> std::optional<InnerResponse<void>> {
    if (!latest() || id_ == 0) {
        return std::nullopt;
    }
    const detail::Region<ImGui::EndPopup> scope(ImGui::BeginPopupContextItem());
    if (!scope.visible()) {
        return std::nullopt;
    }
    auto& style = ImGui::GetStyle();
    detail::StyleScope local(style, detail::style_from_native(style));
    Ui contents(owner_, local);
    std::invoke(body, contents);
    return InnerResponse<void>{Ui::read_window()};
}

} // namespace response
} // namespace nv::egui
