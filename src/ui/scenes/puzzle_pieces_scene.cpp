#include "puzzle_pieces_scene.hpp"

#include <algorithm>
#include <ranges>
#include <string_view>

#include <imgui.h>
#include <rlImGui.h>

#include "../../app/events.hpp"
#include "../../domain/piece_colors.hpp"
#include "../piece_view_helpers.hpp"

namespace {
    constexpr ImGuiWindowFlags kFullscreenFlags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNav;

    int rotationDegrees(const RUL0::Rotation r) {
        switch (r) {
        case RUL0::Rotation::ROT_90:
            return 90;
        case RUL0::Rotation::ROT_180:
            return 180;
        case RUL0::Rotation::ROT_270:
            return 270;
        default:
            return 0;
        }
    }

    bool hasRequestedTransform(const viewer::PieceView& piece) {
        return piece.copyFrom != 0 ||
            (piece.requestedTransform.rotate != RUL0::Rotation::NONE &&
             piece.requestedTransform.rotate != RUL0::Rotation::ROT_0) ||
            piece.requestedTransform.transpose ||
            piece.requestedTransform.translate.initialized;
    }

    bool transformsDiffer(const RUL0::TransformSpec& a, const RUL0::TransformSpec& b) {
        return a.copyFrom != b.copyFrom ||
            a.rotate != b.rotate ||
            a.transpose != b.transpose ||
            a.translate.initialized != b.translate.initialized ||
            a.translate.x != b.translate.x ||
            a.translate.z != b.translate.z;
    }
}

namespace viewer {
    PuzzlePiecesScene::PuzzlePiecesScene(rlge::Runtime& r, PuzzlePieceApplication* app)
        : rlge::Scene(r)
          , app_(app) {}

    void PuzzlePiecesScene::enter() {
        camera_ = rlge::Camera2DController();
        setSingleView(camera_);
        pieces_.clear();
        filteredIndices_.clear();
        errors_.clear();
        searchBuf_.fill('\0');
        selectedIndex_ = 0;

        if (app_ && app_->loadedPieces()) {
            const auto& res = *app_->loadedPieces();
            pieces_ = res.pieces;
            errors_ = res.errors;
        }
        rebuildFiltered_();
    }

    void PuzzlePiecesScene::resume() {
        Scene::resume();
        setSingleView(camera_);
    }

    void PuzzlePiecesScene::draw() {
        rlImGuiBegin();

        const ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.f, 24.f));
        if (ImGui::Begin("Puzzle Pieces", nullptr, kFullscreenFlags)) {
            const size_t filesScanned = app_ ? app_->files().size() : 0;
            drawStats_(filesScanned);
            drawErrors_();
            ImGui::Separator();

            ImGui::Columns(2, nullptr, false);

            drawListPanel_();
            ImGui::NextColumn();
            drawDetailPanel_();
            ImGui::Columns(1);
        }
        ImGui::End();
        ImGui::PopStyleVar();

        rlImGuiEnd();
    }

    void PuzzlePiecesScene::drawStats_(const size_t filesScanned) const {
        ImGui::Text("Puzzle pieces: %zu", pieces_.size());
        ImGui::Text("Plugin files scanned: %zu", filesScanned);
    }

    void PuzzlePiecesScene::drawErrors_() const {
        if (errors_.empty()) {
            return;
        }
        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.f, 0.35f, 0.35f, 1.f), "Some RUL0 entries could not be read:");
        for (const auto& err : errors_) {
            ImGui::TextWrapped(" - %s", err.c_str());
        }
    }

    void PuzzlePiecesScene::drawListPanel_() {
        ImGui::BeginChild("PieceList", ImVec2(0, 0), true);
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##search", "Search ID or name...", searchBuf_.data(), searchBuf_.size())) {
            rebuildFiltered_();
        }
        ImGui::Separator();

        if (pieces_.empty()) {
            ImGui::TextUnformatted("No puzzle pieces were found in the scanned plugin files.");
        }
        else {
            const size_t count = filteredIndices_.empty() ? pieces_.size() : filteredIndices_.size();
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(count));
            while (clipper.Step()) {
                for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                    const size_t idx = filteredIndices_.empty()
                                           ? static_cast<size_t>(row)
                                           : filteredIndices_[row];
                    const bool selected = idx == selectedIndex_;
                    const auto& piece = pieces_[idx];
                    if (ImGui::Selectable(piece.view.shortDescription.c_str(), selected)) {
                        selectedIndex_ = idx;
                    }
                }
            }
        }
        ImGui::EndChild();
    }

    void PuzzlePiecesScene::drawDetailPanel_() {
        ImGui::BeginChild("PieceDetail", ImVec2(0, 0), true, ImGuiWindowFlags_AlwaysVerticalScrollbar);
        const PuzzlePieceEntry* selected = selectedPiece_();
        if (!selected) {
            ImGui::TextUnformatted("Select a puzzle piece to see its details.");
        }
        else {
            ImGui::Text("ID: 0x%08X", selected->view.id);
            const std::string source = selected->sourceFile.string();
            ImGui::TextWrapped("Source: %s", source.c_str());
            if (ImGui::Button("View 3D preview")) {
                gameEvents().enqueue(PreviewRequested{
                    .sourceFile = selected->sourceFile,
                    .piece = selected->view
                });
            }
            ImGui::Separator();

            drawTransformInfo_(selected->view);
            ImGui::Separator();
            ImGui::TextUnformatted("Origin (required checktypes):");
            if (selected->view.originFound) {
                ImGui::Text(" - Row: %zu, Col: %zu", selected->view.originRow, selected->view.originCol);
            }
            else {
                ImGui::TextUnformatted(" - Not found");
            }
            ImGui::Separator();
            drawCellLayout_(selected->view);
            ImGui::Separator();
            ImGui::TextWrapped("%s", selected->view.fullDetail.c_str());
        }
        ImGui::EndChild();
    }

    void PuzzlePiecesScene::drawCellLayout_(const PieceView& piece) {
        const ui::GridSize size = ui::gridSize(piece);
        if (size.empty()) {
            ImGui::TextUnformatted("Cell layout: not provided in the RUL0 entry.");
            return;
        }
        ui::drawCellLayoutGrid(piece, size);
    }

    void PuzzlePiecesScene::drawTransformInfo_(const PieceView& piece) const {
        ImGui::TextUnformatted("Transforms:");
        const bool hasRequested = hasRequestedTransform(piece);
        if (!hasRequested) {
            ImGui::TextUnformatted(" - None");
            return;
        }
        if (piece.copyFrom != 0) {
            ImGui::Text(" - CopyFrom: 0x%08X", piece.copyFrom);
        }
        if (piece.requestedTransform.rotate != RUL0::Rotation::NONE &&
            piece.requestedTransform.rotate != RUL0::Rotation::ROT_0) {
            ImGui::Text(" - Rotate: %d deg", rotationDegrees(piece.requestedTransform.rotate));
        }
        if (piece.requestedTransform.transpose) {
            ImGui::TextUnformatted(" - Transpose: yes");
        }
        if (piece.requestedTransform.translate.initialized) {
            ImGui::Text(" - Translate: (%u, %u)",
                        piece.requestedTransform.translate.x,
                        piece.requestedTransform.translate.z);
        }

        if (transformsDiffer(piece.requestedTransform, piece.appliedTransform)) {
            ImGui::TextUnformatted("Applied:");
            if (piece.appliedTransform.copyFrom != 0) {
                ImGui::Text(" - CopyFrom: 0x%08X", piece.appliedTransform.copyFrom);
            }
            if (piece.appliedTransform.rotate != RUL0::Rotation::NONE &&
                piece.appliedTransform.rotate != RUL0::Rotation::ROT_0) {
                ImGui::Text(" - Rotate: %d deg", rotationDegrees(piece.appliedTransform.rotate));
            }
            if (piece.appliedTransform.transpose) {
                ImGui::TextUnformatted(" - Transpose: yes");
            }
            if (piece.appliedTransform.translate.initialized) {
                ImGui::Text(" - Translate: (%u, %u)",
                            piece.appliedTransform.translate.x,
                            piece.appliedTransform.translate.z);
            }
        }
    }

    const PuzzlePieceEntry* PuzzlePiecesScene::selectedPiece_() const {
        if (pieces_.empty()) {
            return nullptr;
        }
        const size_t clamped = std::min(selectedIndex_, pieces_.size() - 1);
        return &pieces_[clamped];
    }

    void PuzzlePiecesScene::rebuildFiltered_() {
        filteredIndices_.clear();
        const std::string needle = ui::toLowerCopy(std::string_view(searchBuf_.data()));

        if (needle.empty()) {
            // Keep selection when clearing the search.
            if (!pieces_.empty()) {
                selectedIndex_ = std::min(selectedIndex_, pieces_.size() - 1);
            }
        }
        else {
            for (size_t i = 0; i < pieces_.size(); ++i) {
                const auto& p = pieces_[i];
                const std::string hay = ui::toLowerCopy(p.view.shortDescription);

                if (hay.find(needle) != std::string::npos) {
                    filteredIndices_.push_back(i);
                }
            }
        }
        if (!filteredIndices_.empty()) {
            selectedIndex_ = filteredIndices_.front();
        }
        else if (!pieces_.empty()) {
            selectedIndex_ = 0;
        }
    }
} // namespace viewer
