#include "widgetloom/containers.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <cstdio>
#include <cstring>

#include "imgui_internal.h"
#include "sus/iter/adaptors/enumerate.h"
#include "widgetloom/slice.hpp"

namespace nv::egui {

namespace {

using imgui_fork::ImGuiMultiSelectIO;
using imgui_fork::ImGuiSelectionRequest;
using imgui_fork::ImGuiSelectionRequestType_SetAll;
using imgui_fork::ImGuiSelectionRequestType_SetRange;
using imgui_fork::ImGuiSelectionUserData;

constexpr imgui_fork::ImGuiInputTextFlags kInputCallbackFlags =
    imgui_fork::ImGuiInputTextFlags_CallbackCompletion |
    imgui_fork::ImGuiInputTextFlags_CallbackHistory |
    imgui_fork::ImGuiInputTextFlags_CallbackAlways |
    imgui_fork::ImGuiInputTextFlags_CallbackCharFilter |
    imgui_fork::ImGuiInputTextFlags_CallbackResize | imgui_fork::ImGuiInputTextFlags_CallbackEdit;

[[nodiscard]] bool selected_after(std::span<const ImGuiSelectionRequest> requests,
                                  ImGuiSelectionUserData index, bool original) noexcept {
    return detail::as_slice(requests)
        .into_iter()
        .rfind([index](const ImGuiSelectionRequest& request) {
            return request.Type == ImGuiSelectionRequestType_SetAll ||
                   (request.Type == ImGuiSelectionRequestType_SetRange &&
                    request.RangeFirstItem <= index && index <= request.RangeLastItem);
        })
        .map_or(original, [](const ImGuiSelectionRequest& request) { return request.Selected; });
}

[[nodiscard]] bool apply_selection(const ImGuiMultiSelectIO& io,
                                   std::span<ImguiSelectionItem> items,
                                   sus::Option<bool> set_all_at_start) noexcept {
    if (io.Requests.empty() && set_all_at_start.is_none()) {
        return false;
    }
    const std::span<const ImGuiSelectionRequest> requests(
        io.Requests.Data, static_cast<std::size_t>(io.Requests.Size));
    bool changed = false;
    for (auto [i, item] : detail::as_mut_slice(items).into_iter().enumerate()) {
        const bool selected = selected_after(requests, sus::cast<ImGuiSelectionUserData>(i),
                                             set_all_at_start.unwrap_or(item.selected));
        changed |= item.selected != selected;
        item.selected = selected;
    }
    return changed;
}

// ImGui takes a printf format. Escape literal decorations and leave
// overlong ones to the caller's original format.
[[nodiscard]] const char* scalar_format(imgui_fork::ImGuiDataType type, ImguiScalarStyle style,
                                        std::span<char> storage) noexcept {
    if (style.prefix.empty() && style.suffix.empty()) {
        return style.format;
    }
    const char* format = style.format ? style.format : ImGui::DataTypeGetInfo(type)->PrintFmt;
    std::size_t written = 0;
    const auto append = [&storage, &written](std::string_view text, bool literal) noexcept {
        for (char ch : text) {
            const bool escape = literal && ch == '%';
            if (ch == '\0' || storage.size() - written <= (escape ? 2U : 1U)) {
                return false;
            }
            if (escape) {
                storage[written++] = '%';
            }
            storage[written++] = ch;
        }
        return true;
    };
    if (!append(style.prefix, true) || !append(format, false) || !append(style.suffix, true)) {
        return format;
    }
    storage[written] = '\0';
    return storage.data();
}

} // namespace

void Painter::rect_filled(Rect rect, Color32 fill, CornerRadius radius) const noexcept {
    draw_->AddRectFilled(rect.min, rect.max, ImGui::GetColorU32(detail::native_color(fill)),
                         radius);
}

void Painter::line_segment(Pos2 from, Pos2 to, Stroke stroke) const noexcept {
    if (stroke.width > 0.0F) {
        draw_->AddLine(from, to, ImGui::GetColorU32(detail::native_color(stroke.color)),
                       stroke.width);
    }
}

void Painter::circle_filled(Pos2 center, float radius, Color32 fill) const noexcept {
    draw_->AddCircleFilled(center, radius, ImGui::GetColorU32(detail::native_color(fill)));
}

void Painter::imgui_image(imgui_fork::ImTextureID texture, Rect rect) const noexcept {
    draw_->AddImage(texture, rect.min, rect.max);
}

detail::LayoutScope::LayoutScope(bool horizontal) noexcept { ImGui::BeginLayoutGroup(horizontal); }

detail::LayoutScope::~LayoutScope() noexcept { ImGui::EndLayoutGroup(); }

Ui::Ui(Context* owner, detail::StyleScope& style) noexcept
    : owner_(owner), style_scope_(&style), context_(ImGui::GetCurrentContext()),
      window_(context_->CurrentWindow), frame_(context_->FrameCount) {
    check_frame();
}

void Ui::check_frame() const noexcept {
    IM_ASSERT(context_ == ImGui::GetCurrentContext());
    IM_ASSERT(context_->WithinFrameScope && frame_ == context_->FrameCount);
    IM_ASSERT(window_ == context_->CurrentWindow);
    style_scope_->sync();
}

Ui::WindowScope Ui::begin_window(NativeContext& ctx, const char* title, bool* open,
                                 imgui_fork::ImGuiWindowFlags flags) noexcept {
    IM_ASSERT(ImGui::GetCurrentContext() == &ctx && ctx.WithinFrameScope);
    (void)ctx;
    return WindowScope(ImGui::Begin(title, open, flags));
}

Ui::ChildScope Ui::begin_child(const char* id, ImguiChildOptions options) const noexcept {
    check_frame();
    return ChildScope(ImGui::BeginChild(id, options.size, options.flags, options.window_flags));
}

Ui::TreeScope Ui::begin_tree(const char* label,
                             imgui_fork::ImGuiTreeNodeFlags flags) const noexcept {
    check_frame();
    // NoTreePushOnOpen would leave TreePop without a matching push.
    flags &= ~imgui_fork::ImGuiTreeNodeFlags_NoTreePushOnOpen;
    flags |= imgui_fork::ImGuiTreeNodeFlags_Framed;
    return TreeScope(ImGui::TreeNodeEx(label, flags));
}

Ui::TableScope Ui::begin_table(const char* id, int count, ImguiGridOptions options) const noexcept {
    check_frame();
    return TableScope(
        count > 0 && count < IMGUI_TABLE_MAX_COLUMNS &&
        ImGui::BeginTable(id, count, options.flags, options.size, options.inner_width));
}

Ui::PopupScope Ui::begin_popup(const char* id, imgui_fork::ImGuiWindowFlags flags,
                               float width) const noexcept {
    check_frame();
    if (width > 0.0F)
        ImGui::SetNextWindowSize({std::min(width, ImGui::GetMainViewport()->WorkSize.x), 0});
    auto& native = ImGui::GetStyle();
    const auto shadow = nv::make_scope_exit(
        [&native, before = native.WindowShadow]() noexcept { native.WindowShadow = before; });
    native.WindowShadow = detail::native_shadow(visuals().popup_shadow);
    const auto padding = imgui_push_style_var(imgui_fork::ImGuiStyleVar_WindowPadding,
                                              spacing().menu_margin.symmetric());
    return PopupScope(ImGui::BeginPopup(id, flags));
}

Ui::PopupScope Ui::begin_popup(const Response& anchor, imgui_fork::ImGuiWindowFlags flags,
                               float width) const noexcept {
    using namespace imgui_fork;
    check_frame();
    if (!anchor.live() || !anchor.single_item_ || anchor.id_ == 0)
        return PopupScope(false);
    const auto id = ImHashStr("##egui_menu", 0, anchor.id_);
    const bool open = ImGui::IsPopupOpen(id, ImGuiPopupFlags_None);
    if ((open && anchor.clicked()) || !anchor.enabled() || !anchor.visible() || !is_enabled()) {
        if (open)
            ImGui::ClosePopupToLevel(context_->BeginPopupStack.Size, true);
        return PopupScope(false);
    }
    if (anchor.clicked()) {
        ImGui::OpenPopup(id);
        context_->OpenPopupStack.back().OpenPopupPos = {anchor.rect.min.x, anchor.rect.max.y};
    }
    if (!ImGui::IsPopupOpen(id, ImGuiPopupFlags_None))
        return PopupScope(false);
    if (width > 0.0F)
        ImGui::SetNextWindowSize({std::min(width, ImGui::GetMainViewport()->WorkSize.x), 0});
    auto& native = ImGui::GetStyle();
    const auto shadow = nv::make_scope_exit(
        [&native, before = native.WindowShadow]() noexcept { native.WindowShadow = before; });
    native.WindowShadow = detail::native_shadow(visuals().popup_shadow);
    const auto padding =
        imgui_push_style_var(ImGuiStyleVar_WindowPadding, spacing().menu_margin.symmetric());
    return PopupScope(ImGui::BeginPopupEx(id, flags | ImGuiWindowFlags_AlwaysAutoResize |
                                                  ImGuiWindowFlags_NoTitleBar |
                                                  ImGuiWindowFlags_NoSavedSettings));
}

Ui::PopupScope Ui::begin_modal(const char* title, bool* open,
                               imgui_fork::ImGuiWindowFlags flags) const noexcept {
    check_frame();
    return PopupScope(ImGui::BeginPopupModal(title, open, flags));
}

Response Ui::read_item(sus::Option<bool> pressed, bool changed, Sense sense) const noexcept {
    return Response::capture(pressed, changed, sense, owner_);
}

NativeId Ui::hovered_id() const noexcept { return context_->HoveredId; }

Response Ui::primary_click_target(Id id, const Response& inert,
                                  NativeId previous_hover) const noexcept {
    using namespace imgui_fork;
    if (!inert.live() || !inert.visible() || !is_enabled())
        return inert;
    const auto scope = enter_id(id);
    const auto target = ImGui::GetID("##primary_click");
    const ImRect bounds(inert.rect.min, inert.rect.max);
    // A disabled native item still claims its hover ID. Transfer that claim
    // to the overlay without disturbing another item's hover.
    if (context_->HoveredIdIsDisabled &&
        (previous_hover == 0 || context_->HoveredId == inert.id_)) {
        ImGui::SetHoveredID(0);
        context_->HoveredIdIsDisabled = false;
    }
    if (!ImGui::ItemAdd(bounds, target, nullptr, ImGuiItemFlags_NoNav))
        return {};
    bool hovered = false;
    bool held = false;
    constexpr ImGuiButtonFlags flags =
        static_cast<ImGuiButtonFlags>(ImGuiButtonFlags_MouseButtonLeft) |
        ImGuiButtonFlags_PressedOnClick | ImGuiButtonFlags_NoNavFocus;
    const bool pressed = ImGui::ButtonBehavior(bounds, target, &hovered, &held, flags);
    return read_item(sus::some(pressed));
}

void Ui::add_space(float amount) const noexcept {
    check_frame();
    if (amount > 0.0F)
        ImGui::Dummy(is_horizontal() ? Vec2{amount, 0} : Vec2{0, amount});
    else
        ImGui::Spacing();
}

Response Ui::separator() const noexcept {
    check_frame();
    ImGui::Separator();
    return read_item({}, false, Sense::hover());
}

Response Ui::label(std::string_view text) const noexcept {
    return styled_label(text, style().override_text_style.value_or(TextStyle::body));
}

Response Ui::styled_label(std::string_view text, TextStyle text_style,
                          std::optional<float> wrap_at) const noexcept {
    check_frame();
    const float scale = style().text_scales[static_cast<unsigned>(text_style)];
    const float previous = ImGui::GetWindowFontScale();
    if (scale > 0 && scale != 1.0F) {
        ImGui::SetWindowFontScale(previous * scale);
    }
    const bool wrapped = wrap_at.has_value() || style().wrap_mode == style::WrapMode::wrap;
    if (wrapped) {
        ImGui::PushTextWrapPos(wrap_at.value_or(0));
    }
    const auto restore = nv::make_scope_exit([previous, wrapped, scale]() noexcept {
        if (wrapped)
            ImGui::PopTextWrapPos();
        if (scale > 0 && scale != 1.0F)
            ImGui::SetWindowFontScale(previous);
    });
    const char* begin = text.empty() ? "" : text.data();
    ImGui::TextUnformatted(begin, begin + text.size());
    return read_item({}, false, Sense::hover());
}

Response Ui::heading(std::string_view text) const noexcept {
    return styled_label(text, TextStyle::heading);
}

Response Ui::small(std::string_view text) const noexcept {
    return styled_label(text, TextStyle::small);
}

Response Ui::colored_label(Color32 color, std::string_view text) const noexcept {
    const auto scope =
        imgui_push_style_color(imgui_fork::ImGuiCol_Text, detail::native_color(color));
    return label(text);
}

Response Ui::imgui_wrapped_label(std::string_view text, float local_x) const noexcept {
    return styled_label(text, style().override_text_style.value_or(TextStyle::body), local_x);
}

void Ui::draw_row_label(std::string_view text, float width) const noexcept {
    check_frame();
    ImGui::AlignTextToFramePadding();
    if (width <= 0.0F) {
        (void)label(text);
        return;
    }
    const auto start = ImGui::GetCursorPos();
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    (void)imgui_wrapped_label(text, start.x + width);
    const float extra = start.x + width + spacing - ImGui::GetCursorPosX();
    if (extra > 0.0F)
        ImGui::SameLine(0, spacing + extra);
}

Response Ui::button(const char* label) const noexcept { return draw_button(label, {}); }

Response Ui::draw_button(const char* label, Vec2 size) const noexcept {
    check_frame();
    const auto minimum = style().spacing.interact_size;
    if (size.x == 0 && minimum.x > 0)
        size.x = std::max(minimum.x, ImGui::CalcTextSize(label, nullptr, true).x +
                                         ImGui::GetStyle().FramePadding.x * 2.0F);
    if (size.y == 0 && minimum.y > 0)
        size.y = std::max(minimum.y, ImGui::GetFrameHeight());
    return read_item(sus::some(ImGui::Button(label, size)));
}

Response Ui::small_button(const char* label) const noexcept {
    check_frame();
    return read_item(sus::some(ImGui::SmallButton(label)));
}

Response Ui::checkbox(bool& value, const char* label) const noexcept {
    check_frame();
    const bool changed = ImGui::Checkbox(label, &value);
    return read_item(sus::some(changed), changed);
}

Response Ui::color_edit_button_srgba(Color32& color, const char* label) const noexcept {
    using namespace imgui_fork;
    check_frame();
    const auto rgba = detail::native_color(color);
    float components[]{rgba.x, rgba.y, rgba.z, rgba.w};
    constexpr auto flags = ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel |
                           ImGuiColorEditFlags_InputRGB | ImGuiColorEditFlags_AlphaBar |
                           ImGuiColorEditFlags_AlphaPreviewHalf;
    bool changed = false;
    if (ImGui::ColorEdit4(label, components, flags)) {
        const auto packed = ImGui::ColorConvertFloat4ToU32(
            {components[0], components[1], components[2], components[3]});
        const Color32 next{static_cast<std::uint8_t>(packed >> IM_COL32_R_SHIFT),
                           static_cast<std::uint8_t>(packed >> IM_COL32_G_SHIFT),
                           static_cast<std::uint8_t>(packed >> IM_COL32_B_SHIFT),
                           static_cast<std::uint8_t>(packed >> IM_COL32_A_SHIFT)};
        changed = next != color;
        color = next;
    }
    return read_item({}, changed);
}

Response Ui::radio(bool selected, const char* label) const noexcept {
    check_frame();
    return read_item(sus::some(ImGui::RadioButton(label, selected)));
}

Response Ui::selectable_label(bool selected, const char* text) const noexcept {
    return imgui_selectable(selected, text, 0);
}

Response Ui::imgui_selectable(bool selected, const char* text,
                              imgui_fork::ImGuiSelectableFlags flags, Vec2 size) const noexcept {
    check_frame();
    return read_item(sus::some(ImGui::Selectable(text, selected, flags, size)));
}

Response Ui::draw_slider(const char* label, imgui_fork::ImGuiDataType type, void* value,
                         ScalarBounds bounds, ImguiScalarStyle style) const noexcept {
    check_frame();
    const float width = style.width != 0.0F ? style.width : this->style().spacing.slider_width;
    if (width != 0.0F)
        ImGui::SetNextItemWidth(width);
    std::array<char, 128> format;
    const bool changed = ImGui::SliderScalar(label, type, value, bounds.min, bounds.max,
                                             scalar_format(type, style, format), style.flags);
    return read_item({}, changed, Sense::click_and_drag());
}

Response Ui::draw_drag(const char* label, imgui_fork::ImGuiDataType type, void* value,
                       ScalarBounds bounds, float speed, ImguiScalarStyle style) const noexcept {
    check_frame();
    if (style.width != 0.0F) {
        ImGui::SetNextItemWidth(style.width);
    }
    std::array<char, 128> format;
    const bool changed = ImGui::DragScalar(label, type, value, speed, bounds.min, bounds.max,
                                           scalar_format(type, style, format), style.flags);
    return read_item({}, changed, Sense::click_and_drag());
}

Response Ui::text_edit_singleline(std::span<char> text) const noexcept {
    return draw_text_edit(text, "##text_edit", 0, false);
}

Response Ui::text_edit_multiline(std::span<char> text) const noexcept {
    return draw_text_edit(text, "##text_edit", 0, true);
}

Response Ui::allocate_response(Id id, Vec2 size, Sense sense) const noexcept {
    check_frame();
    if (!(size.x > 0.0F && size.y > 0.0F) || window_->SkipItems) {
        return {};
    }
    if (!sense.senses_click() && !sense.senses_drag()) {
        ImGui::Dummy(size);
        return read_item({}, false, sense);
    }
    const auto salt = enter_id(id);
    const auto flags = sense.senses_click() ? imgui_fork::ImGuiButtonFlags_EnableNav : 0;
    const bool clicked = ImGui::InvisibleButton("##custom", size, flags);
    return read_item(sus::some(clicked && sense.senses_click()), false, sense);
}

Painter Ui::painter() const noexcept {
    check_frame();
    return Painter(*ImGui::GetWindowDrawList());
}

Response Ui::draw_text_edit(std::span<char> buffer, const char* id,
                            imgui_fork::ImGuiInputTextFlags flags, bool multiline) const noexcept {
    check_frame();
    if (buffer.empty() || buffer.size() > INT_MAX || (flags & kInputCallbackFlags) != 0 ||
        std::memchr(buffer.data(), '\0', buffer.size()) == nullptr) {
        return {};
    }
    if (style().spacing.text_edit_width > 0)
        ImGui::SetNextItemWidth(style().spacing.text_edit_width);
    const bool result = multiline
                            ? ImGui::InputTextMultiline(id, buffer.data(), buffer.size(), {}, flags)
                            : ImGui::InputText(id, buffer.data(), buffer.size(), flags);
    if ((flags & imgui_fork::ImGuiInputTextFlags_EnterReturnsTrue) != 0) {
        return read_item(sus::some(result || ImGui::IsItemClicked()), ImGui::IsItemEdited());
    }
    return read_item({}, result);
}

Ui::ComboScope Ui::begin_combo(const char* label, const char* preview,
                               imgui_fork::ImGuiComboFlags flags, float width) const noexcept {
    check_frame();
    if (width == 0.0F)
        width = style().spacing.combo_width;
    if (width != 0.0F)
        ImGui::SetNextItemWidth(width);
    return ComboScope(ImGui::BeginCombo(label, preview, flags));
}

Ui::ListBoxScope Ui::begin_list_box(const char* label, Vec2 size) const noexcept {
    check_frame();
    return ListBoxScope(ImGui::BeginListBox(label, size));
}

Ui::ComboChoice Ui::draw_combo(const char* label, std::span<const char* const> labels,
                               std::size_t index, imgui_fork::ImGuiComboFlags flags,
                               float width) const noexcept {
    check_frame();
    const auto choices = detail::as_slice(labels);
    const char* preview = choices.get(sus::usize(index)).copied().unwrap_or("");
    auto next = index;
    {
        const auto scope = begin_combo(label, preview, flags, width);
        scope.show([this, &choices, index, &next]() noexcept {
            detail::StyleScope local(ImGui::GetStyle(), style());
            const Ui popup(owner_, local);
            for (auto [i, label] : choices.iter().enumerate()) {
                const auto id = popup.enter_id(sus::cast<int>(i));
                const bool selected = i == index;
                if (popup.selectable_label(selected, label).clicked()) {
                    next = i;
                }
                if (selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
        });
    }
    auto response = read_item({}, next != index);
    response.edited_ |= response.changed();
    return {response, next};
}

Response Ui::draw_multi_combo(const char* label, std::span<SelectionItem> items,
                              imgui_fork::ImGuiComboFlags flags, float width) const noexcept {
    check_frame();
    std::size_t count = 0;
    const char* first = nullptr;
    for (const auto& item : detail::as_slice(items)) {
        if (!item.selected) {
            continue;
        }
        if (count == 0) {
            first = item.label;
        }
        ++count;
    }
    char summary[32];
    const char* preview = "None";
    if (count == 1) {
        preview = first;
    } else if (count > 1) {
        std::snprintf(summary, sizeof(summary), "%zu selected", count);
        preview = summary;
    }

    bool changed = false;
    {
        const auto scope = begin_combo(label, preview, flags, width);
        scope.show([&]() noexcept {
            detail::StyleScope local(ImGui::GetStyle(), style());
            const Ui popup(owner_, local);
            for (auto [index, item] : detail::as_mut_slice(items).into_iter().enumerate()) {
                const auto id = popup.enter_id(sus::cast<int>(index));
                constexpr auto keep_open = imgui_fork::ImGuiSelectableFlags_NoAutoClosePopups;
                if (popup.imgui_selectable(item.selected, item.label, keep_open).clicked()) {
                    item.selected = !item.selected;
                    changed = true;
                }
            }
        });
    }
    auto response = read_item({}, changed);
    response.edited_ |= changed;
    return response;
}

Response Ui::imgui_multi_select(const char* id, std::span<ImguiSelectionItem> items,
                                imgui_fork::ImGuiMultiSelectFlags flags) const noexcept {
    check_frame();
    if (items.empty() || items.size() > INT_MAX || window_->SkipItems) {
        return {};
    }
    bool pressed = false;
    bool changed = false;
    {
        const detail::LayoutScope layout(false);
        const auto list_id = enter_id(id);
        int selected_count = 0;
        for (const auto& item : items) {
            selected_count += item.selected;
        }
        const auto* requests =
            ImGui::BeginMultiSelect(flags, selected_count, static_cast<int>(items.size()));
        // Begin can supply one SetAll. Keep the original model values until End
        // so a Clear + SetRange that restores a selection reports no change.
        IM_ASSERT(requests->Requests.empty() ||
                  (requests->Requests.Size == 1 &&
                   requests->Requests[0].Type == ImGuiSelectionRequestType_SetAll));
        const auto set_all_at_start = requests->Requests.empty()
                                          ? sus::Option<bool>()
                                          : sus::Option<bool>(requests->Requests[0].Selected);
        const auto selection = nv::make_scope_exit([items, set_all_at_start, &changed]() noexcept {
            changed = apply_selection(*ImGui::EndMultiSelect(), items, set_all_at_start);
        });
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            const auto item_id = enter_id(i);
            const auto& item = items[static_cast<std::size_t>(i)];
            ImGui::SetNextItemSelectionUserData(i);
            pressed |= ImGui::Selectable(item.label, set_all_at_start.unwrap_or(item.selected));
        }
    }
    auto response = read_item(sus::some(pressed), changed);
    response.edited_ |= changed;
    return response;
}

detail::StyleVarScope Ui::imgui_push_style_var(imgui_fork::ImGuiStyleVar var,
                                               float value) const noexcept {
    check_frame();
    ImGui::PushStyleVar(var, value);
    return detail::StyleVarScope();
}

detail::StyleVarScope Ui::imgui_push_style_var(imgui_fork::ImGuiStyleVar var,
                                               imgui_fork::ImVec2 value) const noexcept {
    check_frame();
    ImGui::PushStyleVar(var, value);
    return detail::StyleVarScope();
}

detail::StyleColorScope Ui::imgui_push_style_color(imgui_fork::ImGuiCol color,
                                                   imgui_fork::ImVec4 value) const noexcept {
    check_frame();
    ImGui::PushStyleColor(color, value);
    return detail::StyleColorScope();
}

detail::IdScope Ui::enter_id(int id) const noexcept {
    check_frame();
    ImGui::PushID(id);
    return detail::IdScope();
}

detail::IdScope Ui::enter_id(std::string_view id) const noexcept {
    check_frame();
    const char* begin = id.empty() ? "" : id.data();
    ImGui::PushID(begin, begin + id.size());
    return detail::IdScope();
}

float Ui::available_width() const noexcept { return available_size().x; }

Vec2 Ui::available_size() const noexcept {
    check_frame();
    return ImGui::GetContentRegionAvail();
}

imgui_fork::ImVec2 Ui::imgui_cursor_pos() const noexcept {
    check_frame();
    return ImGui::GetCursorPos();
}

bool Ui::imgui_is_window_hovered(imgui_fork::ImGuiHoveredFlags flags) const noexcept {
    check_frame();
    return ImGui::IsWindowHovered(flags);
}

bool Ui::is_enabled() const noexcept {
    check_frame();
    return (context_->CurrentItemFlags & imgui_fork::ImGuiItemFlags_Disabled) == 0;
}

void Ui::disable() & noexcept {
    if (is_enabled())
        style_scope_->disable();
}

bool Ui::is_horizontal() const noexcept {
    check_frame();
    return window_->DC.LayoutType == imgui_fork::ImGuiLayoutType_Horizontal;
}

Response Ui::read_window() noexcept {
    Response response;
    const auto pos = ImGui::GetWindowPos();
    const auto size = ImGui::GetWindowSize();
    response.rect = {pos, {pos.x + size.x, pos.y + size.y}};
    response.hovered_ = ImGui::IsWindowHovered();
    response.has_rect_ = true;
    response.enabled_ = true;
    response.visible_ = true;
    response.context_ = ImGui::GetCurrentContext();
    response.window_ = response.context_->CurrentWindow;
    response.frame_ = ImGui::GetFrameCount();
    return response;
}

containers::GridCells::GridCells(int count, const Ui& parent) noexcept
    : table_id_(ImGui::GetCurrentContext()->CurrentTable->ID), parent_(parent), count_(count) {}

void containers::GridCells::check_table() const noexcept {
    // Nested tables can grow ImGui's table pool and relocate its entries.
    // Keep the stable ID, never a pointer into that pool across callbacks.
    IM_ASSERT(ImGui::GetCurrentContext()->CurrentTable &&
              ImGui::GetCurrentContext()->CurrentTable->ID == table_id_);
}

void containers::GridCells::imgui_setup_column(const char* label,
                                               imgui_fork::ImGuiTableColumnFlags flags,
                                               float initial_width) const noexcept {
    check_table();
    ImGui::TableSetupColumn(label, flags, initial_width);
}

void containers::GridCells::imgui_headers() const noexcept {
    check_table();
    ImGui::TableHeadersRow();
}

void containers::GridCells::row() const noexcept { imgui_row(0); }

void containers::GridCells::imgui_row(imgui_fork::ImGuiTableRowFlags flags,
                                      float minimum_height) const noexcept {
    check_table();
    ImGui::TableNextRow(flags, minimum_height);
}

bool containers::GridCells::enter_column(int index) const noexcept {
    check_table();
    return index >= 0 && index < count_ && ImGui::GetCurrentContext()->CurrentTable->IsInsideRow && ImGui::TableSetColumnIndex(index);
}

} // namespace nv::egui
