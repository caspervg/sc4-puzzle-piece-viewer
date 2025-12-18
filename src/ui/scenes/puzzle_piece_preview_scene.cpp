#include "puzzle_piece_preview_scene.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <optional>
#include <print>
#include <ranges>
#include <rlgl.h>
#include <unordered_set>

#include <imgui.h>
#include <raylib.h>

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
                                      const Vector3 scale{-1.0f, 1.0f, -1.0f};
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
        span_ = static_cast<float>(std::max(piece_.cellLayout.size(),
                                            piece_.cellLayout.empty() ? 1u : piece_.cellLayout[0].size()));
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

        const float yaw = GetTime() * 15.0f * DEG2RAD;
        const float tileSize = 16.0f;
        const float radius = std::max(6.0f * tileSize, span_ * tileSize * 1.4f);
        const float pitch = 25.0f * DEG2RAD;
        cam3d_.orbitTarget(yaw, pitch, radius);
    }

    void PuzzlePiecePreviewScene::draw() {
        ClearBackground(GRAY);
        Scene::draw();

        rlImGuiBegin();
        if (!warnings_.empty()) {
            ImGui::Begin("Preview Warnings", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
            for (const auto& w : warnings_) {
                ImGui::TextWrapped("%s", w.c_str());
            }
            ImGui::End();
        }
        rlImGuiEnd();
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
        if (!app_) {
            return;
        }

        warnings_.clear();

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

        const PieceModelResolver resolver(app_->tgiIndex(), app_->typeInstanceIndex(), app_->readers());

        for (size_t row = 0; row < rows; ++row) {
            const auto& rowStr = piece_.cellLayout[row];
            for (size_t col = 0; col < cols; ++col) {
                const char symbol = col < rowStr.size() ? rowStr[col] : ' ';
                if (symbol == ' ' || symbol == '0') {
                    continue;
                }

                const ImU32 fill = ui::symbolColor(piece_, symbol, col + row * cols);
                const ImVec4 fillVec = ImGui::ColorConvertU32ToFloat4(fill);
                const Color fillColor{
                    static_cast<unsigned char>(fillVec.x * 255.0f),
                    static_cast<unsigned char>(fillVec.y * 255.0f),
                    static_cast<unsigned char>(fillVec.z * 255.0f),
                    static_cast<unsigned char>(fillVec.w * 255.0f),
                };
                const float height = ui::isNoTileMarker(symbol) ? 0.12f : (ui::isSpecialTileMarker(symbol) ? 0.45f : 0.35f);
                const float xFlippedCol = static_cast<float>((cols - 1) - col);
                const Vector3 pos{
                    origin.x + xFlippedCol * tileSize,
                    height * 0.5f,
                    origin.z - static_cast<float>(row) * tileSize
                };
                const Vector3 size{tileSize * 0.9f, height, tileSize * 0.9f};

                const bool isStart = ui::isStartMarker(symbol);
                const bool isNoTile = ui::isNoTileMarker(symbol);

                std::shared_ptr<LoadedModelHandle> modelToUse = nullptr;
                if (!isStart && !isNoTile) {
                    if (auto modelTgi = resolver.resolveModel(piece_, row, col, warnings_)) {
                        auto cacheIt = modelCache_.find(*modelTgi);
                        if (cacheIt != modelCache_.end()) {
                            modelToUse = cacheIt->second;
                        } else {
                            const auto found = app_->tgiIndex().find(*modelTgi);
                            if (found != app_->tgiIndex().end()) {
                                for (const auto& path : found->second) {
                                    DBPF::Reader* reader = app_->readers().get(path);
                                    if (!reader) {
                                        continue;
                                    }
                                    auto record = reader->LoadS3D(*modelTgi);
                                    if (!record.has_value()) {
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
                                            if (auto* r = app_->readers().get(path)) {
                                                auto fsh = r->LoadFSH(key);
                                                if (fsh.has_value() && !fsh->entries.empty() && !fsh->entries[0].bitmaps.empty()) {
                                                    return fsh.value();
                                                }
                                            }
                                        }
                                        return std::nullopt;
                                    };

                                    if (auto built = app_->models().build(*record,
                                                                          *modelTgi,
                                                                          *reader,
                                                                          true,
                                                                          false,
                                                                          true,
                                                                          0.0f,
                                                                          extraLookup)) {
                                        modelCache_.emplace(*modelTgi, built);
                                        modelToUse = built;
                                        break;
                                    }
                                }
                            }
                        }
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
} // namespace viewer
