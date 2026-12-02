#pragma once

#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>

#include "widgetloom/containers.hpp"
#include "widgetloom/ui.hpp"

namespace nv::egui::widgets {

class Label {
  public:
    [[nodiscard]] static Label new_(std::string_view text) noexcept { return Label(text); }
    [[nodiscard]] static Label new_(RichText text) noexcept { return Label(text); }
    [[nodiscard]] static Label new_(std::span<const RichText> spans) noexcept {
        return Label(spans);
    }
    [[nodiscard]] Response draw(Ui& ui) const noexcept {
        return std::visit([&ui](const auto& value) noexcept { return ui.label(value); }, text_);
    }

  private:
    using Text = std::variant<std::string_view, RichText, std::span<const RichText>>;
    explicit Label(Text text) noexcept : text_(text) {}
    Text text_;
};

class Button {
  public:
    [[nodiscard]] static Button new_(const char* text) noexcept { return Button(text); }
    [[nodiscard]] Response draw(Ui& ui) const noexcept { return ui.draw_button(text_, size_); }

    Button& imgui_size(Vec2 size) noexcept {
        size_ = size;
        return *this;
    }

  private:
    explicit Button(const char* text) noexcept : text_(text) {}
    const char* text_;
    Vec2 size_{};
};

class Checkbox {
  public:
    [[nodiscard]] static Checkbox new_(bool& value, const char* text) noexcept {
        return Checkbox(value, text);
    }

    [[nodiscard]] Response draw(Ui& ui) const noexcept { return ui.checkbox(value_, text_); }

  private:
    Checkbox(bool& value, const char* text) noexcept : value_(value), text_(text) {}
    bool& value_;
    const char* text_;
};

class RadioButton {
  public:
    [[nodiscard]] static RadioButton new_(bool selected, const char* text) noexcept {
        return RadioButton(selected, text);
    }

    [[nodiscard]] Response draw(Ui& ui) const noexcept { return ui.radio(selected_, text_); }

  private:
    RadioButton(bool selected, const char* text) noexcept : selected_(selected), text_(text) {}
    bool selected_;
    const char* text_;
};

class Separator {
  public:
    [[nodiscard]] static Separator new_() noexcept { return {}; }
    [[nodiscard]] Response draw(Ui& ui) const noexcept { return ui.separator(); }
};

class TextEdit {
  public:
    [[nodiscard]] static TextEdit singleline(std::span<char> text) noexcept {
        return TextEdit(text, false);
    }
    [[nodiscard]] static TextEdit multiline(std::span<char> text) noexcept {
        return TextEdit(text, true);
    }

    TextEdit& imgui_label(const char* id) noexcept {
        id_ = id;
        return *this;
    }

    TextEdit& imgui_flags(imgui_fork::ImGuiInputTextFlags flags) noexcept {
        flags_ = flags;
        return *this;
    }

    [[nodiscard]] Response draw(Ui& ui) const noexcept {
        return ui.draw_text_edit(text_, id_, flags_, multiline_);
    }

  private:
    TextEdit(std::span<char> text, bool multiline) noexcept : text_(text), multiline_(multiline) {}
    std::span<char> text_;
    bool multiline_;
    const char* id_ = "##text_edit";
    imgui_fork::ImGuiInputTextFlags flags_ = 0;
};

class Slider {
    template <SliderScalar T> class Builder {
      public:
        Builder(T& value, RangeInclusive<T> range) noexcept : value_(value), range_(range) {}

        Builder& text(const char* label) noexcept {
            label_ = label;
            return *this;
        }

        Builder& imgui_style(ImguiScalarStyle style) noexcept {
            style_ = style;
            return *this;
        }

        Builder& prefix(std::string_view prefix) noexcept {
            style_.prefix = prefix;
            return *this;
        }

        Builder& suffix(std::string_view suffix) noexcept {
            style_.suffix = suffix;
            return *this;
        }

        // As in egui's suffix(), whitespace is supplied by the caller.
        Builder& unit(std::string_view text) noexcept { return suffix(text); }

        [[nodiscard]] Response draw(Ui& ui) const noexcept {
            using Native = detail::NativeScalar<T>;
            auto value = static_cast<Native>(value_);
            const auto min = static_cast<Native>(range_.min);
            const auto max = static_cast<Native>(range_.max);
            const auto response =
                ui.draw_slider(label_, detail::scalar_data_type<T>(), &value, {&min, &max}, style_);
            if (response.changed()) {
                value_ = static_cast<T>(value);
            }
            return response;
        }

      private:
        T& value_;
        RangeInclusive<T> range_;
        const char* label_ = "##slider";
        ImguiScalarStyle style_{};
    };

  public:
    template <SliderScalar T>
    [[nodiscard]] static auto new_(T& value,
                                   RangeInclusive<std::type_identity_t<T>> range) noexcept {
        return Builder<T>(value, range);
    }

    template <SliderScalar T>
    [[nodiscard]] static auto new_(T& value, std::type_identity_t<T> min,
                                   std::type_identity_t<T> max) noexcept {
        return new_(value, {min, max});
    }
};

class DragValue {
    template <DragScalar T> class Builder {
      public:
        explicit Builder(T& value) noexcept : value_(value) {}

        Builder& range(RangeInclusive<T> range) noexcept {
            range_ = range;
            return *this;
        }

        Builder& range(T min, T max) noexcept { return range({min, max}); }

        Builder& speed(float speed) noexcept {
            speed_ = speed;
            return *this;
        }

        Builder& imgui_label(const char* label) noexcept {
            label_ = label;
            return *this;
        }

        Builder& imgui_style(ImguiScalarStyle style) noexcept {
            style_ = style;
            return *this;
        }

        Builder& prefix(std::string_view prefix) noexcept {
            style_.prefix = prefix;
            return *this;
        }

        Builder& suffix(std::string_view suffix) noexcept {
            style_.suffix = suffix;
            return *this;
        }

        [[nodiscard]] Response draw(Ui& ui) const noexcept {
            using Native = detail::NativeScalar<T>;
            auto value = static_cast<Native>(value_);
            const auto min = range_ ? static_cast<Native>(range_->min) : Native{};
            const auto max = range_ ? static_cast<Native>(range_->max) : Native{};
            const Ui::ScalarBounds bounds =
                range_ ? Ui::ScalarBounds{&min, &max} : Ui::ScalarBounds{};
            const auto response =
                ui.draw_drag(label_, detail::scalar_data_type<T>(), &value, bounds, speed_, style_);
            if (response.changed()) {
                value_ = static_cast<T>(value);
            }
            return response;
        }

      private:
        T& value_;
        std::optional<RangeInclusive<T>> range_;
        float speed_ = 1.0F;
        const char* label_ = "##drag";
        ImguiScalarStyle style_{};
    };

  public:
    template <DragScalar T> [[nodiscard]] static auto new_(T& value) noexcept {
        return Builder<T>(value);
    }
};

using containers::ComboBox;

} // namespace nv::egui::widgets

namespace nv::egui {

using widgets::Button;
using widgets::Checkbox;
using widgets::DragValue;
using widgets::Label;
using widgets::RadioButton;
using widgets::Separator;
using widgets::Slider;
using widgets::TextEdit;

} // namespace nv::egui
