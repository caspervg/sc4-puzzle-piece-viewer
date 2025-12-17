#include "puzzle_piece_preview_scene.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <optional>
#include <ranges>
#include <limits>
#include <unordered_set>
#include <print>
#include <rlgl.h>

#include <imgui.h>
#include <raylib.h>

#include <print>
#include "entity.hpp"
#include "ExemplarStructures.h"
#include "FSHStructures.h"
#include "../application.hpp"
#include "../events.hpp"
#include "../model_builder.hpp"

namespace {
    const ImU32 kStartMarkerColor = ImColor(0.98f, 0.82f, 0.25f);
    const ImU32 kNoTileColor = ImColor(0.30f, 0.30f, 0.30f);
    const ImU32 kSpecialTileColor = ImColor(0.18f, 0.65f, 0.75f);

    bool IsStartMarker(const char symbol) {
        return symbol == '^' || symbol == '<';
    }

    bool IsNoTileMarker(const char symbol) {
        return symbol == '.';
    }

    bool IsSpecialTileMarker(const char symbol) {
        return symbol == '+';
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
        const float count = static_cast<float>(networks.size());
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

    Color ToRaylibColor(ImU32 color) {
        const ImVec4 asFloat = ImGui::ColorConvertU32ToFloat4(color);
        return {
            static_cast<unsigned char>(asFloat.x * 255.0f),
            static_cast<unsigned char>(asFloat.y * 255.0f),
            static_cast<unsigned char>(asFloat.z * 255.0f),
            static_cast<unsigned char>(asFloat.w * 255.0f)
        };
    }
}

namespace viewer {
    class GridEntity : public rlge::Entity {
    public:
        GridEntity(rlge::Scene& s, int size, float cellSize)
            : rlge::Entity(s)
              , size_(size)
              , cellSize_(cellSize) {}

        void draw() override {
            scene().rq().submitWorld([size = size_, cell = cellSize_] {
                DrawGrid(size, cell);
                const float axis = cell * 5.0f;
                DrawLine3D({-axis, 0.0f, 0.0f}, {axis, 0.0f, 0.0f}, RED);
                DrawLine3D({0.0f, 0.0f, -axis}, {0.0f, 0.0f, axis}, BLUE);
            });
        }

    private:
        int size_;
        float cellSize_;
    };

    class TileEntity : public rlge::Entity {
    public:
        TileEntity(rlge::Scene& s, Vector3 pos, Vector3 size, Color color)
            : rlge::Entity(s)
              , pos_(pos)
              , size_(size)
              , color_(color) {}

        void draw() override {
            scene().rq().submit3D(scene().layers().world(),
                                  [pos = pos_, size = size_, color = color_](const Camera3D&, const Rectangle&) {
                                      DrawCubeV(pos, size, color);
                                      DrawCubeWiresV(pos, size, BLACK);
                                  });
        }

    private:
        Vector3 pos_;
        Vector3 size_;
        Color color_;
    };

    class ModelEntity : public rlge::Entity {
    public:
        ModelEntity(rlge::Scene& s, std::shared_ptr<LoadedModel> model, const Vector3 pos, const Color overlay,
                    float tileSize)
            : Entity(s)
              , model_(std::move(model))
              , pos_(pos)
              , overlayColor_(overlay)
              , tileSize_(tileSize) {}

        void draw() override {
            if (!model_ || model_->model.meshCount == 0) {
                return;
            }
            scene().rq().submit3D(scene().layers().world(),
                                  [model = model_, pos = pos_, overlay = overlayColor_, tileSize = tileSize_](
                                  const Camera3D&, const Rectangle&) {
                                      const Vector3 scale{-1.0f, 1.0f, -1.0f};
                                      // Overlay tint cube well below to avoid z-fighting
                                      const float overlayHeight = tileSize * 0.02f;
                                      const Vector3 overlaySize{tileSize * 0.92f, overlayHeight, tileSize * 0.92f};
                                      Vector3 overlayPos = pos;
                                      overlayPos.y -= overlayHeight * 0.5f + tileSize * 0.15f;
                                      const Color overlayTint = ColorAlpha(overlay, 0.35f);
                                      DrawCubeV(overlayPos, overlaySize, overlayTint);

                                      rlDisableBackfaceCulling();
                                      DrawModelEx(model->model, pos, Vector3{0, 1, 0}, 0.0f, scale, WHITE);
                                      rlEnableBackfaceCulling();
                                  });
        }

    private:
        std::shared_ptr<LoadedModel> model_;
        Vector3 pos_;
        Color overlayColor_;
        float tileSize_{1.0f};
    };

    PuzzlePiecePreviewScene::PuzzlePiecePreviewScene(rlge::Runtime& r, PuzzlePieceApplication* app, PieceView piece,
                                                     std::filesystem::path source)
        : rlge::Scene(r)
          , app_(app)
          , piece_(std::move(piece))
          , source_(std::move(source)) {}

    PuzzlePiecePreviewScene::~PuzzlePiecePreviewScene() {
        modelCache_.clear(); // shared_ptr deleter releases GPU resources
        readerCache_.clear();
    }

    void PuzzlePiecePreviewScene::enter() {
        Scene::enter();
        span_ = static_cast<float>(std::max(piece_.cellLayout.size(),
                                            piece_.cellLayout.empty() ? 1u : piece_.cellLayout[0].size()));
        rebuildDebugInfo_();
        setupView_();
        buildLayoutEntities_();
    }

    void PuzzlePiecePreviewScene::exit() {
        runtime().clearViews();
        Scene::exit();
    }

    void PuzzlePiecePreviewScene::update(const float dt) {
        Scene::update(dt);
        if (input().pressed(rlge::Action::Jump)) {
            runtime().requestPopScene();
        }

        // Simple idle orbit for some motion
        const float yaw = GetTime() * 15.0f * DEG2RAD;
        const float tileSize = 16.0f;
        const float radius = std::max(6.0f * tileSize, span_ * tileSize * 1.4f);
        const float pitch = 25.0f * DEG2RAD;
        cam3d_.orbitTarget(yaw, pitch, radius);
    }

    void PuzzlePiecePreviewScene::draw() {
        ClearBackground(GRAY);
        Scene::draw();
    }

    void PuzzlePiecePreviewScene::setupView_() {
        auto [w, h] = runtime().window().size();
        runtime().clearViews();
        runtime().addView3D(
            cam3d_,
            Rectangle{0.0f, 0.0f, w, h},
            [](const float width, const float height) {
                return Rectangle{0.0f, 0.0f, width, height};
            }
        );

        cam3d_.setTarget({0.0f, 0.0f, 0.0f});
        cam3d_.setUp({0.0f, 1.0f, 0.0f});
        cam3d_.setFovy(45.0f);
        cam3d_.setProjection(CAMERA_PERSPECTIVE);
        constexpr float tileSize = 16.0f;
        cam3d_.setPosition({
            span_ * tileSize * 1.5f + tileSize * 2.0f,
            span_ * tileSize * 0.8f + tileSize * 2.5f,
            span_ * tileSize * 1.5f + tileSize * 2.0f
        });
    }

    void PuzzlePiecePreviewScene::buildLayoutEntities_() {
        if (piece_.cellLayout.empty()) {
            return;
        }

        warnings_.clear();
        originComputed_ = false;
        boundsComputed_ = false;

        const size_t rows = piece_.cellLayout.size();
        size_t cols = 0;
        for (const auto& row : piece_.cellLayout) {
            cols = std::max(cols, row.size());
        }
        constexpr auto tileSize = 16.0f;
        const Vector3 origin{
            -static_cast<float>(cols - 1) * 0.5f * tileSize,
            0.0f,
            static_cast<float>(rows - 1) * 0.5f * tileSize
        };

        spawn<GridEntity>(std::max<int>(rows, cols) + 2, tileSize);

        for (size_t row = 0; row < rows; ++row) {
            const auto& rowStr = piece_.cellLayout[row];
            for (size_t col = 0; col < cols; ++col) {
                const char symbol = col < rowStr.size() ? rowStr[col] : ' ';
                if (symbol == ' ' || symbol == '0') {
                    continue;
                }

                const ImU32 fill = SymbolColor(piece_, symbol, col + row * cols);
                const Color fillColor = ToRaylibColor(fill);
                const float height = IsNoTileMarker(symbol) ? 0.12f : (IsSpecialTileMarker(symbol) ? 0.45f : 0.35f);
                const float xFlippedCol = static_cast<float>((cols - 1) - col); // flip horizontally to match 2D grid
                const Vector3 pos{
                    origin.x + xFlippedCol * tileSize,
                    height * 0.5f,
                    origin.z - static_cast<float>(row) * tileSize
                };
                const Vector3 size{tileSize * 0.9f, height, tileSize * 0.9f};

                const bool isStart = IsStartMarker(symbol);
                const bool isNoTile = IsNoTileMarker(symbol);

                std::shared_ptr<LoadedModel> modelToUse = nullptr;
                if (!isStart && !isNoTile) {
                    if (auto modelTgi = resolveModelTgi_(row, col)) {
                        modelToUse = loadModel_(*modelTgi);
                    }
                }

                if (modelToUse) {
                    spawn<ModelEntity>(modelToUse, Vector3{pos.x, pos.y, pos.z}, fillColor, tileSize);
                }
                else {
                    spawn<TileEntity>(pos, size, fillColor);
                }
            }
        }
    }

    std::pair<size_t, size_t> PuzzlePiecePreviewScene::realOrigin_() const {
        if (originComputed_) {
            return {originRow_, originCol_};
        }

        auto [minR, minC, maxR, maxC, hasReal] = realBounds_();
        originComputed_ = true;
        originRow_ = hasReal ? minR : 0;
        originCol_ = hasReal ? minC : 0;
        return {originRow_, originCol_};
    }

    std::tuple<size_t, size_t, size_t, size_t, bool> PuzzlePiecePreviewScene::realBounds_() const {
        if (boundsComputed_) {
            return {minRow_, minCol_, maxRow_, maxCol_, hasReal_};
        }

        size_t minRow = std::numeric_limits<size_t>::max();
        size_t minCol = std::numeric_limits<size_t>::max();
        size_t maxRow = 0;
        size_t maxCol = 0;

        const size_t rows = piece_.cellLayout.size();
        for (size_t r = 0; r < rows; ++r) {
            const auto& rowStr = piece_.cellLayout[r];
            for (size_t c = 0; c < rowStr.size(); ++c) {
                const char symbol = rowStr[c];
                if (symbol == ' ' || symbol == '0' || IsNoTileMarker(symbol) || IsStartMarker(symbol)) {
                    continue;
                }
                // Skip optional/check-only tiles
                const auto ctIt = std::ranges::find_if(piece_.checkTypes,
                                                       [symbol](const CheckTypeView& ct) {
                                                           return ct.symbol == symbol;
                                                       });
                if (ctIt != piece_.checkTypes.end()) {
                    const bool allOptional = std::ranges::all_of(ctIt->networks, [](const CheckTypeNetworkView& n) {
                        return n.optional || n.check;
                    });
                    if (allOptional) {
                        continue;
                    }
                }
                minRow = std::min(minRow, r);
                minCol = std::min(minCol, c);
                maxRow = std::max(maxRow, r);
                maxCol = std::max(maxCol, c);
            }
        }

        if (minRow == std::numeric_limits<size_t>::max()) {
            minRow = maxRow = 0;
            minCol = maxCol = 0;
            hasReal_ = false;
        } else {
            hasReal_ = true;
        }

        boundsComputed_ = true;
        minRow_ = minRow;
        minCol_ = minCol;
        maxRow_ = maxRow;
        maxCol_ = maxCol;
        return {minRow_, minCol_, maxRow_, maxCol_, hasReal_};
    }

    std::optional<DBPF::Tgi> PuzzlePiecePreviewScene::resolveModelTgi_(const size_t row, const size_t col) {
        if (app_ == nullptr) {
            return std::nullopt;
        }
        if (piece_.autoTileBase == 0xFFFFFFFF) {
            addWarning_("AutoTileBase missing; cannot resolve tile models.");
            return std::nullopt;
        }

        const auto [originRow, originCol] = realOrigin_();
        const size_t relRow = row - originRow;
        const size_t relCol = col - originCol;

        const uint32_t instance = piece_.autoTileBase +
            static_cast<uint32_t>(relCol) * 0x100u +
            static_cast<uint32_t>(relRow) * 0x10u;
        constexpr auto exemplarType = 0x6534284Au;
        const uint64_t fastKey = (static_cast<uint64_t>(exemplarType) << 32u) | static_cast<uint64_t>(instance);

        const auto& index = app_->tgiIndex();
        const auto& fast = app_->typeInstanceIndex();
        const auto fastIt = fast.find(fastKey);

        if (fastIt == fast.end()) {
            //addWarning_(std::format("No exemplar for tile ({}, {}) I=0x{:08X} (type match only, any group)", row, col, instance));
            return std::nullopt;
        }

        const auto& candidates = fastIt->second;
        for (const auto& matchedTgi : candidates) {
            if (matchedTgi.group == 0x89ac5643u) {
                // Likely a T21
                continue;
            }
            auto mapIt = index.find(matchedTgi);
            if (mapIt == index.end()) {
                continue;
            }

            for (const auto& path : mapIt->second) {
                const DBPF::Reader* reader = readerForPath_(path);
                if (!reader) {
                    continue;
                }

                auto exemplar = reader->LoadExemplar(matchedTgi);
                if (!exemplar.has_value()) {
                    addWarning_(std::format("Failed exemplar 0x{:08X} in {}", matchedTgi.instance, path.string()));
                    continue;
                }

                // Prefer RKT0; fall back to RKT3 (zoom-indexed)
                if (const Exemplar::Property* rkt0 = exemplar->FindProperty(0x27812820u)) {
                    if (rkt0->isList && rkt0->type == Exemplar::ValueType::UInt32 && rkt0->values.size() >= 3) {
                        uint32_t vals[3]{};
                        auto ok = true;
                        for (size_t i = 0; i < 3; ++i) {
                            if (const auto val = std::get_if<uint32_t>(&rkt0->values[i])) {
                                vals[i] = *val;
                            }
                            else {
                                ok = false;
                                break;
                            }
                        }
                        if (ok) {
                            return DBPF::Tgi{vals[0], vals[1], vals[2]};
                        }
                        addWarning_(std::format("Exemplar 0x{:08X} has malformed RKT0", instance));
                    }
                }

                if (const Exemplar::Property* rkt3 = exemplar->FindProperty(0x27812823u)) {
                    // Expect at least T,G plus zoom entries; use entry 6 for closest zoom as per hint
                    if (rkt3->isList && rkt3->type == Exemplar::ValueType::UInt32 && rkt3->values.size() > 6) {
                        const auto* t = std::get_if<uint32_t>(&rkt3->values[0]);
                        const auto* g = std::get_if<uint32_t>(&rkt3->values[1]);
                        const auto* i6 = std::get_if<uint32_t>(&rkt3->values[6]);
                        if (t && g && i6) {
                            return DBPF::Tgi{*t, *g, *i6};
                        }
                        addWarning_(std::format("Exemplar 0x{:08X} 0x{:08X} has malformed RKT3", matchedTgi.group,
                                                instance));
                    }
                }

                addWarning_(std::format("Exemplar 0x{:08X} 0x{:08X} missing RKT0/RKT3", matchedTgi.group, instance));
            }
        }

        addWarning_(std::format("Could not resolve S3D for tile ({}, {})", row, col));
        return std::nullopt;
    }

    DBPF::Reader* PuzzlePiecePreviewScene::readerForPath_(const std::filesystem::path& path) {
        const auto it = readerCache_.find(path);
        if (it != readerCache_.end()) {
            return it->second.get();
        }

        auto reader = std::make_unique<DBPF::Reader>();
        if (!reader->LoadFile(path)) {
            addWarning_(std::format("Failed to load DBPF {}", path.string()));
            return nullptr;
        }

        std::println("Loaded DBPF for preview: {}", path.string());

        auto* ptr = reader.get();
        readerCache_.emplace(path, std::move(reader));
        return ptr;
    }

    std::shared_ptr<LoadedModel> PuzzlePiecePreviewScene::loadModel_(const DBPF::Tgi& tgi) {
        if (auto it = modelCache_.find(tgi); it != modelCache_.end()) {
            return it->second;
        }
        if (failedModels_.contains(tgi)) {
            return nullptr;
        }
        if (app_ == nullptr) {
            failedModels_.insert(tgi);
            return nullptr;
        }

        const auto& index = app_->tgiIndex();
        const auto found = index.find(tgi);
        if (found == index.end()) {
            addWarning_(std::format("Missing S3D {:08X}:{:08X}:{:08X}", tgi.type, tgi.group, tgi.instance));
            failedModels_.insert(tgi);
            return nullptr;
        }

        const auto makeHandle = [](LoadedModel&& model) {
            return std::shared_ptr<LoadedModel>(
                new LoadedModel(std::move(model)),
                [](LoadedModel* m) {
                    if (m) {
                        std::optional<LoadedModel> opt;
                        opt.emplace(std::move(*m));
                        ReleaseLoadedModel(opt);
                        delete m;
                    }
                });
        };

        for (const auto& path : found->second) {
            DBPF::Reader* reader = readerForPath_(path);
            if (!reader) {
                continue;
            }

            auto record = reader->LoadS3D(tgi);
            if (!record.has_value()) {
                addWarning_(std::format("Failed S3D {:08X}:{:08X}:{:08X} in {}", tgi.type, tgi.group, tgi.instance,
                                        path.string()));
                continue;
            }

            auto extraLookup = [this](uint32_t inst, uint32_t group) -> std::optional<FSH::Record> {
                if (!app_) {
                    return std::nullopt;
                }
                const DBPF::Tgi key{0x7AB50E44u, group, inst};
                const auto& index = app_->tgiIndex();
                const auto it = index.find(key);
                if (it == index.end()) {
                    return std::nullopt;
                }
                for (const auto& path : it->second) {
                    if (auto* r = readerForPath_(path)) {
                        auto fsh = r->LoadFSH(key);
                        if (fsh.has_value() && !fsh->entries.empty() && !fsh->entries[0].bitmaps.empty()) {
                            return fsh.value();
                        }
                    }
                }
                return std::nullopt;
            };

            if (auto built = BuildModelFromRecord(*record, tgi, *reader, true, false, true, 0.0f, extraLookup)) {
                auto handle = makeHandle(std::move(*built));
                modelCache_.emplace(tgi, handle);
                return handle;
            }
        }

        addWarning_(std::format("Could not build model {:08X}:{:08X}:{:08X}", tgi.type, tgi.group, tgi.instance));
        failedModels_.insert(tgi);
        return nullptr;
    }

    void PuzzlePiecePreviewScene::addWarning_(std::string msg) {
        if (std::ranges::find(warnings_, msg) == warnings_.end()) {
            warnings_.push_back(std::move(msg));
        }
    }

    void PuzzlePiecePreviewScene::rebuildDebugInfo_() {
        exemplarCount_ = 0;
        s3dCount_ = 0;
        if (!app_) {
            return;
        }

        for (const auto& kv : app_->tgiIndex()) {
            if (kv.first.type == 0x6534284Au) {
                exemplarCount_ += kv.second.size();
            }
            if (kv.first.type == 0x5AD0E817u) {
                s3dCount_ += kv.second.size();
            }
        }

        std::println("TGI index stats -> Exemplars: {}  S3D: {}", exemplarCount_, s3dCount_);
    }
} // namespace viewer
