#pragma once

#include <filesystem>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "scene.hpp"
#include "../rul0_utils.hpp"
#include "DBPFReader.h"

namespace viewer {

class PuzzlePieceApplication;
struct LoadedModel;

class GridEntity;
class TileEntity;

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
    std::optional<DBPF::Tgi> resolveModelTgi_(size_t row, size_t col);
    std::pair<size_t, size_t> realOrigin_() const;
    std::tuple<size_t, size_t, size_t, size_t, bool> realBounds_() const;
    DBPF::Reader* readerForPath_(const std::filesystem::path& path);
    std::shared_ptr<LoadedModel> loadModel_(const DBPF::Tgi& tgi);
    void addWarning_(std::string msg);
    void rebuildDebugInfo_();

private:
    PuzzlePieceApplication* app_{nullptr};
    PieceView piece_;
    std::filesystem::path source_;
    rlge::Camera3DController cam3d_;
    float span_{1.0f};
    std::unordered_map<DBPF::Tgi, std::shared_ptr<LoadedModel>, DBPF::TgiHash> modelCache_;
    std::unordered_set<DBPF::Tgi, DBPF::TgiHash> failedModels_;
    std::unordered_map<std::filesystem::path, std::unique_ptr<DBPF::Reader>> readerCache_;
    std::vector<std::string> warnings_;
    size_t exemplarCount_{0};
    size_t s3dCount_{0};
    mutable bool originComputed_{false};
    mutable size_t originRow_{0};
    mutable size_t originCol_{0};
    mutable bool boundsComputed_{false};
    mutable size_t minRow_{0};
    mutable size_t minCol_{0};
    mutable size_t maxRow_{0};
    mutable size_t maxCol_{0};
    mutable bool hasReal_{false};
};

} // namespace viewer
