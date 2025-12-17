#pragma once

#include <array>
#include <array>
#include <filesystem>
#include <string>
#include <vector>

#include "scene.hpp"
#include "../application.hpp"
#include "../rul0_utils.hpp"
#include "../render_target.hpp"

namespace viewer {

struct PuzzlePieceEntry {
    std::filesystem::path sourceFile;
    PieceView view;
};

class PuzzlePiecesScene : public rlge::Scene {
public:
    PuzzlePiecesScene(rlge::Runtime& r, PuzzlePieceApplication* app);

    void enter() override;
    void resume() override;
    void draw() override;

private:
    void loadPuzzlePieces_();
    void drawPieceGrid_(const PieceView& piece);
    void drawPiecePreview3d_(const PieceView& piece);
    void rebuildFiltered_();

private:
    PuzzlePieceApplication* app_{nullptr};
    rlge::Camera2DController camera_;
    std::vector<PuzzlePieceEntry> pieces_;
    std::vector<size_t> filteredIndices_;
    static constexpr size_t kSearchBufSize = 128;
    std::array<char, kSearchBufSize> searchBuf_{};
    std::vector<std::filesystem::path> rul0Files_;
    std::vector<std::string> errors_;
    size_t selectedIndex_{0};
    ViewTarget previewTarget_;
};

} // namespace viewer
