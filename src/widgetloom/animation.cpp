#include "widgetloom/animation.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "imgui_internal.h"
#include "widgetloom/context.hpp"

namespace nv::egui::emath::easing {

float linear(float t) noexcept { return std::clamp(t, 0.0F, 1.0F); }

float quad_in_out(float t) noexcept {
    const float x = linear(t);
    const float y = 1.0F - x;
    return x < 0.5F ? 2.0F * x * x : 1.0F - 2.0F * y * y;
}

float cubic_in_out(float t) noexcept {
    const float x = linear(t);
    const float y = 1.0F - x;
    return x < 0.5F ? 4.0F * x * x * x : 1.0F - 4.0F * y * y * y;
}

float exponential_in_out(float t) noexcept {
    const float x = linear(t);
    if (x == 0.0F || x == 1.0F)
        return x;
    return x < 0.5F ? std::exp2(20.0F * x - 10.0F) * 0.5F
                    : 1.0F - std::exp2(10.0F - 20.0F * x) * 0.5F;
}

float back_in_out(float t) noexcept {
    const float x = linear(t);
    const float y = x < 0.5F ? 2.0F * x : 2.0F * (1.0F - x);
    constexpr float kOvershoot = 2.59491F;
    const float eased = y * y * ((kOvershoot + 1.0F) * y - kOvershoot) * 0.5F;
    return x < 0.5F ? eased : 1.0F - eased;
}

float elastic_in_out(float t) noexcept {
    const float x = linear(t);
    if (x == 0.0F || x == 1.0F)
        return x;
    constexpr float kPeriod = 2.0F * std::numbers::pi_v<float> / 4.5F;
    const float phase = std::sin((20.0F * x - 11.125F) * kPeriod);
    return x < 0.5F ? -std::exp2(20.0F * x - 10.0F) * phase * 0.5F
                    : std::exp2(10.0F - 20.0F * x) * phase * 0.5F + 1.0F;
}

float bounce_out(float t) noexcept {
    float x = linear(t);
    constexpr float kScale = 7.5625F;
    constexpr float kDenom = 2.75F;
    if (x < 1.0F / kDenom)
        return kScale * x * x;
    if (x < 2.0F / kDenom) {
        x -= 1.5F / kDenom;
        return kScale * x * x + 0.75F;
    }
    if (x < 2.5F / kDenom) {
        x -= 2.25F / kDenom;
        return kScale * x * x + 0.9375F;
    }
    x -= 2.625F / kDenom;
    return kScale * x * x + 0.984375F;
}

float bounce_in_out(float t) noexcept {
    const float x = linear(t);
    return x < 0.5F ? (1.0F - bounce_out(1.0F - 2.0F * x)) * 0.5F
                    : (1.0F + bounce_out(2.0F * x - 1.0F)) * 0.5F;
}

} // namespace nv::egui::emath::easing

namespace nv::egui {

namespace {

struct Animation {
    float from = 0;
    float target = 0;
    float value = 0;
    float elapsed = 0;
    float duration = 0;
    bool initialized = false;
    int last_frame = -1;

    void tick(float next, float time, float dt, bool eased) noexcept {
        if (!initialized || !(time > 0)) {
            initialized = true;
            from = target = value = next;
            elapsed = duration = 0;
            return;
        }
        if (next != target || (duration != time && value != target)) {
            from = value;
            target = next;
            duration = time;
            elapsed = 0;
        }
        if (value != target) {
            elapsed = std::min(duration, elapsed + dt);
            const float t = elapsed >= duration ? 1.0F : elapsed / duration;
            value = std::lerp(from, target, eased ? emath::easing::cubic_in_out(t) : t);
        }
    }
};

} // namespace

float Context::animate(NativeId id, float target, float time, bool eased,
                       sus::Option<float> explicit_dt) noexcept {
    if (!std::isfinite(target))
        return 0.0F;
    if (!std::isfinite(time))
        time = 0.0F;
    const int frame = native_->FrameCount;
    float dt = explicit_dt.unwrap_or(native_->IO.DeltaTime);
    if (!std::isfinite(dt) || dt < 0)
        dt = 0;
    float value = target;
    auto advance = [frame, target, time, dt, eased, use_explicit_dt = explicit_dt.is_some(),
                    &value](Animation& state) noexcept {
        const bool step = use_explicit_dt || state.last_frame != frame;
        state.tick(target, time, step ? dt : 0.0F, eased);
        state.last_frame = frame;
        value = state.value;
    };
    (void)edit_state<Animation>(id, 1, advance, StateLifetime::persistent);
    return value;
}

float Context::animate_bool(Id id, bool value) noexcept {
    return animate(hash_id(id), value ? 1.0F : 0.0F, style().animation_time, true, {});
}

float Context::animate_bool(Id id, bool value, float dt) noexcept {
    return animate(hash_id(id), value ? 1.0F : 0.0F, style().animation_time, true, sus::some(dt));
}

float Context::animate_value_with_time(Id id, float target, float time) noexcept {
    return animate(hash_id(id), target, time, false, {});
}

float Context::animate_value_with_time(Id id, float target, float time, float dt) noexcept {
    return animate(hash_id(id), target, time, false, sus::some(dt));
}

float Context::animate_collapsing(NativeId id, bool open, float time) noexcept {
    return animate(id, open ? 1.0F : 0.0F, time, true, {});
}

} // namespace nv::egui
