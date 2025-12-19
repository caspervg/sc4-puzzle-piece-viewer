#include "puzzle_piece_preview_scene.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <rlgl.h>
#include <unordered_set>

#include <imgui.h>
#include <raylib.h>
#include <raymath.h>

#include "entity.hpp"
#include "FSHReader.h"
#include "rlImGui.h"
#include "S3DReader.h"

#include "../../app/application.hpp"
#include "../../domain/piece_colors.hpp"
#include "../../domain/piece_model_resolver.hpp"
#include "../../services/model_factory.hpp"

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

    class OriginMarkerEntity : public rlge::Entity {
    public:
        OriginMarkerEntity(rlge::Scene& s, Vector3 pos, float tileSize)
            : rlge::Entity(s)
              , pos_(pos)
              , tileSize_(tileSize) {}

        void draw() override {
            scene().rq().submit3D(scene().layers().world(),
                                  [pos = pos_, tile = tileSize_](const Camera3D&, const Rectangle&) {
                                      const Vector3 boxSize{tile * 0.35f, tile * 0.12f, tile * 0.35f};
                                      DrawCubeWiresV(pos, boxSize, RED);
                                      Vector3 top = pos;
                                      top.y += boxSize.y * 0.6f;
                                      DrawLine3D(pos, top, RED);
                                  });
        }

    private:
        Vector3 pos_;
        float tileSize_;
    };

    class ModelEntity : public rlge::Entity {
    public:
        ModelEntity(rlge::Scene& s, std::shared_ptr<LoadedModelHandle> model, const Vector3 pos, const Color overlay,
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
                                      constexpr Vector3 scale{-1.0f, 1.0f, -1.0f};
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
        std::shared_ptr<LoadedModelHandle> model_;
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
        modelCache_.clear();
    }

    void PuzzlePiecePreviewScene::enter() {
        Scene::enter();
        layoutSizeInfo_ = ui::gridSize(piece_);
        const size_t largestSpan = std::max<size_t>(1, std::max(layoutSizeInfo_.rows, layoutSizeInfo_.cols));
        span_ = static_cast<float>(largestSpan);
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

        updateCameraOrbit_(dt);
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
        cam3d_.setPosition({
            span_ * kTileSize * 1.5f + kTileSize * 2.0f,
            span_ * kTileSize * 0.8f + kTileSize * 2.5f,
            span_ * kTileSize * 1.5f + kTileSize * 2.0f
        });
        initializeOrbit_();
    }

    void PuzzlePiecePreviewScene::buildLayoutEntities_() {
        if (!app_) {
            return;
        }

        warnings_.clear();

        const Vector3 origin = gridOrigin_();
        const int gridSpan = static_cast<int>(std::max<size_t>(layoutSizeInfo_.rows, layoutSizeInfo_.cols)) + 2;
        spawn<GridEntity>(gridSpan, kTileSize);
        if (piece_.originFound) {
            const Vector3 originCell = cellCenter_(piece_.originRow, piece_.originCol, kTileSize * 0.06f);
            spawn<OriginMarkerEntity>(originCell, kTileSize);
        }

        const PieceModelResolver resolver(app_->tgiIndex(), app_->typeInstanceIndex(), app_->readers());

        for (size_t row = 0; row < layoutSizeInfo_.rows; ++row) {
            for (size_t col = 0; col < layoutSizeInfo_.cols; ++col) {
                const char symbol = ui::layoutSymbol(piece_.cellLayout, row, col);
                if (symbol == ' ' || symbol == '0') {
                    continue;
                }

                const Color fillColor = tileColor_(symbol, col + row * layoutSizeInfo_.cols);
                const auto height = tileHeight_(symbol);
                const auto xFlippedCol = static_cast<float>((layoutSizeInfo_.cols - 1) - col);
                const Vector3 pos{
                    origin.x + xFlippedCol * kTileSize,
                    height * 0.5f,
                    origin.z - static_cast<float>(row) * kTileSize
                };
                const Vector3 size{kTileSize * 0.9f, height, kTileSize * 0.9f};

                bool shouldResolveModel = true;
                size_t modelRow = row;
                size_t modelCol = col;
                if (piece_.originFound) {
                    if (row < piece_.originRow || col < piece_.originCol) {
                        shouldResolveModel = false;
                    }
                    else {
                        modelRow = row - piece_.originRow;
                        modelCol = col - piece_.originCol;
                    }
                }

                auto modelToUse = shouldResolveModel ? resolveModel_(resolver, modelRow, modelCol, symbol) : nullptr;
                if (modelToUse) {
                    spawn<ModelEntity>(modelToUse, Vector3{pos.x, pos.y, pos.z}, fillColor, kTileSize);
                }
                else {
                    spawn<TileEntity>(pos, size, fillColor);
                }
            }
        }
    }

    Vector3 PuzzlePiecePreviewScene::gridOrigin_() const {
        const auto cols = static_cast<float>(std::max<size_t>(layoutSizeInfo_.cols, 1));
        const auto rows = static_cast<float>(std::max<size_t>(layoutSizeInfo_.rows, 1));
        return Vector3{
            -(cols - 1.0f) * 0.5f * kTileSize,
            0.0f,
            (rows - 1.0f) * 0.5f * kTileSize
        };
    }

    Vector3 PuzzlePiecePreviewScene::cellCenter_(const size_t row, const size_t col, const float yOffset) const {
        const Vector3 origin = gridOrigin_();
        const auto xFlippedCol = static_cast<float>((layoutSizeInfo_.cols - 1) - col);
        return Vector3{
            origin.x + xFlippedCol * kTileSize,
            yOffset,
            origin.z - static_cast<float>(row) * kTileSize
        };
    }

    float PuzzlePiecePreviewScene::tileHeight_(const char symbol) const {
        if (ui::isNoTileMarker(symbol)) {
            return 0.12f;
        }
        if (ui::isSpecialTileMarker(symbol)) {
            return 0.45f;
        }
        return 0.35f;
    }

    Color PuzzlePiecePreviewScene::tileColor_(const char symbol, const size_t indexHint) const {
        return ui::colorFromImU32(ui::symbolColor(piece_, symbol, indexHint));
    }

    void PuzzlePiecePreviewScene::initializeOrbit_() {
        const Vector3 pos = cam3d_.position();
        const Vector3 target = cam3d_.target();
        const Vector3 offset{
            pos.x - target.x,
            pos.y - target.y,
            pos.z - target.z
        };
        radius_ = Vector3Length(offset);

        const auto minRadius = std::max(6.0f * kTileSize, span_ * kTileSize * 1.4f);
        if (radius_ < minRadius) {
            radius_ = minRadius;
        }
        const float invRadius = radius_ > 0.0f ? 1.0f / radius_ : 1.0f;
        const float ny = std::clamp(offset.y * invRadius, -1.0f, 1.0f);
        pitch_ = std::asin(ny);
        yaw_ = std::atan2(offset.z, offset.x);
    }

    void PuzzlePiecePreviewScene::updateCameraOrbit_(const float dt) {
        const float minRadius = std::max(6.0f * kTileSize, span_ * kTileSize * 1.4f);
        const float maxRadius = minRadius * 4.0f;
        if (radius_ <= 0.0f) {
            radius_ = minRadius;
        }

        const float wheel = GetMouseWheelMove();
        if (std::abs(wheel) > 0.0f) {
            radius_ -= wheel * kTileSize * 1.5f;
        }
        radius_ = std::clamp(radius_, minRadius * 0.35f, maxRadius);

        const Vector2 mouse = input().mousePosition();
        const bool rightDown = input().mouseDown(rlge::MouseButton::Right);
        if (rightDown) {
            if (!dragging_) {
                dragging_ = true;
                lastMouse_ = mouse;
            }
            else {
                const float dx = mouse.x - lastMouse_.x;
                const float dy = mouse.y - lastMouse_.y;
                constexpr auto sensitivity = 0.0065f;
                yaw_ -= dx * sensitivity;
                pitch_ -= dy * sensitivity;
                constexpr float pitchLimit = 85.0f * DEG2RAD;
                pitch_ = std::clamp(pitch_, -pitchLimit, pitchLimit);
                lastMouse_ = mouse;
            }
        }
        else {
            dragging_ = false;
        }

        yaw_ += autoSpinSpeed_ * dt;
        cam3d_.orbitTarget(yaw_, pitch_, radius_);
    }

    std::shared_ptr<LoadedModelHandle> PuzzlePiecePreviewScene::resolveModel_(const PieceModelResolver& resolver,
                                                                              const size_t row,
                                                                              const size_t col,
                                                                              const char symbol) {
        if (!app_ || ui::isStartMarker(symbol) || ui::isNoTileMarker(symbol)) {
            return nullptr;
        }

        const auto modelTgi = resolver.resolveModel(piece_, row, col, warnings_);
        if (!modelTgi || failedModels_.contains(*modelTgi)) {
            return nullptr;
        }

        if (const auto cached = modelCache_.find(*modelTgi); cached != modelCache_.end()) {
            return cached->second;
        }

        if (auto built = loadModel_(*modelTgi)) {
            modelCache_.emplace(*modelTgi, built);
            return built;
        }

        failedModels_.insert(*modelTgi);
        return nullptr;
    }

    std::shared_ptr<LoadedModelHandle> PuzzlePiecePreviewScene::loadModel_(const DBPF::Tgi& tgi) const {
        const auto found = app_->tgiIndex().find(tgi);
        if (found == app_->tgiIndex().end()) {
            return nullptr;
        }

        for (const auto& path : found->second) {
            const DBPF::Reader* reader = app_->readers().get(path);
            if (!reader) {
                continue;
            }
            auto record = reader->LoadS3D(tgi);
            if (!record.has_value()) {
                continue;
            }

            if (auto built = app_->models().build(*record,
                                                  tgi,
                                                  *reader,
                                                  true,
                                                  false,
                                                  true,
                                                  0.0f,
                                                  [this](const uint32_t inst, const uint32_t group) {
                                                      return loadTexture_(inst, group);
                                                  })
            ) {
                return built;
            }
        }

        return nullptr;
    }

    std::optional<FSH::Record> PuzzlePiecePreviewScene::loadTexture_(const uint32_t inst, const uint32_t group) const {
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
            if (const auto* reader = app_->readers().get(path)) {
                auto fsh = reader->LoadFSH(key);
                if (fsh.has_value() && !fsh->entries.empty() && !fsh->entries[0].bitmaps.empty()) {
                    return fsh.value();
                }
            }
        }
        return std::nullopt;
    }
} // namespace viewer
