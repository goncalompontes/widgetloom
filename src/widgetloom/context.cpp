#include "widgetloom/context.hpp"

#include <algorithm>

#include "imgui_internal.h"

namespace nv::egui {

namespace ImGui = imgui_fork::ImGui;

Context::Context(NativeContext& native) noexcept
    : native_(&native), initial_native_style_(native.Style) {
    const auto initial = detail::style_from_native(native.Style);
    initial_theme_ = initial.visuals.dark_mode ? Theme::dark : Theme::light;
    system_dark_ = initial.visuals.dark_mode;
    styles_[static_cast<unsigned>(initial_theme_)] = initial;
    const auto other = system_dark_ ? Theme::light : Theme::dark;
    auto baseline = initial_native_style_;
    if (other == Theme::light)
        ImGui::StyleColorsLight(&baseline);
    else
        ImGui::StyleColorsDark(&baseline);
    styles_[static_cast<unsigned>(other)] = detail::style_from_native(baseline);
}

Theme Context::theme() const noexcept {
    return preference_ == ThemePreference::dark ||
                   (preference_ == ThemePreference::system && system_dark_)
               ? Theme::dark
               : Theme::light;
}

const Style& Context::style_of(Theme target) const noexcept {
    return styles_[static_cast<unsigned>(target == Theme::light ? Theme::light : Theme::dark)];
}

void Context::set_style(const Style& style) noexcept { set_style_of(theme(), style); }

void Context::set_style_of(Theme target, const Style& style) noexcept {
    if (target == Theme::count)
        return;
    auto& slot = styles_[static_cast<unsigned>(target)];
    if (target == theme())
        detail::apply_style(native_->Style, style, &slot);
    slot = style;
}

void Context::set_visuals(const Visuals& visuals) noexcept { set_visuals_of(theme(), visuals); }

void Context::set_visuals_of(Theme target, const Visuals& visuals) noexcept {
    auto next = style_of(target);
    next.visuals = visuals;
    set_style_of(target, next);
}

void Context::set_theme(ThemePreference theme) noexcept {
    if (theme == ThemePreference::count) {
        return;
    }
    const auto previous = this->theme();
    preference_ = theme;
    if (this->theme() != previous)
        apply_theme();
}

void Context::set_theme(Theme target) noexcept {
    if (target != Theme::count)
        set_theme(target == Theme::dark ? ThemePreference::dark : ThemePreference::light);
}

void Context::set_system_theme(bool dark) noexcept {
    const auto previous = theme();
    system_dark_ = dark;
    if (previous != theme())
        apply_theme();
}

void Context::apply_theme() noexcept {
    auto& native = native_->Style;
    native = initial_native_style_;
    if (theme() != initial_theme_) {
        if (theme() == Theme::dark)
            ImGui::StyleColorsDark(&native);
        else
            ImGui::StyleColorsLight(&native);
    }
    const auto baseline = detail::style_from_native(native);
    detail::apply_style(native, style(), &baseline);
}

NativeId Context::hash_id(Id id) noexcept { return imgui_fork::ImHashData(id.data(), id.size()); }

Context::Bucket& Context::bucket(StateLifetime lifetime) noexcept {
    return lifetime == StateLifetime::frame ? transient_ : persistent_;
}

bool Context::sync_frame() noexcept {
    if (frame_ == native_->FrameCount) {
        return true;
    }
    if (active_edits_ != 0) {
        return false;
    }
    frame_ = native_->FrameCount;
    const auto* viewport = native_->Viewports[0];
    panel_remaining_ = {
        viewport->WorkPos,
        {viewport->WorkPos.x + viewport->WorkSize.x, viewport->WorkPos.y + viewport->WorkSize.y}};
    central_used_ = false;
    transient_.entries.clear();
    transient_.native.Data.resize(0);
    return true;
}

void Context::begin_frame() noexcept {
    const bool ready = sync_frame();
    IM_ASSERT(ready);
    (void)ready;
}

std::expected<bool, StateError> Context::erase_data(Id id, StateLifetime lifetime) noexcept {
    if (!sync_frame()) {
        return std::unexpected(StateError::busy);
    }
    const auto hash = hash_id(id);
    auto& storage = bucket(lifetime);
    const auto entry = storage.entries.find(state_key(hash, 0));
    if (entry == storage.entries.end()) {
        return false;
    }
    if (entry->second.active) {
        return std::unexpected(StateError::busy);
    }
    auto& pairs = storage.native.Data;
    if (!pairs.empty()) {
        const auto pair =
            std::lower_bound(pairs.begin(), pairs.end(), hash,
                             [](const auto& item, NativeId key) { return item.key < key; });
        if (pair != pairs.end() && pair->key == hash) {
            pairs.erase(pair);
        }
    }
    storage.entries.erase(entry);
    return true;
}

} // namespace nv::egui
