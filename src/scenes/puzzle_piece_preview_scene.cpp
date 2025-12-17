#include "puzzle_piece_preview_scene.hpp"

#include <algorithm>

#include <imgui.h>
#include <rlImGui.h>
#include <raylib.h>

#include "entity.hpp"
#include "../events.hpp"
#include "../application.hpp"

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
        GridEntity(rlge::Scene& s, int size)
            : rlge::Entity(s)
              , size_(size) {}

        void draw() override {
            scene().rq().submitWorld([size = size_] {
                DrawGrid(size, 1.0f);
                DrawLine3D({-5.0f, 0.0f, 0.0f}, {5.0f, 0.0f, 0.0f}, RED);
                DrawLine3D({0.0f, 0.0f, -5.0f}, {0.0f, 0.0f, 5.0f}, BLUE);
            });
        }

    private:
        int size_;
    };

    class TileEntity : public rlge::Entity {
    public:
        TileEntity(rlge::Scene& s, Vector3 pos, Vector3 size, Color color)
            : rlge::Entity(s)
              , pos_(pos)
              , size_(size)
              , color_(color) {}

        void draw() override {
            scene().rq().submit3D(scene().layers().world(), [pos = pos_, size = size_, color = color_](const Camera3D&, const Rectangle&) {
                DrawCubeV(pos, size, color);
                DrawCubeWiresV(pos, size, BLACK);
            });
        }

    private:
        Vector3 pos_;
        Vector3 size_;
        Color color_;
    };

    PuzzlePiecePreviewScene::PuzzlePiecePreviewScene(rlge::Runtime& r, PuzzlePieceApplication* app, PieceView piece,
                                                     std::filesystem::path source)
        : rlge::Scene(r)
          , app_(app)
          , piece_(std::move(piece))
          , source_(std::move(source)) {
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

        // Simple idle orbit for some motion
        const float yaw = GetTime() * 15.0f * DEG2RAD;
        const float radius = std::max(6.0f, span_ * 1.4f);
        const float pitch = 25.0f * DEG2RAD;
        cam3d_.orbitTarget(yaw, pitch, radius);
    }

    void PuzzlePiecePreviewScene::draw() {
        Scene::draw();

        rq().submitUI([this] {
            const int padding = 12;
            DrawRectangle(padding - 4, padding - 4, 360, 84, ColorAlpha(BLACK, 0.35f));
            DrawRectangleLines(padding - 4, padding - 4, 360, 84, ColorAlpha(RAYWHITE, 0.4f));
            DrawText(TextFormat("Piece 0x%08X", piece_.id), padding, padding, 20, RAYWHITE);
            DrawText(source_.string().c_str(), padding, padding + 22, 16, RAYWHITE);
            DrawText("Esc: back", padding, padding + 42, 16, RAYWHITE);
        });
    }

    void PuzzlePiecePreviewScene::setupView_() {
        auto [w, h] = runtime().window().size();
        runtime().clearViews();
        runtime().addView3D(
            cam3d_,
            Rectangle{0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h)},
            [this](float width, float height) {
                return Rectangle{0.0f, 0.0f, width, height};
            });

        cam3d_.setTarget({0.0f, 0.0f, 0.0f});
        cam3d_.setUp({0.0f, 1.0f, 0.0f});
        cam3d_.setFovy(45.0f);
        cam3d_.setProjection(CAMERA_PERSPECTIVE);
        cam3d_.setPosition({span_ * 1.5f + 2.0f, span_ * 1.2f + 2.5f, span_ * 1.5f + 2.0f});
    }

    void PuzzlePiecePreviewScene::buildLayoutEntities_() {
        if (piece_.cellLayout.empty()) {
            return;
        }

        const size_t rows = piece_.cellLayout.size();
        size_t cols = 0;
        for (const auto& row : piece_.cellLayout) {
            cols = std::max(cols, row.size());
        }
        const float tileSize = 1.0f;
        const Vector3 origin{
            -static_cast<float>(cols - 1) * 0.5f * tileSize,
            0.0f,
            static_cast<float>(rows - 1) * 0.5f * tileSize
        };

        spawn<GridEntity>(std::max<int>(rows, cols) + 2);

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
                const Vector3 pos{
                    origin.x + static_cast<float>(col) * tileSize,
                    height * 0.5f,
                    origin.z - static_cast<float>(row) * tileSize
                };
                const Vector3 size{tileSize * 0.9f, height, tileSize * 0.9f};
                spawn<TileEntity>(pos, size, fillColor);
            }
        }
    }
} // namespace viewer
