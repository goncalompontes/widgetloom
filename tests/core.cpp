#include "widgetloom/widgetloom.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <type_traits>

#include "imgui_internal.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                   \
            std::abort();                                                                          \
        }                                                                                          \
    } while (false)

namespace {

enum class Mode { manual, automatic, count };
enum class WrongCount { first, second, count };
enum class Unnamed { first, count };
enum class NoCount { first };
enum class RuntimeNames { first, count };

} // namespace

template <> struct nv::egui::EnumNames<Mode> {
    static constexpr std::array<const char*, 2> names{"Manual", "Automatic"};
};

template <> struct nv::egui::EnumNames<WrongCount> {
    static constexpr std::array<const char*, 1> names{"First"};
};

template <> struct nv::egui::EnumNames<NoCount> {
    [[maybe_unused]] static constexpr std::array<const char*, 1> names{"First"};
};

template <> struct nv::egui::EnumNames<RuntimeNames> {
    static inline std::array<const char*, 1> names{"First"};
};

namespace {

namespace native = nv::imgui_fork;
namespace ui = nv::egui;
using ui::Ui;

struct CustomWidget {
    ui::Response draw(Ui& view) const noexcept { return view.button("Custom widget"); }
};

struct WrongWidget {
    int draw(Ui&) const noexcept { return 0; }
};

struct Both {
    ui::Response draw(Ui& view) const noexcept { return view.button("Widget"); }
    void operator()(Ui&) const noexcept {}
};

template <typename Bad> consteval bool reject_invalid_calls() {
    static_assert(!requires(Bad& value) { ui::Slider::new_(value, 0, 10); });
    static_assert(!requires(Bad& value) { ui::DragValue::new_(value); });
    static_assert(!requires(Ui& ui, Bad& value) {
        ui::ComboBox::from_label("invalid").show_enum(ui, value);
    });
    static_assert(!requires(Ui& ui, Bad& value) { ui.add(value); });
    static_assert(!requires(Ui& ui, Bad& value) { ui.horizontal(value); });
    static_assert(!requires(Ui& ui, Bad& value) { ui.columns(2, value); });
    static_assert(!requires(Ui& view, Bad& value) { view.add_enabled(true, value); });
    static_assert(!requires(Ui& view, Bad& value) { view.radio_value(value, "wrong", "Radio"); });
    return true;
}

static_assert(reject_invalid_calls<std::string_view>());
static_assert(reject_invalid_calls<bool>());
static_assert(std::same_as<ui::Ui, ui::ui::Ui> &&
              std::same_as<ui::Response, ui::response::Response>);
static_assert(std::same_as<ui::ComboBox, ui::widgets::ComboBox>);
static_assert(ui::Widget<CustomWidget> && ui::widgets::Widget<ui::Label> &&
              ui::Widget<decltype(ui::Slider::new_(std::declval<float&>(), {0, 1}))> &&
              ui::Widget<decltype(ui::DragValue::new_(std::declval<long&>()))>);
static_assert(!ui::Widget<WrongWidget> && !ui::Widget<ui::containers::GridCells>);
static_assert(ui::Container<decltype([](Ui&) {})>);
static_assert(
    ui::Container<decltype([](ui::containers::GridCells&) {}), ui::containers::GridCells>);
static_assert(!ui::Container<CustomWidget> && !ui::Container<Both>);
static_assert(ui::NamedEnum<Mode> && !ui::NamedEnum<WrongCount> && !ui::NamedEnum<Unnamed> &&
              !ui::NamedEnum<NoCount> && !ui::NamedEnum<RuntimeNames>);
static_assert(!ui::SliderScalar<const int> && !ui::SliderScalar<long double>);
static_assert(!ui::DragScalar<int*> && !ui::DragScalar<volatile int>);
static_assert(std::is_trivially_copyable_v<Ui>);
static_assert(!std::is_copy_constructible_v<ui::detail::StyleVarScope> &&
              !std::is_move_constructible_v<ui::detail::StyleVarScope>);

struct Allocations {
    native::ImGuiMemAllocFunc allocate = nullptr;
    native::ImGuiMemFreeFunc free = nullptr;
    void* user = nullptr;
    int live = 0;
};

void* count_allocate(std::size_t size, void* user) noexcept {
    auto& tracker = *static_cast<Allocations*>(user);
    void* memory = tracker.allocate(size, tracker.user);
    tracker.live += memory != nullptr;
    return memory;
}

void count_free(void* memory, void* user) noexcept {
    auto& tracker = *static_cast<Allocations*>(user);
    tracker.live -= memory != nullptr;
    tracker.free(memory, tracker.user);
}

class Context {
  public:
    Context() {
        native::ImGui::GetAllocatorFunctions(&allocations_.allocate, &allocations_.free,
                                             &allocations_.user);
        native::ImGui::SetAllocatorFunctions(count_allocate, count_free, &allocations_);
        context_ = native::ImGui::CreateContext();
        auto& io = native::ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {800.0F, 600.0F};
        io.DeltaTime = 1.0F / 60.0F;
        unsigned char* pixels = nullptr;
        int width = 0;
        int height = 0;
        io.Fonts->GetTexDataAsAlpha8(&pixels, &width, &height);
        CHECK(pixels != nullptr && width > 0 && height > 0);
    }

    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    ~Context() {
        native::ImGui::DestroyContext(context_);
        CHECK(native::ImGui::GetCurrentContext() == nullptr);
        CHECK(allocations_.live == 0);
        native::ImGui::SetAllocatorFunctions(allocations_.allocate, allocations_.free,
                                             allocations_.user);
    }

  private:
    Allocations allocations_;
    native::ImGuiContext* context_;
};

class Frame {
  public:
    Frame() { native::ImGui::NewFrame(); }
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;
    ~Frame() {
        native::ImGui::Render();
        const auto* context = native::ImGui::GetCurrentContext();
        CHECK(!context->WithinFrameScope);
        CHECK(context->CurrentWindowStack.empty());
    }
};

template <ui::Container Fn> void draw_panel(Fn&& draw) {
    native::ImGui::SetNextWindowPos({48.0F, 48.0F}, native::ImGuiCond_Always);
    native::ImGui::SetNextWindowSize({500.0F, 440.0F}, native::ImGuiCond_Always);
    constexpr auto kFlags = native::ImGuiWindowFlags_NoSavedSettings |
                            native::ImGuiWindowFlags_NoMove | native::ImGuiWindowFlags_NoResize;
    (void)ui::Window::new_("Fixture").imgui_flags(kFlags).show(*native::ImGui::GetCurrentContext(),
                                                               draw);
}

auto read_stacks() {
    const auto& context = *native::ImGui::GetCurrentContext();
    const auto& window = *context.CurrentWindow;
    return std::array{context.CurrentWindowStack.Size,
                      context.TablesTempDataStacked,
                      context.GroupStack.Size,
                      context.StyleVarStack.Size,
                      context.ColorStack.Size,
                      context.ItemFlagsStack.Size,
                      context.BeginPopupStack.Size,
                      context.FocusScopeStack.Size,
                      int(context.DisabledStackSize),
                      context.MultiSelectTempDataStacked,
                      window.IDStack.Size,
                      window.DC.TextWrapPosStack.Size,
                      window.DC.TreeDepth,
                      window.DC.LayoutType};
}

struct Unwind {};

void throw_from_child(Ui& child) {
    (void)ui::Grid::new_("nested").num_columns(2).show(child, [](ui::containers::GridCells& table) {
        table.row();
        table.column(0, [](Ui& cell) {
            (void)cell.add_enabled_ui(false, [](Ui& disabled) {
                disabled.imgui_text_wrap([](Ui& wrapped) {
                    (void)wrapped.push_id(3, [](Ui& named) {
                        const auto color =
                            named.imgui_push_style_color(native::ImGuiCol_Text, {1, 0, 0, 1});
                        (void)named.label("Nested");
                        throw Unwind{};
                    });
                });
            });
        });
    });
}

void check_layout(Ui& panel) {
    ui::Rect left, stacked, right, below;
    const auto layout = panel.horizontal([&left, &stacked, &right](Ui& row) {
        (void)row.vertical([&left, &stacked](Ui& column) {
            left = column.button("Left").rect;
            stacked = column.button("Below left").rect;
        });
        (void)row.group([&right](Ui& group) { right = group.button("Right").rect; });
        return 42;
    });
    CHECK(layout.inner == 42 && layout.response.rect.max.x >= right.max.x);
    below = panel.button("After row").rect;
    CHECK(left.min.x == stacked.min.x && left.max.y < stacked.min.y);
    CHECK(right.min.x > stacked.max.x && right.min.y == left.min.y);
    CHECK(below.min.x == left.min.x && below.min.y > stacked.max.y);

    (void)panel.columns(2, [](ui::containers::GridCells& columns) {
        CHECK(columns.column_count() == 2);
        float left_x = 0;
        columns.column(0, [&left_x](Ui& cell) {
            left_x = cell.imgui_cursor_pos().x;
            CHECK(cell.available_width() > 0);
            (void)cell.label("Left");
        });
        columns.column(1, [&left_x](Ui& cell) {
            CHECK(cell.imgui_cursor_pos().x > left_x);
            (void)cell.label("Right");
        });
    });
    const float pos = panel.imgui_cursor_pos().x;
    (void)panel.indent("indent", [pos](Ui& indented) {
        CHECK(indented.imgui_cursor_pos().x > pos);
        (void)indented.label("Indented");
    });
    CHECK(panel.imgui_cursor_pos().x == pos);
    (void)panel.spacing();
    (void)panel.separator();

    const float scale = native::ImGui::GetWindowFontScale();
    const auto heading = panel.heading("Large").rect;
    const auto small = panel.small("Small").rect;
    CHECK(heading.max.y - heading.min.y > small.max.y - small.min.y);
    CHECK(native::ImGui::GetWindowFontScale() == scale);
    (void)panel.colored_label(ui::Color32::from_rgb(0, 255, 0), "Color");
    (void)panel.imgui_wrapped_label("Wrap a plain %s label");
    (void)panel.label(std::string_view("bounded text", 7));
}

void check_unwind(Ui& panel) {
    const auto stacks = read_stacks();
    const float original_spacing = native::ImGui::GetStyle().ItemSpacing.x;
    auto style = panel.style();
    style.spacing.item_spacing = {30, 8};
    const auto scoped = panel.scope(style, [](Ui& row) {
        CHECK(native::ImGui::GetStyle().ItemSpacing.x == 30);
        return row.label("Scoped");
    });
    CHECK(scoped.inner.rect.max.x > scoped.inner.rect.min.x);
    CHECK(scoped.response.rect.max.x >= scoped.inner.rect.max.x);
    CHECK(read_stacks() == stacks && native::ImGui::GetStyle().ItemSpacing.x == original_spacing);
    (void)panel.add_enabled_ui(false, [](Ui&) {
        CHECK((native::ImGui::GetCurrentContext()->CurrentItemFlags &
               native::ImGuiItemFlags_Disabled) != 0);
        return;
    });
    CHECK(read_stacks() == stacks);

    bool caught = false;
    try {
        (void)panel.group([](Ui& group) {
            (void)group.push_id("scope", [](Ui& named) {
                const auto style = named.imgui_push_style_var(native::ImGuiStyleVar_Alpha, 0.75F);
                (void)named.horizontal([](Ui& row) {
                    (void)ui::ScrollArea::vertical()
                        .id_salt("child")
                        .imgui_options({.size = {140, 80}})
                        .show(row, throw_from_child);
                });
            });
        });
    } catch (const Unwind&) {
        caught = true;
    }
    CHECK(caught && read_stacks() == stacks);
    CHECK(native::ImGui::GetStyle().Alpha == 1.0F);

    try {
        (void)ui::CollapsingHeader::new_("Tree").default_open(true).show(
            panel, [](Ui&) { throw Unwind{}; });
        CHECK(false);
    } catch (const Unwind&) {
        CHECK(read_stacks() == stacks);
    }
}

void check_optional_regions(Ui& panel) {
    const auto stacks = read_stacks();
    CHECK(!ui::Popup::new_("closed").show(panel, [](Ui&) { CHECK(false); }));
    const auto combo =
        ui::ComboBox::from_label("Closed combo").selected_text("Preview").show_ui(panel, [](Ui&) {
            CHECK(false);
            return 10;
        });
    CHECK(!combo.inner && combo.response.rect.max.x > combo.response.rect.min.x);
    CHECK(!ui::Grid::new_("invalid").num_columns(0).show(
        panel, [](ui::containers::GridCells&) { CHECK(false); }));
    auto& io = native::ImGui::GetIO();
    io.ConfigDebugBeginReturnValueOnce = true;
    CHECK(!ui::ScrollArea::vertical()
               .id_salt("clipped")
               .imgui_options({.size = {100, 40}})
               .show(panel, [](Ui&) { CHECK(false); }));
    io.ConfigDebugBeginReturnValueOnce = false;
    CHECK(read_stacks() == stacks);

    const auto popup = ui::Popup::new_("Popup");
    popup.imgui_open(panel);
    CHECK(popup.show(panel, [](Ui& contents) {
        (void)contents.label("Contents");
        ui::Popup::imgui_close(contents);
    }));
    CHECK(read_stacks() == stacks);
    const auto modal = ui::Modal::new_("Modal");
    modal.imgui_open(panel);
    try {
        (void)modal.show(panel, [](Ui& contents) {
            ui::Popup::imgui_close(contents);
            throw Unwind{};
        });
        CHECK(false);
    } catch (const Unwind&) {
        CHECK(read_stacks() == stacks);
    }
}

void check_windows() {
    auto& ctx = *native::ImGui::GetCurrentContext();
    {
        const Frame frame;
        native::ImGui::SetNextWindowSize({200, 100});
        CHECK(ui::Window::new_("Collapsed").show(ctx, [](Ui&) {}));
    }
    const Frame frame;
    const auto stacks = read_stacks();
    native::ImGui::SetNextWindowCollapsed(true, native::ImGuiCond_Always);
    CHECK(!ui::Window::new_("Collapsed").show(ctx, [](Ui&) { CHECK(false); }));
    bool closed = false;
    CHECK(!ui::Window::new_("Closed").open(&closed).show(ctx, [](Ui&) { CHECK(false); }));
    try {
        (void)ui::Window::new_("Unwinding").show(ctx, [](Ui&) { throw Unwind{}; });
        CHECK(false);
    } catch (const Unwind&) {
        CHECK(read_stacks() == stacks);
    }
}

struct Model {
    bool checked = false;
    float brightness = 0;
    long speed = 0;
    Mode mode = Mode::manual;
    std::array<char, 16> name{};
    std::array<ui::ImguiSelectionItem, 3> choices{{{"First"}, {"Second"}, {"Third"}}};
};

struct Widgets {
    ui::Response button;
    ui::Response checkbox;
    ui::Response slider;
    ui::Response drag;
    ui::Response combo;
    ui::Response input;
    ui::Response multi;
};

Widgets draw_widgets(Model& model) {
    const Frame frame;
    Widgets widgets;
    draw_panel([&model, &widgets](Ui& panel) {
        widgets.button = panel.button("Action");
        widgets.checkbox = panel.checkbox(model.checked, "Enabled");
        widgets.slider =
            panel.add(ui::Slider::new_(model.brightness, 0, 1).text("Brightness").suffix("%"));
        widgets.drag = panel.add(ui::DragValue::new_(model.speed)
                                     .imgui_label("Speed")
                                     .range({-20, 20})
                                     .speed(1.0F)
                                     .prefix("~"));
        widgets.combo = ui::ComboBox::from_label("Mode").show_enum(panel, model.mode);
        widgets.input = panel.add(ui::TextEdit::singleline(model.name)
                                      .imgui_label("Name")
                                      .imgui_flags(native::ImGuiInputTextFlags_EnterReturnsTrue));
        widgets.multi = panel.imgui_multi_select("Choices", model.choices);
        (void)panel.small_button("Small action");
        (void)panel.radio(false, "Radio");
        (void)panel.selectable_label(false, "Selectable");
        (void)panel.add(CustomWidget{});
    });
    return widgets;
}

void move_to(ui::Rect rect, float fraction = 0.5F) {
    native::ImGui::GetIO().AddMousePosEvent(rect.min.x + (rect.max.x - rect.min.x) * fraction,
                                            (rect.min.y + rect.max.y) * 0.5F);
}

Widgets set_mouse(Model& model, bool down) {
    native::ImGui::GetIO().AddMouseButtonEvent(0, down);
    return draw_widgets(model);
}

void check_button_and_checkbox(Model& model, const Widgets& widgets) {
    move_to(widgets.button.rect);
    const auto pressed = set_mouse(model, true).button;
    CHECK(pressed.hovered());
    CHECK(pressed.imgui_active());
    CHECK(pressed.has_focus());
    CHECK(!pressed.clicked());
    const auto clicked = set_mouse(model, false).button;
    CHECK(clicked.clicked() && clicked.hovered() && !clicked.changed());

    move_to(widgets.checkbox.rect);
    (void)set_mouse(model, true);
    const auto toggled = set_mouse(model, false).checkbox;
    CHECK(toggled.clicked() && toggled.changed() && toggled.imgui_edited() && model.checked);
    CHECK(clicked.clicked());
}

void check_numeric(Model& model, const Widgets& widgets) {
    move_to(widgets.slider.rect, 0.6F);
    const auto adjusted = set_mouse(model, true).slider;
    CHECK(adjusted.clicked() && adjusted.imgui_active() && adjusted.changed() &&
          adjusted.imgui_edited());
    CHECK(model.brightness > 0.0F && model.brightness <= 1.0F);
    (void)set_mouse(model, false);

    move_to(widgets.drag.rect, 0.2F);
    CHECK(set_mouse(model, true).drag.imgui_active());
    move_to(widgets.drag.rect, 0.4F);
    const auto dragged = draw_widgets(model).drag;
    CHECK(dragged.changed() && dragged.imgui_edited() && model.speed == 20);
    (void)set_mouse(model, false);
}

float read_text_row_height() {
    return native::ImGui::GetIO().Fonts->Fonts[0]->FontSize +
           native::ImGui::GetStyle().ItemSpacing.y;
}

void check_combo(Model& model, const Widgets& widgets) {
    move_to(widgets.combo.rect, 0.2F);
    (void)set_mouse(model, true);
    const auto opened = set_mouse(model, false).combo;
    CHECK(!opened.changed() && model.mode == Mode::manual);
    (void)draw_widgets(model);

    const auto& popups = native::ImGui::GetCurrentContext()->OpenPopupStack;
    CHECK(popups.Size == 1 && popups.back().Window != nullptr);
    const auto start = popups.back().Window->DC.CursorStartPos;
    native::ImGui::GetIO().AddMousePosEvent(start.x + 8.0F,
                                            start.y + 1.5F * read_text_row_height());
    (void)draw_widgets(model);
    (void)set_mouse(model, true);
    const auto picked = set_mouse(model, false).combo;
    CHECK(picked.changed() && picked.imgui_edited() && model.mode == Mode::automatic);
    CHECK(picked.rect.min.y == opened.rect.min.y);
}

void check_text(Model& model, const Widgets& widgets) {
    move_to(widgets.input.rect, 0.25F);
    (void)set_mouse(model, true);
    (void)set_mouse(model, false);
    native::ImGui::GetIO().AddInputCharacter('x');
    const auto typed = draw_widgets(model).input;
    CHECK(typed.changed() && typed.imgui_edited() && typed.imgui_active() && model.name[0] == 'x');
    native::ImGui::GetIO().AddKeyEvent(native::ImGuiKey_Enter, true);
    const auto submitted = draw_widgets(model).input;
    CHECK(submitted.clicked() && !submitted.changed());
    native::ImGui::GetIO().AddKeyEvent(native::ImGuiKey_Enter, false);
}

void check_renamed_controls() {
    Mode radio = Mode::manual;
    Mode selectable = Mode::manual;
    std::array<char, 32> text{};
    ui::Response radio_result, selectable_result, multiline, disabled;
    const auto draw = [&radio, &selectable, &text, &radio_result, &selectable_result, &multiline,
                       &disabled] {
        const Frame frame;
        draw_panel([&radio, &selectable, &text, &radio_result, &selectable_result, &multiline,
                    &disabled](Ui& ui) {
            radio_result = ui.radio_value(radio, Mode::automatic, "Automatic radio");
            selectable_result = ui.selectable_value(selectable, Mode::automatic, "Automatic row");
            multiline = ui.text_edit_multiline(text);
            disabled = ui.add_enabled(false, ui::Button::new_("Inactive"));
        });
    };
    const auto send_mouse = [&draw](bool pressed) {
        native::ImGui::GetIO().AddMouseButtonEvent(0, pressed);
        draw();
    };

    draw();
    draw();
    move_to(radio_result.rect);
    send_mouse(true);
    send_mouse(false);
    CHECK(radio_result.clicked() && radio_result.changed() && radio == Mode::automatic);
    send_mouse(true);
    send_mouse(false);
    CHECK(radio_result.clicked() && !radio_result.changed());

    move_to(selectable_result.rect);
    send_mouse(true);
    send_mouse(false);
    CHECK(selectable_result.clicked() && selectable_result.changed() &&
          selectable == Mode::automatic);

    move_to(multiline.rect, 0.25F);
    send_mouse(true);
    send_mouse(false);
    native::ImGui::GetIO().AddInputCharacter('m');
    draw();
    CHECK(multiline.changed() && text[0] == 'm');

    move_to(disabled.rect);
    send_mouse(true);
    send_mouse(false);
    CHECK(!disabled.clicked() && !disabled.imgui_active());
}

void check_multi_select(Model& model, const Widgets& widgets) {
    const auto bounds = widgets.multi.rect;
    const float first_y = bounds.min.y + native::ImGui::GetIO().Fonts->Fonts[0]->FontSize * 0.5F;
    const float row_height = read_text_row_height();
    auto& io = native::ImGui::GetIO();
    io.AddMousePosEvent(bounds.min.x + 20.0F, first_y);
    const auto first_press = set_mouse(model, true).multi;
    const auto first_release = set_mouse(model, false).multi;
    CHECK(first_press.changed() || first_release.changed());
    CHECK(model.choices[0].selected && !model.choices[1].selected && !model.choices[2].selected);
    CHECK(!set_mouse(model, true).multi.changed());
    CHECK(!set_mouse(model, false).multi.changed());

    io.AddKeyEvent(native::ImGuiMod_Shift, true);
    io.AddMousePosEvent(bounds.min.x + 20.0F, first_y + 2.0F * row_height);
    (void)draw_widgets(model);
    (void)draw_widgets(model);
    const auto shift_press = set_mouse(model, true).multi;
    const auto shift_release = set_mouse(model, false).multi;
    CHECK(shift_press.changed() || shift_release.changed());
    CHECK(model.choices[0].selected && model.choices[1].selected && model.choices[2].selected);
    io.AddKeyEvent(native::ImGuiMod_Shift, false);
}

} // namespace

int main() {
    {
        const Context context;
        {
            const Frame frame;
            draw_panel(check_unwind);
        }
        {
            const Frame frame;
            draw_panel(check_layout);
            (void)ui::Window::new_("Regions").show(*native::ImGui::GetCurrentContext(),
                                                   check_optional_regions);
        }
        check_windows();
    }

    {
        const Context context;
        check_renamed_controls();
    }

    const Context context;
    Model model;
    // Let the initial focus request settle before sending the first mouse click.
    (void)draw_widgets(model);
    const auto widgets = draw_widgets(model);
    check_button_and_checkbox(model, widgets);
    check_numeric(model, widgets);
    check_combo(model, widgets);
    check_text(model, widgets);
    check_multi_select(model, widgets);
}
