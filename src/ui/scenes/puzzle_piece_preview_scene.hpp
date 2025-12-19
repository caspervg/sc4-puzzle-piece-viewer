#pragma once

#include <filesystem>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "scene.hpp"
#include "../piece_view_helpers.hpp"
#include "../../domain/piece.hpp"
#include "../../services/model_factory.hpp"

namespace viewer {
    class PuzzlePieceApplication;
    class PieceModelResolver;

    constexpr auto kTileSize = 16.0f;

    class PuzzlePiecePreviewScene : public rlge::Scene {
    public:
        PuzzlePiecePreviewScene(rlge::Runtime& r, PuzzlePieceApplication* app, PieceView piece,
                                std::filesystem::path source);
        ~PuzzlePiecePreviewScene() override;

        void enter() override;
        void exit() override;
        void update(float dt) override;
        void draw() override;

    private:
        void setupView_();
        void buildLayoutEntities_();
        [[nodiscard]] Vector3 gridOrigin_() const;
        [[nodiscard]] Vector3 cellCenter_(size_t row, size_t col, float yOffset = 0.0f) const;
        [[nodiscard]] float tileHeight_(char symbol) const;
        [[nodiscard]] Color tileColor_(char symbol, size_t indexHint) const;
        void initializeOrbit_();
        void updateCameraOrbit_(float dt);
        std::shared_ptr<LoadedModelHandle> resolveModel_(const PieceModelResolver& resolver, size_t row, size_t col,
                                                         char symbol);
        [[nodiscard]] std::shared_ptr<LoadedModelHandle> loadModel_(const DBPF::Tgi& tgi) const;
        [[nodiscard]] std::optional<FSH::Record> loadTexture_(uint32_t inst, uint32_t group) const;

    private:
        PuzzlePieceApplication* app_{nullptr};
        PieceView piece_;
        std::filesystem::path source_;
        rlge::Camera3DController cam3d_;
        float span_{1.0f};
        ui::GridSize layoutSizeInfo_{};
        std::unordered_map<DBPF::Tgi, std::shared_ptr<LoadedModelHandle>, DBPF::TgiHash> modelCache_;
        std::unordered_set<DBPF::Tgi, DBPF::TgiHash> failedModels_;
        std::vector<std::string> warnings_;
        float yaw_{0.0f};
        float pitch_{0.0f};
        float radius_{0.0f};
        float autoSpinSpeed_{15.0f * DEG2RAD};
        bool dragging_{false};
        Vector2 lastMouse_{0.0f, 0.0f};
    };
} // namespace viewer
