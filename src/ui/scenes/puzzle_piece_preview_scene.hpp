#pragma once

#include <filesystem>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "scene.hpp"
#include "../../domain/piece.hpp"
#include "../../services/model_factory.hpp"
#include "../../services/dbpf_reader_cache.hpp"

namespace viewer {

class PuzzlePieceApplication;
class PieceModelResolver;

class PuzzlePiecePreviewScene : public rlge::Scene {
public:
    PuzzlePiecePreviewScene(rlge::Runtime& r, PuzzlePieceApplication* app, PieceView piece, std::filesystem::path source);
    ~PuzzlePiecePreviewScene() override;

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
    std::unordered_map<DBPF::Tgi, std::shared_ptr<LoadedModelHandle>, DBPF::TgiHash> modelCache_;
    std::unordered_set<DBPF::Tgi, DBPF::TgiHash> failedModels_;
    std::vector<std::string> warnings_;
    size_t exemplarCount_{0};
    size_t s3dCount_{0};
};

} // namespace viewer
