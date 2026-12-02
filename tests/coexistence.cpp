#include "widgetloom/widgetloom.hpp"

#include <imgui.h>

#include <cstdlib>

int main() {
    namespace fork = nv::imgui_fork::ImGui;
    auto* upstream_context = ImGui::CreateContext();
    auto* fork_context = fork::CreateContext();
    if (ImGui::GetCurrentContext() != upstream_context ||
        fork::GetCurrentContext() != fork_context) {
        return EXIT_FAILURE;
    }

    ImGui::GetStyle().Alpha = 0.5F;
    auto& io = fork::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {360.0F, 240.0F};
    unsigned char* pixels = nullptr;
    int width = 0;
    int height = 0;
    io.Fonts->GetTexDataAsAlpha8(&pixels, &width, &height);

    fork::NewFrame();
    bool drew = false;
    (void)nv::egui::Window::new_("Fork").show(*fork_context, [&drew](nv::egui::Ui& ui) noexcept {
        drew = ui.available_width() > 0.0F;
        (void)ui.label("Fork context");
    });
    fork::Render();

    const bool independent = drew && fork::GetStyle().Alpha == 1.0F &&
                             ImGui::GetStyle().Alpha == 0.5F && ImGui::GetFrameCount() == 0;
    fork::DestroyContext(fork_context);
    const bool upstream_survived = ImGui::GetCurrentContext() == upstream_context;
    ImGui::DestroyContext(upstream_context);
    return independent && upstream_survived ? EXIT_SUCCESS : EXIT_FAILURE;
}
