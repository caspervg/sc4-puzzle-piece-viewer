#pragma once

#include <filesystem>

#include "scene.hpp"
#include "../rul0_utils.hpp"

namespace viewer {

class PuzzlePieceApplication;

class GridEntity;
class TileEntity;

class PuzzlePiecePreviewScene : public rlge::Scene {
public:
    PuzzlePiecePreviewScene(rlge::Runtime& r, PuzzlePieceApplication* app, PieceView piece, std::filesystem::path source);

    void enter() override;
    void exit() override;
    void update(float dt) override;
    void draw() override;

private:
    void setupView_();
    void buildLayoutEntities_();

private:
    PuzzlePieceApplication* app_{nullptr};
    PieceView piece_;
    std::filesystem::path source_;
    rlge::Camera3DController cam3d_;
    float span_{1.0f};
};

} // namespace viewer
