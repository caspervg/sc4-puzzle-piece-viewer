#include "piece_colors.hpp"

#include <cmath>

namespace viewer::ui {
    ImU32 networkColor(const RUL0::NetworkType type, const size_t index) {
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

    ImU32 symbolColor(const PieceView& piece, const char symbol, const size_t indexHint) {
        if (isStartMarker(symbol)) {
            return ImColor(0.98f, 0.82f, 0.25f);
        }
        if (isNoTileMarker(symbol)) {
            return ImColor(0.66f, 0.66f, 0.66f);
        }
        if (isSpecialTileMarker(symbol)) {
            return ImColor(0.50f, 0.50f, 0.50f);
        }

        for (size_t i = 0; i < piece.checkTypes.size(); ++i) {
            const auto& check = piece.checkTypes[i];
            if (check.symbol == symbol) {
                if (check.networks.empty()) {
                    return networkColor(RUL0::NetworkType::NONE, indexHint);
                }
                if (check.networks.size() == 1) {
                    return networkColor(check.networks.front().networkType, indexHint);
                }
                ImVec4 accum{0.f, 0.f, 0.f, 0.f};
                for (size_t n = 0; n < check.networks.size(); ++n) {
                    const auto rgba = ImGui::ColorConvertU32ToFloat4(
                        networkColor(check.networks[n].networkType, n + indexHint));
                    accum.x += rgba.x;
                    accum.y += rgba.y;
                    accum.z += rgba.z;
                    accum.w += rgba.w;
                }
                const auto count = static_cast<float>(check.networks.size());
                accum.x /= count;
                accum.y /= count;
                accum.z /= count;
                accum.w /= count;
                return ImGui::ColorConvertFloat4ToU32(accum);
            }
        }
        return networkColor(RUL0::NetworkType::NONE, indexHint);
    }

    bool isStartMarker(const char symbol) {
        return symbol == '^' || symbol == '<';
    }

    bool isNoTileMarker(const char symbol) {
        return symbol == '.';
    }

    bool isSpecialTileMarker(const char symbol) {
        return symbol == '+';
    }
} // namespace viewer::ui
