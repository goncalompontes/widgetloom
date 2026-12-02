#pragma once

#include <type_traits>
#include <utility>

namespace nv {

template <typename Function>
class ScopeExit {
 public:
    explicit ScopeExit(Function function) noexcept(
        std::is_nothrow_move_constructible_v<Function>)
        : function_(std::move(function)) {
        static_assert(std::is_nothrow_invocable_v<Function&>,
                      "ScopeExit callbacks must be noexcept (L-6)");
    }
    ~ScopeExit() {
        if (active_) function_();
    }
    ScopeExit(const ScopeExit&) = delete;
    ScopeExit& operator=(const ScopeExit&) = delete;
    ScopeExit(ScopeExit&& other) noexcept(std::is_nothrow_move_constructible_v<Function>)
        : function_(std::move(other.function_)), active_(other.active_) {
        other.active_ = false;
    }
    ScopeExit& operator=(ScopeExit&&) = delete;

    void release() noexcept { active_ = false; }

 private:
    Function function_;
    bool active_ = true;
};

template <typename Function>
[[nodiscard]] ScopeExit<Function> make_scope_exit(Function function) noexcept(
    std::is_nothrow_move_constructible_v<Function>) {
    return ScopeExit<Function>(std::move(function));
}

}  // namespace nv
