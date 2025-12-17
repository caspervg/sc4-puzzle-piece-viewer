#if defined(_WIN32)
#define NOGDI             // All GDI defines and routines
#define NOUSER            // All USER defines and routines
#endif

#include "raylib.h"
#include "rlImGui.h"

#if defined(_WIN32)           // raylib uses these names as function parameters
#undef near
#undef far
#endif

#define NOMINMAX

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <exception>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "DBPFReader.h"
#include "imgui.h"
#include "raymath.h"
#include "rlgl.h"
#include "S3DReader.h"

#include "camera_util.hpp"
#include "model_builder.hpp"
#include "model_catalog.hpp"
#include "render_target.hpp"
#include "s3d_mesh_builder.hpp"

namespace {

    constexpr auto kDefaultDbpfPath = "../examples/dat/600-civics.dat";

} // namespace


int main(int argc, char* argv[]) {
    const std::string dbpfPath = (argc > 1 ? argv[1] : kDefaultDbpfPath);

    DBPF::Reader reader;
    std::string parseError;
    auto parseSuccess = false;
    viewer::ModelCatalog catalog{};
    S3D::Record selectedRecord{};
    DBPF::Tgi selectedBaseTgi{};

    Camera camera = {0};
    camera.position = {25.f, 25.f, 25.f};
    camera.target = {0.f, 0.f, 0.f};
    camera.up = {0.f, 1.f, 0.f};
    camera.fovy = 45.f;
    camera.projection = CAMERA_ORTHOGRAPHIC;

    std::optional<viewer::LoadedModel> model = std::nullopt;
    bool modelChanged = false;
    std::string modelStatus;

    // LOD sprite selection controls (instance offset based)
    bool useInstanceOffsets = true;
    int lodZoom = 5; // 1 (farthest) .. 5 (closest)
    int lodRotation = 0; // 0..3 (cardinal)
    bool showBaseOnly = true; // Toggle between base-only list and all S3D entries
    bool disableBackfaceCulling = true; // Helpful for single-sided LOD quads (default on for S3D)
    bool previewMode = true; // Fixed framing like S3DViewer.py
    bool previewBestFit = true; // If false, scale by zoom table
    bool nightMode = false; // Load textures with +0x8000 night instance when available
    bool nightOverlay = true; // Blend night over day (when available)
    float modelScale = 1.0f;
    viewer::ViewTarget viewportTarget{};

    // Camera tweak toggles to help diagnose coordinate differences
    bool camInvertPitchSign = true; // Invert sign of pitch used for bounds/view (enabled by default)
    bool camSwapRotationOrder = true; // Swap rotation order (X then Y instead of Y then X)

    size_t selectedPiece = 0;
    DBPF::Tgi currentModelTgi{};
    // Helper to key S3D LOD sprite families
    using viewer::FamKey;

    const auto reload = [&]() {
        try {
            parseSuccess = catalog.Reload(reader, dbpfPath);
            parseError.clear();
        }
        catch (const std::exception& ex) {
            parseSuccess = false;
            parseError = ex.what();
        }
        selectedPiece = 0;
        modelStatus.clear();
        viewer::ReleaseLoadedModel(model);
        selectedBaseTgi = {};
        currentModelTgi = {};
    };
    reload();

    constexpr auto screenWidth = 1600;
    constexpr auto screenHeight = 900;
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI);
    InitWindow(screenWidth, screenHeight, "SC4 Model Viewer");
    SetTargetFPS(144);

    rlImGuiSetup(true);
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::GetIO().Fonts->Clear();
    if (ImFont* font = ImGui::GetIO().Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\msyh.ttc", 16.0f); font == nullptr)
        font = ImGui::GetIO().Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\msyh.ttf", 16.0f); // Windows 7

    auto showModelsPanel = true;
    auto run = true;

    while (!WindowShouldClose() && run) {
        if (!previewMode) {
            UpdateCamera(&camera, CAMERA_ORBITAL);
        }

        if (previewMode && !selectedRecord.vertexBuffers.empty()) {
            static constexpr float kZoomScales[5] = {1.0f / 16.0f, 1.0f / 8.0f, 1.0f / 4.0f, 1.0f / 2.0f, 1.0f};
            modelScale = kZoomScales[std::clamp(lodZoom, 1, 5) - 1];

            // CameraPitch defaults per zoom: 30, 35, 40, 45, 45
            auto angleX = 45.0f;
            switch (lodZoom) {
            case 1:
                angleX = 30.0f;
                break;
            case 2:
                angleX = 35.0f;
                break;
            case 3:
                angleX = 40.0f;
                break;
            case 4:
            default:
                angleX = 45.0f;
                break; // 5
            }

            // With centered geometry, aim at the bbox center in XZ but ground it on Y
            const Vector3 bbMin = {selectedRecord.bbMin.x, selectedRecord.bbMin.y, selectedRecord.bbMin.z};
            const Vector3 bbMax = {selectedRecord.bbMax.x, selectedRecord.bbMax.y, selectedRecord.bbMax.z};
            const Vector3 center = viewer::CalculateModelCenter(selectedRecord);
            camera.target = {center.x, bbMin.y, center.z};
            const Vector3 relMin = Vector3Subtract(bbMin, center);
            const Vector3 relMax = Vector3Subtract(bbMax, center);

            // 8 corners
            Vector3 corners[8] = {
                {relMin.x, relMin.y, relMin.z}, {relMax.x, relMin.y, relMin.z},
                {relMin.x, relMax.y, relMin.z}, {relMax.x, relMax.y, relMin.z},
                {relMin.x, relMin.y, relMax.z}, {relMax.x, relMin.y, relMax.z},
                {relMin.x, relMax.y, relMax.z}, {relMax.x, relMax.y, relMax.z},
            };
            // Bounds rotation: use the same yaw / pitch as view and allow order toggle
            const uint32_t rotationNibble = std::min<uint32_t>((currentModelTgi.instance & 0xF0u) >> 4, 3);
            float yaw = 22.5f + 90.0f * static_cast<float>(rotationNibble);
            float pitch = angleX * (camInvertPitchSign ? -1.0f : 1.0f);
            Matrix rotBounds = viewer::BuildRotation(yaw, pitch, camSwapRotationOrder);
            float minX = FLT_MAX, maxX = -FLT_MAX, minY = FLT_MAX, maxY = -FLT_MAX;
            for (auto& c : corners) {
                Vector3 r = Vector3Transform(c, rotBounds);
                minX = std::min(minX, r.x);
                maxX = std::max(maxX, r.x);
                minY = std::min(minY, r.y);
                maxY = std::max(maxY, r.y);
            }
            const float baseWidth = std::max(maxX - minX, maxY - minY);
            float width = previewBestFit ? baseWidth * 1.1f : baseWidth;
            camera.fovy = width;

            // Set camera position along rotated forward vector (fixed distance; zoom handled by model scale)
            const float distance = std::max(width * 6.0f, 150.0f);
            // View rotation same as bounds (SC4 yaw/pitch)
            Matrix rotView = viewer::BuildRotation(yaw, pitch, camSwapRotationOrder);
            Vector3 forward = Vector3Transform(Vector3{0, 0, -1}, rotView);
            camera.position = Vector3Subtract(camera.target, Vector3Scale(forward, distance));
            camera.up = {0.f, 1.f, 0.f};
            camera.projection = CAMERA_ORTHOGRAPHIC;
        }
        else {
            modelScale = 1.0f;
        }
        if (modelChanged) {
            viewer::ReleaseLoadedModel(model);
            if (selectedRecord.vertexBuffers.empty()) {
                if (modelStatus.empty()) {
                    modelStatus = "Model does not contain any vertex buffers.";
                }
            }
            else {
                const float rotDegrees = useInstanceOffsets
                    ? static_cast<float>((lodRotation & 0x3) * 90)
                    : 0.0f;
                // Use checker override in preview for UV debugging if enabled via UI
                model = viewer::BuildModelFromRecord(selectedRecord, selectedBaseTgi, reader, previewMode, nightMode, nightOverlay, rotDegrees);
                if (!model && modelStatus.empty()) {
                    modelStatus = "Unable to build mesh for this S3D.";
                }
            }
            modelChanged = false;
        }

        BeginDrawing();
        ClearBackground(RAYWHITE);

        rlImGuiBegin();

        ImGui::DockSpaceOverViewport(0, nullptr, ImGuiDockNodeFlags_PassthruCentralNode);

        if (ImGui::BeginMainMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("Reload", nullptr, false, true)) {
                    //reload();
                }
                if (ImGui::MenuItem("Exit")) {
                    run = false;
                }
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Window")) {
                ImGui::MenuItem("Models", nullptr, &showModelsPanel);
                ImGui::EndMenu();
            }

            ImGui::EndMainMenuBar();
        }

        if (ImGui::Begin("Viewport")) {
            ImVec2 avail = ImGui::GetContentRegionAvail();
            const int viewW = std::max(1, static_cast<int>(avail.x));
            const int viewH = std::max(1, static_cast<int>(avail.y));
            const ImVec2 framebufferScale = ImGui::GetIO().DisplayFramebufferScale;
            const int texW = std::max(1, static_cast<int>(avail.x * framebufferScale.x));
            const int texH = std::max(1, static_cast<int>(avail.y * framebufferScale.y));
            if (viewer::EnsureViewTarget(viewportTarget, texW, texH)) {
                BeginTextureMode(viewportTarget.rt);
                ClearBackground(RAYWHITE);
                BeginMode3D(camera);
                DrawGrid(200, 1.f);
                if (model.has_value()) {
                    if (disableBackfaceCulling) rlDisableBackfaceCulling();
                    if (previewMode) {
                        DrawModelEx(model->model, Vector3Zero(), Vector3{0, 1, 0}, 0.0f,
                                    Vector3{modelScale, modelScale, modelScale}, WHITE);
                    }
                    else {
                        DrawModel(model->model, Vector3Zero(), 1.f, WHITE);
                    }
                    if (disableBackfaceCulling) rlEnableBackfaceCulling();
                }
                EndMode3D();
                EndTextureMode();

                ImGui::Image(static_cast<ImTextureID>(viewportTarget.rt.texture.id),
                             ImVec2(static_cast<float>(viewW), static_cast<float>(viewH)),
                             ImVec2(0, 1), ImVec2(1, 0));
            }
            else {
                ImGui::TextUnformatted("Failed to create render target");
            }
        }
        ImGui::End();

        if (showModelsPanel) {
            ImGui::Begin("Models");
            ImGui::TextUnformatted(std::format("Parsed from: {}", dbpfPath).c_str());
            ImGui::Text("Loaded %zu S3D models (%zu base)", catalog.entries.size(), catalog.baseEntries.size());
            if (!parseSuccess) {
                ImGui::TextColored(ImVec4(1, 0.3f, 0.3f, 1), "Unable to load file: %s", parseError.c_str());
            }

            ImGui::Separator();
            // Listing controls
            bool listChanged = ImGui::Checkbox("Show base entries only", &showBaseOnly);
            ImGui::SameLine();
            ImGui::Checkbox("Preview mode", &previewMode);
            if (previewMode) {
                ImGui::SameLine();
                ImGui::Checkbox("Best fit", &previewBestFit);
            }
            bool nightChanged = ImGui::Checkbox("Night textures", &nightMode);
            if (nightMode) {
                ImGui::SameLine();
                nightChanged |= ImGui::Checkbox("Night overlay", &nightOverlay);
            }
            if (nightChanged) {
                modelChanged = true;
                viewer::ReleaseLoadedModel(model);
            }
            if (listChanged) {
                selectedPiece = 0;
                selectedBaseTgi = {};
                currentModelTgi = {};
                modelStatus.clear();
                viewer::ReleaseLoadedModel(model);
            }
            ImGui::Columns(2, "ModelColumns", true);

            ImGui::BeginChild("ModelList", ImVec2(0, 0), true);
            const auto& currentList = showBaseOnly ? catalog.baseEntries : catalog.entries;
            if (currentList.empty()) {
                ImGui::TextUnformatted(std::format("No models available in {}", dbpfPath).c_str());
            }
            else {
                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(currentList.size()));
                while (clipper.Step()) {
                    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                        const bool selected = (static_cast<size_t>(row) == selectedPiece);
                        if (ImGui::Selectable(currentList[row]->tgi.ToString().c_str(), selected)) {
                            selectedPiece = static_cast<size_t>(row);
                            auto* entry = currentList[selectedPiece];
                            selectedBaseTgi = entry->tgi;
                            // Sprite-vs-True3D detection by family size
                            FamKey famKey{entry->tgi.type, entry->tgi.group,
                                          entry->tgi.instance & 0xFFFF0000u,
                                          static_cast<uint8_t>(entry->tgi.instance & 0x0Fu)};
                            bool isSpriteFamily = false;
                            if (auto it = catalog.familyCounts.find(famKey); it != catalog.familyCounts.end()) {
                                isSpriteFamily = (it->second > 1);
                            }
                            if (!isSpriteFamily) {
                                // True3D: free camera by default, no instance offsets
                                previewMode = false;
                                useInstanceOffsets = false;
                            }
                            else {
                                previewMode = true;
                            }
                            // Compute derived instance using SC4 pattern:
                            // instance = base + (zoom-1)*0x100 + rotation*0x10
                            DBPF::Tgi tgiToLoad = useInstanceOffsets ? selectedBaseTgi : entry->tgi;
                            if (useInstanceOffsets) {
                                const uint32_t zoomOffset = static_cast<uint32_t>(lodZoom - 1) * 0x100u;
                                const uint32_t rotOffset = static_cast<uint32_t>(lodRotation) * 0x10u;
                                tgiToLoad.instance = tgiToLoad.instance + zoomOffset + rotOffset;
                            }
                            auto data = reader.LoadS3D(tgiToLoad);
                            if (!data.has_value()) {
                                modelStatus = data.error().message;
                                currentModelTgi = {};
                                selectedRecord = S3D::Record{};
                            }
                            else {
                                modelStatus.clear();
                                selectedRecord = std::move(*data);
                                currentModelTgi = tgiToLoad;
                            }
                            modelChanged = true;
                        }
                    }
                }
            }
            ImGui::EndChild();

            ImGui::NextColumn();
            ImGui::BeginChild("ModelDetail", ImVec2(0, 0), true, ImGuiWindowFlags_AlwaysVerticalScrollbar);
            if ((showBaseOnly ? catalog.baseEntries : catalog.entries).empty()) {
                ImGui::TextUnformatted("Select a model to show its details.");
            }
            else {
                auto selectedEntry = (showBaseOnly ? catalog.baseEntries : catalog.entries)[selectedPiece];
                ImGui::TextUnformatted(std::format("Model: {}", selectedEntry->tgi.ToString()).c_str());
                if (!modelStatus.empty()) {
                    ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f), "%s", modelStatus.c_str());
                }
                else {
                    ImGui::Text("S3D Version: %u.%u", selectedRecord.majorVersion, selectedRecord.minorVersion);
                    ImGui::Separator();
                    ImGui::Text("Model Details:");
                    ImGui::Text(" VertexBuffers: %zu", selectedRecord.vertexBuffers.size());
                    ImGui::Text(" IndexBuffers: %zu", selectedRecord.indexBuffers.size());
                    ImGui::Text(" PrimitiveBlocks: %zu", selectedRecord.primitiveBlocks.size());
                    ImGui::Text(" Materials: %zu", selectedRecord.materials.size());

                    ImGui::Separator();
                    // Only show LOD sprite controls for families with variants
                    auto hasVariants = false;
                    if (selectedBaseTgi.type != 0) {
                        FamKey key{selectedBaseTgi.type, selectedBaseTgi.group,
                                   selectedBaseTgi.instance & 0xFFFF0000u,
                                   static_cast<uint8_t>(selectedBaseTgi.instance & 0x0Fu)};
                        if (auto it = catalog.familyCounts.find(key); it != catalog.familyCounts.end()) {
                            hasVariants = (it->second > 1);
                        }
                    }
                    if (hasVariants) {
                        ImGui::Text("LOD Sprite");
                        bool uiChanged = false;
                        uiChanged |= ImGui::Checkbox("Use instance offsets (zoom/rotation)", &useInstanceOffsets);
                        uiChanged |= ImGui::SliderInt("Zoom (1-5)", &lodZoom, 1, 5);
                        uiChanged |= ImGui::SliderInt("Rotation (0-3)", &lodRotation, 0, 3);

                        if (hasVariants && selectedBaseTgi.type != 0) {
                            const uint32_t zoomOffset = static_cast<uint32_t>(lodZoom - 1) * 0x100u;
                            const uint32_t rotOffset = static_cast<uint32_t>(lodRotation) * 0x10u;
                            const uint32_t derived = selectedBaseTgi.instance + zoomOffset + rotOffset;
                            ImGui::Text("Base I: 0x%08X  Derived I: 0x%08X", selectedBaseTgi.instance, derived);
                        }

                        if (hasVariants && uiChanged && selectedBaseTgi.type != 0) {
                            DBPF::Tgi tgi = selectedBaseTgi;
                            if (useInstanceOffsets) {
                                const uint32_t zoomOffset = static_cast<uint32_t>(lodZoom - 1) * 0x100u;
                                const uint32_t rotOffset = static_cast<uint32_t>(lodRotation) * 0x10u;
                                tgi.instance = tgi.instance + zoomOffset + rotOffset;
                            }
                            auto newData = reader.LoadS3D(tgi);
                            if (!newData.has_value()) {
                                modelStatus = newData.error().message;
                                currentModelTgi = {};
                            }
                            else {
                                modelStatus.clear();
                                selectedRecord = std::move(*newData);
                                lodRotation = std::clamp(lodRotation, 0, 3);
                                currentModelTgi = tgi;
                                modelChanged = true;
                            }
                        }
                    }
                }

            }
            ImGui::EndChild();
            ImGui::Columns(1);
            ImGui::End();
        }

        rlImGuiEnd();

        EndDrawing();
    }

    viewer::ReleaseLoadedModel(model);
    viewer::ReleaseViewTarget(viewportTarget);
    rlImGuiShutdown();
    CloseWindow();
    return 0;
}
