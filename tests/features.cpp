#include "widgetloom/widgetloom.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <memory>

#include "imgui_internal.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                   \
            std::abort();                                                                          \
        }                                                                                          \
    } while (false)

namespace {

namespace ui = nv::egui;
namespace native = nv::imgui_fork;
using native::ImU32;

class Fixture {
  public:
    Fixture() {
        native::ImGui::GetIO().IniFilename = nullptr;
        native::ImGui::GetIO().DisplaySize = {640, 480};
        unsigned char* pixels = nullptr;
        int width = 0;
        int height = 0;
        native::ImGui::GetIO().Fonts->GetTexDataAsAlpha8(&pixels, &width, &height);
    }

    void begin() {
        native::ImGui::NewFrame();
        ctx.begin_frame();
    }
    void end() { native::ImGui::Render(); }

  private:
    std::unique_ptr<native::ImGuiContext, decltype(&native::ImGui::DestroyContext)> native_{
        native::ImGui::CreateContext(), &native::ImGui::DestroyContext};

  public:
    ui::Context ctx{*native_};
};

template <typename T> consteval bool reject_bad_editor() {
    static_assert(!requires(ui::Context& ctx, T editor) { ctx.data_mut<int>("bad", editor); });
    return true;
}

static_assert(reject_bad_editor<int>());
static_assert(reject_bad_editor<decltype([](int&) {})>());

void check_typed_state() {
    Fixture fixture;
    fixture.begin();
    auto& ctx = fixture.ctx;

    CHECK(ctx.data_mut<int>("number", [](int& value) noexcept { value = 19; }));
    CHECK(ctx.data_mut<float>("number", [](float&) noexcept {}).error() ==
          ui::StateError::type_mismatch);
    CHECK(ctx.data_mut<int>(
                 "number", [](int&) noexcept {}, ui::StateLifetime::frame)
              .error() == ui::StateError::lifetime_mismatch);
    CHECK(ctx.data_mut<bool>(
        "temporary", [](bool& value) noexcept { value = true; }, ui::StateLifetime::frame));
    CHECK(ctx.data_mut<std::unique_ptr<int>>("owned", [](auto& value) noexcept { value.reset(); }));

    fixture.end();
    fixture.begin();
    CHECK(ctx.data_mut<int>("number", [](int& value) noexcept { CHECK(value == 19); }));
    CHECK(ctx.data_mut<bool>(
        "temporary", [](bool& value) noexcept { CHECK(!value); }, ui::StateLifetime::frame));
    CHECK(ctx.data_mut<int>("number", [&ctx](int&) noexcept {
        CHECK(ctx.erase_data("number").error() == ui::StateError::busy);
    }));
    CHECK(ctx.erase_data("number") == true);
    CHECK(ctx.data_mut<float>("number", [](float& value) noexcept { CHECK(value == 0); }));
    fixture.end();
}


struct Unwind {};

void check_style_scopes() {
    Fixture fixture;
    fixture.ctx.set_theme(ui::ThemePreference::dark);
    fixture.ctx.style_mut(
        [](ui::Style& style) { style.spacing.window_margin = ui::Margin::same(11); });
    fixture.ctx.style_mut_of(ui::Theme::light, [](ui::Style& style) {
        style.spacing.window_margin = ui::Margin::same(13);
    });
    CHECK(native::ImGui::GetStyle().WindowPadding.x == 11);
    fixture.ctx.set_theme(ui::Theme::light);
    CHECK(fixture.ctx.theme() == ui::Theme::light);
    CHECK(native::ImGui::GetStyle().WindowPadding.x == 13);
    CHECK(fixture.ctx.style_of(ui::Theme::dark).visuals.window_fill !=
          fixture.ctx.style().visuals.window_fill);
    fixture.ctx.set_theme(ui::Theme::dark);
    CHECK(native::ImGui::GetStyle().WindowPadding.x == 11);
    const auto red = ui::Color32::red;

    fixture.begin();
    native::ImGui::SetNextWindowSize({400, 320});
    (void)ui::Window::new_("Style fixture").show(fixture.ctx, [red](ui::Ui& panel) {
        auto& native_style = native::ImGui::GetStyle();
        std::array<unsigned char, sizeof(native::ImGuiStyle)> before{};
        std::memcpy(before.data(), &native_style, before.size());
        const auto verify_restored = [&before, &native_style] {
            CHECK(std::memcmp(before.data(), &native_style, before.size()) == 0);
        };
        (void)panel.scope([red](ui::Ui& local) {
            auto& spacing = local.spacing_mut();
            spacing.item_spacing = {23, 4};
            local.visuals_mut().override_text_color = red;
            local.style_mut().override_text_style = ui::TextStyle::heading;
            const auto large = local.label("Large");
            CHECK(native::ImGui::GetStyle().ItemSpacing.x == 23);
            CHECK(native::ImGui::GetStyle().Colors[native::ImGuiCol_Text].x == 1);
            (void)local.vertical([red, &large](ui::Ui& child) {
                CHECK(child.style().visuals.override_text_color == red);
                CHECK(child.label("Child").rect.max.y > large.rect.max.y);
            });
            spacing.item_spacing.x = 27;
            (void)local.label("Second edit");
            CHECK(native::ImGui::GetStyle().ItemSpacing.x == 27);
        });
        verify_restored();
        auto style = panel.style();
        style.spacing.item_spacing.x = 41;
        (void)panel.scope_style(style, [&](ui::Ui& local) {
            CHECK(local.spacing().item_spacing.x == 41);
            local.reset_style();
            (void)local.label("Reset");
            CHECK(local.spacing().item_spacing.x == panel.spacing().item_spacing.x);
        });
        verify_restored();
        (void)panel.scope([](ui::Ui& sibling) {
            CHECK(sibling.style().spacing.item_spacing.x != 27);
            CHECK(!sibling.style().visuals.override_text_color);
        });

        try {
            (void)panel.scope([](ui::Ui& local) {
                local.visuals_mut().widgets.active.bg_fill = {17, 31, 47, 255};
                (void)local.button("Unwind");
                CHECK(native::ImGui::GetStyle().WidgetVisuals[2].Fill.x < 0.1F);
                throw Unwind{};
            });
            CHECK(false);
        } catch (const Unwind&) {
            verify_restored();
        }
    });
    fixture.end();
}

void place_window() {
    native::ImGui::SetNextWindowPos({40, 40}, native::ImGuiCond_Always);
    native::ImGui::SetNextWindowSize({480, 370}, native::ImGuiCond_Always);
}

void move_to(ui::Rect rect, float x = 0.5F) {
    native::ImGui::GetIO().AddMousePosEvent(rect.min.x + (rect.max.x - rect.min.x) * x,
                                            (rect.min.y + rect.max.y) * 0.5F);
}

void check_anchored_popup_and_disabled() {
    Fixture fixture;
    fixture.ctx.style_mut([](ui::Style& style) { style.visuals.disabled_alpha = 0.25F; });
    bool enabled = true;
    bool value = false;
    ui::Response anchor;
    ui::Response disabled_item;
    ui::Response sibling;
    bool popup_drawn = false;
    const auto draw = [&] {
        fixture.begin();
        place_window();
        popup_drawn = false;
        (void)ui::Window::new_("Popup fixture").show(fixture.ctx, [&](ui::Ui& panel) {
            anchor = panel.add_enabled(enabled, ui::Button::new_("More settings"));
            (void)ui::Popup::menu(anchor).width(180).show(panel, [&](ui::Ui& popup) {
                popup_drawn = true;
                CHECK(native::ImGui::GetWindowSize().x == 180);
                (void)popup.label("Details");
            });
            const auto disabled = panel.add_enabled_ui(false, [&](ui::Ui& group) {
                CHECK(!group.is_enabled());
                group.disable();
                CHECK(native::ImGui::GetStyle().Alpha == 0.25F);
                disabled_item = group.add_enabled(true, ui::Checkbox::new_(value, "Disabled"));
            });
            CHECK(!disabled.response.enabled());
            CHECK(panel.is_enabled() && native::ImGui::GetStyle().Alpha == 1.0F);
            sibling = panel.button("Enabled sibling");
        });
        fixture.end();
    };
    const auto click = [&](ui::Rect rect) {
        move_to(rect);
        draw();
        auto& io = native::ImGui::GetIO();
        io.AddMouseButtonEvent(0, true);
        draw();
        io.AddMouseButtonEvent(0, false);
        draw();
        draw();
    };
    draw();
    draw();
    click(disabled_item.rect);
    CHECK(!disabled_item.clicked() && !disabled_item.enabled() && !value && sibling.enabled());
    click(anchor.rect);
    CHECK(popup_drawn);
    enabled = false;
    draw();
    CHECK(!popup_drawn && native::ImGui::GetCurrentContext()->OpenPopupStack.empty());
    click(anchor.rect);
    CHECK(!popup_drawn && !anchor.clicked());
}

struct Responses {
    ui::Response action;
    ui::Response other;
    ui::Response combined;
    ui::Response slider;
    bool tooltip = false;
    bool menu = false;
};

Responses paint_responses(Fixture& fixture, float& value) {
    Responses result;
    fixture.begin();
    place_window();
    (void)ui::Window::new_("Responses").show(fixture.ctx, [&result, &value](ui::Ui& panel) {
        result.action = panel.button("Action");
        (void)result.action.on_hover_text("A tooltip");
        const auto& context = *native::ImGui::GetCurrentContext();
        for (const auto* window : context.Windows) {
            if ((window->Flags & native::ImGuiWindowFlags_Tooltip) != 0 &&
                window->LastFrameActive == context.FrameCount) {
                result.tooltip = true;
            }
        }
        (void)result.action.context_menu([&result](ui::Ui& menu) {
            result.menu = true;
            (void)menu.label("Menu");
            ui::Popup::imgui_close(menu);
        });
        result.other = panel.button("Other");
        result.combined = result.action | result.other;
        result.slider = panel.add(ui::Slider::new_(value, 0.0F, 100.0F).text("Value"));
    });
    fixture.end();
    return result;
}

void check_responses() {
    Fixture fixture;
    float value = 0;
    auto items = paint_responses(fixture, value);
    CHECK(!items.tooltip && !items.menu);
    CHECK(items.combined.visible() && items.combined.rect.min.y == items.action.rect.min.y &&
          items.combined.rect.max.y == items.other.rect.max.y);
    (void)paint_responses(fixture, value);

    move_to(items.action.rect);
    auto& io = native::ImGui::GetIO();
    io.AddMouseButtonEvent(native::ImGuiMouseButton_Right, true);
    items = paint_responses(fixture, value);
    CHECK(items.action.secondary_clicked() && items.combined.secondary_clicked());
    CHECK(!items.action.clicked() && !items.other.secondary_clicked());
    CHECK(items.tooltip && items.action.contains_pointer());
    io.AddMouseButtonEvent(native::ImGuiMouseButton_Right, false);
    CHECK(paint_responses(fixture, value).menu);

    move_to(items.slider.rect, 0.2F);
    (void)paint_responses(fixture, value);
    io.AddMouseButtonEvent(native::ImGuiMouseButton_Left, true);
    const auto press = paint_responses(fixture, value);
    CHECK(press.slider.imgui_active() && !press.slider.dragged());
    move_to(items.slider.rect, 0.55F);
    const auto drag = paint_responses(fixture, value);
    CHECK(drag.slider.dragged() && drag.slider.drag_started());
    CHECK(drag.slider.drag_delta().x > 0 && drag.slider.total_drag_delta().x > 0);
    CHECK(!paint_responses(fixture, value).slider.drag_started());
    io.AddMouseButtonEvent(native::ImGuiMouseButton_Left, false);
    const auto release = paint_responses(fixture, value);
    CHECK(release.slider.drag_stopped() && !release.slider.dragged());
}

void check_frame_decoration() {
    Fixture fixture;
    fixture.begin();
    place_window();
    (void)ui::Window::new_("Cards").show(fixture.ctx, [](ui::Ui& panel) {
        const auto& native_style = native::ImGui::GetStyle();
        const auto original = native_style;
        const auto frame = ui::Frame::none()
                               .id_salt("card")
                               .fill({16, 34, 68, 255})
                               .stroke({2, {31, 66, 87, 255}})
                               .corner_radius(7)
                               .inner_margin(ui::Margin::same(8))
                               .outer_margin(ui::Margin::same(4))
                               .shadow({{1, 2}, 3, 4, {0, 0, 0, 120}});
        const auto card = frame.show(panel, [&native_style](ui::Ui& inner) {
            CHECK(native_style.ChildRounding == 7 && native_style.ChildBorderSize == 2);
            CHECK(native::ImGui::GetWindowPos().x > 40 && native_style.WindowPadding.x == 8);
            CHECK(native_style.WindowShadow.Blur == 3);
            const auto child_bg = native_style.Colors[native::ImGuiCol_ChildBg];
            CHECK(child_bg.z > child_bg.x);
            (void)inner.label("Card");
            return 17;
        });
        CHECK(card && card->inner == 17);
        CHECK(native_style.ChildRounding == original.ChildRounding);
        CHECK(native_style.WindowShadow.Blur == original.WindowShadow.Blur);
        try {
            (void)ui::Frame::group(panel.style()).id_salt("unwind").show(panel, [](ui::Ui&) {
                throw Unwind{};
            });
            CHECK(false);
        } catch (const Unwind&) {
            CHECK(native_style.ChildBorderSize == original.ChildBorderSize);
            CHECK(native_style.WindowPadding.x == original.WindowPadding.x);
        }
    });
    fixture.end();
}

struct PanelRects {
    ui::Rect left, top, center;
};

PanelRects paint_panels(Fixture& fixture) {
    fixture.begin();
    const auto left =
        ui::SidePanel::left("Tools").default_width(96).min_width(50).max_width(250).show(
            fixture.ctx, [](ui::Ui& panel) { (void)panel.label("Tools"); });
    const auto top = ui::TopBottomPanel::top("Header").exact_height(30).show(
        fixture.ctx, [](ui::Ui& panel) { (void)panel.label("Header"); });
    const auto center = ui::CentralPanel::default_().show(
        fixture.ctx, [](ui::Ui& panel) { (void)panel.label("Central"); });
    CHECK(left && top && center);
    CHECK(!ui::SidePanel::right("Too late").show(fixture.ctx, [](ui::Ui&) { CHECK(false); }));
    fixture.end();
    return {left->response.rect, top->response.rect, center->response.rect};
}

void check_panels() {
    Fixture fixture;
    const auto first = paint_panels(fixture);
    (void)paint_panels(fixture);
    CHECK(first.left.max.x - first.left.min.x == 96);
    CHECK(first.top.min.x == first.left.max.x && first.top.max.x == 640);
    CHECK(first.top.max.y == 30 && first.center.min.y == first.top.max.y);
    CHECK(first.center.min.x == first.left.max.x && first.center.max.y == 480);

    auto& io = native::ImGui::GetIO();
    io.AddMousePosEvent(first.left.max.x - 3, 150);
    (void)paint_panels(fixture);
    io.AddMouseButtonEvent(0, true);
    (void)paint_panels(fixture);
    io.AddMousePosEvent(first.left.max.x + 27, 150);
    const auto dragged = paint_panels(fixture);
    CHECK(dragged.left.max.x == first.left.max.x + 30);
    CHECK(dragged.center.min.x == dragged.left.max.x);
    io.AddMouseButtonEvent(0, false);
    (void)paint_panels(fixture);
    CHECK(paint_panels(fixture).left.max.x == dragged.left.max.x);
}

void check_animation() {
    Fixture fixture;
    auto style = fixture.ctx.style();
    style.animation_time = 1;
    fixture.ctx.set_style(style);
    fixture.begin();
    auto& ctx = fixture.ctx;
    CHECK(ctx.animate_value_with_time("value", 0, 1, 0) == 0);
    CHECK(ctx.animate_value_with_time("value", 10, 1, 0.25F) == 2.5F);
    CHECK(ctx.animate_value_with_time("value", 10, 1, 0.25F) == 5);
    CHECK(ctx.animate_value_with_time("value", -5, 1, 0.5F) == 0);
    CHECK(ctx.animate_value_with_time("value", -5, 1, 0.5F) == -5);
    CHECK(ctx.animate_value_with_time("value", -5, 1, 1) == -5);

    CHECK(ctx.animate_bool("toggle", false, 0) == 0);
    CHECK(ctx.animate_bool("toggle", true, 0.5F) == 0.5F);
    CHECK(ctx.animate_bool("toggle", true, 0.5F) == 1);
    namespace ease = ui::emath::easing;
    for (const auto f :
         {ease::linear, ease::quad_in_out, ease::cubic_in_out, ease::exponential_in_out}) {
        float before = 0;
        for (int i = 0; i <= 100; ++i) {
            const auto current = f(static_cast<float>(i) / 100.0F);
            CHECK(current >= before && current <= 1);
            before = current;
        }
        CHECK(before == 1);
    }
    CHECK(ease::back_in_out(0.2F) < 0);
    CHECK(ease::elastic_in_out(0) == 0 && ease::elastic_in_out(1) == 1);
    CHECK(std::abs(ease::bounce_out(1) - 1) < 0.00001F);
    fixture.end();
}

void check_rich_text() {
    Fixture fixture;
    fixture.begin();
    place_window();
    (void)ui::Window::new_("Rich text").show(fixture.ctx, [](ui::Ui& panel) {
        const auto red = ui::Color32::red;
        const auto blue = ui::Color32::from_rgb(0, 0, 255);
        const auto lime = ui::Color32::from_rgb(0, 255, 0);
        const std::array spans{
            ui::RichText::new_("red").color(red).strong(),
            ui::RichText::new_("blue\nmore")
                .color(blue)
                .monospace()
                .italics()
                .size(18)
                .background_color(lime),
        };
        const auto& vertices = native::ImGui::GetWindowDrawList()->VtxBuffer;
        const int first = vertices.Size;
        const auto label = panel.add(ui::Label::new_(std::span(spans)));
        CHECK(label.visible() && label.rect.max.y - label.rect.min.y >= 36);
        const auto contains = [&vertices, first](native::ImU32 color) {
            for (auto i = first; i < vertices.Size; ++i) {
                if (vertices[i].col == color)
                    return true;
            }
            return false;
        };
        CHECK(contains(IM_COL32(255, 0, 0, 255)));
        CHECK(contains(IM_COL32(0, 0, 255, 255)));
        CHECK(contains(IM_COL32(0, 255, 0, 255)));
    });
    fixture.end();
}

} // namespace

int main() {
    check_typed_state();
    check_style_scopes();
    check_anchored_popup_and_disabled();
    check_responses();
    check_frame_decoration();
    check_panels();
    check_animation();
    check_rich_text();
}
