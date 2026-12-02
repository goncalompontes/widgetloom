#pragma once

#include <functional>

#include "widgetloom/concepts.hpp"

namespace nv::egui::detail {

// Windows and children always need End. Other Begin calls are paired only
// when they return true. A region exposes its contents through a callback.
template <auto End, bool AlwaysEnd = false> class Region {
  public:
    explicit Region(bool visible) noexcept : visible_(visible) {}
    Region(const Region&) = delete;
    Region& operator=(const Region&) = delete;
    Region(Region&&) = delete;
    Region& operator=(Region&&) = delete;

    ~Region() noexcept {
        if (visible_ || AlwaysEnd) {
            End();
        }
    }

    [[nodiscard]] bool visible() const noexcept { return visible_; }

    template <std::invocable Fn>
    void show(Fn&& body) const noexcept(std::is_nothrow_invocable_v<Fn>) {
        if (visible_) {
            std::invoke(std::forward<Fn>(body));
        }
    }

  private:
    bool visible_;
};

template <auto Pop, auto... Args> class [[nodiscard]] StackScope {
  public:
    StackScope(const StackScope&) = delete;
    StackScope& operator=(const StackScope&) = delete;
    StackScope(StackScope&&) = delete;
    StackScope& operator=(StackScope&&) = delete;
    ~StackScope() noexcept { Pop(Args...); }

  private:
    friend class nv::egui::ui::Ui;
    StackScope() noexcept = default;
};

using StyleVarScope = StackScope<ImGui::PopStyleVar, 1>;
using StyleColorScope = StackScope<ImGui::PopStyleColor, 1>;
using IdScope = StackScope<ImGui::PopID>;

class LayoutScope {
  public:
    explicit LayoutScope(bool horizontal) noexcept;
    LayoutScope(const LayoutScope&) = delete;
    LayoutScope& operator=(const LayoutScope&) = delete;
    LayoutScope(LayoutScope&&) = delete;
    LayoutScope& operator=(LayoutScope&&) = delete;
    ~LayoutScope() noexcept;
};

} // namespace nv::egui::detail
