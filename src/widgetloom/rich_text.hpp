#pragma once

#include <optional>
#include <string_view>

#include "widgetloom/style.hpp"

namespace nv::egui::widgets {

// A borrowed styled span. Pass a span of RichText values to label() for one item.
class RichText {
  public:
    [[nodiscard]] static RichText new_(std::string_view text) noexcept { return RichText(text); }

    RichText& color(Color32 foreground) noexcept {
        color_ = foreground;
        return *this;
    }
    RichText& background_color(Color32 background) noexcept {
        background_ = background;
        return *this;
    }
    RichText& size(float points) noexcept {
        size_ = points;
        return *this;
    }
    RichText& strong() noexcept {
        strong_ = true;
        return *this;
    }
    RichText& italics() noexcept {
        italic_ = true;
        return *this;
    }
    RichText& monospace() noexcept {
        monospace_ = true;
        return *this;
    }

    [[nodiscard]] std::string_view text() const noexcept { return text_; }
    [[nodiscard]] std::optional<Color32> foreground() const noexcept { return color_; }
    [[nodiscard]] std::optional<Color32> background() const noexcept { return background_; }
    [[nodiscard]] float font_size() const noexcept { return size_; }
    [[nodiscard]] bool is_strong() const noexcept { return strong_; }
    [[nodiscard]] bool is_italic() const noexcept { return italic_; }
    [[nodiscard]] bool is_monospace() const noexcept { return monospace_; }

  private:
    explicit RichText(std::string_view text) noexcept : text_(text) {}

    std::string_view text_;
    std::optional<Color32> color_;
    std::optional<Color32> background_;
    float size_ = 0;
    bool strong_ = false;
    bool italic_ = false;
    bool monospace_ = false;
};

} // namespace nv::egui::widgets

namespace nv::egui {
using widgets::RichText;
} // namespace nv::egui
