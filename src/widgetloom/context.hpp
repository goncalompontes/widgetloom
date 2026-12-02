#pragma once

#include <array>
#include <concepts>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>

#include "sus/option/option.h"
#include "widgetloom/style.hpp"

namespace nv::egui {

using NativeContext = imgui_fork::ImGuiContext;
using Id = std::string_view;
using NativeId = imgui_fork::ImGuiID;

namespace containers {
class Panel;
}

enum class StateLifetime { frame, persistent };
enum class StateError { type_mismatch, lifetime_mismatch, busy, construction_failed };

template <typename T>
concept StateValue = std::default_initializable<T> && std::is_nothrow_destructible_v<T> &&
                     std::same_as<T, std::remove_cvref_t<T>> && !std::is_array_v<T>;

template <typename Fn, typename T>
concept StateEditor = StateValue<T> && std::is_nothrow_invocable_v<Fn&, T&>;

// Borrow the native context and own the wrapper's state. Keep one owner per native context.
class Context {
  public:
    explicit Context(NativeContext& native) noexcept;
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    [[nodiscard]] NativeContext& native() const noexcept { return *native_; }
    [[nodiscard]] Theme theme() const noexcept;
    [[nodiscard]] const Style& style() const noexcept { return style_of(theme()); }
    [[nodiscard]] const Style& style_of(Theme theme) const noexcept;
    void set_style(const Style& style) noexcept;
    void set_style_of(Theme theme, const Style& style) noexcept;
    void set_visuals(const Visuals& visuals) noexcept;
    void set_visuals_of(Theme theme, const Visuals& visuals) noexcept;
    void set_theme(ThemePreference theme) noexcept;
    void set_theme(Theme theme) noexcept;
    void set_system_theme(bool dark) noexcept;

    template <std::invocable<Style&> Fn> void style_mut(Fn&& edit) {
        style_mut_of(theme(), std::forward<Fn>(edit));
    }

    template <std::invocable<Style&> Fn> void style_mut_of(Theme target, Fn&& edit) {
        if (target == Theme::count)
            return;
        auto next = style_of(target);
        std::invoke(std::forward<Fn>(edit), next);
        set_style_of(target, next);
    }

    template <typename Fn>
        requires std::invocable<Fn&, Style&>
    void all_styles_mut(Fn&& edit) {
        style_mut_of(Theme::dark, edit);
        style_mut_of(Theme::light, edit);
    }
    [[nodiscard]] float animate_bool(Id id, bool value) noexcept;
    [[nodiscard]] float animate_bool(Id id, bool value, float dt) noexcept;
    [[nodiscard]] float animate_value_with_time(Id id, float target, float time) noexcept;
    [[nodiscard]] float animate_value_with_time(Id id, float target, float time, float dt) noexcept;

    // Synchronizes transient data with native NewFrame. Also called on first use.
    void begin_frame() noexcept;

    template <StateValue T, StateEditor<T> Fn>
    [[nodiscard]] std::expected<void, StateError>
    data_mut(Id id, Fn&& edit, StateLifetime lifetime = StateLifetime::persistent) noexcept {
        return edit_state<T>(hash_id(id), 0, edit, lifetime);
    }

    [[nodiscard]] std::expected<bool, StateError>
    erase_data(Id id, StateLifetime lifetime = StateLifetime::persistent) noexcept;

  private:
    friend class containers::Panel;
    friend class nv::egui::ui::Ui;
    [[nodiscard]] float animate(NativeId id, float target, float time, bool eased,
                                sus::Option<float> explicit_dt) noexcept;
    [[nodiscard]] float animate_collapsing(NativeId id, bool open, float time) noexcept;
    struct Entry {
        const void* type = nullptr;
        std::unique_ptr<void, void (*)(void*)> object{nullptr, +[](void*) {}};
        bool active = false;
    };

    struct Bucket {
        std::unordered_map<std::uint64_t, Entry> entries;
        imgui_fork::ImGuiStorage native;
    };

    template <typename T> static inline constexpr char kType = 0;

    template <typename T>
    static constexpr bool kNativeScalar =
        std::same_as<T, bool> || std::same_as<T, int> || std::same_as<T, float>;

    [[nodiscard]] static NativeId hash_id(Id id) noexcept;
    [[nodiscard]] static std::uint64_t state_key(NativeId id, unsigned domain) noexcept {
        return (static_cast<std::uint64_t>(domain) << 32U) | id;
    }
    [[nodiscard]] bool sync_frame() noexcept;
    [[nodiscard]] Bucket& bucket(StateLifetime lifetime) noexcept;
    void apply_theme() noexcept;

    template <StateValue T, StateEditor<T> Fn>
    [[nodiscard]] std::expected<void, StateError> edit_state(NativeId id, unsigned domain, Fn& edit,
                                                             StateLifetime lifetime) noexcept {
        if (!sync_frame()) {
            return std::unexpected(StateError::busy);
        }
        const auto key = state_key(id, domain);
        auto& storage = bucket(lifetime);
        const auto other =
            lifetime == StateLifetime::frame ? StateLifetime::persistent : StateLifetime::frame;
        if (bucket(other).entries.contains(key)) {
            return std::unexpected(StateError::lifetime_mismatch);
        }
        auto entry = storage.entries.find(key);
        if (entry == storage.entries.end()) {
            try {
                Entry next;
                next.type = &kType<T>;
                if constexpr (!kNativeScalar<T>) {
                    auto object = std::make_unique<T>();
                    next.object = {object.release(), +[](void* value) {
                                       std::default_delete<T>{}(static_cast<T*>(value));
                                   }};
                }
                entry = storage.entries.emplace(key, std::move(next)).first;
            } catch (...) {
                return std::unexpected(StateError::construction_failed);
            }
        }
        auto& value = entry->second;
        if (value.type != &kType<T>) {
            return std::unexpected(StateError::type_mismatch);
        }
        if (value.active) {
            return std::unexpected(StateError::busy);
        }
        value.active = true;
        ++active_edits_;
        if constexpr (kNativeScalar<T>) {
            edit_scalar<T>(storage.native, id, edit);
        } else {
            std::invoke(edit, *static_cast<T*>(value.object.get()));
        }
        --active_edits_;
        value.active = false;
        return {};
    }

    template <typename T, typename Fn>
    static void edit_scalar(imgui_fork::ImGuiStorage& storage, NativeId id, Fn& edit) noexcept {
        if constexpr (std::same_as<T, float>) {
            float value = storage.GetFloat(id);
            std::invoke(edit, value);
            storage.SetFloat(id, value);
        } else if constexpr (std::same_as<T, bool>) {
            bool value = storage.GetBool(id);
            std::invoke(edit, value);
            storage.SetBool(id, value);
        } else {
            int value = storage.GetInt(id);
            std::invoke(edit, value);
            storage.SetInt(id, value);
        }
    }

    NativeContext* native_;
    imgui_fork::ImGuiStyle initial_native_style_;
    Theme initial_theme_;
    std::array<Style, 2> styles_;
    ThemePreference preference_ = ThemePreference::system;
    bool system_dark_ = true;
    Rect panel_remaining_{};
    bool central_used_ = false;
    Bucket persistent_;
    Bucket transient_;
    int frame_ = -1;
    unsigned active_edits_ = 0;
};

} // namespace nv::egui
