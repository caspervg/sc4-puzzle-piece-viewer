#include "loading_scene.hpp"

#include <format>

#include <imgui.h>
#include <rlImGui.h>

#include "../events.hpp"

namespace {
    constexpr ImGuiWindowFlags kFullscreenFlags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNav;
}

namespace viewer {
    LoadingScene::LoadingScene(rlge::Runtime& r, PuzzlePieceApplication* app)
        : rlge::Scene(r)
          , app_(app) {}

    void LoadingScene::enter() {
        camera_ = rlge::Camera2DController();
        setSingleView(camera_);
    }

    void LoadingScene::draw() {
        auto progress = app_->snapshot();

        rlImGuiBegin();

        const ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.f, 24.f));
        if (ImGui::Begin("Loading", nullptr, kFullscreenFlags)) {
            ImGui::TextUnformatted("Loading SimCity 4 plugins...");

            const float fraction = progress.totalFiles > 0
                                       ? static_cast<float>(progress.processedFiles) / static_cast<float>(progress.
                                           totalFiles)
                                       : 0.0f;
            ImGui::ProgressBar(fraction, ImVec2(-1.0f, 0.0f),
                               progress.totalFiles > 0
                                   ? std::format("{} / {}", progress.processedFiles, progress.totalFiles).c_str()
                                   : "Scanning...");

            ImGui::Spacing();
            ImGui::Text("Entries indexed: %zu", progress.entriesIndexed);
            ImGui::Text("Errors: %zu", progress.errorCount);
            if (!progress.currentFile.empty()) {
                ImGui::Separator();
                ImGui::TextWrapped("Current file: %s", progress.currentFile.c_str());
            }
            if (progress.done) {
                ImGui::Separator();
                ImGui::TextUnformatted("Done.");
            }
        }
        ImGui::End();
        ImGui::PopStyleVar();

        rlImGuiEnd();
    }

    void LoadingScene::update(const float dt) {
        const auto progress = app_->snapshot();
        if (progress.done) {
            gameEvents().enqueue(LoadingComplete{
                progress.entriesIndexed,
                progress.errorCount,
                progress.totalFiles
            });
        }
    }
} // namespace viewer
