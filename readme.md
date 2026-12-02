# Widgetloom

Widgetloom is a C++ remake of the API and interaction patterns of [Rust egui](https://github.com/emilk/egui), built on [Dear ImGui](https://github.com/ocornut/imgui). It provides closure-based layouts, widget builders, interaction responses, themes, and frame-local or persistent UI state.

```cpp
#include <widgetloom/widgetloom.hpp>

void draw_controls(widgetloom::NativeContext& context, bool& show_details)
{
    (void)widgetloom::Window::new_("Preferences").show(
        context, [&show_details](widgetloom::Ui& ui) {
            (void)ui.checkbox(show_details, "Show details");
        });
}
```

Call the drawing function between the native Dear ImGui `NewFrame()` and `Render()` calls. Use the fork's native context from `nv::imgui_fork::ImGui`. Widgetloom's fork supplies layout and styling operations and uses distinct symbols so it can coexist with stock Dear ImGui.

## Build and test

Use Meson 1.3 or newer, Ninja, and a compiler with C++23 standard library support.

```sh
CXX=clang++ meson setup build
meson test -C build --print-errorlogs
```

Set `-Dcoexistence_test=true` to fetch the pinned stock Dear ImGui revision and test both cores in one process. The default headless tests use vendored sources and need no display or network access.

## Use from Meson

Add Widgetloom as a subproject pinned to a Git commit. Link `dependency('widgetloom', fallback : 'widgetloom')` for the core. On Windows, link `dependency('widgetloom_win32_dx11', fallback : 'widgetloom')` to include the fork's Win32 and Direct3D 11 backends. Your app owns the window, graphics device, and frame loop.

## Third-party code

- [Dear ImGui fork](third_party/widgetloom_imgui/UPSTREAM.md) and its [MIT license](third_party/widgetloom_imgui/LICENSE.txt)
- [Subspace and fmt](third_party/subspace/UPSTREAM.md), with the [Apache-2.0](third_party/subspace/LICENSE) and [fmt MIT license](third_party/subspace/fmt/LICENSE) texts

The original Widgetloom wrapper has no separate license grant in this repository.
