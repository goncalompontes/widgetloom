#include "widgetloom/ui.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <functional>

#include "imgui_internal.h"
#include "widgetloom/slice.hpp"

namespace nv::egui {

namespace {

namespace native = imgui_fork;

struct Position {
    sus::usize span{};
    std::size_t offset = 0;
};

template <typename Fn>
void visit_line(const sus::Slice<RichText>& spans, Position& at, Fn visit) noexcept {
    while (at.span < spans.len()) {
        const auto& run = spans[at.span];
        const auto tail = run.text().substr(at.offset);
        const auto newline = tail.find('\n');
        const auto text = tail.substr(0, newline);
        if (!text.empty())
            std::invoke(visit, run, text);
        if (newline != std::string_view::npos) {
            at.offset += newline + 1;
            return;
        }
        at.span += 1u;
        at.offset = 0;
    }
}

[[nodiscard]] float font_size(const RichText& run, float fallback) noexcept {
    const float size = run.font_size();
    return size > 0 && std::isfinite(size) ? size : fallback;
}

[[nodiscard]] float width_of(native::ImFont& font, std::string_view text, float size) noexcept {
    return font.CalcTextSizeA(size, FLT_MAX, 0, text.data(), text.data() + text.size()).x;
}

template <typename Fn> void visit_glyphs(std::string_view text, Fn visit) noexcept {
    while (!text.empty()) {
        unsigned int codepoint = 0;
        const auto consumed =
            native::ImTextCharFromUtf8(&codepoint, text.data(), text.data() + text.size());
        const auto count = std::clamp<std::size_t>(
            consumed > 0 ? static_cast<std::size_t>(consumed) : 1, 1, text.size());
        std::invoke(visit, text.substr(0, count));
        text.remove_prefix(count);
    }
}

[[nodiscard]] float cell_width(native::ImFont& font, float size) noexcept {
    const auto* m = font.FindGlyph('M');
    const auto advance = m ? m->AdvanceX : font.FallbackAdvanceX;
    return std::max(1.0F, advance * size / font.FontSize);
}

[[nodiscard]] float extra_width(const RichText& run, float size) noexcept {
    return (run.is_strong() ? 1.0F : 0.0F) + (run.is_italic() ? size * 0.18F : 0.0F);
}

[[nodiscard]] float run_width(const RichText& run, std::string_view text, native::ImFont& font,
                              float size) noexcept {
    float width = 0;
    if (run.is_monospace()) {
        const float cell = cell_width(font, size);
        visit_glyphs(text, [cell, &width](std::string_view) noexcept { width += cell; });
    } else {
        width = width_of(font, text, size);
    }
    return width + extra_width(run, size);
}

[[nodiscard]] Vec2 measure_line(const sus::Slice<RichText>& spans, Position& at,
                                native::ImFont& font, float fallback) noexcept {
    Vec2 result{0, fallback};
    visit_line(spans, at,
               [&font, fallback, &result](const RichText& run, std::string_view text) noexcept {
                   const float size = font_size(run, fallback);
                   result.x += run_width(run, text, font, size);
                   result.y = std::max(result.y, size);
               });
    return result;
}

void draw_glyph_run(native::ImDrawList& draw, native::ImFont& font, const RichText& run,
                    std::string_view text, Pos2 pos, float size, native::ImU32 color) noexcept {
    const int first = draw.VtxBuffer.Size;
    const auto paint = [&draw, &font, size, color, &run](std::string_view item, Pos2 at) noexcept {
        draw.AddText(&font, size, at, color, item.data(), item.data() + item.size());
        if (run.is_strong()) {
            at.x += 1;
            draw.AddText(&font, size, at, color, item.data(), item.data() + item.size());
        }
    };
    if (run.is_monospace()) {
        const float cell = cell_width(font, size);
        float x = pos.x;
        visit_glyphs(text, [&paint, &font, size, cell, pos, &x](std::string_view glyph) noexcept {
            const float offset = (cell - width_of(font, glyph, size)) * 0.5F;
            paint(glyph, {x + offset, pos.y});
            x += cell;
        });
    } else {
        paint(text, pos);
    }

    if (run.is_italic()) {
        const float floor = pos.y + size;
        for (int i = first; i < draw.VtxBuffer.Size; ++i) {
            auto& vertex = draw.VtxBuffer[i];
            vertex.pos.x += std::clamp(floor - vertex.pos.y, 0.0F, size) * 0.18F;
        }
    }
}

void draw_line(const sus::Slice<RichText>& spans, Position& at, native::ImFont& font,
               float fallback, Pos2 pos, float height) noexcept {
    auto& draw = *ImGui::GetWindowDrawList();
    visit_line(spans, at,
               [&draw, &font, fallback, height, &pos](const RichText& run,
                                                      std::string_view text) noexcept {
                   const float size = font_size(run, fallback);
                   const float width = run_width(run, text, font, size);
                   if (const auto background = run.background()) {
                       draw.AddRectFilled(pos, {pos.x + width, pos.y + height},
                                          ImGui::GetColorU32(detail::native_color(*background)));
                   }
                   const auto foreground = run.foreground();
                   const auto color = foreground
                                          ? ImGui::GetColorU32(detail::native_color(*foreground))
                                          : ImGui::GetColorU32(native::ImGuiCol_Text);
                   const float baseline = (height - size) * (font.Ascent / font.FontSize);
                   draw_glyph_run(draw, font, run, text, {pos.x, pos.y + baseline}, size, color);
                   pos.x += width;
               });
}

} // namespace

Response Ui::label(const RichText& text) const noexcept { return label(std::span(&text, 1)); }

Response Ui::label(std::span<const RichText> spans) const noexcept {
    check_frame();
    if (ImGui::GetCurrentWindowRead()->SkipItems || spans.empty())
        return {};

    const auto runs = detail::as_slice(spans);
    auto& font = *ImGui::GetFont();
    const auto text_style = style().override_text_style.value_or(TextStyle::body);
    const float fallback = ImGui::GetFontSize() *
                           std::max(0.01F, style().text_scales[static_cast<unsigned>(text_style)]);
    Vec2 size{};
    Position at;
    while (at.span < runs.len()) {
        const auto line = measure_line(runs, at, font, fallback);
        size.x = std::max(size.x, line.x);
        size.y += line.y;
    }

    const auto origin = ImGui::GetCursorScreenPos();
    const native::ImRect bounds(origin, {origin.x + size.x, origin.y + size.y});
    ImGui::ItemSize(size);
    if (ImGui::ItemAdd(bounds, 0)) {
        Position scan, paint;
        float y = origin.y;
        while (scan.span < runs.len()) {
            const auto line = measure_line(runs, scan, font, fallback);
            draw_line(runs, paint, font, fallback, {origin.x, y}, line.y);
            y += line.y;
        }
    }
    return read_item({}, false, Sense::hover());
}

} // namespace nv::egui
