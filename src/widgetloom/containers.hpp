#pragma once

#include <functional>
#include <optional>
#include <type_traits>

#include "widgetloom/ui.hpp"

namespace nv::egui::containers {

class Window {
  public:
    [[nodiscard]] static Window new_(const char* title) noexcept { return Window(title); }

    Window& open(bool* open) noexcept {
        open_ = open;
        return *this;
    }

    Window& imgui_flags(imgui_fork::ImGuiWindowFlags flags) noexcept {
        flags_ = flags;
        return *this;
    }

    template <Container Fn>
    auto show(NativeContext& ctx, Fn&& body) const
        -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        if (open_ != nullptr && !*open_) {
            return std::nullopt;
        }
        const auto scope = Ui::begin_window(ctx, title_, open_, flags_);
        return Ui::show_window_region(scope, body);
    }

    template <Container Fn>
    auto show(Context& ctx, Fn&& body) const -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        if (open_ != nullptr && !*open_) {
            return std::nullopt;
        }
        ctx.begin_frame();
        const auto scope = Ui::begin_window(ctx.native(), title_, open_, flags_);
        return Ui::show_window_region(scope, body, &ctx);
    }

  private:
    explicit Window(const char* title) noexcept : title_(title) {}

    const char* title_;
    bool* open_ = nullptr;
    imgui_fork::ImGuiWindowFlags flags_ = 0;
};

class ScrollArea {
  public:
    [[nodiscard]] static ScrollArea vertical() noexcept { return ScrollArea(); }

    ScrollArea& id_salt(const char* id) noexcept {
        id_ = id;
        return *this;
    }

    ScrollArea& imgui_options(ImguiChildOptions options) noexcept {
        options_ = options;
        return *this;
    }

    ScrollArea& vertical_scroll_offset(float offset) noexcept {
        vertical_offset_ = offset;
        return *this;
    }

    template <Container Fn>
    auto show(Ui& ui, Fn&& body) const -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        if (vertical_offset_) {
            imgui_fork::ImGui::SetNextWindowScroll({-1, *vertical_offset_});
        }
        const auto scope = ui.begin_child(id_, options_);
        return Ui::show_window_region(scope, body, ui.context(), &ui.style());
    }

  private:
    ScrollArea() = default;

    const char* id_ = "##scroll_area";
    ImguiChildOptions options_{};
    std::optional<float> vertical_offset_;
};

class ListBox {
  public:
    [[nodiscard]] static ListBox new_(const char* label) noexcept { return ListBox(label); }

    ListBox& size(Vec2 size) noexcept {
        size_ = size;
        return *this;
    }

    template <Container Fn>
    auto show(Ui& ui, Fn&& body) const -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        auto result = [&] {
            const auto scope = ui.begin_list_box(label_, size_);
            return Ui::show_window_region(scope, body, ui.context(), &ui.style());
        }();
        if (result)
            result->response = ui.read_item({}, false, Sense::hover());
        return result;
    }

  private:
    explicit ListBox(const char* label) noexcept : label_(label) {}

    const char* label_;
    Vec2 size_{};
};

class CollapsingHeader {
  public:
    [[nodiscard]] static CollapsingHeader new_(const char* text) noexcept {
        return CollapsingHeader(text);
    }

    CollapsingHeader& default_open(bool open) noexcept {
        flags_ = open ? imgui_fork::ImGuiTreeNodeFlags_DefaultOpen : 0;
        return *this;
    }

    template <Container Fn>
    auto show(Ui& ui, Fn&& body) const -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        return ui.show_collapsing(text_, body, flags_);
    }

  private:
    explicit CollapsingHeader(const char* text) noexcept : text_(text) {}

    const char* text_;
    imgui_fork::ImGuiTreeNodeFlags flags_ = 0;
};

// The backend enters one cell at a time. A cell Ui is valid only in its callback.
class GridCells {
  public:
    [[nodiscard]] int column_count() const noexcept { return count_; }
    void imgui_setup_column(const char* label, imgui_fork::ImGuiTableColumnFlags flags = 0,
                            float initial_width = 0.0f) const noexcept;
    void imgui_headers() const noexcept;
    void row() const noexcept;
    void imgui_row(imgui_fork::ImGuiTableRowFlags flags,
                   float minimum_height = 0.0f) const noexcept;

    template <Container Fn>
    void column(int index, Fn&& body) const noexcept(std::is_nothrow_invocable_v<Fn&, Ui&>) {
        if (enter_column(index)) {
            detail::StyleScope local(ImGui::GetStyle(), parent_.style());
            Ui ui(parent_.context(), local);
            const auto row_id = ui.enter_id(ImGui::TableGetRowIndex());
            const auto column_id = ui.enter_id(index);
            std::invoke(body, ui);
        }
    }

  private:
    friend class Grid;
    GridCells(int count, const Ui& parent) noexcept;
    [[nodiscard]] bool enter_column(int index) const noexcept;
    void check_table() const noexcept;

    imgui_fork::ImGuiID table_id_;
    const Ui& parent_;
    int count_;
};

class Grid {
  public:
    [[nodiscard]] static Grid new_(const char* id) noexcept { return Grid(id); }

    Grid& num_columns(int count) noexcept {
        count_ = count;
        return *this;
    }

    Grid& imgui_options(ImguiGridOptions options) noexcept {
        options_ = options;
        return *this;
    }

    template <Container<GridCells> Fn>
    auto show(Ui& ui, Fn&& body) const
        -> std::optional<InnerResponse<ContainerResult<Fn, GridCells>>> {
        std::optional<InnerResponse<ContainerResult<Fn, GridCells>>> result;
        const auto group = ui.vertical([this, &body, &result](Ui& region) {
            auto options = options_;
            if (region.style().visuals.striped) {
                options.flags |= imgui_fork::ImGuiTableFlags_RowBg;
            }
            const auto scope = region.begin_table(id_, count_, options);
            if (scope.visible()) {
                GridCells cells(count_, region);
                result.emplace(detail::respond(
                    [&body, &cells]() -> decltype(auto) { return std::invoke(body, cells); },
                    [] { return Response{}; }));
            }
        });
        if (result) {
            result->response = group.response;
        }
        return result;
    }

  private:
    explicit Grid(const char* id) noexcept : id_(id) {}

    const char* id_;
    int count_ = 1;
    ImguiGridOptions options_{};
};

class Popup {
  public:
    [[nodiscard]] static Popup new_(const char* id) noexcept { return Popup(id); }
    [[nodiscard]] static Popup from_toggle_button_response(const Response& response) noexcept {
        return Popup(response);
    }
    [[nodiscard]] static Popup menu(const Response& response) noexcept {
        return from_toggle_button_response(response);
    }

    void imgui_open(Ui& parent) const noexcept {
        parent.check_frame();
        if (id_)
            ImGui::OpenPopup(id_);
    }

    static void imgui_close(Ui& popup) noexcept { close(popup); }

    static void close(Ui& popup) noexcept {
        popup.check_frame();
        ImGui::CloseCurrentPopup();
    }

    Popup& imgui_flags(imgui_fork::ImGuiWindowFlags flags) noexcept {
        flags_ = flags;
        return *this;
    }

    Popup& width(float width) noexcept {
        width_ = width;
        return *this;
    }

    template <Container Fn>
    auto show(Ui& parent, Fn&& body) const -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        const auto scope = id_ ? parent.begin_popup(id_, flags_, width_)
                               : parent.begin_popup(anchor_, flags_, width_);
        return Ui::show_window_region(scope, body, parent.context(), &parent.style());
    }

  private:
    explicit Popup(const char* id) noexcept : id_(id) {}
    explicit Popup(const Response& anchor) noexcept : anchor_(anchor) {}

    const char* id_ = nullptr;
    Response anchor_{};
    float width_ = 0;
    imgui_fork::ImGuiWindowFlags flags_ = 0;
};

class Modal {
  public:
    [[nodiscard]] static Modal new_(const char* title) noexcept { return Modal(title); }

    void imgui_open(Ui& parent) const noexcept { Popup::new_(title_).imgui_open(parent); }

    Modal& imgui_open_state(bool* open) noexcept {
        open_ = open;
        return *this;
    }

    Modal& imgui_flags(imgui_fork::ImGuiWindowFlags flags) noexcept {
        flags_ = flags;
        return *this;
    }

    template <Container Fn>
    auto show(Ui& parent, Fn&& body) const -> std::optional<InnerResponse<ContainerResult<Fn>>> {
        const auto scope = parent.begin_modal(title_, open_, flags_);
        return Ui::show_window_region(scope, body, parent.context(), &parent.style());
    }

  private:
    explicit Modal(const char* title) noexcept : title_(title) {}

    const char* title_;
    bool* open_ = nullptr;
    imgui_fork::ImGuiWindowFlags flags_ = 0;
};

class ComboBox {
  public:
    [[nodiscard]] static ComboBox from_label(const char* label) noexcept { return ComboBox(label); }

    ComboBox& selected_text(const char* text) noexcept {
        preview_ = text;
        return *this;
    }

    ComboBox& width(float width) noexcept {
        width_ = width;
        return *this;
    }

    ComboBox& imgui_flags(imgui_fork::ImGuiComboFlags flags) noexcept {
        flags_ = flags;
        return *this;
    }

    template <Container Fn>
    auto show_ui(Ui& ui, Fn&& body) const
        -> InnerResponse<std::conditional_t<std::is_void_v<ContainerResult<Fn>>, bool,
                                            std::optional<ContainerResult<Fn>>>> {
        using Inner = std::conditional_t<std::is_void_v<ContainerResult<Fn>>, bool,
                                         std::optional<ContainerResult<Fn>>>;
        return detail::respond(
            [this, &ui, &body]() -> Inner {
                const auto scope = ui.begin_combo(label_, preview_, flags_, width_);
                if (!scope.visible()) {
                    return {};
                }
                detail::StyleScope local(ImGui::GetStyle(), ui.style());
                Ui contents(ui.context(), local);
                if constexpr (std::is_void_v<ContainerResult<Fn>>) {
                    std::invoke(body, contents);
                    return true;
                } else {
                    return std::invoke(body, contents);
                }
            },
            [&ui] { return ui.read_item(); });
    }

    template <NamedEnum E> [[nodiscard]] Response show_enum(Ui& ui, E& value) const noexcept {
        constexpr auto& names = EnumNames<E>::names;
        auto index = static_cast<std::size_t>(std::to_underlying(value));
        const auto response = show_index(ui, names, index);
        if (response.changed()) {
            value = static_cast<E>(index);
        }
        return response;
    }

    [[nodiscard]] Response show_index(Ui& ui, std::span<const char* const> labels,
                                      std::size_t& index) const noexcept {
        const auto [response, next] = ui.draw_combo(label_, labels, index, flags_, width_);
        index = next;
        return response;
    }

    // Every click toggles one caller-owned selection and leaves the popup open.
    [[nodiscard]] Response show_multi(Ui& ui, std::span<SelectionItem> items) const noexcept {
        return ui.draw_multi_combo(label_, items, flags_, width_);
    }

  private:
    explicit ComboBox(const char* label) noexcept : label_(label) {}

    const char* label_;
    const char* preview_ = "";
    float width_ = 0.0F;
    imgui_fork::ImGuiComboFlags flags_ = 0;
};

} // namespace nv::egui::containers

namespace nv::egui {

using containers::CollapsingHeader;
using containers::ComboBox;
using containers::Grid;
using containers::ListBox;
using containers::Modal;
using containers::Popup;
using containers::ScrollArea;
using containers::Window;

template <Container<containers::GridCells> Fn>
auto Ui::columns(int count, Fn&& body) const
    -> std::optional<InnerResponse<ContainerResult<Fn, containers::GridCells>>> {
    auto ui = *this;
    return Grid::new_("##columns")
        .num_columns(count)
        .imgui_options({.flags = imgui_fork::ImGuiTableFlags_SizingStretchSame})
        .show(ui, [&body](containers::GridCells& columns) -> decltype(auto) {
            columns.row();
            return std::invoke(body, columns);
        });
}

} // namespace nv::egui
