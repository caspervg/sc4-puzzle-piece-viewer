#include "puzzle_pieces_scene.hpp"

#include <algorithm>
#include <format>
#include <ranges>

#include <imgui.h>
#include <rlImGui.h>

#include "../../app/events.hpp"
#include "../../domain/piece_colors.hpp"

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
            ImGui::Text("Puzzle pieces: %zu", pieces_.size());
            ImGui::Text("Plugin files scanned: %zu", filesScanned);

            if (!errors_.empty()) {
                ImGui::Separator();
                ImGui::TextColored(ImVec4(1.f, 0.35f, 0.35f, 1.f), "Some RUL0 entries could not be read:");
                for (const auto& err : errors_) {
                    ImGui::TextWrapped(" - %s", err.c_str());
                }
            }

            ImGui::Separator();

            ImGui::Columns(2, nullptr, false);

            ImGui::BeginChild("PieceList", ImVec2(0, 0), true);
            ImGui::SetNextItemWidth(-1);
            if (ImGui::InputTextWithHint("##search", "Search ID or name...", searchBuf_.data(), searchBuf_.size())) {
                rebuildFiltered_();
                selectedIndex_ = 0;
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

            ImGui::NextColumn();

            ImGui::BeginChild("PieceDetail", ImVec2(0, 0), true, ImGuiWindowFlags_AlwaysVerticalScrollbar);
            if (pieces_.empty()) {
                ImGui::TextUnformatted("Select a puzzle piece to see its details.");
            }
            else {
                selectedIndex_ = std::min(selectedIndex_, pieces_.size() - 1);
                const auto& selected = pieces_[selectedIndex_];
                ImGui::Text("ID: 0x%08X", selected.view.id);
                const std::string source = selected.sourceFile.string();
                ImGui::TextWrapped("Source: %s", source.c_str());
                if (ImGui::Button("View 3D preview")) {
                    gameEvents().enqueue(PreviewRequested{
                        .sourceFile = selected.sourceFile,
                        .piece = selected.view
                    });
                }
                ImGui::Separator();

                const auto& piece = selected.view;
                if (piece.cellLayout.empty()) {
                    ImGui::TextUnformatted("Cell layout: not provided in the RUL0 entry.");
                }
                else {
                    const size_t rows = piece.cellLayout.size();
                    size_t cols = 0;
                    for (const auto& row : piece.cellLayout) {
                        cols = std::max(cols, row.size());
                    }

                    constexpr auto kCellSize = 28.0f;
                    constexpr auto kCellPadding = 4.0f;
                    const float gridHeight = static_cast<float>(rows) * (kCellSize + kCellPadding) + kCellPadding;
                    const float gridWidth = static_cast<float>(cols) * (kCellSize + kCellPadding) + kCellPadding;
                    const float gridWindowHeight = gridHeight + ImGui::GetTextLineHeightWithSpacing() * 2.0f;

                    ImGui::Text("Cell layout: %zu rows x %zu cols", rows, cols);
                    ImGui::BeginChild("PieceGridView", ImVec2(0, gridWindowHeight), false,
                                      ImGuiWindowFlags_AlwaysHorizontalScrollbar |
                                      ImGuiWindowFlags_AlwaysVerticalScrollbar);
                    const ImVec2 origin = ImGui::GetCursorScreenPos();
                    auto* drawList = ImGui::GetWindowDrawList();
                    const ImU32 borderColor = ImGui::GetColorU32(ImGuiCol_Border);

                    for (size_t row = 0; row < rows; ++row) {
                        const auto& rowStr = piece.cellLayout[row];
                        for (size_t col = 0; col < cols; ++col) {
                            const char symbol = col < rowStr.size() ? rowStr[col] : ' ';
                            const float x0 = origin.x + kCellPadding + static_cast<float>(col) * (kCellSize +
                                kCellPadding);
                            const float y0 = origin.y + kCellPadding + static_cast<float>(row) * (kCellSize +
                                kCellPadding);
                            const ImVec2 min(x0, y0);
                            const ImVec2 max(x0 + kCellSize, y0 + kCellSize);

                            const bool filled = symbol != ' ' && symbol != '0';
                            const ImU32 fillColor = filled
                                                        ? ui::symbolColor(piece, symbol, col + row * cols)
                                                        : ImGui::GetColorU32(ImGuiCol_FrameBg);
                            drawList->AddRectFilled(min, max, fillColor, 4.0f);
                            drawList->AddRect(min, max, borderColor, 4.0f);

                            if (filled) {
                                const char text[2]{symbol, '\0'};
                                const ImVec2 textSize = ImGui::CalcTextSize(text);
                                drawList->AddText(ImVec2(min.x + (kCellSize - textSize.x) * 0.5f,
                                                         min.y + (kCellSize - textSize.y) * 0.5f),
                                                  ImGui::GetColorU32(ImGuiCol_Text), text);
                            }
                        }
                    }

                    ImGui::Dummy(ImVec2(gridWidth, gridWindowHeight));
                    ImGui::EndChild();
                }

                ImGui::Separator();
                ImGui::TextWrapped("%s", selected.view.fullDetail.c_str());
            }
            ImGui::EndChild();

            ImGui::Columns(1);
        }
        ImGui::End();
        ImGui::PopStyleVar();

        rlImGuiEnd();
    }

    void PuzzlePiecesScene::rebuildFiltered_() {
        filteredIndices_.clear();
        const std::string needleRaw(searchBuf_.data());
        std::string needle = needleRaw;
        std::ranges::transform(needle, needle.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });

        if (needle.empty()) {
            filteredIndices_.clear();
        }
        else {
            for (size_t i = 0; i < pieces_.size(); ++i) {
                const auto& p = pieces_[i];
                std::string hay = p.view.shortDescription;
                std::ranges::transform(hay, hay.begin(), [](unsigned char c) {
                    return static_cast<char>(std::tolower(c));
                });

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
