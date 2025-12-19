#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <vector>

#include "scene.hpp"
#include "../../app/application.hpp"
#include "../../domain/piece.hpp"

namespace viewer {
    class PuzzlePiecesScene : public rlge::Scene {
    public:
        PuzzlePiecesScene(rlge::Runtime& r, PuzzlePieceApplication* app);

        void enter() override;
        void resume() override;
        void draw() override;

    private:
        void drawStats_(size_t filesScanned) const;
        void drawErrors_() const;
        void drawListPanel_();
        void drawDetailPanel_();
        void drawCellLayout_(const PieceView& piece);
        void drawTransformInfo_(const PieceView& piece) const;
        const PuzzlePieceEntry* selectedPiece_() const;
        void rebuildFiltered_();

    private:
        PuzzlePieceApplication* app_{nullptr};
        rlge::Camera2DController camera_;
        std::vector<PuzzlePieceEntry> pieces_;
        std::vector<size_t> filteredIndices_;
        static constexpr size_t kSearchBufSize = 128;
        std::array<char, kSearchBufSize> searchBuf_{};
        std::vector<std::string> errors_;
        size_t selectedIndex_{0};
    };
} // namespace viewer
