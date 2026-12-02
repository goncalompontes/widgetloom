# Dear ImGui fork changes

This tree starts from Dear ImGui 1.91.5. See
[UPSTREAM.md](UPSTREAM.md) for its revision, license and vendored files.

| Files | Divergence | Reason |
|---|---|---|
| `imconfig.h` | Inherits `IMGUI_DISABLE_OBSOLETE_FUNCTIONS`, `IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS`, `IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS` and `IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS` from the original fork. | Preserve the fork configuration. |
| `imgui.h`, `imgui_internal.h`, four core `.cpp` files | Core declarations, definitions and globals live under `nv::imgui_fork`. System includes remain at global scope. The global placement new/delete overloads take the fork's distinct `ImNewWrapper` type. | Generate distinct linker symbols for the core, its data, and its helper functions while preserving upstream names within the fork namespace. |
| `imgui.h`, `imgui_internal.h`, `imgui.cpp` | Adds `ImGui::BeginLayoutGroup(bool horizontal)` and `ImGui::EndLayoutGroup()`. The layout group saves the parent's flow direction and starts a fresh line. Group teardown restores that saved setting, including during ImGui's stack recovery. | A nested row or column submits as one parent item. ImGui still sizes items and advances their layout. Ordinary groups keep their upstream behavior. |
| `imgui.h`, `imgui.cpp` | Adds `ImGui::GetWindowFontScale()`. | Let the wrapper restore the exact previous window font scale after drawing a heading or small label. |
| `imgui_widgets.cpp` | Initializes the empty-text placeholder passed to stb with a length of zero. | Avoid an uninitialized pointer-argument diagnostic on recent Clang. The resulting text edit is unchanged. |
| `imgui.h`, `imgui_widgets.cpp` | Adds opt-in, per-state widget fills, weak fills, borders, corner radii and foregrounds. Button, checkbox, radio, combo, drag, slider, text edit, selectable and framed tree headers select the visuals from their existing interaction state. Radio stays circular and multiline editor backgrounds use their native child palette. | Native rendering has the real held/hovered/popup-open state and can apply the selected foreground only during that widget's paint. Stock rendering remains the default. |
| `imgui.h`, `imgui.cpp` | Adds window/child shadows before decoration fill, using offset rounded silhouettes with distributed alpha. | Makes a scoped shadow possible without a backend or shadow texture. Blur is an approximation and obeys the window's outer clip. |
| `imgui_internal.h`, `imgui.cpp` | Keeps the preceding frame's navigation ID, active mouse button and accumulated drag distances. | Lets a response distinguish a focus edge or a drag crossing its threshold from generic activation without changing input routing. |
| `imgui.h`, `imgui_internal.h`, `imgui.cpp`, `imgui_draw.cpp`, `imgui_widgets.cpp` | Adds an opt-in checkbox mark thickness, navigation outline width and selected-row fill. The old checkmark signature delegates to the same default stroke. | Maps widget foreground and selection stroke widths and uses the selection background on idle selected rows. |
| `meson.build`, `UPSTREAM.md`, `FORK.md` | Provides a core static target and records provenance and divergences. | The wrapper and its fixtures can link without a platform or renderer backend. |
| `backends/imgui_impl_dx11.{cpp,h}`, `backends/imgui_impl_win32.{cpp,h}` | Places backend declarations and definitions in `nv::imgui_fork`. Windows SDK declarations and includes stay at global scope. | A standalone Windows application can use the vendored renderer and input backend with the fork core. |

Existing ImGui function signatures are unchanged within the fork namespace.
Upstream macros such as `IMGUI_CHECKVERSION()` resolve names in the caller's
scope. A caller using the macro for the fork can bring `nv::imgui_fork` names
into a local scope. The core-only build uses the bundled stb implementation.
The extracted fork includes the Win32 and DX11 backends.

The Win32 and DX11 backend sources include the fork header by relative path
so they can coexist with stock Dear ImGui. The coexistence fixture links both
cores and checks their context and style isolation.
