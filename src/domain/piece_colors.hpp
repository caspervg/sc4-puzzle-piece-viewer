#pragma once

#include <imgui.h>

#include "piece.hpp"
#include "RUL0.h"

namespace viewer::ui {
    ImU32 networkColor(RUL0::NetworkType type, size_t indexHint = 0);
    ImU32 symbolColor(const PieceView& piece, char symbol, size_t indexHint = 0);
    bool isStartMarker(char symbol);
    bool isNoTileMarker(char symbol);
    bool isSpecialTileMarker(char symbol);
} // namespace viewer::ui
