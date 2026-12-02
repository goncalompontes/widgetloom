#include "widgetloom/ui.hpp"

#include <algorithm>
#include <initializer_list>

#include "imgui_internal.h"

namespace nv::egui::response {

namespace native = imgui_fork;

Response Response::capture(sus::Option<bool> pressed, bool changed, Sense sense,
                           Context* owner) noexcept {
    auto& context = *ImGui::GetCurrentContext();
    if (context.CurrentWindow->SkipItems) {
        return {};
    }
    Response result;
    result.context_ = &context;
    result.window_ = context.CurrentWindow;
    result.frame_ = context.FrameCount;
    result.owner_ = owner;
    result.id_ = context.LastItemData.ID;
    result.sense_ = sense;
    result.has_rect_ = result.single_item_ = true;
    result.rect = {ImGui::GetItemRectMin(), ImGui::GetItemRectMax()};
    result.clicked_ = pressed.unwrap_or_else(
        [sense]() noexcept { return sense.senses_click() && ImGui::IsItemClicked(); });
    result.hovered_ = ImGui::IsItemHovered();
    result.secondary_ = ImGui::IsItemClicked(native::ImGuiMouseButton_Right);
    result.double_ = result.hovered_ && ImGui::IsMouseDoubleClicked(native::ImGuiMouseButton_Left);
    result.contains_ = ImGui::IsItemHovered(native::ImGuiHoveredFlags_AllowWhenBlockedByActiveItem |
                                            native::ImGuiHoveredFlags_AllowWhenDisabled);
    result.hovered_disabled_ = ImGui::IsItemHovered(native::ImGuiHoveredFlags_AllowWhenDisabled);
    result.enabled_ = (context.LastItemData.ItemFlags & native::ImGuiItemFlags_Disabled) == 0;
    result.visible_ = ImGui::IsItemVisible();
    result.active_ = ImGui::IsItemActive();
    result.changed_ = changed;
    result.edited_ = ImGui::IsItemEdited();
    result.focused_ = ImGui::IsItemFocused();
    const bool focused_before = result.id_ != 0 && context.ForkNavIdPreviousFrame == result.id_;
    result.gained_focus_ = result.focused_ && !focused_before;
    result.lost_focus_ = !result.focused_ && focused_before;

    if (sense.senses_drag() && result.id_ != 0) {
        const auto& io = context.IO;
        const float threshold = io.MouseDragThreshold * io.MouseDragThreshold;
        const int prior = context.ForkMouseButtonPreviousFrame;
        const bool was_dragging = prior >= 0 && context.ActiveIdPreviousFrame == result.id_ &&
                                  context.ForkDragDistancePreviousFrame[prior] >= threshold;
        const int button =
            result.active_ && context.ActiveIdSource == native::ImGuiInputSource_Mouse
                ? std::max(0, context.ActiveIdMouseButton)
                : -1;
        result.dragged_ = button >= 0 && ImGui::IsMouseDragging(button);
        result.drag_started_ = result.dragged_ && !was_dragging;
        result.drag_stopped_ = was_dragging && ImGui::IsItemDeactivated();
        if (result.dragged_ || result.drag_stopped_) {
            result.drag_delta_ = io.MouseDelta;
            result.total_drag_delta_ = ImGui::GetMouseDragDelta(result.dragged_ ? button : prior);
        }
    }
    return result;
}

bool Response::live() const noexcept {
    return context_ && ImGui::GetCurrentContext() == context_ && context_->WithinFrameScope &&
           context_->FrameCount == frame_ && context_->CurrentWindow == window_;
}

bool Response::latest() const noexcept {
    if (!single_item_ || !live() || context_->LastItemData.ID != id_) {
        return false;
    }
    const auto& bb = context_->LastItemData.Rect;
    return bb.Min.x == rect.min.x && bb.Min.y == rect.min.y && bb.Max.x == rect.max.x &&
           bb.Max.y == rect.max.y;
}

Response Response::tooltip(std::string_view text) const noexcept {
    return on_hover_ui([text](Ui& ui) noexcept { (void)ui.label(text); });
}

Response Response::on_hover_text(std::string_view text) const noexcept { return tooltip(text); }

Response Response::on_disabled_hover_text(std::string_view text) const noexcept {
    if (!enabled_ && hovered_disabled_) {
        auto copy = *this;
        copy.hovered_ = true;
        (void)copy.tooltip(text);
    }
    return *this;
}

void Response::request_focus() const noexcept {
    if (latest() && id_ != 0 && enabled_) {
        ImGui::SetKeyboardFocusHere(-1);
    }
}

void Response::surrender_focus() const noexcept {
    if (!live() || !single_item_ || id_ == 0) {
        return;
    }
    if (context_->NavId == id_) {
        ImGui::SetNavID(0, context_->NavLayer, context_->NavFocusScopeId, {});
    }
    if (context_->ActiveId == id_) {
        ImGui::ClearActiveID();
    }
}

Response Response::highlight() const noexcept {
    if (has_rect_ && live()) {
        ImGui::GetWindowDrawList()->AddRect(rect.min, rect.max,
                                            ImGui::GetColorU32(native::ImGuiCol_NavCursor));
    }
    return *this;
}

Response Response::interact(Sense sense) const noexcept {
    if (!latest() || !enabled_) {
        return *this;
    }
    const auto combined = sense_ | sense;
    if (sense_.senses_click() || sense_.senses_drag()) {
        return capture(sus::some(clicked_), changed_, combined, owner_);
    }
    if (!combined.senses_click() && !combined.senses_drag()) {
        return *this;
    }

    const native::ImRect box(rect.min, rect.max);
    const auto id = id_ != 0 ? id_ : window_->GetIDFromRectangle(box);
    context_->LastItemData.ID = id;
    ImGui::KeepAliveID(id);
    bool hovered = false;
    bool held = false;
    const bool pressed = ImGui::ButtonBehavior(box, id, &hovered, &held);
    return capture(sus::some(pressed && combined.senses_click()), changed_, combined, owner_);
}

Response operator|(Response a, const Response& b) noexcept {
    if (!a.has_rect_)
        return b;
    if (!b.has_rect_)
        return a;

    a.rect = {{std::min(a.rect.min.x, b.rect.min.x), std::min(a.rect.min.y, b.rect.min.y)},
              {std::max(a.rect.max.x, b.rect.max.x), std::max(a.rect.max.y, b.rect.max.y)}};
    if (!a.dragged_ && (b.dragged_ || b.drag_stopped_)) {
        a.drag_delta_ = b.drag_delta_;
        a.total_drag_delta_ = b.total_drag_delta_;
    }
    for (auto flag :
         {&Response::clicked_, &Response::hovered_, &Response::active_, &Response::changed_,
          &Response::edited_, &Response::focused_, &Response::contains_, &Response::secondary_,
          &Response::double_, &Response::hovered_disabled_, &Response::drag_started_,
          &Response::dragged_, &Response::drag_stopped_, &Response::enabled_, &Response::visible_,
          &Response::gained_focus_, &Response::lost_focus_}) {
        a.*flag |= b.*flag;
    }
    a.sense_ = a.sense_ | b.sense_;
    a.single_item_ = false;
    if (a.context_ != b.context_ || a.window_ != b.window_ || a.frame_ != b.frame_) {
        a.context_ = nullptr;
    }
    return a;
}

} // namespace nv::egui::response
