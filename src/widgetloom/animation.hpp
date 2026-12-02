#pragma once

namespace nv::egui::emath::easing {

[[nodiscard]] float linear(float t) noexcept;
[[nodiscard]] float quad_in_out(float t) noexcept;
[[nodiscard]] float cubic_in_out(float t) noexcept;
[[nodiscard]] float exponential_in_out(float t) noexcept;
[[nodiscard]] float back_in_out(float t) noexcept;
[[nodiscard]] float elastic_in_out(float t) noexcept;
[[nodiscard]] float bounce_out(float t) noexcept;
[[nodiscard]] float bounce_in_out(float t) noexcept;

} // namespace nv::egui::emath::easing
