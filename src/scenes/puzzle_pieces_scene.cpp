#include "puzzle_pieces_scene.hpp"

#include <algorithm>
#include <format>
#include <cmath>

#include <imgui.h>
#include <ranges>
#include <rlImGui.h>
#include <raylib.h>
#include <rlgl.h>

#include "DBPFReader.h"
#include "../rul0_utils.hpp"
#include "../render_target.hpp"
#include "../events.hpp"

namespace {
    constexpr ImGuiWindowFlags kFullscreenFlags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNav;

    constexpr auto kCellSize = 28.0f;
    constexpr auto kCellPadding = 4.0f;
    const ImU32 kStartMarkerColor = ImColor(0.98f, 0.82f, 0.25f);
    const ImU32 kNoTileColor = ImColor(0.66f, 0.66f, 0.66f);
    const ImU32 kSpecialTileColor = ImColor(0.50f, 0.50f, 0.50f);

    bool IsCellFilled(const char symbol) {
        return symbol != ' ' && symbol != '0' && symbol != '.';
    }

    bool IsStartMarker(const char symbol) {
        return symbol == '^' || symbol == '<';
    }

    bool IsNoTileMarker(const char symbol) {
        return symbol == '.';
    }

    bool IsSpecialTileMarker(const char symbol) {
        return symbol == '+';
    }

    Color ToRaylibColor(ImU32 color) {
        const ImVec4 asFloat = ImGui::ColorConvertU32ToFloat4(color);
        return {
            static_cast<unsigned char>(asFloat.x * 255.0f),
            static_cast<unsigned char>(asFloat.y * 255.0f),
            static_cast<unsigned char>(asFloat.z * 255.0f),
            static_cast<unsigned char>(asFloat.w * 255.0f)
        };
    }

    const char* NetworkTypeLabel(const RUL0::NetworkType type) {
        using R = RUL0::NetworkType;
        switch (type) {
        case R::ROAD:
            return "Road";
        case R::RAIL:
            return "Rail";
        case R::HIGHWAY:
            return "Highway";
        case R::STREET:
            return "Street";
        case R::PIPE:
            return "Pipe";
        case R::POWERLINE:
            return "Powerline";
        case R::AVENUE:
            return "Avenue";
        case R::SUBWAY:
            return "Subway";
        case R::LIGHT_RAIL:
            return "Light rail";
        case R::MONORAIL:
            return "Monorail";
        case R::ONE_WAY_ROAD:
            return "One-way road";
        case R::DIRT_ROAD:
            return "Dirt road";
        case R::GROUND_HIGHWAY:
            return "Ground highway";
        default:
            return "Unknown network";
        }
    }

    ImU32 NetworkColor(const RUL0::NetworkType type, const size_t index) {
        using R = RUL0::NetworkType;
        switch (type) {
        case R::ROAD:
            return ImColor(0.89f, 0.55f, 0.21f);
        case R::RAIL:
            return ImColor(0.26f, 0.52f, 0.96f);
        case R::HIGHWAY:
            return ImColor(0.86f, 0.19f, 0.29f);
        case R::STREET:
            return ImColor(0.48f, 0.48f, 0.48f);
        case R::PIPE:
            return ImColor(0.21f, 0.62f, 0.75f);
        case R::POWERLINE:
            return ImColor(0.95f, 0.82f, 0.29f);
        case R::AVENUE:
            return ImColor(0.21f, 0.65f, 0.42f);
        case R::SUBWAY:
            return ImColor(0.57f, 0.32f, 0.60f);
        case R::LIGHT_RAIL:
            return ImColor(0.55f, 0.33f, 0.74f);
        case R::MONORAIL:
            return ImColor(0.78f, 0.40f, 0.68f);
        case R::ONE_WAY_ROAD:
            return ImColor(0.86f, 0.44f, 0.23f);
        case R::DIRT_ROAD:
            return ImColor(0.72f, 0.55f, 0.34f);
        case R::GROUND_HIGHWAY:
            return ImColor(0.82f, 0.28f, 0.28f);
        case R::NONE:
        default:
            const float hue = std::fmod(static_cast<float>(index) * 0.16f, 1.0f);
            return ImColor::HSV(hue, 0.55f, 0.90f);
        }
    }

    ImU32 BlendNetworkColors(const std::vector<viewer::CheckTypeNetworkView>& networks, const size_t indexHint) {
        if (networks.empty()) {
            return NetworkColor(RUL0::NetworkType::NONE, indexHint);
        }
        if (networks.size() == 1) {
            return NetworkColor(networks.front().networkType, indexHint);
        }

        ImVec4 accum{0.f, 0.f, 0.f, 0.f};
        for (size_t i = 0; i < networks.size(); ++i) {
            const auto color = NetworkColor(networks[i].networkType, i + indexHint);
            const auto rgba = ImGui::ColorConvertU32ToFloat4(color);
            accum.x += rgba.x;
            accum.y += rgba.y;
            accum.z += rgba.z;
            accum.w += rgba.w;
        }
        const auto count = static_cast<float>(networks.size());
        accum.x /= count;
        accum.y /= count;
        accum.z /= count;
        accum.w /= count;
        return ImGui::ColorConvertFloat4ToU32(accum);
    }

    ImU32 SymbolColor(const viewer::PieceView& piece, const char symbol, const size_t indexHint) {
        if (IsStartMarker(symbol)) {
            return kStartMarkerColor;
        }
        if (IsNoTileMarker(symbol)) {
            return kNoTileColor;
        }
        if (IsSpecialTileMarker(symbol)) {
            return kSpecialTileColor;
        }

        for (size_t i = 0; i < piece.checkTypes.size(); ++i) {
            const auto& check = piece.checkTypes[i];
            if (check.symbol == symbol) {
                return BlendNetworkColors(check.networks, i);
            }
        }
        return NetworkColor(RUL0::NetworkType::NONE, indexHint);
    }

    std::string DescribeNetwork(const viewer::CheckTypeNetworkView& net) {
        std::string description = NetworkTypeLabel(net.networkType);
        if (net.optional) {
            description += " (optional)";
        }
        if (net.check) {
            description += " (check)";
        }
        return description;
    }
}

namespace viewer {
    PuzzlePiecesScene::PuzzlePiecesScene(rlge::Runtime& r, PuzzlePieceApplication* app)
        : rlge::Scene(r)
          , app_(app) {}

    void PuzzlePiecesScene::enter() {
        camera_ = rlge::Camera2DController();
        setSingleView(camera_);
        loadPuzzlePieces_();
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
            ImGui::Text("RUL0 entries: %zu", rul0Files_.size());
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
                const auto& list = filteredIndices_;
                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(std::distance(list.begin(), list.end())));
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
                    gameEvents().enqueue(ViewPiece3D{
                        .sourceFile = selected.sourceFile,
                        .piece = selected.view
                    });
                }
                ImGui::Separator();
                drawPieceGrid_(selected.view);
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

    void PuzzlePiecesScene::loadPuzzlePieces_() {
        pieces_.clear();
        filteredIndices_.clear();
        rul0Files_.clear();
        errors_.clear();
        selectedIndex_ = 0;
        searchBuf_.fill('\0');

        if (app_ == nullptr) {
            return;
        }

        const auto& index = app_->tgiIndex();
        const auto it = index.find(DBPF::kRul0Tgi);
        if (it == index.end() || it->second.empty()) {
            return;
        }

        // Use only the latest RUL0 in load order (last path)
        const auto& path = it->second.back();
        rul0Files_.push_back(path);

        DBPF::Reader reader;
        if (!reader.LoadFile(path)) {
            errors_.push_back(std::format("Failed to load DBPF file: {}", path.string()));
            return;
        }

        auto record = reader.LoadRUL0();
        if (!record.has_value()) {
            errors_.push_back(std::format("Failed to parse RUL0 in {}: {}", path.string(), record.error().message));
            return;
        }

        auto views = BuildPieceViews(*record);
        for (auto& view : views) {
            pieces_.push_back(PuzzlePieceEntry{
                .sourceFile = path,
                .view = std::move(view)
            });
        }

        std::ranges::sort(pieces_, [](const PuzzlePieceEntry& a, const PuzzlePieceEntry& b) {
            if (a.view.id == b.view.id) {
                return a.sourceFile < b.sourceFile;
            }
            return a.view.id < b.view.id;
        });
        rebuildFiltered_();
    }

    void PuzzlePiecesScene::rebuildFiltered_() {
        filteredIndices_.clear();
        const std::string needleRaw(searchBuf_.data());
        std::string needle = needleRaw;
        std::ranges::transform(needle, needle.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        if (needle.empty()) {
            filteredIndices_.clear();
        } else {
            for (size_t i = 0; i < pieces_.size(); ++i) {
                const auto& p = pieces_[i];
                std::string hay = p.view.shortDescription;
                std::ranges::transform(hay, hay.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

                if (hay.find(needle) != std::string::npos) {
                    filteredIndices_.push_back(i);
                }
            }
        }
        if (!filteredIndices_.empty()) {
            selectedIndex_ = filteredIndices_.front();
        } else {
            selectedIndex_ = 0;
        }
    }

    void PuzzlePiecesScene::drawPieceGrid_(const PieceView& piece) {
        if (piece.cellLayout.empty()) {
            ImGui::TextUnformatted("Cell layout: not provided in the RUL0 entry.");
            return;
        }

        const size_t rows = piece.cellLayout.size();
        size_t cols = 0;
        for (const auto& row : piece.cellLayout) {
            cols = std::max(cols, row.size());
        }

        ImGui::Text("Cell layout: %zu rows x %zu cols", rows, cols);

        const float gridHeight = static_cast<float>(rows) * (kCellSize + kCellPadding) + kCellPadding;
        const float gridWidth = static_cast<float>(cols) * (kCellSize + kCellPadding) + kCellPadding;
        const float gridWindowHeight = gridHeight + ImGui::GetTextLineHeightWithSpacing() * 2.0f;

        ImGui::BeginChild("PieceGridView", ImVec2(0, gridWindowHeight), false,
                          ImGuiWindowFlags_AlwaysHorizontalScrollbar | ImGuiWindowFlags_AlwaysVerticalScrollbar);
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        auto* drawList = ImGui::GetWindowDrawList();
        const ImU32 borderColor = ImGui::GetColorU32(ImGuiCol_Border);

        for (size_t row = 0; row < rows; ++row) {
            const auto& rowStr = piece.cellLayout[row];
            for (size_t col = 0; col < cols; ++col) {
                const char symbol = col < rowStr.size() ? rowStr[col] : ' ';
                const float x0 = origin.x + kCellPadding + static_cast<float>(col) * (kCellSize + kCellPadding);
                const float y0 = origin.y + kCellPadding + static_cast<float>(row) * (kCellSize + kCellPadding);
                const ImVec2 min(x0, y0);
                const ImVec2 max(x0 + kCellSize, y0 + kCellSize);

                const bool filled = IsCellFilled(symbol);
                const ImU32 fillColor = filled
                                            ? SymbolColor(piece, symbol, col + row * cols)
                                            : ImGui::GetColorU32(ImGuiCol_FrameBg);
                drawList->AddRectFilled(min, max, fillColor, 4.0f);
                drawList->AddRect(min, max, borderColor, 4.0f);

                if (filled) {
                    const char text[2]{symbol, '\0'};
                    const ImVec2 textSize = ImGui::CalcTextSize(text);
                    drawList->AddText(ImVec2(min.x + (kCellSize - textSize.x) * 0.5f,
                                             min.y + (kCellSize - textSize.y) * 0.5f),
                                      ImGui::GetColorU32(ImGuiCol_Text), text);

                    bool hasOptional = false;
                    bool hasCheckFlag = false;
                    for (const auto& check : piece.checkTypes) {
                        if (check.symbol == symbol) {
                            for (const auto& net : check.networks) {
                                hasOptional = hasOptional || net.optional;
                                hasCheckFlag = hasCheckFlag || net.check;
                            }
                            break;
                        }
                    }

                    if (hasOptional) {
                        // Hollow circle marker in the top-left to indicate optional
                        const ImVec2 center(min.x + 6.0f, min.y + 6.0f);
                        drawList->AddCircle(center, 3.0f, ImGui::GetColorU32(ImGuiCol_Text), 0, 1.5f);
                    }
                    if (hasCheckFlag) {
                        // Check mark in bottom-right to indicate "check" flag
                        const float bx = max.x - 8.0f;
                        const float by = max.y - 8.0f;
                        drawList->AddLine(ImVec2(bx - 3.5f, by - 1.0f), ImVec2(bx - 1.0f, by + 2.0f),
                                          ImGui::GetColorU32(ImGuiCol_Text), 1.5f);
                        drawList->AddLine(ImVec2(bx - 1.0f, by + 2.0f), ImVec2(bx + 4.0f, by - 4.0f),
                                          ImGui::GetColorU32(ImGuiCol_Text), 1.5f);
                    }
                }
            }
        }

        ImGui::Dummy(ImVec2(gridWidth, gridWindowHeight));
        ImGui::EndChild();

        ImGui::Spacing();
        ImGui::TextUnformatted("Check types:");
        if (piece.checkTypes.empty()) {
            ImGui::TextUnformatted("No CheckType entries declared.");
            return;
        }

        for (size_t i = 0; i < piece.checkTypes.size(); ++i) {
            const auto& check = piece.checkTypes[i];
            const char symbol = check.symbol == 0 ? '?' : check.symbol;
            const ImU32 color = SymbolColor(piece, symbol, i);
            const ImVec4 colorVec = ImGui::ColorConvertU32ToFloat4(color);

            ImGui::ColorButton(std::format("##ct_color_{}_{}", piece.id, i).c_str(),
                               colorVec,
                               ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                               ImVec2(22.0f, 22.0f));
            ImGui::SameLine();
            ImGui::Text("%c", symbol);

            if (check.networks.empty()) {
                ImGui::SameLine();
                ImGui::TextUnformatted("No networks");
            }
            else if (check.networks.size() == 1) {
                ImGui::SameLine();
                ImGui::TextUnformatted(DescribeNetwork(check.networks.front()).c_str());
            }
            else {
                ImGui::SameLine();
                ImGui::TextUnformatted("Networks:");
                ImGui::SameLine();
                for (size_t n = 0; n < check.networks.size(); ++n) {
                    const auto& net = check.networks[n];
                    const auto baseColor = NetworkColor(net.networkType, n + i);
                    const auto baseColorVec = ImGui::ColorConvertU32ToFloat4(baseColor);

                    ImGui::ColorButton(std::format("##ct_net_color_{}_{}_{}", piece.id, i, n).c_str(),
                                       baseColorVec,
                                       ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                                       ImVec2(16.0f, 16.0f));
                    ImGui::SameLine();
                    ImGui::Text("%s", DescribeNetwork(net).c_str());
                    if (n + 1 < check.networks.size()) {
                        ImGui::SameLine();
                        ImGui::TextUnformatted("|");
                        ImGui::SameLine();
                    }
                }
            }
        }
    }
} // namespace viewer
