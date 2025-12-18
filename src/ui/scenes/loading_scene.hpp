#pragma once

#include "scene.hpp"
#include "../../app/application.hpp"

namespace viewer {
    class LoadingScene : public rlge::Scene {
    public:
        LoadingScene(rlge::Runtime& r, PuzzlePieceApplication* app);

        void enter() override;
        void draw() override;

    private:
        PuzzlePieceApplication* app_{nullptr};
        rlge::Camera2DController camera_;
    };
} // namespace viewer
