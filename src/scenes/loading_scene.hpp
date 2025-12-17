#pragma once

#include "scene.hpp"
#include "../application.hpp"

namespace viewer {
    class LoadingScene : public rlge::Scene {
    public:
        explicit LoadingScene(rlge::Runtime& r, PuzzlePieceApplication* app);

        void enter() override;
        void draw() override;
        void update(float dt) override;

    private:
        PuzzlePieceApplication* app_{nullptr};
        rlge::Camera2DController camera_;
    };
} // namespace viewer
